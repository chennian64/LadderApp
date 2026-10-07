# 第四轮审查：LD 交互差异与 BUG（2026-10-05 收尾轮）

> 基线：工作树 `2026-10-05`，HEAD `af0edf5` + 未提交改动 260 文件 / +33060 −10889。
> 前三轮（差异 1/2/3 + 4 BUG + 2 P2）修复记录见本文档第六/七节及 `.workbuddy/memory/2026-10-05.md`，**不再重复**。
> 本轮只报**尚未修**的问题，并对三条"疑似 P0"逐条查证。

---

## 一、总体结论：还剩多少

| 维度 | 结论 |
| --- | --- |
| CODESYS **观感/交互** | **基本拉平**，剩余仅 4 项键位级缺失（P3，非缺陷） |
| CODESYS **语义** | **主链已通**（EN/ENO 语义、串接闸门、类型面都落了），但 **ENO 机制存在设计缺口**（P0） |
| **真 BUG** | 本轮新确认 **2 个 P0 + 3 个 P1 + 4 个 P2**（其中 1 个 P2 是上轮修复自身引入的） |
| 最高风险 | ①ENO 只写不读，串接供电实际靠"巧合相等" ②Ctrl+Z 会让**已禁用的网络静默复活并重新参与编译** |

**一句话**：观感差距基本清零；**真正剩下的是语义层最后一处硬伤 —— ENO 输出实参机制在 LDmicro 能量模型下不成立**，以及**撤销栈漏字段导致禁用的网络复活**。两者都是"不报错但结果错"的静默型缺陷。

---

## 二、P0 级（静默错，必须修）

### 🔴 P0-1：ENO 实参"只写不读"，方块串接的供电靠巧合相等

**文件**：`third_party/ladder/intcode.cpp:973-980`（串联遍历）、`:1650 / 1684 / 1768 / 2002`（ENO 写入点）

**证据**：
```cpp
case ELEM_SERIES_SUBCKT: {
    for(i = 0; i < s->count; i++) {
        IntCodeFromCircuit(s->contents[i].which, s->contents[i].d.any,
            stateInOut);          // ← 同一个 stateInOut 传给每一个成员
    }
```

梯级入口只有**一个**能量位（`intcode.cpp:2134`）：
```cpp
Op(INT_COPY_BIT_TO_BIT, Lang::Tr("$rung_top"), Lang::Tr("$mcr"));
IntCodeFromCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i], Lang::Tr("$rung_top"));
```

全仓 `eno` 的引用点已逐一核查：`intcode.cpp` 四处**恒为 `name1=eno, name2=stateInOut`（只写）**；`circuit.cpp` 只做对话框/JSON 存取；`draw.cpp` 只画引脚标签。**没有任何一条 Op 把 `eno` 当源读**。

**根因**：LDmicro 的 LD 产码里不存在"每方块一个输出位"。整条梯级只有 `$rung_top` 一个能量位，串联成员**原地读改写**同一个位。所以：
- A.ENO → B.EN 那根画布上的连线，在产码层是**装饰性的**。
- 现在看起来"对"，是因为 MOVE/数学族不改 `stateInOut`，`$rung_top` 穿过 A 不变，B 吃到的值恰好等于 A 的 ENO 值 —— **巧合相等**。

**何时变错**：链上任一元件改写 `stateInOut` 就分叉。已核实会改的族：比较族 `:1642`、RANGE `:1673/1677`、TON `:1389`、CTD `:1551/1554`、OSR `:1695`、OSF `:1711`、`ELEM_OPEN :2038`。

**复现**：`[触点 X1][数学 A(eno=E)][TON T1][线圈 Y1]`。T1 到时后 `:1389` 把 `$rung_top` 清 0，线圈熄灭；而 E 在更早的 `:2002` 已写入 1 并**保持不变** → 按图纸理解"E=1 表示 A 执行过"的用户读到一个与梯级当前状态无关的**陈旧位**。

