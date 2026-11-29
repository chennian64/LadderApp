# MarkdownRender 模块

MarkdownRender 是 MVisionFlow 视觉软件中的 **Markdown 渲染 / QWebEngine 宿主库**（动态库 `MarkdownRender`，导出宏 `MDLIB_EXPORT`），基于 Qt 6 构建，是 AI 聊天前端与各类 HTML 数据可视化视图的统一宿主。

**定位**：提供 QWebEngine 封装（`MarkdownView` / `CustomWebView` / `CustomWebPage`）、Markdown 与 AI 聊天的 JS 桥接对象（`MarkdownRender` / `AIChatRender`）、AI 文件操作工具引擎（`FileToolEngine`）、后台长程命令管理（`BackgroundCommandManager`）、文件备份（`BackupManager`），以及随 qrc 打包的全部前端资源（HTML / JS / CSS / 字体）。

**依赖**：Qt 6（core / gui / widgets / **webenginewidgets** / network）；输入模拟工具额外链接 user32（Windows）/ X11+Xtst（Linux）/ ApplicationServices+Carbon（macOS）。

**输出物**：`MarkdownRender` 动态库（含 `markdown.qrc` 内嵌的前端资源，改动前端须重建本库并重启应用生效）。

## 目录结构总览

| 类别 | 说明 |
|---|---|
| `MarkdownRender.*` / `MarkdownView.*` | Markdown 渲染核心与视图宿主 |
| `AIChatRender.*` | AI 聊天前端桥接对象（QWebChannel 接口面） |
| `FileToolEngine.*` | AI 文件/网络/输入模拟工具执行引擎 |
| `BackgroundCommandManager.*` | 后台长程命令（detached 进程 + 日志哨兵）管理 |
| `BackupManager.*` | 文件备份与磁盘空间检查 |
| `CustomWebView.*` / `CustomWebPage.*` | QWebEngine 视图/页面定制（文件拖放、DevTools、JS 控制台转发） |
| `*.html` | 各类内嵌视图页面（Markdown 编辑、图表、统计、3D、仪表盘、GRR、饼图、ROI 绘制、帮助等） |
| `*.js` / `*.css` | 前端库与页面脚本（marked / mermaid / highlight.js / KaTeX / ECharts / three.js 等） |
| `libs/` `assets/` `fonts/` | 第三方库、Monaco worker、KaTeX / FontAwesome 字体 |
| `markdown.qrc` | Qt 资源清单（全部前端资源编译进 DLL） |
| `*.pro / Makefile* / *.vcxproj* / *.rc` | 构建与工程文件 |

---

## 一、C++ 核心（QWebEngine 宿主与桥接）

| 文件 | 类名 | 功能说明 |
|---|---|---|
| `MarkdownRender.h/.cpp` | `MarkdownRender` | Markdown 内容/主题模型桥接对象：`setContent`/`setTheme`/`triggerAction` 及对应信号，通过 QWebChannel 暴露给 markdown.html |
| `MarkdownView.h/.cpp` | `MarkdownView` | 视图宿主工厂：`createView`（Markdown 编辑）、`createAIMarkdownView`、`createAIChatView`、`createChartView`、`createStatisticsView`、`createCameraLensView`、`createExpView`、`createLensRelationView`、`createGlobalHelpView`、`createHelpView`、`createDashboardView`、`create3DView`、`createGRRView`、`createDrawROIView`、`createRuntimePieView`、`createYieldPieView`；含 `exportToPDF`/`saveHTML`/`toggleDevTools`；DLL 加载时全局开启 Chromium OnDeviceWebSpeech 特性 |
| `CustomWebView.h/.cpp` | `CustomWebView` | QWebEngineView 定制：文件拖放（`fileDropped` 信号）、首屏强制重渲染、DevTools 窗口管理、WebEngine 设置初始化 |
| `CustomWebPage.h/.cpp` | `CustomWebPage` | QWebEnginePage 定制：JS 控制台消息转发到 Qt 日志（qCritical/qWarning/qInfo）、文件选择对话框、F12 快捷键触发 `devToolsRequested` |
| `mddefines.h` | — | 导出宏定义（`MDLIB_EXPORT`，由 `MDLIB_LIBRARY` 控制导出/导入） |
| `MVAIChat_resource.rc` / `MarkdownRender_resource.rc` | — | Windows 资源文件（版本信息/图标） |

## 二、AI 聊天与工具执行

