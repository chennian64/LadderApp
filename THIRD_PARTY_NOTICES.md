# 第三方组件与许可声明 / Third-Party Notices

本文件列出 LadderApp 仓库中实际引入的第三方开源组件、其许可协议与仓库内落点，作为合规声明与致谢。
许可全文统一放在 [LICENSES/](LICENSES/) 目录；各组件随源码自带许可文件的（如 `third_party/qwindowkit/LICENSE`、
`third_party/mvaichat/QZXing/LICENSE`、tree-sitter 的 `LICENSE`）以源码内文件为准，本目录可作副本。

> 本项目自身业务代码（`common/`、`editor/`、`runtime/` 等业务模块）采用 **MIT**，见根目录 [LICENSE](LICENSE)。
> `third_party/` 下的组件按各自许可分发，不受本项目 MIT 影响；反之亦然——`third_party/ladder/`（LDmicro）为
> GPL-3.0-or-later，链接进 `ladderEditor` 后对外分发该二进制整体时，GPL-3.0 的源码提供义务覆盖整个二进制。

## 一览表

| 组件 | 版本 | 仓库落点 | 许可（SPDX） | 用途 |
| :--- | :--- | :--- | :--- | :--- |
| [Qt 6](https://www.qt.io/) | 6.x（系统依赖，`find_package(Qt6)`） | 未入库 | LGPL-3.0-only（或 GPL-3.0 / 商业授权） | GUI、图形视图、网络、串口、WebEngine、测试框架 |
| [LDmicro](https://cq.cx/ladder.pl) | 2.3（Qt 6 移植并扩展） | `third_party/ladder/` | GPL-3.0-or-later | 梯形图画布、中间码与仿真引擎 |
| [SOEM](https://github.com/OpenEtherCATsociety/SOEM) | 随 `deps` 头文件分发 | `third_party/ethercat/deps/include/{soem,osal,oshw}/` | GPL-2.0-or-later（附例外条款，见头文件） | EtherCAT 主站协议栈 |
| [Npcap / WinPcap SDK](https://npcap.com/) | 随 `deps` 头文件分发 | `third_party/ethercat/deps/include/wpcap/` | BSD-3-Clause 及 LBNL 4 条款（各头文件保留原始声明） | 原始以太网帧收发（wpcap） |
| [open62541](https://open62541.org/) | v1.5.8 | `third_party/open62541/` | MPL-2.0 | OPC UA 服务端（运行时）与客户端（编辑器） |
| [nlohmann/json](https://github.com/nlohmann/json) | v3.11.2 | `third_party/nlohmann/json.hpp` | MIT | `.ldproj` 工程模型、LA1 协议与配置 JSON 序列化 |
| [QWindowKit](https://github.com/stdware/qwindowkit) | 1.5.1.0 | `third_party/qwindowkit/` | Apache-2.0 | Qt 无边框窗口与自定义标题栏 |
| [QZXing](https://github.com/ftylitak/qzxing) + [zxing-cpp](https://github.com/zxing-cpp/zxing-cpp) | 随源码分发 | `third_party/mvaichat/QZXing/` | Apache-2.0 | AI 助手模块的二维码识别/生成（随 AI 模块可选） |
| [libssh2](https://libssh2.org/) | 随 `third_party/libssh2` 头文件分发 | `third_party/mvaichat/third_party/libssh2/` | BSD-3-Clause | AI 助手的远程 SSH/SFTP 能力（可选） |
| [tree-sitter](https://github.com/tree-sitter/tree-sitter) + [tree-sitter-bash](https://github.com/tree-sitter/tree-sitter-bash) | 随源码分发 | `third_party/mvaichat/MVAIChat/tree-sitter/` | MIT | AI 助手的 Bash 命令 AST 解析与权限评估（可选） |
| 前端打包产物（Monaco Editor / Shiki / PDF.js / Mermaid / marked / three.js / docx-preview / Bootstrap 等） | 随构建产物分发 | `third_party/mvaichat/MarkdownRender/` | MIT / Apache-2.0 | AI 助手聊天渲染面板（Vite 打包的第三方前端库） |
| Node sidecar 依赖（`@modelcontextprotocol/sdk`、`open`、TypeScript、esbuild、pkg 等） | 见 `package.json` / `package-lock.json` | `third_party/mvaichat/MCPNodeSidecar/` | MIT / Apache-2.0 | AI 助手 MCP 伴生进程（Node.js） |

`third_party/mvaichat/` 整棵树通过编辑器选项 `-DLADDER_ENABLE_AI=OFF` 可整体关闭，关闭后不参与构建与分发。

## 许可全文对应

| 许可 | 文件 |
| :--- | :--- |
| Apache-2.0 | [LICENSES/Apache-2.0.txt](LICENSES/Apache-2.0.txt) |
| MIT | [LICENSES/MIT.txt](LICENSES/MIT.txt)（版权行见本文件及源码内的组件声明） |
| BSD-3-Clause | [LICENSES/BSD-3-Clause.txt](LICENSES/BSD-3-Clause.txt)（版权行见源码内的组件声明） |
| MPL-2.0 | [LICENSES/MPL-2.0.txt](LICENSES/MPL-2.0.txt) |
| GPL-2.0 | [LICENSES/GPL-2.0.txt](LICENSES/GPL-2.0.txt) |
| GPL-3.0 | [LICENSES/GPL-3.0.txt](LICENSES/GPL-3.0.txt) |

## 版权归属提示

- `third_party/ladder/`：Copyright © 2007 Jonathan Westhues（LDmicro），GPL-3.0-or-later。
- `third_party/ethercat/deps/include/soem/`：Copyright © 2006-2025 Arthur Ketels、Speciaal Machinefabriek Ketels v.o.f.、RT-Labs AB。
  仓内头文件按 **GPL-2.0 附例外条款** 分发；上游 SOEM 现已改为 **GPL-3.0 / 商业双许可**（商业产品需向 rt-labs.com 取得授权），
  对外分发二进制前应确认所用版本对应的许可。
- `third_party/ethercat/deps/include/wpcap/`：各头文件分别保留 Politecnico di Torino / CACE / WIDE / Regents 等版权行，
  按其文件中声明的 BSD 条款使用。Npcap 本体为 Insecure.Com LLC 的产品，仅头文件入库（`.lib` 未跟踪，需本地自行提供）。
- `third_party/open62541/`：Copyright © 2014-2021 open62541 贡献者，MPL-2.0（文件级弱著佐权，修改其源码需回馈修改部分）。
- `third_party/nlohmann/json.hpp`：Copyright © 2013-2022 Niels Lohmann，MIT，SPDX 标识见文件头。
- `third_party/qwindowkit/`：Copyright © stdware 及贡献者，Apache-2.0，完整许可见 `third_party/qwindowkit/LICENSE`。
- `third_party/mvaichat/QZXing/`：Copyright © ftylitak 及 QZXing 贡献者，Apache-2.0，完整许可见 `third_party/mvaichat/QZXing/LICENSE`。
- `third_party/mvaichat/MVAIChat/tree-sitter/`：tree-sitter Copyright © 2018 Max Brunsfeld；tree-sitter-bash Copyright © 2017 Max Brunsfeld，均 MIT。
- `third_party/mvaichat/third_party/libssh2/`：Copyright © 2004-2023 libssh2 项目贡献者，BSD-3-Clause。
- `third_party/mvaichat/MarkdownRender/`、`MCPNodeSidecar/`：版权归各前端/npm 上游库作者所有，许可证以各组件的 `package.json` 与产物头注为准。

## English summary

`LICENSES/` holds the full license texts; the table above maps every third-party component vendored under
`third_party/` (plus the external Qt 6 dependency) to its SPDX identifier, in-repo path, and use site.
Components under `third_party/mvaichat/` are optional and excluded from the build when configuring with
`-DLADDER_ENABLE_AI=OFF`. LadderApp's own source code is MIT-licensed (see [LICENSE](LICENSE)); `third_party/`
components keep their own licenses, and the GPL-3.0-or-later `third_party/ladder/` means binaries that link it
(as `ladderEditor` does) remain subject to GPL-3.0 when redistributed.