**建议修法（二选一，需产品决策）**：
1. **推荐 · 删掉 ENO 实参机制**：LD 一级只有一个能量线，`$rung_top` 本身就是 ENO，不需要第二个存储位。摘掉 `ldmicro.h` 四处 `eno` 字段 + `intcode.cpp` 四处 `INT_COPY_BIT_TO_BIT`；`draw.cpp` 的 ENO 销改成"能量出线值芯片"（`draw.cpp:2737-2749` 已具备该能力）。改完"串接"名副其实。
2. **保留 ENO 作为可复用信号**：必须让它成为串联系的后继输入 —— 每个带 ENO 的方块分配独立输出位 `ENO_<n>`，`ELEM_SERIES_SUBCKT` 遍历时把"前成员的 ENO 位"作为"后成员的 `stateInOut`"传入。即把 `stateInOut` 从"梯级共享"改为"逐元素传递"，属**结构性改动**。

### 🔴 P0-2：撤销快照漏 `disabled` 字段 → 禁用网络静默复活并重新参与编译

**文件**：`third_party/ladder/circuit.cpp:1546-1562`（`DeepCopy` 的 `ELEM_SERIES_SUBCKT` 分支）

**证据**：
```cpp
n->collapsed = s->collapsed;
n->commentShown = s->commentShown;
// ← 没有 n->disabled = s->disabled;
```

`AllocSubcktSeries()` → `CheckMalloc` → `HeapAllocQ(..., HEAP_ZERO_MEMORY, ...)`，而 `linuxLD.cpp:30-38` 确认 `HEAP_ZERO_MEMORY` 会 `memset(p,0,dwBytes)` → 快照里 `disabled` **恒为 false**。

**症状**：禁用某网络（`circuit.cpp:1363` `ToggleRungDisabled`）→ 做任意别的编辑 → Ctrl+Z。工程从快照恢复，**所有此前被禁用的网络静默复活**，重新进入编译 —— `intcode.cpp:2129` 的 `if(_plc->rungs[i]->disabled) continue;` 失效。禁用网络是调试时隔离逻辑的手段，复活意味着**被隔离的逻辑重新上机运行**，且无任何提示。

**建议修法**（一行）：
```cpp
n->collapsed = s->collapsed;
n->commentShown = s->commentShown;
n->disabled = s->disabled;      // ← 补上，否则 undo 复活禁用网络
```

---

## 三、P1 级（可交互触发脏数据 / 图纸与逻辑不符）

### 🟠 P1-1：粘贴路径绕过 `CanInsertEnd`/`CanInsertOther` 双关，可造出"一梯级两个线圈"

**文件**：`third_party/ladder/circuit.cpp:4316-4338`（`PasteElement`）

**证据**：`PasteElement` 只查了 `CanInsertComment`，随后**直接 `AddLeaf`**：
```cpp
if(watch == ELEM_COMMENT && !CanInsertComment) { ... return; }
RenameConflictingNames(watch, em);
if(!AddLeaf(watch,em)) { UiPort::CheckFree(any); }
```
而 `AddLeafWorker` 的 `SELECTED_RIGHT` 分支（`circuit.cpp:124-131`）**无条件**把新元件插到 `i+1`。

**对照**：拖放路径 `circuit.cpp:3750` **有**完整闸门检查（`if(!CanInsertOther && !CanInsertEnd)` 失败时贴回原位）。所以闸门在拖放上生效、在粘贴上不生效。

**且 UI 也不置灰**：`SetMenusEnabled`（`maincontrols.cpp:972-1068`）逐条核查，只处理了 `PushRungUp/Down`、`DeleteRung`、元件变换类、`InsertComment`、`DeleteElement`，以及 `canInsertEnd`/`canInsertOther` 两批插入菜单 —— **`PasteElementMenu` 完全不在其中**，Ctrl+V 永远可用。

**复现**：线圈上放光标（`CanInsertEnd=FALSE`、`CanInsertOther=FALSE`，`circuit.cpp:1885-1932`）→ 复制一个线圈 → Ctrl+V → **同一梯级两个线圈**。JMP/LBL/RET/RES 同理（`boxWithEno` 不含它们，闸门全关，粘贴同样绕过）。

这直接违反 `circuit.cpp:1930-1931` 自己声明的不变量"一条梯级依旧最多一个终结符"。

**建议修法**：把 `MoveElement`（`circuit.cpp:3750`）的闸门写法搬进 `PasteElement`，并按类型分流：
```cpp
if(!CanInsertOther && !CanInsertEnd) { UiPort::CheckFree(any); return; }
const bool terminal = (watch==ELEM_COIL||watch==ELEM_JMP||watch==ELEM_LBL
                    ||watch==ELEM_RET||watch==ELEM_RES);
if(terminal && !CanInsertEnd) { UiPort::CheckFree(any); return; }
```
同时把 `PasteElementMenu` 纳入 `SetMenusEnabled` 置灰集合，让 UI 与实际能力一致。

