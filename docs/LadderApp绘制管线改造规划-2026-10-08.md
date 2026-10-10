# LadderApp 绘制管线改造规划：对齐 CODESYS 式三段式绘制

- 日期：2026-10-08
- 依据：`docs/CODESYS梯形图绘制机制-反编译分析-2026-10-08.md`（反编译源码在 `.workbuddy/refs/codesys-nwl/`）
- 基线代码：`third_party/ladder/draw.cpp`（7456 行）、`drawwindow.h`（638 行）、`circuit.cpp`（6224 行）
- 本文回答两个问题：**差在哪**（第 3 节）与**怎么改**（第 5 节）

---

## 0. 结论速览

1. **差距不在观感，在管线。** 触点/线圈/指令盒/喂养支路的观感已与 CODESYS 基本拉平；
   真正的差距是架构：LadderApp 是**单趟 immediate-mode**——一边遍历模型一边算坐标一边落笔，
   顺手把命中登记表写掉；CODESYS 是**三段式**——模型 → 布局（产出持久 cell 树）→ 绘制（三遍分层）。

2. **12 条差距**：4 条结构级（G1–G4、G9，必须动架构）、4 条机制级（G5–G8）、2 条能力级（G10）、
   2 条监控级（G11–G12，2026-10-08 反编译复审新增，见 §2.12/§2.13）。
   收益最大的三条：**G2（同一版面算法 4 份拷贝）**、**G3（命中依赖"上一帧画过"）**、
   **G9（并联/喂养几何全是一次性特例）**——它们正是最近几轮 BUG 的高发区。

3. **总目标（2026-10-08 拍板）：复刻 CODESYS，LadderApp 的既有优势保留。** 路线：
   P0 基线冻结 → P1 度量集中 → **P2 布局/落笔分离（核心）** → P3 布局持久化 → P4 三层绘制 →
   **P5 包围盒树收编并联 + 支路进引脚（喂养模式退役，见 §4-P5）** → P6 命中单一来源；
   P7 观感/功能对齐（范围扩为 §2.14 backlog）。
   每阶段独立可交付，统一验收闸门：**像素零回归 + 探针全绿**。

4. **模型层原则上不动，P5 是唯一例外。** `circuit.cpp` / `intcode.cpp` / `simulate.cpp` / 撤销的
   接口与语义不碰；改造主体限定在 ladder.dll 的视图侧（拆分 `draw.cpp` + 新增文件）。
   P5b/P5c（支路进引脚与喂养退役）需要配套的模型/序列化改动（目标引脚字段 + `$wf_` 迁移），
   已随 §10 落地；并联通用树（§11）在同一轮把版面收敛成单一出处。
   序列化必须前向兼容（旧工程可读、迁移幂等，见 §4-P5 与 §5 红线 1）。

### 0.1 进度快照（2026-10-08 复审时点）

| 阶段 | 状态 | 证据（工作树） |
|---|---|---|
| P0 基线冻结 | **已完成**：`artifacts/baseline/2026-10-08/run1`（整图基线）+ `test/tools/pixel_diff.py`（全量像素对拍）+ 逐轮 `shots_*` 快照 | `artifacts/baseline/`、`test/tools/pixel_diff.py` |
| P1 度量集中 | **完成**：`LdMetrics` 结构 + `static_assert` 逐字段锁定；字体实测诊断通道已就位（只报不生效，生效接管留 P7） | `ldmetrics.h:23-59` |
| P2 布局/落笔分离 | **已落地至默认档 3**：触点/线圈/占位符/短接/断开/注释/边沿触点/指令盒族全迁；并联块与 JMP/LBL/RET 族按计划整级回退旧路径 | `ldcell.h:60-62`（0–3 档定义）、`ldcell.cpp:26`（默认 3）、`draw.cpp:6827`（整级判定）、`ldcell.h:54-58`（对拍诊断计数） |
| P3 布局持久化 | **完成（2026-10-09 核验）**：`m_rungLayouts` 逐梯级布局缓存，`CommitRungMatrix` 单点登记（与 P6 命中迁移共用同一条链） | `draw.cpp`/`drawwindow.h` |
| P4 三层绘制 | **完成（2026-10-09 核验）**：`PaintRungLayout` 按布局缓存分层绘制 | `draw.cpp` |
| P5 | **全部落地（10-09）**：P5a ✅（`LdBounds`/`LdBuildBounds`）；P5b-B1 ✅（支路进引脚结构镜像）；P5c+B3 ✅（喂养退役，见 §10）；**并联通用树 ✅（10-09 晚，见 §11）** —— `LdBuildBounds` 升为唯一版面出处，量宽/量高/列宽表/落笔四处各只调一次，落笔收成单条成员循环（去向 RAIL/PIN） | `ldmicro.h:517-535`、`circuit.cpp`（Alloc 清零 / 存读 `"Feed"` / 装载出口 sync）、`draw.cpp:1242`（规划器）/`:7587-7905`（落笔） |
| P6 命中单一来源 | **完成（2026-10-09）**：登记逻辑抽成单一函数、由布局路径（`CommitRungMatrix`）驱动，落笔期不再写矩阵；幽灵绘制改临时 `LdCell` 走 `PaintCell`；登记表"快照-截断"；8 处守卫收敛为 1 处预览早退；列宽表由 `L.curCols` 反填、`CommitRungColMap` 退役；新增探针 `ld_matrix_residual`（residual=0）、`ld_reg_stable`（42→42）全绿，Release 全量 --shot 两轮判定集合一致 | `draw.cpp`/`drawwindow.h`、`editor/main.cpp`（探针） |
| P7 | **两项落地 + 两项决策（2026-10-09）**：P7-1 并联复接竖线（`LD_BRACE`，10-10 起默认 `0`＝单线/OR 口径）与 P7-2 触点单字符装饰（`LD_CONTACT_CHAR=1`）落地并过统一验证；P7-3 字体驱动行高转独立轮次（见 §4-P7）；P7-4 在线值入 cell 决策保持覆盖层芯片（=G11 队列）。F1（EN=FALSE 灰显）此前已落地 | `ldcell.h/.cpp`（开关）、`draw.cpp`（复接竖线/装饰）、§4-P7（记录） |
| G11/G12 监控管线 | **两步落地（2026-10-09）**：①廉价半步——条件 emit + 可见区过滤（已过统一验证）；②真·局部失效——监视帧轻路径 + 脏槽位挖除（落码完成；统一验证被并行会话 ladder WIP 阻塞，自动链在跑，数字待补），见 §4-监控管线 | `simulate.cpp`、`EditorWindow.cpp`、`draw.cpp`/`drawwindow.h`、`maincontrols.cpp`、§4-监控管线（记录） |

> 复审补充的反编译证据行号基于 `.workbuddy/tmp/codesys-re/`（ctl_src = GfxEd 宿主层，
> nwl_src = NWLEditor/BoxTreePainter），与 `refs/codesys-nwl/` 同源。

---

## 1. 现状管线解剖（带证据）

### 1.1 一次重绘发生了什么

```
paintEvent (draw.cpp:6565)
 ├─ 内容版本/指纹比对 → 离线缓冲 m_backBuf 作废判定 (6573-6580)
 └─ RenderLadder (draw.cpp:6358)          ← 一趟里做四件事
     ├─ 【量】walkAll 时整清矩阵 + 9 张登记表 (6377-6402)
     ├─ 每个梯级:
     │    ├─ MeasureRungCols → MeasureElementCols      ← 可变列宽（第一遍量）
     │    ├─ DrawElement (5463) 深度优先游标遍历 (cx,cy 字符格)
     │    │    ├─ 落笔：DrawLeafBody / DrawInsnBox / DrawLine…（第二遍量+画）
     │    │    │    └─ 循环里再调 CountHeightOfElement (5498)  ← 第三遍量
     │    │    ├─ 写 DisplayMatrix / DisplayMatrixWhich（命中格位）
     │    │    └─ 登记：NoteWireSpan / NoteFeedLeg / m_argBoxes…（9 张表）
     │    └─ CommitRungColMap                            ← 画完才提交列宽表
     └─ DrawRungHeaders / 母线 / DrawEndRung
 └─ PresentOverlays (6536)                 ← 覆盖层逐帧画（走线高亮/预览/标记）
```

**核心事实**：几何（每个元件的 px 位置与尺寸）没有持久表示，只是遍历过程中的**游标过程量**。
同一个元件的版面至少被推导 **3 次**：
- `CountWidthOfElement`(1955) / `CountHeightOfElement`(2097) —— 纯量；
- `MeasureElementCols`(319) / `MeasureRungCols`(383) —— 可变列宽再量；
- `DrawElement`/`DrawLeafBody`/`DrawInsnBox` 里的内嵌几何 —— 边画边算。

内容一变（编辑、仿真刷新、主题切换）→ `MarkContentDirty()` → 缓冲整幅作废 → 下一帧**全模型重走**。
滚动/悬停落在缓冲余量内可位块搬移，但落在余量外仍是逐梯级重走（被裁的梯级也照调
`CountWidthOfElement`，6435-6466）。

### 1.2 现状的强项（改造中必须保住，别丢）

