# 7 号（AAA）电池壳工业视觉筛选 — CentOS 8 演示包

本项目是 **7 号（AAA）电池壳工业视觉筛选** 的软件原型：在 **CentOS 8** 服务器上先把“读图 → 预处理 → 标注结果 + OK/NG”这条链路跑通。
输入为 **离线图片** 或 **浏览器摄像头拍照**（网页界面 Gradio，端口 **7860**），输出标注结果图、热力图、候选缺陷框、外形长度和 OK/NG。
相机与 PLC（在线气动剔除）在当前阶段以**模拟**方式处理；当前算法是传统 **OpenCV 演示占位**，正式算法路线：**Anomalib → YOLO → 产线集成**。

`desktop/` 是另建的 **C++ / Qt** 工控桌面框架（采集、算法、判决、PLC、HMI、追溯的接口桩）。它不改变本页 Python 脚本。构建与限制见 [desktop/README.md](desktop/README.md)。

## 文档索引

| 文档 | 内容 |
|---|---|
| [docs/PRD.md](docs/PRD.md) | 产品需求文档：背景、目标用户、范围 / 非范围、功能与非功能需求、验收指标、阶段规划 |
| [docs/REQUIREMENTS.md](docs/REQUIREMENTS.md) | 需求规格：缺陷表（A1/A2/A3）、输入输出、接口假设、环境约束、安装与运行验收清单 |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | 架构说明：数据流、模块职责、部署视图、后续扩展点 |
| [README.md](README.md) | 本文件：安装、运行、常见问题 |
| [desktop/README.md](desktop/README.md) | C++ / Qt 桌面框架：Windows 构建、分层桩接口。不替代本页的 Python 演示 |

> **演示占位 ≠ 验收**：当前所有 OK/NG 都来自传统 OpenCV 方法，统一标注「演示占位」，
> **不能作为检出率 ≥98% / 误剔率 ≤2% 的验收依据**。目标缺陷规格：A1 砂眼/孔洞 0.3 mm × 0.3 mm；
> A2 划伤、磕碰、阔口拉横、毛边 宽 ≥0.2 mm、长 ≥0.5 mm；A3 长度测量精度 0.1 mm。

> **许可证：待定**（内部演示，尚未确定开源许可证；依赖组件许可见文末「许可证说明」）。

---

## 安装包说明

本安装包用于在 **CentOS 8** 本机上先把“视觉识别分析软件”跑通：
读取电池壳图片 → OpenCV 预处理 → 输出标注结果图、得分图（热力图）、OK/NG（**演示占位**）。
不需要相机、PLC、GPU，也不需要训练好的模型。

> **重要说明**
> - 当前演示用的是 **传统 OpenCV 方法**（对比度增强、黑帽/顶帽、轮廓分析），所有 OK/NG 都标注为「演示占位」，
>   **不能作为检出率 ≥98% / 误剔率 ≤2% 的验收依据**。
> - 后续真正的算法路线：先用 **Anomalib**（只用 OK 图训练的异常检测），再在有标注缺陷后用 **Ultralytics YOLO** 做检测/分割。
> - `data/samples/` 里的 `sample_side.jpg`、`sample_mouth.jpg` 是 **合成示意图**（图上已标注“合成示意图（非用户原图）”），
>   因为打包时你之前上传的两张电池壳原图在服务器上已不存在。请把你自己的电池壳照片放进 `data/samples/` 替换或补充。

---

## 1. 目录结构

```
battery-shell-vision-centos8/
├── README.md                  本说明
├── docs/                      项目文档（PRD / 需求规格 / 架构）
│   ├── PRD.md
│   ├── REQUIREMENTS.md
│   └── ARCHITECTURE.md
├── .gitignore                 Git 忽略规则
├── requirements.txt           Python 依赖
├── scripts/
│   ├── install_centos8.sh     一键安装脚本（dnf + Miniconda + conda 环境 + pip）
│   ├── 00_check_env.py        环境检查（Python、OpenCV、PyTorch/CUDA、中文字体…）
│   ├── 01_demo_infer.py       离线演示：批量处理 data/samples/，结果存到 outputs/
│   ├── 02_ui_gradio.py        网页界面：上传/摄像头拍照 → 标注结果 + OK/NG（演示占位）
│   ├── vision_core.py         公共算法模块（传统 OpenCV，演示占位）
│   └── make_synthetic_samples.py  重新生成合成示意图（一般不用）
├── data/samples/              放待检测图片（OK/NG 都可）
├── configs/                   以后放 Anomalib / YOLO 训练配置
├── models/                    以后放训练好的模型权重（*.pt 等）
└── outputs/                   演示结果输出
```

