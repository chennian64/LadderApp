# 梯形图 vs CODESYS 交互差异与 BUG 修复记录（第四轮 · 全部已修）

- 日期：2026-10-05（第四轮审查的落地实施）
- 基线：HEAD `af0edf5` + 工作树未提交改动
- 上游文档：`LD-CODESYS差异与BUG审查-2026-10-05-第四轮.md`（本轮审查报告）
- 结论：**审查报告里的 2 个 P0 + 3 个 P1 + 4 个 P2 全部已修并验证**

---

## 一、语义决策（用户拍板）

| 决策 | 选择 | 理由 |
| --- | --- | --- |
| ENO 机制 | **删除**（对齐"`$rung_top` 即 ENO"） | ENO 实参全仓只有写没有读，是装饰性的；LDmicro 一级梯级只有一个能量位，没有"每方块一个输出位"这回事。删除后串接名副其实。 |
| noEN=1 比较框 | **对齐 CODESYS 直通**（与数学族/MOVE 统一） | 此前同一 UI 开关两种产码语义（数学族直通、比较族仍门控）且都不报错。统一成直通。 |

---

## 二、改动清单

### P0-2 · 撤销快照漏 `disabled`（1 行）
- `third_party/ladder/circuit.cpp` · `DeepCopy` 的 `ELEM_SERIES_SUBCKT` 分支
- 补 `n->disabled = s->disabled;`
- **根因**：`AllocSubcktSeries()` → `CheckMalloc` → `HeapAllocQ(..., HEAP_ZERO_MEMORY, ...)`
  （`linuxLD.cpp:30-38` 确认会 `memset` 归零）→ 快照里 `disabled` 恒为 false。
- **后果**：禁用某网络 → 做别的编辑 → `Ctrl+Z` → 网络**静默复活并重新参与编译**，
  `intcode.cpp` 的 `if(_plc->rungs[i]->disabled) continue;` 失效。

### P1-1 · 粘贴路径绕过插入闸门
- `circuit.cpp` · `PasteElement`：补闸门检查（照抄 `MoveElement` 的拖放写法）
  - 总闸门：`if(!CanInsertOther && !CanInsertEnd) { CheckFree; return; }`
  - 终结符单独问 `CanInsertEnd`（COIL/JMP/LBL/RET/RES）
- `maincontrols.cpp` · `SetMenusEnabled`：把 `PasteElementMenu` 纳入置灰集合
  （`PasteRung` 是整梯级操作，不受这两个闸门约束，**不**置灰）
- **根因**：`PasteElement` 原先只查 `CanInsertComment` 就直接 `AddLeaf`，
  而 `AddLeafWorker` 的 `SELECTED_RIGHT` 分支（`:124-131`）无条件插到 `i+1`。
  拖放路径有闸门、粘贴路径没有。

### P1-3 · 监视态可改程序（2 处条件）
- `draw.cpp` · `CommitRubberBand`：补 `&& !_control->IsMonitor()`
- `draw.cpp` · 左键单击：补 `&& !_control->IsMonitor()`
- **根因**：两处都只判 `IsSimulate()`，而同文件其余 5 处入口
  （`:1258/:1270/:1556/:3728/:4423`）都成对判了 `IsMonitor()`。
- 框选产出的多选集会被后续 Del/拖动复用 → 监视态下框选能把元件变成"可删除目标"，
  违反 CODESYS"在线监视只读"。

### P0-1 · 删除 ENO 实参机制（横跨 5 个文件）
- `ldmicro.h`：删 `ElemMath`/`ElemCmp`/`ElemMove`/`ElemRange` 四处 `eno` 字段；
  `Dialogs::ShowMoveDialog/ShowCmpDialog/ShowRangeDialog/ShowMathDialog` 去掉 `char* eno` 形参
- `intcode.cpp`：删四处 `Op(INT_COPY_BIT_TO_BIT, ..., eno, stateInOut)`
- `circuit.cpp`：`LoadSeriesFromBuffer` 删四处 ENO 读取（**保留容错**：
  旧工程的 `"ENO"` 键取不到即返回空值，天然忽略不报错）；`SaveElemToBuffer` 删四处 ENO 写出；
  `EditSelected` 三处对话框调用去掉 `eno` 实参
