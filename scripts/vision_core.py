#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
battery-shell-vision 公共模块
=============================
被 01_demo_infer.py（命令行离线演示）和 02_ui_gradio.py（网页界面）共同调用。

这里的检测算法是【传统 OpenCV 方法】，只用来验证“读图 → 预处理 → 出结果图”这条软件链路
能在本机跑通，**不是**最终的缺陷检测算法。最终算法建议：
  - 缺陷样本少：Anomalib（只用 OK 图训练的异常检测，如 EfficientAd / PatchCore）
  - 有标注缺陷后：Ultralytics YOLO 做检测/分割，再按 0.3mm / 0.2mm×0.5mm 做尺寸过滤
所以本模块输出的所有 OK/NG 都标注为「演示占位」。
"""
from __future__ import annotations

import os
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, List, Optional, Tuple

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont

# 工程根目录（本文件在 scripts/ 下）
PROJECT_ROOT = Path(__file__).resolve().parent.parent

IMAGE_EXTS = {".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff"}

# 结果图上的固定标注文字
PLACEHOLDER_LABEL = "演示占位：传统 OpenCV 结果，非训练模型，不能作为验收依据"

# 常见中文字体路径（CentOS/Rocky/Alma 8、Ubuntu/Debian）
_CJK_FONT_CANDIDATES = [
    "/usr/share/fonts/google-noto-cjk/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/google-noto-cjk/NotoSansCJKsc-Regular.otf",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc",
    "/usr/share/fonts/wqy-microhei/wqy-microhei.ttc",
    "/usr/share/fonts/truetype/wqy/wqy-zenhei.ttc",
    "/usr/share/fonts/truetype/wqy/wqy-microhei.ttc",
    "/usr/share/fonts/cjkuni-uming/uming.ttc",
]


# ---------------------------------------------------------------------------
# 中文文字绘制（OpenCV 自带 putText 不支持中文，所以用 Pillow 画）
# ---------------------------------------------------------------------------
def find_cjk_font() -> Optional[str]:
    env = os.environ.get("BV_CJK_FONT")
    if env and Path(env).exists():
        return env
    for p in _CJK_FONT_CANDIDATES:
        if Path(p).exists():
            return p
    return None


def draw_texts(
    img_bgr: np.ndarray,
    items: List[Tuple[str, Tuple[int, int], int, Tuple[int, int, int]]],
) -> np.ndarray:
    """在 BGR 图上画多段文字。items: [(文字, (x, y), 字号, BGR颜色), ...]"""
    font_path = find_cjk_font()
    pil = Image.fromarray(cv2.cvtColor(img_bgr, cv2.COLOR_BGR2RGB))
    draw = ImageDraw.Draw(pil)
    for text, (x, y), size, bgr in items:
        if font_path:
            font = ImageFont.truetype(font_path, size)
        else:
            # 没装中文字体时退回默认字体，并把中文替换掉，避免出现方框
            font = ImageFont.load_default()
            text = text.encode("ascii", "replace").decode("ascii")
        # 黑色描边，保证在亮/暗背景上都看得清
        draw.text((x, y), text, font=font, fill=(bgr[2], bgr[1], bgr[0]),
                  stroke_width=max(1, size // 14), stroke_fill=(0, 0, 0))
    return cv2.cvtColor(np.array(pil), cv2.COLOR_RGB2BGR)


# ---------------------------------------------------------------------------
# 读图 / 写图（支持中文路径）
# ---------------------------------------------------------------------------
def imread_unicode(path: Path) -> Optional[np.ndarray]:
    data = np.fromfile(str(path), dtype=np.uint8)
    if data.size == 0:
        return None
    return cv2.imdecode(data, cv2.IMREAD_COLOR)


def imwrite_unicode(path: Path, img: np.ndarray) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    ext = path.suffix or ".jpg"
    ok, buf = cv2.imencode(ext, img)
    if not ok:
        raise RuntimeError(f"编码失败: {path}")
    buf.tofile(str(path))


def list_images(folder: Path) -> List[Path]:
    if not folder.exists():
        return []
    return sorted(p for p in folder.iterdir() if p.suffix.lower() in IMAGE_EXTS)


def resize_long_side(img: np.ndarray, max_side: int) -> Tuple[np.ndarray, float]:
    h, w = img.shape[:2]
    scale = min(1.0, float(max_side) / max(h, w))
    if scale < 1.0:
        img = cv2.resize(img, (int(round(w * scale)), int(round(h * scale))),
                         interpolation=cv2.INTER_AREA)
    return img, scale


# ---------------------------------------------------------------------------
# 视图判断：侧面 / 口部
# ---------------------------------------------------------------------------
def guess_view(path: Path, gray: np.ndarray) -> str:
    name = path.name.lower()
    if "mouth" in name or "口" in name or "top" in name:
        return "mouth"
    if "side" in name or "侧" in name:
        return "side"
    # 文件名看不出来时，用形状粗略判断：前景接近正方形 → 口部
    fg = _foreground_mask(gray)
    x, y, w, h = cv2.boundingRect(fg)
    if w == 0 or h == 0:
        return "side"
    ratio = max(w, h) / max(1, min(w, h))
    return "mouth" if ratio < 1.35 else "side"


def _foreground_mask(gray: np.ndarray) -> np.ndarray:
    """
    把电池壳从背景中分出来（假设背景较暗、壳体较亮）。
    注意：壳体上的暗缺陷（砂眼/孔洞）不能被当成“背景”挖掉，
    所以这里只去掉【大的】内部暗区（口部的内腔），保留小的暗缺陷。
    """
    blur = cv2.GaussianBlur(gray, (5, 5), 0)
    _, th = cv2.threshold(blur, 0, 255, cv2.THRESH_BINARY + cv2.THRESH_OTSU)
    # 画面四角通常是背景：若四角大多是白，说明前景/背景反了
    h, w = gray.shape
    corners = [th[0, 0], th[0, w - 1], th[h - 1, 0], th[h - 1, w - 1]]
    if sum(int(c > 0) for c in corners) >= 3:
        th = cv2.bitwise_not(th)
    k = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5))
    th = cv2.morphologyEx(th, cv2.MORPH_OPEN, k)

    # 外轮廓填实 → 壳体整体外形（包含内腔和缺陷）
    contours, _ = cv2.findContours(th, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    if not contours:
        return th
    outer = max(contours, key=cv2.contourArea)
    filled = np.zeros_like(th)
    cv2.drawContours(filled, [outer], -1, 255, -1)

    # 外形内部的暗区 = 内腔 + 暗缺陷；只把大的（> 外形面积 8%）当作内腔去掉
    holes = cv2.bitwise_and(filled, cv2.bitwise_not(th))
    n, labels, stats, _ = cv2.connectedComponentsWithStats(holes, connectivity=8)
    outer_area = float(cv2.countNonZero(filled))
    fg = filled.copy()
    for i in range(1, n):
        if stats[i, cv2.CC_STAT_AREA] > 0.08 * outer_area:
            fg[labels == i] = 0
    return fg


# ---------------------------------------------------------------------------
# 数据结构
# ---------------------------------------------------------------------------
@dataclass
class Candidate:
    x: int
    y: int
    w: int
    h: int
    area_px: int
    kind: str          # "暗斑(砂眼/孔洞类)" 或 "亮纹(划伤/反光类)"
    strength: float    # 与背景的灰度差（0~255）
    outline: List[List[int]] = field(default_factory=list)
    closed: bool = True


@dataclass
class DemoResult:
    source: str
    view: str
    verdict: str                 # "OK(演示占位)" / "NG(演示占位)"
    score: float                 # 0~1，越大越像有缺陷（演示用）
    candidates: List[Candidate] = field(default_factory=list)
    length_px: Optional[float] = None
    width_px: Optional[float] = None
    length_mm: Optional[float] = None
    yolo_note: str = ""
    images: Dict[str, np.ndarray] = field(default_factory=dict)  # 中间结果图


# ---------------------------------------------------------------------------
# 传统算法：缺陷候选（黑帽/顶帽）
# ---------------------------------------------------------------------------
def defect_response(gray_eq: np.ndarray, roi: np.ndarray, ksize: int) -> Tuple[np.ndarray, np.ndarray]:
    """
    黑帽 = 闭运算 - 原图：突出比周围暗的小区域（砂眼、孔洞、暗划伤）
    顶帽 = 原图 - 开运算：突出比周围亮的小区域（亮划伤、反光点）
    返回 (暗缺陷响应, 亮缺陷响应)，ROI 之外置 0。
    """
    k = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (ksize, ksize))
    blackhat = cv2.morphologyEx(gray_eq, cv2.MORPH_BLACKHAT, k)
    tophat = cv2.morphologyEx(gray_eq, cv2.MORPH_TOPHAT, k)
    blackhat = cv2.bitwise_and(blackhat, blackhat, mask=roi)
    tophat = cv2.bitwise_and(tophat, tophat, mask=roi)
    return blackhat, tophat


def extract_candidates(
    dark: np.ndarray, bright: np.ndarray, roi: np.ndarray, min_area: int, k_sigma: float
) -> Tuple[List[Candidate], np.ndarray]:
    """对响应图做自适应阈值 + 连通域，得到候选框。阈值 = ROI 内均值 + k_sigma × 标准差。"""
    candidates: List[Candidate] = []
    mask_all = np.zeros_like(dark)
    roi_vals_d = dark[roi > 0]
    roi_vals_b = bright[roi > 0]
    if roi_vals_d.size == 0:
        return candidates, mask_all

    for resp, kind in ((dark, "暗斑(砂眼/孔洞类)"), (bright, "亮纹(划伤/反光类)")):
        vals = resp[roi > 0].astype(np.float32)
        thr = float(vals.mean() + k_sigma * vals.std())
        thr = max(thr, 12.0)  # 最低阈值，避免把噪声全框出来
        binary = np.where(resp >= thr, 255, 0).astype(np.uint8)
        binary = cv2.morphologyEx(binary, cv2.MORPH_OPEN, np.ones((3, 3), np.uint8))
        # 把同一条划伤被断开的小段连起来
        binary = cv2.morphologyEx(binary, cv2.MORPH_CLOSE, np.ones((9, 9), np.uint8))
        n, labels, stats, _ = cv2.connectedComponentsWithStats(binary, connectivity=8)
        for i in range(1, n):
            area = int(stats[i, cv2.CC_STAT_AREA])
            if area < min_area:
                continue
            x, y = int(stats[i, cv2.CC_STAT_LEFT]), int(stats[i, cv2.CC_STAT_TOP])
            w, h = int(stats[i, cv2.CC_STAT_WIDTH]), int(stats[i, cv2.CC_STAT_HEIGHT])
            component = (labels[y:y+h, x:x+w] == i).astype(np.uint8)
            strength = float(cv2.minMaxLoc(resp[y:y+h, x:x+w], mask=component)[1])
            contours, _ = cv2.findContours(component, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE,
                                           offset=(x, y))
            outline = cv2.approxPolyDP(max(contours, key=cv2.contourArea), 0.7, True)
            candidates.append(Candidate(x, y, w, h, area, kind, strength, outline.reshape(-1, 2).tolist()))
            mask_all[labels == i] = 255
    # 按强度从大到小
    candidates.sort(key=lambda c: c.strength, reverse=True)
    return candidates, mask_all


# ---------------------------------------------------------------------------
# 传统算法：长度测量（像素）
# ---------------------------------------------------------------------------
def measure_length(fg: np.ndarray, view: str) -> Tuple[Optional[float], Optional[float], Optional[np.ndarray]]:
    """
    用最小外接旋转矩形估计壳体的长、宽（像素）。
    侧面：长边 = 壳体长度；口部：长/宽接近直径。
    换算成毫米需要像素当量（mm/px），由标定得到，见 --mm-per-px。
    """
    contours, _ = cv2.findContours(fg, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    if not contours:
        return None, None, None
    c = max(contours, key=cv2.contourArea)
    rect = cv2.minAreaRect(c)
    (rw, rh) = rect[1]
    length_px, width_px = float(max(rw, rh)), float(min(rw, rh))
    box = cv2.boxPoints(rect).astype(np.int32)
    return length_px, width_px, box


# ---------------------------------------------------------------------------
# 可选：Ultralytics YOLO（只有 models/ 里放了本地权重才运行，绝不联网下载）
# ---------------------------------------------------------------------------
def find_local_yolo_weights() -> Optional[Path]:
    models_dir = PROJECT_ROOT / "models"
    pts = sorted(models_dir.glob("*.pt")) if models_dir.exists() else []
    return pts[0] if pts else None


def try_yolo(img_bgr: np.ndarray) -> Tuple[str, List[Tuple[int, int, int, int, str, float]]]:
    weights = find_local_yolo_weights()
    if weights is None:
        return "YOLO：models/ 下没有本地权重，已跳过（本演示不联网下载）", []
    try:
        from ultralytics import YOLO  # noqa: WPS433
    except Exception as e:  # 未安装
        return f"YOLO：未安装 ultralytics（{e.__class__.__name__}），已跳过", []
    try:
        model = YOLO(str(weights))
        res = model.predict(img_bgr, verbose=False)[0]
        boxes = []
        names = res.names
        for b in res.boxes:
            x1, y1, x2, y2 = [int(v) for v in b.xyxy[0].tolist()]
            cls = names.get(int(b.cls[0]), str(int(b.cls[0]))) if isinstance(names, dict) else str(int(b.cls[0]))
            boxes.append((x1, y1, x2 - x1, y2 - y1, cls, float(b.conf[0])))
        return f"YOLO：使用本地权重 {weights.name}，检出 {len(boxes)} 个框", boxes
    except Exception as e:
        return f"YOLO：运行失败（{e.__class__.__name__}: {e}），已跳过", []


# ---------------------------------------------------------------------------
# 主流程
# ---------------------------------------------------------------------------
# ---------------------------------------------------------------------------
# 传统算法：口部边缘毛边（外轮廓偏离拟合圆/椭圆的位置）
# ---------------------------------------------------------------------------
def edge_burr_candidates(fg: np.ndarray, min_dev_px: float = 6.0) -> List[Candidate]:
    """
    对口部视图：把外轮廓拟合成椭圆，找轮廓明显偏离椭圆的连续区段 → 毛边/缺口候选。
    只是几何上的粗略判断，演示占位。
    """
    contours, _ = cv2.findContours(fg, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)
    if not contours:
        return []
    c = max(contours, key=cv2.contourArea)
    if len(c) < 20:
        return []
    ellipse = cv2.fitEllipse(c)
    (cx, cy), (d1, d2), ang = ellipse
    a, b = d1 / 2.0, d2 / 2.0
    th = np.deg2rad(ang)
    pts = c[:, 0, :].astype(np.float32)
    dx, dy = pts[:, 0] - cx, pts[:, 1] - cy
    # 旋转到椭圆坐标系
    xr = dx * np.cos(th) + dy * np.sin(th)
    yr = -dx * np.sin(th) + dy * np.cos(th)
    rho = np.sqrt((xr / a) ** 2 + (yr / b) ** 2)  # =1 在椭圆上
    dev_px = (rho - 1.0) * (a + b) / 2.0           # 近似换算成像素偏差
    flag = np.abs(dev_px) >= min_dev_px
    out: List[Candidate] = []
    n = len(flag)
    if not flag.any():
        return out
    # 连续区段（轮廓是闭合的，处理首尾相连）
    idx = np.where(flag)[0]
    groups: List[List[int]] = []
    cur = [int(idx[0])]
    for i in idx[1:]:
        if i == cur[-1] + 1:
            cur.append(int(i))
        else:
            groups.append(cur)
            cur = [int(i)]
    groups.append(cur)
    if len(groups) > 1 and groups[0][0] == 0 and groups[-1][-1] == n - 1:
        groups[0] = groups[-1] + groups[0]
        groups.pop()
    for g in groups:
        if len(g) < 5:
            continue
        gp = pts[g]
        x, y = int(gp[:, 0].min()), int(gp[:, 1].min())
        w, h = int(gp[:, 0].max()) - x + 1, int(gp[:, 1].max()) - y + 1
        pad = 6
        x, y = max(0, x - pad), max(0, y - pad)
        strength = float(min(255.0, np.abs(dev_px[g]).max() * 8))
        closed = len(g) == n
        outline = cv2.approxPolyDP(gp, 0.7, closed).reshape(-1, 2).astype(int).tolist()
        out.append(Candidate(x, y, w + 2 * pad, h + 2 * pad, len(g),
                             "边缘毛边/缺口(轮廓偏离)", strength, outline, closed))
    return out


def analyze_image(
    img_bgr: np.ndarray,
    source_name: str = "image",
    mm_per_px: Optional[float] = None,
    max_side: int = 1600,
    use_yolo: bool = True,
    min_area: int = 12,
    k_sigma: float = 4.0,
) -> DemoResult:
    img, _ = resize_long_side(img_bgr, max_side)
    gray = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
    view = guess_view(Path(source_name), gray)

    # 1) 预处理：对比度增强（CLAHE）+ 轻微去噪
    clahe = cv2.createCLAHE(clipLimit=2.0, tileGridSize=(8, 8))
    gray_eq = clahe.apply(gray)
    gray_blur = cv2.GaussianBlur(gray_eq, (3, 3), 0)

    # 2) 前景与 ROI（ROI = 前景向内收缩，去掉壳体边缘的强轮廓，避免边缘被当成缺陷）
    fg = _foreground_mask(gray)
    erode_px = int(np.clip(min(gray.shape) * 0.006, 4, 10))  # 只去掉壳体最外缘，保留边缘毛边
    k_er = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (erode_px * 2 + 1, erode_px * 2 + 1))
    roi = cv2.erode(fg, k_er)
    if cv2.countNonZero(roi) < 100:  # 分割失败时退回整图
        roi = np.full_like(gray, 255)

    # 3) 边缘图（仅用于展示预处理效果）
    edges = cv2.Canny(gray_blur, 50, 150)

    # 4) 缺陷候选：黑帽/顶帽
    ksize = 21 if view == "side" else 31
    dark, bright = defect_response(gray_blur, roi, ksize)
    candidates, cand_mask = extract_candidates(dark, bright, roi, min_area=min_area, k_sigma=k_sigma)
    if view == "mouth":
        candidates.extend(edge_burr_candidates(fg))
        candidates.sort(key=lambda c: c.strength, reverse=True)

    # 5) 得分图：暗/亮响应取较大值，归一化后做伪彩色
    resp = np.maximum(dark, bright)
    score_map = cv2.normalize(resp, None, 0, 255, cv2.NORM_MINMAX).astype(np.uint8)
    heat = cv2.applyColorMap(score_map, cv2.COLORMAP_JET)
    heat_overlay = cv2.addWeighted(img, 0.55, heat, 0.45, 0)

    # 6) 长度测量（像素；给了 mm/px 才换算毫米）
    length_px, width_px, box = measure_length(fg, view)

    # 7) 可选 YOLO（只用本地权重）
    yolo_note, yolo_boxes = ("YOLO：未启用", [])
    if use_yolo:
        yolo_note, yolo_boxes = try_yolo(img)

    # 8) 演示占位判决：候选区域的面积占比 + 最强响应
    roi_area = max(1, cv2.countNonZero(roi))
    cand_area = int(cv2.countNonZero(cand_mask))
    area_ratio = cand_area / roi_area
    max_strength = max((c.strength for c in candidates), default=0.0) / 255.0
    score = float(min(1.0, 0.6 * min(1.0, area_ratio / 0.01) + 0.4 * max_strength))
    verdict = "NG(演示占位)" if (len(candidates) > 0 and score >= 0.35) else "OK(演示占位)"

    # 9) 画结果图
    annotated = img.copy()
    # 前景轮廓（青色）
    contours, _ = cv2.findContours(fg, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    cv2.drawContours(annotated, contours, -1, (255, 255, 0), 2)
    if box is not None:
        cv2.polylines(annotated, [box], True, (255, 0, 255), 2)
    # 红线贴合候选区域，口沿异常仅描出偏离段
    texts = []
    for idx, c in enumerate(candidates[:50], start=1):
        color = (36, 36, 245)
        if c.outline:
            cv2.polylines(annotated, [np.asarray(c.outline, dtype=np.int32)], c.closed,
                          color, 2, cv2.LINE_AA)
        texts.append((str(idx), (c.x, max(0, c.y - 20)), 18, color))
    for (x, y, w, h, cls, conf) in yolo_boxes:
        cv2.rectangle(annotated, (x, y), (x + w, y + h), (0, 255, 0), 2)
        texts.append((f"YOLO {cls} {conf:.2f}", (x, max(0, y - 22)), 18, (0, 255, 0)))

    # 顶部信息条
    bar_h = 110
    canvas = np.zeros((annotated.shape[0] + bar_h, annotated.shape[1], 3), dtype=np.uint8)
    canvas[bar_h:] = annotated
    view_cn = "口部" if view == "mouth" else "侧面"
    v_color = (0, 0, 255) if verdict.startswith("NG") else (0, 200, 0)
    line2 = f"视图: {view_cn}    候选缺陷: {len(candidates)} 个    演示得分: {score:.2f}"
    if length_px is not None:
        if mm_per_px:
            line3 = f"外形尺寸(旋转外接矩形): 长 {length_px * mm_per_px:.2f} mm, 宽 {width_px * mm_per_px:.2f} mm  (mm/px={mm_per_px})"
        else:
            line3 = f"外形尺寸(旋转外接矩形): 长 {length_px:.1f} px, 宽 {width_px:.1f} px  (未标定，无法换算 mm)"
    else:
        line3 = "外形尺寸: 未找到壳体轮廓"
    header_items = [
        (f"结果: {verdict}", (12, 6), 30, v_color),
        (line2, (12, 44), 20, (255, 255, 255)),
        (line3, (12, 72), 20, (255, 255, 255)),
    ]
    canvas = draw_texts(canvas, header_items + [(t, (x, y + bar_h), s, c) for t, (x, y), s, c in texts])
    # 底部占位说明
    canvas = draw_texts(canvas, [(PLACEHOLDER_LABEL, (12, canvas.shape[0] - 30), 20, (0, 255, 255))])

    result = DemoResult(
        source=source_name,
        view=view,
        verdict=verdict,
        score=score,
        candidates=candidates,
        length_px=length_px,
        width_px=width_px,
        length_mm=(length_px * mm_per_px) if (length_px is not None and mm_per_px) else None,
        yolo_note=yolo_note,
    )
    result.images = {
        "gray": gray,
        "contrast": gray_eq,
        "edges": edges,
        "foreground": fg,
        "score_map": score_map,
        "heatmap": heat_overlay,
        "annotated": canvas,
    }
    return result


def result_to_text(r: DemoResult, mm_per_px: Optional[float] = None) -> str:
    view_cn = "口部" if r.view == "mouth" else "侧面"
    lines = [
        f"图片: {r.source}",
        f"视图: {view_cn}",
        f"结果: {r.verdict}",
        f"演示得分(0~1): {r.score:.3f}",
        f"候选缺陷数: {len(r.candidates)}",
    ]
    for i, c in enumerate(r.candidates[:20], start=1):
        size = f"{c.w}x{c.h}px"
        if mm_per_px:
            size += f" ({c.w * mm_per_px:.2f}x{c.h * mm_per_px:.2f}mm)"
        lines.append(f"  #{i} {c.kind} 位置=({c.x},{c.y}) 大小={size} 面积={c.area_px}px 强度={c.strength:.0f}")
    if r.length_px is not None:
        if mm_per_px:
            lines.append(f"外形长度: {r.length_px * mm_per_px:.3f} mm（宽 {r.width_px * mm_per_px:.3f} mm）")
        else:
            lines.append(f"外形长度: {r.length_px:.1f} px（宽 {r.width_px:.1f} px），未提供 --mm-per-px，无法换算毫米")
    lines.append(r.yolo_note)
    lines.append("")
    lines.append("说明：" + PLACEHOLDER_LABEL)
    return "\n".join(lines)
