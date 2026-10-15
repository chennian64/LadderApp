# CODESYS CFC 反编译比对与移植可行性规划（2026-10-14）

> **对标**：`C:\Inovance Control\InoProShop\CODESYS\PlugIns\…\CFCEditor.plugin.dll`（3.5.11.10，962 KB）+ `…\CFCObject.plugin.dll`（3.5.11.0，200 KB），本轮用 ilspycmd 8.2.0.7535 全量反编译到
> `.workbuddy/refs/codesys-cfc/{cfc-editor,cfc-object}` —— **257 + 67 = 324 个 `.cs`，44 844 + 13 357 = 58 201 行**。
> 前缀简写 `[CO]` = `cfc-object/_3S/CoDeSys/CFCObject/`、`[CE]` = `cfc-editor/_3S/CoDeSys/CFCEditor/`。
> **我方基线**：`ieccore/…/FbdModel.*`(170+344) + `FbdCompiler.*`(1112+99) + `editor/FbdEditor.*`(3696+801) + `test/unit/fbd_test.cpp`(1152) = **7 374 行**；
> SFC 侧 9 109 行；LD 侧 `third_party/ladder` 39 402 行。
> **取证层级**：本文编译语义/模型字段一类是我一手读码（`[CO]CFCLanguageModelBuilder.cs`、`[CO]FillExecutionOrderTableVisitor.cs`、`[CO]Common.cs:154-169`、
> `[CE]GfxEdAdapter.cs:1235-1330/1485-1545`、`[CE]RoutingTable.cs:1004-1086`、`[CO]CFCInputElement.cs` / `CFCOutputElement.cs`）；
> 标 ⚑ 的行来自分头清点后未逐行复述的转述，**落码前须回代码二次取证**（沿用旧例：凡"已落/已有"都要回代码复核）。
> **与既有文档的关系**：`CODESYS反编译实现度比对-2026-10-09.md`（LD）、`CODESYS-SFC-FBD反编译实现度比对-2026-10-10.md`（SFC/FBD）之外新增第三语言；
> 那两份与本文无冲突项，但 CFC 的判定会反向暴露 FBD 的两条结构性缺失（见 §3 末）。
> **范围已裁定（10-14）**：立 **C 档·全量对齐**（§5），交付按 A→B→C 三段推进（§7）。**本轮只到规划为止**——§6 七个裁决点逐项拍板后才动代码。  
> **并行会话提醒**：`editor/EditorWindow.*`、`editor/main.cpp`、`docs/真缺口实现计划-2026-10-13.md` 此刻正在被另一会话写（mtime 90 分钟内）。本文只是新增文档，不动那些文件；实施期 P0/P1 的接线步要先看 mtime。

---

## 0. 结论速览

**可行，而且比 SFC 那一轮"有得复用"更多：CFC 的画布骨架我方已经具备（FbdEditor 走 QGraphicsView 图元制，与 CODESYS 的 GfxCell 制同构），
编译通路也能直接沿用 SFC 已验证的"图 → ST 文本 → StEngine"路线，且 CFC 最玄的"连续/无固定顺序"语义在 CODESYS 里根本不是特殊机制——
它把图生成成一段按拓扑序排好的赋值语句，靠变量跨扫描驻留自然形成一拍延迟。真正的净新增只有三块：多页 + 命名网标、连线绕径路由、画布内嵌表达式编辑。**

| 维度 | 我方现状 | 差距量级 | 一句话结论 |
|---|---|---|---|
| 画布骨架（图元制、三层、缩放、橡皮筋、撤销） | 已有（FbdEditor/SfcEditor） | 小 | CODESYS CFC 用的就是 LD/FBD 同一套 `GfxEdControl`；我方 Graphics View 是等价物，**fork 即可** |
| 元素族（Box / Input / Output / 连接标号 / 页 / Jump·Return·Label / Selector·Composer / Comment） | 只有 Box 一族 + var/const/out | 中 | 8 个新图元类，但每个都是"边框 + 文本格"的变形，FbdBaseItem 体系能扛 |
| 自由坐标 + 多页 | 自由 x/y 已有；**无页概念** | 中 | CFC 的页是一等内容（有名字/说明/纸幅/页序），三语言里只有它要 |
| 命名信号（net）与隐式变量 | 靠 var/out 节点名 + `$f_` 临时量近似 | 中 | CODESYS 每根未接线的输出脚造一个 `POU__ImpVar__<pinId>`、`{attribute 'hide'}`、类型 `__LAZY` |
| 连线上直接写 ST 表达式 | 只有 const 的 `litText` | **大** | CFC 的引脚文本是**任意表达式**，要画布内嵌单行 ST 编辑器 + 输入助手 |
| 执行顺序与反馈环 | 拓扑排序 + **遇环直接报错** | **大（语义级）** | CFC 允许环：排序时把无法入序的元素按稳定次序留下 → 该边读上一拍值。机制我方已具备（IR 变量是跨扫描持久槽） |
| 连线绕径路由（Lee 网格 + 控制点 + 关节点 + 线段拖动） | 直线/折线 `QGraphicsPathItem` | **大（净新增）** | `[CE]RoutingTable.cs` 1554 + `SparsePointArray.cs` 509 + `ConnectionRoutingVisitor` + `MoveConnectionLineAction` 1069 ≈ 3.5–4k 行当量 |
| 在线监视（值芯片、连线按流量着色、强制/准备值） | FBD 有值芯片 + 编辑锁 + 写入钩子 | 中 | CFC 特有 = **连线本身按线上表达式取值着色**（`[CE]CollectMonitoringConnectionsVisitor.cs:56-70`、`Common.GetPenForConnection`） |
| 打印（分幅 / 海报 / 逐页） | 已有通用分幅 `PrintPaginate`（10-13） | 小–中 | 复用，补"页方向"与跨页网标续接标记 |
| Diff / 交叉引用 / 重构改名 | LD/SFC 元素级 diff 已落（10-13） | 中 | CFC 的 diff 靠**虚拟左右模型 + 影子图元**；交叉引用走 `OwningList` 树 |
| 语言接线（枚举/存档/分发/编译/图标/diff/交叉引用） | 6 种语言 | **面广但机械** | `PouLanguage::` 共 250 处；`EditorWindow.cpp` 一家 83 处 |
| 交换格式 | PLCopenXML 有 FBD/LD/SFC/ST/IL | 无解 | **CFC 不在 PLCopen 语言集内**，只能自有 JSON；导出需降级为 FBD |

三个最该记住的判断：

1. **"连续语义"不需要新的运行时机别原语。** CODESYS 的做法是把 CFC 元素序列化成 ST 赋值语句流，`Items` 文档序即发射序（`[CO]AbstractCFCItemVisitor.cs:8-36` 固定遍历序 =
   文档序；`[CO]FillExecutionOrderTableVisitor.cs:22-33` 给每个"产出语句"的元素按 DFS 编号），插元素时用 `TopologicalInsert` 维持拓扑，
   命令 `OrderByTopology` / `OrderByDataFlow` / `SetExecutionOrder` 让用户重排（`[CE]GfxEdAdapter.cs` 的 `AbstractOrderAction` 用 `SwapAction` 列表实现，可撤销）。
   **环**怎么处理：编辑器先按网络做 `MakeNetwork`/`OrderNetwork`（`[CE]GfxEdAdapter.cs:1242-1330`），
   已定序元素与 Selector 钉住不动，其余按 Kahn 式入度推进；推不动（成环）就按原有相对次序落在队尾——
   `FindFeedbacks`/`HasFeedback`（`:1485-1540`）把"这条输入脚读的是上一拍"标出来供显示。
   我方对应条件：IR 槽位跨扫描驻留（`ieccore/src/FbdCompiler.cpp:463-476` 注释与 `DeclareState` 登记），
   所以"读尚未写入的槽 = 上一拍值"天然成立，**不需要造延迟元件**。
2. **代码生成该走 SFC 那条文本路，不该走 FBD 那条直出 IR 路。** `[CO]AbstractCFCImplementationObject` 把整个图物化成
   `_declarationSnippet` / `_implementationSnippet`（缓存，任何增删改即失效，`:551-577`），语句里插 `{p <itemId>}` 位置 pragma 让编译器把错误钉回图元
   （`[CO]CFCLanguageModelBuilder.cs:103`），错误位置文案是"元素 N / 连接标号 X / 输入元件"（`[CO]AbstractCFCImplementationObject.cs:495-547`）。
   我方 `ieccore/src/SfcCompiler.cpp:780-800` 的 `CompileSt` 已经在做同一件事（`PROGRAM … END_PROGRAM` 包装 + 传 decls/types/catalog 给 StEngine）。
   **理由不只"同源"**：CFC 的引脚文本是任意 ST 表达式（`[CO]CFCInputElement.cs:160-180`、`TooFew/TooMany…ForTheBox` 一类校验全靠把表达式塞进文本让编译器判），
   直出 IR 要么重造表达式解析器，要么放弃该能力。位置映射我方不必抄 pragma——**用"一行一语句 + 行号→元素 id 表"**即可（StEngine 已报 `line:col`）。
3. **代价集中在"画布之外的三件事"，不在语言本身。** 工作量排序（详见 §5）：绕径路由 ≈ 多页与网标 > 内嵌表达式编辑 > 元素族本身 > 语言接线 > 在线连线着色。
   换句话说：**能跑起来的 CFC 很便宜，长得像 CODESYS 的 CFC 很贵。** 所以要按档位切范围，而不是一次对标 324 个文件。

---

## 1. CFC 是什么：与 FBD 的七点结构性差异