| 强项 | 位置 | 为什么别丢 |
|---|---|---|
| 离屏缓冲 + 视口裁剪 + 位块复用 | `m_backBuf`/`m_bufValid`/`m_cullRect` (drawwindow.h:44-77) | 比 CODESYS 原版（每帧整树三遍）更省，是性能家底 |
| 缩放/高 DPI 变换与内容坐标分离 | `ToContent`/`m_zoom` | 缩放正确性已经过硬 |
| 可变列宽（指令盒按内容收窄） | `ColPhys`/`ColStart`/`LogicalColAt` | CODESYS 都没有的能力（它用固定 `6*h` 宽） |
| ~~喂养模式（BOOL 形参变支路）~~ | `IsParallelFeedMode` 分支 | **2026-10-08 拍板退役**（与"复刻 CODESYS"目标冲突，走 §4-P5 三步：入口冻结→模型迁移→删除）；退役完成前语义原样保留，存量工程照常绘制/产码 |
| 探针测试体系 | `--shot`（上百处 PASS/FAIL 断言输出）/+`--selftest`+ctest 40 项 | 重构的验收家底，见第 5 节 P0 |

### 1.3 对照：CODESYS 的三段式（回顾）

```
INetwork[]（模型，独立于视图）
   ↓ 模型变化时一次（UpdateEditorContent）
BoxTreePainter（IBoxTreeVisitor，游标式）→ 产出两棵树：
   ├─ GfxCell 树：每个符号一个对象，Location/Size 是像素，自己会画自己
   └─ Formation 树：AND/OR/Cluster 包围盒聚合器（大括号/收线长度由它定）
   ↓ 每次绘制（GfxEdControl.OnPaint:1490）
三遍分层：Below → Cell → Above（整棵可见树各跑一遍）→ 叠加层（选择/橡皮筋）
```

→ **布局与绘制分离、几何是对象、绘制是读几何**。这正是 LadderApp 缺的东西。

---

## 2. 差距清单

### 2.0 总表

| # | 差距 | 档次 | 现状证据 | CODESYS 对应物 | 风险* |
|---|---|---|---|---|---|
| G1 | 布局不持久，随重绘重算 | 结构 | 1.1 节；每元素版面推导 ≥3 次 | cell 建一次，绘制只读 | 中 |
| G2 | 同一版面算法 4 份拷贝 | 结构 | 见 2.2 | BoxTreePainter 唯一 | **高** |
| G3 | 命中表由绘制期登记 | 结构 | 见 2.3 | `Cell.Bounds` + Id→Cell 表 | **高** |
| G4 | 没有视图对象边界 | 结构 | 见 2.4 | `GfxCell` 子类 | 中 |
| G5 | 无三层绘制，Z 序靠特例 | 机制 | 见 2.5 | Below/Cell/Above | 低 |
| G6 | 布局隐式状态一族 | 机制 | 见 2.6 | ——（它自己也乱，但状态在局部） | 中 |
| G7 | 度量是编译期常量 | 机制 | `FONT_WIDTH=8` 族 (ldmicro.h:31,574-577) | MetricsHelper 字体实测 | 低 |
| G8 | 模型/视图边界模糊 | 机制 | `ElemLeaf::selectedState`；`ApplyPendingSelection` 等绘制后回填 | 视图态在 cell | 中 |
| G9 | 无包围盒树；并联/喂养全特例 | 结构 | 见 2.9 | Formation 树 | **高** |
| G10 | 无离线布局能力（导出/打印/缩略图要过画布） | 能力 | `docs/OOP实施计划.md` 的"LD 自动布局器"缺口 | GfxEdPrint 复用 cell | 低 |
| G11 | 在线值不进 cell、无局部失效 | 监控 | 见 2.12 | `IHasOnlineValue` 活引用 + `cell.Invalidate()` | 中 |
| G12 | 监控全量快照、无可见区过滤 | 监控 | 见 2.13 | `MonitoringHelper.SetMonitoringArea` | 中 |

\* 风险 = "不改会持续付出的代价"，不是改造风险；改造风险在第 5 节逐阶段给出。

---

### 2.1 G1 布局不持久

- **现状**：几何只存在于遍历过程；`RenderLadder` 每次重绘重新走整模型（1.1 节）。
  同一次绘制里：串联循环逐子项调 `CountHeightOfElement`（5498），并联分支里
  `CountWidthOfElement` 再算一遍（5709），加上独立的量高/量宽/列宽三趟——
  **同一元件的版面被推导 3 次以上**。
- **目标**：布局一次产出"每梯级 cell 列表"（px 几何），绘制/命中都只读它。
- **影响**：重绘成本 O(模型)；无法"先布局后命中"；无法离线布局（G10）。
- **备查**：现有离屏缓冲把"每帧"降为"每次内容变化"，所以这不是性能灾难，而是**结构债**。

### 2.2 G2 版面算法 4 份拷贝（收益最大之一）

- **现状证据**（代码里自己写的警告）：
  - draw.cpp:59-62：`三处版面必须同源，改一处必须同时改另两处：CountWidthOfElement（块占宽）
    / MeasureElementCols（列宽表）/ DrawElement（落笔）`
  - draw.cpp:2130：`车道行分配（与 DrawElement 同源，两边算法必须一致）`
  - draw.cpp:5492 / 2171：车道基线 `m_feedLaneBase` 在绘制与量高两处各自推进
  - draw.cpp:5519：`三处版面同源：这里 + MeasureElementCols + CountWidthOfElement`
  - draw.cpp:5629：框缘算式 `InsnBoxLeftEdgeC 与 DrawInsnBox 同一条算式`
- **目标**：版面算式只有一处（布局器），其余全是它的消费者。
- **影响**：历史上"差一截没进框""方块压在自己的支路上""车道画进下一梯级"这类 BUG
  全部源自拷贝之间漂移；每加一个元件/观感要记得改 3-5 处。

### 2.3 G3 命中数据由绘制期登记（收益最大之一）

- **现状**：**9 张登记表**全部在绘制期写：
  `m_wireSpans`(296) / `m_wireSpansV`(305) / `m_feedLegs`(347) / `m_pinArgBoxes`(336) /
  `m_argBoxes`(426) / `m_valueChips`(396) / `m_monitorValues`(407) / `m_rungHeaders`(439) /
  `m_toolTips`(420)；外加模型侧 `DisplayMatrix`+`DisplayMatrixWhich`+`ColPhys`。
- **已有的伤**（注释即病历）：
  - 整幅重建必须**同步清 9 张表**（6377-6402），漏一张就"which 在、leaf 空的残格 →
    点线闪退"（用户实测过，见 6380-6382 注释）；
  - 拖放幽灵绘制会污染登记表 → `m_ghostDraw` 守卫 + 绘制点保存/回滚尺寸（drawwindow.h:184-189）；
  - 喂养腿的叶"画在引脚行、登记在 rung 行"→ `FeedLeg` 再登记一份"画出来的几何"，
    还要 `FeedLegPhantomCellAt` 排除幽灵格（drawwindow.h:339-373）。
- **目标**：几何归 cell，命中查 cell；登记表由**布局**产出（时机与缓存生命周期绑定）。
- **影响**：交互正确性依赖"上一帧画过且没被裁"；一族悬垂状态 BUG 的根源。

### 2.4 G4 没有视图对象边界

- **现状**：几何是过程量，**下游要反推**：
  - 插入标记要 `SymbolRectOf()`(2320) 反推符号本体框；
  - 拖动/标记要 `LeafPixelRect()`(620) 反查格框；
  - 喂养腿要 `FeedLeg`(347) 二次登记"画出来的几何"；
  - 连线命中要 `WireSpan`/`WireSpanV` 手工登记线段。
- **目标**：cell 对象自己就是"画出来的几何"，下游直接读，不再反推。
- **影响**：每个新交互（选中/拖动/标记/命中）都要重复"反推几何"的活。

### 2.5 G5 无三层绘制

- **现状 Z 序靠绘制顺序 + 特例：
  - 运行值芯片"画在一切导线/母线之上"（6539-6561 注释）；
  - 网络表头必须画在母线**之后**（6525-6527）；
  - 并联复接竖线不让登记（5799-5804）。
- **目标**：Below（连通层）/Cell（符号本体）/Above（装饰/标记/选中框）三遍。
- **影响**：每个"要压住别人"的新观感（diff 标记、装饰压线）都加一个特例。

### 2.6 G6 布局隐式状态一族

- **现状**（跨调用传递的绘制副作用）：
  - `m_lastInsnBoxRight`：跨指令盒的"避让前一方块框内文本"基准，每梯级重置（6441）；
  - `m_feedLegRow`：当前在画哪条喂养腿（保存/恢复，5576/5618）；
  - `m_spanOwner`：绘制期逐叶标注走线归属（6394）；
  - `m_feedLaneBase`：车道分配基线，绘制与量高两处各自推进（5492-5500/2171-2180）。
- **目标**：这些量成为布局函数的局部变量或布局结果字段（布局一趟算完，不再靠"绘制顺序"）。
- **影响**：绘制顺序变成隐式控制流；headless 布局不可能。

### 2.7 G7 度量写死常量

- **现状**：`FONT_WIDTH=8 / FONT_HEIGHT=16 / POS_WIDTH=17 / POS_HEIGHT=3 / X_PADDING=35 /
  Y_PADDING=24`（ldmicro.h:31,574-577），格 = 136×48px 写死。
- **目标**：`LdMetrics` 从字体实测推导（CODESYS `MetricsHelper`：`GetSize("000000").Height + 3`），
  连接件尺寸偶数化（防半像素模糊）。
- **影响**：换字体/DPI 就得改常量；编辑器"选项→编辑器"里的字体设置对画布无效。

### 2.8 G8 模型/视图边界模糊

- **现状**：`ElemLeaf::selectedState`（ldmicro.h:463）把**光标插入方位**存进模型对象；
  `Circuit::ApplyPendingSelection` 要等**绘制后**才能落到元件（矩阵是绘制期产物，见
  circuit.h:248-250 注释）；`CommitRungColMap` 由绘制路径提交（draw.cpp:415）。
