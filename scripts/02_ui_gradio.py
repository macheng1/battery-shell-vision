#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""浏览器摄像头双视图实时演示，以及上传/抓拍单图检测。"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

import cv2
import gradio as gr
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from vision_core import PROJECT_ROOT, analyze_image, list_images, result_to_text  # noqa: E402


from camera_api import routes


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
            gr.HTML('<iframe title="实时摄像头检测" src="/inspection/live" allow="camera" style="width:100%;height:800px;border:0"></iframe>')
        with gr.Tab("标注结果"):
            gr.HTML('<a href="/inspection/results" target="_top">打开本机最近一次检测的标注结果</a>')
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
    build_ui().launch(server_name=args.host, server_port=args.port, share=args.share, app_kwargs={"routes": routes})


if __name__ == "__main__":
    main()
