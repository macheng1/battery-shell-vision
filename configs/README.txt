configs/ — 训练配置目录（以后使用）
====================================

这里以后存放：

1) Anomalib 配置，例如 anomalib_efficientad.yaml / anomalib_patchcore.yaml
   - 数据路径：data/anomalib/
   - 模型：EfficientAd（快）或 PatchCore（准）
   - 图像尺寸、异常分数阈值

2) YOLO 数据集配置，例如 battery_shell.yaml
   示例内容：
     path: ../data/yolo
     train: images/train
     val: images/val
     names:
       0: sand_hole      # A1 砂眼/孔洞  0.3mm x 0.3mm
       1: scratch        # A2 划伤/磕碰伤 宽0.2mm 长0.5mm 以上
       2: mouth_burr     # A2 阔口拉横/毛边

3) 尺寸与判决参数，例如 thresholds.yaml
   - mm_per_px：像素当量（标定得到）
   - 各类缺陷的最小尺寸（mm）
   - OK/NG 判决阈值

目前演示脚本不读取这里的配置，仅作预留。
