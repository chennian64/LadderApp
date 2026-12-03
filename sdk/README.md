# LadderApp Soft-PLC C SDK & Host Bindings

[English](README_EN.md) | 简体中文

本目录将软 PLC 层的 **Runtime**、**LA1 远程客户端** 与 **UI 编辑器/监控面板** 抽离为纯 C ABI 接口，支持 **C# (.NET)**、**Qt6**、**MFC / Win32** 等外部宿主应用调用。

## 模块与产物清单

| 组件 | 产物 | 说明 |
| :--- | :--- | :--- |
| 公共基础类型 | `include/plc_types.h` | 错误码、运行态、通用 POD 值结构体与导出宏 |
| Runtime C SDK | `plc_runtime_c.dll` (`include/plc_runtime_c.h`) | 零 Qt；进程内软 PLC 引擎、周期调度、虚拟 I/O、强制、在线修改、报警/Trace/日志、内置 LA1/Modbus/OPC UA 服务 |
| Remote Client C SDK | `plc_client_c.dll` (`include/plc_client_c.h`) | 零 Qt；纯 Winsock LA1 客户端，用于跨进程连接独立 `ladderRuntime.exe` 或远程设备 |
| UI C SDK (跨框架通用) | `plc_ui_c.dll` + `ladderEditorHost.exe` (`include/plc_ui_c.h`) | 宿主侧零 Qt 依赖；通过 Named Pipe + Job Object + Win32 `HWND` 托管隔离 Qt6 进程，支持弹窗(`OWNED`)、面板/Tab嵌入(`EMBEDDED`)、及单子控件视图 |
| UI Qt6 直嵌 SDK (可选) | `plc_ui_qt6_c.dll` (`include/plc_ui_qt6_c.h`) | 同版本 Qt6 + MSVC CRT 宿主专用的进程内 `QWidget*` 直嵌接口（作用域主题/弹窗隔离，不污染宿主 `qApp`） |
| C++ RAII 封装 | `bindings/cpp/ladder_sdk.hpp` | Header-only C++17 包装类 (`PlcRuntime` / `PlcClient` / `PlcUi`) |
| C# .NET SDK | `bindings/csharp/LadderApp.Sdk/` | `.NET 8 (net8.0-windows)` P/Invoke 封装及 WinForms `PlcHostPanel` 嵌入控件 |

## 支持的 UI 嵌入与子控件视图模式

- **窗口宿主模式 (`plc_ui_host_mode_t`)**:
  - `PLC_UI_HOST_STANDALONE`：独立顶层窗口
  - `PLC_UI_HOST_OWNED`：归属宿主 `HWND` 的弹窗式窗口
  - `PLC_UI_HOST_EMBEDDED`：作为 Win32 `WS_CHILD` 子窗口直接嵌入宿主面板或 `TabPage`
- **子控件视图模式 (`plc_ui_view_mode_t`)**:
  - `PLC_UI_VIEW_FULL_IDE`：完整软 PLC IDE（可通过 `plc_ui_flags_t` 按位裁剪菜单栏/工具栏/状态栏/设备树/工具箱/AI 面板等）
  - `PLC_UI_VIEW_POU_EDITOR`：单 POU 编辑器（LD / ST / FBD / SFC / CFC / IL）
  - `PLC_UI_VIEW_LADDER_CANVAS`：纯梯形图画布（隐藏变量声明区）
  - `PLC_UI_VIEW_VAR_MONITOR`：POU 变量声明/在线监控表
  - `PLC_UI_VIEW_DEVICE_MANAGER`：设备管理器（状态/强制/Trace/报警/诊断/日志/OPC UA/Modbus）
  - `PLC_UI_VIEW_TRACE_VIEW`：设备管理器 Trace 采样波形页

## 构建与验证命令

```powershell
# 1. CMake 构建全部 SDK 与 C++ / Qt6 测试
cmake -S . -B build
cmake --build build --config Debug --target plc_runtime_c plc_client_c plc_ui_c plc_ui_qt6_c ladderEditorHost plc_qt_demo sdk_phase1_test sdk_phase3_test --parallel

# 2. 运行 SDK CTest 套件
ctest --test-dir build -C Debug -R "sdk_phase1_test|sdk_phase3_test|sdk_qt_demo_smoke" --output-on-failure

# 3. 构建并运行 C# .NET 示例 (WinForms)
dotnet build sdk/samples/csharp_demo/LadderApp.CSharpDemo.csproj -c Debug -p:Platform=x64
sdk/samples/csharp_demo/bin/x64/Debug/net8.0-windows/LadderApp.CSharpDemo.exe --smoke
```