- **目标**：视图态（选中/插入方位/列宽表）归视图层；模型只管电路结构。
- **影响**：撤销/序列化快照带着视图态；多视图/多窗口会互相踩。
- **说明**：这一条建议"边界先划清、不急着搬"——`selectedState` 的搬迁涉及串行化，
  放到最后或另立专项。

### 2.9 G9 无包围盒树；并联/喂养全特例（收益最大之一）

- **现状**：`DrawElement` 的 `ELEM_PARALLEL_SUBCKT` 分支约 380 行（5504-5808），内联了：
  - 喂养模式判定与分支/方块相对布局（`IsParallelFeedMode`，5513-5707）；
  - **车道行分配**：`bandNextC` 逐腿分带、`m_feedLaneBase` 基线（5577-5602，与量高同源改写）；
  - **补格把手**：腿的叶没登记上时"从行尾往左扫描找空位补一个"（5654-5674）；
  - 收线/竖直段进引脚（5676-5693）；
  - 普通并联的宽高取最大/累加 + 复接竖线（5709-5807）。
- **对照 CODESYS**：`FormationOR`（Elements=各分支 / Auxiliary=大括号 / Strings=连接杆）+
  `AbstractFormation.InputAbsolute/OutputAbsolute`——大括号高度就是"首支 Input 与末支
  Output 的绝对 Y 之差"（BoxTreePainter.cs:3361-3362）。**"先摆子树→用包围盒定容器尺寸"**。
- **目标**：引入轻量包围盒树（AND/OR/Feed），容器几何由子树的包围盒推出。
- **影响**：现在的特例是最近 BUG 多发带；也无法扩展（FBD 布局/自动布局器都要几何聚合）。

### 2.10 G10 无离线布局能力

- **现状**：布局只存在于画布绘制路径里。`docs/OOP实施计划.md` 明确记着 IEC 61131-10 的
  LD 图形交换需要"**先做 LD 自动布局器（树 → (col,row) 栅格）**"，现在做不了。
- **对照**：CODESYS 的布局产物（cell 树）同时喂给主画布、放大镜位图、打印（同一套三遍绘制，
  只有 ~3 处不同实现）。
- **目标**：布局器可无画布运行（输入 rung + metrics，输出 cell 列表），打印/导出/缩略图复用。

### 2.11 观感层可选差距（P7，不做也不影响架构）

| 项 | 现状 | CODESYS |
|---|---|---|
| 并联结构表示 | 左右复接竖线 + 分支横线 | **大括号 `NWLBraceConnectorCell`**（双线/单线 OEM 可配） |
| 装饰符 | 取反圆圈/沿三角/字符混合 | 触点上是**单字符** DrawString；引脚/连接件上是圆圈/三角 |
| 行高 | 写死 16px | 字体实测 |
| 在线值 | 覆盖层芯片（最后画） | 画进 cell（`_online` 值 + 颜色语义） |

### 2.12 G11 在线值不进 cell、无局部失效（2026-10-08 反编译复审新增）

- **现状**：监控值是覆盖层——`DrawValueChips`（draw.cpp:1918-1949）在 paintEvent 末尾逐帧画
  在一切导线/母线之上（6944-6947），不进离屏缓冲；值一变整帧重画。芯片宽
  `max(26, text+10)`、上限 72px（4708-4709）；布局按编辑态静态估算，注释自己承认
  "监视态芯片比估算宽时落进后继元件前面的导线区"（4836-4843）。无类型感知宽度。
- **CODESYS**：cell 持 `INWLOnlineValue` **活引用**（getter 每次读最新 watch 值，
  NWLVarRefOnlineValue.cs:10-53）；监控文本格按**类型最坏位数**预留 `SizeOriginal`
  （BoxTreePainter.cs:946-954），在线时 `UpdateTextCellSize` 实测加宽
  （NWLEditor.cs:13059-13094）；每个变化的 cell 自己 `Invalidate()` **局部失效**
  （NWLEditor.cs:12815），宿主 GfxEdControl 无在线逻辑。
- **影响**：大工程监视态整帧重画（与可见性无关）；芯片溢出无类型兜底；值与几何脱钩，
  P6 命中表迁移后芯片命中仍是特例。
- **落点**：依赖 P3（布局持久化）+ P6（登记迁移）；芯片入 cell 在 P7 决策（§4-P4 已留口）。

### 2.13 G12 监控全量快照、无可见区过滤（2026-10-08 反编译复审新增）

- **现状**：`Simulate::PushMonitorValues`（simulate.cpp:235-292）200ms 全量快照
  （export.cpp:259-263 → EditorWindow.cpp:4767/9781），监视态每帧在本侧重放中间码算
  poweredAfter（261-290）——重放规模也是全模型。
- **CODESYS**：`MonitoringHelper.SetMonitoringArea(first, last)`（MonitoringHelper.cs:115-152）：
  只监控**可见网络**，区间外 `SuspendMonitoring`，入区 `ResumeMonitoring`
  （NWLEditor.cs:13448/13516/13534）。
- **影响**：在线 CPU 与工程规模线性相关；大工程在线体验差距。
- **落点**：P3 之后（需要布局缓存给出可见梯级集合）；与 G11 共用"cell↔变量"映射。

### 2.14 功能缺口 backlog（2026-10-08 反编译复审新增 · 复刻 CODESYS 目标下逐项排期）

| # | 项 | CODESYS 证据 | LadderApp 现状 | 建议落点 |
|---|---|---|---|---|
| F1 | EN=FALSE 时盒内引脚名灰显联动（`Attrs.Inactive`） | NWLEditor.cs:13201-13218 | **已落地（2026-10-08）**：判据 `BoxEnPinIsGate`（ldmicro.h，noEN 家族去掉 EN 后不算、定时器/计数器/伺服/移位不算——它们的行 0 是功能输入不是门）；`DrawInsnBox` 非能量行文本改失活灰、行 0（EN/ENO）不灰，门控与能量线同源（`LiveView`）；探针 `box_en_inactive`；**未走 G11**（直接用绘制期 `poweredBefore`，与值是否入 cell 无关） | 完成 |
| F2 | 可扩展输入（`(-` 括号 + "+" 热区加输入，ADD/MUL/MUX…） | BoxTreePainter.cs:4094-4116；NWLBoxCell.cs:203-243 | 无；喂养模式曾部分补偿其场景，P5c 退役后成**纯缺口** | P7 |
| F3 | 引脚组折叠/展开（`{attribute 'pingroup'}`） | NWLPinGroupCell.cs:111-123；BoxTreeSymbolInfoSetter.cs:228-277 | 无（仅梯级级折叠） | P7 |
| F4 | 双击监控格循环强制（BOOL 翻转 / 非 BOOL 对话框） | NWLEditor.cs:2595-2690（PrepareValue） | **已落地（2026-10-09 核验）**：`openPrepareValueDialog`（EditorWindow.cpp:5086-5107），BOOL 双击进准备值、不弹宿主对话框 | 完成 |
| F5 | 类型感知监控宽度（最坏位数预留 + 在线实测加宽） | BoxTreePainter.cs:946-954；NWLEditor.cs:13059-13094 | **已在树上（2026-10-09 核验，并行会话落码）**：`LdWorstChipChars`（draw.cpp:6128）按声明类型预留最坏位数，输入侧芯片已接（:6497-6501）；输出侧芯片未接 | 完成 |
| F6 | 并联在线求值（`__P_IN/P_OUT` 合成变量 + AND/OR 中间值缓存） | BoxTreePainter.cs:3288-3506；OnlineValuesTable | 仅 `lowestPowered` + "+" 标记（6080-6156） | P7/P8 视需要 |
| F7 | 在线更改 diff 外圈（Added/Deleted/Changed/Accepted） | NWLBoxCell.cs:176-199 | 无 | 远期 |

> 喂养模式（BOOL 形参变支路）**不在保留清单**：2026-10-08 拍板取消、按 CODESYS 语义走
> P5b"支路进引脚"；退役前的过渡语义见 §4-P5c。LadderApp 保留的优势以 §1.2 与 §6 为准
> （离屏缓冲/裁剪/位块复用、缩放与 DPI 分离、可变列宽、探针体系、更清晰的多级回退实参显示）。

---

## 3. 目标架构：映射到 LadderApp

### 3.1 三段式管线（改造后）

```
① 模型        PlcProgram / rungs[] / ElemSubckt*          ← 不动
                   ↓  （视图失效时，按梯级增量）
② 布局        LdLayout::Run(rung, metrics)                 ← 新建（唯一版面算法）
                   ├─ LdCell 列表：每符号/线段一个对象（px 几何 + paint 方法）
                   ├─ 格位表：DisplayMatrix / ColPhys 由这里产出
                   └─ 包围盒表：并联/喂养的 in/out 点与容器尺寸（P5）
                   ↓  （每帧 / 每裁剪区，只读）
③ 绘制        RenderLadder：cells 三遍分层 Below→Cell→Above  ← 改造
              PresentOverlays：覆盖层（保留，改读 cell）
```

### 3.2 新组件与文件（都挂在 ladder.dll 内）