### 🟠 P1-2：`noEN=1` 的比较框/RANGE 画成"直通线"，实际仍切断下游供电

**文件**：`intcode.cpp:1610-1650`（比较）、`:1671-1684`（RANGE）；绘制 `draw.cpp:2253-2257 / 2342-2346 / 2531-2532`

**明确结论：noEN=1 的比较框现在仍是"结果门控"，不是直通。**

比较族里**根本没有 `gated` 变量**，noEN 唯一作用范围是 `:1649` 那行 ENO 拷贝；`:1642` 的 `Op(INT_CLEAR_BIT, stateInOut)` 是**无条件**的：
```cpp
1642:            Op(INT_CLEAR_BIT, stateInOut);      // 无条件清能量线
1643:            Op(INT_CLEAR_BIT, bitName);
1644:            Op(INT_END_IF);
1649:            if(!l->d.cmp.noEN && l->d.cmp.eno[0] != '\0')
1650:                Op(INT_COPY_BIT_TO_BIT, l->d.cmp.eno, stateInOut);
```
RANGE 同构（`:1673` / `:1677` 无条件 `CLEAR_BIT`）。

而绘制侧 `noEN=1` 时 EN/ENO 销都是空串，`draw.cpp:2531-2532` 据此判 `bareRow0=true`，走"能量贯穿框体"分支 —— **画布上是一根直穿框体的线，看不出任何门控**。

**静默错链条**：插入 noEN=1 比较框（菜单 `draw.cpp:4523/4525`）→ 图纸显示直通 → 产码却在条件为假时把 `$rung_top` 清零、**切断下游所有元件**。

**同一个 UI 开关两种产码语义**：数学/MOVE 走 `gated=false`（`:1924` / `:1743`）真的无条件直通；比较/RANGE 走无条件 `CLEAR_BIT` 依然门控。**都不报错。**

**建议修法（需与产品语义对齐）**：
- 若保留"LD 比较即结果门控"：则 `draw.cpp:2253/2256` 不该抹掉 EN/ENO 销 —— 应在框内画断线/条件标记，或 noEN=1 时在框外侧画**输出端断流标记**，让用户能看出下游会被切断。
- 若对齐 CODESYS 的"无 EN 版本 = 直通"：则 noEN=1 时判定结果只写 `bitName`，**不动 `stateInOut`**。⚠️ 注意**不能**简单把 `:1642` 挪进 IF —— 结果门控正是 LD 比较的核心功能，`circuit.cpp:1904-1905` 注释也承认比较族"本来就能串接"依赖于此。改动前需评估 `samples/` 与 `test/` 既有工程。

### 🟠 P1-3：监视态下框选/单击未被拦截，可改变程序

**文件**：`third_party/ladder/draw.cpp:518-547`（`CommitRubberBand`）、`:335`（发起侧）、`:773`（单击）

**证据**：
```cpp
// CommitRubberBand, draw.cpp:518
if(!band.isEmpty() && !_control->IsSimulate()) {   // ← 缺 && !_control->IsMonitor()
    circ->SetBoxSelection(hits);
}
```
进入 `SetBoxSelection`（`circuit.cpp:1785`）会调 `SelectElement(...)`，多选集随后被 Del/拖动复用 —— **监视态下框选能把元件变成"已选中可删除"的目标**。

`draw.cpp:773` 同型漏判（单击移动光标 + 选走线）：
```cpp
if(!_control->IsSimulate() && RungHeaderAt(wy, nullptr) < 0) {
```
对照同文件其它入口均成对判了 `IsMonitor()`（`:1258`、`:1270`、`:1556`、`:3728`、`:4423`）。

**建议修法**：两处条件各补 `&& !_control->IsMonitor()`。

---

## 四、P2 级

