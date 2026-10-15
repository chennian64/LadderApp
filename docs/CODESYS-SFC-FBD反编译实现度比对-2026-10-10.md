# CODESYS SFC / FBD 反编译实现度比对（2026-10-10）

> **读这份文档的正确方式（2026-10-15 补）**：**从文末的落地批次（§6/§7）往前读**。
> §0–§3 那几张表写于 10-10，之后的批次陆续补落了十几项但**没有回填前面的表**，
> 只读 §3 会得到一份假缺口清单（盒图标 / 可扩展输入 / 正交走线 / 引脚修饰绘制与编译 /
> 断点单步强制 / diff / SFC 输入助手 / 工具箱拖放 / 步在线时间 / PLCopen 通道 都已落）。
> 本轮复核 + 补齐的完整结论见 `docs/CODESYS差异复盘与补齐-2026-10-15.md`；
> 其中本文**当时记档过头的两处**也在那份文档点名（"设备侧只走 opDocLines"其实已下发元素断点、
> §1.6 行 108 的"Diff 未见"与 `editor/SfcDiff.cpp` 冲突）。

> 比对对象：
> - **SFC 对标**：`.workbuddy/refs/codesys-sfc/` —— `sfc-editor`（155 个 `.cs`，反编译自 `_3S.CoDeSys.SFCEditor`）+ `sfc-object`（89 个 `.cs`，对象模型/构建）。前缀简写 `[SE]` / `[SO]`。
> - **FBD 对标**：`.workbuddy/refs/codesys-nwl/NWLEditor/`（315 个 `.cs`）。该插件 **LD / FBD / IL 三视图共用**，LD 已覆盖部分不再复述（见 `CODESYS反编译实现度比对-2026-10-09.md`），本文只收 FBD 专属/相关。前缀 `[NWL]`。
> - **我方 SFC**：`ieccore/include|src/…/SfcModel.*`、`SfcCompiler.*`（1364 行）、`editor/SfcEditor.*`（2711 行）、`test/unit/sfc_test.cpp`（1412 行）。
> - **我方 FBD**：`ieccore/…/FbdModel.*`、`FbdCompiler.*`（937 行）、`editor/FbdEditor.*`（2461 行）、`test/unit/fbd_test.cpp`（723 行）。
> - **口径**：全部结论回到当前工作树取证（git `8dcb748`，树干净）；行号为取证时值，**判据以符号名为准**。四路原始清点清单见 `.workbuddy/tmp/cmp-{sfc,fbd}-{decomp,ours}.md`。
> - 既有计划 `.trae/documents/sfc-fbd-codesys-enhance_plan.md`（六项补强）：本文逐项核实其"已落/未落"，并补上计划未覆盖的新发现。

---

## 0. 结论速览

**SFC 与 FBD 的"主体"都已对上：SFC 的模型/限定符/分支/宏步子图、FBD 的编辑交互（拖线/端点改接/复制粘贴/自动整理）均已齐；未实现集中在三类——调试可视化（画布写入/断点/单步）、编辑器周边（打印/diff/输入助手）、以及 FBD 的"引脚修饰链"。当前唯一让 `--selftest` 变红的缺口是 FBD 修饰链（2 条断言同一根因）。**

| 维度 | 完成度 | 一句话结论 |
|---|---|---|
| SFC 模型/编译语义 | ~95% | 11 个限定符全语义（含 5 个定时族）、优先级、选择/并行分支、宏步子图、互锁/指示器/步超时；缺 Entry/Exit 槽、MinTime、sfc-variable 属性 |
| SFC 编辑交互 | ~75% | 插入/删除/拖动/连线/汇流排/jump/条件右置全齐；缺剪贴板、工具箱拖放、细粒度插入命令 |
| SFC 监视调试 | ~55% | 步点亮 + 转换真值齐；缺写入/强制、断点、单步、步在线时间 |
| SFC 周边（打印/diff/导出/助手） | ~20% | JSON 全量；**PLCopen SFC 通道已落（10-14，含 LD）**；打印/diff/输入助手未见 |
| FBD 模型/编辑交互 | ~90% | 四图元/POU 块/拖线/改接/复制粘贴/撤销/吸附/自动整理/缩放/编辑锁全齐，多处反超 CODESYS |
| FBD 编译语义 | ~85% | 24 内建块（含 10-14 补的 MIN/MAX）+ 布尔归一化 + 状态登记 + POU 调用；**mod 整链未接**（2 条自检红根因）、EN/ENO 与可扩展输入缺 |
| FBD 监视调试 | ~50% | 值芯片 + 编辑锁 + F7 定位齐；缺强制/断点/单步 |
| FBD 周边 | ~15% | JSON 全量；PLCopen 有体但缺 mod/引脚准度；打印/diff 未见 |

三个最该记住的判断：

1. **差的全在"周边"与"调试"，不在主体。** SFC 的 244 个反编译文件里，图元/命令/限定符/分支语义的主体部分我方已等价实现；FBD 的编辑交互甚至局部反超（CODESYS 没有画布幽灵/自动整理）。未实现项集中在：调试可视化（写入/强制、断点、单步）、编辑器周边（打印、diff、输入助手）、高级对象机制（运行期 Flags、属性体系、Entry/Exit 动作）。
2. **FBD 修饰链是当前唯一"测试已经红"的缺口。** `--selftest` 两条 FBD 断言失败（`SelfTest.cpp:914-915` N 修饰未生成 kNot、`:936-939` S 修饰落 block 输入脚应报错却通过）同一根因：**`FbdCompiler` 完全不读 `FbdEdge::mod`**（全文件无 `.mod`/`EffectiveInput` 匹配）；模型字段与 JSON 往返已落（`FbdModel.cpp:138-139/191-192`）。对应 enhance_plan 的 FBD ②③项，均未落。
3. **SFC/FBD 的"周边空洞"与 LD 是同一批东西。** 打印（LD 已有轻量分页 `PaintPagedPixmap`）、元素级断点、单步在 LD 侧已落地；SFC/FBD 画布未接。建议沿"LD 打磨 → SFC → FBD"同一口径推进，避免三套做法。

---

## 1. SFC 比对（对标 244 个反编译文件）

### 1.1 模型与元素族

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 元素族（Step/Transition/Action/Jump/Branch/Macro） | `[SE]SFCStepCell/SFCTransitionCell/SFCActionCell/SFCJumpCell/SFCBranchCell/SFCMacroCell.cs` | 模型 `SfcModel.hpp:88-140`；图元 `SfcEditor.h/.cpp` | 齐（形态差异：分支靠结构表达、jump 靠转换标记，无独立 cell 类） |
| 初始步 | 三模式 `[SE]SFCInitStepMode.cs:3`（SetFirst/Reset/Contains）；打开时无初始步自动补 `[SE]SFCEditor.cs:1325-1330` | `SfcStep.initial`（对话框勾选，无双框三模式概念） | 部分（缺"打开自动补"，我方编译直接报"无初始步"） |
| 终止步 | 对侧未见对应（`SFCFinalElementFinder` 是段末元素，非 final step） | `SfcStep.final`（琥珀双框、编译不变） | **我方超集** |
| 宏步 | 宏对象 + ZoomMacro 就地放大（`[SE]SFCMacroCell.cs:11`、`SFCViewer.cs:267`） | `SfcStep.subchart` 按值内嵌子图 + "编辑子图…"独立窗口（`SfcEditor.cpp:1541-1587`、`SfcEditor.h:327-329`） | 齐（形态不同，等价） |
| 步超时 | MinTime/MaxTime 属性（`[SO]SFCAttributeFactory.cs:38/40`） | `timeout/timeoutFlag`（`SfcModel.hpp:105-106`，超时监视位） | 部分（≈MaxTime；缺 MinTime） |
| 互锁/指示器/终止步互斥 | 对侧未见（S7-GRAPH 系扩展） | `interlock/indicators`（`SfcModel.hpp:65-72`；编译 `SfcCompiler.cpp` 校验） | **我方超集** |
| 操作顺序（ordering） | 元素顺序 + `CalcActiveTransOnly` 选项 | 转换 `priority` ⊕ 图形顺序（`SfcCompiler.cpp:979-989`） | 齐（口径不同，语义等价） |
| 条件语言 | ST（转义用） | ST + IL（`SfcModel.hpp:127-136`；IL 追加 `ST <目标>` 取累加器） | **我方超集** |
| 自由坐标 + Relayout | `[SE]SFCCellLayouter.cs:18` 游标布局 | 步存 x/y；`Relayout()` 吸附（`SfcEditor.cpp:1405-1422`） | 齐 |

### 1.2 动作体系与限定符

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 限定符全集 | 集合由库 FB `SFCActionControl` 端口驱动，代码不硬编码（`[SO]QualifierInputAssistantCategory.cs:66`） | 11 个硬名单 N/S/R/P/P1/P0/L/D/SD/DS/SL，单一事实源（`SfcModel.cpp:12-13`） | 齐（对齐 IEC 全集；来源形态不同） |
| 限定符编译语义 | `[SO]SFCGeneratorStep/Trans.cs`（生成 ST） | 每限定符独立发射：S/R 双遍、P/P1/P0 边沿、L/D 时间窗、SD/DS/SL 存储表（`SfcCompiler.cpp:1122-1191`、`1254-1283`） | 齐（16 组单测逐条验证，`sfc_test.cpp:329-548`） |
| 定时限定符 | MinTime/MaxTime pragma（`[SO]SFCImplementationsCollector.cs:302/573/755`） | `_t0/_srt/_rrt` 槽 + `OP_TIME_NOW` 每拍推进（`SfcCompiler.cpp:844-917`） | 齐 |
| 动作挂接（引用/内联） | 链接/内嵌/默认三选（`[SE]AddStepActionChoiceControl.cs:48`） | 引用式（`action` 名）/内联式（`body`），内联合成 `INL_<步>_<序号>`（`SfcModel.hpp:53-58`） | 齐（形态不同） |
| Entry/Exit 动作槽（E/X） | `[SE]SFCInternalActionCell.cs:9`（画 "E"/"X"），`AddEntryActionCommand/AddExitActionCommand` | **未见**（可用 P/P0 限定符近似语义，但无槽位模型） | 缺 |
| 动作定义表 | `[SO]SFCActionAssociation.cs:11` | 动作表 + 改名/删 + 体编辑（`SfcEditor.cpp:2077-2364`） | 齐 |

### 1.3 编辑交互与命令

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 插入步/转换 | `InsertStep/InsertTrans/InsertTransStep(+After)` 命令族（`[SE]Insert*Command.cs:12`） | `AddStepBelow`（自动带转换）、`ConnectTo`（弹目标菜单）（`SfcEditor.cpp:1277-1345`） | 齐（粒度略粗） |
| 细粒度插入 | trans+step 组合、before/after、左右分支方向 `[SE]InsertDivergence(Right)Command` | 无 before/after 与组合插入 | 部分 |
| 删除/未选中移除 | `[SE]RemoveElementAction.cs` / `SFCRemoveUnselected.cs` | `DeleteSelected`（级联删转换）（`SfcEditor.cpp:1347-1396`） | 齐 |
| 拖动/连线重建 | 各 cell `itemChange` | `itemChange → geometryChanged` + `updateLinks` 全量重建（`SfcEditor.cpp:1025-1135`） | 齐 |
| **画布剪贴板** | `[SE]ClipboardSelection.cs`、`PasteAfterCommand.cs:12` | **未见**（无 Clipboard/keyPressEvent/Copy/Paste 任何匹配） | **缺** |
| 撤销/重做 | UndoMgr 注入（`[SE]DependencyBag.cs:24`） | 快照式 50 步（`SfcEditor.cpp:2661-2705`） | 齐 |
| 工具箱拖放/hanging drop | `[SE]AbstractSFCToolBoxItem.cs`（Draggable=true 全族）、`SFCEditor.cs:2472` ProcessHangingDrop | **未见**（插入靠对话框/菜单；`ToolboxWidget` 无 `sfc:` 条目） | **缺** |
| 分支切换命令 | `ToggleAlternative/ToggleSimultaneousCommand`（改 `Parallel` 属性） | 无独立 branch 对象；语义经转换重接可达 | 形态不同（不视为缺口） |
| jump 图元 | `[SE]SFCJumpCell.cs:9` | 横杠下折线 + 右向实心三角 + 目标步名；to 侧不画连线（`SfcEditor.cpp:540-568`、`1074/1104`） | 齐 |
| 条件文本右置 | `SFCTransitionCell` 口径 | 横杠右侧左对齐、elide 260（`SfcEditor.cpp:452-459`） | 齐 |
| 汇流排 | 走线由分支 cell 承载 | 四类自动汇流（pj/pf 双线、sd/sc 单线）（`SfcEditor.cpp:1141-1227`） | **我方增强** |
| 对话框全集 | Step/Transition/Action/属性多对话框 | `EditStepDialog`/`EditTransitionDialog`/`EditActionsDialog`（含优先级、jump 复选、互锁/指示器/超时/子图按钮） | 齐 |

