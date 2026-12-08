#!/usr/bin/env bash
# =============================================================================
# install_centos8.sh — CentOS 8 / Rocky Linux 8 / AlmaLinux 8 本地环境安装脚本
#                     （默认使用国内镜像：清华 → 阿里云 → 其他国内镜像 → 官方兜底）
#
# 作用：
#   1. 检查操作系统
#   2. 用 dnf 安装基础工具（git、wget、curl、bzip2）和中文字体
#   3. 如果没有 conda，从国内镜像下载并安装 Miniconda（装到 ~/miniconda3；root 用户即 /root/miniconda3）
#   4. 写入清华 conda 镜像配置（$CONDA_BASE/.condarc，只用 pkgs/main、pkgs/r，不用 conda-forge）
#   5. 自动处理新版 conda 的服务条款（ToS）
#   6. 创建 conda 环境 battery-vision（Python 3.10）：只用清华 pkgs/main
#   7. 用国内 pip 镜像安装 requirements.txt
#
# 用法：
#   bash scripts/install_centos8.sh                 # 默认国内镜像
#   bash scripts/install_centos8.sh --cpu-torch     # 另外安装 PyTorch（从清华 pip 镜像装，没 GPU 也可用）
#   bash scripts/install_centos8.sh --pip-only      # conda create 卡住时用：不建 conda 环境，
#                                                   #   用 Miniconda 自带 Python（≥3.10）建 .venv，
#                                                   #   只装 opencv-python-headless numpy pillow gradio（够开网页演示）
#   bash scripts/install_centos8.sh --skip-dnf      # 没有 sudo 权限 / dnf 源失效时跳过系统包
#   bash scripts/install_centos8.sh --intl          # 海外网络：改用官方源（默认是国内镜像）
#   bash scripts/install_centos8.sh --cn-mirrors    # 显式使用国内镜像（默认就是，可不写）
# =============================================================================
set -uo pipefail

ENV_NAME="battery-vision"
PY_VER="3.10"
SKIP_DNF=0
CPU_TORCH=0
CN_MIRRORS=1
PIP_ONLY=0
CONDA_CREATE_TIMEOUT=900   # conda create 单个源最多等 15 分钟，超时换下一个源
for arg in "$@"; do
  case "$arg" in
    --skip-dnf) SKIP_DNF=1 ;;
    --cpu-torch) CPU_TORCH=1 ;;
    --pip-only) PIP_ONLY=1 ;;
    --cn-mirrors|--cn) CN_MIRRORS=1 ;;
    --intl|--no-cn-mirrors) CN_MIRRORS=0 ;;
    -h|--help) sed -n '2,24p' "$0"; exit 0 ;;
    *) echo "[提示] 未知参数: $arg （可用 -h 查看用法）" ;;
  esac
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(dirname "$SCRIPT_DIR")"
cd "$ROOT_DIR"

SUDO=""
if [ "$(id -u)" -ne 0 ]; then
  if command -v sudo >/dev/null 2>&1; then SUDO="sudo"; fi
fi

# ---------- 镜像地址 ----------
MINICONDA_FILE="Miniconda3-latest-Linux-x86_64.sh"
MC_TUNA="https://mirrors.tuna.tsinghua.edu.cn/anaconda/miniconda/$MINICONDA_FILE"
MC_ALIYUN="https://mirrors.aliyun.com/anaconda/miniconda/$MINICONDA_FILE"
MC_USTC="https://mirrors.ustc.edu.cn/anaconda/miniconda/$MINICONDA_FILE"
MC_NJU="https://mirror.nju.edu.cn/anaconda/miniconda/$MINICONDA_FILE"
MC_OFFICIAL="https://repo.anaconda.com/miniconda/$MINICONDA_FILE"

# conda 软件包：只用 pkgs/main（索引小）。conda-forge 的 repodata 很大，2C4G 小服务器上容易长时间卡住，默认不用。
MAIN_TUNA="https://mirrors.tuna.tsinghua.edu.cn/anaconda/pkgs/main"
MAIN_USTC="https://mirrors.ustc.edu.cn/anaconda/pkgs/main"
MAIN_NJU="https://mirror.nju.edu.cn/anaconda/pkgs/main"
MAIN_OFFICIAL="https://repo.anaconda.com/pkgs/main"

