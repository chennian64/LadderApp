# LadderApp 长期笔记（curated）

## LD 方块的 EN/ENO 语义（2026-10-07 定稿，别再按老口径改回去）

**CODESYS 语义：EN/ENO 是"方块（block）"的修饰符，不是指令属性。**
依据：CODESYS Ladder 帮助 `Command: Insert Block` —— "该命令默认插入一个 EN/ENO 块；
**梯子 EN/ENO 菜单**可用于删除和添加 EN 和 ENO 修饰语"；块元素可以是
IEC 功能块实例 / IEC 函数 / 库 POU / 操作符。所以"不带 EN/ENO"对 RS、对 FB 调用
同样成立 —— 2026-10-05 那条"定时器/计数器/RS 恒带 EN/ENO、别加 noEN"的记录
**只对下面前 5 类成立，对 RS/RES/LUT 是错的**（用户 10-07 用 RS 撞上并报了 BUG）。

- **有 `noEN` 字段（7 族，可带可不带）**：数学（ADD…NEG）、比较（EQU…LEQ）、
  RANGE、MOVE、**RES、RS、查表 LUT**。落地：`Circuit::AddMath/AddCmp/AddRange/AddMove/
  AddReset/AddRs/AddLookUpTable` 读 `EditorServices::IsInsertWithoutEn()`；
  拖放幽灵 `draw.cpp GhostFillLeaf` 同步；绘制 `draw.cpp InsnBoxSpec` 用空串占位 →
  `bareRow0` 走"首行仅类型名 + 能量线穿过框缘"；产码 `intcode.cpp` 用
  `const bool gated = !noEN`（无 EN 引脚 ⇒ 无条件执行）。
  序列化：稀疏键 `"NoEN":1`（只在为 1 时写，保证老工程逐字节不变）。
- **不适用（恒带 EN/ENO，插入时 `NoteNoEnNotApplicable()` 点名）**：定时器、计数器、
  移位寄存器、伺服 5 条、ST_CALL/FB 调用 —— 它们的能量引脚**就是** IN/CLK/启动沿，
  去掉引脚等于断掉输入。`TakeNoEnNotice()`（maincontrols.cpp）控制提示频率：
  开关每打开一次报一次，不是进程只报一次。
- **插入后的增删**：`MNU_BOX_TOGGLE_EN_ENO = 0x13A`（元件右键菜单可勾选项
  「不带 EN/ENO」）→ `Circuit::ToggleSelectedNoEn()`；`Circuit::NoEnStateOf(which,leaf)`
  是唯一的 7 族字段映射表（`NoEnFieldOf`），菜单 setChecked 与切换都用它。
- 相关探针（`editor/main.cpp` 的 `--shot` 夹具）：`toolbox_empty_box`（空运算块 →
  助手选 ADD → NoEN +1 且开关还原）、`rs_no_en`、`box_en_eno_toggle`；
  截图 `rs_en_eno_on.png`/`rs_en_eno_off.png`，JSON 落盘 `noen_trace.json`。

**EN=FALSE 灰显（2026-10-08 落地，F1）**：未使能时**只灰"引脚名 + 实参文本"（含框内实参
方块的值文本），框体/类型名/实例名一律不动**；判据 `BoxEnPinIsGate`（`ldmicro.h`）=
"行 0 的能量引脚**就是** EN 门"的盒族 —— noEN 七族（**去掉 EN 的不算**）+ ST_CALL；
定时器/计数器/移位/伺服**不在列**（行 0 是 IN/CU/CLK 功能输入，对应 CODESYS 的 IN 引脚，
IN 为低 ≠ 未使能）；**行 0（EN/ENO）保持常态色**。门控与能量线同源
（`LiveView() && !poweredBefore`），配色用 `HighlightColours.simOff`。探针
`box_en_inactive`（判据表 6/6 + 灰显行计数，计数经 `LdLayoutGetStats` 第 7 字段 `enGray`
出、`ld_layout_active` 打印）；取证图 `build/f1_en_inactive_before_after.png`。

## CODESYS LD 编辑器源码参考（2026-10-08 建立，做"抄 CODESYS 行为"时优先查这里）

反编译产物在 `.workbuddy/refs/codesys-nwl/`，**别再到 InoProShop 里瞎找 DLL**：

