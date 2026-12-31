# LadderApp

English | [简体中文](README_ZH.md)

An IEC 61131-3 soft PLC development environment and runtime suite, including a graphical & text-based programming IDE (`ladderEditor`), a virtual/real-time soft PLC runtime (`ladderRuntime`), CLI and MCP tools (`ladderCli` / `ladderMcp`), an EtherCAT virtual slave simulator (`ethercatSim`), and a pure C ABI SDK (`sdk/`) for external host applications.

## Screenshots

| Dark theme | Light theme |
| :---: | :---: |
| ![Ladder editor – dark theme](screenshots/ladder-editor-dark.png) | ![Ladder editor – light theme](screenshots/ladder-editor-light.png) |

> Ladder editor in `ladderEditor` (sample project `complex_line.ldproj`): device tree on the left, variable
> declaration and ladder canvas in the centre, toolbox on the right, message panel and online status bar at the bottom.

## Core Modules

| Directory | Key CMake Targets | Description |
| :--- | :--- | :--- |
| `common/` | `common` | `.ldproj` project model, IR model, ST declaration linker, IEC library metadata, LA1 protocol, and direct addressing |
| `stengine/` | `stengine` | Structured Text (ST) lexer/parser and IR compiler engine |
| `ieccore/` | `ieccore` | FBD, SFC, and IL compilers plus IEC 61131-10 PLCopen XML import/export |
| `irvm/` | `irvm` | Cross-platform IR bytecode interpreter (breakpoints, variable forcing, motion host seams) |
| `irnative/` | `irnative` | IR-to-C native code backend and compiled execution runtime |
| `motion/` | `motion` | Motion control layer (pure C++17, no Qt): single-axis state machine, trajectory planning, and arbitration |
| `runtime/` | `runtimecore`, `ladderRuntime` | Soft PLC scan scheduler, LA1 device service, Modbus TCP slave, OPC UA server, retain/persistent storage, alarms, and trace |
| `editor/` | `editorcore`, `ladderEditor` | Qt 6 multi-language IDE (LD / ST / FBD / SFC / CFC / IL), device manager, HMI visualization, and online debugging/monitoring |
| `plctools/` | `plctools`, `ladderCli`, `ladderMcp` | Offline compilation, diagnostics, and MCP tool interface |
| `ethercatsim/` | `ethercatsimcore`, `ethercatSim` | EtherCAT virtual slave simulator (no Qt) |
| `sdk/` | `plc_runtime_c`, `plc_client_c`, `plc_ui_c`, `plc_ui_qt6_c`, `ladderEditorHost` | Soft PLC C ABI SDK, C++17 RAII wrappers, and C# (.NET 8) / Qt 6 host integration samples; see [sdk/README_EN.md](sdk/README_EN.md) |
| `third_party/` | `ladder`, `ethercat`, `open62541`, `qwindowkit`, `mvaichat` | Ladder canvas & simulation, EtherCAT, OPC UA, frameless windowing, and built-in AI assistant modules |
| `samples/` | — | `.ldproj` sample projects |
| `test/` | — | Layered regression test suite (`unit` / `network` / `e2e`, etc.) |

## Prerequisites

