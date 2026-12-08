#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
01_demo_infer.py — 离线演示：读取 data/samples/ 里的图片，输出预处理图、得分图、标注结果图。

特点：
  - 不需要 GPU，不需要训练好的模型，只用 OpenCV 传统方法（结果标注为「演示占位」）
  - 如果 models/ 目录里放了本地 YOLO 权重（*.pt），会额外跑一次 YOLO；没有就跳过，不会联网下载
  - 结果保存到 outputs/

用法：
  python scripts/01_demo_infer.py
  python scripts/01_demo_infer.py --input data/samples --output outputs
  python scripts/01_demo_infer.py --mm-per-px 0.02      # 标定后填像素当量，输出毫米
  python scripts/01_demo_infer.py --no-yolo
"""
from __future__ import annotations

import argparse
import csv
import json
import sys
from dataclasses import asdict
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from vision_core import (  # noqa: E402
    PROJECT_ROOT,
    analyze_image,
    imread_unicode,
    imwrite_unicode,
    list_images,
    result_to_text,
)


def parse_args() -> argparse.Namespace:
    p = argparse.ArgumentParser(description="电池壳视觉检测离线演示（传统 OpenCV，演示占位）")
    p.add_argument("--input", default=str(PROJECT_ROOT / "data" / "samples"), help="输入图片目录")
    p.add_argument("--output", default=str(PROJECT_ROOT / "outputs"), help="结果输出目录")
    p.add_argument("--mm-per-px", type=float, default=None, help="像素当量 mm/px（标定得到），不填则只输出像素")
    p.add_argument("--max-side", type=int, default=1600, help="处理前把长边缩放到不超过该值（加快 CPU 处理）")
    p.add_argument("--no-yolo", action="store_true", help="不尝试 YOLO")
    p.add_argument("--min-area", type=int, default=12, help="候选缺陷最小面积（像素）")
    p.add_argument("--k-sigma", type=float, default=4.0, help="自适应阈值系数：均值 + k×标准差，越大越不敏感")
    return p.parse_args()


def main() -> int:
    args = parse_args()
    in_dir, out_dir = Path(args.input), Path(args.output)
    out_dir.mkdir(parents=True, exist_ok=True)

    images = list_images(in_dir)
    if not images:
        print(f"[提示] {in_dir} 里没有图片。请把电池壳图片（jpg/png/bmp）放进去后重新运行。")
        return 1

    rows = []
    for path in images:
        img = imread_unicode(path)
        if img is None:
            print(f"[跳过] 无法读取: {path}")
            continue
        r = analyze_image(
            img,
            source_name=path.name,
            mm_per_px=args.mm_per_px,
            max_side=args.max_side,
            use_yolo=not args.no_yolo,
            min_area=args.min_area,
            k_sigma=args.k_sigma,
        )
        stem = path.stem
        saved = {}
        for key in ("gray", "contrast", "edges", "score_map", "heatmap", "annotated"):
            out_path = out_dir / f"{stem}_{key}.jpg"
            imwrite_unicode(out_path, r.images[key])
            saved[key] = str(out_path.relative_to(PROJECT_ROOT)) if out_path.is_relative_to(PROJECT_ROOT) else str(out_path)

        print("=" * 72)
        print(result_to_text(r, args.mm_per_px))
        print(f"结果图: {saved['annotated']}")

        rows.append({
            "image": path.name,
            "view": r.view,
            "verdict_placeholder": r.verdict,
            "demo_score": round(r.score, 4),
            "num_candidates": len(r.candidates),
            "length_px": None if r.length_px is None else round(r.length_px, 2),
            "width_px": None if r.width_px is None else round(r.width_px, 2),
            "length_mm": None if r.length_mm is None else round(r.length_mm, 3),
            "yolo": r.yolo_note,
            "candidates": [asdict(c) for c in r.candidates],
            "outputs": saved,
        })

    # 汇总：JSON + CSV
    (out_dir / "summary.json").write_text(json.dumps(rows, ensure_ascii=False, indent=2), encoding="utf-8")
    with open(out_dir / "summary.csv", "w", newline="", encoding="utf-8-sig") as f:
        w = csv.writer(f)
        w.writerow(["image", "view", "verdict_placeholder", "demo_score", "num_candidates",
                    "length_px", "width_px", "length_mm"])
        for row in rows:
            w.writerow([row[k] for k in ("image", "view", "verdict_placeholder", "demo_score",
                                         "num_candidates", "length_px", "width_px", "length_mm")])
    print("=" * 72)
    print(f"共处理 {len(rows)} 张图片，汇总: {out_dir / 'summary.json'} , {out_dir / 'summary.csv'}")
    print("注意：以上 OK/NG 为【演示占位】，由传统 OpenCV 方法给出，不是训练模型的结果。")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