- `NWLEditor/` = `PlugIns/b39f2f7b-6e0c-4902-ab14-b2b85a0160db/3.5.11.10/NWLEditor.plugin.dll`
  —— **LD/FBD/IL 编辑器本体，纯 .NET/WinForms/GDI+**。核心文件：
  `BoxTreePainter.cs`(5581 行，布局) / `NetworkPainter.cs`(装配+子网) / `NWLContactCell.cs`(触点+线圈) /
  `AbstractNWLConnectorCell.cs`(装饰) / `NWLConnectionCell.cs`(三段折线+电源轨) / `Attrs.cs`(全套配色字体) /
  `MetricsHelper.cs`(度量推导) / `AbstractFormation.cs`+`Particle.cs`+`FormationOR.cs`+`Cluster.cs`(布局树)。
- `InoControls/` = `Common/InoControls.dll` —— 底层绘图框架 `GfxCell` / `GfxEdControl`。
  **坑：源码 `using _3S.CoDeSys.Controls.Controls`，但类型实际定义在
  `Inovance.InoPro.InoControls`；`Controls.dll` 这个文件根本不存在，别去找。**

三条最值得对照的行为口径：
1. **行高从字体实测**：`_iHeight = GetSize("000000").Height + 3`；连接件尺寸做偶数化
   `_iConnectorHeight = _iHeight + (_iHeight-1)%2 - 4`（防 GDI+ 半像素模糊）。
2. **触点和线圈是同一个类 `NWLContactCell`**，靠 `Coil` 布尔位切绘制分支
   （触点=两根 3px 实心竖条；线圈=两个 8 顶点括号多边形）。修饰符 R/S/P/N// **就是一个字符
   DrawString 在方块正中**，不是几何图形。
3. **三遍分层绘制**：`GfxEdControl.OnPaint` 对整棵可见树跑 Below → Cell → Above 三遍，
   Z 序由层决定而非树序。

工具链（重做反编译时）：`dotnet new tool-manifest` + `dotnet tool install ilspycmd --version 8.2.0.7535`
——**最新 11.x 装不上**，报"在包中找不到设置文件 DotnetToolSettings.xml"。

## 绘制管线改造规划（2026-10-08 立，动手前先读规划文档）

文档：`docs/LadderApp绘制管线改造规划-2026-10-08.md`（10 条差距 G1–G10 + P0–P7 路线）。

**目标形态**：现状"单趟 immediate-mode"（`RenderLadder` 里量/算/画/登记挤在一趟）→
三段式"模型 → LdLayout 一次产出 LdCell 列表（px 几何）→ 绘制三遍分层只读"。

**最痛三条差距**：G2 版面算法 4 份拷贝（`CountWidthOfElement`/`CountHeightOfElement`/
`MeasureElementCols`/`DrawElement` 内嵌，draw.cpp:59-62 自己写着"三处必须同源"）；
G3 命中表绘制期登记（9 张表 + DisplayMatrix，整清漏一张就"点线闪退"）；
G9 并联/喂养几何全特例（DrawElement 并联分支 380 行：车道 `m_feedLaneBase`/补格把手/FeedLeg 双簿记）。

**三个关键决策**：① 格（grid）保留为编辑寻址层，`DisplayMatrix`/`ColPhys` 改为**布局产物**；
② 坐标先沿用"字符格 + `ColStart` 换算"保像素零回归，后改 px 直算；③ 过渡期混合模式
（按元件类型逐类迁移，`DrawElement` 的 switch 是天然分界点）。
**验收闸门**：像素零回归 + `--shot` 探针全绿（join diff 判据）+ Debug/Release 双构建。
**注意**：FBD 编辑器（`editor/FbdEditor.cpp`）是 QGraphicsView 独立实现，与 LD 画布两个世界；
新布局层设计成几何原语可复用即可，别顺手合并。