---

## 2. 关于 CentOS 8

- **CentOS Linux 8 已于 2021-12-31 停止维护**，官方软件源已下线。如果 `dnf` 报错找不到软件源，把源切换到 `vault.centos.org`：
  ```bash
  sudo sed -i -e 's|^mirrorlist=|#mirrorlist=|g' \
              -e 's|^#baseurl=http://mirror.centos.org|baseurl=http://vault.centos.org|g' \
              /etc/yum.repos.d/CentOS-*.repo
  sudo dnf clean all && sudo dnf makecache
  ```
- 国内服务器可改用阿里云 vault 镜像，例如 `https://mirrors.aliyun.com/centos-vault/8.5.2111/BaseOS/x86_64/os/`、
  `https://mirrors.aliyun.com/centos-vault/8.5.2111/AppStream/x86_64/os/`（宝塔面板也可在「软件源」里切换）。
  dnf 失败不影响本项目，安装时可加 `--skip-dnf`。
- 本安装包的步骤同样适用于 **Rocky Linux 8 / AlmaLinux 8**，长期使用建议迁移到这两个发行版。
- CentOS 8 系统自带的 Python 是 3.6，太旧。**推荐用 Miniconda 建一个 Python 3.10 的独立环境**，不影响系统 Python。

## 3. 硬件要求

| 项目 | 最低 | 推荐 |
|---|---|---|
| CPU | 普通 x86_64 | 多核 |
| 内存 | 8 GB | 16 GB 以上 |
| GPU | **不需要**，CPU 就能跑第一次演示 | NVIDIA GPU（训练 Anomalib / YOLO 时明显更快） |
| 磁盘 | 5 GB | 20 GB 以上（PyTorch + 数据集 + 存图） |

> 现在的网页演示（上传 / 浏览器摄像头拍照 + OpenCV）在 **2 核 4G** 的服务器上就能跑；上表是包含后续训练的参考。

---

## 国内服务器注意（宝塔 / 阿里云 CentOS 8，默认国内镜像）

> 安装脚本 `scripts/install_centos8.sh` **默认走国内镜像**：Miniconda 安装包首选清华，pip 首选清华（失败换阿里云），conda 只用清华 `pkgs/main`。
> 海外网络可加 `--intl` 改用官方源。

1. **不要用系统 `python`**：CentOS 8 系统自带的 Python 是 **3.6**，运行 `scripts/02_ui_gradio.py` 会报
   `SyntaxError: future feature annotations is not defined`。必须用 **Python ≥ 3.10**（Miniconda 的 `battery-vision` 环境，或 `--pip-only` 建的 `.venv`）。
   用 `python --version` 确认是 3.10 以上。
2. **宝塔面板里的 Apache / PHP / MySQL 与本项目无关**，不需要安装。本项目是 Python 程序，只需要 Python。
3. **新版 Miniconda 的服务条款（ToS）**：conda 25+ 创建环境时可能报
   `CondaToSNonInteractiveError: Terms of Service have not been accepted for https://repo.anaconda.com/pkgs/main ...`。
   安装脚本会在 `conda create` 之前自动执行下面两条（旧版 conda 没有 `tos` 子命令会自动跳过）：
   ```bash
   conda tos accept --override-channels --channel https://repo.anaconda.com/pkgs/main
   conda tos accept --override-channels --channel https://repo.anaconda.com/pkgs/r
   ```
4. **第一次安装不要用 conda-forge**：conda-forge 的软件包索引（repodata）非常大，在 2 核 4G 的小服务器上
   `conda create` 可能长时间停在 `Collecting package metadata`，看起来像卡住。脚本只用 `pkgs/main` 的国内镜像：
   ```bash
   conda create -n battery-vision python=3.10 -y --override-channels \
     -c https://mirrors.tuna.tsinghua.edu.cn/anaconda/pkgs/main
   ```
   清华源不可用时，脚本会依次换中科大、南大的 `pkgs/main`，每个源最多等 15 分钟。
5. **`conda create` 一直卡住 → 用 `--pip-only`**：不建 conda 环境，直接用 Miniconda 自带的 Python（≥3.10）
   在项目目录建 `.venv`，只装网页演示需要的 `opencv-python-headless numpy pillow gradio`：
   ```bash
   cd /www/wwwroot/battery-shell-vision-centos8
   bash scripts/install_centos8.sh --pip-only
   source .venv/bin/activate
   python scripts/02_ui_gradio.py
   ```
