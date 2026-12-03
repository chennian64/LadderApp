# LadderApp

[English](README_EN.md) | 简体中文

IEC 61131-3 软 PLC 开发环境与运行时套件，包含图形化与文本编程 IDE（`ladderEditor`）、虚拟/实时软 PLC 运行时（`ladderRuntime`）、命令行与 MCP 工具（`ladderCli` / `ladderMcp`）、EtherCAT 虚拟从站模拟器（`ethercatSim`），以及面向外部宿主应用的纯 C ABI SDK（`sdk/`）。

## 核心模块结构

| 目录 | 主要 CMake 目标 | 说明 |
| :--- | :--- | :--- |
| `common/` | `common` | `.ldproj` 工程模型、IR 模型、ST 声明链接、IEC 库元数据、LA1 协议与直接寻址 |
| `stengine/` | `stengine` | 结构化文本（ST）词法/语法分析与 IR 编译引擎 |
| `ieccore/` | `ieccore` | FBD、SFC、IL 编译器及 IEC 61131-10 PLCopen XML 交换 |
| `irvm/` | `irvm` | 跨平台 IR 字节码解释器（调试断点、强制、运动宿主接缝） |
| `irnative/` | `irnative` | IR 转 C 本机代码后端与编译执行运行时 |
| `motion/` | `motion` | 运动控制层（纯 C++17，无 Qt）：单轴状态机、轨迹规划与仲裁 |
| `runtime/` | `runtimecore`, `ladderRuntime` | 软 PLC 扫描调度引擎、LA1 设备服务、Modbus TCP 从站、OPC UA 服务器、保持区与报警/Trace |
| `editor/` | `editorcore`, `ladderEditor` | Qt 6 多语言 IDE（LD / ST / FBD / SFC / CFC / IL）、设备管理器、HMI 可视化与在线调试监控 |
| `plctools/` | `plctools`, `ladderCli`, `ladderMcp` | 离线编译、诊断与 MCP 工具接口 |
| `ethercatsim/` | `ethercatsimcore`, `ethercatSim` | EtherCAT 虚拟从站模拟器（无 Qt） |
| `sdk/` | `plc_runtime_c`, `plc_client_c`, `plc_ui_c`, `plc_ui_qt6_c`, `ladderEditorHost` | 软 PLC C ABI SDK、C++17 RAII 封装及 C# (.NET 8) / Qt6 宿主集成示例，详见 [sdk/README.md](sdk/README.md) |
| `third_party/` | `ladder`, `ethercat`, `open62541`, `qwindowkit`, `mvaichat` | 梯形图画布与仿真、EtherCAT、OPC UA、无边框窗口及内置 AI 辅助模块 |
| `samples/` | — | `.ldproj` 示例工程 |
| `test/` | — | 分层回归套件（`unit` / `network` / `e2e` 等），详见 [docs/CODESTRUCTURE.md](docs/CODESTRUCTURE.md) |
| `docs/` | — | 架构说明、设计复盘与测试口径文档 |

## 环境要求

- **操作系统**：Windows（x64）
- **构建工具**：CMake >= 3.21、Visual Studio 2022 / MSVC（C++17）
- **Qt**：Qt 6（需包含 `Core`、`Gui`、`Widgets`、`Xml`、`Svg`、`Network`、`Test`、`PrintSupport`）
- **可选（C# SDK 与示例）**：.NET 8 SDK（目标框架 `net8.0-windows`）

## 构建与测试

### 1. 配置与完整构建

```powershell
cmake -S . -B build
cmake --build build --config Debug --parallel
```

> 可通过 `-DLADDER_ENABLE_AI=OFF` 关闭编辑器内置 AI 助手（`MVAIChat`）依赖。

### 2. 运行主工程与测试

```powershell
# 运行编辑器自检
build\editor\Debug\ladderEditor.exe --selftest

# 运行 CTest 单元测试
ctest --test-dir build -C Debug -L unit --output-on-failure

# 运行除 GUI 外的所有 CTest 测试（含 network / e2e）
ctest --test-dir build -C Debug -LE gui --output-on-failure
```

### 3. 构建并验证软 PLC C SDK（C++ / Qt6 / C# .NET）

```powershell
# 构建 Runtime / Client / UI C SDK、宿主进程及示例与测试
cmake --build build --config Debug --target plc_runtime_c plc_client_c plc_ui_c plc_ui_qt6_c ladderEditorHost plc_qt_demo sdk_phase1_test sdk_phase3_test --parallel

# 运行 SDK CTest 套件
ctest --test-dir build -C Debug -R "sdk_phase1_test|sdk_phase3_test|sdk_qt_demo_smoke" --output-on-failure

# 构建并运行 C# .NET WinForms 示例（含运行时、远程客户端、弹窗/Tab内嵌/单子控件视图）
dotnet build sdk/samples/csharp_demo/LadderApp.CSharpDemo.csproj -c Debug -p:Platform=x64
sdk/samples/csharp_demo/bin/x64/Debug/net8.0-windows/LadderApp.CSharpDemo.exe --smoke
```

更多关于 C ABI 接口设计、三种 UI 宿主模式（独立/属主弹窗、嵌入面板/Tab、单子控件视图）以及 `.NET` / `Qt6` 集成方式，请参阅 [sdk/README.md](sdk/README.md)。