### 1.4 监视与调试

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 步在线点亮 | `[SE]SFCMonitoringCell.cs:6` + `SFCMacroOnlineVarRefCollector.cs:76` | `$sfc_<pou>_x_<步>` 前缀扫描（`EditorWindow.cpp:4840-4858`、`10037-10051`） | 齐 |
| 转换真值着色 | `[SE]SFCValidatedMonitoringCell.cs:8` | `setLiveTransitions` 正则 `^sfc_<pou>_t(\d+)$`（`EditorWindow.cpp:4774-4798`；`SfcEditor.cpp:506-509`） | 齐（10-09 深夜落） |
| 步在线时间显示 | `[SE]OptionsHelper.cs:110`（ShowOnlineStepTime） | **未见** | 缺 |
| 写入/强制（画布级） | 经 OnlineMgr 注入 | **未见**（SFC 画布无写入入口） | 缺 |
| 元素级断点 | `[SE]SFCStepCell`/Transition 的断点态（编辑器侧支撑） | **未见**（断点仅 LD 元素级/梯级级） | 缺 |
| 单步 | `IAdapterDebugBehavior` | **未见**（SFC 无源行，编译器 lines 记 -1） | 缺 |
| 元素级消息挂接 | `[SE]MessageIndication.cs:9`（编译/预编译消息挂元素，截 80 字符） | 部分：编译消息面板 → F7 `HighlightElement` 定位已有；无元素级消息徽标 | 部分 |

### 1.5 辅助

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 未声明检测 | SmartCoding（`[SE]SmartCodingOptionsHelper.cs:5`） | 条件/动作体红色波浪线（`SfcEditor.cpp:738-775`、`832-845`） | 齐 |
| 提交校验闸门 | AutoDeclare 系 | `NameGate` 就地"添加变量"（`SfcEditor.cpp:263-274`） | 齐 |
| 输入助手（三类别） | 限定符/跳转标签/局部对象类别（`[SO]SFCJumpLabelsInputAssistantCategory.cs:9` 等） | **未见**（无 QCompleter；限定符仅在对话框下拉） | 缺 |
| F7 诊断定位 | GoTo 命令 | `HighlightElement`（步 id/步名/转换 id）（`SfcEditor.cpp:868-896`） | 齐 |

### 1.6 导入导出 / 打印 / diff

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 工程序列化 | 自有格式（元素/属性/哈希） | `.ldproj` JSON version 2 全量键 + v1 兼容 + 增量稀疏写出（`SfcModel.cpp:51-105/226-253`） | 齐 |
| PLCopen XML | — | **SFC/LD 通道均已落（10-14）**：四类显式分支 + 宏步/跳转/动作限定符全双向；LD 树↔网表 + 骨架/拓扑双路径导入；标准部分严格对齐 `docs/refs/tc6_xml_v201.xsd`，专有字段走 addData 扩展点。落地记录 `docs/IEC61131-10-LD-SFC图形交换落地记录-2026-10-14.md` | 齐（标准部分） |
| 打印（重排版分页+宏展开） | `[SE]SFCPrintPainter.cs:11`（专用分页 Layouter + 宏递归展开标题） | **未见**（打印/导出仅 LD） | 缺 |
| Diff/项目比较 | `[SE]SFCDiff.cs:13`（虚元素对齐 + 属性比较 + 接受/反对） | **未见** | 缺 |

### 1.7 高级对象机制（对侧独有，多属 C 档）

| 能力 | 对标证据 | 说明 | 判定 |
|---|---|---|---|
| 运行期 Flags 15 项 | `[SO]FlagDefinition.cs:7`（SFCInit/Reset/QuitError/Pause/Error/ErrorStep/CurrentStep/Tips/分析表…） | 运行期控制/状态变量集，需运行期配合 | 缺（C 档） |
| 属性体系 | `[SO]SFCAtrributeProvider.cs:19`（13 属性：sfc-variable/InitStep/Name/Comment/Exclude/Symbol/Qualifier/Parallel/MinTime/MaxTime/MainAction/EntryAction/ExitAction） | 我方仅覆盖一小部分（initial/名称/限定符语义位） | 缺（C 档） |
| 深层复制模式 | `[SE]DuplicationSet/RemoveCommand.cs`（`EMB_A_/EMB_T_` 前缀） | CODESYS 对象模型特有 | 明确不抄 |
| 元素分离符/虚 cell/last cell | `[SE]SFCElementSeparator.cs` 等 | 对侧实现细节（枚举访问器/diff 占位），非用户可见功能 | 不适用 |

---

## 2. FBD 比对（对标 NWLEditor，FBD 专属部分）

### 2.0 架构前提（先读）

- CODESYS 侧 **LD/FBD/IL 是同一个 `NWLEditor` 的三种视图模式**（`NWLDisplayMode` 0/1/2；缺省视图按 `DefaultViewMode` 字符串映射，**else 分支落在 FBD**，`[NWL]NWLEditor.cs:230-241`）；FBD 有效性判据 `INetworkWithIL.FBDValid`，切换命令 `ViewAsFBD.cs:13`。
- 我方是 **两个独立编辑器**（LD 画布 + `FbdEditor` QGraphics 世界，刻意不合并）——"三视图切换/新建网络默认内容/换行选项"等 CODESYS 架构性功能**不构成缺口**，下文不再逐条列。
- 除下图列出的 FBD 专属项外，NWL 的通用 cell/连接件/在线值/打印管线**三模式共用**，凡 LD 文档已覆盖的（触点/线圈/落点协商/幽灵/断点/文字单元/EN 可扩展输入/引脚组折叠等）本文不复述。

### 2.1 盒 / 引脚 / 文字单元

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 功能块矩形/引脚 | `[NWL]NWLBoxCell.cs:15` | `FbdBlockItem`（`FbdEditor.h:114-164`） | 齐 |
| POU 块（FB/FUNCTION）与签名解析 | 按库签名推导 | `FbdPinsFromIface` + 目录注入 + 兜底 2 进 1 出（`FbdModel.cpp:87-108`；`FbdEditor.cpp:118-165`） | 齐 |
| 盒自由拖动 / 网格 | `UserCanMove`（`[NWL]AbstractNWLBasicCell.cs:32`） | 拖动 + 吸附开关（SnapStep 24）（`FbdEditor.h:351`；`itemChange`） | 齐 |
| "(- … +" 可扩展输入 | `[NWL]NWLBoxCell.cs:203-243`（`+` 热区 → `ExecuteInsertInputCommand`） | **未见**：FBD 不是"内建块无加脚"，是**整个 FBD 画布与编译器都没有可扩展输入**（grep `ExtraInput/AddInput/InsertInput` 零匹配）；LD 侧已有同类（`third_party/ladder/circuit.h:283-293`） | **缺（新发现）** |
| 未用参数清理 | `RemoveUnusedFBParams`/`UpdateFBParams`（`[NWL]UpdateFBParams.cs:11`） | 近等价：右键"更新参数"（单盒）+ `RefreshPouBlocks`（全量）+ `hideUnused` 显示隐藏（`FbdEditor.h:143`） | 齐（口径不同） |
| 盒图标（ShowBoxIcon） | `[NWL]NWLBoxCell.cs:65-87`、`BoxTreeSymbolInfoSetter.cs:313` | **未见** | 缺（视觉，C 档） |
| 文字单元就地编辑 | 三模式共用 `NWLTextCell`（LD 文档 §5 已列；FBD 同适用） | FBD 画布**走对话框**（`QInputDialog`，`FbdEditor.cpp:478/738/795/911`），无就地 `QLineEdit` + 「…」 | 部分（形态不同；LD 画布机制未移植） |
| 类型名/实例名输入助手 | 实例名**按盒类型过滤变量**（`[NWL]BoxInstanceTextCellContext.cs:43-71`）、类型名带 FBD 关键字类别 | 插入时 `ShowInsertAssistant` 有；就地编辑助手缺 | 部分 |

### 2.2 连线 / 走线 / 结点

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 输出引脚 → 输入引脚拉线 | 连接件族 + 落点白名单 | 起拖/落线全套（`FbdEditor.cpp:1699-1811`） | 齐 |
| 端点改接（抓输入脚拖走） | `[NWL]NWLBoxConnectorCell.cs:197-207` | `SetTarget` + 拖端点（改接/断开/复位）（`FbdEditor.cpp:1713-1738/1796-1801`） | 齐（甚至更顺手） |
| **正交走线（折线）** | `[NWL]NWLBendedConnectionCell.cs:118-131`（10 点折线）；直线/折线分档 `_bStraightConnections = Options.DisplayStraightConnections \|\| dm==0`（`BoxTreePainter.cs:523`） | **未见**：固定三次贝塞尔（`UpdatePath` `FbdEditor.cpp:936-939`）；无选项开关 | **缺（plan ④）** |
| 结点/互连点 + 分页标记 | `[NWL]NWLConnectionCell.cs:45-67/192-243`（3×3 方块 + Peg + 分页标签） | 不适用：我方每条边独立贝塞尔、无共享线段，junction 概念不成立（如未来做总线式走线再说） | 不适用 |
| 悬空支路清理 | `[NWL]DanglingBranchRemover.cs:30-86` | 不适用：我方删边即净（无 operand-branch 残留物） | 不适用 |
| 连线可选可删 | 纯导线不可选（对侧封闭） | 边可选（9px 命中）+ Del/右键断开 | **我方超集** |

### 2.3 引脚修饰与相关命令（当前最关键的缺口）

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 修饰标记（N/S/R/P/F）绘制 | `[NWL]AbstractNWLConnectorCell.cs:461-557`：Negation→小圆（`:476-482`）；Set→实心方块内画 `S`（Negation 时 `R`）（`:483-494`）；Rtrig→右向实心三角（`:495-509`）；Ftrig→左向实心三角（`:510-524`） | **未见**（`FbdEditor.cpp` 无 SetMod/修饰绘制） | **缺（plan ③）** |
| 修饰状态字段 | `Negation/Set/Rtrig/Ftrig`（`:250-256`） | `FbdEdge.mod`（"" \| "N" \| "S" \| "R" \| "P" \| "F"，单字段）（`FbdModel.hpp:87-89`） | 模型已落、链路未接 |
| 修饰命令族 | `NegateCommand/TriggerCommand/SetResetCommand`（`[NWL]NegateCommand.cs:11` 等）+ 右键/工具栏入口 | **未见**（连线右键仅"断开" `FbdEditor.cpp:1205-1220`） | 缺 |
| **修饰编译语义** | 连接件修饰进编译（N=取反、P/F=边沿、S/R=置复位） | **未见**：`FbdCompiler` 无 `.mod`/`EffectiveInput` 匹配；`InputRef`（`FbdCompiler.cpp:441-478`）不包装、out 分支（`:613-628`）无 S/R | **缺（plan ②；2 条 selftest 红根因）** |
| 修饰校验 | S/R 限目标、非法值拒绝 | **未见**（无 `FbdValidMod` 名单；JSON 读到非法值不报错）（plan ① 的名单项） | 缺 |
| 粘贴携带修饰 | — | **bug**：`CollectSelection` 拷 `mod`（`FbdEditor.cpp:573-577`），`PasteSubGraph` 重建边时**不复制** `e.mod`（`:626-635`） | 缺（新发现） |