6. **2 核 4G 够跑现在的网页演示**（上传图片 / 浏览器摄像头拍照 + OpenCV）。卡住是下载源/索引的问题，**不是配置不够，也不用为装环境加带宽**。
   以后训练 Anomalib / YOLO 时才需要更大内存或 GPU。
7. **Miniconda 路径**：普通用户是 `~/miniconda3`，**root 用户（宝塔常用 root）是 `/root/miniconda3`**。
8. 如果 Miniconda 安装包下载失败，可手动下载清华镜像再安装：
   ```bash
   wget https://mirrors.tuna.tsinghua.edu.cn/anaconda/miniconda/Miniconda3-latest-Linux-x86_64.sh
   bash Miniconda3-latest-Linux-x86_64.sh -b -p $HOME/miniconda3
   ```
9. 网页地址仍是 <http://127.0.0.1:7860>；**浏览器摄像头只能在本机 localhost（或 HTTPS）下使用**。

---

## 4. 安装步骤

### 方法 A：一键脚本（推荐）

```bash
cd battery-shell-vision-centos8
bash scripts/install_centos8.sh --cpu-torch   # 国内镜像（默认）+ conda 环境 battery-vision（Python 3.10）
# 没有 sudo 权限 / dnf 源失效时：
# bash scripts/install_centos8.sh --cpu-torch --skip-dnf
# conda create 一直卡住时，改用 pip-only（不建 conda 环境，只装网页演示依赖）：
# bash scripts/install_centos8.sh --pip-only
# 海外网络：
# bash scripts/install_centos8.sh --intl
```

### 方法 B：手动逐步安装

```bash
# 1) 基础工具和中文字体（结果图上显示中文需要字体）
sudo dnf install -y git wget bzip2
sudo dnf install -y google-noto-sans-cjk-ttc-fonts

# 2) 安装 Miniconda（装到 ~/miniconda3，不需要 root）
# 国内：清华镜像
wget https://mirrors.tuna.tsinghua.edu.cn/anaconda/miniconda/Miniconda3-latest-Linux-x86_64.sh
# 海外：wget https://repo.anaconda.com/miniconda/Miniconda3-latest-Linux-x86_64.sh
bash Miniconda3-latest-Linux-x86_64.sh -b -p $HOME/miniconda3     # root 用户即 /root/miniconda3
source $HOME/miniconda3/etc/profile.d/conda.sh

# 3) 新版 conda 需要先接受服务条款（旧版会提示没有 tos 子命令，忽略即可）
conda tos accept --override-channels --channel https://repo.anaconda.com/pkgs/main
conda tos accept --override-channels --channel https://repo.anaconda.com/pkgs/r

# 4) 创建 Python 3.10 环境：只用清华 pkgs/main，不用 conda-forge
conda create -n battery-vision python=3.10 -y --override-channels \
  -c https://mirrors.tuna.tsinghua.edu.cn/anaconda/pkgs/main
conda activate battery-vision

# 5) 安装依赖（国内 pip 镜像）
cd battery-shell-vision-centos8
pip install -r requirements.txt -i https://pypi.tuna.tsinghua.edu.cn/simple
```

### PyTorch 说明

`requirements.txt` 里包含 `torch`。pip 默认安装的 Linux 版 PyTorch 自带 CUDA 库，体积较大（数 GB）。

- **没有 GPU**：安装 CPU 版即可
  ```bash
  pip install torch torchvision -i https://pypi.tuna.tsinghua.edu.cn/simple
  # 海外：pip install torch torchvision --index-url https://download.pytorch.org/whl/cpu
  # 说明：PyPI（含国内 PyPI 镜像）上的 Linux 版 torch 会连带安装 CUDA 库，体积较大；
  #       网页演示 / OpenCV 不需要 torch，可先不装（--pip-only 就不装）。
  ```
- **有 NVIDIA GPU**：先用 `nvidia-smi` 看驱动支持的 CUDA 版本，再到 <https://pytorch.org/get-started/locally/> 选择对应的安装命令。

只想先跑 OpenCV 演示的话，最少只需要：
```bash
pip install opencv-python-headless numpy pillow
pip install gradio     # 需要网页界面时再装
```

---

## 5. 运行演示

每次使用前先激活环境：
```bash
source ~/miniconda3/etc/profile.d/conda.sh
conda activate battery-vision
cd battery-shell-vision-centos8
```

