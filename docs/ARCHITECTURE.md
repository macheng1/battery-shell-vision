# 架构说明 — 7 号（AAA）电池壳工业视觉筛选（演示阶段）

> 版本：v0.1　|　日期：2026-12-08
> 关联：[PRD](PRD.md)　·　[需求规格](REQUIREMENTS.md)　·　[README](../README.md)

---

## 1. 数据流

```
  输入                         处理 (scripts/vision_core.py)                       输出
┌───────────────┐      ┌─────────────────────────────────────────────┐     ┌───────────────────────┐
│ 离线图片       │      │ 1. 读图、长边缩放到 ≤ max_side              │     │ outputs/*_gray.jpg     │
│ data/samples/  │─────▶│ 2. 判断视图：侧面 / 口部                    │────▶│ outputs/*_contrast.jpg │
│ 网页上传       │      │ 3. 预处理：CLAHE + 高斯去噪                 │     │ outputs/*_edges.jpg    │
│ 浏览器摄像头   │      │ 4. 前景分割 → ROI（向内收缩）               │     │ outputs/*_score_map.jpg│
│   拍照         │      │ 5. 黑帽/顶帽缺陷响应 → 候选框               │     │ outputs/*_heatmap.jpg  │
└───────────────┘      │    口部：轮廓偏离拟合椭圆 → 毛边候选        │     │ outputs/*_annotated.jpg│
                       │ 6. 得分图 / 热力图                          │     │ summary.json / .csv    │
                       │ 7. 外形长度（旋转外接矩形，px → mm 需标定）│     │ Gradio 页面：标注图、   │
                       │ 8. 可选：models/*.pt 本地 YOLO 推理         │     │   热力图、结果说明      │
                       │ 9. 演示占位判决 OK/NG（演示占位）          │     └───────────────────────┘
                       └─────────────────────────────────────────────┘
```

## 2. 模块职责

| 文件 | 职责 |
|---|---|
| `scripts/vision_core.py` | 公共算法与工具：读/写图（中文路径）、中文字体绘制、视图判断、前景分割、缺陷响应与候选提取、口部毛边候选、长度测量、可选本地 YOLO、演示占位判决、结果图与文字说明 |
| `scripts/01_demo_infer.py` | 命令行离线批量演示：遍历输入目录 → 调用 `analyze_image` → 保存结果图与 `summary.json/csv` |
| `scripts/02_ui_gradio.py` | Gradio 网页界面（默认 `0.0.0.0:7860`）：上传 / 浏览器摄像头拍照 → 标注结果、热力图、结果说明 |
| `scripts/00_check_env.py` | 环境检查：系统、Python 版本、依赖、CUDA、样例图片、中文字体 |
| `scripts/install_centos8.sh` | CentOS 8 安装：dnf 基础包、Miniconda、conda 环境 `battery-vision`，或 `--pip-only` 建 `.venv`；默认国内镜像 |
| `scripts/make_synthetic_samples.py` | 生成 `data/samples/` 的合成示意图（原图缺失时使用） |
| `data/samples/` | 待检测图片 |
| `configs/` | 预留：Anomalib / YOLO 训练配置、尺寸与判决阈值 |
| `models/` | 预留：训练好的模型权重（`*.pt`、`*.ckpt`） |
| `outputs/` | 演示结果输出（仓库中只保留 `.gitkeep`） |

## 3. 演示占位判决逻辑

1. 黑帽/顶帽响应在 ROI 内按「均值 + k×标准差」（`--k-sigma`，默认 4.0）阈值提取候选区域，面积小于 `--min-area` 的丢弃。
2. 演示得分 = 候选面积占比项 + 最强响应项的加权组合（0~1）。
3. 有候选且得分 ≥0.35 → `NG(演示占位)`，否则 `OK(演示占位)`。
4. 该逻辑不区分缺陷类型、不按物理尺寸过滤，**不能用于 98% / 2% 验收**。

## 4. 部署视图（当前）

```
浏览器（用户电脑） ──HTTP:7860──▶ 阿里云安全组 ──▶ 宝塔防火墙 ──▶ Gradio (scripts/02_ui_gradio.py)
                                                          CentOS 8, /www/wwwroot/battery-shell-vision-centos8
                                                          Python ≥3.10：/root/miniconda3 的 battery-vision 环境 或 .venv
```
- 两层防火墙需分别放行 TCP 7860。
- 浏览器摄像头只能在 localhost 或 HTTPS 下使用。
- Gradio 在前台终端运行，终端关闭服务停止。

## 5. 后续扩展点

| 扩展点 | 做法 |
|---|---|
| 模型推理 | 在 `vision_core.py` 中把「缺陷响应 → 候选」替换/并联为 Anomalib、YOLO 推理，保持 `DemoResult` 输出结构不变 |
| Anomalib | 数据放 `data/anomalib/train/good`、`test/good`、`test/defect`；配置放 `configs/`；模型放 `models/` |
| YOLO | 标注数据放 `data/yolo/`；数据集配置 `configs/battery_shell.yaml`（类别：sand_hole、scratch、mouth_burr）；权重 `models/best.pt` |
| 尺寸过滤 | `configs/thresholds.yaml`：`mm_per_px`、A1 0.3×0.3 mm、A2 宽 0.2 mm / 长 0.5 mm |
| 相机接入 | 新增采集模块（工业相机 SDK / GigE Vision），输出 BGR 图像交给 `analyze_image` |
| PLC / 气动剔除 | 新增通讯模块（如 Modbus TCP 等，按现场 PLC 选型），把 OK/NG 信号写给 PLC |
| 常驻服务 | systemd / nohup 托管 Gradio，或反向代理 + HTTPS（启用远程摄像头需要 HTTPS） |
| 评估 | 新增评估脚本：用黄金样件统计检出率、误剔率、长度误差 |