PIP_TUNA="https://pypi.tuna.tsinghua.edu.cn/simple"
PIP_ALIYUN="https://mirrors.aliyun.com/pypi/simple/"
PIP_USTC="https://pypi.mirrors.ustc.edu.cn/simple/"

# 版本范围与 requirements.txt 一致（Gradio 6 移除了 mirror_webcam 参数，网页会报错，所以限制 <6）
MINIMAL_PKGS=("opencv-python-headless>=4.8,<5" "numpy>=1.24,<3" "pillow>=9.5" "gradio>=4.0,<6")

echo "=============================================================="
echo " 电池壳视觉检测 — CentOS 8 环境安装"
if [ "$CN_MIRRORS" -eq 1 ]; then
  echo " 镜像模式：国内镜像（默认）。Miniconda 首选清华，pip 首选清华，conda 只用清华 pkgs/main（不用 conda-forge）。"
  echo "           某个国内源不可用时自动换下一个（阿里云 / 中科大 / 南大），最后才用官方源。"
  echo "           海外网络可加 --intl 改用官方源。"
else
  echo " 镜像模式：官方源（--intl）。"
fi
if [ "$PIP_ONLY" -eq 1 ]; then
  echo " 安装方式：--pip-only —— 不执行 conda create，用已有的 Python ≥3.10 建 $ROOT_DIR/.venv，"
  echo "           只装网页演示需要的：${MINIMAL_PKGS[*]}"
fi
echo "=============================================================="

# ---------- 1. 检查操作系统 ----------
if [ -f /etc/os-release ]; then
  . /etc/os-release
  echo "[系统] ${PRETTY_NAME:-unknown}"
  case "${ID:-}:${VERSION_ID:-}" in
    centos:8*|rocky:8*|almalinux:8*|rhel:8*|ol:8*) ;;
    *) echo "[提示] 本脚本按 CentOS/Rocky/Alma 8 编写，当前系统不同也可以继续，但 dnf 步骤可能需要调整。" ;;
  esac
  if [ "${ID:-}" = "centos" ] && [[ "${VERSION_ID:-}" == 8* ]]; then
    cat <<'EOF'
[注意] CentOS Linux 8 已于 2021-12-31 停止维护，官方软件源 mirror.centos.org 已下线。
       如果 dnf 报 "Cannot find a valid baseurl"，可改用 vault 归档源，例如阿里云（国内快）：
         https://mirrors.aliyun.com/centos-vault/8.5.2111/BaseOS/x86_64/os/
         https://mirrors.aliyun.com/centos-vault/8.5.2111/AppStream/x86_64/os/
       或官方 https://vault.centos.org/centos/8.5.2111/ 。宝塔面板也可在「软件源」里切换。
       dnf 失败不影响本项目：可加 --skip-dnf 跳过系统包，后面的 Miniconda / pip 都不依赖 dnf。
EOF
  fi
else
  echo "[提示] 未找到 /etc/os-release，跳过系统检查。"
fi
echo "[提示] 宝塔面板里的 Apache / PHP / MySQL 与本项目无关，不需要安装；本项目只需要 Python ≥ 3.10。"

# ---------- 2. dnf 基础工具 ----------
if [ "$PIP_ONLY" -eq 1 ]; then
  echo "[跳过] --pip-only 模式不执行 dnf。"
elif [ "$SKIP_DNF" -eq 0 ] && command -v dnf >/dev/null 2>&1; then
  echo "[dnf] 安装基础工具 git wget curl bzip2 和中文字体 ..."
  $SUDO dnf install -y git wget curl bzip2 tar || echo "[警告] dnf 安装基础工具失败（CentOS 8 源已下线时常见），继续；Miniconda/pip 不依赖它。"
  $SUDO dnf install -y google-noto-sans-cjk-ttc-fonts \
    || echo "[警告] 中文字体安装失败；结果图上的中文可能显示为方框，不影响计算。"
else
  echo "[跳过] dnf 步骤（--skip-dnf 或系统没有 dnf）。"
fi

# ---------- 工具函数 ----------
fetch() {  # fetch URL DEST
  local url="$1" dest="$2"
  rm -f "$dest"
  if command -v curl >/dev/null 2>&1; then
    curl -fL --connect-timeout 15 --speed-limit 10240 --speed-time 60 -o "$dest" "$url" >/dev/null 2>&1
  elif command -v wget >/dev/null 2>&1; then
    wget -q --timeout=30 --tries=2 -O "$dest" "$url"
  else
    echo "[错误] 没有 curl 或 wget，无法下载。"
    return 1
  fi
}

