# 需求规格 — 7 号（AAA）电池壳工业视觉筛选

> 版本：v0.1　|　日期：2026-12-08
> 关联：[PRD](PRD.md)　·　[架构](ARCHITECTURE.md)　·　[安装与运行 README](../README.md)

---

## 1. 缺陷与测量规格

| 编号 | 项目 | 规格 | 缺陷占比参考 | 当前演示能力 |
|---|---|---|---|---|
| A1 | 砂眼 / 孔洞 | **0.3 mm × 0.3 mm** | 约 1% | 黑帽响应可标出「暗斑」候选框（演示占位，未按尺寸过滤） |
| A2 | 划伤、磕碰、阔口拉横、毛边 | **宽 ≥0.2 mm、长 ≥0.5 mm** | 约各 1%（括在前三项缺陷中） | 顶帽 / 黑帽响应标出亮纹、暗纹；口部轮廓偏离拟合椭圆标出边缘毛边候选（演示占位） |
| A3 | 长度测量精度 | **0.1 mm** | — | 最小外接旋转矩形给出像素长度；给定 `--mm-per-px` 后换算毫米，精度未验证 |

> 需求原文中“前三项缺陷约各占 1%”按项目背景记录在此，作为数据配比与产线统计参考。

### 判决指标

| 指标 | 目标 |
|---|---|
| 检出率 | ≥98% |
| 误剔率 | ≤2% |
| 剔除方式 | 在线气动剔除（PLC 控制） |

**演示占位声明**：当前 OK/NG 由传统 OpenCV 方法给出（候选面积占比 + 最强响应，得分 ≥0.35 判 NG），仅用于验证软件链路，**不能作为上述指标的验收依据**。

## 2. 输入 / 输出

### 2.1 输入

| 输入 | 方式 | 说明 |
|---|---|---|
| 离线图片 | `data/samples/` 或 `--input` 指定目录 | jpg / jpeg / png / bmp / tif；文件名含 side/侧 → 侧面，含 mouth/口/top → 口部 |
| 网页上传 | Gradio 图片框（上传） | 浏览器上传单张图 |
| 浏览器摄像头 | Gradio 图片框（webcam 来源）拍照 | 单张静态抓拍；浏览器仅在 localhost 或 HTTPS 下允许调用摄像头 |
| 像素当量 | `--mm-per-px` / 网页数字框 | 标定后填写，0 = 不换算 |

### 2.2 输出

| 输出 | 位置 | 说明 |
|---|---|---|
| 灰度 / 对比度 / 边缘图 | `outputs/*_gray.jpg`、`*_contrast.jpg`、`*_edges.jpg` | 预处理过程图 |
| 得分图 / 热力图 | `outputs/*_score_map.jpg`、`*_heatmap.jpg` | 缺陷响应强度 |
| 标注结果图 | `outputs/*_annotated.jpg` | 候选框、外形轮廓、长度、OK/NG（演示占位） |
| 汇总 | `outputs/summary.json`、`summary.csv` | 每张图的判决、得分、候选数、长度 |
| 网页结果 | Gradio 页面 | 标注结果、热力图、结果说明文字 |

## 3. 接口假设（产线阶段，当前为模拟）

| 接口 | 假设 | 当前状态 |
|---|---|---|
| 工业相机 | 侧面 + 口部两路或多工位；分辨率需满足 0.2 mm 缺陷至少占若干像素 | **模拟**：用离线图片 / 浏览器摄像头 |
| 触发 | 工件到位触发拍照，或连续采集按帧处理 | 未实现 |
| 光源 | 稳定、可重复的照明（同轴光 / 环形光等，按壳体反光情况选型） | 未实现 |
| PLC | 视觉软件输出 OK/NG（及缺陷类型），PLC 控制气动剔除机构按时序剔除 | **模拟**：仅在图上/文本中给出 OK/NG |
| 标定 | 用标定板或标准件求出 `mm/px` | 手动填写 `mm/px` |

## 4. 环境约束

| 项目 | 要求 |
|---|---|
| 操作系统 | CentOS 8（已停止维护，dnf 源可换 vault / 阿里云 vault 镜像）；兼容 Rocky / AlmaLinux 8 |
| Python | **≥3.10**（系统自带 3.6 会报 `SyntaxError: future feature annotations is not defined`） |
| Python 环境 | Miniconda（root 用户在 `/root/miniconda3`）建 `battery-vision` 环境；或 `bash scripts/install_centos8.sh --pip-only` 建项目 `.venv` |
| 镜像 | 默认国内镜像（清华 / 阿里云 / 中科大 / 南大），海外可加 `--intl` |
| 依赖 | 演示最小：`opencv-python-headless`、`numpy`、`pillow`、`gradio>=4.0,<6`；训练阶段：`torch`、`anomalib`、`ultralytics` |
| 端口 | Gradio **7860**；**宝塔防火墙**与**阿里云安全组**是两层，需**分别**放行 TCP 7860 |
| 硬件 | 演示 2 核 4 GB 可运行；训练建议 GPU |
| 中文字体 | 结果图中文需 `google-noto-sans-cjk-ttc-fonts`，或 `BV_CJK_FONT` 指定 |

## 5. 安装与运行验收清单

### 5.1 安装

- [ ] 进入项目目录：`cd /www/wwwroot/battery-shell-vision-centos8`（或本地克隆目录）
- [ ] 执行安装：`bash scripts/install_centos8.sh --cpu-torch`，或 conda 卡住时 `bash scripts/install_centos8.sh --pip-only`
- [ ] 激活环境：`conda activate battery-vision`，或 `source .venv/bin/activate`
- [ ] `python --version` 显示 ≥3.10
- [ ] `python scripts/00_check_env.py`：OpenCV、NumPy 为 [OK]，找到样例图片

### 5.2 离线演示

- [ ] `python scripts/01_demo_infer.py` 正常结束
- [ ] `outputs/` 生成 `*_annotated.jpg`、`*_heatmap.jpg` 等结果图与 `summary.json` / `summary.csv`
- [ ] 结果图上有「演示占位」标注

### 5.3 网页演示

- [ ] `python scripts/02_ui_gradio.py --host 0.0.0.0 --port 7860` 打印 `Running on local URL: http://0.0.0.0:7860`
- [ ] 另开终端 `ss -lntp | grep 7860` 能看到 python 监听
- [ ] 服务器本机 `curl -I http://127.0.0.1:7860` 返回 200（或 302）
- [ ] 宝塔 → 安全：已放行 7860/TCP
- [ ] 阿里云安全组：已放行 7860/TCP
- [ ] 外网浏览器打开 `http://<服务器IP>:7860`，上传图片 → 「开始检测」→ 显示标注结果、热力图、OK/NG（演示占位）
- [ ] 摄像头：在接有摄像头的电脑上用 `http://127.0.0.1:7860` 打开，允许摄像头后拍照检测
- [ ] 长时间运行：启动窗口保持打开；关闭终端会导致服务停止（如需常驻可后续用 nohup / systemd）

### 5.4 算法阶段验收（后续）

- [ ] Anomalib 模型在 NG 测试集上统计检出率 / 误剔率
- [ ] YOLO 模型输出缺陷类别与框，并按 `mm/px` 换算尺寸，按 A1/A2 标准过滤
- [ ] 长度测量与标准件比对，验证 0.1 mm 精度
- [ ] 黄金样件验证：检出率 ≥98%、误剔率 ≤2%
- [ ] 与 PLC 联调气动剔除
