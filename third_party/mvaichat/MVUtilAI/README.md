# MVUtilAI 模块

MVUtilAI 是 MVisionFlow 视觉软件中的 **AI 组件专用工具库**（动态库 `MVUtilAI`，工程描述 "Util AI Common Utility Library"）。它的核心职责是**编译并导出 MVUtil 的共享工具实现**（Config/SvgLoader/MVMessageBox/窗口框架等 12 组，通过 `$$PWD/../MVUtil` 引用源码），让 AI 组件（MVAIChat、MVisionAIChat 等）复用通用工具的同时**避免引入 MVision/OpenCV 等重依赖**；模块自身还提供 `ICustomResourceManager` 自定义资源管理器接口与 `InputTextDialog` 输入对话框。

依赖（见 `MVUtilAI.pro`）：仅 Qt 6（core/gui/widgets/svg/xml）与 framelesshelper（QWKWidgets/QWKCore），**不依赖 MVision、Measure2D、MVParamData、OpenCV**。输出物：`MVUtilAI.dll`（导出宏 `MVUTILAI_EXPORT`；同时定义 `MVUTIL_LIBRARY` 使共享代码以导出方式编译）。

## 目录结构总览

| 类别 | 说明 |
|---|---|
| `ICustomResourceManager.*` | 自定义资源管理器接口（本模块独有） |
| `inputtextdialog.* / ui_inputtextdialog.h` | 输入文本对话框（本模块独有） |
| `MVUtilAIGlobal.hpp` | 导出宏 |
| `closebutton.h / Config.hpp / logger.h / mdialog.h / mopengldialog.h / mrundialog.h / MVMessageBox.h / MVUtilGlobal.hpp / mwindow.h / shadowwidget.h / SvgLoader.hpp / switchbox.h / Util.hpp` | MVUtil 共享头文件的**副本**（功能说明见 MVUtil 模块 README） |
| `*.pro / Makefile* / *.vcxproj* / *.rc` | 构建与工程文件 |

---

## 一、本模块独有文件

| 文件 | 类名 | 功能说明 |
|---|---|---|
| `ICustomResourceManager.cpp/.hpp` | ICustomResourceManager | 自定义资源管理器接口：**前置声明 QtNodes 类型（FlowScene/FlowView/NodeDataModel 等），不 include MVision 头文件**，为 AI 组件声明图像获取/显示/字体/颜色等资源回调；`ChangeValueFlag` 枚举定义值变更范围（自身/当前起始/全部/函数块）；实现文件只包含纯虚析构等轻量实现 |
| `inputtextdialog.cpp/.h/.ui` | InputTextDialog | 文本输入对话框：多行文本编辑，重写 `accept()` 保证对话框关闭前先缓存文本（避免 auto-connect 槽晚于 accept 执行导致 `getText()` 返回空） |
| `MVUtilAIGlobal.hpp` | MVUTILAI_EXPORT 宏 | 导入导出宏定义（`MVUTILAI_LIBRARY` 时导出） |
| `ui_inputtextdialog.h` | — | Qt UIC 从 `inputtextdialog.ui` 自动生成的界面头文件 |

## 二、MVUtil 共享头文件副本（功能见 MVUtil 模块）

以下 13 个头文件是 MVUtil 目录同名头文件的副本，**实现由本工程编译**（MVUtilAI.pro 的 SOURCES 引用 `$$PWD/../MVUtil/*.cpp`）：