CODESYS 的 CFC 不是"能画多网络的 FBD"，差异点如下（左＝对侧证据，右＝我方现状）。

| # | 差异 | CODESYS 证据 | 我方 | 移植含义 |
|---|---|---|---|---|
| 1 | **引脚文本 = 表达式**，不只是连线 | `[CO]CFCInputElement.cs:18-22`（0 入 1 出）、`:160-180 GetExpression`；错误族 `ExpressionExpectedAtTheInputOfThe{Box,Jump,Output,Return,Selector,SourceConnectionMark}`（`[CO]Strings.cs:60-72`） | FBD 只有 `const.litText`（时长/字面量） | 新增内嵌单行 ST 编辑 + 补全；对应 `[CE]CFCSynEdTextCell.cs:13,91-96,271-310`（"SynEd"=Syntax Editor，把真 `ISingleLineIECTextEditor` 嵌进图元） |
| 2 | **命名网（connection mark）跨页连接** | Source = 1 入 0 出、Sink = 0 入 1 出，按名解析（`[CO]CFCSourceConnectionMark.cs:18-24`、`CFCSinkConnectionMark.cs:18-24,94-104,258-280`）；重名/无源报错 `MultipleSourceConnectionMarksExisting` / `SourceConnectionMarkNotExisting` | 无（var/out 节点直接读写变量） | 图元 2 个 + 名字解析 + 输入助手候选项（`[CO]ConnectionMarksInputAssistantCategory.cs:21-58`）；观感是**虚线七边形**（`[CE]CFCSourceConnectionMarkCell.cs:82-99`） |
| 3 | **页是一等元素** | `CFCPage` 本身进 `Items`，Name/Description 是它的 `CFCText[0/1]` + `MarginWidth`（`[CO]CFCPage.cs:14-94`）；元素带 `OwningPageId`、`PageArea`（`[CO]AbstractCFCElement.cs:15-19,126-177`）；两套工厂（自由画布 vs `PageOrientedCFCImplementationObject`） | 无页概念（LD 有 networks 列表，FBD/SFC 各一张图） | 文档结构要变成 `页[] { 元素, 连接 }`；`EditWorkingSheetDialog`（自动/显式幅面 + 越界检查）、`EditPageSizeDialog`、页序命令 |
| 4 | **连线是独立存储的路径** | `[CO]CFCConnection.cs:14-22` 只存 `SourcePinId/DestPinId`；**路径在另一张表** `[CO]CFCRoutingPathTable.cs:16-19`（`ICFCRoutingConnection → CFCPointList`），且**只在有控制点时才持久**（`:33-48`） | FBD 连线按引脚存、几何现算 | 存档模型要分"逻辑连接 / 视觉路径"两层；`Clear controlpoints` 语义 = 删全部路径重算 |
| 5 | **绕径路由引擎** | `[CE]RoutingTable.cs`（Lee/波前 BFS：`StartBroadcast:1004`、`PerformBroadcast:1012`，4 邻域单位代价，`short` 距离，**上限 500 步** `:1023-1025`，带墙钟预算；`Acknowledge:1105` 回溯，中点播种 `:528`）+ `[CE]SparsePointArray.cs`（65536×65536 虚拟网格，键 `(x<<16)|y`，`:12-36`）+ 障碍来自 `ConnectionRoutingVisitor.cs:41-70`（每个图元/pin/文本格 `AbsoluteBounds → PixelToGrid → AddObstacle`）+ 控制点/关节/碰撞（`:963-998`、`GetCollisionConnectionIds`）| 直线折线 `FbdEdgeItem : QGraphicsPathItem` | **最大净新增**（≈3.5–4k 行当量）。可先做"直连折线 + 手动控制点"，Lee 绕行留后 |
| 6 | **允许反馈环（=一拍延迟）** | `[CE]GfxEdAdapter.cs:1242-1330`（`MakeNetwork`/`OrderNetwork`）、`:1485-1540`（`FindFeedbacks`/`HasFeedback`）；`[CO]AbstractCFCImplementationObject.cs:263-280`（`GetExecutionOrder`）；命令三件套 `SetExecutionOrder` / `OrderByTopology` / `OrderByDataFlow`（`[CE]Strings.cs`） | `FbdCompiler.cpp:380-382` **遇环直接失败**："存在反馈环（FBD 不允许组合环，请改用 SFC/ST）" | 语义正相反 → 这是 CFC 的立身之本，**必须实现**，且实现方式与 FBD 的 DAG 假设不兼容（见 §6 裁决点 D3） |
| 7 | **引脚修饰在 pin 上，且只有四种** | `[CO]AbstractCFCPin.cs:11-33`：`Negated` / `SetReset` / `SetResetRef`（值 3 = `REF=`，映射 `:132-163`）/ `PretendsToBeConnected`；无 P/F 边沿修饰 | `FbdEdge::mod` ∈ N/S/R/P/F，挂在**边**上 | CFC 不做边沿修饰（用 `R_TRIG`/`F_TRIG` 元件表达）；我方要新增 `REF=`（`RefAssignNeedsLValue`/`RefAssignNotSupported`，`[CO]Strings.cs:96-98`）——IR/StLink 侧是否支持取引用赋值**待验** |

另外三点值得记：

- **短路算子被禁**：`AND_THEN`/`OR_ELSE` 报 `ShortCircuitingOperatorNotSupported`（`[CO]CFCBoxElement.cs:1898-1905`、`Common.cs:171-182`）——因为 CFC 是"数据流求值"，短路会破坏网标语义。我方 CFC 要照抄这条禁令。
- **Selector / Composer 是一对"复合数据类型"元件，不是 MUX**（这条是落码时按代码事实纠正的，与画布清点报告的推测相反）：
  选择器**不发语句**（`[CO]CFCSelectorElement.cs:66-68` 的 `Statements` 恒为 null），只在被使用处内联
  `<源表达式>.<输出脚标签>`（`:283-300`）—— 它是"把一个结构体拆成若干成员读"；入边恒 1（`Min/MaxInputPinCount` 都是 1）、
  入边取反被禁（`CannotNegateTheInputOfASelector`）。构造器是它的正反：声明一个隐藏变量 `<imp> : <类型名>;`，
  再对**每个已接线的输入**发 `<imp>.<输入脚标签> := 值;`（`[CO]CFCComposerElement.cs:86-112`），未接线的成员不写（留类型缺省值），
  输出脚取反被禁。两者的枚举限制对侧靠 `{assert(NOT isenumtype(Name), …)}` 拦。
- **未接线的输出脚自动造隐式变量**：`[CO]Common.cs:154-169 GetImplicitVariable` → `<POU 或 action>__ImpVar__<pinId>`（3.5.3 前是单下划线 + `{implicit on/off}`），
  声明时带 `{attribute 'hide'}`、类型不可解析则 `__LAZY`（`[CO]CFCLanguageModelBuilder.cs:223-257,365-400`）。
  我方对应有半件现成的：`FbdCompiler.cpp:154-158 outTemp` 的 `$f_<pou>_<node>_q<n>` 命名 + `:471-476 DeclareState` 对外登记。
  **缺的是 `attribute 'hide'`**：我方 StParser 认 pragma/`attribute 'retain'`（`stengine/src/StParser.cpp:857,945,986`）但**全仓无 `hide` 语义**（grep 零命中）→ 要新增"隐藏变量"通道（不进变量表/输入助手/交叉引用/OPC UA 可见表）。

---

## 2. CODESYS CFC 的实现底账（清点）

| 层 | 文件数 | 行数 | 头部文件 |
|---|---|---|---|
| 对象模型 `CFCObject.plugin.dll` | 67 | 13 357 | `CFCBoxElement.cs` 2714、`AbstractCFCImplementationObject.cs` 790、`CFCRoutingPathTable.cs` 596、`CFCLanguageModelBuilder.cs` 505、`CFCComposerElement.cs` 425、`CFCItemComparer.cs` 418 |
| 编辑层 `CFCEditor.plugin.dll` | 257 | 44 844 | `GfxEdAdapter.cs` **9896**、`CFCEditor.cs` 2150、`Common.cs` 1899、`RoutingTable.cs` 1554、`PageSelectionAdapter.cs` 1407、`CFCEmbeddedDiffViewer.cs` 1105、`MoveConnectionLineAction.cs` 1069、`WatchBox.cs` 900、`CFCDiff.cs` 860 |

结构要点（可当作我方模块划分的镜子）：

- **画布框架与 LD/FBD 同源**：`[CE]CFCCell : GfxCell`、`[CE]CFCGfxEdControl : GfxEdControl`，三层落笔（Below/Cell/Above）是框架给的（`refs/codesys-nwl/InoControls/GfxCell.cs:1098,1107,1116`），CFC 只 override；
  **连线不是 cell**，画在 `Control.PaintOverlay`（`[CE]GfxEdAdapter.cs:2999,3214`）——与 NWL 完全一致。`GfxEdAdapter` 干的是把 `ICFCImplementationObject` 适配成 `_cells: Dictionary<long,IGfxCell>`（`:2621,3620,3648`）。
  → 我方 `FbdScene`/`FbdBaseItem` 体系即其等价物，`EditorWindow.h:627-628` 注释里"每个图形页统一取整图再分页"的口径也能直接扩给 CFC。
- **命令使能走执行器**：`UIAdaptionLayer` 是"两个适配器（元素编辑 vs 页编辑）二选一"的路由器，约 40 个 `ICommandExecutor`；`CFCEditor` 声明 ~19 个接口。
  → 我方对应做法是 `EditorWindow` 的 `active*Editor` if 链（`:11274-11452`），CFC 加入即再多一路。