| 文件 | 内容 | 对应 CODESYS |
|---|---|---|
| `ldmetrics.h/.cpp` | `struct LdMetrics`：字体实测 + 偶数化的全部尺寸量 | `MetricsHelper.cs` |
| `ldcell.h/.cpp` | `struct LdCell` 基类 + 子类（Contact/Coil/InsnBox/Wire/Padding/Placeholder/Comment/Header…） | `GfxCell` + `NWL*Cell` |
| `ldlayout.h/.cpp` | `LdLayout`：游标遍历 → cells + 格位表 + 命中表；`LdBounds`（P5） | `BoxTreePainter` + `Formation` |
| `draw.cpp` | 逐步收缩为"画布壳"：事件、缓冲、裁剪、覆盖层调用 | `GfxEdControl` + 交互部分 |

**刻意简化的两点**（不照抄）：
- cell 不做 CODESYS 那种**树形容器**（我们坐标已是绝对值、没有坐标继承需求）→
  **每梯级一条 flat cell 列表**即可；树只在 P5 的包围盒聚合中作为**临时**结构出现。
- 不做 `Id→Cell` 哈希表——用现成的 `ElemLeaf* → cell*` 指针映射（模型指针就是 id）。

### 3.3 关键设计决策（3 条）

1. **格（grid）保留，但降级为"编辑寻址层"**。
   编辑命令（`SelectElement(gx,gy)`/`ProbeInsertSpot`/`DragMoveSelectedElement`）吃格位语义，
   全部保留；但 `DisplayMatrix`/`ColPhys` 从"绘制副作用"改为"**布局产物**"——
   布局给每个 cell 标注它占的格，反填矩阵。**一张几何、两种消费（px 给绘制、格给编辑）**。
2. **坐标口径渐进迁移**：布局内部先沿用"字符格 + `ColStart` 换算"（像素零回归），
   cell 的 `bounds` 存 px；等全部类型迁完（P2 结束）再视需要把内部算式改成 px 直算
   （P6 之后，纯内部优化，不影响验收）。
3. **过渡期混合模式（已按此实现，档位扩为 0–3）**：`DrawElement` 的 `switch` 是天然迁移
   分界点——已迁移的元件走"布局→cell→画 cell"，未迁移的走旧代码；**整级判定、级内不混用**
   （避免落笔次序漂移）。环境变量 `LD_LAYOUT`：0=全旧路径（强制对拍用）；1=触点/线圈/占位符；
   2=+短接/断开/注释/边沿触点；3=+指令盒族（**默认档**）；并联块与 JMP/LBL/RET 族暂不迁移，
   所在梯级整级回退（`ldcell.h:60-62`、`draw.cpp:6820-6839`）。

---

## 4. 分阶段实施计划

> 每阶段的验收闸门统一为：**① 像素零回归（P7 除外）② `--shot` 探针全绿
> ③ `--selftest` OK ④ ctest 40 项不退化 ⑤ Debug+Release 双构建**。
> 探针判定口径按 `.workbuddy/memory/MEMORY.md` 的规矩：`grep -aoE "^[a-z0-9_]+: (PASS|FAIL)"`
> + `sort -u` 后跟基线 join diff，**别看单次运行的总红数**（存在已知抖动项）。

### P0 基线冻结 + 像素回归工具（小）

- 跑 3 份 `--shot`（demo 工程 + complex_line 夹具 + 任一真实工程）归档 golden：
  `<outDir>/*.png` + 规范化探针日志。
- 新写 `test/tools/pixel_diff.py`（Pillow 已装在
  `~/.workbuddy/binaries/python/envs/default`）：输出 diff 像素数、bbox、热力图。
- 归档到 `artifacts/baseline/2026-10-08/`（artifacts 已被 gitignore，不污染仓库）。
- **验收**：任意两次 shot 能出可复核的 diff 报告；基线归档完成。
- **说明**：没有这一步，后面每一步"看不见悄悄变了什么"，整个计划失去安全网。

### P1 度量集中 `LdMetrics`（小）【✅ 完成 2026-10-08：常量收拢 + static_assert 锁定；字体实测只诊断不生效（`ldmetrics.h:55-59`），生效接管留 P7】

- 把 `FONT_WIDTH/FONT_HEIGHT/POS_WIDTH/POS_HEIGHT/X_PADDING/Y_PADDING/INSN_PIN_PITCH` 族
  收进 `LdMetrics` 结构；初值 = 现值（先保证逐字段相等，加一条 `--shot` 探针
  `metrics_match_consts` 断言）。
- 再补"字体实测"通道：`QFontMetrics::horizontalAdvance("0")`/`height()` 推导，
  与常量不一致时**报诊断不出错**（供后续换字体用）。
- 全部绘制/布局代码改读 `m_metrics`（机械替换，可分批）。
- **验收**：diff=0；`metrics_match_consts` PASS。
- **回退**：纯搬家，无回退风险。

### P2 布局/落笔分离（大 · 核心）【✅ 已落地至默认档 4（2026-10-08）：批 1–4 全迁（批 4 并联容器随 P5a 完成）】

- 新建 `ldcell.h/.cpp`（先做一个 `LdCell` 基类 + `paintBelow/Cell/Above` 三个虚方法 +
  `bounds/gx/gy/owner` 字段）与 `ldlayout.h/.cpp`（`LayoutResult`）+ 布局入口。
- **按元件类型逐类迁移**（每类两步走：布局半程产出 cell + 登记；落笔半程画 cell）：
  1. `ELEM_PLACEHOLDER / ELEM_CONTACTS / ELEM_COIL`（含取反/边沿/选中带）；
  2. `ELEM_SHORT / ELEM_OPEN / ELEM_COMMENT / ELEM_LBL / ELEM_JMP / ELEM_RET`；
  3. `ELEM_*` 指令盒族（`DrawInsnBox` 整段搬迁 + `InsnBox*` 算式归一）；
  4. 并联容器（等 P5；先维持旧路径）。
- 每迁一类：该类出现的全部 shot 做 `pixel_diff.py`，探针全绿后进下一类。
- `DrawElement` 收缩为"分发器 + 混合模式兜底"；登记调用（`NoteWireSpan` 等）**移进布局半程**。
- **验收**：迁移清单全绿后，`DrawLeafBody`/`DrawInsnBox`/`DrawEndOfLine` 只剩落笔职责或消失；
  `LD_LAYOUT=0`（旧）与 `=1`（新）对拍 diff=0。
- **风险与对策**：这是"心脏手术"。对策 = 类型粒度小步走 + 混合模式 + 每步 diff；
  真正出问题最多一步退回上一类。

### P3 布局持久化 + 增量重建（中）【✅ 完成 2026-10-08：LdRungLayout 按梯级缓存（键=指针+LayoutEpoch）；MarkContentDirty 标脏。纪元已含内容指纹 m_frameFingerprint（见 P5 记录）】

- `LayoutResult` 按梯级缓存（键：`_plc->rungs[i]` 指针 + 内容指纹）；`MarkContentDirty()`
  改为"标脏"而非"整清"；模型变更经 `CHANGING_PROGRAM` 前后指纹定位受影响梯级。
- 绘制/命中只读缓存；`walkAll` 的整清 9 张表逻辑退役（表随布局缓存走）。
- **验收**：complex_line（82 格）滚动/悬停/编辑的响应不退化；diff=0。
- **收益**：重绘不再 O(模型)；"重建时机"从一个布尔变成脏集，顺带干掉 2.3 的一批悬垂状态。
- **补丁（2026-10-10）：缓存键还须含"结构世代"** —— 装载（`LoadProjectFromBuffer`
  → `FreeEntireProgram`）与撤销换栈（`PopProgramStack`）会释放并重建**全部**节点，
  而分配器常把同尺寸的块复用回**同一地址**：此时 `LdRungLayout::key`（rung 指针比较）
  与内容深度指纹都会"看起来没变"，缓存被误命中，落笔期 `PaintCell` 解引用的是悬垂的
  `cell.leaf` / `cell.parallel`（读到堆上他人数据里"看起来合理"的 count/载荷），
  落笔重算的 `LdBuildBounds` 与布局期 `cell.par` 不一致 —— `--shot` 的 `ld_layout_active`
  报 `advMismatch`（点名 `which=0x03`，实测约 10% 偶发；**改动前基线 `shot_base22` 亦现**）。
  修法：`Circuit::_structGen` 在上述两处自增，`DrawWidget::LayoutEpoch()` 混入
  `StructGen()` —— 一次整批重建只作废一次全部布局缓存，其余编辑仍走逐梯级深度指纹。

### P4 三层绘制（中）【✅ 完成 2026-10-08：PaintRungLayout 对每梯级 cells 跑三遍 Below→Cell→Above；能量预推 LdPowAfterCell 按层取用】

- `RenderLadder` 对每梯级 cells 跑三遍（Below/Cell/Above）；把现有特例层序映射进去：
  - Below：复接竖线/贯通导线（可选中线之下的层）；
  - Cell：符号本体 + 引线；
  - Above：装饰（取反/边沿/S-R）、插入锚点、选中带、diff 标记（将来）。
- 芯片（`DrawValueChips`）**暂时留在覆盖层**（它是在线态不是内容），P7 再视需要入 cell。
- **验收**：diff=0；若映射中发现"旧层序本身是 bug"（例如某扫描线盖符号），单独记录为
  有意变更并出对照图。

### P5 包围盒树 + 支路进引脚 + 喂养模式退役（大 · 2026-10-08 重新定义）【P5a ✅ 完成并验证（LdBounds/LdBuildBounds/LdAllocFeedLanes + 双算对拍全零）；P5b/P5c 未实施（模型层+产码级改动，需专项迁移器，另行排期）】

> **拍板（2026-10-08）：取消喂养模式（BOOL 形参变支路），按 CODESYS 语义复刻**——
> 支路经并联结构汇流后水平接入指令盒的**目标引脚行**；不再把形参改写成 `$wf_` 临时位。
> LadderApp 的既有优势全部保留（§1.2 除喂养模式行、§6），不随本项退役。
> 分三步：**替代品先落地，旧机制后删除**。