| 文件 | 类名 | 功能说明 |
|---|---|---|
| `Config.hpp` | Configuration | INI/QSettings 配置读写 |
| `SvgLoader.hpp` | SVGLoader | SVG 图标加载与染色 |
| `MVMessageBox.h` | MVMessageBox | 统一消息框 |
| `closebutton.h` | CloseButton | 三态图标关闭按钮 |
| `shadowwidget.h` | CustomShadowEffect | 自定义阴影效果 |
| `switchbox.h` | SwitchBox | 开关按钮控件 |
| `Util.hpp` | ComapreNaturalString、FileIconProvider 等 | 自然排序等杂项工具 |
| `logger.h` | LogManager | 日志管理器 |
| `mdialog.h` | MDialog | 无边框对话框（QWK） |
| `mwindow.h` | MWindow | 无边框主窗口（QWK） |
| `mrundialog.h` | MRunDialog | 无边框运行对话框 |
| `mopengldialog.h` | MOpenGLDialog | 无边框 OpenGL 对话框 |
| `MVUtilGlobal.hpp` | MVUTIL_EXPORT 宏 | MVUtil 导出宏（本工程定义 `MVUTIL_LIBRARY` 后以导出方式编译共享实现） |

> 说明：MVUtilAI 引用的实现文件位于 `MVUtil/` 目录（Config.cpp、SvgLoader.cpp、MVMessageBox.cpp、closebutton.cpp、shadowwidget.cpp、switchbox.cpp、Util.cpp、logger.cpp、mdialog.cpp、mwindow.cpp、mrundialog.cpp、mopengldialog.cpp），本目录只保留头文件副本供独立编译，详见 MVUtil 模块 README 的构建约定。

---

## 三、构建与工程文件

| 文件 | 说明 |
|---|---|
| `MVUtilAI.pro` | qmake 工程文件（QT 仅 core/gui/widgets/svg/xml；INCLUDEPATH 指向 MVUtil 与 QWK include；链接 QWKWidgets/QWKCore） |
| `Makefile` / `Makefile.Debug` / `Makefile.Release` | qmake 生成的构建脚本 |
| `MVUtilAI.vcxproj` / `.filters` / `.user` | Visual Studio 工程文件 |
| `MVUtilAI_resource.rc` | Windows 资源文件 |
| `MVUtilAI.qtvscr` | Qt Creator 调试器可视化脚本 |

## 四、自动生成文件

`ui_inputtextdialog.h` 由 Qt UIC 工具从 `inputtextdialog.ui` 自动生成，**请勿手动修改**。

---

## 架构约定

- 依赖隔离原则：MVUtilAI 的依赖闭包严格限定为 Qt + QWK，**禁止 include MVision/Measure2D/MVParamData/OpenCV 头文件**（ICustomResourceManager 对 QtNodes 类型仅做前置声明）；AI 组件依赖本库即可获得窗口框架/消息框/配置/日志能力，而不拖入视觉库。
- 导出宏双轨：共享工具实现以 `MVUTIL_LIBRARY`（MVUtil 的宏名）导出到 `MVUtilAI.dll`，链接方（含 MVUtil.dll 本身）以 `MVUTIL_EXPORT` 导入，两库对同一批符号的导出/导入互不冲突。
- 头文件副本须与 `MVUtil/` 目录同名文件保持一致；修改共享工具接口时需同步两处。

---

## 附：全部文件清单核对表（20/20）

| 文件 | 类别 | 已收录 |
|---|---|---|
| closebutton.h | 共享头副本 | ✓ |
| Config.hpp | 共享头副本 | ✓ |
| ICustomResourceManager.cpp、ICustomResourceManager.hpp | 源/头（本模块） | ✓ |
| inputtextdialog.cpp、inputtextdialog.h、inputtextdialog.ui | 源/头/表单（本模块） | ✓ |
| logger.h | 共享头副本 | ✓ |
| mdialog.h | 共享头副本 | ✓ |
| mopengldialog.h | 共享头副本 | ✓ |
| mrundialog.h | 共享头副本 | ✓ |
| MVMessageBox.h | 共享头副本 | ✓ |
| MVUtilAIGlobal.hpp | 头文件 | ✓ |
| MVUtilGlobal.hpp | 共享头副本 | ✓ |
| mwindow.h | 共享头副本 | ✓ |
| shadowwidget.h | 共享头副本 | ✓ |
| SvgLoader.hpp | 共享头副本 | ✓ |
| switchbox.h | 共享头副本 | ✓ |
| ui_inputtextdialog.h | 自动生成 | ✓ |
| Util.hpp | 共享头副本 | ✓ |