### 5.1 检查环境
```bash
python scripts/00_check_env.py
```
会打印 Python 版本、OpenCV 版本、PyTorch 是否能用 CUDA、样例图片数量、中文字体是否存在。

### 5.2 离线批量演示
```bash
python scripts/01_demo_infer.py
```
对 `data/samples/` 下每张图片，在 `outputs/` 生成：

| 文件 | 内容 |
|---|---|
| `*_gray.jpg` | 灰度图 |
| `*_contrast.jpg` | CLAHE 对比度增强 |
| `*_edges.jpg` | Canny 边缘 |
| `*_score_map.jpg` | 缺陷响应得分图（越亮响应越强） |
| `*_heatmap.jpg` | 得分图伪彩色叠加到原图 |
| `*_annotated.jpg` | 标注结果：候选缺陷框、外形轮廓、长度、OK/NG（演示占位） |
| `summary.json` / `summary.csv` | 所有图片的结果汇总 |

可选参数：
```bash
python scripts/01_demo_infer.py --input 我的图片目录 --output outputs
python scripts/01_demo_infer.py --mm-per-px 0.02     # 标定得到的像素当量，填了才输出毫米
python scripts/01_demo_infer.py --k-sigma 5          # 阈值系数，越大越不敏感（候选越少）
python scripts/01_demo_infer.py --no-yolo            # 不尝试 YOLO
```

**关于长度（A3，精度 0.1 mm）**：演示只用最小外接旋转矩形给出 **像素** 长度。要换算成毫米，需要先用标定板/标准件求出像素当量（mm/px），再用 `--mm-per-px` 传入。0.1 mm 精度能否达到，取决于相机分辨率、镜头畸变和标定质量，需要实测验证。

**关于 YOLO**：只有 `models/` 目录里放了本地权重文件（`*.pt`）时才会运行 YOLO；没有就跳过，**不会联网下载**。

### 5.3 网页界面（Gradio）
```bash
python scripts/02_ui_gradio.py
```
- 本机有桌面：浏览器打开 <http://127.0.0.1:7860>
- 远程服务器：在自己电脑浏览器打开 `http://<服务器IP>:7860`，并放行端口：
  ```bash
  sudo firewall-cmd --add-port=7860/tcp --permanent && sudo firewall-cmd --reload
  ```
上传图片 → 点击“开始检测” → 显示标注结果、热力图和 OK/NG（演示占位）说明。

> **公网访问需要两层防火墙都放行 7860**：
> - **阿里云安全组**（ECS 控制台）放行 TCP 7860；
> - **宝塔面板 → 安全** 放行 TCP 7860。
>
> 两者是相互独立的两层，只开一层外网仍可能打不开。服务是否正常：另开终端执行 `ss -lntp | grep 7860` 和 `curl -I http://127.0.0.1:7860`。
> 运行 Gradio 的终端窗口不要关闭（关闭后服务停止）。

#### 浏览器摄像头
网页输入框支持两种来源：**上传图片** 和 **浏览器摄像头拍照**（浏览器通过 getUserMedia 调用摄像头，服务端不用打开 `/dev/video0`）。

1. 启动界面：`python scripts/02_ui_gradio.py`（端口仍为 **7860**）。
2. 在**接有摄像头的同一台电脑**上，用浏览器打开 <http://127.0.0.1:7860>。
   浏览器只在 localhost（`127.0.0.1`）或 HTTPS 下允许网页调用摄像头；用 `http://<IP>:7860` 从别的电脑远程访问时，页面能打开，但摄像头通常会被浏览器禁止。
3. 浏览器弹出“是否允许使用摄像头”时点**允许**。
4. 在“输入（上传或摄像头）”框切换到**摄像头**来源 → 点击**拍照**（拍的是一张静态照片，不是连续视频流）→ 点击“开始检测”。
5. 上传图片的方式仍然可用，可随时切换回来。

远程访问网页本身的防火墙放行方式不变（见上面的 `firewall-cmd` 命令）；但远程用摄像头需要 HTTPS，本演示包没有配置 HTTPS。

---

## 6. 下一步：接入真正的检测模型

### 6.1 Anomalib（缺陷样本少时优先）
思路：只用大量 **OK 图** 训练，模型学习“正常外观”，推理时对异常区域给出热力图。
1. 采集 OK 图（建议几百张以上，光照/角度与产线一致），放到：
   ```
   data/anomalib/train/good/      训练用 OK 图
   data/anomalib/test/good/       测试用 OK 图
   data/anomalib/test/defect/     测试用 NG 图（用于评估，可不参与训练）
   ```
