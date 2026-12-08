data/samples/ — 待检测图片目录
================================

请把你的电池壳图片放在这里（支持 jpg / jpeg / png / bmp / tif）。

建议命名：
  sample_side_*.jpg    侧面图
  sample_mouth_*.jpg   口部图
文件名里含 side/侧 → 按侧面处理；含 mouth/口/top → 按口部处理；
否则程序按外形长宽比粗略判断。

当前目录里的 sample_side.jpg 和 sample_mouth.jpg 是【合成示意图】，
不是你之前上传的原图（打包时原图在服务器上已不存在）。
它们只用来确认软件能跑通，请用你自己的真实照片替换。

以后训练时建议另外建目录：
  data/anomalib/train/good/     OK 图（Anomalib 训练）
  data/anomalib/test/good/      OK 图（测试）
  data/anomalib/test/defect/    NG 图（测试）
  data/yolo/images/  data/yolo/labels/   YOLO 标注数据