### 🟡 P2-1：比较/RANGE 的监控芯片显示 `bitName`，实际写出 ENO 是 `stateInOut` → 可显示反值
`intcode.cpp:1610 / 1642-1652 / 1652`；`draw.cpp:2737-2749`。
`bitName` 在 `:1610` 无条件置 1 且真分支保持；`stateInOut` 真分支保持上游原值。于是"**上游断电 + 条件成立**"时 `bitName=1` → 芯片画 `TRUE`，但 `:1650` 写出的 ENO 变量是 `0` —— **显示与实际相反**。RANGE(`:1671/1686`)、CTD(`:1552/1558`) 同构。
数学/MOVE 无 `setLeaf=true`，落到 `intcode.cpp:2069-2073` 兜底 `SimState(..., stateInOut)`，**这一族是对的**。
**修法**：`:1652`/`:1686`（及 CTD `:1558`）改用 `stateInOut` 作为芯片显示源。

### 🟡 P2-2：RS/CTC/SHIFT_REG/LUT 被放开串接，但这四族无 `eno` 字段 —— ENO 销是纯装饰
`circuit.cpp:1920-1923` 把四类放进 `boxWithEno`，注释说"只放开**有 ENO 引脚**的方块"；但 `ldmicro.h:365-381` 这四个结构体**确实没有 `eno`**，绘制侧 `draw.cpp:2298/2324/2332` 却画了 ENO 销且实参恒空，`intcode.cpp` 无对应写入。
**注**：这四族都不改 `stateInOut`（RS `:1355-1363`、CTC `:1561-1587`、SHIFT `:2005-2019`、LUT `:2022-2034`），所以**供电是通的、逻辑正确**，不是逻辑 bug —— 是"图纸承诺了产码没有的能力"。
**修法**（改动小）：从 `circuit.cpp:1920-1923` 摘掉这四类，与注释意图对齐。

### 🟡 P2-3：Redo 缺 `Ctrl+Shift+Z` 绑定
`maincontrols.cpp:376` 只给了 `QKeySequence(QKeySequence::Redo)`（Win 上解析为 Ctrl+Y）。部分键盘布局/平台下用户按 Ctrl+Shift+Z 无响应。
**修法**：`setShortcuts({QKeySequence(Qt::CTRL|Qt::Key_Y), QKeySequence(Qt::CTRL|Qt::SHIFT|Qt::Key_Z)})`。

### 🟡 P2-4：上轮修复自身引入 —— `noEN` 开关对四族语义不统一（文档未记，属遗留）
即 P1-2 的根因。此处单独列出提醒：**P1-2 的修法必须先做产品决策**，否则会出现"数学族直通、比较族门控"的长期不一致。

---

## 五、与 CODESYS 的剩余差距（已核实，多为 P3）

**P3 键位缺失**（均已实测确认"全库无对应实现"，非缺陷，属功能增强）：

| 项 | 现状 |
| --- | --- |
| Ctrl+A 全选 | 缺失（全库无 `SelectAll`/`MNU_SELECT_ALL`） |
| Ctrl+F 查找替换 | 缺失（全库无 Find/Replace MNU） |
| F5 在线/离线切换 | 缺失（`linuxUI.h:98` 定义 `VK_F5Q` 但**零引用**） |
| Ctrl+End 跳末梯级 | 缺失（只有 `Home`，grep `Key_End` 零命中） |
| 在线强制/撤强制 | **架构性不存在**（全库无 force/unforce 概念）→ 建议单独立项 |

**已绑定的快捷键**（实测表，供对照）：`↑↓←→` 光标、`Shift+↑↓` 网络移位、`Tab/Shift+Tab` 沿梯级、`Enter/F2` 编辑、`Esc` 退选、`Del` 删支路、`Home` 回左上、`PgUp/PgDn` 翻页、`Ctrl+C/X/V`、`Ctrl+Z/Y`、`Shift+Delete`、`Ctrl+Del`、单字母插入指令全表、`Ctrl+M/R/H` 仿真、`Space` 单周期。