### 2.4 EN/ENO

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 装载/卸载命令 | `AddEN`（`[NWL]AddEN.cs:12`；FBD 分支把 EN 插到输入位列首 + 补输出脚，`NWLEditor.cs:10988-11058`；判勾选按是否已有 EN/ENO 文本单元，`:36-53`） | **未见**（画布无 EN/ENO 装载入口） | 缺 |
| 插入盒时自动补 EN/ENO | `CheckEnEno`（`NWLEditor.cs:8104-8140`：MOVE 恒加；LD 下比较族只加 EN 不加 ENO，**按视图分档**） | 内建块**无** EN/ENO 引脚；POU 调用侧由 StLink 缺省注入 EN（`FbdCompiler.cpp:493-502`）（部分） | 部分/缺 |
| EN 存在性判据 | `Common.GetEnByPropertyOrParam`（`[NWL]Common.cs:1118-1179`） | —（无对应物） | 缺 |

### 2.5 在线与调试

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 取值体系 | `[NWL]AbstractNWLOnlineValue.cs` 家族 8 类 + 消费点（连接件/盒/执行控制 cell） | 值芯片 `SetLiveValues`（var/out 节点）+ 宿主文本表格式化（`FbdEditor.cpp:2019-2030`；`EditorWindow.cpp:9936-9996`） | 齐（形态不同） |
| 编辑锁 | 在线态画布只读 | `SetEditLocked`（`FbdEditor.cpp:1172-1193/2008`） | 齐 |
| 强制写入 | 通用强制服务体系（LD 文档 §6 已覆盖） | **未见**（FBD 画布无入口） | 缺 |
| 断点 | `BreakPointList`（LD 文档 §6 已覆盖） | **未见**（`EditorWindow.cpp:2777/2787` 明示"LD/FBD 还没有就地断点 UI"） | 缺 |
| 单步 | `IAdapterDebugBehavior` | **未见** | 缺 |

### 2.6 周边 / 导入导出 / 选项

| 能力 | 对标证据 | 我方证据 | 判定 |
|---|---|---|---|
| 工程序列化 | 自有格式 | `.ldproj` JSON 键全集（`FbdModel.cpp:110-201`）；POU 层 `"fbd"` 键（`ProjectDoc.cpp:679/733/835`） | 齐 |
| PLCopen XML | — | 有 FBD body 读写（`PlcOpenXml.cpp:353-412/414-507`），但 **connection 不映射 mod**；**block 输入引脚按内建 `FbdInputPins` 导出（POU 块引脚不准）** | 部分（顺带记两处精度问题） |
| 打印/导出图像 | `AbstractNWLPrintPainter` 系（三模式共用，无 FBD 分支） | **未见**（仅 LD；FBD 页报"当前页不是梯形图"） | 缺 |
| Diff | `NWLEmbeddedDiffViewer`（Fbd/Ld/Il 工厂名分档） | **未见** | 缺 |
| 选项页 4 项 | `[NWL]OptionControl.cs:118-134`（直线连接/换行/默认内容/插入后选中） | 大部分不适用（独立编辑器）；"直线连接"=正交走线（见 2.2） | 不适用/并入 2.2 |

### 2.7 编译语义

| 能力 | 我方证据 | 判定 |
|---|---|---|
| 内建块库 | 24 条（AND/OR/XOR/NOT/ADD/SUB/MUL/DIV/MOD/**MIN/MAX**/MOVE/EQ/NE/GT/LT/GE/LE/TON/TOF/CTU/CTD/R_TRIG/F_TRIG）（`FbdModel.cpp:20-56`） | 齐（**MIN/MAX 于 10-14 补齐**：CODESYS 盒树 `BoxTreePainter.CanInsertInput` 把最值与 AND/OR/XOR/ADD/MUL 同列为**可扩展输入**，我方一并进 `FbdBlockExtensible`；编译期降级成"比较 + 条件拷贝"的一小段既有 Op，**不新增运行期算子**） |
| RS/SR 内建块 | **未见**（块库无 RS/SR）；标准库已有 `SR`/`RS`（`StandardLibrary.cpp:89-97`），FBD 可否经 POU 目录调用**待证实** | 部分/待证 |
| 布尔归一化 / 状态登记 / POU 调用 / 实型通道 | `NormBool`、`DeclareState`、`EmitPouBlock → OP_ST_CALL`、实型前推（`FbdCompiler.cpp:600-609/435-438/486-588/357-380`） | 齐 |
| 报错粒度 | `FbdError{nodeId}` + F7 定位（`FbdCompiler.hpp:24-27`） | 齐 |
| 引脚修饰 mod | **未接**（见 2.3） | 缺 |
| 代码卫生 | `m_declTypes`/`declTypesChanged` 存而不用（`FbdEditor.cpp:2082-2091`；芯片格式实际由宿主文本表提供）——非功能缺口，属死链路 | 卫生项 |

---

## 3. 未实现清单（直接回答"还差多少"）

### 3.1 SFC：未实现 13 项 + 部分 4 项

| # | 能力 | 对标证据 | 档 |
|---|---|---|---|
| 1 | 画布剪贴板（复制/粘贴/粘贴到之后） | `[SE]ClipboardSelection.cs`、`PasteAfterCommand.cs:12` | B |
| 2 | 工具箱拖放 + hanging drop | `[SE]AbstractSFCToolBoxItem.cs`、`SFCEditor.cs:2472` | B |
| 3 | 输入助手三类（跳转标签/局部对象/限定符补全） | `[SO]SFCJumpLabelsInputAssistantCategory.cs:9` 等 | B/C |
| 4 | 画布级写入/强制 | OnlineMgr 体系 | C → **10-13 补落**（SFC 侧=步的置步/复位步/释放，见 §7.10；FBD 侧见 §7.5.1 与 §7.6） |
| 5 | 元素级断点 | 编辑器侧断点支撑 | C |
| 6 | 单步 | `IAdapterDebugBehavior` | C |
| 7 | 步在线时间显示 | `[SE]OptionsHelper.cs:110` | C |
| 8 | 运行期 Flags 15 项（含分析表） | `[SO]FlagDefinition.cs:7` | C |
| 9 | 属性体系（MinTime/sfc-variable/Symbol/Comment/Exclude） | `[SO]SFCAtrributeProvider.cs:19` | C |
| 10 | Entry/Exit 动作槽（E/X） | `[SE]SFCInternalActionCell.cs:9` | B |
| 11 | 打印（重排版分页 + 宏展开） | `[SE]SFCPrintPainter.cs:11` | B |
| 12 | Diff/项目比较 | `[SE]SFCDiff.cs:13` | C |
| 13 | PLCopen XML 的 SFC/LD 通道 | （**已落 10-14**：`PlcOpenSfc.cpp`/`PlcOpenLd.cpp`，判据 `plcopen_test`） | — |
| 14 | 元素级消息挂接（MessageIndication） | `[SE]MessageIndication.cs:9` | 部分 |
| 15 | 细粒度插入命令（trans+step/before-after/左右分支） | `[SE]InsertTransStepCommand` 等 | 部分 |
| 16 | 初始步"三模式 + 打开自动补" | `[SE]SFCInitStepHandler.cs:52` | 部分 |
| 17 | 步超时中的 MinTime | `[SO]SFCAttributeFactory.cs:38` | 部分 |
> 计数口径：#1-12 为"未见"（#8/#9/#12 属高级机制、C 档），#13 已落（10-14，见落地记录），#14-17 为部分。合计"未实现 12 项 + 部分 4 项"。

### 3.2 FBD：未实现 13 项 + 部分 2 项

| # | 能力 | 对标证据 | 档 |
|---|---|---|---|
| 1 | **引脚修饰编译语义**（N/P/F 输入包装、S/R 限 out、实型拒绝） | `[NWL]AbstractNWLConnectorCell.cs:461-557` 等 | **A** |
| 2 | 修饰校验（`FbdValidMod` 名单 + JSON 非法值报错） | plan ① | **A** |
| 3 | 修饰绘制 + 连线右键"引脚修饰"子菜单 + 命令族 | `[NWL]AbstractNWLConnectorCell.cs:461-557`；`NegateCommand.cs` 等 | **A** |
| 4 | 粘贴丢 mod 修复 | （我方 bug） | **A** |
| 5 | 正交走线开关（+直线/折线口径） | `[NWL]NWLBendedConnectionCell.cs`；`BoxTreePainter.cs:523` | B |
| 6 | 可扩展输入（AND/OR "+" 加脚） | `[NWL]NWLBoxCell.cs:203-243` | B |
| 7 | EN/ENO 装载（画布命令 + 内建块 EN 引脚语义） | `[NWL]AddEN.cs`；`NWLEditor.cs:10988-11058/8104-8140` | B |
| 8 | 就地文字单元编辑（对话框 → 就地 QLineEdit +「…」） | `NWLTextCell`（LD 文档 §5） | B/C |
| 9 | 盒实例名/类型名输入助手深化（类型过滤/关键字类别） | `[NWL]BoxInstanceTextCellContext.cs:43-71` | C → **10-13 补落**（类型过滤见 §7.9；关键字类别见 LD 轮的候选表） |
| 10 | 打印/导出图像（FBD 页） | `AbstractNWLPrintPainter` 系 | B |
| 11 | Diff | `NWLEmbeddedDiffViewer` | C |
| 12 | 画布调试件：强制/断点/单步 | LD 文档 §6（LD 已有，FBD 未接） | C |
| 13 | 盒图标 ShowBoxIcon | `[NWL]NWLBoxCell.cs:65-87` | C |
| 14 | PLCopen：connection 不映射 mod、POU 块引脚导出按内建表 | （我方缺口） | 部分 |
| 15 | RS/SR 内建块（标准库有、可否经目录调用待证） | — | 部分/待证 |
| 16 | `m_declTypes` 死链路（卫生） | （我方） | 卫生 |

> 计数口径：#1-13 "未见"（其中 #13 为视觉项），#14-16 部分/卫生。合计"未实现 13 项 + 部分 2 项 + 卫生 1 项"。

---

## 4. 建议排期（按"收益 ÷ 成本"）

### A 档：本批建议（全部是"接线级"，且 #1 修红测试）

| 项 | 落点 | 理由 |
|---|---|---|
| **A-1 FBD 修饰编译链闭合**：`FbdValidMod` 名单 + 边表校验（S/R 仅 out、实型拒绝）+ `EffectiveInput` 包装（N=取反、P/F=边沿，跨周期状态走 `DeclareState`）+ out 分支 S/R | `FbdCompiler.cpp`（边表构建处 + `InputRef` 调用点 + out 分支 `:613-628`）；名单与编辑器共用 | 修 `SelfTest.cpp:914-915/936-939` 两条红；plan ②落地。**注意 `InputRef` 是全部输入取值单点，收口此处即可** |
| **A-2 FBD 修饰绘制 + 连线右键"引脚修饰"菜单** | `FbdEditor.cpp`（`FbdEdgeItem::paint` 末尾按 `mod` 画 N 圆/S/R 方块/P/F 三角；右键菜单加子菜单；`boundingRect` 外扩） | plan ③；与 A-1 成套——不画出来用户没法用 |
| **A-3 粘贴丢 mod + `m_declTypes` 死链路收拾** | `FbdEditor.cpp:626-635`（补 `e.mod`）；`SetDeclTypes/declTypesChanged` 二选一（删或接线） | 两处小修，防隐性坑 |
| **A-4 SFC 初始步"打开自动补"（SetFirst 语义）** | `SfcEditor` 装载路径（无 initial 时把首步置 initial，或明确保持手动+首错提示） | 对齐 CODESYS 静默自愈口径；改动小 |
| A-5（可选）FBD 文案"21 个内建块"更正为 22 | `FbdEditor.h:46`、工具栏文案 | 顺手 |

### B 档：结构级，需专项