**进度（2026-10-08 晚）**：P0–P4 + P5a 已落地并验证（默认 `LD_LAYOUT=4`；p5e/p5f 探针全绿、
`ld_operand_drop` diff=0、selftest Debug/Release OK、Release 已构建）。**P7 首个功能点 F1
（EN=FALSE 灰显）已落地并验证**（Debug/Release 双构建；shots 断言 vs p5f 基线零状态变化；
口径见上"EN=FALSE 灰显"段）。**P5b-B1 已落地并验证（行为零变化）**：`ElemSubcktParallel`
加 `feedLegs`/`feedPin[16]` 镜像 + `LdFeedPinsOf()` 派生优先查询口 + 装载出口
`LdFeedPinsSync` 折 `$wf_` + 稀疏 `"Feed"` 键（老档不写键、逐字节不变）；探针
`feedpin_model` 机制表 8/8，判定集 vs F1 基线零状态变化；**B2（读侧换血）/B3（退役
=P5c）未做**，P6 全量换表、F2–F7 未做。
**栈坑（--shot 夹具）**：`sizeof(Circuit)` = **8.90MB**（含显示矩阵）、`sizeof(PlcProgram)`
= 69KB、`ElemSubcktParallel` = 6.07KB（B1 后）、`ElemLeaf` = 912B。夹具主函数 Debug 单帧
天生大（/RTC1 不回收作用域）——**任何大对象不许当局部量**（会 0xC00000FD，且进函数即爆、
零输出、日志被吞）。**2026-10-09 已根治**：editor/CMakeLists.txt 加
`target_link_options(ladderEditor PRIVATE "/STACK:33554432")`（32MB 保留）——当日实测：
贴边的帧再被探针局部量推几十字节就"调用最深的探针先崩"（EXIT=127、WER P7=c00000fd、
cdb 下反而走更远），/STACK 后绝根。诊断套路保留：事件日志异常码 → `cdb -y <exe 所在目录>
-z exe -c "x <sym>"` → PE 头 `SizeOfStackReserve` + 序言 `mov eax,imm32` 读帧大小 →
`?? sizeof(T)`。
**别名**：`ladderEditor --shot <目录>` 出图，Debug 跑要先前置 `C:/Qt/6.9.1/msvc2022_64/bin`；
日志务必用 `Start-Process -RedirectStandardError <file>`（`>` 管道会被 `AttachParentConsole` 吞）。
**缓存/刷新铁律（P2 之后）**：改模型的每条路径必须让画布知道（`MarkContentDirty()`）。
布局缓存键 = 梯级指针 + `LayoutEpoch()`（= version ^ 每帧内容指纹 ^ 几何哈希）；
**裸 `QWidget::repaint()/update()` 只许用于"内容没变"的覆盖层刷新**（拖动预览/框选/拉线预览）。
今天修的两个实例：`ProgramChanged()` 不通知画布（已补 `_drawWindow->update()`）、
`dropEvent` 两处裸 repaint 绕过版本号（已改覆盖版 `repaint()`）。注意**浅指纹兜不住
"占位符替换"**（AddLeafWorker 原地改叶：指针/count/名字槽都不变）。

## 交互层对照：拖拽/连线 vs CODESYS（2026-10-08 立，改交互前先读）