valid_installer() {  # 是 shell 脚本且大于 20MB（排除 403/404 的 HTML 页面）
  local f="$1"
  [ -s "$f" ] || return 1
  head -c 2 "$f" | grep -q '#!' || return 1
  [ "$(stat -c %s "$f" 2>/dev/null || echo 0)" -gt 20000000 ] || return 1
  return 0
}

py_ge_310() {  # py_ge_310 PYTHON  → Python ≥ 3.10 返回 0
  [ -x "$1" ] || command -v "$1" >/dev/null 2>&1 || return 1
  "$1" -c 'import sys; sys.exit(0 if sys.version_info[:2] >= (3, 10) else 1)' >/dev/null 2>&1
}

find_conda() {
  if command -v conda >/dev/null 2>&1; then command -v conda; return; fi
  for d in "$HOME/miniconda3" "/root/miniconda3" "$HOME/anaconda3" "/opt/miniconda3" "/opt/conda"; do
    if [ -x "$d/bin/conda" ]; then echo "$d/bin/conda"; return; fi
  done
}

host_of() { echo "$1" | sed -E 's#^https?://([^/]+).*#\1#'; }

TIMEOUT_BIN=""
command -v timeout >/dev/null 2>&1 && TIMEOUT_BIN="timeout"

# ---------- 3. Miniconda ----------
CONDA_BIN="$(find_conda || true)"
if [ -z "$CONDA_BIN" ]; then
  NEED_MINICONDA=1
  if [ "$PIP_ONLY" -eq 1 ]; then
    for p in python3 python; do
      if py_ge_310 "$p"; then NEED_MINICONDA=0; break; fi
    done
  fi
  if [ "$NEED_MINICONDA" -eq 1 ]; then
    echo "[conda] 未找到 conda，准备安装 Miniconda 到 $HOME/miniconda3 ..."
    INSTALLER="/tmp/$MINICONDA_FILE"
    if [ "$CN_MIRRORS" -eq 1 ]; then
      MC_URLS=("$MC_TUNA" "$MC_ALIYUN" "$MC_USTC" "$MC_NJU" "$MC_OFFICIAL")
    else
      MC_URLS=("$MC_OFFICIAL" "$MC_TUNA" "$MC_ALIYUN")
    fi
    GOT=0
    if valid_installer "$INSTALLER"; then
      echo "[conda] 发现已下载的 $INSTALLER，直接使用。"
      GOT=1
    else
      for url in "${MC_URLS[@]}"; do
        echo "[conda] 下载 Miniconda：$url"
        if fetch "$url" "$INSTALLER" && valid_installer "$INSTALLER"; then
          echo "[conda] 下载成功（$(du -h "$INSTALLER" | cut -f1)）：$url"
          GOT=1
          break
        fi
        echo "[conda] 该源不可用，换下一个 ..."
      done
    fi
    if [ "$GOT" -ne 1 ]; then
      echo "[错误] Miniconda 所有下载源都失败。可手动下载后安装："
      echo "       wget $MC_TUNA"
      echo "       bash $MINICONDA_FILE -b -p \$HOME/miniconda3"
      echo "       然后重新运行本脚本。"
      exit 1
    fi
    bash "$INSTALLER" -b -p "$HOME/miniconda3" || { echo "[错误] Miniconda 安装失败"; exit 1; }
    CONDA_BIN="$HOME/miniconda3/bin/conda"
  fi
fi

CONDA_BASE=""
if [ -n "$CONDA_BIN" ]; then
  echo "[conda] 使用: $CONDA_BIN"
  CONDA_BASE="$("$CONDA_BIN" info --base)"
  # shellcheck disable=SC1091
  source "$CONDA_BASE/etc/profile.d/conda.sh"
fi

# ---------- 3b. conda 国内镜像配置（只写 Miniconda 安装目录下的 .condarc，不写 conda-forge） ----------
if [ "$CN_MIRRORS" -eq 1 ] && [ -n "$CONDA_BASE" ]; then
  CONDARC="$CONDA_BASE/.condarc"
  NEW_CONDARC="$(mktemp)"
  cat > "$NEW_CONDARC" <<'EOF'
# 由 battery-shell-vision 安装脚本写入：conda 默认频道改用清华镜像（不用 conda-forge，索引太大容易卡住）
channels:
  - defaults