2. 优先试 **EfficientAd**（推理快）或 **PatchCore**（精度高）。
3. 训练命令示例（不同 anomalib 版本写法略有差别，以安装版本的文档为准）：
   ```bash
   anomalib train --model EfficientAd --data anomalib.data.Folder \
       --data.root ./data/anomalib --data.normal_dir train/good
   ```
4. 用 NG 图评估，调整异常分数阈值，统计检出率和误剔率。

### 6.2 Ultralytics YOLO（有标注缺陷后）
1. 对 NG 图做标注（砂眼/孔洞、划伤/磕碰、阔口拉横/毛边），可用免费标注工具如 LabelImg、CVAT、X-AnyLabeling，导出 YOLO 格式。
2. 训练示例：
   ```bash
   yolo segment train model=yolo11n-seg.pt data=configs/battery_shell.yaml epochs=100 imgsz=1280
   ```
3. 把训练好的 `best.pt` 放到 `models/`，`01_demo_infer.py` 会自动额外跑一次 YOLO。
4. 再按尺寸标准过滤：A1 砂眼/孔洞 0.3 mm × 0.3 mm；A2 划伤/磕碰、阔口拉横/毛边 宽 0.2 mm、长 0.5 mm 以上。尺寸换算依赖像素当量。

### 6.3 建议的组合
- 前期：Anomalib 负责“有没有异常”，传统方法负责外形/长度测量。
- 后期：YOLO 负责“是什么缺陷、多大”，Anomalib 兜底发现没见过的新缺陷。
- 判决阈值用黄金样件（已知 OK/NG）标定，逐步逼近 检出率 ≥98%、误剔率 ≤2%。

---

## 7. 许可证说明

| 组件 | 许可证 | 说明 |
|---|---|---|
| OpenCV | BSD | 可免费商用 |
| Anomalib | Apache-2.0 | 可免费商用 |
| Ultralytics YOLO | **AGPL-3.0** | 自己内部使用一般没问题；如果要把基于它的软件作为封闭产品对外销售/提供网络服务，需要购买 Ultralytics 商业许可，或改用许可更宽松的模型 |
| Gradio | Apache-2.0 | 可免费商用 |
| PyTorch | BSD | 可免费商用 |

---

## 8. 常见问题

- **dnf 报错找不到软件源**：见第 2 节，切换到 vault.centos.org。
- **结果图上的中文变成方框或乱码**：安装中文字体 `sudo dnf install -y google-noto-sans-cjk-ttc-fonts`，或设置 `export BV_CJK_FONT=/path/to/字体.ttf`。
- **pip 下载慢**：使用国内镜像，例如 `pip install -r requirements.txt -i https://pypi.tuna.tsinghua.edu.cn/simple`。
- **conda activate 提示找不到命令**：先执行 `source ~/miniconda3/etc/profile.d/conda.sh`（root 用户是 `/root/miniconda3/...`）。
- **`CondaToSNonInteractiveError`**：见「国内服务器注意」第 3 条，脚本会自动处理；手动可执行 `conda tos accept ...`。
- **`conda create` 停在 `Collecting package metadata` 很久**：不要用 conda-forge；或直接 `bash scripts/install_centos8.sh --pip-only`。
- **运行脚本报 `SyntaxError: future feature annotations is not defined`**：用的是系统 Python 3.6，先激活 `battery-vision` 或 `.venv`。

## 实时双视图演示

通过 HTTPS 或 localhost 打开网页，进入「实时双视图检测」并允许浏览器摄像头。固定镜头与照明，在暗色纯背景上每次只放一件。先呈现完整侧面，锁定后将同一件的开口正对镜头。程序持续接收浏览器视频帧；画面通过外形、清晰度与过曝检查，且连续三个处理帧位置与判定一致，才记录该视图。两面完成后，任一面疑似 NG 则模拟剔除，两面均 OK 则模拟放行。点击「下一件」复位，未完成的工件不会计入最近记录。原上传/拍照入口保留在「单图检测」。

当前没有用于确认工件身份的训练模型，外形相近的物体可能通过规则；操作者负责确保两次展示的是同一个工件。实时模式仅作外观规则演示，不进行毫米级合格判定，也不向 PLC 发信号。停止采集请使用摄像头组件的停止按钮或关闭页面。