| 项 | 说明 |
|---|---|
| **B-1 FBD 正交走线开关**（plan ④） | `FbdRoutePath(p1,p2,ortho)` H-V-H + 工具栏可勾选按钮；拖线预览三处统一；纯视图开关 |
| **B-2 SFC 画布剪贴板** | 快照机制已具备，选中子图序列化 + 粘贴重编号；含"粘贴到之后" |
| **B-3 SFC/FBD 打印轻量口径** | 复用 LD 的 `PaintPagedPixmap` 思路（QGraphicsScene grab → 纵向分页），先让非 LD 页能打印 |
| **B-4 SFC 输入助手**（条件变量/跳转标签补全） | 可复用 LD 侧 operand assistant（`insertassistant.cpp`）词表与面板 |
| **B-5 FBD EN/ENO 装载** | 画布命令 + 编译器 EN 语义（与 LD 侧 EN 口径对齐），依赖运行时门控语义 |
| **B-6 FBD 可扩展输入** | 模型加"额外输入数" + 画布 `+` 热区 + 编译器按动态引脚数取值（LD 侧 F2 是同类能力的参照实现） |
| **B-7 SFC Entry/Exit 动作槽 + 属性补齐（MinTime 等）** | 按实际使用需求推进 |

### C 档：先记录，不建议现在做

- SFC 运行期 Flags 15 项 / 分析表（需运行期大配合）。
- SFC/FBD 的 Diff 视图（与 LD 的嵌入 diff 同一批做）。
- SFC/FBD 画布调试件（断点/单步/强制）：建议先沿用 LD 元素级断点口径，SFC/FBD 按"元素 → pc"映射再扩。
- FBD 就地文字编辑、盒图标、盒实例名类型过滤助手（体验增强）。
- ~~PLCopen XML：SFC 通道~~（已落 10-14，含 LD；余仅 FBD connection 的 mod 映射、POU 块引脚导出精度）。

### 明确不抄

- SFC **深层复制模式**（`DuplicationSet/Remove`，`EMB_` 前缀）——CODESYS 对象模型特有。
- FBD **悬空支路清理**（`DanglingBranchRemover`）——我方无对应残留物。
- **LD/FBD/IL 三视图切换**——我方刻意采用独立编辑器（"FBD 编辑器独立世界，别合并"）。
- **ZoomMacro 就地放大**——我方"编辑子图…"独立窗口为等价形态。

---

## 5. 验证现状与未证实项

**测试现状**：

- `--selftest`：2 红（均在 FBD，根因 = 修饰链未接，见 §0 判断 2）；其余绿。**修 A-1 后两条应转绿，作为该批的第一验收判据。**
- `fbd_test.cpp`（723 行，10 组）：**无 mod 断言**——A-1 落地时建议把 SelfTest 两条迁入或补对应用例。
- `sfc_test.cpp`（1780 行，21 组）：覆盖广（限定符逐条/分支/优先级/片段重定位/命名转移）；原缺的 4 组**已补**（第 18–21 组＝宏步子图/互锁/指示器/步超时，2026-10-11 第 5 批，全绿）。
- `--shot`/`--uitest`：本轮未跑（比对为静态取证）；FBD 修饰链落地后建议加一条画布探针（修饰符号命中/写回）。

**未证实项（诚实标注）**：

1. CODESYS SFC 限定符的允许集合由库 FB `SFCActionControl` 端口动态生成，反编译代码内**未硬编码**——不能据此说"CODESYS 只支持某集合"。
2. `NWLDisplayMode` 枚举定义在外部程序集（树内无源），0/1/2 语义由使用点反推。
3. FBD 盒的"对齐/删除/移动"未找到专用命令类（`UserCanMove` + `SmartDelete` 是可行路径）；"插入到已连线中间"无独立命令名——均未证实。
4. 我方 RS/SR 经 POU 目录在 FBD 中可调用性未实测（标准库有声明）。
5. `SFCPrintPainter` 未发现"图例（legend）"功能。

---

## 6. 落地状态（2026-10-10 晚，本会话四批实际进度）

| 档 | 项 | 状态 | 落点 |
|---|---|---|---|
| A-1 | FBD 修饰编译链（N/P/F 输入包装、S/R 限 out、实型拒绝、`FbdValidMod`） | ✅ 已落 | `FbdCompiler.cpp`/`FbdModel.*`；修回 SelfTest 两条红 |
| A-2 | 修饰绘制 + 连线右键"引脚修饰"子菜单 | ✅ 已落 | `FbdEditor.cpp`（N 圆 / S/R 方 / P/F 三角） |
| A-3 | 粘贴丢 mod 修复 + `m_declTypes` 死链路 | ✅ 已落 | `FbdEditor.cpp` |
| A-4 | SFC 初始步"打开自动补" | ✅ 已落 | `SfcScene::EnsureInitialStep`（仅外部装载；撤销重放不重放自愈） |
| A-5 | "21 个内建块"文案 → 22 | ✅ 已落 | `FbdEditor.h/.cpp` |
| B-1 | FBD 正交走线开关 | ✅ 已落 | `FbdRoutePath(p1,p2,ortho)` + 工具栏勾选 |
| B-2 | SFC 画布剪贴板（复制/剪切/粘贴到此处） | ✅ 已落 | `SfcScene::CollectSelection/PasteSubGraph` + 场景右键菜单 + 快捷键转发 |
| B-3 | SFC/FBD 打印/导出（轻量口径） | ✅ 已落 | `currentGraphPixmap` 一份页类型分派；SFC/FBD `RenderFullCanvas` 插 LD 分幅链 |
| B-4 | SFC 输入助手 | ✅ 已落 | `EditorServices::ShowOperandAssistant` + 转换对话框「…」；顺带修 IL 条件语言保真 |
| B-5 | FBD EN/ENO 装载 | ✅ 已落 | `FbdEditor`/`FbdCompiler`（内建块 EN 引脚语义） |
| B-6 | FBD 可扩展输入（AND/OR "+"） | ✅ 已落 | 模型 `extraInputs` + 画布热区 + 编译按动态引脚数 |
| **B-7** | **SFC Entry/Exit 动作槽 + MinTime** | **✅ 已落（第 3 批）** | 见下 |
| **B-8** | **FBD MIN/MAX 内建块** | **✅ 已落（10-14）** | 见下（唯一 CODESYS 内建差集补齐；**编译期降级，不新增运行期算子**） |
| C-12 | FBD 画布调试件（强制/断点/单步） | ⬜ 未落（第 4 批评估，见下） | 先决条件 = 元素→pc 映射，属专项 |
| 部分项 | FBD PLCopen connection mod 映射 + POU 引脚 | ✅ 已落（第 4 批） | 见下（ST POU 引脚名仍缺：声明在源码里） |

**B-7 落地明细（第 3 批）**：

- 模型：`SfcStep.minTime` / `entryAction` / `exitAction`（`SfcModel.hpp`，一律追加在末尾——位置聚合初始化安全）；JSON 稀疏读写（旧工程无键 = 原语义，不升版本）。
- 编译（CODESYS 口径，`SFCImplementationsCollector.cs:581/514-530`）：
  - MinTime：出边转换的源步贡献由 `<步>.x` 改为 `<步>.x AND <步>.t >= minTime`（`unitMinTimeGate`，与 4e 超时监视同比较写法；T 由 1.6 维护，字面量/变量两种取值同超时口径校验）。
  - Entry/Exit：与限定符 P/P0 **共用同一套沿量**（`unitEdgeOf`），子图门控与沿备忘白拿；引用动作表具名动作，未定义即点名报错。
- 编辑器：步对话框新增"最短激活时间"行 + "进入/离开动作"可编辑下拉（列已定义动作，未定义可当场建空定义）；步画布左上角 E/X 角标（有槽才画）；工具提示点名；动作定义对话框的挂接计数把 E/X 引用计为 `(E)`/`(X)`。
- 验证：`sfc_test` 新增第 17 组（字面量/变量取值、负数与未知名报错、进入沿执行恰一次、失活沿执行、未定义引用报错、JSON 稀疏往返——全绿）；`--shot` 步对话框探针升级为 B-7 判据（`sfcMinTime`/`sfcEntryAction`/`sfcExitAction` 三控件存在）→ `b7=1` PASS；SelfTest 5d 补"槽字段经图元 → Chart() 往返"断言。
- 范围裁定（按报告口径）：属性表 13 项中 `Name`/`InitStep`/`MinTime`/`MaxTime`(≈timeout)/`MainAction`/`EntryAction`/`ExitAction` 均已有对应；`sfc-variable`/`Symbol`/`Exclude` 属 CODESYS 对象模型特有（无对应概念），`Comment` 属 C 档体验项——**记录不落地**。

**B-8 落地明细（10-14）**：

- 背景：这是计划里"唯一 CODESYS 内建差集"（我方 FBD 无 MIN/MAX）。原计划把成本估成"高：动运行期算子表、跨 irvm/irnative/ladder 三条后端"，**该判断被推翻**——ST/IL 侧的 MIN/MAX 早已是**编译期降级**（`StBuiltins.hpp` 头注释：MIN 是"比较 + 条件跳转的链"），FBD 侧照同一语义降级即可，**不新增任何运行期算子**。
- CODESYS 取证：`NWLEditor/_3S/CoDeSys/NWLEditor/BoxTreePainter.cs` 的 `CanInsertInput`（3533-3560）把 MIN/MAX 与 AND/OR/XOR/AND_THEN/OR_ELSE/ADD/MUL 同列为**可扩展输入**，故一并进 `FbdBlockExtensible`。
- 模型（`FbdModel.cpp`）：块库加 `MIN`/`MAX` 两条（各 2 进 1 出），并加入 `FbdBlockExtensible`；`FbdInputPins/FbdOutputPins` 默认 `{IN1,IN2}`/`{OUT}` 直接适用。
- 编译（`FbdCompiler.cpp`）：新分支用**每节点独立临时量**当累加器（避免 `MIN(a,b)` 静默改写实参），从第 0 脚起逐脚比较、需要替换才拷贝；实型通道用 `kFIfGrtVar`(59)/`kFVarToVar`(138)，整型通道用 `kIfGrtVar`(54)/`kVarToVar`(5)，判据与算术族/比较族同一条（任一操作脚确定实型即切浮点）。**不新增运行期算子。**
- 编辑器：工具栏 glyph（`m_min`/`m_max`，`maincontrols.cpp`）+ `FbdBoxIconKey` 映射；`FbdPouCallables` 把"有内建块形态的名字"一律挡在 POU 目录外（标准库把 MIN/MAX 登记成 `insertCmd==0` 的函数，否则会同名撞车、两个入口）；"22 个内建块"文案 → 24。
- 验证：`fbd_test` 新增第 13 组（13a 整型双向、13b 实型用"整数部分相同/小数决定大小"的取值压住浮点通道、13c 可扩展三脚左折叠、13d 未连线脚点名报错、13e 块库元数据）；SelfTest 5b2 的"不该出现"表加 MIN/MAX；闸门 `uitest[fbdicon]` 的映射表加 MIN/MAX。灵敏度翻转 F11（MIN 方向）、F12（实型通道）、F13（目录去重守卫）、F14（图标映射）均精确判红后恢复。

**B-3 落地明细（2026-10-10 第 4 批）**：

- 编辑器侧：`SfcEditor::RenderFullCanvas` / `FbdEditor::RenderFullCanvas` —— 场景内容 `itemsBoundingRect()` 外扩 24 边距，**2x 超采样**渲染（超 8192px 降 1x），`QGraphicsScene::render` 连背景色与网格一起带出（背景画在 scene 上，不是 view）。
- 主窗口：`EditorWindow::currentGraphPixmap(why)` = 唯一页类型分派（SFC 场景 → FBD 场景 → LD 画布 grab），导出（`exportLadderTo`）与打印（`printLadder`）共用；非图形页/空图返回空图并给人话原因。菜单文案更新为「导出当前图形页…」「打印当前图形页…」（文件→打印的 CODESYS 轻量口径不变：整幅 grab + `PaintPagedPixmap` 按页宽等比、纵向分页）。
- 探针：`uitest[sgxexport]`（GateCaseDropVar 尾）—— 打开 `SfcMain`/`FbdMain` 页各导一张 PNG，断言 >2KB（只验 LD 会把"页类型分派"漏掉）；`uitest[ldexport]` 继续保 LD 路径不回归。
- LD 路径行为零变化（同一 `PaintPagedPixmap` 分幅口径，落点从 canvas->grab() 换成 currentGraphPixmap 的统一出口）。