show_channel_urls: true
default_channels:
  - https://mirrors.tuna.tsinghua.edu.cn/anaconda/pkgs/main
  - https://mirrors.tuna.tsinghua.edu.cn/anaconda/pkgs/r
EOF
  if [ -f "$CONDARC" ] && ! grep -q "由 battery-shell-vision 安装脚本写入" "$CONDARC"; then
    BAK="$CONDARC.bak.$(date +%Y%m%d%H%M%S)"
    cp "$CONDARC" "$BAK"
    echo "[conda] 已备份原有 $CONDARC -> $BAK"
  fi
  if cp "$NEW_CONDARC" "$CONDARC" 2>/dev/null; then
    echo "[conda] 已写入清华镜像配置：$CONDARC"
  else
    echo "[警告] 无法写入 $CONDARC（权限？），继续。"
  fi
  rm -f "$NEW_CONDARC"
fi

# ---------- 3c. 新版 Miniconda 的服务条款（ToS） ----------
# conda 25+ 自带 conda-anaconda-tos 插件，非交互运行 conda create 会报：
#   CondaToSNonInteractiveError: Terms of Service have not been accepted for
#   https://repo.anaconda.com/pkgs/main ...
# 这里自动接受（旧版 conda 没有 tos 子命令，忽略失败）。
if [ -n "$CONDA_BASE" ] && [ "$PIP_ONLY" -eq 0 ]; then
  echo "[conda] 检查/接受 Anaconda 默认频道服务条款（新版 conda 需要，旧版会自动跳过）..."
  for ch in https://repo.anaconda.com/pkgs/main https://repo.anaconda.com/pkgs/r https://repo.anaconda.com/pkgs/msys2; do
    conda tos accept --override-channels --channel "$ch" >/dev/null 2>&1 || true
  done
fi

# ---------- pip 源顺序 ----------
if [ "$CN_MIRRORS" -eq 1 ]; then
  PIP_INDEXES=("$PIP_TUNA" "$PIP_ALIYUN" "$PIP_USTC" "")
else
  PIP_INDEXES=("" "$PIP_TUNA" "$PIP_ALIYUN")
fi

pip_install() {  # pip_install 描述 -- <pip 参数...>
  local desc="$1"; shift
  [ "${1:-}" = "--" ] && shift
  local idx
  for idx in "${PIP_INDEXES[@]}"; do
    if [ -n "$idx" ]; then
      echo "[pip] $desc —— pip 源：$idx"
      if "$ENV_PY" -m pip install "$@" -i "$idx" --trusted-host "$(host_of "$idx")"; then return 0; fi
    else
      echo "[pip] $desc —— pip 源：官方 PyPI"
      if "$ENV_PY" -m pip install "$@"; then return 0; fi
    fi
    echo "[pip] 该 pip 源失败，换下一个 ..."
  done
  return 1
}

pip_hint_minimal() {
  echo "       最小演示（够开网页）只需要："
  echo "       $ENV_PY -m pip install ${MINIMAL_PKGS[*]} -i $PIP_TUNA"
}