**已核实无问题**（勿再怀疑）：
- **边沿触点/线圈**：产码 + 绘制**双侧已支持**。走"标志位 + P/N 字母"路线（`ldmicro.h:309-328`；绘制 `draw.cpp:2955-2957 / 3084-3089`；产码 `intcode.cpp:1070,1079,1089 / 1232,1240`）。CODESYS 用箭头（↗/↘）而非字母，属**风格差异非能力缺失**，不建议改（会破坏 `DrawBoxMark` 统一标记设计）。
- **装载后 Ctrl+Z 不会清空工程**：`UndoRemember()`（`maincontrols.cpp:1700`）在改动**之前**执行，且 `PushProgramStack(deepCopy=TRUEQ)`（`circuit.cpp:1608-1614`）做逐梯级 `DeepCopy` **深拷贝**，栈里存的是改动前完整快照 → 撤销的是"那一次编辑"。⚠️ **隐患**：若有人把 `UndoRemember` 移到改动之后（改成"事后快照"语义），立刻退化成"撤销清空工程"的 P0。建议在 `UndoRemember` 处留注释固化契约。
- **注释网络不参与产码是正确设计**：`RungComment` 存于 `ElemSubcktSeries::comment`（`ldmicro.h:472`），纯显示元数据。禁用网络的跳过（`intcode.cpp:2129`）位置刻意在 `$rung_top`/`SimState` 之前，整级跳过不留痕迹，**正确**。（其唯一关联缺陷即 P0-2 的撤销复活。）
- **监视值格式化**：已按类型分支（`draw.cpp:2446-2457` 两级链 → `simulate.cpp:1243-1269` 走 `RealDisplayText`/`TimerDisplayText`），**不是一律 `%d`**。
- **监视值来源**：每帧整表覆盖（`simulate.cpp:235-276`），**不存在"切变量不刷新"的缓存问题**。

---

## 六、本轮已证伪的"疑似 P0"（避免下次重复排查）

审查过程中提过但**经查证不成立**的三条，记录在此省得重跑：

1. ~~"EN 引脚在串联时断开能流"~~ → **不成立**。`stateInOut` 是**共享**的，MOVE/数学族不改它 → `$rung_top` 穿过 A 不变，B 吃到的恰等于 A 的 ENO 值（巧合相等，见 P0-1）。
2. ~~"RungComment 注释的网络仍被编译执行"~~ → **不成立**，注释梯级由 `intcode.cpp:2117-2120` 的 `count==1 && which==ELEM_COMMENT` 整级跳过。
3. ~~"`noEN=1` 却引出 ENO"~~ → **不可能**。`intcode.cpp:2001/1767/1649/1683` 均带 `!noEN`/`gated` 判据，逻辑上不可达。

---

## 七、修复优先级

| 序 | 项 | 严重度 | 改动量 | 说明 |
| --- | --- | --- | --- | --- |
| 1 | **P0-2** 撤销快照补 `disabled` | P0 | **1 行** | 性价比最高，先做 |
| 2 | **P1-1** 粘贴路径补闸门 | P1 | ~10 行 + 菜单置灰 | 可交互触发脏数据 |
| 3 | **P1-3** 监视态拦框选/单击 | P1 | 2 处条件 | 与 CODESYS 只读语义对齐 |
| 4 | **P1-2 / P2-4** noEN 语义统一 | P1 | **需产品决策** | 先定"比较框 noEN 是否该门控"，再动代码 |
| 5 | **P0-1** ENO 机制 | P0 | 删=小改 / 保留=结构性 | 同上，先决策；推荐删 |
| 6 | P2-1 监控芯片显示源 | P2 | 3 行 | 调试体验 |
| 7 | P2-2 摘掉空 ENO 销的四类 | P2 | 4 行 | 与注释意图对齐 |
| 8 | P2-3 补 Ctrl+Shift+Z | P2 | 2 行 | — |

**建议先做 1~3**（合计不到 20 行、零结构性风险、覆盖全部"用户可交互触发"的问题），4/5 属产品语义决策，建议先与用户确认再动。

---

## 八、复核方式

```bash
cd build
ctest -C Release -L unit      # 31 套件；全套 >8min，本机外层 timeout 会出假 "Failed"
ctest -C Release -R "<单套件名>" --output-on-failure   # 定位单点失败用这个
```

**构建环境坑**：MSBuild 环境变量字典**大小写不敏感**，本机同时设了 `HTTPS_PROXY` 与 `https_proxy` 会撞键报
`MSB6001 … CL.exe 命令行开关无效`。构建前 `unset https_proxy http_proxy`（保留大写那份）。

**本轮未改任何代码**，故未新增/变更测试。修复 P0-2 后建议在 `test/e2e/ladder_ir_test.cpp` 加一条：
禁用网络 → 改别处 → `Undo` → 断言 `RungDisabled` 仍为 1。