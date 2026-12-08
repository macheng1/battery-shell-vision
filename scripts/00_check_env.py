#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
00_check_env.py — 检查本机环境：Python 版本、OpenCV、PyTorch（是否有 CUDA GPU）、其余依赖。

用法：
  python scripts/00_check_env.py
"""
from __future__ import annotations

import importlib
import platform
import sys
from pathlib import Path


def show(name: str, module_name: str) -> bool:
    try:
        m = importlib.import_module(module_name)
        ver = getattr(m, "__version__", "已安装(版本未知)")
        print(f"  [OK]   {name:<22} {ver}")
        return True
    except Exception as e:
        print(f"  [缺失] {name:<22} ({e.__class__.__name__}: {e})")
        return False


def main() -> int:
    print("=" * 60)
    print("电池壳视觉检测 — 环境检查")
    print("=" * 60)
    print(f"操作系统 : {platform.platform()}")
    try:
        osr = Path("/etc/os-release").read_text(encoding="utf-8")
        pretty = [l for l in osr.splitlines() if l.startswith("PRETTY_NAME=")]
        if pretty:
            print(f"发行版   : {pretty[0].split('=', 1)[1].strip(chr(34))}")
    except Exception:
        pass
    print(f"Python   : {sys.version.split()[0]}  ({sys.executable})")
    if sys.version_info < (3, 9):
        print("  [警告] Python 版本偏低，建议用 Miniconda 建 Python 3.10 环境 battery-vision")

    print("\n依赖库：")
    ok_cv = show("OpenCV (cv2)", "cv2")
    ok_np = show("NumPy", "numpy")
    show("Pillow", "PIL")
    ok_torch = show("PyTorch", "torch")
    show("Ultralytics (YOLO)", "ultralytics")
    show("Anomalib", "anomalib")
    show("Gradio", "gradio")

    print("\nGPU：")
    if ok_torch:
        import torch
        if torch.cuda.is_available():
            print(f"  [OK]   CUDA 可用，GPU: {torch.cuda.get_device_name(0)}，CUDA 版本: {torch.version.cuda}")
        else:
            print("  [信息] CUDA 不可用，将使用 CPU。第一次演示用 CPU 完全可以。")
    else:
        print("  [信息] 未安装 PyTorch；传统 OpenCV 演示不需要它，训练 Anomalib/YOLO 才需要。")

    root = Path(__file__).resolve().parent.parent
    samples = sorted(p.name for p in (root / "data" / "samples").glob("*") if p.suffix.lower() in
                     {".jpg", ".jpeg", ".png", ".bmp", ".tif", ".tiff"})
    print(f"\n样例图片 : {len(samples)} 张  {samples}")

    print("\n中文字体（结果图上显示中文需要）：")
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    try:
        from vision_core import find_cjk_font
        f = find_cjk_font()
        print(f"  {'[OK]   ' + f if f else '[缺失] 未找到中文字体，可执行: sudo dnf install -y google-noto-sans-cjk-ttc-fonts'}")
    except Exception as e:
        print(f"  [跳过] {e}")

    print("\n结论：")
    if ok_cv and ok_np:
        print("  OpenCV 演示可以运行：python scripts/01_demo_infer.py")
    else:
        print("  基础依赖缺失，请先执行：pip install -r requirements.txt")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
