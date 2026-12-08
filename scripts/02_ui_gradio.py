#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""浏览器摄像头双视图实时演示，以及上传/抓拍单图检测。"""
from __future__ import annotations

import argparse
import sys
import time
from pathlib import Path

import cv2
import gradio as gr
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from vision_core import PROJECT_ROOT, analyze_image, imread_unicode, list_images, result_to_text  # noqa: E402


from live_inspection import Inspection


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


def live_frame(frame, state):
    if len(state.views) == 2:
        return gr.skip(), state.status(""), state, "\n".join(state.history)
    expected = "口部" if state.views else "侧面"
    output = None
    message = "等待摄像头"
    if frame is not None:
        bgr = cv2.cvtColor(frame, cv2.COLOR_RGB2BGR)
        # Force the operator's current view, then independently verify its geometry.
        result = analyze_image(bgr, source_name=expected, max_side=800, use_yolo=False)
        box, message = frame_quality(result, expected)
        h, w = result.images["gray"].shape
        output = cv2.resize(frame, (w, h))
        if box:
            x, y, bw, bh = box
            cv2.rectangle(output, (x,y), (x+bw,y+bh), (0,180,220), 2)
            for c in result.candidates[:50]:
                cv2.rectangle(output, (c.x,c.y), (c.x+c.w,c.y+c.h), (240,60,40), 2)
            evidence = f"{len(result.candidates)} 个候选区域，规则得分 {result.score:.2f}"
            state.observe(box, result.verdict.startswith("NG"), time.monotonic(), evidence)
            message = evidence if expected not in state.views else "请转动同一件壳体，将开口正对镜头"
        else:
            state.reset_streak()
    else:
        state.reset_streak()
    return output, state.status(message), state, "\n".join(state.history)


def next_piece(state):
    state = Inspection(number=state.number + 1, history=state.history.copy())
    return None, state.status("请放入下一件"), state, "\n".join(state.history)


def run(image_rgb: np.ndarray, mm_per_px: float, use_yolo: bool):
    if image_rgb is None:
        return None, None, "请先上传图片，或点击下方样例。"
    img_bgr = cv2.cvtColor(image_rgb, cv2.COLOR_RGB2BGR)
    mpp = mm_per_px if mm_per_px and mm_per_px > 0 else None
    r = analyze_image(img_bgr, source_name="upload", mm_per_px=mpp, use_yolo=use_yolo)
    annotated_rgb = cv2.cvtColor(r.images["annotated"], cv2.COLOR_BGR2RGB)
    heat_rgb = cv2.cvtColor(r.images["heatmap"], cv2.COLOR_BGR2RGB)
    return annotated_rgb, heat_rgb, result_to_text(r, mpp)


def build_ui() -> gr.Blocks:
    examples = [[str(p)] for p in list_images(PROJECT_ROOT / "data" / "samples")]
    with gr.Blocks(title="电池壳视觉检测演示") as demo:
        gr.Markdown("# 电池壳视觉检测")
        with gr.Tab("实时双视图检测"):
            gr.Markdown("开启摄像头，将单个电池壳放在纯色暗背景上。先展示侧面，提示后再将同一件的开口转向镜头。"
                        "系统连续取帧，两个视图都完成后模拟放行或剔除。当前使用外形与缺陷响应规则，尚未验证工业检测精度。")
            session = gr.State(Inspection())
            with gr.Row():
                camera = gr.Image(sources=["webcam"], streaming=True, type="numpy", label="实时摄像头")
                marked = gr.Image(label="当前检测画面")
            status = gr.Textbox(label="工件判定", value=Inspection().status("请开启摄像头"))
            advance = gr.Button("下一件")
            history = gr.Textbox(label="最近完成的工件（本次会话）")
            outputs = [marked, status, session, history]
            camera.stream(live_frame, [camera, session], outputs, concurrency_id="inspection", concurrency_limit=1)
            advance.click(next_piece, session, outputs, concurrency_id="inspection", concurrency_limit=1)
        with gr.Tab("单图检测"):
            with gr.Row():
                with gr.Column():
                    # Gradio 4/5 支持 mirror_webcam；Gradio 6 已移除该参数，按版本兼容传入
                    image_kwargs = dict(
                        label="输入（上传或摄像头）",
                        type="numpy",
                        sources=["upload", "webcam"],
                    )
                    try:
                        import inspect
                        if "mirror_webcam" in inspect.signature(gr.Image.__init__).parameters:
                            image_kwargs["mirror_webcam"] = False
                    except Exception:
                        pass
                    inp = gr.Image(**image_kwargs)
                    mpp = gr.Number(label="像素当量 mm/px（标定后填写，0 = 不换算）", value=0)
                    yolo = gr.Checkbox(label="尝试 YOLO（仅当 models/ 下有本地权重）", value=True)
                    btn = gr.Button("开始检测", variant="primary")
                    if examples:
                        gr.Examples(examples=examples, inputs=inp, label="样例图片")
                with gr.Column():
                    out_anno = gr.Image(label="标注结果")
                    out_heat = gr.Image(label="得分图（热力图，越红响应越强）")
                    out_text = gr.Textbox(label="结果说明", lines=14)
            btn.click(run, inputs=[inp, mpp, yolo], outputs=[out_anno, out_heat, out_text])
    return demo


def main() -> None:
    p = argparse.ArgumentParser()
    p.add_argument("--host", default="0.0.0.0")
    p.add_argument("--port", type=int, default=7860)
    p.add_argument("--share", action="store_true")
    args = p.parse_args()
    build_ui().launch(server_name=args.host, server_port=args.port, share=args.share)


if __name__ == "__main__":
    main()