- **文档即 `Items` 扁平表**：页、元素、连接、pin、文本全在一棵 `CFCItemList` 里，靠 `OwningList.Owner` 上溯；`Find(id)` 索引由 `AddRemoveIdsVisitor` 维护，id 是 **long 顺序号（种子 2147483646 递减兜底），不是 GUID**；Guid 只用于类型标记与元素分组。
- **存档是二进制归档 + 属性驱动**，不是 XML：每个成员带 `[DefaultSerialization("Tag")] [StorageVersion] [StorageDefaultValue]`；等值判断的实现是"把自己写进内存流逐字节比较"（`[CO]AbstractCFCImplementationObject.cs:235-249`）。
  → 我方沿用 JSON（`.ldproj` `format:4`，`ProjectDoc.cpp:823-900`）即可，但**要照抄一条经验**：连接（逻辑）与路径（视觉）分离存、无控制点的路径不落盘，否则工程文件会被路由细节污染。
- **可用作 POU / Method / Action / Transition / PropertyAccessor 五种宿主体**（`[CE]CFC*EditorFactory` + `PageOriented` 双胞胎），且**同一套 CFC 还兼任 SFC 动作/转换条件的渲染器**（`[CE]AbstractCFCActionEditorFactory.cs:27-33`）。
  → 我方 SFC 的动作体现在是文本编辑（`SfcModel.hpp:53-58` 引用/内联），若将来要图形化，CFC 引擎可复用；本轮不做，记为外溢红利。
- **参数体系（Parameters / PreparedParameters）** 是 CFC 独有：`[CO]CFCParameter.cs:14-38,102-112` + 合成隐藏方法 `__InitializeParameters_<POU>`（`[CO]CFCParameterInitializationMethodObject.cs:18-45`）+ 编辑器侧对话框与在线绑定（`[CE]CFCParameterPresenter.cs:25-500`）。
  → 与运动控制/工艺参数场景相关，与"把 CFC 画出来跑起来"无关，**建议整体延后**。

---

## 3. 我方现状 → CFC 需求 映射（复用面）

| CFC 需要的能力 | 我方现成度 | 复用/新增判定 |
|---|---|---|
| 图元制画布（QGraphicsScene/QGraphicsItem）、缩放、选择、橡皮筋、撤销栈 | `editor/FbdEditor.h:71,158,252,294,332,370,399`（FbdBaseItem/FbdBlockItem/FbdVarItem/FbdConstItem/FbdOutItem/FbdEdgeItem/FbdScene） | **复用**：fork 外壳，替换图元集合 |
| 引脚渲染、引脚修饰徽标、隐藏未用引脚 | `FbdBlockItem` + `FbdNode::hideUnused`（`FbdModel.hpp:88-91`）、`DrawEdgeModifier`（`FbdEditor.cpp:2230`） | **复用** |
| 功能块目录（内建 22 + 任意 POU 块 + IN_OUT 双侧引脚） | `FbdBlockLibrary`（`FbdModel.cpp:19-51`）、`FbdPinsFromIface`（`:62-81`）、`FbdNode::extraInputs/hasEn`（`FbdModel.hpp:109,114`） | **复用**：CFC 的 Box 与 FBD 的 block 语义几乎同集 |
| 实型传播/类型分流 | `FbdComputeRealness`/`FbdSourceIsReal`（`FbdModel.hpp:150-164`） | 走文本路线后**由编译器承担**，可省（但在线着色的类型显示要） |
| 图 → 语句流编译 | `SfcCompiler.cpp:780-800 CompileSt`（PROGRAM 包装 + decls/types/catalog 传参）、`:812-835 CompileIl` | **直接照搬形态**，位置映射换成"行号→元素 id" |
| 跨扫描持久槽 / 状态量对外可见 | `FbdCompiler.cpp:463-476`（`_prevms`/`_dtms`/`_dtinit`）+ `DeclareState` → `stateVars` → `RuntimeEngine.cpp:1642,1726,2558` | **复用**：隐式网变量登记走同一条路 |
| 断点/单步/监视值 | LD 元素级断点 + F10/F11 单步已落；FBD `nodeSpans`（`FbdCompiler.hpp:42-58`） | **复用**（CFC 需要给语句行做 span 映射） |
| 在线值芯片 / 强制与准备值 | `FbdEditor::SetLiveValues`（`FbdEditor.h:722`）、`EditorWindow.cpp:5397-5402,11079-11081`、写入钩子 `:3834` | **复用**；**连线着色为新增** |
| 打印分页 / PDF | `editor/PrintPaginate.*` + `EditorWindow::PaintGraphPages`（10-13 收口） | **复用**，补跨页网标续接标记 |
| 元素级 diff / 项目比较 | `LdDiff.*`、`SfcDiff.*`、`DiffCore/DiffJson/DiffView`、`ProjectDiff.cpp` | **复用**骨架；CFC 要加"仅顺序变化"这一软差异（`[CO]CFCItemComparer.cs:58,406-417`） |
| 反向引用/交叉引用 | `CrossRefIndex.cpp:180-270` | **需扩展**（CFC 的引用点在 Text/Parameter 的 item id 上，见 `[CO]CFCRefactoringSupport.cs:60-193`） |
| 语言枚举与工程存档 | `ProjectDoc.hpp:27 enum PouLanguage{Ld,St,Il,Fbd,Sfc,Ir}`、`:1469-1492` 名串互转、`:823-900` PouToJson/LoadPou | **需改**：新增 `Cfc` + `PouDoc::cfc` 字段 + JSON 分支 |
| 编辑器工厂 | `EditorWindow.cpp:3794 createPouPage`（if/else 链，Fbd 在 `:3813-3852`） | **需改**：加一路 `CfcEditor` |
| 编译分发 | `RuntimeEngine.cpp:1671-1782 compileBody` | **需改**：加一路 `CompileCfc` |
| 工具箱 | `ToolboxWidget.cpp:149-172 kFbdBlocks` + `:716-732` 分类树 + RoleId `"fbd:<type>"` | **需扩**：新增 CFC 元素分类（`"cfc:element"` 一类） |
| PLCopen 导出 | `PlcOpenXml.cpp:337,444-506` | **无标准**：只能降级成 FBD 或不出（裁决点 D5） |
| 回归门 | `test/CMakeLists.txt:130,159,509-526`（`ctest -L unit`）+ `--selftest`（`main.cpp:13840`） | **需加**：`cfc_test` + selftest 档 |

**反向发现（本文的额外价值，建议顺手修）**：CFC 这轮比对暴露 FBD 两处**结构性**欠缺，与 CFC 无关但同源——
① FBD 的连线把"逻辑"和"几何"混在一处（`FbdEdge` 只有引脚对），改自动整理/控制点时无处落路径；
② FBD 的引脚修饰挂边、CFC 挂脚，两套语义并存会让"复制粘贴跨语言"和"修饰迁移"更难对齐。是否统一，列为裁决点 D4。

---

## 4. 可行性判断与技术方案

### 4.1 代码生成：文本路线（推荐）

```
CfcGraph(页/元素/连接/文本/网标)
  → 文档序规范化（拓扑维持 + 反馈识别 + 用户执行次序）
  → 逐元素出语句：
      Box(算子/FB 调用)     : <隐式变量或目标> := <表达式或 CALL(...)>;
      InputElement/marker  : 只贡献表达式文本（不产语句）
      OutputElement        : <名> := <输入表达式>;          （有执行次序）
      Source/SinkMark      : 名字→表达式替换（跨页解析）
      Jump/Label/Return    : IF c THEN JMP lbl; / lbl: / RETURN;
      Selector/Composer    : MUX / 结构体构造（隐式临时量）
  → 声明片段：VAR {attribute 'hide'} … __ImpVar__<pinId> : <推导或占位类型>; END_VAR
  → StEngine.Compile(PROGRAM 包装)  → IrOp[] → irvm / irnative
```

理由：与 `[CO]AbstractCFCImplementationObject` 完全同构（我方 `SfcCompiler` 已跑通该形态）；引脚表达式免费获得类型检查、POU 调用、成员/下标链；错误定位用行号表。

代价：需要**"隐藏变量"通道**（我方现无 `attribute 'hide'` 语义）与一次"生成文本的可读性"设计（影响 `{error}` 定位与人肉排错；建议保留注释行 `// =元素 n7 输出=`）。

### 4.2 备选：直出 IR（不推荐）

沿用 `FbdCompiler` 形态可以少一个文本往返，但三件事当场卡住：引脚表达式要自带表达式解析器；反馈环要在 IR 里造"上拍值"读取与暂存表；`REF=`/结构构造器/enum 断言都得重造。**结论：只在"完全不想要内嵌表达式编辑"的最小档里才考虑。**

### 4.3 风险登记（按危害排序）