**P5a 包围盒树收编并联特例（原 P5 主体）**

- 新建 `LdBounds`（`{ QRectF box; QPointF in, out; enum {Atom, AND, OR} }`）：
  布局过程中临时构建，容器几何由子树推出——**复接竖线长度 = 首末支绝对 Y 之差**
  （CODESYS BoxTreePainter.cs:3361-3362 同一原理；大括号观感仍属 P7，可选）。
- 依次替换：并联块宽高（5709-5710）、补格把手（5654-5674）、收线定长（5676-5693）；
  车道行分配（5577-5602）随 P5c 一并删除。
- `m_feedLaneBase`/`bandNextC` 中"由 bounds 可推出"的部分退役。
- **验收**：`wire_*`/并联相关 shot 全部 diff=0。

**P5b 支路进引脚（CODESYS 语义，喂养模式的替代品）**

- **模型**：`ELEM_PARALLEL_SUBCKT` 增加可选"目标引脚"描述（目标盒叶指针 + 引脚行号），
  缺省 = 现行为（能量级汇流）；序列化前向兼容（字段缺失按现行为读）。CODESYS 用
  demux 对（同 VarId 配对，BranchExplorer.cs:71-83）表达同一件事，这里用显式目标字段，
  少一层间接，命中/撤销都不需要新对象。
- **布局/绘制**：支路能量线水平接入目标引脚行（对照 CODESYS "盒/分支输入行 +=
  _rect.Height"，BoxTreePainter.cs:4916-4917/5183-5184）；汇流点几何由 P5a bounds 推出。
- **编辑**：选中指令盒 BOOL 形参引脚 → 加触点 → 生成"目标引脚 = 该引脚"的并联支路
  （原样替代 Ctrl+K 变 `$wf_` 的路径）；**产码**按"支路 OR 后写引脚"对齐现有
  `INT_SET_BIT parThis` 语义（circuit/intcode 侧，红线 1 的唯一例外区）。
- **验收**：新增 `feedpin_*` 探针族（覆盖现 `feed_*` 的等价场景 + 引脚汇流新场景）；
  原 `feed_*` 探针保留至 P5c 结束。

**P5c 喂养模式退役（冻结 → 迁移 → 删除）**

1. **入口冻结（先行小步，可单独交付）**：拦截"加触点变 `$wf_`"的插入路径
   （`IsParallelFeedMode` 的插入侧调用点 circuit.cpp:271/286/1528），存量照常打开/绘制/产码；
2. **模型迁移**：打开旧工程时把 `$wf_<键>_<形参>` 实参 + 喂养腿一次性、幂等地转换为
   P5b 的目标引脚支路（转换后保存即新格式；迁移器先于删除落地）；
3. **删除**：`BoxFedInputs`/`BoxHasFedInputs`/`IsParallelFeedMode`/`BoxBitInputPins`
   （ldmicro.h:897-1070）、绘制侧车道/补格/`NoteFeedLeg`/`FeedLegAt`/`FeedLegPhantomCellAt`
   （draw.cpp:2304-2312、2743-2850、5876-6073；drawwindow.h:341-399）、产码 `$wf_` 路径
   （intcode/simulate 位路由）、`feed_*` 探针按"增新废旧"退役（§5 红线 2）。

- **验收**：P5a/P5b 每步 diff=0；P5c 迁移前后**产码逐字节一致**（intcode 输出对比），
  `feedpin_*` 全绿。
- **风险**：行为最敏感的区域（喂养语义与产码对齐）。对策不变：先"新旧双算对拍"
  （bounds 算一遍、旧算法算一遍，不一致打诊断，`LD_BOUNDS` 开关已在 `ldcell.h:63-64`），
  全对拍通过后再切换；删除永远排在替代品与迁移器之后。

**P5b/P5c 实施设计（2026-10-08 晚复审：喂养链路逐点阅读结论，施工照此走）**

原计划的模型草图（"目标盒叶指针 + 引脚行号"）经逐点阅读后有**三条事实修正**，直接决定
迁移器形状：

1. **状态在引脚、不在结构。** CODESYS 的"支路进引脚"标志是 **pin 自身**的
   `ConnectedToBranch`（BoxTreePainter.cs:4881/4896 读它决定行高与汇流格），所以"只有
   叶子、拿不到父并联"的代码路径也能答出"这个引脚被支路喂着"。LadderApp 现在靠引脚字段
   里的 `$wf_` 字符串当这个标志（`BoxNameIsWf`，ldmicro.h:801-804）。换血时**必须**在
   叶子侧留等价判据，否则这批"仅叶子语境"的调用点全要改签名：
   `InsnBoxSpec` 的 `$wf_` 过滤（draw.cpp:5067/5343-5448）、实参方块/引脚引线登记
   （5444-5449）、`StCallMappingActual`、`StCallOutConnActual`。→ 落地取
   "**结构字段（并联侧）+ 引脚字段留名（叶子侧）**"双载体：结构是权威（腿序↔引脚），
   字段里的名字只服务产码与叶子侧判据；`$wf_` 前缀的"协议义"到 B3 再谈去留。
2. **引脚行号不是模型层可推的量。** ST_CALL 的引脚表来自 EditorServices 注入的 POU
   目录（draw.cpp:4301-4307）——`ladder.dll` 的模型层**没有目录**，无法独立把形参名换算成
   行号。原生盒（RS/RES/MOVE/…）行号可由 `BoxBitInputPins` 独立推出。→ 迁移/适配对两类
   分开：原生盒即时换算；ST_CALL 存形参名，行号留到视图侧（B2 首次查询时补写）。
3. **临时位名的存放**。产码读的就是引脚字段里的 `$wf_<键>_<形参>` 名。字段清空后：
   (a) 产码期生成（省存储；IR 临时位名会变，验收改为"归一化后一致"）；(b) 随并联结构存
   （`feedVar[16][26]` ≈ 416B/并联，保逐字节一致）。**取 (a)**：临时位是纯内部量，
   名字只在本轮 IR 内存活，无跨会话引用者（watch/强制看不到；simulate 的位登记扫的是同一
   份 IR）。红线 1 的"逐字节一致"相应细化为"IR 归一化一致 + 行为等价"。

分三轮（每轮独立可交付、可回退）：

| 轮 | 内容 | 改动点 | 验收 |
|---|---|---|---|
| **B1** | 模型+序列化+适配器，**行为零变化**（纯加法） | `ElemSubcktParallel` 加 `feedLegs`+`feedPin[16]`（`AllocSubcktParallel` 显式清零——malloc 坑）；`SaveElemToBuffer` 并联分支（circuit.cpp:5963-5986）稀疏写 `"Feed"`；`LoadParallelFromBuffer`（4499-4530）读回；`LdFeedPinsOf()` 唯一查询口（有结构用结构、无结构从 `$wf_` 派生） | 老工程打开即派生；存读往返幂等；旧路径仍权威、像素/探针 diff=0；新探针 `feedpin_model`（结构↔派生一致 + 幂等） |
| **B2** | 换读侧消费点 | 绘制腿→行（draw.cpp:6256-6355 区）、产码引脚路由（intcode 喂养分支）、编辑四处（`FedPinRowAt`/`UnfeedPinForRemovedLeg`/`AddBoxInputBranch`/`AddStCallInputBranch`）全改走 `LdFeedPinsOf()`；创建的并行实例改写新结构 | `feed_*` 与 `feedpin_*` 等价对拍；diff=0；IR 归一化一致 |
| **B3** | 退役（= P5c 原样执行） | 删 `BoxFedInputs`/喂养面 `BoxBitInputPins`/车道/`FeedLeg` 全家/`$wf_` 键分配与 `$wf_` 前缀判据；`feed_*` 探针"增新废旧"退 | 新旧探针对照表 + `feedpin_*` 全覆盖证明；迁移前后产码对照 |

**B1 施工清单（下一轮可直接照做）**：`ldmicro.h`（`LD_FEED_MAX_LEGS`/字段/`BoxNameIsWf`
 不动）、`circuit.cpp`（Alloc 清零、存/读 `"Feed"`、迁移入口放在 `LoadProjectFromBuffer`
 出口，原生盒即时迁移、ST_CALL 留视图侧）、`ldcell`/`export`（`feedpin_model` 诊断计数按
 F1 计数器的同款模式挂 `LdLayoutGetStats` 或新出口）。**B1 不碰任何消费点。**

#### B1 落地记录（2026-10-08，已验收）

落地内容：`ldmicro.h`（`LD_FEED_MAX_LEGS=16` + `ElemFeedPin{row,formal[128]}` +
`ElemSubcktParallel.feedLegs/feedPin[]` + 查询口 `LdFeedPinsOf()` + `LdFeedPinsSync()`）；
`circuit.cpp`（`AllocSubcktParallel` 全量 `memset`、`DeepCopy` 跟抄镜像、`LoadParallelFromBuffer`
读稀疏 `"Feed"`、`SaveElemToBuffer` 稀疏写 `"Feed"`、`LoadProjectFromBuffer` 出口逐梯级
`LdFeedPinsSync`、G6 重针路径同步）；`main.cpp` 新探针 `feedpin_model`（机制表 8/8）。

验收（Debug/Release 双构建 + 双 selftest OK）：
- `feedpin_model: PASS (机制表=8/8 老档派生=1 新档透传=1 往返幂等=1)`。
- 探针判定集 vs F1 基线：**零状态变化**（现 4 条 FAIL ⊂ 基线 5 条，唯一翻转项
  `box_input_value_chip` 属既有抖动项；新增项只有 `feedpin_model`）。
