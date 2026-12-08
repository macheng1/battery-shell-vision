#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
02_ui_gradio.py — 简易网页界面：上传一张电池壳图片，或用浏览器摄像头拍照 → 显示标注结果 + OK/NG（演示占位）得分。

输入支持：
  - 上传图片（拖拽 / 选择文件）
  - 浏览器摄像头拍照（Gradio 的 webcam 来源，由浏览器通过 getUserMedia 调用摄像头，
    服务端不打开 /dev/video0，也不需要 OpenCV 采集摄像头）
  拍的是静态照片（单张抓拍），不做连续视频流检测。

用法：
  python scripts/02_ui_gradio.py
  python scripts/02_ui_gradio.py --port 7860 --share      # --share 会生成公网临时链接（一般不需要）

然后在本机浏览器打开 http://127.0.0.1:7860

使用浏览器摄像头：
  1. 在接有摄像头的那台电脑上打开 http://127.0.0.1:7860（localhost 下浏览器才允许免 HTTPS 调用摄像头；
     用 http://<IP>:7860 远程访问时，浏览器通常会拦截 getUserMedia，需要 HTTPS）。
  2. 浏览器弹出“是否允许使用摄像头”时选择允许。
  3. 输入框切换到摄像头（webcam）来源 → 点击拍照（capture）→ 点击「开始检测」。
  上传图片的方式仍然可用。

如果是远程服务器（没有桌面），在自己电脑浏览器打开 http://<服务器IP>:7860 ，并放行防火墙端口。
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

import cv2
import gradio as gr
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from vision_core import PROJECT_ROOT, analyze_image, imread_unicode, list_images, result_to_text  # noqa: E402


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
        gr.Markdown(
            "# 电池壳视觉检测 — 本地演示\n"
            "上传电池壳图片（侧面或口部），**或用浏览器摄像头拍照**：输入框右上角切换到摄像头图标，"
            "浏览器询问时允许使用摄像头，点击拍照，再点「开始检测」，"
            "查看预处理后的标注结果和 **OK/NG（演示占位）**。\n\n"
            "本页地址：`http://127.0.0.1:7860`。浏览器摄像头需要在**接有摄像头的这台电脑**上用 `localhost`/`127.0.0.1` 打开；"
            "通过 `http://<IP>:7860` 远程访问时，浏览器通常会禁止调用摄像头（需 HTTPS）。\n\n"
            "> 当前结果来自传统 OpenCV 方法（黑帽/顶帽 + 轮廓），**不是训练好的模型**，"
            "只用于确认软件链路能跑通。后续接入 Anomalib / YOLO 后替换判决逻辑。"
        )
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