| # | 风险 | 证据 | 缓解 |
|---|---|---|---|
| R1 | 许可未激活：装了 ≠ 能用。`CFCEditor.plugin.dll` 在，但 CFC 是 CODESYS 授权语言项，实机能否新建 CFC POU **未验证** | `…PlugIns/89d073a8-…/3.5.11.10/CFCEditor.plugin.dll`（2024-08-24） | P0 第一件事：实机 InoProShop 开一个 CFC POU 截图；拿不到参考图就退回"按 IEC 61131-3 第 3 版 CFC 附录 + 反编译实现"口径（本项目惯例是**实机优先于推定**） |
| R2 | 一拍延迟依赖"槽位跨扫描驻留 + 不被清零"。FBD 现在只在同扫描内用 `$f_` 临时量，`NormBool` 每拍显式置 0（`FbdCompiler.cpp:478-486`）说明复用槽是常态，但**没人依赖过"读上一拍值"** | 同上 + `:463-476` | P2 立一条专门单测：两元素互反馈，断言第 2 拍读到第 1 拍值（irvm 与 irnative 双跑） |
| R3 | 走 ST 文本路线会**继承 ST 引擎的已知缺口**：FUNCTION/FB 体里取不到用户 STRING 函数返回值（库里当初内联 MID 绕过） | 记忆 `project-string-fn-return-gap` | CFC 体是"PROGRAM 包装"，属**可以**取到返回值的那一侧（与 SFC 动作体同形）；仍要在 P2 补一条 STRING 返回值的 CFC 探针确认 |
| R4 | 语言接线的静默默认：`PouLangFromName` 解析失败落 `"st"`（`ProjectDoc.cpp:1469-1492`），`createPouPage` 是 if/else 链——漏一处不报错，只是行为不对 | 250 处 `PouLanguage::`，`EditorWindow.cpp` 83 处 | P1 先做"接线收口"：加集中式表驱动或至少 `-Wswitch` 化；开工前后各跑一次 `git status`（并行会话正在改这个文件） |
| R5 | 路由引擎是最贵且最容易被做歪的一块：障碍粒度（图元/pin/文本格三类）、500 步上限、关节点合并、碰撞提示、"只移动不平移"的锁定连线 | `[CE]RoutingTable.cs:1004-1086,1105,1321`；`SparsePointArray.cs:12-36`；`MoveConnectionLineAction.cs:15-27,651,726,828` ⚑ | 分两步：先"直交折线 + 用户控制点"（能画得像），再"波前绕行"（像 CODESYS）；路径只在有控制点时落盘（`[CO]CFCRoutingPathTable.cs:33-48`） |
| R6 | 无交换标准：PLCopen XML 不含 CFC；工程一旦用 CFC，导出/迁移与第三方工具都受限 | `PlcOpenXml.cpp` 语言表；对侧亦无 CFC↔FBD 转换器（grep `Convert/Import/Export` 零业务命中） | 自有 JSON 为唯一真源；导出降级为 FBD（丢页/网标/路由，需在 UI 里显式告知） |
| R7 | 反馈"允许环"与 FBD"拒绝环"是**两套语义**，共享编译器和共享画布外壳容易互相污染 | 对比 `FbdCompiler.cpp:380-382` 与 `[CE]GfxEdAdapter.cs:1242-1330` | 独立模块（`CfcModel/CfcCompiler/CfcEditor`），只共享**库**（块目录、引脚表、修饰表），不共享编译入口 |

**§4.3 复核（10-14 18:40，别照着过期风险再跑一遍取证）**：
- **R1 已消**：实机 InoProShop 能建、能开 CFC POU，参考图已入库（`artifacts/shots/codesys-cfc-reference-2026-10-14.png`，见 §9.6）；许可**不需要**license 文件也能用（§9.4 静态查不到许可项，实机证了"装了就能用"）。
- **R2 已消**：`cfc_test::TestFeedbackOneScanDelay`（互反馈第 2 拍读到第 1 拍值）+ `TestTrueCycleIsAllowed`（环被允许且恰好一条反馈边被标）两条判据都在，irvm 实跑。不需要任何延迟原语——一拍延迟由 IR 槽位跨扫描驻留白拿。
- **R3 仍开放**：CFC 体是 PROGRAM 包装侧（理论上取得到 STRING 返回值），但**没有 CFC 探针**。要加就加在 `TestTypingAndStrictness` 旁边，别只在 FBD 侧加过就当它成立。
- **R4 部分消**：`-Wswitch` 化没做，但 P1/P3 的接线点（`PouToJson`/`LoadPou`/`CopyAccessorBody`/`createPouPage`/两处回写/F7）都补齐且由 `cfc_canvas_test` 断"画布摆图 → 往返 → 编译 → 实跑"。仍缺的两处已知站点：剪贴板/撤销转发链没 `activeCfcEditor`（CFC 页上 Ctrl+C/V 是空操作）、`syncMemberTab` 无 Cfc 分支（成员体不能画 CFC）。
- **R5 未开工**：波前绕径与控制点仍是直交折线；路由是 C 档最贵的一块，别当成已完成。

---

## 5. 范围档位（请选档）

按"能不能对外说支持 CFC"切三档。行数为**新增 C++ 当量估算**（按 FBD 7.4k / SFC 9.1k 的同类换算，非承诺值）。

| 档 | 内容 | 元素族 | 语义 | 画布 | 在线 | 周边 | 估算 |
|---|---|---|---|---|---|---|---|
| **A 最小可用** | 单页；Box / InputElement / OutputElement / Comment / Source·Sink 网标；引脚文本=表达式；拓扑序 + **允许反馈**；直交折线连线（无绕行）；JSON 存档；编译走文本路线 | 6 | 含环 | 手动布局 | 值芯片（沿用 FBD） | 无 diff/无打印专属 | **≈5–6k 行** |
| **B 对标中层**（推荐） | A + 多页（页名/说明/幅面/页序/越界检查）+ 跳/返回/标签 + 执行次序三命令 + **波前绕径 + 控制点 + 关节 + 碰撞提示 + 线段拖动** + 内嵌单行 ST 编辑器（带输入助手）+ EN/ENO 与 `REF=` + Selector/Composer + 连线按流量着色 + 打印逐页/跨页续接 + 元素级 diff | 12 | 完整 | 接近 CODESYS | 连线值 + 强制 | diff/打印 | A **+8–10k 行**（累计 13–16k） |
| **C 全量对齐** | B + 参数体系（Parameters/PreparedParameters + 隐藏初始化方法）+ 交叉引用与重构四操作（加/删/改名/重排变量）+ 分组/叠放序/自动连线 + 连线颜色映射 + 影子图元与双向合并 diff + 语言模型查看器 | 12 + | 完整 | 完整 | 完整 | 完整 | B **+6–8k 行**（累计 19–24k） |

**裁定（10-14）：取 C 档全量对齐，累计 ≈19–24k 行新增当量。** 交付仍按 A→B→C 三段推进——
不是因为范围要缩小，而是**每段都要有可判据的收口**（出图比对 + 单测 + selftest 档），一次铺 24k 行没有中间判据会重演"整轮飘"的老问题。
档位含义变为"包含关系"：C ⊃ B ⊃ A，§7 的 P3/P4/P5/P6 分别把 A/B 的判据收口，P7–P9 收 C。
C 档里唯一带需求判断的是**参数体系（Parameters/PreparedParameters + 隐藏初始化方法）**——它服务的是工艺参数/配方场景，
纯语法对齐则需要它；若实机取证（P0）显示该面板与运动控制库耦合更深，可在 D6' 处再砍。

---

## 6. 裁决点（逐项待拍板）

C 档下每项都给出"选了会怎样"，方便一次议完。**裁定列留空，请逐条填。**

| # | 议题 | 选项与后果 | 我的倾向 | 裁定 |
|---|---|---|---|---|
| **D1** | 档位 | A=能跑不像；B=像但无参数/重构；C=全量对齐（≈19–24k 行）。成本主要落在 P5 路由（3.5–4k）与 P7 参数体系（2.5–3k） | 已定 **C**，交付分 A→B→C 三段收口 | ✅ C |
| **D2** | 代码生成路线 | **文本路线**：与 `[CO]AbstractCFCImplementationObject` 同构、SFC 已跑通（`SfcCompiler.cpp:780-800`）、引脚表达式与类型检查全部交给 StEngine；代价=要建"隐藏变量"通道。**直出 IR**：省一个文本往返，但要自带表达式解析器 + 在 IR 层造"上拍值"表 + 重造 `REF=`/结构构造/enum 断言 | **文本路线** | ⬜ |
| **D3** | 反馈环口径 | **只 CFC 允许环**：FBD 的拒绝是既有 selftest 判据（`FbdCompiler.cpp:380-382`），放开会让三语言比对文档一起飘。**顺带放开 FBD**：语义更统一，但要重做 FBD 的环检测判据并可能改既有工程行为 | **只 CFC 允许**，两套语义各归各模块 | ⬜ |
| **D4** | 修饰挂载点 | **按 CODESYS 挂引脚**（`[CO]AbstractCFCPin.cs:11-33`：Negated/SetReset/SetResetRef/PretendsToBeConnected）：与对侧一致，但 CFC 与 FBD 两套修饰模型并存。**沿用 FBD 的挂边**（`FbdEdge::mod` N/S/R/P/F）：少一层概念，代价是 CFC 里出现对侧没有的 P/F 边沿修饰 | **挂引脚**（C 档=全量对齐）；FBD 是否随后统一另立议题 | ⬜ |
| **D5** | PLCopen 交换 | **不出**：诚实但功能缺口。**降级导出 FBD**：能进 PLCopen 通道，但丢页/网标/路由/表达式文本位置，须在导出时显式告警。**自造 CFC 交换格式**：无第三方认，投入产出比最低 | **降级导出 + 丢失项告警** | ⬜ |
| **D6** | 编辑器形态 | **新建 `CfcModel/CfcCompiler/CfcEditor` 独立模块，只共享库**（块目录/引脚表/修饰表）：互不污染，代价=与 FBD 有 ~1k 行同形外壳。**把 FbdEditor 泛化成"图元引擎 + 语言配置"**：少重复，但要动 3 696 行热文件 + 并行会话正在写 `EditorWindow.*`，回归面大 | **新建独立模块**；泛化留作 C 档之后的独立重构议题 | ⬜ |
| **D7** | 隐式变量可见性 | **新建 `attribute 'hide'` 通道**：隐式网变量不进变量表/输入助手/交叉引用/OPC UA·Modbus 可见表（对侧口径 `[CO]CFCLanguageModelBuilder.cs:251,357,394`），与本项目"自动声明默认关"的立场一致。**让它们正常可见**：调试时能在变量表看到中间值，但用户表会被 `…__ImpVar__37` 淹没 | **建 hide 通道**，同时在**在线监视**里允许"显示隐式变量"开关（调试用，默认关） | ⬜ |
| **D8**（C 档新增） | 参数体系范围 | 参数需要：合成隐藏方法 `__InitializeParameters_<POU>`（`[CO]CFCParameterInitializationMethodObject.cs:18-45`）+ 参数对话框与在线绑定（`[CE]CFCParameterPresenter.cs:25-500`）+ 单位/上下限/描述/类别（`CFCParameter.cs:102-112`）。**全做**=对侧等价；**只做值+初值**=面板像但无约束校验；**不做**=C 档名不副实 | **全做**，但排在 P8（路由与多页之后），因为它是纯周边、不阻塞语义 | ⬜ |
| **D9**（C 档新增） | 交叉引用与重构四操作 | 对侧支持加/删/改名/重排变量并同步画布（`[CO]Refactoring*Visitor.cs` 四个 + `CFCRefactoringSupport.cs:60-193`，引用定位用 Text/Parameter 的 item id）。**做**=工程级改名能穿到 CFC 画布；**不做**=CFC 一旦进工程，全局重命名会留下悬空名 | **做**，排 P9；改名必须走 `CanChangeText` 校验（对侧 `AbstractRefactoringVisitor.cs:10-60` 的防误伤口径照抄） | ⬜ |