- 全量像素：同一二进制两轮运行**自抖动**就有 37 张差异 + 7 张尺寸不一致 —— 该夹具的
  像素级 diff 只能按集合差判读；集合差后仅 4 张候选，其中 3 张已定性（`dlg_contacts`
  光标闪烁、`members_tree` 焦点高亮、`stcall_out_conn` 历史翻转项），余 1 张
  `tab0_Main` 呈"RS 盒 NoEN/喂养行错位"态，属 `rs_no_en` 抖动族，且 `draw.cpp` 两版
  逐字节相同、B1 全部字段**无任何消费点读取**（`UnfeedPinForRemovedLeg` 走 `FedPinRowAt`
  派生、绘制走 `m_feedLegs`）→ 判定为并发写入/夹具状态抖动，非 B1 回归。

**坑（本轮踩实）**：`sizeof(Circuit)` = **8.90MB**（装着显示矩阵），`sizeof(PlcProgram)` = 69KB。
夹具里把 `Circuit` 当局部量 → `--shot` 主函数单帧 9.00MB → 1MB 默认栈下**进函数即
0xC00000FD**（零输出、日志被吞）。诊断链：事件日志异常码 → `cdb -y <本地符号> -z` 定位
符号/序言 → PE 头 `SizeOfStackReserve` 与序言 `mov eax, imm32` 读帧大小 → `?? sizeof(T)`。
修法：探针里的 `scratchCir` 改 `static`（勿用 `/STACK` 兜底掩盖）。另记 `ElemSubcktParallel`
 因 `feedPin[16]` 由 4.10KB 涨到 6.07KB（+2116B/节点，堆，B3 可再收）。

**B2/B3 引用复核（2026-10-08，B1 落地后）**：喂养侧锚点函数**未变**、行号整体漂移，
下一轮按这些新行号动手：`IsParallelFeedMode` 调用点 `circuit.cpp:276/291/1558/1614/1709`、
`FedPinRowAt` 定义 `1515`（B2 要换掉它）、`BoxFedInputs` 消费点 `1112-1113`、
`LdFeedPinsSync` 另两处同步点 `circuit.cpp:1688`（G6 重针）与 `5941-5942`（装载出口）。



### P6 命中/格位表由布局产（中）【自检已挂：LdCellMatrixCheck 随 --shot 输出（checked=21/22 mismatch=0）；9 张表的全量换血未做（不动登记通路的保守路线）】

- `DisplayMatrix`/`DisplayMatrixWhich`/`ColPhys` 由 `LayoutResult` 反填（`CommitRungColMap`
  退役）；9 张表全部成为布局产物，清空/重建跟随布局缓存。
- 删除 `m_ghostDraw` 守卫与尺寸回滚（幽灵改为"临时布局片段"，画完即弃、天然不登记）。
- `ApplyPendingSelection` 的"等下一帧"语义保留（它是"布局未发生"的表述，改造后等价于
  "布局触发了再选中"）。
- **验收**：`wire_select`/`wire_sel_stale_clear`/`feed` 族探针全绿；用户实测过的
  "点线闪退"路径加一条回归探针。
- **收益**：G3 闭档。交互不再依赖"上一帧画过"。

### P7 观感对齐（可选 · 独立于架构）【✅ 2026-10-09：两项落地 + 两项决策归档，记录见下】

按 2.11 表逐项做，每项单独开关 + 对照图：大括号并联 / 字符版装饰 / 字体驱动行高 /
在线值入 cell。**建议**：架构（P0-P6）先行落地并稳定一个版本后再做，避免"架构+观感"
两笔账混在一起对账。

**落地记录（2026-10-09）**：

- **P7-1 并联复接竖线 ✅**：`LD_BRACE`。CODESYS `Visit(IBoxTreeParallel)` 左右各一枚
  `NWLBraceConnectorCell`（宽 2px），档位 `Doubled = UseParallelLines(ibtp)`
  （`BoxTreePainter.cs:3236-3248`：`!_bAlwaysSingleBranchLines && Mode != 0`）——触点/
  普通并联是 OR（`Mode == 0`）⇒ **单线**，box 并联（SCE，`Mode != 0`）才双线；OEM
  "NWL/AlwaysSingleBranchLines" 强制单线。**默认档 10-08 曾为 0、10-09 被 A-1 放开为 1、
  10-10 按用户实机截图裁决改回 `0`＝单线档**（"垂直并行线是一条线"；A-1 的"默认 1"
  漏读了 `Mode == 0` 分支）；双线档保留为 `LD_BRACE=1` 观察档（供未来 SCE 形态并联）。
  实现：单线档＝复接主线一根 `VerticalWire`（跨度＝首行中线→末行中线，即组高；离线
  1px/在线 3px 由 `StrokeWireLine` 按导线色自动分档）；双线档另加副线左移 2px + 顶/底
  收口成"[" + 带电实心填充（FillRectangle 档）；左右两处对称，纯画线、不登记命中
  （与 `VerticalWire` 同口径，交互零影响）。并联块贴左母线时左侧照旧不画（母线已连通）。
- **P7-2 触点单字符装饰 ✅**：`LD_CONTACT_CHAR=1`（默认 0）。CODESYS `NWLContactCell`
  修饰符 = 单字符 `DrawString` 居中（Negation2→'/'、Rtrig→'P'、Ftrig→'N'、Set2→'S'、
  Reset→'R'）。实现：取反触点从斜线 `DrawLineF` 改走 P/N 同一条 `DrawBoxMark("/")`
  路径（仿真/非仿真态统一）；边沿触点原本就是 P/N 字符，不动；取反线圈不在本项口径。
- **P7-3 字体驱动行高 → 决策：转独立轮次，本轮不做**。理由：实测失配（13 vs 16）一旦
  生效＝全局行距变更——`FONT_HEIGHT` 仅 draw.cpp 就 100+ 处参与 char→px 换算与命中
  反解，全量生效动每一行像素，是 P1 预留的"全部调用点改读 `m_metrics`（机械替换，
  可分批）"工程，不是观感开关装得下的；开关 seam（`LdMetricsActive()`）已在，但
  零消费点下落开关＝死代码＋假对照图。
- **P7-4 在线值入 cell → 决策：保持覆盖层芯片**。CODESYS 参照事实：`NWLContactCell`
  把**状态配色**画进 cell（`_online` 值驱动描边 1↔3px、蓝/黑/灰），但**值文本**仍是
  独立的 `monitoringTextCell` 悬浮在操作数上方并 union 进布局 bounds——与我们的
  覆盖层芯片同构。"状态入 cell + 局部失效"＝G11（§2.12），按本规划建议排在架构
  收尾之后，不与观感轮混账。芯片宽度类型兜底无需另动（双方都是按实测文本量宽）。
- **验证（10-09，Release，二进制 10:30，新鲜度 DLL > 源码）**：构建 exit=0；`--selftest`
  两遍 OK；默认关双轮 65 探针仅 1 处相邻翻转（`box_bool_to_wire_pinwire`，抖动）；开关开
  vs 默认关探针 0 回归 / 0 消失 / 0 新增；对照图
  `artifacts/p7_zoom_{a1,b}_brace.png`（单竖线+斜线 → 双线括号+"/"字符）。
  默认关像素零回归为结构性保证（新绘制调用全部在 env 门控内，默认 0 时调用序列
  与 P6 逐条相同）。
- **验证（10-10，默认档 1→0 复验，Debug + Release 各一轮 `--shot`）**：probe_diff.py
  join 判定全部 PASS（0 回归 / 0 消失 / 0 新增 / 0 集合变化；Debug brace1/brace2、Release
  默认档 对基线 tc3 均逐项一致）。像素差**有且仅有**副线及其收口被删——典型
  `bbox=(247,y,248,y+70) ndiff=70`；`f6_parallel_online.png` bbox=(247,4303,248,4373)；
  Release 默认档与 Debug brace1（默认 0）`f6` **像素逐位相同（ndiff=0）**＝Release 行为
  与 Debug 一致；`LD_BRACE=1` 轮 `f6` 与基线 tc3 同（副线仍在）＝双线档仍可达、只差这
  一条副线。对照图 `artifacts/p7_zoom_c{1,2,3}_brace_single_*.png`（旧＝双竖线，新＝单竖线）。
  注：首轮 brace0 因构建失败未部署新 DLL 而"零差异"（假绿，已剔除）；`ld_layout_active`/
  `rs_no_en_ir` 判红与 `rs_noen_after_contact` 红波浪抖动系并行会话/已知异步推送所致，
  双档同现，与本项无关（待并行会话收工后复看）。

### 4-P7 附：监控管线廉价半步（G11 条件 emit + G12 可见区过滤）—— 2026-10-09

两刀都不动架构（覆盖层芯片保留、全模型重放保留），只砍"值没变也整帧作废重画"
与"隐藏页也全模型重放"两笔纯浪费：

- **G11 条件 emit（simulate.cpp `PushMonitorValues`）**：原实现每拍无条件
  `emit Update()`（→ `DrawWidget::repaint()` ＝ MarkContentDirty + 同步全绘 +
  指纹/布局/矩阵重建，200ms×每页常态）。改为带电外观（重放逐 Op 差分）或芯片
  文本（`_monitorText` 快照）有变才 emit；首次进入监视与中间码重建的置位在
  重放前收编（`changed = _needRedraw; _needRedraw = FALSEQ`，
  SimulateOneCycle 同款），四条 emit 路径（首进/值变/码重建/文本变）全覆盖，
  无变拍零开销。