文档：`docs/CODESYS交互层对照-拖拽与连线-2026-10-08.md`（逐项 D1–D17 + 借鉴清单 G1–G9 + 证据行号全表）。
**三条硬结论**：① **线与连接件必须分族说**——**纯导线**（`NWLConnectionCell`/`NWLBendedConnectionCell`）
不可选不可拖（UserCanSelect=>false），**但连接件族**（`AbstractNWLConnectorCell` 及 9 子类）
**可点选**（UserCanSelect=>true，选中=粉填充 247,226,234 + 聚焦框；UserCanMove/Resize=false）、
**部分可 Del**（CanDelete 逐件设定：触点前驱/线圈/末端/超量盒脚 true，导航件/大括号/En 脚 false；
删除作用于其承载的元件/引脚，NWLEditor.cs:11197-11202）、**盒体引脚件可拖**（INWLDragCell→同盒换位）。
我们"线可选 + Del 删支路 + 拉线 + Ctrl+K"仍是超集（整线粒度），但**别再说"CODESYS 的线完全不可选"**
（10-08 用户拿截图纠错后反编译复核定稿；细节见文档 §2.6/§2.6b。**画布上"点一下变粉的宽线片"
= 加宽后的主输出连接件**，BoxTreePainter.cs:5379-5385，不是导线）② CODESYS 落点=逐格契约
（`INWLDropCell`：Pos 位标志 L/R/U/D/Begin/End/Inside + 每格热区 + 接受矩阵）且**拖动中全画布
落点同帧全亮**（灰→命中浅绿），我们只亮命中元件的 ◇▢△▽（对等但"浓度"低）；③ 分支创建
CODESYS=两段式命令（起点 Salmon → `FindPossibleEndPoints` 全行候选浅蓝 → `InsertParallelBranch`
把两点的中间段切出来 + "???" 空腿；Esc 取消），我们=拉线手势（候选点不全亮、无 Esc 取消）。
**已核实的我方缺口**：画布模块**零 `setCursor`**（无手势光标）；Esc 只退多选/走线、**不取消
进行中手势**；无"拖表头重排梯级"（只有菜单 MoveRung）；无 Inside 替换、无引脚同盒换位
（G6；若做，把"引脚片点选 + Del 删多余脚"一起收，CODESYS 口径：输入脚 `> MinInputPinCount` 才可删）。
借鉴排序 A 档＝G1 光标 / G2 Esc 取消 / G3 拖表头 / G4 拉线候选全亮（样式从轻）。
**G1–G9 已全部落地并探针验证（2026-10-09）**：六探针 g1_g2_element_drag /
g1_forbidden_cursor / g3_rung_drag / g4_wire_candidates / g5_inside_replace /
g6_pin_repin 全 PASS（G8=G1 的 hints、G9=g5 的"替换"提示随证）。产品代码要点：
ProbeSpot △▽ 命中区=画出来的菱形（±11=CONTACT_BAR_H/2）、G5 Inside=中央方块
（±23，菱形先认）、R 标签 20×15 画菱形下方；g6 探针必须**自插带 EN 的干净 RS**
（夹具唯一的 RS 是 noEN，BoxPinIsFed 拿 EN 行号问它会误放行——与 feed_pin_ux
同款坑）；撤销后要重选矩阵第一个活叶防悬空选择指针崩下游。--shot main 帧贴
1MB 栈限额已用 /STACK:32MB 根治（editor/CMakeLists.txt）。
**两条"我方增强、CODESYS 无/时机不同"的事实（别再当差异去"补"）**：
① **插入点刻线**（draw.cpp `DrawInsertCursor` 3894-3933，选中元件左/右缘的静态刻线+三角）
**CODESYS 画布根本没有插入点标记**——它的插入锚点=焦点格（点状聚焦框）+ 命令自带方位
（左插/右插是两条命令：InsertContact=Pos.Left、InsertContactRight=Pos.Right；方位作参数下发），
我们的刻线是显式化"SELECTED_LEFT/RIGHT 锚点侧"，保留（D17/§2.9）；
② **落点标记/连接点菱形**：CODESYS 只在 OLE 拖拽在途才画（`NWLNetworkCell.DropObject` 门），
静止/仅选中/未过阈值一律不画；我们"按住即显示"（m_pressOnElem）是提前反馈，保留。

## 别踩的坑

- **双会话共树 = 先暂停再写**（10-09 事故）：并发 MVision 会话写坏 draw.cpp/circuit.cpp
  （UTF-8 被 gb18030 双重编码：注释乱码、代码行被吞进注释、字符串闭合引号被吃成 `?`、
  部分字节对进 PUA 区 U+E000-F8FF）。**恢复源**：MVision rewind_snapshots
  `%APPDATA%/MVisionAIAgent/users/chennian/chats/<chat>/rewind_snapshots/` ——
  fs_*.json=单文件、cp_*.json=多文件检查点，值为 base64 文件全文；抢救副本在
  `.workbuddy/recovery_20261009/`。**反解配方**：单行 `encode('gb18030').decode('utf-8')`
  严格反解（gbk 编不了 PUA）；无干净快照时用 difflib 对齐干净 cp_5 做 1:1 行替换 +
  按 ASCII 锚点抄原文；被吃字节（`?`）不可逆。修完乱码≠修完——**编译器才是 oracle**
  （`#include "ldmetrics.h"` 被吞只剩编译才暴露）。详录见 2026-10-09 日志。
- **`AllocLeaf()` 是 malloc，类内初始化器不跑**：给 `ElemLeaf` 的 union 成员加字段后，
  必须在**每个分配点**显式赋值（`AddXxx`、`LoadLeafFromBuffer`、`GhostFillLeaf`），
  否则读到堆垃圾（`LoadLeafFromFile` 已改成 `memset(l,0,sizeof(*l))` 兜底）。
- 工具箱那个"插入运算框不带 EN/ENO"勾选框**只在构造时读一次**
  （`ToolboxWidget.cpp`），菜单命令（0x127/0x128/0x129）是临时置位再还原，
  两者本来就不会同步 —— 别按"勾选框应跟着变"去写逻辑。