| 文件 | 类名 | 功能说明 |
|---|---|---|
| `AIChatRender.h/.cpp` | `AIChatRender` | AI 聊天前端总桥接对象（同时实现 `QAbstractNativeEventFilter` 处理全局热键/系统事件）。提供消息流式渲染数据源、工具调用状态、重写/分支/复制/导出、文件变更追踪与撤销、技能安装、目录浏览、后台任务面板、提问与目录外确认队列、微信桥接、搜索、音频/图片输入、prompt 优化、系统通知/外部链接、会话列表增删改查等全套 `Q_INVOKABLE` 接口 |
| `FileToolEngine.h/.cpp` | `FileToolEngine` | AI 文件工具执行引擎：统一 `execute(name, args)` 入口，实现 readFile / editFile / writeFile / shell / grep / glob / webfetch / websearch（含 DeepSeek Search API provider）/ applyPatch / screenshot / readMedia 及鼠标/键盘输入模拟工具；含路径规范化与校验、二进制检测、模糊匹配、per-file 互斥锁、后台命令管理、屏幕比例坐标系换算（screenshot↔mouse） |
| `BackgroundCommandManager.h/.cpp` | `BackgroundCommandManager` | 后台长程命令管理器（OpenHands/Claude Code 风格）：`startDetached` 启动并重定向输出到会话级日志文件，以 `<<<BG_DONE>>> exit=N` 哨兵行标记完成；`start`/`report`/`kill`/`removeFinished`/`stopAll`/`tasksJson`；Windows 生成 .ps1 + taskkill /T，Unix 生成 .sh + SIGKILL |
| `BackupManager.h/.cpp` | `BackupManager` | 文件备份管理：`createBackup`（.bak.时间戳）、`verifyBackup`、`backupForRefactor`（批量）、`isBuildArtifact` 过滤、磁盘空间检查 |

## 三、独立小程序 / 自检（未纳入 .pro）

| 文件 | 说明 |
|---|---|
| `BackgroundCommandManagerSelfTest.cpp` | BackgroundCommandManager 最小自检：验证 start 即时返回、sentinel 完成检测、轮询逻辑（断言失败返回非 0） |
| `bg_demo.cpp` | 后台长程任务演示：驱动 BackgroundCommandManager，模拟 AI 在命令运行期间继续工作、`__bg_status` 轮询语义 |

---

## 四、内嵌 HTML 页面（qrc 资源）

