# 7号电池壳视觉检测 — C++ / Qt 桌面框架

这是工控桌面软件的**框架**，不是已经完成的检测产品。界面、分层接口和一条桩流水线可以编译运行；相机 SDK、真实算法、PLC 协议都还没有接入。

现有 Python / Gradio 演示仍在仓库根目录，本目录不修改那些脚本的行为。

桩结果一律标注 **演示占位**。它没有执行下面的目标规格，**不能**作为验收依据：

| 项目 | 目标规格（尚未由本程序执行） |
|---|---|
| A1 砂眼/孔洞 | 0.3 mm × 0.3 mm |
| A2 外圆划伤/磕碰、口部拉横/毛边 | 宽 ≥0.2 mm 且长 ≥0.5 mm |
| A3 长度测量 | 精度 0.1 mm |
| 检出率 | ≥98% |
| 误剔率 | ≤2% |

相位一判决只有 **OK / NG**，没有缺陷等级。超时、未检、缺侧面或口部、配方未加载，都不会按合格放行。

## 模块

```
desktop/
├── CMakeLists.txt
├── README.md
├── resources/          界面样式
└── src/
    ├── main.cpp
    ├── core/           公共类型（OK/NG、四路槽位、结果记录）
    ├── acquisition/    采集驱动。桩：读取本地图像，无相机 SDK
    ├── algorithm/      预处理与算法。四个并行槽位的桩：
    │                     A1 砂眼/孔洞
    │                     A2 外圆划伤/磕碰
    │                     A2 口部拉横/毛边
    │                     A3 长度测量
    ├── decision/       判决与业务。相位一 OK/NG；超时不默认 OK
    ├── plc/            设备通信桩。只记录拟写入的结果码，无协议
    ├── recipe/         配方桩。当前始终“未加载”
    ├── trace/          数据与追溯桩。结果记在内存，不上送 MES
    ├── pipeline/       把上面几层串起来，并强制联锁
    └── app/            HMI（Qt Widgets 主窗口）
```

替换某一层时保持对应的接口，不要把相机或 PLC 报文写进界面代码：

| 层 | 接口 | 当前实现 |
|---|---|---|
| 采集驱动 | `IAcquisition` | `FileImageAcquisition` |
| 预处理与算法 | `IAlgorithmService` / `IAlgorithmBranch` | `StubAlgorithmService` |
| 判决与业务 | `IFusionDecision` | `StubFusionDecision` |
| 设备通信 PLC | `IPlcGateway` | `StubPlcGateway` |
| HMI 与配方 | Qt 主窗口，`IRecipeProvider` | `MainWindow`，`StubRecipeProvider` |
| 数据与追溯 | `IResultStore` | `StubResultStore` |

窗口是工业检测控制台：顶栏标题和状态、侧面/口部图像区、右侧 OK/NG 与占位字段、底部日志。命令有「打开图像」「运行检测」「显示结果」「模拟超时」。

## Windows 上用 Qt 和 CMake 构建

需要：

- CMake 3.16 或更高
- C++17 编译器：Visual Studio 2019/2022 的“使用 C++ 的桌面开发”，或与 Qt 套件一致的 MinGW
- Qt 6（推荐，含 Widgets）。机器上只有 Qt 5 时，工程会改用 Qt 5 Widgets

用 Qt 安装器勾选对应编译器的套件，例如 `msvc2019_64` 或 `mingw_64`。把下面的 `CMAKE_PREFIX_PATH` 换成该套件目录（目录里应有 `lib/cmake/Qt6`）。

Visual Studio 生成器：

```bat
cmake -S desktop -B desktop\build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:\Qt\6.7.2\msvc2019_64
cmake --build desktop\build --config Release
desktop\build\Release\battery-shell-hmi.exe
```

MinGW：

```bat
cmake -S desktop -B desktop\build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH=C:\Qt\6.7.2\mingw_64 -DCMAKE_BUILD_TYPE=Release
cmake --build desktop\build
desktop\build\battery-shell-hmi.exe
```

若 CMake 报找不到 Qt，多半是 `CMAKE_PREFIX_PATH` 没指到套件根目录。也可以先打开 Qt 自带的命令行环境再执行上述命令。

源文件是 UTF-8。MSVC 工程已加 `/utf-8`，中文字符串才能正确编译。

运行后：

1. 「打开图像」。文件名含 `side` / `侧` 进侧面，含 `mouth` / `口` / `top` 进口部；也可以用「载入到」指定。
2. 「运行检测」。桩流水线返回 NG（演示占位）：算法没真正检测，不能放行。
3. 「显示结果」把该次 OK/NG 写入底部日志。
4. 「模拟超时」走超时联锁，结果仍是 NG，不会变成 OK。

Qt 5 的写法相同，把前缀改成 Qt 5 套件目录即可，例如 `C:\Qt\5.15.2\msvc2019_64`。

## Linux 上核对能否编译

本框架的目标桌面是 Windows。Linux 只用于确认 Qt Widgets 工程能配置、编译和做无显示器自检。

```bash
sudo apt install qt6-base-dev cmake g++
CXX=g++ cmake -S desktop -B desktop/build -DCMAKE_BUILD_TYPE=Release
cmake --build desktop/build -j
QT_QPA_PLATFORM=offscreen ./desktop/build/battery-shell-hmi --smoke
```

`CXX=g++` 用来避开未装全的默认 `c++`。本机 `g++` 能直接用时可以不加。

只有 Qt 5 时安装 `qtbase5-dev`，CMake 会自动选择它。`--smoke` 会创建窗口、跑桩流水线，并检查超时不会被写成 OK。没有图形界面时必须设置 `QT_QPA_PLATFORM=offscreen`。

## 明确还没做的事

- 无工业相机、无触发、无频闪、无厂商 SDK
- 四路算法不检测砂眼、划伤、毛边，也不测量壳长
- 不连接 PLC，不发 Modbus / EtherNet/IP 或其他报文
- 配方不能编辑或加载，追溯只留在进程内存
- 不统计检出率和误剔率