- **OS**: Windows (x64)
- **Build Tools**: CMake >= 3.21, Visual Studio 2022 / MSVC (C++17)
- **Qt**: Qt 6 (with `Core`, `Gui`, `Widgets`, `Xml`, `Svg`, `Network`, `Test`, `PrintSupport`)
- **Optional (C# SDK & Samples)**: .NET 8 SDK (target framework `net8.0-windows`)

## Build & Test

### 1. Configure and Full Build

```powershell
cmake -S . -B build
cmake --build build --config Debug --parallel
```

> Pass `-DLADDER_ENABLE_AI=OFF` to disable the built-in AI assistant (`MVAIChat`) dependency in the editor.

### 2. Run Main App & Tests

```powershell
# Run editor self-test
build\editor\Debug\ladderEditor.exe --selftest

# Run CTest unit tests
ctest --test-dir build -C Debug -L unit --output-on-failure

# Run all non-GUI CTest tests (including network / e2e)
ctest --test-dir build -C Debug -LE gui --output-on-failure
```

### 3. Build & Verify the Soft PLC C SDK (C++ / Qt 6 / C# .NET)

```powershell
# Build Runtime / Client / UI C SDKs, host process, samples, and tests
cmake --build build --config Debug --target plc_runtime_c plc_client_c plc_ui_c plc_ui_qt6_c ladderEditorHost plc_qt_demo sdk_phase1_test sdk_phase3_test --parallel

# Run SDK CTest suite
ctest --test-dir build -C Debug -R "sdk_phase1_test|sdk_phase3_test|sdk_qt_demo_smoke" --output-on-failure

# Build and run the C# .NET WinForms sample (runtime, remote client, popup / embedded tab / single-widget views)
dotnet build sdk/samples/csharp_demo/LadderApp.CSharpDemo.csproj -c Debug -p:Platform=x64
sdk/samples/csharp_demo/bin/x64/Debug/net8.0-windows/LadderApp.CSharpDemo.exe --smoke
```

For details on the C ABI design, the three UI host modes (standalone/owned popup, embedded panel/tab, single child widget view), and `.NET` / `Qt 6` integration, see [sdk/README_EN.md](sdk/README_EN.md).

## Third-Party Libraries & Licensing

LadderApp builds upon the following open-source libraries (many thanks to their authors and communities). The complete
inventory (versions, in-repo locations, SPDX identifiers, copyright notes) is in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md); full license texts are under [LICENSES/](LICENSES/):

| Library | Location / Integration | License | Usage |
| :--- | :--- | :--- | :--- |
| [Qt 6](https://www.qt.io/) | External (`find_package(Qt6)`) | LGPL-3.0-only / GPL-3.0 / Commercial | Cross-platform GUI, graphics view, networking, and test framework |
| [LDmicro](https://cq.cx/ladder.pl) | `third_party/ladder/` | GPL-3.0-or-later | Ladder Diagram (LD) canvas, intermediate code, and simulation base (ported & extended for Qt 6) |
| [SOEM](https://github.com/OpenEtherCATsociety/SOEM) & [Npcap / WinPcap](https://npcap.com/) | `third_party/ethercat/deps/` | GPL-2.0-only + linking exception / BSD-3-Clause | EtherCAT master stack and raw Ethernet frame transport |
| [open62541](https://open62541.org/) (v1.5.8) | `third_party/open62541/` | MPL-2.0 | OPC UA server (runtime) and client (editor) stack |
| [nlohmann/json](https://github.com/nlohmann/json) (v3.11.2) | `third_party/nlohmann/json.hpp` | MIT | JSON serialization for `.ldproj` project files, LA1 protocol, and settings |
| [QWindowKit](https://github.com/stdware/qwindowkit) (v1.5.1.0) | `third_party/qwindowkit/` | Apache-2.0 | Frameless window & custom title bar integration for Qt |
| [tree-sitter](https://github.com/tree-sitter/tree-sitter) / [QZXing](https://github.com/ftylitak/qzxing) / [libssh2](https://libssh2.org/) | `third_party/mvaichat/` (optional) | MIT / Apache-2.0 / BSD-3-Clause | Built-in AI assistant (`MVAIChat`) dependencies; excluded entirely when `-DLADDER_ENABLE_AI=OFF` |

> LadderApp is licensed under **GPL-3.0-or-later**, see [LICENSE](LICENSE) — the same license as `third_party/ladder/`
> (LDmicro, GPL-3.0-or-later). All other `third_party/` components (Apache-2.0 / MIT / BSD-3-Clause / MPL-2.0) are
> GPL-3.0-compatible. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for details.
