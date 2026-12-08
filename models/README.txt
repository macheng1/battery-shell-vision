models/ — 模型权重目录
======================

把训练好的模型放到这里，例如：
  best.pt              YOLO 训练结果
  anomalib_model.ckpt  Anomalib 训练结果

scripts/01_demo_infer.py 和 scripts/02_ui_gradio.py 只有在这里发现 *.pt 时才会运行 YOLO，
不会联网下载任何权重。