- **G12 可见区过滤（EditorWindow.cpp 两处推送点）**：`onMonitorVars` 与本机
  调试链的快照只灌**当前可见** LD 页（`currentPouName()`），隐藏页不再全模型
  重放中间码 —— CODESYS 同口径（MonitoringHelper.SetMonitoringArea 只监控
  可见网络，区间外 SuspendMonitoring）。切回某页时下一拍（200ms）快照自然补上
  （该页 `_monitorActive` 未激活 → 走首进路径必 emit，首显不饿死）；
  **断开（空帧）仍逐页广播清**，留监视态的页切回不会显示过期值。
- **验证（Release，DLL 11:27 > 源码）**：构建 exit=0；selftest 两遍 OK；
  双轮 65 探针 A↔B 仅 `box_bool_to_wire_pinwire` 相邻翻转（已知抖动项），
  0 消失 / 0 新增；判定集合 vs §10 稳定集合差异全归因：`g6_pin_repin`
  FAIL→PASS（并行会话在途改善）、`dlg_stcall`/`dlg_contacts`/`dialog_layout`
  新增 FAIL（并行会话对话框布局在途，P7 像素归档已有 dlg_contacts 桶记录，
  与监控推送路径无交集）。
- **G11 真·局部失效（状态入 cell + `cell.Invalidate()`）不在本半步**：需要
  "cell↔变量"活引用映射，等架构收尾后独立轮次（§2.12 落点不变，F5 类型感知
  宽度届时并入）。

### 4-监控管线（续）：G11 真·局部失效（监视帧轻路径 + 脏槽位挖除）—— 2026-10-09

上一节"真·局部失效"的落地形态与 CODESYS 不同：不把状态搬进 cell，而是把
"监视帧"从"内容编辑帧"里拆出来 —— 模型没动时内容版本/布局纪元/显示矩阵/
选中态全部原地不动，只按 Simulate 的差分台账挖掉受影响的缓冲有效区：

- **差分台账（simulate.h/.cpp）**：`SimState` 差分点（`SetLeafState` 两分支、
  `$rung_top` NODE_STATE —— `&rungPowered[i]` 梯级门控与叶子走同一机制）收集
  **脏槽位指针** `std::set<BOOL*>`（`&leaf->poweredAfter` / `&rungPowered[i]`）；
  值/文本变化（SET_VARIABLE 族、math 族、首进监视、中间码重建、清监视、
  强制标记）置 `_varDirty`（定位不到元件，退全可见重画）。11 处 `_needRedraw`
  站点全部配对，`Update()` 接收方消费后 `ClearMonitorDirt`。
- **`DrawWidget::MonitorRepaint`（drawwindow.h/draw.cpp）**：varDirty 或脏槽位
  对不上登记叶 → 清 `m_bufValid`（可见区整体重画）；否则扫显示矩阵把脏槽位
  定位到元件格矩形（并集 + 1.5 格横向/1 行纵向余量，覆盖跨格线段/母线引入段/
  框外芯片），从缓冲有效区挖除 → `QWidget::repaint()` 同步直绘。paintEvent 的
  部分重绘机制（need = exposed − m_bufValid + 前瞻余量 + 登记表截断恢复）自然
  接管，缓冲部分有效性是现成的 —— 这就是"cell.Invalidate()"在缓冲架构下的
  等价物。同步直绘绕开 UpdateRequest 兜底（那条路会 bump 内容版本）。
- **指纹去 `rungPowered`**：带电翻转改由 MonitorRepaint 挖除接管。留在指纹里
  会让布局纪元随每次带电翻转搅动（布局几何不依赖带电态）—— 这是监视帧全部
  梯级布局重建的根子。
- **接线（maincontrols.cpp）**：`Simulate::Update` lambda 改走 MonitorRepaint，
  不再 `MarkContentDirty` —— 顺带修掉监视帧清掉用户走线/引脚选中的旧疣
  （MarkContentDirty 的清选中是给"模型重建防悬垂"用的，监视帧模型没动）。
- **收益**：监视/本地仿真帧从"版本 bump → 纪元失配全梯级布局重建 + 矩阵
  walkAll + 全可见重绘 + 清选中"降为——纯带电帧 O(脏元件)、值/文本帧
  O(可见)，两者都免去 O(模型) 重建。
- **验证状态**：落码完成后统一验证被并行会话 ladder WIP 阻塞（circuit.cpp/
  draw.cpp 在途编译不过；本轮 5 文件零 error 已由首轮编译证明）。自动验证链
  在后台重试（构建 → selftest×2 → shot×2），数字待补。

---

## 5. 红线与不变量（每阶段都必须守住）

1. **模型层接口零改动（P5b/P5c 是唯一例外）**：`circuit.cpp`/`intcode.cpp`/`simulate.cpp` 的
   公开方法签名、撤销语义不变；序列化只允许**前向兼容增量**（新增可选字段 + `$wf_` 迁移），
   旧工程必须可读、转换幂等、迁移前后产码逐字节一致。
2. **探针语义只增不改（P5c 例外走"增新废旧"）**：`--shot` 探针 LABEL 不变；新增探针用新名字。
   `feed_*` 探针族随 P5c 退役，退役提交必须附新旧探针对照表并证明 `feedpin_*` 已全覆盖。
3. **性能不退化**：complex_line 82 格工程的编辑响应、滚动、缩放在每阶段跑一次主观 + 客观对比；
   离屏缓冲/裁剪/缩放三件家底不许在改造中丢掉（它们是现有优势）。
4. **已知坑清单照常生效**（来自项目记忆）：
   - `DrawWidget::repaint()/update()` 是非虚覆盖，经 `QWidget*` 调用绕不过 `MarkContentDirty`；
   - `QEvent::UpdateRequest` 不得升级为 `MarkContentDirty`（会清掉引脚/走线选中）；
   - `AllocLeaf()` 是 malloc，类内初始化器不跑；幽灵/临时叶的每个分配点必须显式赋值；
   - `--shot` 有已知抖动项，判定用 join diff 而非单次红数。
5. **构建/部署链**：构建前 `unset http_proxy https_proxy HTTP_PROXY HTTPS_PROXY`；
   收尾必出 Release（用户实跑 Release）；确认 `ladderEditor.exe` 没有在运行（文件占用）。

---

## 6. 明确不抄 CODESYS 的部分

| CODESYS 的做法 | 为什么不抄 |
|---|---|
| `BoxTreePainter` 巨类（5581 行、80+ 字段、跨递归隐式状态） | 20 年堆叠的产物；我们新建布局器按"纯函数出结果"写 |
| `PaintObjects` 全局静态 Pen/Brush 缓存（无锁无淘汰） | Qt 用 `QPen/QBrush` 值语义 + `QPixmapCache` |
| 触点/线圈同类 + `Coil` 布尔位 | 我们已有独立绘制分支，保持清晰 |
| 单字符 `Modifier` 驱动全部装饰 | LadderApp 装饰语义更丰富（取反圈/沿三角），保持现有 |
| 每帧整树三遍（无缓冲） | 我们的离屏缓冲 + 裁剪 + 位块复用更先进，保留 |

---

## 7. 收益清单（做完得到什么）

1. **BUG 面**：G2/G3/G9 三个高发区闭档——版面唯一化、命中时机确定化、并联特例收编；
   G11/G12 闭档后监视态从"整帧重画 + 全量快照"变为"局部失效 + 可见区监控"。
2. **性能结构**：重绘从 O(模型) 变 O(脏梯级)；缓冲命中率更高（布局不变则几何不变）。
3. **可扩展**：
   - FBD 统一布局层（现在 `editor/FbdEditor.cpp` 是独立的 QGraphicsView 实现，
     CODESYS 里 LD/FBD 同内核；新布局层应设计成"几何原语可复用"，不急于合并）；
   - PLCopen/导出需要的"LD 自动布局器"（OOP 计划里的明确缺口）自然获得；
   - 打印/缩略图/放大镜复用（CODESYS `GfxEdPrint` 模式）。
4. **可维护**：draw.cpp 7456 行收缩为画布壳 + cell/布局两个新文件；"三处同源"注释消失。

---

## 8. 依赖与规模（定性）

```
P0 ─▶ P1 ─┬▶ P2 ─┬▶ P3 ─▶ P4 ──┐
          │      └▶ P6 ◀───────┘   （P6 依赖 P3 的缓存）
          └▶ P5（a 并联收编 / b 支路进引脚 / c 喂养退役，可与 P3/P4 并行，但必须在 P2 之后）
P7 独立，建议最后。
```

| 阶段 | 规模 | 风险 | 说明 |
|---|---|---|---|
| P0 | 小 | 低 | 纯新增工具与归档 |
| P1 | 小 | 低 | 机械替换 + 一条探针 |
| P2 | **大** | 中 | 核心手术；按元件类型分 4 批小步走 |
| P3 | 中 | 中 | 缓存与脏集；涉及 `MarkContentDirty` 语义 |
| P4 | 中 | 低 | 层序映射要逐项验证 |
| P5 | **大** | 中-高 | 拆 a/b/c：a 并联收编、b 支路进引脚（替代品）、c 喂养退役（冻结→迁移→删除）；"新旧双算对拍"降险不变 |
| P6 | 中 | 中 | 退役守卫/双簿记；加回归探针 |
| P7 | 中 | 低 | 观感项，各项独立 |

