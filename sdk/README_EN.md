# LadderApp Soft-PLC C SDK & Host Bindings

English | [简体中文](README.md)

This directory exposes the soft-PLC **Runtime**, **LA1 Remote Client**, and **UI Editor / Monitoring Panels** as pure C ABI libraries, ready to be consumed from **C# (.NET)**, **Qt 6**, **MFC / Win32**, and other external host applications.

## Modules & Artifacts

| Component | Artifact | Description |
| :--- | :--- | :--- |
| Common Base Types | `include/plc_types.h` | Error codes, runtime states, POD value structs, and export macros |
| Runtime C SDK | `plc_runtime_c.dll` (`include/plc_runtime_c.h`) | Zero Qt; in-process soft-PLC engine, scan scheduling, virtual I/O, forcing, online change, alarms/trace/logging, and built-in LA1 / Modbus / OPC UA servers |
| Remote Client C SDK | `plc_client_c.dll` (`include/plc_client_c.h`) | Zero Qt; pure Winsock LA1 client for connecting out-of-process to standalone `ladderRuntime.exe` or remote devices |
| UI C SDK (Framework-Agnostic) | `plc_ui_c.dll` + `ladderEditorHost.exe` (`include/plc_ui_c.h`) | Zero Qt dependency on the host side; isolates the Qt 6 process via Named Pipe + Job Object + Win32 `HWND` parenting, supporting popup (`OWNED`), panel/tab embedding (`EMBEDDED`), and single-widget views |
| UI Qt 6 Direct-Embed SDK (Optional) | `plc_ui_qt6_c.dll` (`include/plc_ui_qt6_c.h`) | In-process `QWidget*` embedding API for hosts matching the same Qt 6 + MSVC CRT version (scoped theming/dialog isolation without polluting the host `qApp`) |
| C++ RAII Wrappers | `bindings/cpp/ladder_sdk.hpp` | Header-only C++17 wrapper classes (`PlcRuntime` / `PlcClient` / `PlcUi`) |
| C# .NET SDK | `bindings/csharp/LadderApp.Sdk/` | `.NET 8 (net8.0-windows)` P/Invoke bindings and WinForms `PlcHostPanel` embedding control |

## Supported UI Hosting & Child View Modes

- **Window Host Modes (`plc_ui_host_mode_t`)**:
  - `PLC_UI_HOST_STANDALONE`: Standalone top-level window
  - `PLC_UI_HOST_OWNED`: Popup window owned by a host `HWND`
  - `PLC_UI_HOST_EMBEDDED`: Embedded directly into a host panel or `TabPage` as a Win32 `WS_CHILD` window
- **Child View Modes (`plc_ui_view_mode_t`)**:
  - `PLC_UI_VIEW_FULL_IDE`: Full soft-PLC IDE (menu bar, toolbar, status bar, device tree, toolbox, AI panel, etc. can be toggled via `plc_ui_flags_t` bitflags)
  - `PLC_UI_VIEW_POU_EDITOR`: Single POU editor (LD / ST / FBD / SFC / CFC / IL)
  - `PLC_UI_VIEW_LADDER_CANVAS`: Pure ladder diagram canvas (variable declaration pane hidden)
  - `PLC_UI_VIEW_VAR_MONITOR`: POU variable declaration / online watch table
  - `PLC_UI_VIEW_DEVICE_MANAGER`: Device Manager (status / force / trace / alarms / diagnostics / logs / OPC UA / Modbus)
  - `PLC_UI_VIEW_TRACE_VIEW`: Device Manager trace waveform view

## Build & Verification Commands

```powershell
# 1. Build all SDKs and C++ / Qt 6 tests with CMake
cmake -S . -B build
cmake --build build --config Debug --target plc_runtime_c plc_client_c plc_ui_c plc_ui_qt6_c ladderEditorHost plc_qt_demo sdk_phase1_test sdk_phase3_test --parallel

# 2. Run the SDK CTest suite
ctest --test-dir build -C Debug -R "sdk_phase1_test|sdk_phase3_test|sdk_qt_demo_smoke" --output-on-failure

# 3. Build and run the C# .NET WinForms sample
dotnet build sdk/samples/csharp_demo/LadderApp.CSharpDemo.csproj -c Debug -p:Platform=x64
sdk/samples/csharp_demo/bin/x64/Debug/net8.0-windows/LadderApp.CSharpDemo.exe --smoke
```