**PLCopen #14 落地明细（同批）**：

- **connection mod 映射**（`PlcOpenXml.cpp`，双向）：导出时把 `FbdEdge.mod`（N/S/R/P/F 引脚修饰）写成 `connection` 的 `mod` 扩展属性（空不写）；导入读回。PLCopen 标准没有引脚修饰属性——扩展属性对不认识的读者安全（忽略 = 语义退化到无修饰，不比丢信息更糟），我方往返不再丢。
- **POU 块引脚**：导出侧新增 `BuildPouPinMap(doc)`（判据与编译侧/编辑器 `FillInterfaceFromVars` 同一份：FB 收 INPUT/OUTPUT/IN_OUT；FUNCTION 形参域 = 三类全体按声明顺序、返回值 = 与 POU 同名的变量），非内建块（POU 调用）写**真实形参名**；导入侧名字匹配失败时按 `inputVariables` **顺序**落脚（PLCopen 里变量次序 = 引脚次序）——POU 调用块与扩展引脚的连线不再"全堆 0 号脚"。
- 残余（记档）：ST POU 的形参声明在源码里（`vars` 为空），导出侧拿不到引脚名（维持旧行为）；XML 不表示 `extraInputs`/`hasEn`（JSON 路径保真优先；对外交换先保"线不丢"）。
- 测试：`plcopen_test` 夹具加 IL FB `Scale`（VAR_INPUT/VAR_OUTPUT）+ FBD 图加 POU 调用块（含 `mod="N"` 边与输出边）；断言 XML 含 `formalParameter="k"`、`mod="N"`，导入后 toPin/mod/节点/坐标逐字段往返 —— `plcopen_test: all checks passed`。

**C-12 评估（第 4 批结论：不落地，属独立专项）**：

- 现状：FBD 已有在线值芯片、编辑锁、F7 出错定位（`FbdError{nodeId}` → `HighlightElement`）；缺的是强制/断点/单步的**画布件**。
- 先决条件（本批核实的硬缺口）：**元素→pc 映射**在 FBD/SFC 编译产物里都不存在 —— `FbdCompileResult` 只带错误定位的 nodeId，不带 node→ops 段映射；SFC 编译产物 lines 记 -1（无源行）。LD 的元素断点（`ElemLeaf/ElemSubcktSeries::breakpoint` 稀疏键）与单步（F10/F11）是沿 ladder 库既有的元素→IR 位置映射做的，这套映射必须先给 FBD（拓扑序 node→ops 起止下标）与 SFC（步/转换→段）各做一份。
- 建议路径（下一步专项）：①编译期记录 node→ops 起止（类比 LD `opLines`）；②断点 = 模型稀疏键 + 画布角标（画法抄 LD 的 Below 层/命中层）；③写值/强制复用既有路由（在线 EtherCatMonitor → 远程 LA1 → 本机 StDebugger → 画布仿真）；④单步沿 IR 走，命中时 `HighlightElement` 高亮。
- 裁定理由：动编译器产物结构 + 运行时停点，不是"轻量口径"能覆盖的（对比 B-3 是纯编辑器侧出图）；继续记档，列入后续专项。

---

## 附：本轮比对覆盖的文件量

| 侧 | 源 | 量 |
|---|---|---|
| SFC 对标 | `refs/codesys-sfc/` | 244 `.cs`（editor 155 + object 89） |
| FBD 对标 | `refs/codesys-nwl/NWLEditor/` | 315 `.cs`（FBD 专属/相关已筛选） |
| 我方 SFC | SfcModel/SfcCompiler/SfcEditor/sfc_test | ~5700 行 |
| 我方 FBD | FbdModel/FbdCompiler/FbdEditor/fbd_test | ~4500 行 |

> 附注：`.trae/documents/sfc-fbd-codesys-enhance_plan.md` 六项核实结论——SFC ①-⑥ **全部已落**（证据见 §1.1/1.3/1.4 各行）；FBD ①**部分已落**（仅模型字段+JSON，缺 `FbdValidMod`）、②③④**未落**（§2.3/2.2）。

---

## 7. 复核与补落（2026-10-12 第二批）

本轮先按代码逐项复核 §6 的"已落"说法，再把能收的都收掉。**核出来的四处文档与代码不符，已在下表点名。**

### 7.1 复核结论（文档 → 代码实际）

| 项 | §6 原说法 | 复核后 |
|---|---|---|
| SFC B-4 输入助手 | ✅ 已落 | **过头**：当时只把转换条件一格的「…」接到了平表助手，CODESYS 的三类（符号 / 跳转标签 / 关键字）没有 → 本轮补成分类树，见 7.2 |
| FBD A-3 死链路收拾 | ✅ 已落 | **半落**：`declTypesChanged` 仍 emit 但全仓零消费者；且 `FbdEditor::m_declTypes` 只过手不读 → 本轮删净（芯片文本本就由宿主按类型格式好再下发，编辑器不需要第二份表） |
| FBD RS/SR 内建块（§3.2 #15 待证） | 待证 | **已证并有不对称缺口**：两者都是 `IecLib` 真 FB；但 RS 在静态目录挂着 LD 专用插入命令、`EditorWindow` 并库 POU 时按名去重把它挡住 → FBD 目录里 SR 可选、RS 选不到 → 本轮补判据 |
| PLCopen #14 残余 | 已落（残余：ST 形参名） | **另发现一条**：导入侧 `connection@mod` 直接取属性值，没走 JSON 那条 `FbdValidMod` 名单 → 外来 `mod="X"` 静默收下、要等编译期才报 → 本轮补校验 |

### 7.2 本轮落地（7 项）

| 项 | 落点 | 判据 |
|---|---|---|
| PLCopen 导入 mod 校验 | `PlcOpenXml.cpp` 的 `readMod`（两处 connection 共用）：非法值点名警告 + 降级为无修饰（外来文件一个坏属性不该让全图导不进来，与自家 JSON 的硬拒有意不同，理由写在该函数注释） | `plcopen_test` 5a 段：把往返 XML 里的 `mod="N"` 改成 `mod="X"` → 导入成功、警告含"非法引脚修饰"、图里没有 `mod=="X"` 的边 |
| `declTypesChanged` 死链路删净 | `FbdEditor.cpp/.h`：删信号 + 删 `FbdEditor::m_declTypes`，`SetDeclTypes` 现地小写化后直接交场景 | 编译期即证（无消费者信号删除不影响行为）；菜单 enable 态仍由场景那份表现查 |
| RS 进 FBD 插入目录 | 新 `FbdPouCallables(cat)`（画布与自检共用一份判据）：`insertCmd==0` 或"库里是真 FB 且 FBD 无同类型内建块"；TON/CTU/R_TRIG/F_TRIG 仍排除（已有内建块形态），RE/FE/LIMIT 仍排除（库里查无此 POU，插进去链接不到） | `SelfTest` 5b2：RS/SR ∈，TON/CTU/R_TRIG/RE/FE/LIMIT/MOVE ∉ |
| SFC 细粒度插入命令 | `SfcScene::AddStepAbove`（在上方插步＝把入边一分为二；汇合/无入边拒绝，护栏写进判据）、`AddBranchLeg`（同源再引一条腿，汇流排由 `rebuildBuses` 自动补）；右键菜单三类入口，置灰必带给原因 | `SelfTest` 5a2：拓扑端点 + Chart() 落库两端；初始步无入边必须拒绝 |
| SFC 元素级诊断挂接（MessageIndication 对等物） | `SfcScene::setMarkedElements`（步 id/步名/转换 id 三口径，与 `HighlightElement` 同一套解析；每次编译**全量重放**）+ 步右下角/转换横杠左端红点 + tooltip 点名；宿主出口与 FBD 的 `SetNodeErrors` 同一条（`graphErrIds`），图一改即清空 | `SelfTest` 5a3：三口径命中 + 换名单必须撤旧 + 空名单清零 |
| 步在线时间显示 | 编译器 1.6/3.5 改为**每步**维护 `_t0_`/`_T_`（原先只给被 `.T` 引用或带超时/MinTime 的步发，在线看普通步就永远是 0）；随 `tRef` 预扫描与 `StepSym::step` 一起退役；画布在步本体左下角出一行 `T#<ms>ms`；宿主在线/仿真两条链读同一帧快照的 `_t_` 槽下发 | `sfc_test` 3d2：普通步 T 逐拍涨、失活归零；`SelfTest` 5a4：只给名单里的步出文本、空表必须撤干净 |
| SFC 工具箱拖放（hanging drop） | 工具箱新增「SFC 元素」组（步 / 宏步 / 转换分支腿），`ToolboxWidget::DragMime()` 收口 mime 字面量；`SfcEditor` 视口受理 `sfc:` 载荷 → `SfcScene::DropStep/DropBranch`（压转换=接进链、压步=插其下/加分支腿、空白=孤立步起手；宏步插完即开属性框补子图）；双击走视图中心 | `SelfTest` 5a5：四种落点拓扑。**本轮自测抓到并修掉一个真缺陷**：命中判据原本取"遍历到的第一枚"，而转换的 boundingRect 含右侧条件标注（可上百像素），密集版面会压住邻条 → 改成按距离取最近 |

| FBD 就地文字单元编辑（§3.2 #8） | 新增 `FbdBaseItem::InlineCellRect`（基类默认不可编；var/out 的名字行、有状态块的实例名行**按 paint 同一算式**给矩形）+ 场景侧 `CommitInlineText`（字符集校验与符号闸门逐项照 `EditItemProperties` 那条，拦住就不改；实例名有意不过闸门——它不是工程变量）+ 编辑器覆盖层 `QLineEdit` +「…」助手。双击落在可编格 → 覆盖层；常量/无状态块仍走对话框。被闸门拦下时覆盖层拉回同一格并留着刚打的那串（与 LD 同一口径）。**焦点坑照 LD 的结论处理**：按钮 `NoFocus` + `setFocusProxy(编辑框)`，且提交时先收编辑态再问闸门（模态框的焦点转移否则会再触发一次"失焦即提交"） | `--uitest` FBD 段改造为驱动覆盖层（真双击→真敲→真回车），判据加了"拦住后覆盖层拉回且留字"；闸门段判红 0 |

### 7.5 元素→pc 映射（专项的第一块，10-12 下午）

断点/单步/画布强制这六项卡在同一条先决条件上：编译产物里没有"元素 → op 位置"的映射。
本块先落**映射产出**（纯增量，不改任何执行语义），消费侧（StDebugger 的元素断点、画布角标、
JSON 稀疏键）见 7.5.1，判据与坑在这里定档：

| 项 | 落点 | 口径 |
|---|---|---|
| FBD 节点→ops 区间 | `FbdCompileResult::nodeSpans`（`FbdCompiler.cpp` 发射主循环） | 按发射序（拓扑序）追加；`[firstOp, lastOp)` 只表**归属**，不是执行互斥（EN 门外面套 IF…END_IF，区间里会给别的节点发临时量） |
| SFC 元素→ops 区间 | `SfcCompileResult::elementSpans`（转换主块 = 条件+fire；步主块 = in/out 汇算+状态方程） | key = 步 id / 转换 id，与 `SfcError::element`、`SfcScene::HighlightElement` 同一口径，否则"诊断能跳过去、断点打不上" |
| 记账写法 | FBD 侧用"下一轮开头收上一轮" | 发射循环里有好几条 `continue`（out 的修饰/类型分叉、未知块…），收尾放循环体末尾会被绕过 —— 实测第一版就漏掉了 out 节点，表现为"有的元素在表里、有的不在"，比整表缺失难查 |
| 不进表的元素 | 一个 op 都没发的节点 | var/const 是纯源，给它们区间 = 打了个"永远不会停"的断点；CODESYS 的断点也只落在块与输出上 |
| 失败路径 | `r.ok=false` 时 `ops` 与区间表一起清空 | 只清 ops 留着陈旧下标，消费方会拿越界 pc 去下断点 |

