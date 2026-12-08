#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
make_synthetic_samples.py — 生成两张【合成示意图】：电池壳侧面、口部。
只在用户原始照片缺失时用来让演示能跑起来；图上和 README 都注明“合成示意图”。
"""
import sys
from pathlib import Path

import cv2
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from vision_core import draw_texts, imwrite_unicode  # noqa: E402

OUT = Path(__file__).resolve().parent.parent / "data" / "samples"
rng = np.random.default_rng(7)


def metal_texture(h, w, base=150, noise=6):
    img = np.full((h, w), base, np.float32)
    # 横向渐变：圆柱体中间亮、上下边缘暗
    yy = np.linspace(-1, 1, h)[:, None]
    img += 45 * np.exp(-(yy ** 2) / 0.25) - 35 * (yy ** 2)
    img += rng.normal(0, noise, (h, w))
    # 拉丝纹理
    streaks = rng.normal(0, 3, (h, 1)) * np.ones((1, w))
    img += cv2.GaussianBlur(streaks.astype(np.float32), (1, 9), 0)
    return img


def side():
    H, W = 900, 1600
    bg = np.full((H, W), 28, np.float32) + rng.normal(0, 3, (H, W))
    x0, x1, y0, y1 = 180, 1420, 270, 640
    body = metal_texture(y1 - y0, x1 - x0)
    mask = np.zeros((H, W), np.uint8)
    cv2.rectangle(mask, (x0, y0), (x1, y1), 255, -1)
    # 右端圆弧（底部）
    cv2.ellipse(mask, (x1, (y0 + y1) // 2), (60, (y1 - y0) // 2), 0, -90, 90, 255, -1)
    cv2.ellipse(mask, (x0, (y0 + y1) // 2), (40, (y1 - y0) // 2), 0, 90, 270, 255, -1)
    img = bg.copy()
    tmp = bg.copy()
    tmp[y0:y1, x0:x1] = body
    img[mask > 0] = tmp[mask > 0]

    # 缺陷：砂眼/孔洞（暗斑，不同大小）
    for (cx, cy, r) in [(520, 420, 7), (860, 360, 5), (1100, 520, 9), (700, 560, 4)]:
        cv2.circle(img, (cx, cy), r, 70, -1, lineType=cv2.LINE_AA)
        cv2.circle(img, (cx + 1, cy + 1), max(1, r - 3), 45, -1, lineType=cv2.LINE_AA)
    # 划伤（细长暗线）
    cv2.line(img, (380, 470), (640, 495), 85, 3, lineType=cv2.LINE_AA)
    cv2.line(img, (950, 330), (1010, 335), 90, 2, lineType=cv2.LINE_AA)
    # 亮划伤
    cv2.line(img, (1180, 400), (1320, 380), 235, 2, lineType=cv2.LINE_AA)

    img = np.clip(img, 0, 255).astype(np.uint8)
    bgr = cv2.cvtColor(img, cv2.COLOR_GRAY2BGR)
    bgr = draw_texts(bgr, [("合成示意图（非用户原图）· 侧面", (20, 16), 34, (0, 255, 255))])
    imwrite_unicode(OUT / "sample_side.jpg", bgr)


def mouth():
    H = W = 1200
    bg = np.full((H, W), 25, np.float32) + rng.normal(0, 3, (H, W))
    c = (W // 2, H // 2)
    R_out, R_in = 470, 330
    yy, xx = np.mgrid[0:H, 0:W]
    rr = np.sqrt((xx - c[0]) ** 2 + (yy - c[1]) ** 2)
    img = bg.copy()
    # 口部端面：金属环
    ring = (rr <= R_out) & (rr >= R_in)
    tex = 165 + rng.normal(0, 5, (H, W)) + 25 * np.cos(np.arctan2(yy - c[1], xx - c[0]) * 2)
    img[ring] = tex[ring]
    # 内腔：暗
    inner = rr < R_in
    img[inner] = 40 + rng.normal(0, 3, (H, W))[inner]
    # 外缘倒角高光
    rim = (rr <= R_out) & (rr >= R_out - 18)
    img[rim] += 35

    # 口部毛边：外缘局部不规则凸起/缺口
    for ang in (35, 200):
        a = np.deg2rad(ang)
        px, py = int(c[0] + R_out * np.cos(a)), int(c[1] + R_out * np.sin(a))
        cv2.circle(img, (px, py), 16, 60, -1, lineType=cv2.LINE_AA)
    # 端面上的砂眼
    for (ang, rad, r) in ((110, 400, 8), (300, 380, 6)):
        a = np.deg2rad(ang)
        px, py = int(c[0] + rad * np.cos(a)), int(c[1] + rad * np.sin(a))
        cv2.circle(img, (px, py), r, 70, -1, lineType=cv2.LINE_AA)
    # 阔口拉横（横向划痕）
    cv2.line(img, (c[0] - 120, c[1] - 405), (c[0] + 60, c[1] - 395), 90, 4, lineType=cv2.LINE_AA)

    img = np.clip(img, 0, 255).astype(np.uint8)
    bgr = cv2.cvtColor(img, cv2.COLOR_GRAY2BGR)
    bgr = draw_texts(bgr, [("合成示意图（非用户原图）· 口部", (20, 16), 34, (0, 255, 255))])
    imwrite_unicode(OUT / "sample_mouth.jpg", bgr)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    side()
    mouth()
    print("已生成:", OUT / "sample_side.jpg", OUT / "sample_mouth.jpg")