| 文件 | 关联视图 | 功能说明 |
|---|---|---|
| `markdown.html` | `createView` | Markdown 渲染/编辑页面（marked + KaTeX + mermaid + highlight.js） |
| `markdown_edit.html` | `createView(edit=true)` | Markdown 编辑模式页面 |
| `ai_markdown.html` | `createAIMarkdownView` | AI 回复 Markdown 流式渲染页 |
| `ai_chat.html` | `createAIChatView` | AI 聊天主页面（assistant-ui 前端，挂接 `AIChatRender`） |
| `view_chart.html` | `createChartView` | Chart.js 图表页 |
| `view_statistics.html` | `createStatisticsView` | 统计报表页（PapaParse + simple-statistics） |
| `view_camera_lens.html` | `createCameraLensView` | 相机-镜头参数页 |
| `view_exp.html` | `createExpView` | 曝光实验页 |
| `view_lens_relation.html` | `createLensRelationView` | 镜头关系页 |
| `view_dashboard.html` | `createDashboardView` | 仪表盘页 |
| `view_3d.html` | `create3DView` | three.js 三维点云视图 |
| `view_grr.html` | `createGRRView` | GRR（量具重复性再现性）分析页 |
| `view_runtime_pie.html` | `createRuntimePieView` | 运行时占比饼图 |
| `view_yield_pie.html` | `createYieldPieView` | 良率饼图 |
| `draw_roi.html` | `createDrawROIView` | ROI 交互绘制页（libs/draw/*） |
| `help_global.html` | `createGlobalHelpView` | 全局帮助页（tools_cat.js 工具目录） |
| `help_document.html` | `createHelpView` | 文档帮助页 |

## 五、前端脚本与样式（qrc 资源）

| 文件 | 功能说明 |
|---|---|
| `assistant-ui.js` / `assistant-ui.css` / `assistant-ui.js.map` | AI 聊天前端主程序（React 构建产物）与样式 |
| `qwebchannel.js` | Qt WebChannel JS 客户端库 |
| `marked.min.js` | Markdown 解析器 |
| `mermaid.min.js` | Mermaid 图表渲染 |
| `highlight.min.js` + `github.min.css` + 各语言模块 `*.min.js` | 代码高亮引擎与语言包：`highlight.min.js` 自带 common 36 种（含 swift/rust/toml），其余（powershell/dos/dockerfile/cmake/http/nginx/matlab/dart/scala/groovy/julia/protobuf/glsl/haskell/elixir/fsharp/clojure/latex/iecst/bison）按 `ai_chat.html` 里的 `<script>` 列表补齐。`qmake.min.js` / `nsis.min.js` 是本仓库手写的（hljs 上游没有），对应 Qt 的 `.pro/.pri`（别名 pro/pri/prf）与安装脚本 `.nsi/.nsh`（别名 nsi/nsh）；`.ui` 走 `xml`，`CMakeLists.txt` 走 `cmake`。编辑器侧同一套映射见 `assistant-ui-build/src/stores/editorStore.ts` 的 `detectLanguage()` 与 `src/monacoTextMate.ts`（Monaco 内置没有 cmake/qmake/nsis，三个 id 在那里注册） |
| `katex.min.js` / `auto-render.min.js` / `katex.min.css` / `tex-mml-chtml.js` | KaTeX 数学公式渲染（TeX/MML→CHTML） |
| `chart.js` | Chart.js 图表库 |
| `three.min.js` / `OrbitControls.js` / `pointcloud.js` | three.js 三维渲染与点云绘制 |
| `xlsx.full.min.js` | SheetJS 表格读写 |
| `all.min.css` | FontAwesome 全量样式 |
| `bootstrap.bundle.min.js` / `bootstrap.min.css` | Bootstrap 5 组件库 |
| `styles.css` / `script.js` | 通用页面样式与脚本 |
| `tools_cat.js` | 工具分类目录数据（帮助页使用） |
| `libs/chart.min.js` `libs/echarts.min.js` `libs/chartjs-plugin-annotation.min.js` `libs/highlight.min.js` `libs/javascript.min.js` `libs/monokai.min.css` `libs/xlsx.full.min.js` `libs/papaparse.min.js` `libs/simple-statistics.min.js` `libs/font-awesome.min.css` | 第三方库副本（图表/ECharts/高亮/CSV 解析/统计/图标） |
| `libs/draw/CameraForm.js` `libs/draw/core/Constants.js` `libs/draw/core/ROIData.js` `libs/draw/core/TransformHelper.js` `libs/draw/rendering/CanvasRenderer.js` | ROI 绘制前端（相机表单、ROI 数据模型、坐标变换、Canvas 渲染器） |
| `assets/*.worker*.js(.map)` | Monaco Editor Web Worker（css/editor/html/json/ts）及 pdf worker map |
| `fonts/KaTeX_*.woff2` | KaTeX 数学字体（AMS/Main/Math/SansSerif/Script/Size1-4/Typewriter） |
| `libs/webfonts/fa-*.woff2` | FontAwesome 图标字体（brands/regular/solid） |

---

## 六、构建与工程文件

| 文件 | 说明 |
|---|---|
| `MarkdownRender.pro` | qmake 工程文件（TEMPLATE=lib，依赖 webenginewidgets，定义 `MDLIB_LIBRARY`/`MDFLIB_DLL`，链接输入模拟平台库） |
| `markdown.qrc` | Qt 资源清单（全部前端资源） |
| `Makefile` / `Makefile.Debug` / `Makefile.Release` / `Makefile.Release.Debug` / `Makefile.Release.Release` | qmake 生成的构建脚本 |
| `MarkdownRender.vcxproj` / `.filters` / `.user` | Visual Studio 工程文件 |
| `MVAIChat.vcxproj` / `.filters` | 历史遗留工程文件（库曾用名 MVAIChat） |
| `MarkdownRender.qtvscr` | Qt Creator 调试器可视化脚本 |
| `mocinclude.opt` | qmake MOC 依赖中间文件 |
| `md_build_log.txt` | 前端构建日志 |
| `test.md` | Markdown 渲染测试样例 |

---

## 全部文件清单核对表（125 个，排除 debug/release）

```
ai_chat.html
ai_markdown.html
AIChatRender.cpp
AIChatRender.h
all.min.css
assets\css.worker-D5CnIHDn.js
assets\css.worker-D5CnIHDn.js.map
assets\editor.worker-BzmkcFJk.js
assets\editor.worker-BzmkcFJk.js.map
assets\html.worker-BfE9yPmH.js
assets\html.worker-BfE9yPmH.js.map
assets\json.worker-Bqwz7SW9.js
assets\json.worker-Bqwz7SW9.js.map
assets\pdf.worker.min-yCxm8xRV.js.map
assets\ts.worker-CndiIOeZ.js
assets\ts.worker-CndiIOeZ.js.map
assistant-ui.css
assistant-ui.js
assistant-ui.js.map
auto-render.min.js
BackgroundCommandManager.cpp
BackgroundCommandManager.h
BackgroundCommandManagerSelfTest.cpp
BackupManager.cpp
BackupManager.h
bg_demo.cpp
bootstrap.bundle.min.js
bootstrap.min.css
chart.js
cpp.min.js
csharp.min.js
CustomWebPage.cpp
CustomWebPage.h
CustomWebView.cpp
CustomWebView.h
draw_roi.html
FileToolEngine.cpp
FileToolEngine.h
fonts\KaTeX_AMS-Regular.woff2
fonts\KaTeX_Main-Bold.woff2
fonts\KaTeX_Main-Italic.woff2
fonts\KaTeX_Main-Regular.woff2
fonts\KaTeX_Math-BoldItalic.woff2
fonts\KaTeX_Math-Italic.woff2
fonts\KaTeX_SansSerif-Regular.woff2
fonts\KaTeX_Script-Regular.woff2
fonts\KaTeX_Size1-Regular.woff2
fonts\KaTeX_Size2-Regular.woff2
fonts\KaTeX_Size3-Regular.woff2
fonts\KaTeX_Size4-Regular.woff2
fonts\KaTeX_Typewriter-Regular.woff2
github.min.css
help_document.html
help_global.html
highlight.min.js
java.min.js
javascript.min.js
katex.min.css
katex.min.js
libs\chart.min.js
libs\chartjs-plugin-annotation.min.js
libs\draw\CameraForm.js
libs\draw\core\Constants.js
libs\draw\core\ROIData.js
libs\draw\core\TransformHelper.js
libs\draw\rendering\CanvasRenderer.js
libs\echarts.min.js
libs\font-awesome.min.css
libs\highlight.min.js
libs\javascript.min.js
libs\monokai.min.css
libs\papaparse.min.js
libs\simple-statistics.min.js
libs\webfonts\fa-brands-400.woff2
libs\webfonts\fa-regular-400.woff2
libs\webfonts\fa-solid-900.woff2
libs\xlsx.full.min.js
Makefile
Makefile.Debug
Makefile.Release
Makefile.Release.Debug
Makefile.Release.Release
markdown.html
markdown.qrc
markdown_edit.html
MarkdownRender.cpp
MarkdownRender.h
MarkdownRender.pro
MarkdownRender.qtvscr
MarkdownRender.vcxproj
MarkdownRender.vcxproj.filters
MarkdownRender.vcxproj.user
MarkdownRender_resource.rc
MarkdownView.cpp
MarkdownView.h
marked.min.js
md_build_log.txt
mddefines.h
mermaid.min.js
mocinclude.opt
MVAIChat.vcxproj
MVAIChat.vcxproj.filters
MVAIChat_resource.rc
OrbitControls.js
pointcloud.js
python.min.js
qwebchannel.js
script.js
styles.css
test.md
tex-mml-chtml.js
three.min.js
tools_cat.js
view_3d.html
view_camera_lens.html
view_chart.html
view_dashboard.html
view_exp.html
view_grr.html
view_lens_relation.html
view_runtime_pie.html
view_statistics.html
view_yield_pie.html
xlsx.full.min.js
xml.min.js
```

## 架构约定

- 前端与 C++ 通过 QWebChannel 桥接：页面内 JS 调用桥接对象的 `Q_INVOKABLE` 方法，C++ 侧通过信号推送数据更新。
- 前端资源全部经 `markdown.qrc` 编译进 DLL；改动前端源码后须在 Qt Creator 重建本库并重启应用，仅刷新页面不生效。
- `AIChatRender` 是宿主导出的超大桥接面，上游由 MVAIChat 库负责实现其背后的数据源（消息历史、流式内容、工具状态等），本库只做数据搬运与 UI 交互转发。
- 输入模拟工具的坐标语义：mouse 工具的 x/y 均为「屏幕比例」(0.0~1.0)，与 screenshot 输出图像缩放解耦。