**给第二步的三个定档**（本块已按此写下注释，别再翻案）：

1. 侧表，不给 `IrOp` 加字段 —— 与既有 `opDocLines` 同形，历史产物逐字节不变。
2. 断点打在元素的**首 op**（LD 元素断点同规矩）；"暂停在哪个元素"才用"含该 pc 的最窄区间"反查。
3. **消费方必须在 `StLink::ExpandStCalls` 之后重算区间** —— 装载时一次调用会展开成一段 op，编译时刻下标当场作废（`opDocLines` 已有同一条坑的记录，`EditorWindow` 的 DebugImage 段）。
4. 作用域只到 irvm/StDebugger 与设备链路：FBD/SFC **不**在 LD 那套内嵌 `Simulate` 里跑（那边只走 LD 的 `IntOp`，跨语言调用在编辑态是 no-op），所以"画布就地仿真打断点"是第三条执行路径，不在本专项范围。

验证：`fbd_test` / `sfc_test` 各加一组区间判据（区间落在 ops 内、按发射序递增、纯源节点不进表、
SFC 三步两转换一条不少）；`--selftest` OK；`LD_UITEST_GATE=1 --uitest` 判红 0；
`ctest -C Debug -L unit` 31/31。

#### 7.5.1 消费侧落地（断点下得去、停得住、画布亮起来）

| 项 | 落点 | 判据与口径 |
|---|---|---|
| 展开期 per-op 归属 | `ExpandStCalls` 新增 `inElem/outElem`（`StLink.cpp` 的透传/合成/铺体四处 + `runPass` 的乒乓向量） | 只有**从输入透传**的 op 带原 key；展开合成的 pre/post 拷贝与铺进来的 POU 体一律留空 —— 体内 op 属于被调 POU 那张图，混进调用段会把两张图的 id 搅在一起。新参数追加在形参表末尾并默认 `nullptr`，LD/ST/IL 与 runtime 侧调用点一个字未改、行为逐字节不变 |
| 编译期区间进宿主 | `PouBuild::elementSpans`（FBD `nodeSpans` / SFC `elementSpans` 汇成同一份 `{key,firstOp,lastOp}`）→ `buildDebugImage` 摊成 `opElement` 喂展开器 | 展开过取 `outElem`，没展开就用摊好的那份（此时编译期下标即最终位置）；这是定档 3 的落点，`opDocLines` 的同一条坑早有记录 |
| 调试镜像 | `DebugImage::opElements`（与 `opDocLines` 并列的第三条侧表，定档 1） | 与 `segments` 等长；`StDebugger::Build` 按段数校验，错位**拒建会话**而不是静默把断点打到别人的指令上 |
| 元素断点 | `StDebugger::SetElementBreakpoints`（POU 名 → key 表） | 按 POU 限定：两张图的节点都叫 `n3`，不带限定就串到别人的图上。下断点 = 该 key 在展开后归属表里**首次出现**的 pc（定档 2）；查不到归属的 key（纯源节点、整段被展开吃掉）忽略而不是报错 |
| 暂停回显 | `StDebugger::PauseElement()` | 从当前 pc **往下**找最近的非空归属：停在 FB 体里时报把它调进来的那枚盒/那条转换，而不是"无归属" |
| 宿主接法 | `EditorWindow::elementBreakpoints()`（读**页签上的图元**而不是 `m_doc`，与 ST 页读实时断点集同口径）；`highlightPauseElement` 替掉原来那句"图形段，没有源码行" | 高亮复用 F7 诊断那条 `HighlightElement` 出口，所以"暂停在哪"与"错在哪"在画布上是同一种标记，不再有两套定位 |
| 断点入口 | FBD 选中节点 / SFC 选中步与转换 → **F9 切三态**（无 → 断点 → 禁用断点 → 无），`FbdScene/SfcScene::ToggleBreakpointOnSelected` | F9 被工具条"连接运行"占成窗口级快捷键，靠 `ShortcutOverride` 从 QAction 手里抢（LD 画布抢 F10/F11 同一手法），焦点不在图形页时照旧连/断。FBD 的 var/const 拒绝并点名原因（一行 op 都不发，断了也不会停）；SFC 的步与转换都是执行单位，无此拒绝分支 |
| 落盘 | 稀疏键 `Breakpoint`/`BreakpointOff`（`FbdNode`/`SfcStep`/`SfcTransition`，字段一律追加在结构体末尾） | 置位才写键、不升版本号；**悬空的 `BreakpointOff`**（没有 `Breakpoint`）读回即丢弃 —— 否则下一次保存会凭空多出一条断点。断点不入 dirty（与 LD 同口径：它不是语义改动） |
| 角标 | 画在图元墨色**之下**的 LightCoral 底板，禁用态只描轮廓（照 LD 的 `DrawElemBpWalk` 那一层） | FBD 四类图元共用 `FbdBaseItem::DrawBreakpointPlate`；SFC 用整块底板而不是圆点角标 —— 步的右上（宏标、E/X）与右下（诊断红点）都已经有主 |

范围按定档 4 收在本地调试会话：设备侧 `sendBreakpointsToDevice` 与轮询回显仍只走 `opDocLines`，
本轮只保证元素表**不影响**那条链路（并列的第三条表，不动既有两份）；FBD/SFC 也不进 LD 那套
内嵌 `Simulate`。

| 项 | 落点 | 判据 |
|---|---|---|
| 图形段的 F11 逐元素单步 | `StDebugger::StepLine` 的临时断点表 | 没有源码行时"下一条语句"就是**下一枚元素**：停点取每枚 key 的首 op（与下断点同一条判据），当前所在那枚整枚排除（否则正停在它首 Op 上时按 F11 原地不动）；铺进来的 FB 体与合成拷贝无归属，于是图形段 F11 是"盒到盒"的 step over，不掉进被调体 |
| 断点汇总表 | `EditorWindow::refreshBreakpointList`（列名 `行` → `位置`） | 画布断点跟在同 POU 的行号断点后，位置列直接给元素 id；**设备侧条数只算文档行** —— 元素断点不参与下发换算，把它算进"已下发"会让人以为设备上也停得住 |
| 宏步子图的元素 id | `SfcCompiler` 的 `Unit::elemPfx` → `SfcElementSpan::element` 带图层链（`s1/`、再往里 `s1/s1/`） | 子图内 id 各自从 `s0` 重编，同一张段里不带链就会撞：断点打在子图那枚、停在父图同 id 的步上。**根图的 key 逐字节不变**；`SfcError::element` 仍是裸 id —— 子图诊断落在子图窗口那张画布上，那里裸 id 才是对的。宿主侧 `elementBreakpoints()` 按同一拼法走 `Chart()` 的嵌套子图；暂停回显拿到带链的 key 时点亮**宿主宏步**那一层，完整链由状态栏那句给出（页面上那张画布只有根图） |
| 画布写值/强制 | `FbdScene::setValueWriteHook` + `writeOperandValue`；`FbdScene::contextMenuEvent` 在**在线/调试态**给 var/out 出"写入值…/强制值…" | 走的是 `m_locked` 那条早退分支的唯一例外 —— 恰恰只有登录之后才谈得上写值。出口只交"变量名 + 值文本 + 要不要冻结"，具体落到哪条通路（本机仿真强制表 / 本机运行时 / 设备 LA1 的 ForceVars）全由宿主那一份 `writeOrForceVar` 判，画布不复算第二套；块与常量在门口就被 `operandName()` 挡掉（块引脚是形参槽，归监视表按 `<实例>_<形参>` 名写） |

验证（消费侧）：新增 `element_bp_test`（不起 GUI，`add_executable` 直接把 `../editor/StDebugger.cpp`
编进来 + 名字进 `_unit_tests`）—— 按 key 下断点真停在首 op、停在铺开的 FB 体里反查回那枚盒、
纯源 key 打了不停、别的 POU 上同名 key 不误命中、图形段 F11 盒到盒（`n2`→`n3`→本拍跑完）；
`fbd_test` 加了含 ST_CALL 的"展开后归属没丢 + 解释器停在该 pc + 反查同 key"用例；
`fbd_test`/`sfc_test` 各加断点稀疏键往返与"旧工程没键"用例；
`SelfTest` 5e 钉画布入口那一层（F9 三态逐个读回 `Graph()`/`Chart()`、FBD 纯源节点拒绝并给原因、
启用/禁用两种落盘形状、`LoadGraph` 重放底板、SFC 步与转换多选齐切、悬空 `BreakpointOff` 读回即丢弃）；
`SelfTest` 5f 钉**按键这一层**：合成 `ShortcutOverride` 必须被画布 accept（不接就是工具条
"连接运行"吃掉 F9），紧接的合成 KeyPress 真把断点切进模型 —— FBD 与 SFC 各一条。
`SelfTest` 5g 钉画布写值/强制到宿主这一跳（var/out 交出的是操作数名 + 值 + force 标志；
块与常量在门口拒绝并给原因；宿主没给出口时拒绝而不是静默当成写成功）；
`sfc_test` 的两层宏步用例钉住图层链（根图 `s0`/`s1` 裸 id 各一条，子图 `s1/s0`、`s1/t0`，
再往里 `s1/s1/s0`，逐个 `count==1`）。
判红能力现场验过：把 5f 的抢键判据换成 F6 立刻报"没被画布接住"，把 `element_bp_test` 的停点
预期 +1 立刻 Failed（无头下真按键路由不可靠，`ldfbd_menu` 的 Ctrl+T 抖动是同一类，所以走合成事件）。
`ctest -C Debug -L unit` → 32/32（31 基线 + `element_bp_test`）；`--selftest` → OK（含新 5e/5f/5g）；
`LD_UITEST_GATE=1 --uitest` → 判红 0。底板像素与写值后的芯片回显仍未进无人值守判据
（`--shot` 本轮按要求未跑；画布那边的宿主拼链与编译器拼链是同一条规则的两侧，端到端只在
根图/一层子图上按 `count==1` 对齐过）。

### 7.3 剩余（截至 10-12 第二批后）



- ~~**SFC 画布上的"预备步 / 置步"**~~（CODESYS 的 activate step）：**已于 10-13 补落，见 §7.10**。
  原记档说"要在编译产物里留外部激活入口（跨 ieccore + 运行期）"——**侦察推翻了这一半**：
  那个入口早就在产物里（每个步的 BOOL 状态槽 `$SFC_<pou>_X_<步名>`，步方程是普通写槽、
  运行期强制表一压就停住），所以这一项落在**编辑器侧 + 一条共享命名契约**上，没动运行期。
  语义取"强制激活（粘住）"（用户 10-13 拍板），副作用是多步可能同时激活（"强制"的定义）。
- ~~**FBD 芯片的强制标记**~~：**已于 10-13 补落，见 7.6**（`pushLdMarks` 改名 `pushForceMarks` 并补 FBD 分支；
  画布画 `F` 角标与 `<值>` 徽标，标记随下一帧空表即时撤净）。**未做**：画布侧的"释放强制"右键入口 ——
  撤除仍只有监视表/`释放值` 菜单一条路（此前 FBD 根本没有角标，这条无从谈起；本轮只补显示侧）。
- ~~**子图断点的端到端对齐**~~：**已于 10-13 补落，见 7.7**（"镜像"收成一条共享规则
  `ladderapp::SfcBreakpointKeys`，画布侧改调它；`sfc_test` 补四层嵌套 e2e 与编译器区间表逐条对齐）。