---

## 7. 分期实施（C 档 · 九期）

| 期 | 产出 | 判据 | 备注 |
|---|---|---|---|
| **P0** | 实机取证：InoProShop 建 CFC POU，按既有口径程序化量参考图（DPR≈1.5、`--shot` + 放大裁切自查） | 参考图入库 + 差异清单 | R1；拿不到就改口径，别先写代码 |
| **P1** | 语言接线收口：`PouLanguage::Cfc` + `PouDoc::cfc` + JSON 分支 + `createPouPage` + `compileBody` + 图标/工具箱分类 | `ctest -L unit` 全绿 + 一条"存/取/重开"往返用例 | 并行会话热区，动手前查 mtime |
| **P2** | `CfcModel` + `CfcCompiler`（文本路线）：拓扑序、反馈标记、隐式变量、`{attribute 'hide'}` 通道 | `test/unit/cfc_test.cpp`：反馈两拍值、网标跨页、表达式引脚、`--selftest` 探针（irvm + irnative 双跑） | R2/R3/R7 在这期了结 |
| **P3** | `CfcEditor` 画布（档 A 元素族 + 手动折线）+ 内嵌文本编辑 | `--shot` 出图与实机比对 + 仿 `ld_canvas_test` 的无窗口命中单测 | 复用 FbdScene 骨架；**A 段在此收口** |
| **P4** | 多页 + 网标跨页 + Jump/Return/Label + 执行次序三命令（`SetExecutionOrder`/`OrderByTopology`/`OrderByDataFlow`） | 页序/越界/重名/无源报错用例 | B 段上半 |
| **P5** | 绕径路由 + 控制点 + 关节合并 + 碰撞提示 + 线段拖动 + 锁定平移 | 路由单测（障碍栅格、500 步上限、关节、路径只在有控制点时落盘） | **B 段成本大头**（≈3.5–4k） |
| **P6** | 在线：连线流量着色 + 强制/准备值 + 断点元素级映射 + 逐页打印与跨页网标续接 + 元素级 diff（含"仅顺序变化"软差异） | `--selftest` 新增档（沿用 FBD 5b/5g/5h 编号法） | **B 段在此收口** |
| **P7** | 参数体系：`CFCParameter` 等价模型 + 参数对话框（列排序/类别/单位/上下限/描述）+ `PreparedParameters` 与在线绑定 + 合成 `__InitializeParameters_<POU>` | `cfc_test` 参数初值生效与在线改写用例；工程往返保真 | D8；纯周边，不阻塞语义 |
| **P8** | 交叉引用与重构四操作（加/删/改名/重排变量，含 `CanChangeText` 防误伤）+ 分组/叠放序/自动连线 + 连线颜色映射 | `CrossRefIndex` 用例 + 全局改名穿透 CFC 画布的 selftest | D9 |
| **P9** | 双向合并 diff 与影子图元 + 语言模型查看器（`ViewLanguageModelCommand` 等价物：看生成的 ST）+ SFC 动作/转换条件改用 CFC 渲染（外溢红利，可选） | `CFCEmbeddedDiffViewer` 等价物判据；生成文本可读性人工评审 | **C 段收口**；P9 末项单列，别和合并 diff 混一期 |

---

## 8. 附：取证与复现

```bash
# 反编译（本轮已执行，产物在 .workbuddy/refs/codesys-cfc/，未纳入 git）
cd D:/Src/PLC/LadderApp/.workbuddy && dotnet tool restore
dotnet tool run ilspycmd -p --nested-directories -o refs/codesys-cfc/cfc-editor \
  "C:/Inovance Control/InoProShop/CODESYS/PlugIns/89d073a8-8201-4162-bf4c-7f5fd57eaeac/3.5.11.10/CFCEditor.plugin.dll"
dotnet tool run ilspycmd -p --nested-directories -o refs/codesys-cfc/cfc-object \
  "C:/Inovance Control/InoProShop/CODESYS/PlugIns/acc807af-a410-4644-b6d1-3b800224bcc9/3.5.11.0/CFCObject.plugin.dll"
```

- 还有第三个相关件未反编译：`ApplicationComposerCFCGenerator.plugin.dll`（100 KB）——**Application Composer（HMI）侧的 CFC 生成器**，与 PLC 语言无关，本轮判定为超范围。若后续要看"能否由 CFC 生成 HMI 逻辑"再取。
- 关键词清点（本文口径依据）：对侧 58 201 行里 `Delay/Cycle/Equation/Algebra` **零命中**，`ExecutionOrder` 命中 49 处、`Implicit` 26 处、`Continuous` 4 处——"连续语义"不是延迟原语，是排序 + 持久变量，这条是 §0 判断 1 的量化支撑。

---

## 9. 实施状态（10-14 当日，P1+P2 已落）

裁决口径按推荐全数采纳：**D2 文本路线 / D3 只 CFC 允许环 / D4 修饰挂引脚 / D5 降级导出（尚未做）/ D6 独立模块 / D7 hide 通道**。

| 期 | 落点 | 判据 |
|---|---|---|
| P1 | `common/include/ladderapp/common/ProjectDoc.hpp:27` 增 `Cfc`；`PouDoc::cfc`/`PouMemberDoc::cfc`/`PropertyAccessor::cfc` **一律追加在结构尾**（前面有位置式初始化列表，插中间会静默错位）；`PouLangName/FromName` + `PouToJson`/`LoadPou` 分支；`runtime/RuntimeEngine.cpp:1743` 起 `compileBody` 的 Cfc 路（可见表/带类型表与 FBD、SFC 同源）；`editor/ProjectExplorer.cpp:351` 图标暂借 `pou_fbd`；`editor/PouDialogs.cpp` 两处语言下拉加"CFC — 连续功能图"（不加这格，CFC POU 根本建不出来） | 全量 Debug 构建零错误；`ctest -L unit` **35/35** |
| P2 | `ieccore/include/ladderapp/iec/CfcModel.hpp` + `src/CfcModel.cpp`（元件/引脚/文本项/连接/路径/页 + 下标约定唯一出口 + 网络分组 + 反馈标记 + 拓扑整理 + 网标解析 + JSON）；`CfcCompiler.hpp/.cpp`（图 → ST 文本 → StEngine，行号→元件映射、隐式变量登记、元件 ops 区间） | `test/unit/cfc_test.cpp` 十组用例：文本槽不变式、JSON 往返（含"无控制点的路径不落盘"）、数据流实跑、**反馈一拍延迟实跑**、真环只标一条边、网标别名（含大小写与两种重名报错）、拓扑整理、类型与严格模式、转换盒、未支持种类点名 |
| P3 | `editor/CfcEditor.{h,cpp}`：`CfcElementItem`/`CfcWireItem`/`CfcScene`/`CfcEditor` 四件套（QGraphicsView 图元制，**模型是唯一真相**）；插入七类元件（盒/输入/输出/源标号/汇标号/注释/页）、拖桩连线（一线一入脚，重接即改接）、双击就地编辑文本槽、取反泡、删元件连带删线、快照式撤销/重做、在线态只读闸、右键"按拓扑整理"、整幅渲染给打印；接线 `EditorWindow.cpp` 的 `createPouPage` Cfc 分支 + 三处回写 + F7 编译分支 + `PouDialogs` 语言下拉加"CFC — 连续功能图" | `test/unit/cfc_canvas_test.cpp` 五组：画布摆图 → 存档往返 → 编译 → **irvm 实跑取值**、取反泡落到生成文本、反馈线被标出、删元件带走连线、编辑器插入/撤销/重做/渲染 + 在线锁 |

画布这轮量到的两条口径（都是"编译器与画布必须共用一份算法"的老教训）：

- **加脚只能走场景的 `AddPin`**。`CfcElement::AppendInput` 只搬文本槽、不认全局发号器，
  直接调它会得到 `id = -1` 的引脚；连接按引脚 id 存（对侧同形，`[CO]CFCConnection.cs:14-22`），
  于是那条线在图上根本指不到。判据第一次跑就把它抓出来了。
