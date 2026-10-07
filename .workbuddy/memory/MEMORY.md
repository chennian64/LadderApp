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

## 别踩的坑

- **`AllocLeaf()` 是 malloc，类内初始化器不跑**：给 `ElemLeaf` 的 union 成员加字段后，
  必须在**每个分配点**显式赋值（`AddXxx`、`LoadLeafFromBuffer`、`GhostFillLeaf`），
  否则读到堆垃圾（`LoadLeafFromFile` 已改成 `memset(l,0,sizeof(*l))` 兜底）。
- 工具箱那个"插入运算框不带 EN/ENO"勾选框**只在构造时读一次**
  （`ToolboxWidget.cpp`），菜单命令（0x127/0x128/0x129）是临时置位再还原，
  两者本来就不会同步 —— 别按"勾选框应跟着变"去写逻辑。
- **`--shot` 夹具里哪些红是"正常的"**（2026-10-07 实测，10-06 基线日志同样如此）：
  `wire_select_vertical` **恒 FAIL**（每份历史日志都红，`vertHit=1 wire=0 len=48`）；
  `box_bool_to_wire_pinwire` 时红时绿（合成 Ctrl+K 落空，`keyFed=0 fallback=0`，
  `shot_boolwire5/6` FAIL vs `boolwire7+` PASS）；`spot_yellow` 偶发 FAIL，
  并连带让 `box_bool_to_wire*` / `wire_to_leaf_*` 打 `SKIP (no RS box)`
  —— 该 SKIP 在 10-06 的 `shot_boolwire.log` / `shot_fix_b.log` 里就出现过，
  是既有抖动，不是功能缺陷。判定"有没有回归"的正确姿势：
  `grep -aoE "^[a-z0-9_]+: (PASS|FAIL)" 新日志 | sort` 与基线日志 diff，
  别只看一次运行的总红数。