- **SFC 助手的"局部/全局分离"**：三类已给（符号/跳转标签/关键字），但宿主下发的是一份混表（`m_stWords`），要按作用域拆开发给画布才谈得上 CODESYS 那 11 个开关里的局部分列。~~**已于 10-13 补落，见 7.8**~~（宿主新增全局侧词表 `m_globalWords` + 按页签现算 `localVarNamesOf`，SFC 分支下发给画布；画布把"符号"类别拆成"局部变量/全局变量"两组，未下发时退回单组平表）。
- ~~FBD **实例名/引脚实参的输入助手深化**~~（§3.2 #9 余下部分）：**已于 10-13 补落，见 7.9**。原记档说"没有按类型过滤/关键字类别"——**关键字类别其实早就在了**（宿主候选表带 `local=2` + `ld/iaKeywords` 并入 + `ld/iaSeparateScopes` 分三组，见 §7.9 的复核；那句是 10-10 的记档，写于结构化候选表落地之前）。本轮补的是**类型过滤**：助手顶部多一个"类型"下拉，FBD 盒实例名单元格把块类型作为预选交给它。
- SFC 工具箱拖放里**没有**「跳步」条目：jump 是转换上的标记，拖下去没有目标步就是一枚编不过的空转换 —— 入口摆出来却落不了地比没有入口更糟，转换对话框里勾"跳转"即可（有意不做）。
- §3.1/§3.2 的 C 档（运行期 Flags 15 项、嵌入 diff、ShowBoxIcon、独立打印排版、PLCopen 的 SFC 通道、`sfc-variable`/`Symbol`/`Exclude` 属性）维持原判：远期或有意不做。

### 7.4 验证（10-12）

`ctest -C Debug -L unit` → 31/31；`--selftest` → OK（含本轮新增 5a2/5a3/5a4/5b2 四段）；`LD_UITEST_GATE=1 --uitest`（本轮新增的闸门段快通道，跳过要等跨进程仿真的那几段）→ 判红 0；`sfc_test`/`plcopen_test`/`fbd_test` 全绿。`--shot` 像素套件本轮未跑（步计时槽与画布红点会进像素，下轮对基线补一次）。

### 7.6 补落（2026-10-13）：FBD 芯片强制 / 准备值标记（§7.3 第 2 项）

§7.3 记的缺口是"FBD 画布写值/强制后芯片会反映现值，却不画 CODESYS 那个 `F` 角标
（`pushLdMarks` 只推 LD 页 `tab.lang != Ld → continue`）；撤除强制也只有监视表一条路"。
本轮补齐，两侧共用同一份表、同一口径。

| 项 | 落点 | 判据与口径 |
|---|---|---|
| 画布标记状态 | `FbdVarItem/FbdOutItem::setForceMark(bool, QString)` + 绘制助手 `DrawForceBadges` | 红底反白 `F` 与蓝底反白 `<值>`，与 LD `draw.cpp` 的 `DrawForceBadge`/`DrawPreparedBadge` 同色同形。**画在名字行内右对齐**（先 `<值>` 最右、`F` 在其左，与 LD 排布一致）：图元绘制被裁在 `boundingRect` 之内，角标挂到框外会被直接裁掉（LD 那张是独立一层，不受此限，别照搬"贴芯片右缘外侧"）。标记不越框 → 不触发几何通知（与 `setLive` 不同，连线端点不动） |
| 表的下发 | `FbdScene::setForceMarks(forced, prepared)` → `applyForceMarks()` | 键统一小写（与 `m_live` 同口径；LD 那张表是大小写敏感，归一化只在画布侧做）。**纯显示**：不参与求值，值仍只走 `setLiveValues` |
| 重放 | `FbdScene::LoadGraph` 末尾 `applyForceMarks()` | 与 `m_undeclared`/`m_errorIds` 同一条：切页/撤销回放会重建整张图，不重放就把 `F` 角标弄丢 |
| 宿主推表 | `EditorWindow::pushLdMarks` → **`pushForceMarks`**（重命名），循环里补 FBD 分支 | 同一份 `currentForceTexts()` + `m_ldPrepared` 推给 LD 与 FBD。撤除强制（表清空）下一帧自然撤净角标，不必再走监视表那条单行道 |
| 拒绝面 | 只有 var/out 有"一个可写的操作数" | 块引脚是形参槽、常量不可写（写值入口 `writeOperandValue` 已挡），标记自然也不挂 |

**本轮范围**：只补**显示侧**（角标画出来 + 宿主推表）。**画布侧的"释放强制"右键入口仍未做** ——
撤除强制还是只有监视表 / 调试菜单「释放值」两条老路；本轮之后撤除的效果是"标记随下一帧空表撤净"
（此前 FBD 上没有角标，谈不上撤除回显）。

验证：`SelfTest` 新增 **5h**（大小写无关命中、准备值落 out、不在表里的图元不挂、空表撤净、
`LoadGraph` 重放、`FbdEditor::SetForceMarks` 转发到画布）；**灵敏度翻转**（`applyForceMarks`
首行 `return`）→ `SELFTEST FAILED (5)`，与 5 条正向断言一一对应，恢复后 `SELFTEST OK`；
`ctest -C Debug -L unit` → **32/32**；Debug/Release `--selftest` 均 OK；Release
`LD_UITEST_GATE=1 --uitest` → **判红 0**。像素级（角标真的画出来）**未进无人值守判据** —— 与
7.5.1 的"断点底板像素未进判据"同一处境，下轮 `--shot` 对基线补一次。

### 7.7 补落（2026-10-13）：子图断点三层以上嵌套端到端对齐（§7.3 第 3 项）

§7.3 记的缺口：编译器侧的图层链已按 `count==1` 钉住（只到两层），而宿主
`EditorWindow::elementBreakpoints()` 的拼链是"**同一规则的镜像**"——两份实现写同一条拼法，
三层以上嵌套从没跑过端到端。本轮把镜像收成**一条共享规则**，再补三层以上的 e2e。

| 项 | 落点 | 判据与口径 |
|---|---|---|
| 规则下沉 | 新增 `ladderapp::SfcBreakpointKeys(const SfcChart&)`（`ieccore/SfcModel.hpp/.cpp`；纯模型、不依赖 Qt） | 走图收**启用态**标记的 key（`breakpointOff` = "留着标记但不停"，不进表）；子图元素带图层链 `<宿主步id>/`、再深 `<a>/<b>/`。这个拼法就是与 `SfcCompiler` 的 `SfcElementSpan::element` 的**契约**，已写进函数注释 |
| 画布侧改用共享规则 | `EditorWindow::elementBreakpoints()` 删掉本地递归 lambda，改调 `SfcBreakpointKeys` | 两份镜像 → 一份。此前"改了编译器忘了改画布"会让断点打得上、调试器却停不住 |
| e2e | `sfc_test` 新增：root → `s1` → `s1` → `s1` → `s0` **四层**图 | 每层步与转换各打一条（8 条）+ 一条禁用态；断言恰好 8 条、链逐层串开无撞名（`s1/s1/s1/s0`、`s1/s1/s1/t0` 各 `count==1`）、禁用态那条不出现；**并与编译器区间表逐条对齐**：`comp.size()==12`（2 步 + 1 转换 × 4 层）、每个宿主 key 在表里 `count==1` |

验证：`sfc_test` 全绿；**灵敏度翻转**（去掉链前缀 `pfx + s.id + "/"` → `pfx`）→ **8 条 CHECK 失败**，
恢复后全绿；Debug/Release 构建 EXIT=0、`--selftest` OK；`ctest -C Debug -L unit` → **32/32**；
Release `LD_UITEST_GATE=1 --uitest` → **判红 0**。

### 7.8 补落（2026-10-13）：SFC 助手"局部/全局"作用域分离（§7.3 第 4 项）

§7.3 记的缺口：转换条件输入助手的三类（符号 / 跳转标签 / 关键字）都在，但"符号"这一类
宿主下发的是一份**混表**（`m_stWords`：声明名 + 类型名 + POU 名 + 关键字 + 符号）——它
既能补全变量、也能补全类型与 POU 名，恰恰**分不出作用域**。CODESYS 的 Variables 类别是
"局部 / 全局"两个独立开关，画布要按作用域拆开才谈得上对齐。本轮把这一跳补齐。

| 项 | 落点 | 判据与口径 |
|---|---|---|
| 画布侧作用域接口 | `SfcScene::setScopedOperandWords(local, global)` + 只读查询 `operandAssistantGroups()`；`SfcAssistGroup{QString title; QStringList words;}` | 下发过作用域（两侧任一非空）→ 两组：`局部变量` / `全局变量`；**两侧都空 → 退回单组 `符号` 平表**（老调用点一个字不改，且任何"忘了下发"的路径都不会把候选词弄没）。`EditTransitionDialog` 改按 `operandAssistantGroups()` 建组（跳转标签/布尔运算符两组照旧跟在后面） |
| 宿主推表 | `EditorWindow`：新增全局侧词表成员 `m_globalWords`（`refreshStSupport` 里与 `declaredNames` **同一遍**收的 `globalNames`：全局表 + EtherCAT I/O 位 + 轴/组状态 + 库全局；去重） | 全局侧**不含**类型名/POU 名/关键字 —— 正是它与 `m_stWords` 混表的区别。**不**复用 `m_stWords`：那是"全量语言词表"，拿它当全局侧会把类型名当全局变量、还牵连 ST 补全 |
| 局部侧现算 | 新增 `EditorWindow::localVarNamesOf(pouName)`：ST 取 `StEngine::CollectDeclaredVars(p.text)`、其余语言取 `p.vars`，再并声明面板 `declPaneOf(pouName)->Vars()`（实时编辑的声明表可能比文档新），去重 | 与 LD 未声明检测同一条优先级（它也用 `decl->Vars()`）。按页签现算，不进 `m_stWords` |
| 下发 | `markUndeclaredForTab` 的 SFC 分支：`se->SetScopedOperandWords(localVarNamesOf(pouName), m_globalWords)` | 与"未声明名字"同一遍下发；`SfcEditor::SetScopedOperandWords` 转发到 `SfcScene` |

验证：`SelfTest` 新增 **5i**（未下发＝单组平表；下发后＝两组且组内容正确；只下发全局侧＝仍两组；
清空＝退回单组；`SfcEditor::SetScopedOperandWords` 转发到画布）；**灵敏度翻转**（
`operandAssistantGroups` 的 `if (m_localWords.isEmpty() && m_globalWords.isEmpty())` 改成 `if (true)`）
→ **3 条断言失败**，恢复后 `SELFTEST OK`。新增闸门用例 `GateCaseSfcScopedWords`（`--uitest` 快通道）
验"宿主 → 画布这一跳"：真开 `SfcMain` 页后断言画布报两组、全局组含工程全局 `ldIn1`、
局部组不含全局名、两组都不含平表里的 POU 名（`LdMain`），并以 `EditorServices::OperandWords()`
含 `LdMain` 作反向对照（证明区分度存在）。判据只用 `words` 内容、不比组标题（标题走 `tr()`，
随界面语言变）。**灵敏度翻转**（把宿主下发的全局侧换成混表 `EditorServices::OperandWords()`）
→ `uitest[sfcscope]: ... 无POU名=否` → **判红 1 条**，恢复后 **判红 0**。

夹具限制：`basic_instr` 的 `SfcMain` 不声明任何局部变量（动作体全用全局），局部组合法为空；
闸门用例因此只判"两组存在 + 全局侧正确 + 两侧不混"，不判局部非空。

Debug/Release 构建 EXIT=0、`--selftest` OK；`ctest -C Debug -L unit` → **32/32**；
Release `LD_UITEST_GATE=1 --uitest` → **判红 0**。

> 环境坑（记一次）：闸门与 `ctest -L unit` **并行**跑会把 CPU 抢到 `basic_instr_selftest_test`
> 的逐拍判据失败（虚拟 PLC 按实时时钟配速，被抢占就丢拍；单独重跑 `逐拍断言全过`）。
> 判据串行跑，别为了省时间并发。

### 7.9 补落（2026-10-13）：FBD 就地单元格的输入助手**类型过滤**（§7.3 第 4 项 / §3.2 #9 余下部分）

**先复核，再动手**（原记档有一半是过期的）：§7.3 那条写"没有按类型过滤/关键字类别"，
但 `git show 8dcb748`（10-10）确认当时的助手**只有纯名表**；结构化候选
（`SetOperandTableCallback` → 类型/地址/作用域）是**之后**才落地的，`local=2` 的**关键字档**
与 `ld/iaKeywords` / `ld/iaSeparateScopes` 分组也在那一批。所以"关键字类别"**已经在**，
真正缺的只有**类型过滤**。本轮只补后者，并顺手把 §7.3 / §3.2 #9 的过期记档改掉。