- `simpledialog.cpp`：四个对话框去掉 ENO 输入框，**掩码逐个重算**（见下）
- `draw.cpp`：ENO 引脚**保留绘制**但实参置空（`QString()`）→ 只画引脚、不画实参小方块
- **为什么不删 ENO 引脚本身**：ENO 在 CODESYS 里就是"本框的输出能量"，在本引擎里
  等价于 `$rung_top` 本身，画出来是对的；去掉引脚反而会让框看起来没有输出。

**对话框掩码重算表**（`ShowSimpleDialogImpl` 的 bit 位 = 第 i 个框）：

| 对话框 | 原 nameCheck | 新 nameCheck | 原 optional | 新 optional | 删掉的 ENO 槽 |
| --- | --- | --- | --- | --- | --- |
| `ShowMoveDialog` | 0x15 (5框) | 0x5 (4框) | 0x1A | 0xA | bit4 |
| `ShowMathDialog`（双目） | 0x1D (5框) | 0xD (4框) | 0x12 | 0x2 | bit4 |
| `ShowMathDialog`（NOT/NEG） | 0x9 (4框) | 0x5 (3框) | 0x0A | 0x2 | bit3 |
| `ShowCmpDialog` | 0x7 (3框) | 0x3 (2框) | 0x04 | 0 | bit2 |
| `ShowRangeDialog` | 0x1F (5框) | 0xF (4框) | 0x10 | 0 | bit4 |

> ⚠️ 改掩码时注意 `optionalMask` 原来含 ENO 位，删掉后剩余位要逐位对齐，
> 别把描述框的可留空位一起删了。

### P1-2 · noEN=1 语义对齐（`intcode.cpp`）
- 比较族：`INT_CLEAR_BIT, stateInOut` 从**无条件**改为 `if(!l->d.cmp.noEN)` 包住
- RANGE 族：同上
- **RANGE 的 noEN=1 分支需要重写判定结构**：原来只有"清能量线 + 清判定位"，
  改成只清判定位。而 `INT_IF_VARIABLE_GRT_VARIABLE`（`>`）是唯一的变量比较码，
  **没有 LT** → 用 `ELSE` 反向表达 `op <= $max`：
  ```
  IF $max > op      → 超上限，CLEAR_BIT(bitName)
  ELSE IF op > $min → 仍在区间内，SET_BIT(bitName)
  ```
- 监控芯片显示源（P2-1）：比较/RANGE 的 `poweredAfter` 用 `bitName` 而非 `stateInOut`，
  否则"上游断电 + 条件成立"时芯片显示 TRUE 而实际输出 0（显示与实际相反）。

### P2-2 · 空 ENO 销的四类摘出 `boxWithEno`
- `circuit.cpp` · `WhatCanWeDoFromCursorAndTopology`：从 `boxWithEno` 摘掉
  `ELEM_RS` / `ELEM_CTC` / `ELEM_SHIFT_REGISTER` / `ELEM_LOOK_UP_TABLE`
- **理由**：这四类的数据结构（`ldmicro.h`）**没有 `eno` 字段**，`intcode.cpp` 无对应写入，
  画的 ENO 销是纯装饰。它们不改写 `stateInOut`，串接本就走默认的
  `CanInsertOther=TRUEQ`，列进 `boxWithEno` 只会让注释与实际能力不符。

### P2-3 · Redo 补 `Ctrl+Shift+Z`
- `maincontrols.cpp:376`：`setShortcuts({Ctrl+Y, Ctrl+Shift+Z})`
- 原先只给 `QKeySequence::Redo`（Windows 上解析为 Ctrl+Y），部分布局下 Ctrl+Shift+Z 无响应。

---

## 三、新增/改写的回归测试（`test/e2e/ladder_ir_test.cpp`）

### `TestRungDisableSurvivesUndo`（新，P0-2 护栏）
禁用第 2 级 → `UndoRemember()` → 改第 3 级注释 → `UndoUndo()`
→ **断言 `IsRungDisabled(1)` 仍为 true**，并再编译确认 `Y0_1` 不进符号表。
> 修复前这一步会失败（快照里 disabled 被归零成 false）。

### `TestEnoOutput`（改写，验 P0-1 + P1-2）
原测试断言的是"填了 eno 就产 `COPY_BIT(eno <- stateInOut)`"——被删的机制，
整个测试重写为三条新契约：
1. **旧工程容错**：带遗留 `"ENO"` 键的 MOVE/数学/比较工程照常编译，且**不产** COPY_BIT
2. **noEN=1 直通（比较族）**：`CLEAR_BIT($rung_top)` 计数比 noEN=0 **少 1**
3. **noEN=1 直通（RANGE）**：少 2（上下限两处），且判定位仍存在

