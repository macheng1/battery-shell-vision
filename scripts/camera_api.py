"""Same-origin mobile camera endpoints. Frames are processed in memory."""
import asyncio
import base64
import hashlib
import hmac
import json
import secrets
import time
from dataclasses import asdict
from pathlib import Path

import cv2
import numpy as np
from PIL import Image
from io import BytesIO
from starlette.concurrency import run_in_threadpool
from starlette.responses import FileResponse, JSONResponse
from starlette.routing import Route

from live_inspection import Inspection
from vision_core import analyze_image

ASSETS = Path(__file__).with_name("camera")
KEY = secrets.token_bytes(32)
slots = asyncio.Semaphore(2)


def pack(state):
    raw = json.dumps(asdict(state), ensure_ascii=True).encode()
    return base64.urlsafe_b64encode(hmac.digest(KEY, raw, hashlib.sha256) + raw).decode()


def unpack(token):
    if not token:
        return Inspection()
    data = base64.urlsafe_b64decode(token)
    if not hmac.compare_digest(data[:32], hmac.digest(KEY, data[32:], hashlib.sha256)):
        raise ValueError("expired session")
    return Inspection(**json.loads(data[32:]))


def process(data, state):
    with Image.open(BytesIO(data)) as image:
        if image.format != "JPEG" or max(image.size) > 1024:
            raise ValueError("invalid frame")
        bgr = cv2.cvtColor(np.asarray(image.convert("RGB")), cv2.COLOR_RGB2BGR)
    view = "口部" if state.views else "侧面"
    result = analyze_image(bgr, source_name=view, max_side=1024, use_yolo=False)
    box, message = frame_quality(result, view)
    boxes = []
    outlines = []
    if box:
        boxes.append(["壳体", *box])
        boxes.extend([c.kind, c.x, c.y, c.w, c.h] for c in result.candidates[:50])
        outlines = [{"points": c.outline, "closed": c.closed} for c in result.candidates[:50]]
        message = f"{len(result.candidates)} 个候选区域，规则得分 {result.score:.2f}"
        state.observe(box, result.verdict.startswith("NG"), time.monotonic(), message)
    else:
        state.reset_streak()
    return dict(view=view, boxes=boxes, outlines=outlines, status=state.status(message), locked=view in state.views,
                views=state.views, done=len(state.views) == 2, token=pack(state), message=message)


async def frame(request):
    try:
        state = unpack(request.headers.get("x-inspection", ""))
    except (ValueError, TypeError):
        return JSONResponse({"error": "检测会话已过期，请重新开始"}, status_code=409)
    if len(state.views) == 2:
        return JSONResponse({"error": "当前工件已完成"}, status_code=409)
    data = bytearray()
    async for chunk in request.stream():
        data.extend(chunk)
        if len(data) > 512000:
            return JSONResponse({"error": "图像过大"}, status_code=413)
    try:
        async with slots:
            result = await run_in_threadpool(process, bytes(data), state)
        return JSONResponse(result)
    except (ValueError, OSError, Image.DecompressionBombError):
        return JSONResponse({"error": "无法读取摄像头图像"}, status_code=400)


async def page(request):
    return FileResponse(ASSETS / "camera.html", headers={"Cache-Control": "no-store"})


async def script(request):
    return FileResponse(ASSETS / "camera.js", media_type="text/javascript", headers={"Cache-Control": "no-store"})


routes = [Route("/inspection/live", page), Route("/inspection/results", page),
          Route("/inspection/camera.js", script), Route("/inspection/frame", frame, methods=["POST"])]


def frame_quality(result, expected):
    gray = result.images["gray"]
    fg = result.images["foreground"]
    contours, _ = cv2.findContours(fg, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    if not contours:
        return None, "请放入电池壳"
    contour = max(contours, key=cv2.contourArea)
    x, y, w, h = cv2.boundingRect(contour)
    height, width = gray.shape
    area = cv2.contourArea(contour)
    if not 0.04 <= area / gray.size <= 0.78 or min(x, y, width-x-w, height-y-h) < 3:
        return None, "请让单个壳体完整入镜并占据画面中央"
    rw, rh = cv2.minAreaRect(contour)[1]
    ratio = max(rw, rh) / max(1, min(rw, rh))
    if expected == "侧面":
        if not 2 <= ratio <= 7 or area / max(1, rw*rh) < 0.65:
            return None, "请横放壳体，完整展示侧面"
    else:
        perimeter = cv2.arcLength(contour, True)
        center = (int(y+h/2), int(x+w/2))
        if ratio > 1.35 or 4*np.pi*area / max(1, perimeter**2) < 0.65 or fg[center] != 0:
            return None, "请将开口正对镜头，露出圆形口沿和内腔"
    region = gray[y:y+h, x:x+w]
    if cv2.Laplacian(region, cv2.CV_64F).var() < 25:
        return None, "画面模糊，请固定镜头并重新对焦"
    if np.mean(gray[fg > 0] >= 250) > 0.35:
        return None, "壳体过曝，请调整照明"
    return (x, y, w, h), ""