| 项 | 落点 | 判据与口径 |
|---|---|---|
| 过滤规则（纯函数） | `EditorServices::OperandTypeChoices`（候选里出现过的类型：去重、保留原拼法、大小写不敏感排序、跳过空类型）、`OperandMatchesType`（空 = 全过；否则大小写不敏感比对；**候选没类型 = 不入选**）、`OperandTypeComboIndex`（预选下标：0 = 全部类型，i+1 = types[i]；没命中退回 0） | 三条都是**纯函数**：对话框与自检共用同一份口径（与 SFC 助手那条"给画布留只读查询"同一个理由——模态框没法无人值守驱动）。`maincontrols.h` 里 `LD_EXPORT` 出去 |
| 对话框 UI | `Dialogs::ShowOperandAssistant` 新增 6 参重载（末位 `LdOperandFilter`）；搜索框右侧加"类型"下拉（objectName `iaTypeCombo`，首项"全部类型"） | **只在候选真带类型且 ≥2 种时**才摆下拉（纯名表逐字节不变 → 老宿主/独立跑 ldmicro 不受影响）。`refill` 把类型与子串两个条件**与**起来；切类型即时重算 |
| 预选与"不许一开就空" | `filter.type` 命中某类型就选它，否则停在"全部类型" | FBD 盒实例名给的是**块类型**，而实例名**不必是已声明变量**（`FbdCompiler` 只要求非空 + 唯一，见 `FbdCompiler.cpp:289`）→ 该类型很可能一个候选都没有；预选到空类型只会让助手一开就是空列表，所以没命中必须退回 |
| FBD 取期望类型 | `FbdInlineTypeHint(const FbdBaseItem*)`（`FbdEditor.h/.cpp`）：带状态的盒实例名单元格 → 块类型；变量/输出单元格 → 空 | 变量/输出是项目变量，**引脚类型在画布上拿不到**（`FbdBlockPins` 只存名字，且多数引脚是多态的 ANY_NUM/ANY_BIT，"按类型精确过滤"在那里语义上就是错的）→ 给不出可信期望类型就不给。`BeginInlineEdit` 存进 `m_inlineTypeHint`，"…"按钮经 6 参重载带下去；只读探针 `FbdEditor::inlineTypeHint()` 供闸门取证 |
| SFC 侧 | 不动 | SFC 转换条件走的是自己的分组对话框（`ShowGroupedAssistant`），与本条无关 |

验证：`SelfTest` 新增 **5j**（类型表去重/排序/跳空；空过滤全过；大小写无关命中；不同类型不放过；
**未知类型不给后门**；预选下标命中/大小写/未命中退回/空值停在 0；`FbdInlineTypeHint` 对
带状态盒＝块类型、无状态盒与 var/out＝空）。**灵敏度翻转**（三条规则同时翻旧：类型表不去重不跳空、
匹配恒真、`FbdInlineTypeHint` 不看 `HasState`）→ `SELFTEST FAILED (4)`，四条失败信息与四处
破坏**一一对应**，恢复后 `SELFTEST OK`。

新增闸门判据（**并入既有 `GateCaseFbd` 末尾**，不另开用例）：真开 `FbdMain` → 取一个带状态块
（夹具里是 `TON`）→ `BeginInlineEdit` → 断言单元格真打开且 `inlineTypeHint()` == 块类型 →
`EndInlineEdit`。**灵敏度翻转**（`m_inlineTypeHint = FbdInlineTypeHint(item)` → `.clear()`）→
`uitest[fbdtype]: 块=TON 单元格=是 预选类型=` → **判红 1 条**，恢复后
`uitest[fbdtype]: 块=TON 单元格=是 预选类型=TON` → **判红 0**。

未进判据（记档）：对话框里"类型"下拉的**控件级**行为（条目/预选/联动 refill）未进无人值守判据 ——
它由三条纯函数覆盖到规则层，控件接线是直连（与 SFC 助手同一处境）；下拉的像素/交互同理。

Debug/Release 构建 EXIT=0、`--selftest` OK；`ctest -C Debug -L unit` → **32/32**；
Release `LD_UITEST_GATE=1 --uitest` → **判红 0**。
**§7.3 五小工程进度 4/5**（只剩 SFC 画布"预备步/置步"）。

### 7.10 补落（2026-10-13）：SFC 画布"预备步 / 置步"（§7.3 第 1 项 / §3.1 #4）

**先侦察，再动手 —— 原记档的前提有一半被推翻**。§7.3 那条写"SFC 的图元上没有'一个可写
变量'……对等入口要在**编译产物里留外部激活入口**（跨 ieccore + 运行期）"，把它归成这批里
成本最大的一项。侦察结论是**不用动运行期、也不用改执行语义**，因为那个"外部激活入口"其实
**早就在产物里**：

1. `SfcCompiler` 给每个步发射一个 BOOL 状态槽 `$SFC_<pou>_X_<步名>`（根图口径；
   `SfcCompiler.cpp:602` 的 `xVarOf`，`u.pre == "$SFC_" + pouName`）——它就是"该步是否激活"
   的唯一真相，头注释里也早把它写成契约。
2. 步方程 `X' = (X AND NOT out) OR in` 是**普通写槽**（`OP_SET_VAR_TO_VARIABLE`），而
   `IrInterpreter::SetVar` 的第一句就是 `if (ForcedBlocks(name)) return;` —— 一旦这个槽进了
   运行期强制表，步方程的写入被吞掉，X 停在强制值上：**置 TRUE = 保持激活、置 FALSE =
   保持失活、撤强制 = 回到自然演化**。这正是 CODESYS 的 activate step 语义。
3. 强制链路（`EtherCatMonitor::ForceVarText` → `RuntimeEngine::ForceValues` →
   `IrInterpreter::SetForce`）**没有声明表过滤**，只过 `KnownVar`（槽存在即可，跑过一拍就在；
   首周期初始化块里对每个步写一次，所以第一个扫描周期后必然存在）。

所以这一项落在**编辑器侧 + 一条共享命名契约**上，与 FBD 的写值/强制（§7.5.1）复用同一套
通路（`writeOrForceVar` / `releaseOneForce` 一次分流本机仿真 / 本机运行时 / 设备 LA1）。

**语义选择（用户 10-13 拍板）**：取**强制激活（粘住）**，不做"一次性置位"。理由：记档原文
写的就是"预备步/强制激活"；且粘住语义与现成强制表 1:1（"释放置步"撤强制即恢复），而"一次性
置位"要在编译产物里另开一个请求槽（编译器多发射 op、所有 SFC 产物都变），风险高一档。
**已知副作用（记档）**：被强制的步不随出边转换失活 —— 出边条件为真时下游步也会激活，于是
可能出现**多步同时激活**。这就是"强制"的定义（与 LD/FBD 强制一格不随程序回写同理），
"释放置步"即回到单步自然演化。

| 项 | 落点 | 判据与口径 |
|---|---|---|
| 命名契约（单一规则） | `ladderapp::SfcStepActivationVarName(pou, step)`（`SfcCompiler.hpp`，header-only inline） | 产出 `"$SFC_" + pou + "_X_" + step`。**契约**：必须与编译器真发过的槽名逐字节一致，否则"画布上置步看着成功、运行期毫无反应"（最难查的静默失败）。编辑器拿它拼强制目标名；`sfc_test` 拿它对编译器产物取证。`SfcCompiler.cpp` 的 `xVarOf` 处留了指向本契约的注释 |
| 画布出口 | `SfcScene::setStepActivateHook` / `activateStep`（`SfcEditor.h/.cpp`），枚举 `SfcStepActivate{Activate,Deactivate,Release}` | 画布**只交出"步名 + 想要的状态"**，不拼槽名（画布不知道 POU 名，宏步子图窗口里更是另一张图）；落哪条通路由宿主判 —— 与 FBD 的写值/强制同一口径，画布不复算第二套。没有出口（离线/宿主没注入）→ 返回 false 并给原因，不静默当成功 |
| 右键入口 | `SfcScene::contextMenuEvent`：**只在 `m_locked`（在线/调试态）且命中步**时加"置步（激活）/ 复位步（失活）/ 释放置步" | 与 FBD 画布写值/强制同一条"早退分支的唯一例外"——恰恰只有登录之后才谈得上置步。步是状态、转换是表达式，所以只有步有这一组（转换没有可置的东西）。保持可点：失败时弹原因，比灰着不解释更清楚 |
| 宿主接法 | `EditorWindow` 建 SFC 页时 `SetStepActivateHook`：`SfcStepActivationVarName(sfcPou, step)` → 置位走 `writeOrForceVar(name,"TRUE"/"FALSE",force=true)`、释放走 `releaseOneForce(name)`；`pushForceMarks` 加 SFC 分支 | 立刻 `pushForceMarks()` 刷角标（设备侧异步，下一帧监视快照补上）。释放复用现成单条撤强制出口，不另开一条 |
| 强制角标 | `SfcStepItem::setForced`（红底反白 "F"，与 FBD 画布 / LD `DrawForceBadge` 同色同形）；`SfcScene::setForcedSteps`（**步名小写**集合）；`ForcedSfcSteps`（`EditorWindow.cpp`，从同一份强制表按 `$sfc_<pou>_x_` 前缀挑步名） | 角标占顶行**最左**格，E/X 角标让位（右上归宏标、右下归诊断点、左下归步时间）。空集合 = 撤净（停机/断开）。子图槽带 `_M<n>` 前缀，锚在 pou 名后的 `_x_` 上天然排除（与 `LiveSfcStepTimes` 同一手法） |

验证：`sfc_test` 新增 `TestStepActivationSlotName` —— 编译一张图，逐个步断言
`SfcStepActivationVarName(pou, 步名)` **真出现在产物 ops 的 `name1` 里**（命名契约对着编译器
取证）。`SelfTest` 新增 **5k**：契约拼法；画布→宿主按 `(步名, 状态)` 转发（Activate / Release
各一条）；无出口时拒绝且给原因；空步名在问出口之前就被拒；`setForcedSteps` 只标中该标的步、
空集合撤净。

**灵敏度翻转（两次）**：① 把生产代码 `SfcStepActivationVarName` 的 `_X_` 改成 `_Y_` →
`SELFTEST FAIL: 步激活槽名拼法不对（置步的强制目标会打空）` + `sfc_test` 三条 `CHECK failed: found`
（两侧判据同时红）；② 把 `activateStep` 的"无出口 → 拒绝"改成"静默返回 true" →
`SELFTEST FAIL: 没有置步出口时该拒绝并给原因`。恢复后两侧全绿。

新增闸门判据 `GateCaseSfcStepActivate`（真 `EditorWindow`，`SfcMain` 页）：断言**宿主确实注入了
置步出口**（`HasStepActivateHook()`，这是 SelfTest 的桩出口证不了的一跳）+ 离线时宿主**诚实地
回绝**（不是静默当成功）。实测 `uitest[sfcstep]: 出口注入=是 首步=Start 离线拒绝=是` → 判红 0。

未进判据（记档）：右键菜单项本身要在线态（`m_locked`）才出现，无人值守下没有在线运行时可驱，
故菜单的**出现条件**未进闸门 —— 它由 `contextMenuEvent` 里那一个 `if (m_locked && hitStep)`
直连覆盖，转发与拒绝由 5k 钉；"F" 角标的像素同理（§7.6 的 FBD 角标同一处境，下轮 `--shot`
对基线补一次）。**另**：强制表在**下载/停机**时被清空（`ReleaseAllForces`），所以置步是
"在线调试这一版程序"的临时手段，与所有强制的生命周期一致。

Debug/Release 构建 EXIT=0、`--selftest` OK；`ctest -C Debug -L unit` → **32/32**；
Release `LD_UITEST_GATE=1 --uitest` → **判红 0**。mtime 链：源 ≤14:37:59 < Debug exe 14:38:13
< Release exe 14:50:19 ✓。
**§7.3 五小工程进度 5/5 —— 全部收口。**