- **`--shot` 夹具里哪些红是"正常的"**（10-07 二次实测更正）：这些**都是抖动**，
  不是恒红，同一份二进制两次运行结果就能翻转 ——
  `wire_select_vertical`（`rungout5` PASS `wire=1` vs `rungout6` FAIL `wire=0`，
  同一份 exe）；`box_bool_to_wire_pinwire`（合成 Ctrl+K 落空，`keyFed=0 fallback=0`）；
  `spot_yellow`/`spot_green` 偶发 FAIL（`want`/`coil` 两根探针互相串味），并连带让
  `box_bool_to_wire*` / `stcall_out_conn*` / `wire_to_leaf_contact` 打
  `SKIP (no RS box)` / `SKIP (no Motor box)`（`rungout5` 九个 SKIP vs `rungout6`
  只剩 `wire_branch`/`wire_select` 两个）。判定"有没有回归"的唯一正确姿势：
  `grep -aoE "^[a-z0-9_]+: (PASS|FAIL)" 新日志 | sort -u` 与基线日志
  `join | awk '$2!=$3'` diff，别只看一次运行的总红数、也别信"某项恒红"的说法。
  补充（10-08 实测）：**图尺寸（size）异常也是抖动载具**（场景链前置状态漂移 → 截图
  crop 尺寸不同），不要单列为回归；坏模式一轮里可同时出现 `press_hold_ctrl FAIL(n=0,rung=-1)`
  + 15 张 size 异常 + `layouts` 计数掉档（场景链 SKIP 少跑编辑）——同一二进制下一轮即翻转。
  标本：`build/shots_p5d`（坏）vs `build/shots_p5e`（好）。
- **判"颜色/灰显"别靠肉眼看缩放截图**（10-08 踩到）：缩略图里文字"看着变浅"可能是错觉，
  且**先选对目标**（首次错选 Fifo1 盒 —— 它的 EN 由 NC 触点给真，本就该是常态色）。
  正确姿势：整图 diff 定位变化 bbox → 取"变化前的墨迹像素集"看变化后同点位颜色
  （墨迹平均亮度差 + 移动像素数），量完再下结论；证据图两半也要程序化核对确实有差异。

## 喂养=并联结构（P5c/B3 定稿，2026-10-09，别再按 $wf_ 文本改回去）

**唯一权威**：`ElemSubcktParallel::feedPin[]`（腿 k ↔ 第 k 条记录）。引脚字段里**没有**
喂养信息了 —— 新支路清空字段、实参搬进支路首触点；内部位名由产码期合成
（`intcode.cpp` 的 `s_feedEmit` / `GenSymFeedPin`）。`$wf_` 只剩**装载出口迁移器**
（`LdFeedPinsDeriveWf` → `LdFeedPinsSync`，幂等），别处再出现 `$wf_` 判据就是回退。

- **问"这条引脚被喂着吗"只有 `IsParallelFeedMode` + `LdFeedPinsOf`/`BoxPinIsFed`
  一条路**：盒子的**直接父并联**不等于喂养并联 —— 普通并联（盒只是某一腿）拿自己的
  记录冒充过，`AddBoxInputBranch` 会拒绝合法喂养。自检口径：一边查 `BoxPinIsFed`
  说"没喂"，另一边查结构说"喂过"，就是这里漏了 `IsParallelFeedMode` 把门。
- **行号 vs 形参名不许取并**（10-09 踩到）：`BoxBitInputPins` 的表在 noEN 摆法下整体
  上移一行（`BoxFirstPinOnRung`），RESET 的显示行号正好等于常态 SET 的行号。对号规则：
  两边都给得出行号时**只用行号**；记录没有行号（ST_CALL）或调用方给不出行号时才看形参名。
  noEN 的 RS：SET 顶到行 0（不在引脚表里、不参与喂养），RESET 在显示行 1。
- **探针口径**：`feedpin_model`（机制表 8/8 + 老档派生 + 新档透传 + 往返幂等）、
  `feed_pin_ux`（noEN RS 喂 RESET：`resetFed=1 setFed=0`）、`box_bool_to_wire*`
  （喂完两条引脚字段是 `set="" reset=""`）。夹具快照 `shot_b2/demo.ldproj` 与
  `shot_b3/demo.ldproj` 字节一致（87414 B，MD5 `DF35DF7A…`）= 保存侧零变化。