**建议的最小可用切分**：P0+P1+P2 到手后，G2/G4 已闭档（版面唯一化、几何对象化），
此时可以停下来评估再继续 P3–P6。**如果只能投一次**：P0→P1→P2 优先。

---

## 9. 决策点

1. **范围**：只做架构（P0–P6），还是连观感对齐（P7，大括号并联等）一起？——**待定**
2. **节奏**：一次做到 P6，还是按"P0–P2 交付 → 评估 → 继续"两段走？——P0–P2 已推进（§0.1）
3. **并联/喂养（P5）**：✅ **已拍板（2026-10-08）**——总目标复刻 CODESYS，**取消喂养模式**，
   P5 重新定义为"包围盒树 + 支路进引脚 + 喂养退役"三步（§4-P5）；LadderApp 既有优势保留。
4. **FBD/离线布局**：新布局层要不要预留 `ieccore::FbdGraph` 的复用接口（设计成本 +10%，
   给未来统一 UI 留门）？
5. **`selectedState` 搬迁（G8）**：纳入本轮还是另立？（涉及序列化的兼容处理）

---

*本文为规划文档；所有行号引用基于 2026-10-08 工作树（HEAD b6457ac + 未提交改动）。
2026-10-08 复审：依据 `.workbuddy/tmp/codesys-re` 反编译源码补充 G11/G12 与 §2.14 功能缺口
backlog；拍板 P5 重新定义（取消喂养模式、支路进引脚、复刻 CODESYS）；进度快照见 §0.1。*

---

## 10. P5c + B3 落地记录（2026-10-09）

**口径**：喂养关系只剩一处权威 —— 并联结构 `ElemSubcktParallel::feedPin`（腿 k ↔ 第 k 条
记录）。`$wf_` 文本协议面退役，只在**装载出口**留一个迁移器读老档字段；新支路不再往引脚
字段/mapping 写任何名字，"字段空着"＝这条输入被连线喂着，内部位名由产码期合成。

**改动面**

| 文件 | 内容 |
|---|---|
| `third_party/ladder/ldmicro.h` | `LdFeedPinsOf`（唯一查询口：结构优先，结构空才回落 `$wf_` 派生 —— 只服务迁移与中间态）/ `LdFeedPinIsFedIn` / `LdFeedPinOperand`（引脚的"值所在"）/ `LdFeedPinsSync`（装载折叠，幂等）/ `IsParallelFeedMode`（判据只剩结构） |
| `third_party/ladder/circuit.cpp` | `AddBoxInputBranch`（实参搬进支路首触点、引脚字段清空、记录按行号插到对应槽）/ `UnfeedPinForRemovedLeg`（摘腿把实参写回引脚并摘记录）/ `MoveBoxInputFeed`（源脚清空、目标脚接管，记录随腿搬）/ `BoxPinIsFed`（视图/创建共用问法） |
| `third_party/ladder/intcode.cpp` | 喂养上下文 `s_feedEmit`（static；腿 m → 引脚 m 的内部位名，存量名字优先、空字段现合成 `GenSymFeedPin`）；分支结果 `INT_COPY_BIT_TO_BIT` 写进同一个名字，盒体最后发射 |
| `third_party/ladder/draw.cpp` / `drawwindow.h` | 绘制与命中改读结构（引脚行是否被喂），不再看字段文本 |

**落地后靠探针抓出并修掉的三处**

1. `LdFeedPinIsFedIn` 原来把"行号"和"形参名"两键**取并**：noEN 摆法把首个 BOOL 引脚顶到
   行 0 后，RESET 的显示行号正好等于常态 SET 的行号 —— "这条输入已经喂过了"误判，合法的
   喂养被拒、绘制把两条引脚都当成接线。改法：两边都给得出行号时**只用行号**，形参名只在
   记录没有行号（ST_CALL）或调用方给不出行号时兜底。
2. `AddBoxInputBranch` 的"已喂"检查直接把盒子的**直接父并联**当喂养并联：普通并联（盒只是
   某一腿）也能拿自己的记录冒充。改法：`IsParallelFeedMode` 确认"这个盒子就是该并联的喂养
   目标"后才看记录 —— 与 `BoxPinIsFed` 同源。
3. 探针 `feed_pin_ux` 夹具把 RS 摆成 noEN，却按常态行号问（RESET 在**显示行 1**，SET 顶到
   行 0）→ 断言改成移位后的行号。

**验证（2026-10-09）**

```
Debug 构建 exit=0 ；Release 构建 exit=0 ；--selftest 两遍 SELFTEST OK（exit=0）
--shot 全量：67 项判定，PASS 57
剩余 FAIL/SKIP 与 B3 之前基线同集合：
  FAIL  wire_select_vertical / rs_no_en / rs_noen_insert_after /
        box_input_value_chip / coil_terminal
  SKIP  wire_branch / wire_select / feed_pin_ux_drag_out /
        feed_pin_ux_del_unfeed / g6_pin_repin（均为夹具前置不满足）
喂养族：
  feedpin_model: PASS (机制表=8/8 老档派生=1 新档透传=1 往返幂等=1)
  feed_pin_ux:   PASS (pinSel=1 row=1 resetFed=1 setFed=0)
  box_bool_to_wire: PASS (add=1/1 wf=1 order=1 branches=3 code=1 set="" reset="")
夹具零变化：shot_b2/demo.ldproj 与 shot_b3/demo.ldproj 字节一致
  （87414 B，MD5 DF35DF7A93E7A5CAA9F9BC24A972F1AB）→ 保存侧没动
```

**已知坑**：`--shot` 同一二进制两轮之间有内在抖动（合成点击落空、时序窗口），判读按"集合差"
而不是单条判定；后台另有并行会话在改同一工作树（`editor/main.cpp`、`ladder/*`），
基线比对要认准"同一次构建 + 相邻两轮"。

---

## 11. 并联通用树落地记录（2026-10-09 晚）

**口径**：并联只有一条版面算法（CODESYS `Visit(IBoxTreeParallel)` 口径）—— 逐支路递归、
块的进出口行取首支路、括号高由末支路推。旧的"喂养 / 普通并联"两条各自算版面的专用分支退役。

**结构**

| 位置 | 变更 |
|---|---|
| `draw.cpp:1165-1182` | 规划器段头：明确 `LdBuildBounds` 是**唯一版面出处**，四处消费点各只调一次 |
| `draw.cpp:1242` `LdBuildBounds` | 规划器本体（原样保留喂充分支的算式，作为**唯一**实现）；副作用契约不变（推进 `m_feedLaneBase`） |
| `draw.cpp:1197` `LdAllocFeedLanes` | 降级为规划器内部步骤（唯一调用方 = `LdBuildBounds`） |
| `draw.cpp:3395-3403` `CountWidthOfElement` | 并联入口 → `LdBuildBounds(...).wCols`（宽度契约：用完恢复车道基线） |
| `draw.cpp:3431-3437` `CountHeightOfElement` | 并联入口 → `LdBuildBounds(...).hRows`（不恢复基线，与旧净推进量一致） |
| `draw.cpp:469-495` `MeasureElementCols` | 并联分支 → 用规划器的 `boxCol`（列宽表请求），旧内联算式删 |
| `draw.cpp:7587-7905` `DrawElement` | 落笔：单条成员循环（`memberN` 逐成员递归到自己的带上），**去向**决定收尾 —— RAIL（右/左复接竖线，`7824` 起）/ PIN（收线进方块引脚 + 方块垫在最上层，`7742` 起） |
| 删除 | `LdReportBoundsMismatch` + `s_boundsCheckDepth`（唯一出处后无第二算可对拍）；模拟态 `"+"` 特例（CODESYS 无此图元） |

**副作用契约（改并联前必读）**
- `CountWidthOfElement` 的并联入口**保存/恢复** `m_feedLaneBase`（宽度递归不改基线）；
  `CountHeightOfElement` 的并联入口**不恢复**（净推进量与旧内联路径相同）。
- 喂养腿的行号在两处口径不同：`LdBounds::laneRow/pinRow` 是**引脚行栅格单位**（1 单位 =
  `INSN_PIN_PITCH` = 2 字符行）；落笔侧的 `legLane[]/legPin[]` 是**字符行**（×`INSN_PIN_PITCH`）。
- 被喂方块**不在**成员循环里画（要先量框缘、再垫在收线之上）；`m_feedLegRow` 只当标志位用
  （`>= 0`），值是行号但不被消费。

**验证（2026-10-09 20:05-20:20）**

```
Debug 构建 exit=0（20:05:19）/ Release 构建 exit=0（20:06:57），0 error
--shot 全量一轮（build/shot2.log，EXIT=4）+ 与 15:13 基线（build/shot_recovered2.log）时序 diff：
  · 判定序列 78 行 vs 78 行，唯一差异 = 已知抖动 stcall_out_conn / stcall_out_conn_roundtrip
    （PASS → SKIP (no Motor box)）
  · 全部带数值判定逐项一致（含 rs_no_en/rs_noen_insert_after/box_input_value_chip 三个
    基线本就 FAIL 的项、toolbox_empty_box NoEN 4→5→5、box_en_inactive 灰显行=19、
    feed_pin_ux PASS、g6_pin_repin PASS）
  · 布局诊断：ld_layout_active PASS (level=4 advMismatch=0 powMismatch=0 boundsMismatch=0
    enGray=8)、ld_matrix_residual PASS、ld_reg_stable PASS、feedpin_model PASS
```

**注**：`ld_layout_active` 的 `layouts/cells` 累计数会随夹具场景链漂移（SKIP 多则重建少），
不作为回归判据；判据是差值集合与 `*Mismatch=0`。