- **取反泡是每个产出端都要认的**，不是盒专属。第一版只在 `Box` 分支包 `NOT()`，
  输入元件/汇标号自己输出脚上的取反被静默丢掉 → 现在在 `sourceExpr` 的每个出口统一按
  `outputs[i].negated` 包（对侧把修饰挂在 `AbstractCFCPin` 上正是为了这个统一性）。

未做的部分与下一步：**P4**（多页与网标跨页 UI、Jump/Label/Return、Selector/Composer —— 编译期现在对这四类**点名报错**，不静默）、
**P5**（波前绕径路由 + 控制点 + 线段拖动；现在是无绕行的 H-V-H 折线，反向连线走上方避让）、
**P6**（在线：连线流量着色、强制/准备值、元素断点在画布上的落点、逐页打印）、
D5 的 PLCopen 降级导出、P9 的子对象/访问器 CFC 存档（`syncMemberTab` 里未加 Cfc 分支，成员体现在不能用 CFC 画）。
另外 `EditorWindow` 的剪贴板/撤销转发链（`activeFbdEditor` 一族）还没有 `activeCfcEditor` 一站，
所以 CFC 页的 Ctrl+C/V 走菜单时是空操作 —— 与 P6 一起收。


实施中量到的三处**引擎级事实**（比规划时准，已回代码取证并落在代码注释里）：

1. 我方 ST 词法只有 `:=`（`stengine/src/StLexer.cpp:449`），没有 `S=`/`R=`/`REF=` → CFC 的置位/复位按等价形状 `IF <cond> THEN <目标> := TRUE|FALSE; END_IF` 发（与 FBD 置位/复位线圈同口径）；`REF=` 按对侧 3.5.1 之前的行为直接点名。
2. 类型转换不是 `REAL(x)` 构造写法，而是 **`X_TO_Y` 函数族**（`StChecker` 的"不支持的函数"尾句列得很清楚）→ 转换盒发 `INT_TO_REAL(x)`，盒名派生的目标类型只用来定隐式变量。
3. `{attribute '…'}` 在 VAR 段里被 `StParser::ConsumePragmas`（`:866-887`）**静默吞掉**，只认 retain/persistent/constant → hide 通道不需要改解析器：隐式变量声明在编译期包装体里，工程声明表（变量表/输入助手/OPC UA·Modbus 的枚举源）天然看不见它们，"生成的 ST"仍按对侧形状写 `{attribute 'hide'}`。
4. 顺带纠正 §1 的一处推定：**隐式变量的名字用引脚 id 而不是输出下标**。对侧 `GetImplicitVariable(i)` 传的下标只在一个元件内唯一，靠 `{p id}` 的位置体系兜住；我方没有位置 pragma，用全局唯一引脚 id 才能让"文档序变了名字也跟着变"这种事不发生在同一条线上（`CfcImplicitVarName`）。

未做的部分与下一步：D5 的降级导出、P4 后段的页/页序与 Selector·Composer（这两类编译期仍**点名报错**，不静默）、
P5 的波前绕径路由与控制点（现在是无绕行 H-V-H 折线，反向线走上方避让）、P6 的在线着色/强制/逐页打印、
`syncMemberTab` 未加 Cfc 分支（成员体现在不能用 CFC 画）、剪贴板与撤销转发链缺 `activeCfcEditor` 一站
（CFC 页的 Ctrl+C/V 走菜单是空操作）。

---

## 9.1 P4 前段：页内控制流（10-14 下午）

裁决按用户选定执行：**补 stengine 的 `JMP`/`LABEL`**，与 CODESYS 发射形状逐字对齐，不做等价形态替代。

| 落点 | 内容 | 对齐/机制依据 |
|---|---|---|
| `stengine/src/StAst.hpp` | `StStmt::Kind` 增 `Jump`/`Label` + `std::string label` | — |
| `stengine/src/StParser.cpp` | `JMP <标签> ;` 与 `lbl:`（也容忍 `lbl: ;`）。**不把 JMP 收进保留字表**：按"三字母 + 紧跟标识符"的形状判定，免得现有叫 `jmp` 的变量一夜之间变非法（同表对 PROPERTY 的处理是同一取向） | IEC 61131-3 派生语言元素 |
| `stengine/src/StCodegen.{hpp,cpp}` | `EmitLabel` 记 `Here()`；`EmitJump` 先占位发 `kJmp`、体尾统一 `Fixup`。复用 RETURN 已走通的那条回填路：`literal` 就是 0 基目标下标（解释器 `pc = literal - 1` 后自增），`StLink` 内联时随体内 JMP 一起平移 | `irvm/src/IrInterpreter.cpp:2014` 与 `StCodegen.cpp` 的 RETURN/`continueFixups_` 同形 |
| `ieccore/src/CfcCompiler.cpp` | 跳转发 `IF c THEN JMP lbl; END_IF`（取反泡换成 `NOT()`）、标签发 `lbl:`、返回发 `IF c THEN RETURN; END_IF`；`Selector`/`Composer` 仍点名未实现 | `[CO]CFCJumpElement.cs:62-89`、`[CO]CFCLabelElement.cs:60` |
| `test/unit/cfc_test.cpp` | 新增 `TestControlFlowElements`：正向跳**确实跨过中间那条赋值**（A=0 → R=1；A=1 → R=0，而 Q 两种情况都执行）、RETURN 终止本轮、未解析目标被点名 | — |

这一段抓到两个**模型级**真错，都不是控制流本身，是元件构造露出来的：

1. **没有引脚的元件拿不到"块名/实例名"两个尾槽。** `texts` 原先只由 `AppendInput/AppendOutput`
   顺手补齐，标签/注释/页这类 0 引脚元件一次都不触发 → `setName()` 静默失败。表现是
   "注释写不上字、标签没名字"，而编译只会说"元件没有名字"。修在模型层：
   `CfcElement::EnsureTextSlots()` 公开化，`setName/setInstance` 先补齐再写，`NewElement`
   在发号之前调它。标号的名字同时改到对侧的位置——就写在唯一引脚标签槽 `texts[0]`
   （`[CO]CFCSinkConnectionMark.cs:94-104` 的 `Name = Text.Text`）。
2. **诊断文案不能用折叠后的键。** 第一版只存小写比较键，报错成了 `标签 "skip" 不存在`
   （用户写的是 `SKIP`）。现在 `JmpFixup` 同时存原文与键，回显用原文。

---

## 9.2 P4 后段：选择器与构造器（10-14 晚）

先纠一处**本文早前的错误推定**：清点报告把 Selector 说成"多路选择器（MUX）"，代码事实是
**取成员访问**——它 `Statements` 恒 null，只在被使用处内联 `<源表达式>.<输出脚标签>`
（`[CO]CFCSelectorElement.cs:66-68,283-300`）。Composer 才是结构体拼装：声明 `<imp> : <类型名>;`
后逐个已接线成员发 `<imp>.<输入脚标签> := 值;`（`[CO]CFCComposerElement.cs:66-112`）。
§1 的那一条已按代码事实改写。**这类"报告与代码不符"必须回代码复核**，是老规矩（凡"已落/已有"都要复核）的新案例。

| 落点 | 内容 | 判据 |
|---|---|---|
| `CfcCompiler::sourceExpr` | 新增 Selector（内联成员访问，输出脚取反包 `NOT()`）与 Composer（隐式变量，声明类型 = 元件的类型名）两支 | `TestSelectorAndComposer`：生成文本含 ` : Rec;` / `.a := X` / `.b := Y` / `.b;`，且 **irvm 实跑 `OUT == 42`**（读的是成员 b 不是 a） |
| `CfcCompiler::sourceType` | 成员类型沿"源类型 → `StTypeTable::structs` 查成员"推，推不出交给目的地类型或 ST 自己判 | 同上 |
| 语句阶段 | 构造器按输入脚逐条发成员写；**未接线的成员跳过**（与对侧一致，不是漏发） | 断掉一根输入线后 `.a := X` 不再出现 |
| 校验位置 | 选择器的"入边恒 1 / 入边不能取反 / 没连线 / 成员名缺失"**在语句阶段无条件校验**，不等到被消费才报——对侧 `PragmaStatements` 与消费无关（`[CO]CFCSelectorElement.cs:77-100`） | 孤立一个没连线的选择器也必须红（第一轮就是这条漏了，测试把它抓回来） |
| 枚举 | 对侧靠 `{assert(NOT isenumtype(Name), …)}`；我方没有这条 pragma 通道，改为编译期直接查 `StTypeTable::enums` 点名，拦截点不同、判据等价 | 构造器类型写成枚举 → 点名"不支持枚举类型" |
| `editor/CfcEditor.cpp` | `InsertElement` 的默认引脚数按对侧 arity 给：选择器 1 入 / 构造器 2 入 1 出；输出脚标签就是成员名，输入脚标签也是成员名 | 画布插入后即可连出成员读写 |

其余不变：**多页 UI、P5 绕径路由、P6 在线与逐页打印、D5 导出**仍未做。

---

## 9.3 P4 收尾：多页（10-14 晚）