# =====================================================================
#  --pip-only：不建 conda 环境，用已有 Python ≥3.10 建 .venv
# =====================================================================
if [ "$PIP_ONLY" -eq 1 ]; then
  BASE_PY=""
  for p in "${CONDA_BASE:+$CONDA_BASE/bin/python}" "/root/miniconda3/bin/python" "$HOME/miniconda3/bin/python" \
           "$ROOT_DIR/.venv/bin/python" python3.12 python3.11 python3.10 python3 python; do
    [ -n "$p" ] || continue
    if py_ge_310 "$p"; then BASE_PY="$(command -v "$p" || echo "$p")"; break; fi
  done
  if [ -z "$BASE_PY" ]; then
    echo "[错误] 没找到 Python ≥ 3.10。CentOS 8 系统自带 python 是 3.6，不能用。"
    echo "       请先安装 Miniconda（清华镜像）："
    echo "       wget $MC_TUNA && bash $MINICONDA_FILE -b -p \$HOME/miniconda3"
    exit 1
  fi
  echo "[pip-only] 基础 Python：$BASE_PY （$("$BASE_PY" --version 2>&1)）"

  VENV_DIR="$ROOT_DIR/.venv"
  if [ "$BASE_PY" = "$VENV_DIR/bin/python" ]; then
    echo "[pip-only] 使用已有虚拟环境 $VENV_DIR"
  elif [ -x "$VENV_DIR/bin/python" ] && py_ge_310 "$VENV_DIR/bin/python"; then
    echo "[pip-only] 虚拟环境 $VENV_DIR 已存在，直接使用。"
  else
    echo "[pip-only] 创建虚拟环境 $VENV_DIR ..."
    if ! "$BASE_PY" -m venv "$VENV_DIR"; then
      echo "[警告] 创建 venv 失败（可能缺少 ensurepip），改为直接使用基础 Python：$BASE_PY"
      VENV_DIR=""
    fi
  fi
  if [ -n "$VENV_DIR" ] && [ -x "$VENV_DIR/bin/python" ]; then
    ENV_PY="$VENV_DIR/bin/python"
  else
    ENV_PY="$BASE_PY"
  fi
  echo "[pip-only] 安装依赖用的 Python：$ENV_PY （$("$ENV_PY" --version 2>&1)）"

  "$ENV_PY" -m pip --version >/dev/null 2>&1 || "$ENV_PY" -m ensurepip --upgrade >/dev/null 2>&1 || true
  pip_install "升级 pip" -- --upgrade pip || echo "[警告] pip 升级失败，继续。"

  echo "[pip-only] 安装最小演示依赖：${MINIMAL_PKGS[*]}"
  if ! pip_install "最小演示依赖" -- "${MINIMAL_PKGS[@]}"; then
    echo "[错误] 最小依赖安装失败。可手动换源重试："
    echo "       $ENV_PY -m pip install ${MINIMAL_PKGS[*]} -i $PIP_ALIYUN"
    exit 1
  fi
  if [ "$CPU_TORCH" -eq 1 ]; then
    echo "[提示] --pip-only 不安装 PyTorch（网页演示 / OpenCV 不需要）。需要时以后再装。"
  fi

  echo
  echo "=============================================================="
  echo " --pip-only 安装结束。启动网页界面："
  if [ -n "$VENV_DIR" ] && [ "$ENV_PY" = "$VENV_DIR/bin/python" ]; then
    echo "     source $VENV_DIR/bin/activate"
  fi
  echo "     cd $ROOT_DIR"
  echo "     $ENV_PY scripts/00_check_env.py"
  echo "     $ENV_PY scripts/02_ui_gradio.py"
  echo "     浏览器打开 http://127.0.0.1:7860 （浏览器摄像头只能在本机 localhost 使用）"
  echo
  echo " 注意：不要用系统 python（CentOS 8 常为 3.6）。以后运行请用上面这个 Python："
  echo "     $ENV_PY --version"
  echo "=============================================================="
  exit 0
fi

# =====================================================================
#  正常模式：conda 环境 battery-vision（Python 3.10）
# =====================================================================
env_exists() {
  "$CONDA_BIN" env list | awk '{print $1}' | grep -qx "$ENV_NAME"
}

env_python_ok() {  # 环境存在且 python 可用且 ≥3.10
  local p="$CONDA_BASE/envs/$ENV_NAME/bin/python"
  [ -x "$p" ] && py_ge_310 "$p"
}

try_create() {  # try_create 描述 频道URL
  local desc="$1" ch="$2"
  echo "[conda] 尝试创建环境 $ENV_NAME（$desc：$ch），最多等 $((CONDA_CREATE_TIMEOUT / 60)) 分钟 ..."
  if [ -n "$TIMEOUT_BIN" ]; then
    "$TIMEOUT_BIN" "$CONDA_CREATE_TIMEOUT" conda create -n "$ENV_NAME" "python=$PY_VER" -y --override-channels -c "$ch"
  else
    conda create -n "$ENV_NAME" "python=$PY_VER" -y --override-channels -c "$ch"
  fi
  if [ $? -eq 0 ]; then
    if env_python_ok; then
      echo "[conda] 创建成功（$desc）"
      return 0
    fi
  fi
  if env_python_ok; then
    echo "[conda] 环境 $ENV_NAME 已可用（$desc）"
    return 0
  fi
  echo "[conda] 该源失败或超时（$desc），换下一个 ..."
  if env_exists; then
    conda env remove -n "$ENV_NAME" -y >/dev/null 2>&1 || true
  fi
  return 1
}

if env_python_ok; then
  echo "[conda] 环境 $ENV_NAME 已存在，直接使用。"