> 🔑 **写这个测试时踩的坑（重要，下次直接复用）**：
> **不能用"`$rung_top` 上有没有 CLEAR_BIT"当门控判据** ——
> 触点自身就产 `CLEAR_BIT($rung_top)`（常闭触点靠它断流，`intcode.cpp` contacts 分支）。
> 也**不能断言框的判定位（bitName）上没有 CLEAR_BIT** ——
> 那是判定逻辑本身（条件不成立 → 判 0），带不带 EN 都该有。
> **唯一正确口径是计数差**：同一条梯级只改 `NoEN`，比 noEN=1 的
> `CLEAR_BIT($rung_top)` 少几条。第一版就是栽在这上面（先误判"触点不该有"，
> 再误判"判定位不该有"，两次都是断言写错、不是产品代码有问题）。

---

## 四、验证结果

**编译**：全量 `cmake --build --config Release` **EXIT=0**，无 error（仅既有 warning）。

**测试**：**24 个单套件 + 7 个 e2e 全绿**，全部单跑（未用 `-L unit` 全套串跑，
避免记忆里记录的 >8min 外层 timeout 假红）：

```
ladder_ir_test · varscope_test · common_test · stengine_test · fbd_test · sfc_test
ilengine_test · oop_test · polyglot_test · plcopen_test · crossref_test
library_test · persistent_test · irvm_test · irnative_test · runtime_io_test
runtime_lock_test · runtime_memory_test · runtime_force_test · device_protocol_test
ethercatsim_test · fake_bridge_test · network_config_test · complex_line_report_test
→ 全部 100% tests passed

ctest -L e2e → 7/7 Passed
```

**构建环境**：MSBuild 环境变量字典大小写不敏感，本机同时设了 `HTTPS_PROXY` 与
`https_proxy` 会撞键报 `MSB6001 … CL.exe`。构建前 `unset https_proxy http_proxy`。

---

## 五、未做（需用户决策/单独立项）

| 项 | 状态 | 说明 |
| --- | --- | --- |
| Ctrl+A 全选 / Ctrl+F 查找替换 / F5 在线离线 / Ctrl+End 跳末梯级 | **未做** | 审查已核实"全库无实现"，属功能增强非缺陷，需确认是否真要做 |
| 在线强制/撤强制 | **未做** | **架构性不存在**（全库无 force/unforce 概念），建议单独立项 |
| 边沿触点/线圈的 CODESYS 箭头样式 | **刻意不改** | 现为 P/N 字母路线，产码+绘制双侧已支持；CODESYS 用箭头属**风格差异非能力缺失**，改了会破坏 `DrawBoxMark` 统一标记设计 |
| P0-1 的"保留 ENO 作为可复用信号"方案 | **未做** | 已在报告中给出结构性改法（逐元素传位），但既然已决定删除机制，此路不再需要 |

---

## 六、本轮改动的文件清单

| 文件 | 涉及修复 |
| --- | --- |
| `third_party/ladder/circuit.cpp` | P0-2、P1-1、P0-1、P2-2 |
| `third_party/ladder/intcode.cpp` | P0-1、P1-2、P2-1 |
| `third_party/ladder/ldmicro.h` | P0-1（结构体 + Dialogs 声明） |
| `third_party/ladder/simpledialog.cpp` | P0-1（四个对话框 + 掩码） |
| `third_party/ladder/draw.cpp` | P1-3、P0-1（ENO 引脚实参） |
| `third_party/ladder/maincontrols.cpp` | P1-1（菜单置灰）、P2-3（Redo 键位） |
| `test/e2e/ladder_ir_test.cpp` | 新增 `TestRungDisableSurvivesUndo`；改写 `TestEnoOutput` |

---

## 七、复核方式

```bash
cd D:/Src/PLC/LadderApp/build
unset https_proxy http_proxy
cmake --build . --config Release
ctest -C Release -R "^ladder_ir_test$" --output-on-failure   # 单套件定位
ctest -C Release -L e2e
```

**定位失败必须用 `-R <单套件名>`**，别用 `-L unit` 全套输出下结论
（串跑 >8min，外层 timeout 会截断出假 "Failed"）。
GUI 对话框（掩码改过）建议再手跑一次 `--uitest` 看真实框面。