| 落点 | 内容 | 对齐依据 |
|---|---|---|
| `CfcModel.hpp/.cpp` | 页级判据全套：`CfcPageIds`（文档序）、`CfcPageName/Description`（就是页元件的 `texts[0]/texts[1]`）、`CfcElementsOutsidePage`（越界）、`CfcMovePage`（页序）、`CfcMarkNeighborPage`（网标对端所在页）；元件新增 `marginWidth`（页边宽，JSON 键 `margin`） | `[CO]CFCPage.cs:14-94`；`[CE]EditWorkingSheetDialog.cs:91-194` 的 boundingRectangle 检查；`[CE]CFCSourceConnectionMarkCell.cs:41-52` / `CFCSinkMark…:39-49` 的 GetNeighborCell 跳页 |
| `editor/CfcEditor.*` | 场景侧 `SetCurrentPage/MovePage/SetElementPage/MoveSelectedToPage/pageIds/JumpToMarkNeighbor` + 越界页画红框；`InsertElement` 落在当前页；页的两个文本各有命中带（点说明不会改到页名）；右键"页"子菜单（切页 / 前移后移 / 选中的归入此页）；Ctrl+双击网标跳页，跳不动就用 `QToolTip` 说清原因 | 同上 |

三条口径值得记下来（都是这一轮定的）：

1. **页不产语句，所以调页序不动发射序。** `CfcMovePage` 只 swap 两个页条目，元素相对次序一个不变 ——
   测试就是拿这条当判据（改动前后元素 id 序列必须逐等）。这也是"页序是视图秩序、
   次序语义仍由 items 序决定"的直接结果，别把它做成会改语义的操作。
2. **"当前页"是投影不是改图**：切页不进撤销栈、不动存档字节；只有改归属与改页序才压快照。
   没有页的旧图 `currentPage() == -1`（显示全部页），行为与加页之前逐字一致。
3. **越界判据要先回灌尺寸再判**：页的幅面与元件包围盒是由内容派生的、只有 `Graph()` 会写回模型，
   不同步就会拿着 `w=h=0` 去判，等于每张新画的图都"没有越界" —— 这条在 `RefreshPages()` 开头修。

**P4 到此收口**（页 / 控制流 / 选择器与构造器 / 网标跳页 / 越界）。往后：**P5** 绕径路由与控制点、
**P6** 在线（连线流量着色、强制/准备值、元素断点在画布上的落点、逐页打印）、D5 的 PLCopen 降级导出、
P8/P9 的交叉引用重构与参数体系。`EditorWindow` 的剪贴板/撤销转发链仍缺 `activeCfcEditor` 一站
（CFC 页的 Ctrl+C/V 走菜单是空操作），`syncMemberTab` 仍无 Cfc 分支（成员体不能用 CFC 画）。

### 9.3.1 一处口径纠正（被自己的测试推翻）

§9.3 第 3 条"越界判据要先回灌内容派生的尺寸"**是错的**，`cfc_canvas_test` 的
`pageHasOutOfBounds(p1)` 直接把它判红了。正确口径：**页的幅面是存档值，不由内容派生** ——
对侧 `CFCImplementationObject` 存 `AutoSizeCanvas/CanvasWidth/CanvasHeight`（`:15-28`），
且"自动更新 vs 显式幅面"是 `EditWorkingSheetDialog`/`EditPageSizeDialog` 里用户选的
（`[CE]EditWorkingSheetDialog.cs:91-194`）。已改为三条：`ElementSize` 的 Page 分支尊重存的 `w/h`、
`CfcScene::Graph()` 对页**只回写位置不回写尺寸**、插入页即落 360×240 真实幅面
（留 0 会让判据被整体跳过 = 新页永远不出问题）。
**状态：已写码，未编译未跑判据** —— `ieccore` 此刻被并行会话的 `PlcOpenXml.cpp` 半成品堵住
（`WriteLdBody`/`ReadLdBody` 只有调用点、无函数体，13:49 起未变），不代改他人文件。

## 9.4 P0 实机取证：静态能证到哪一步（10-14）

静态结论：**许可是否真激活，静态证不了**，需要实机三下点击。

| 探针 | 结果 | 能证明什么 |
|---|---|---|
| IDE 与内核 | `C:\Inovance Control\InoProShop\CODESYS\Common\InoProShop.exe`，`CFCEditor.plugin.dll` 3.5.11.10 | 装的是 3.5.11.10 内核的 OEM 定制壳 |
| CFC 三件套 | `CFCEditor.plugin.dll` 962 KB、`CFCObject.plugin.dll` 200 KB、`ApplicationComposerCFCGenerator.plugin.dll`（HMI 侧） | 编辑器与对象模型**在安装里**，不等于许可激活 |
| 运行痕迹 | `CODESYS/Log/{Error,Info}` 有 2026-10-10 连 `Sim.Device.Application` 的登录与编译记录 | 实机可用、能下载到仿真 |
| 许可存储 | `InoProShop\Licenses\` 只有 3S 的 EULA/FOSS 清单；`ProgramData\CODESYS` 只有 `Simulation`；`HKLM\|HKCU\Software\CODESYS` 无键 | **没有功能项 license 文件可查**，无法判定 CFC 是否被许可 |
| 日志关键字 | 日志里的 "cfc" 命中全是 GUID 子串（`…cfca06799935`、`6cfc5765…`） | 没有 CFC 加载/授权痕迹可采信 |
| 既有工程 | 四个 `AL测试机*.project` 按 CFC 二进制 GUID 扫（实现体 `{32D3375E-…}`、盒 `{F5BECF35-…}`）**命中 0** | 没有现成 CFC 工程可截，参考图必须新建 |

**要拍的三张（拿到后我按既有口径程序化量图，DPR≈1.5）**：① POU 语言下拉（CFC 是否可选）；
② 一张含"两盒 + 一根反馈线"的图（看反馈线的画法/延迟标记）；③ 右键菜单 + "设置执行次序"对话框。

## 9.5 A 段设计更正：CFC 的 IN_OUT 不是 FBD 那套双侧引脚

`[CO]RefactoringAddVariableVisitor.cs:96-131` 是决定性证据：加一个 `Scope==4`（IN_OUT）形参时，
新建的是 `CFCInOutPin`（`Direction==2`，`HasSetReset==false`），而 `AddVariable(...)` 收的列表是
**`item.Inputs`** —— 即 **IN_OUT 在 CFC 里只占输入侧一个脚**，同时 `AddInputOutputElement(...)`
在盒旁边自动长出一个 OutputElement 并连线，用来把回写的值取回去。

这与我方 FBD 的口径（IN_OUT 两侧各占一引脚、编译期只映射一次，见 `FbdModel.hpp:62-71`）**不同**。
所以 A 段不按 `FbdPinsFromIface` 那套双侧接，改成：

1. `CfcPin` 加 `direction`（in / out / inout），inout 仍只在 `inputs` 里 —— 存档键 `dir:"inout"`；
2. 画布：inout 脚画左侧带区分标记（对侧靠 `Direction`，视觉上是个方头桩）；加 inout 脚时
   **自动在其右侧生成 OutputElement 并连线**，与 `AddInputOutputElement` 同形；
3. 编译：inout 形参按 `formal := actual` 进调用（与普通输入同一条），回读走
   `<实例>.<形参>` —— 我方 `sourceType`/`destType` 已经在 `s->inOuts` 里查类型
   （`CfcCompiler.cpp:290,394`），这一步只差把"输出侧标签=形参名"这条自动补上；
4. 判据：带 IN_OUT 的 FB 在 CFC 里调一次，断"输入实参被写回"与"读到的引脚类型是 inOuts 声明类型"。

其余 A 段项中，**函数多输出已落（见 §9.8）**；可扩展输入、实例重名 `AmbigousInstanceUsage`、参数体系不受这条影响。

**状态（10-14 16:35）：1–4 已落。** `CfcPin::inOut`（JSON 键 `inout`）+ 编译期两条判据
（实参必须可写；引脚标记与被调方接口必须一致，否则"以为会回写、实际只传了值"）+
画布把 IN_OUT 脚画成**方头桩**与只读输入脚区分。判据 = `cfc_test` 的 `TestInOutPins` 三条：
`BUF := acc` 出现在生成文本里、实参写 `5` 被点名、把形参名换成非 IN_OUT 的 `IN2` 报"接口不符"。
顺带证实一件事：FB 实例必须先声明（`rb1 : RBUFFER`），我方 ST 侧的"未声明的 POU 或 FB 实例"
拒绝在 CFC 生成的文本上同样生效 —— **CFC 不绕过 ST 的严格性**，这条是路线选对的正证。
第 5 条（"按接口重置引脚"一键把形参铺成脚）需要宿主把 `StPouCatalog` 注进画布
（与 `SetNameGate` 同一条道），留作 A 段下一步。

## 9.6 P0 实机取证结果（10-14 14:20，参考图已入库）

**CFC 在实机 InoProShop 上可用** —— 用户提供的截图（`artifacts/shots/codesys-cfc-reference-2026-10-14.png`，
2067×1341，Windows 150% 缩放 → 逻辑 1378×894，下面换算值都是**逻辑像素**）里已经建出 CFC 的
`PROGRAM POU`：上半是变量表（`reset/set1 : BOOL`、`RS1 : RS`、`qq : BOOL`），下半是 CFC 画布，
右侧工具箱标题就是 **CFC**。§9.4 的"许可静态证不了"到此有了答案：**不需要 license 文件也能用**，
OEM 定制壳把语言项随 IDE 一起发了。

### 工具箱清单（15 项，逐条对到我方的落点）

`指针` · `控制点` · `输入` · `输出` · `运算块` · `跳转` · `标签` · `返回` · `合成器` · `选择器` ·
`注释` · `连接标记源` · `连接标记-库` · `输入引脚` · `输出引脚`

- `控制点` 是一个**鼠标工具**（与"指针"并列），不是右键命令 —— 证实 P5 的控制点走"选工具 + 点线"。
- `输入引脚`/`输出引脚` 也是工具箱条目：拖到已有元件上加脚（对应 `[CE]AddInputPinToComplexElementCommand`），
  我方目前只有 `CfcScene::AddPin` 没有入口。
- `合成器`=Composer、`选择器`=Selector、`连接标记-库`=SinkConnectionMark（"库"是 sink 的译法）。

### 量出来的几何与配色（我方画布的对照）

| 项 | 实机（逻辑px） | 我方 `CfcEditor.cpp` 现状 | 判定 |
|---|---|---|---|
| 输入/输出元件 | **62×14**，填充 `#E2EAF7` | 高 `kLineH+2*kPad = 30`，深灰底 | **高了一倍多**，配色也不对 |
| FB 实例盒 | **124×44**，填充 `#F7E2EA`、边框 `#7B2244`（明显粗于元件框） | 深灰底 `#1C1E24` + 浅灰细框 | 实例盒要单独配色 |
| 引脚行高 | ≈15（盒内 2 行 + 顶行） | `kLineH = 18` | 差 3px，可接受但要按实机收 |
| 实例名 | 画在**框外上方居中**（`RS1` 在框顶上） | 画在**框内第一行** | 我方会因此多占一行 → 高度对不上 |
| 类型名 | 框内顶行、**粗体**居中（`RS`） | 框内、非粗体 | 要加粗 |
| 执行次序徽标 | 元件**右上角外侧**淡绿小方块 ≈17×16，里面是序号（盒=0、`qq`=1） | **完全没画**（模型有 `executionOrder` 字段） | 新增，这是 CFC 的招牌可视物 |
| 连线 | 厚 ≈1.3（2 物理px），色 `#2B2B2B` | 1.4 / `#96C896`，反馈线橙色 | 宽度对得上；**普通线颜色不对**（实机是黑灰，不是绿） |
| 页框 | 本图只有一页、未见页框 | 360×240 虚线框 | 待拍多页图再对 |