else
  if env_exists; then
    echo "[conda] 发现不完整的 $ENV_NAME 环境（上次可能中途 Ctrl+C），先删除再重建 ..."
    conda env remove -n "$ENV_NAME" -y >/dev/null 2>&1 || true
  fi
  CREATED=0
  if [ "$CN_MIRRORS" -eq 1 ]; then
    try_create "清华 pkgs/main" "$MAIN_TUNA" && CREATED=1
    if [ "$CREATED" -eq 0 ]; then try_create "中科大 pkgs/main" "$MAIN_USTC" && CREATED=1; fi
    if [ "$CREATED" -eq 0 ]; then try_create "南大 pkgs/main" "$MAIN_NJU" && CREATED=1; fi
    if [ "$CREATED" -eq 0 ]; then try_create "官方 pkgs/main" "$MAIN_OFFICIAL" && CREATED=1; fi
  else
    try_create "官方 pkgs/main" "$MAIN_OFFICIAL" && CREATED=1
    if [ "$CREATED" -eq 0 ]; then try_create "清华 pkgs/main" "$MAIN_TUNA" && CREATED=1; fi
  fi
  if [ "$CREATED" -eq 0 ]; then
    echo
    echo "[错误] conda 创建环境失败。不用再等 conda 了，改用 --pip-only（直接用 Miniconda 自带 Python + pip）："
    echo "       bash scripts/install_centos8.sh --pip-only"
    exit 1
  fi
fi

conda activate "$ENV_NAME" >/dev/null 2>&1 || true
hash -r 2>/dev/null || true
# 不依赖 activate / PATH（bash 会缓存命令路径），直接用环境里的 python 绝对路径调用 pip
ENV_PY="$CONDA_BASE/envs/$ENV_NAME/bin/python"
echo "[conda] 环境 $ENV_NAME 的 Python：$("$ENV_PY" --version 2>&1)  （$ENV_PY）"

pip_install "升级 pip" -- --upgrade pip || echo "[警告] pip 升级失败，继续使用当前 pip。"

# ---------- CPU / PyTorch ----------
if [ "$CPU_TORCH" -eq 1 ]; then
  echo "[pip] --cpu-torch：先从国内 pip 镜像安装 torch torchvision ..."
  TORCH_OK=0
  if [ "$CN_MIRRORS" -eq 1 ]; then
    for idx in "$PIP_TUNA" "$PIP_ALIYUN"; do
      echo "[pip] torch 源：$idx"
      if "$ENV_PY" -m pip install torch torchvision -i "$idx" --trusted-host "$(host_of "$idx")"; then TORCH_OK=1; break; fi
    done
  fi
  if [ "$TORCH_OK" -eq 0 ]; then
    echo "[pip] torch 源（最后兜底）：https://download.pytorch.org/whl/cpu"
    "$ENV_PY" -m pip install torch torchvision --index-url https://download.pytorch.org/whl/cpu && TORCH_OK=1
  fi
  if [ "$TORCH_OK" -eq 1 ]; then
    echo "[pip] PyTorch：$("$ENV_PY" -c 'import torch; print(torch.__version__)' 2>/dev/null || echo 已安装)"
  else
    echo "[警告] PyTorch 安装失败。网页演示 / OpenCV 不需要 PyTorch，可继续。"
  fi
fi

echo "[pip] 安装 requirements.txt ..."
if ! pip_install "requirements.txt" -- -r requirements.txt; then
  echo "[警告] 部分依赖安装失败。"
  pip_hint_minimal
fi

echo
echo "=============================================================="
echo " 安装流程结束。以后每次使用先激活环境："
echo "     source $CONDA_BASE/etc/profile.d/conda.sh   # root 用户一般是 /root/miniconda3/etc/profile.d/conda.sh"
echo "     conda activate $ENV_NAME"
echo "     python --version        # 应为 3.10.x；如果是 3.6 说明用了系统 python"
echo "     cd $ROOT_DIR"
echo
echo " 检查环境：   python scripts/00_check_env.py"
echo " 离线演示：   python scripts/01_demo_infer.py"
echo " 网页界面：   python scripts/02_ui_gradio.py"
echo "              浏览器打开 http://127.0.0.1:7860 （浏览器摄像头只能在本机 localhost 使用）"
echo
echo " 如果 conda create 一直卡住：Ctrl+C 后运行  bash scripts/install_centos8.sh --pip-only"
echo "=============================================================="