### 由这张图直接定下来的下一步

1. **P3 视觉对齐**（按上表逐条改，成本小、收益是"一眼像"）：元件高度与配色、实例名外置、类型名加粗、
   **执行次序徽标**、普通连线改黑灰（保留反馈线橙色这个我方增强）。
2. **工具箱接入**：`ToolboxWidget` 加 CFC 分类 15 项，`输入引脚/输出引脚` 走拖放到元件上。
3. 需要再拍的两张：**多页 + 跨页网标**（对侧 `连接标记源/库` 的实机形状与跳页交互）、
   **反馈环**（一根线连成环时实机怎么标"上一拍"——我方现在是橙色线 + 入脚小箭头，属自造画法，未经实机确认）。
4. P5 的控制点按"鼠标工具 + 点线"设计，不做右键命令。

## 9.7 P3 视觉对齐（10-14 15:50，按 §9.6 的实测数改）

全部改动只在 `editor/CfcEditor.cpp/.h`，判据 = `cfc_canvas_test`（新增 `TestOrderBadgeMatchesEmission`）。

| 项 | 改成 | 依据 |
|---|---|---|
| 常量 | `kLineH 18→15`、`kPad 6→2`，新增 `kTitleH=15`、`kIoH=14`、`kInstH=14`、`kBadge 16×14` | 实机量值（逻辑px） |
| 盒布局 | **顶行（类型名，粗体居中）+ 每脚一行**；引脚行起点 `kPad+kTitleH` | 实机 RS 盒 44 高 = 顶行 + 2 行 |
| 实例名 | 移到**框外上方居中**（原来在框内首行，白占一行） | 实机 `RS1` 在框顶上 |
| 元件宽度 | 由"两侧最宽"改成**左右标签之和 + 余量** | 实机盒要同时容 `RESET1`(左) 与 `Q1`(右) |
| 输入/输出元件 | 高 30→**14**，底色 `#E2EAF7`（暗主题给对应变体） | 实机 62×14 |
| FB 实例盒 | 底 `#F7E2EA` + 框 `#7B2244` 粗 2px，**与普通运算块区分** | 实机配色 |
| 执行次序徽标 | 新增：元件右上角淡绿方块 + 序号，编号 = 产出语句元件在 items 里的次序（`Box/Composer/Jump/Label/Output/Return` 才占号） | 实机 RS=0、qq=1；`[CO]FillExecutionOrderTableVisitor.cs:22-33` |
| 连线 | 普通线由绿色改成**共享角色 `Canvas::Fbd::FbdEdge`**（实机 `#2B2B2B`），线厚 1.4→1.3；反馈线保留橙色（我方增强） | 实机色与厚度 |
| 主题 | 底色/文字/连线走 `EditorSettings::Canvas` 角色表，三个 CFC 专属语义色各配深浅两份 | 不硬搬 CODESYS 浅色主题 RGB，深色主题下会糊 |

一处**实现教训**（已写进代码注释）：徽标编号必须与编译器的发射序同源，所以它由模型算（`RefreshDerived()`
读 `m_graph.items` 顺序），画布只投影 —— 若图元自己数一遍，改图元顺序时两者就会分叉。

链接侧：`cfc_canvas_test` 现在要把 `../editor/EditorSettings.cpp` 与 `../editor/Theme.cpp` 一起编进来
（`Canvas::Color` 在前者、`CurrentTheme()` 在后者），挂法同 `element_bp_test` 编 `StDebugger.cpp`。

**仍缺两张实机图**：多页 + 跨页网标的真实形状与跳页交互；反馈环在实机上怎么标"上一拍"
（我方现在的"橙线 + 入脚小箭头"是自造画法，未经确认）。

## 9.8 A 段收尾：被调 POU 的取值输出只允许一路（10-14 18:30）

§9.5 的 IN_OUT 落地后顺手补的一条守卫，改动只在 `ieccore/src/CfcCompiler.cpp:744-763`，
判据 = `cfc_test` 新增 `TestFunctionBoxOutputs`。

触发场景是"给 FUNCTION 的盒多挂一根输出线"。我方 FUNCTION 的接口就是**返回值 + 形参域**
（`FbdPinsFromIface` 对 `isFunction` 传空 `outputs/inOuts`，同一口径），所以第二路输出没有东西可写：
`sourceExpr` 照样给它造一个隐式变量，但那个变量**永不写入**，ST 侧合法、IR 侧合法，
读出来永远是 0 —— 属于"编译过了但算错"那一类，必须点名报错而不是照发。

两处坑一起修掉了：

| 项 | 之前 | 现在 |
|---|---|---|
| 多路取值输出 | 静默造永不写入的隐式变量 | `err`：只能有一个取值输出脚，要多路请改调功能块实例按 `<实例>.<输出>` 读回 |
| `enEno` 盒的返回值落点 | 认 0 号脚，而 0 号脚是 **ENO** | `mainOut = e.enEno ? 1u : 0u`，返回值取 `mainOut` 号脚 |
| EN/ENO 包装 | 自己 `addLine`，漏掉 `IF EN THEN …` 与 `ENO := EN` | 只产出 `call` 文本，交给下面与功能块共用的包装路径 |

第二条是这条链上第二次撞到"ENO 占 0 号脚"（第一次是 §9.2 的输出脚索引）。凡按脚号取
`sourceExpr` 的地方都得先问 `enEno`，这个不变式以后加脚序时要一起检查。

**全门已验**（本轮不是旧产物）：`cmake --build build --config Debug` exit 0、日志零 error
（`ladderEditor` 这次真的链接上了，前两轮被并行会话在飞的 `PlcOpenXml/PlcOpenSfc` 挡住）；
`ctest -C Debug -L unit` = **35/35 全绿**（含 `cfc_test` 13 组、`cfc_canvas_test` 7 组）；
`ladderEditor --selftest` 与 `ladderRuntime --selftest samples/e2e_sample.ldproj` 都打 `SELFTEST OK`。
runtime 尾部那行 `modbus_tcp_master … 15020 … 10061` 是自检进程退出后主循环重连无对端，
发生在 `SELFTEST OK` 之后，非本轮改动引入。

## 9.9 A 段第三项：实例名唯一（10-14 18:50）

改动只在 `ieccore/src/CfcCompiler.cpp:412-439`（发射前的一遍预检查），判据 = `cfc_test` 新增
`TestDuplicateInstanceName` 三条（同名两盒 → 死错且落在后一个盒上；`rb1` 与 `RB1` 也算同名；
`rb1`+`rb2` 正常编过，防误报）。

对侧的证据要**读准**，它不是一条编译错：`[CO]CFCParameterManager.cs:44,62-64` 在收集参数表时，
发现第二个盒的实例文本与已登记的重名就置 `AmbigousInstanceUsage` 标志位 —— 它的语境是
"`<实例>.<参数>` 反查不到该归属哪一次调用"，属性在两份反编译件里只有产生、没有消费
（消费者在未反编译的程序集里，多半是参数表/在线监视那侧）。

我方必须报死错，因为危害更实：实例盒的输出**不是**复制进隐式变量，而是内联读
`<实例>.<成员>`（`sourceExpr` 的 Box 分支，`CfcCompiler.cpp:538-545`）。于是同名两次调用时，
"读到的值对不对"取决于元件顺序 —— 读点落在后一次调用之后就取到后一次的值，而用户**拖一下盒子**
就从对变成错，且编译器一声不吭。按顺序无关一律拦，与 FBD 的既有口径同一条（`FbdCompiler.cpp:301-306`
"重复实例名…已由节点 X 使用"），大小写按 IEC 标识符不敏感处理（对侧用 `InvariantCultureIgnoreCase`）。

限定实例（`KocQualifiedInstance`）的键取**全量实例文本**，包前缀本来就在文本里，所以
`pkgA.ton1` 与 `pkgB.ton1` 不会被误判成同名。


