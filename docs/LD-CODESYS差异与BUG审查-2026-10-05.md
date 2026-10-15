# 梯形图 vs CODESYS 交互差异 & BUG 审查报告

- 基线：工作树 `2026-10-05`（HEAD `af0edf5`「基础指令增加」 + 未提交改动 254 文件 / +31832 −10703）
- 审查范围：`third_party/ladder/`（LD 画布与编译）、`editor/`（编辑器交互）、`irvm/` `runtime/`（执行侧）、`common/`（IR 模型）
- 结论口径：**差异** = 与 CODESYS 观感/交互范式的距离；**BUG** = 有实现但结果错、或会崩/丢数据/静默错值
- 说明：`.trae/documents/iec61131-3-coverage-audit.md`（9-29）里的大部分判定**已经过时**——该文之后又落了 §27.11~§27.20 共 11 轮修复。本报告以**当前代码实测**为准，并逐条标注审计报告的失效项。

---

## 一、总体结论

| 维度 | 状态 |
| --- | --- |
| CODESYS 风格交互（空段导线 / 插入点刻线 / 拖放幽灵 / 右键菜单 / 拉线 / 自动滚动 / 元件拖动） | **已基本落地**（`.zcode/plans/plan-sess_2fe1267d….md` 的四项方案全部实现） |
| LD 数据模型改动 | **零改动**（仍以 `ELEM_PLACEHOLDER` 表达空段，新旧工程双向兼容）—— 与方案一致 |
| 单元/端到端测试 | **29 个 unit 套件可跑，单跑全绿**（`ctest -L unit` 串跑会因单套件 30~90s 触发我的外层 timeout，**非真失败**；已单独复跑 `basic_instr_selftest_test` / `runtime_load_test` 均 Passed） |
| 剩余 CODESYS 差距 | **3 类结构性缺口**（EN/ENO 语义、方块串接、LD 前端类型） + **4 个真实 BUG** |

**一句话**：与 CODESYS 的**观感差距已基本拉平**，剩下的是**语义层**差距——EN/ENO 只是画上去的装饰、方块不能串接、LD 前端拿不到类型。真实待修 BUG 有 4 个（下面 P0/P1）。

---

## 二、已落地的 CODESYS 交互（无需再动）

这些是 `.zcode` 方案的四项，已在 `draw.cpp` / `drawwindow.h` / `circuit.cpp` / `EditorSettings` 全部实现：

1. **空梯级渲染** — `draw.cpp:2840` `ELEM_PLACEHOLDER` 分支按 `IsLdCursorStyle()` 分流：CODESYS 风格画贯通导线（`DrawLineF`），经典风格维持 `--`；两风格都补 `DrawSelectedBand` 选中带（此前点空段无反馈）。
2. **插入点刻线** — `draw.cpp:1499` `DrawInsertCursor()`：非仿真/监视、非手势中，按 `sel->selectedState == SELECTED_LEFT/RIGHT` 在 `SelectedPxRect` 边缘画竖刻线 + 三角。接入 `PresentOverlays` 层序（`draw.cpp:4076`）。
3. **拖放幽灵预览** — `draw.cpp:1448` `DrawDropHighlight()`：虚线落格框 + `setOpacity(0.45)` 叠画默认叶；`m_ghostDraw` 守卫（`drawwindow.h:197`）挡住显示矩阵/走线表登记；`GhostFillLeaf`（`draw.cpp:1299`）按 MNU 码填默认值。
4. **风格开关持久化** — `EditorSettings::LdCodesysStyle()`（键 `editor/ldCodesysStyle`，默认 true，稀疏落盘）；`OptionsDialog` 编辑器页单选组；`EditorWindow.cpp:1705` 监听推送 `EditorServices::SetLdCursorStyle()`。

另外这批还顺带落地了（超出原方案）：框选多选 `MultiSel`、跨页剪贴板（`_rungBuffer/_selectBuffer` 改 static）、支路换序/删除、元件拖动 `DragMoveSelectedElement`、走线段选中、网络表头原地改名/注释、禁用网络、撤销深度 32→64、元件级右键菜单、自动滚动。

---

## 三、与 CODESYS 的剩余差异（结构性，非观感）

### 差异 1：EN/ENO 只是"画上去的"，运行期不认 —— `[静默错]`

**现象**：`ElemMath` / `ElemCmp` / `ElemRange` / `ElemMove` 有 `noEN` 字段（`ldmicro.h:349,355,381`），`draw.cpp:2221~2311` 按它决定画不画 "EN/ENO" 引脚行；但 **`intcode.cpp` 全文件 0 处读 `noEN`**（实测 `grep -c noEN intcode.cpp` = 0）。

**后果**：
- 插入"无 EN/ENO 版本"的方块（CODESYS 式能量线穿框），**产码仍走 `Op(INT_IF_BIT_SET, stateInOut) … Op(INT_END_IF)`**（数学族 `intcode.cpp:1811`，比较族 `1556`，SHIFT_REG/LUT 同型）→ 该框**实际仍受供电控制**。用户在框上看到的"直通"是假的。
- **功能块永不产出 ENO 变量**：`ElemStCall`（`ldmicro.h:396`）没有 ENO 输出字段；`INT_COPY_BIT_TO_BIT` 链只服务触点/线圈。
- 对比：**ST 侧已有完整 EN/ENO**（`stengine_test.cpp:5008` 断言 `ENO := EN;` + `IF EN THEN…`；`runtime_task_test.cpp:684` 端到端验证 EN=FALSE 体不执行、ENO 跟随 EN）。**LD 侧没有** —— 同一工程里 ST 有、LD 无，是最刺眼的不一致。

**修复方向**：① codegen 尊重 `noEN`（`noEN==1` 时跳过 `IF_BIT_SET/END_IF` 包裹）；② 给 `ElemStCall`/数学族/比较族加 ENO 输出实参字段，按 CODESYS 语义在框后 `INT_COPY_BIT_TO_BIT(enoVar, stateInOut)`。工作量大头在 ②（要动序列化 + 引脚绘制 + 对话框）。

### 差异 2：LD 功能块不能串接 —— `[缺失]`

`circuit.cpp:1831~1879` `WhatCanWeDoFromCursorAndTopology()`：选中 `ELEM_COIL/RES/RS/JMP/LBL/RET/ADD/…/MOVE`（一整串末端元件）且方位是 `SELECTED_RIGHT` 时，**`CanInsertEnd = CanInsertOther = FALSEQ`** → 其后不能再插任何东西。**一梯级至多一个末端元件**，无法表达 CODESYS 的"多框链"（如 `TON → CTU → MOVE`）。

注：这条**不是回归**——是 LDmicro 原生模型的限制；`.zcode` 方案也明确说"数据模型零改动"。但它是与 CODESYS 的**最大语义差距**，CODESYS 用户会第一时间撞上。

### 差异 3：LD 前端拿不到类型，REAL 只在"能猜到时"出现 —— `[部分]`

REAL 通道**已经打通**（`intcode.cpp:1772` `ClassifyOperand` 三态判定，宿主经 `LdVarTypeTable` 传入声明表）；但：
- `ElemLeaf` 只存 `char[MAX_NAME_LEN]` 操作数文本，**编译期无类型**；纯名字 `speed` 若声明表查不到 → `OPND_UNK` → **保守走整数路径**（`intcode.cpp:765` 的 `TODO(类型面)` 明写）。
- 后果：声明表没喂进来（或独立跑 `ldmicro`）时，REAL 只认"字面量带小数点"一种情况。
- RANGE 是纯整数比较（`intcode.cpp:1563` 显式 `RejectRealInIntPath` 拦实数常量）→ LD 画不出 CODESYS 那样的实数范围比较。

---

## 四、待修 BUG 清单（按优先级）

### 🔴 P0-1：EtherCAT DC 时钟参数单位错误 + 调用时序错 —— 直流同步实际无效

`runtime/RuntimeEngine.cpp:2875`：
```cpp
bridge_.SetDCParam(a.slave, static_cast<unsigned>(EffectiveCycleUs()), 0);
```
- **单位错**：SOEM `ec_dcsync0` 的 cycletime 惯例是 **ns**（SOEM 自身示例 `EtherCatManager.cpp:934` 就传 `8000000` 表示 8ms）。这里传 `EffectiveCycleUs()`（典型 1000 表示 1ms），**少了 1000 倍**。
- **时序错**：`SetDCParam` 在 `bridge_.Init()` 之后、`bridge_.Config()` **之前**调用，而真正的 `ec_configdc()` 在 `EtherCatManager.cpp:715`（在 `Config()` 里）。DC 参数在 `ec_configdc` 之前设置，**是否被沿用未验证**。
- 代码注释自己都写了"若驱动 DC 同步异常需改为 ns"。**这是一个已知但未修的定时炸弹**——多轴等距同步场景会随机抖动/丢步。

**修复**：`SetDCParam(a.slave, EffectiveCycleUs() * 1000u, 0)`，并把 DC 参数设置移到 `Config()` 内部 `ec_configdc()` **之后**。

### 🔴 P0-2：LD 有 EN/ENO 观感但无 EN/ENO 语义

即"差异 1"。**最危险的点**：用户以为插的是"直通"方块，实际受供电控制 → 程序逻辑与图纸不符，且**不报错**。属"静默错值"。

**修复**：至少先让 codegen 尊重 `noEN`（低成本、当天可完成），ENO 输出通道作为独立任务。

### 🟠 P1-1：`IsIO()` 只认单一 ESI 标识，其它从站 IO 恒判为非 IO

`third_party/ethercat/EtherCatManager.cpp:222-224`：
```cpp
return ec_slave[slave].eep_man == 0x00884443 && ec_slave[slave].eep_id == 0x000B6;
```
**硬编码单一厂商/型号**。任何其它 IO 从站（第三方耦合器、远程 IO 模块）都被判成"非 IO" → 输入不采样、输出不推送。现场换一块 IO 卡就是**全通道失效**。

**修复**：按 ESI/PDO 拓扑判定（有输入/输出 PDO 即视为 IO），或做成设备目录可配置项。

### 🟠 P1-2：EtherCAT IO 映像宽度折叠成 1 bit

`runtime/RuntimeEngine.cpp` 的输入/输出交换处把任意 `BYTE/WORD/DWORD` 折叠成 `bool`：
```cpp
SetVar(b.name, GetIO() ? 1 : 0);   // 输入
GetVar(b.name) != 0                 // 输出
```
`EsiImportDialog.cpp:122-124` 读了 `BitLen`，却只保留 **bit0**（`:157-158`）。**4~32 位的过程数据（如编码器值、模拟量）在 IO 映像里直接丢高字节**，且无告警。

**修复**：IO 映像按声明位宽整型承载，`EsiImportDialog` 保留完整 `BitLen`。

### 🟡 P2-1：LD 触点/线圈对话框不接受 IEC 地址

`contactsdialog.cpp` / `coildialog.cpp` 里 `%IX/%QX/%MW0.3` 仍被拒（原审计 §2-B5 判定**仍成立**）。ST 侧 `%` 已是词法 token 且可编译（`StEngine`），**LD 侧前端没跟上** → 同工程里 ST 能写、LD 不能画。

**修复**：放开对话框对 IEC 地址的校验，落到"工程级符号名→bit 映射"。

### 🟡 P2-2（观察项）：`MAX_RUNGS = 99`

`ldmicro.h:503`。CODESYS 无此上限。99 个网络对中大型程序偏紧，且**超限行为未验证**（是否报错还是静默丢）。建议：要么给明确诊断，要么动态化。

### ✅ 原审计报告**已失效**的判定（勿再据其施工）

以下 11 条在 9-29 之后已修，实测确认：

| 原判定 | 现状 | 证据 |
| --- | --- | --- |
| `NEG` 语义分裂（仿真 `~x&0xffff` vs 运行期算术取负） | 已统一为算术取负 | `simulate.cpp:843-845` |
| `MOD` 除零 SIGFPE | 已防护（除零置 0） | `simulate.cpp:829-841` |
| `DIV` 除零崩进程 | 已防护 | `simulate.cpp:891-905` |
| `MarkUsedVariable` 恒返回 nullptr → 校验器失效 | 已修（返回值有意义） | `simulate.cpp:319-331` |
| 载入旧工程即崩（`oops()` = `exit(1)`） | 已改降级为"报警一次并结束本段" | `simulate.cpp:1022-1024` |
| `MAX_INT_OPS` 无越界检查 | 已加护栏 | `intcode.cpp:353,417,432` |
| 无 `RETAIN` 落盘 | 已落盘（`BootProject::SaveRetain`） | `Persistence.cpp:138,234` |
| 无 `CONFIGURATION/RESOURCE/TASK` | 已实现 ST 侧 | `StEngine.hpp:429-553` |
| 无 `VAR_ACCESS/VAR_CONFIG` | 已实现 | `StEngine.hpp:488-520` |
| 工具箱 8 个死条目点击无反应 | 已从工具箱移除 | 全仓无 `MNU_PERSIST` 等引用 |
| 无在线强制/撤强制 | 已落地（LA1 三服务码 + 测试） | 审计 §27.13、`runtime_force_test` |
| 阻塞式运动指令压在 `varsMtx_` 内冻 UI | 已移出锁外派发 | `RuntimeEngine.cpp:3021-3026` |
| `Quit()` 无条件 join 卡死进程 | 已改 5s 有界等待 + 点名 | `RuntimeEngine.cpp:2963-2975` |

---

## 五、建议修复顺序

1. **P0-1 DC 时钟**（一行改 + 一次移位，风险低、收益高）
2. **P0-2 codegen 尊重 `noEN`**（小改，止血"图纸与逻辑不符"）
3. **P1-1 `IsIO` 硬编码**（换 IO 卡就废，必须按 PDO 判）
4. **P1-2 IO 映像位宽**（丢高字节，静默错值）
5. **P2-1 LD 接受 IEC 地址** / **P2-2 MAX_RUNGS**
6. **差异 2/3（方块串接、LD 前端类型）**：属架构级，建议单独立项，不要与上面混做

---

## 附录：复核方式

```bash
cd build && ctest -C Debug -L unit          # 29 套件；单套件最长 ~90s，全套 >8min
ctest -C Debug -R "<单套件名>" --output-on-failure   # 定位单点失败用这个，别用全套
```

本轮实测：`basic_instr_selftest_test`、`runtime_load_test`、`common_test`…**单跑全 Passed**。
`ctest -L unit` 串跑时的 "Failed" 是本机外层 `timeout` 截断所致，非测试真失败。

---

## 六、修复完成记录（2026-10-05 二轮）

上表 4 个 BUG + 2 个 P2 **全部修复并验证**。构建命令用的 `Release`（`unset https_proxy http_proxy`，见下）。

| 项 | 落点 | 验证 |
| --- | --- | --- |
| P0-1 DC 时钟单位 | `runtime/RuntimeEngine.cpp`（`*1000u`）、`runtime/EtherCatBridge.h`（单位契约注释） | 编译通过；DC 时序本已正确（见备注） |
| P0-2 codegen 尊重 `noEN` | `third_party/ladder/intcode.cpp`（数学族 + MOVE 条件门控；比较族不变） | 新 `TestNoEnCodegen` |
| P1-1 `IsIO()` 硬编码 | `third_party/ethercat/EtherCatManager.cpp`（改按 PDO 拓扑） | `ethercatsim_test` |
| P1-2 IO 映像位宽 | `common/ProjectDoc.hpp|.cpp`、`runtime/RuntimeEngine.h|.cpp`、`runtime/ModbusMap.cpp`、`editor/EsiImportDialog.cpp`、`editor/EtherCatConfigDialog.cpp` | 新 `TestWideIoBitBinding` + `common_test` 往返 |
| P2-1 LD 接受 IEC 地址 | `third_party/ladder/{contactsdialog,coildialog,lutdialog,simpledialog}.cpp` + `ldmicro.h` 的 `kOperandNamePattern`；**codegen 侧** `intcode.cpp` 的 `OperandLooksLikeExpression` 放行 `%` 地址 | `TestOperandExpressionGuard` 用例⑤ |
| P2-2 MAX_RUNGS 诊断 | `third_party/ladder/circuit.cpp`（`InsertRung`/`PasteRung` 消息带当前/上限数字） | 编译通过 |

**备注（对审查原文的更正）**：P0-1 的"调用时序错"不成立 —— `SetDCParam` 只**存**参数，
真正的 `ec_configdc`+`ec_dcsync0` 在 `bridge_.Config()→ConfigDC()`（`EtherCatManager.cpp:404-426,713-720`），
原本就在 `BuildIo` 之前完成配置，时序无需调整；**只有单位错**（µs 当 ns），已修。

**测试结果**：`ctest -C Release -L unit`→31 套件全 Passed；`-L e2e`→7 套件全 Passed。

**构建环境坑**：MSBuild 的环境变量字典**大小写不敏感**，本机同时设了 `HTTPS_PROXY` 与 `https_proxy`
会撞键报 `MSB6001 … CL.exe 命令行开关无效`。构建前 `unset https_proxy http_proxy` 即可（保留大写）。

---

## 七、三条结构性差距的落地（2026-10-05 三轮）

第三节列的三条结构性差异（非观感）**全部落地**。前两条属"语义打通"，第三条是"类型面收口"。

### 差异 1：EN/ENO —— 语义 + ENO 输出实参

第 ① 步（codegen 尊重 `noEN`）在二轮已随 P0-2 完成；本轮补 **第 ② 步：ENO 输出实参**。

| 项 | 落点 | 说明 |
| --- | --- | --- |
| 结构字段 | `third_party/ladder/ldmicro.h`：`ElemMath`/`ElemCmp`/`ElemMove`/`ElemRange` 各加 `char eno[MAX_NAME_LEN]` | 空 = 不引出 ENO（旧工程行为不变） |
| 产码 | `intcode.cpp`：MOVE / 数学族 / 比较族 / RANGE 在框体之后 `if(noEN==0 && eno[0]) Op(INT_COPY_BIT_TO_BIT, eno, stateInOut)` | CODESYS 语义：ENO = 本级供电（框执行了即为真）；比较/RANGE 与判定结果同值 |
| 序列化 | `circuit.cpp` 的 `SaveElemToBuffer`/`LoadSeriesFromBuffer`：`ENO` 键稀疏写出（仅非空时）+ 读回 | 旧工程无 `ENO` 键 → 空，兼容 |
| 引脚绘制 | `draw.cpp` 的 `InsnBoxSpec`：ENO 引脚的第二个字段（实参槽）填 `eno` | ENO 引脚的实参名随框画在框外小方块上 |
| 对话框 | `simpledialog.cpp`：`ShowMoveDialog`/`ShowMathDialog`/`ShowCmpDialog`/`ShowRangeDialog` 各加一个 "ENO (BOOL, optional)" 输入框；`ldmicro.h` 的 `Dialogs::` 声明同步加 `char* eno` 形参 | 变量槽（进符号表查名），留空即不引出 |

> **ElemStCall 不需改**：它的 ENO 走 ST 接口的隐式 `ENO` 形参（`StLink::ExpandStCalls`
> 已按 `VAR_OUTPUT ENO` 做 `OP_ENO_PUSH/POP` 与 `=> ` 拷回，见 `stengine_test.cpp:5008`），
> 在"输出映射"里填 `ENO=某变量` 即可拿到，无需新字段。

**测试**：新增 `TestEnoOutput`（`test/e2e/ladder_ir_test.cpp`）——MOVE/数学/比较填了 `ENO` 时
产物含 `COPY_BIT(eno <- stateInOut)`；不填、或 `NoEN=1`（无引脚）时不产。

### 差异 2：LD 功能块串接

**根因**：`WhatCanWeDoFromCursorAndTopology()`（`circuit.cpp`）在 `SELECTED_RIGHT` 方位把
一整组元件（含数学/MOVE/RS/移位/LUT，以及线圈/JMP/LBL/RET）的两个插入闸门**全关**，
框后再插不进元件 → 一梯级至多一个功能块。

**修复**：只在这条分支上放开**有 EN 输入 + ENO 输出的方块**（数学 14 种 + `ELEM_MOVE` +
`ELEM_RS` + `ELEM_CTC` + `ELEM_SHIFT_REGISTER` + `ELEM_LOOK_UP_TABLE`），令
`CanInsertOther = TRUEQ`；**不动**真正的末端元件 —— `ELEM_COIL`（梯级终结符）、
`ELEM_JMP`/`ELEM_LBL`/`ELEM_RET`（其后是死代码）维持原样。

> 比较族 / `ELEM_RANGE` / `ST_CALL` / 定时器 / 计数器 / 伺服**走不到该分支**，
> 默认 `CanInsertOther = TRUEQ`、**本来就能串接**（本轮未改，只是确认）。
> 拓扑层插入机制本就支持"往系列子电路 `i+1` 插"（`AddLeafWorker` 的 `SELECTED_RIGHT`
> 分支），所以本次**只改闸门、不加新元件类型**。

**附带**：`circuit.h` 加一对只读出口 `GetCanInsertOther()` / `GetCanInsertEnd()`（自检/UI 使能需要）。

**测试**：新增 `TestBoxChaining` —— 一条梯级里串接 2~3 个方块（MOVE→ADD→线圈、
方块→比较→线圈），断言每条指令都产出、且都受本级供电门控（不塌成一条、不被短路）。

### 差异 3：LD 前端类型面收口

二轮已把宿主声明表（`MakeLdVarTypes`，来源 `VisibleVarDecls`：globals + POU 变量 + ioBit
通道 + 轴状态位）喂进 `ClassifyOperand`。本轮**关掉 `intcode.cpp:765` 的 `TODO(类型面)`**，
补齐两条"语法自证、不必查声明表"的形态：

- **变量.位**（`speed.0`）：声明表里只有基名 `speed`，整串查不到 → 以前落 `OPND_UNK`；
  现在显式判成**整数（位访问恒是 BOOL 语义）**，即便基名是 REAL 也**不升级** ——
  否则 `MOVE dest := speed.0` 会把位按双精度读成 0.0/1.0 再写回整型槽。
- **直接地址**（`%IW4`/`%MD8`/`%QX2`）：地址自带位宽，归整数路径（地址区没有 REAL 形态）。

三条来源现在覆盖 LD 操作数的全部合法形态：① 宿主声明表（纯名字）② 字面量自证（小数点/指数）
③ 语法自证（位访问/直接地址）；三者都查不到才落 `OPND_UNK` 兜底。

**测试**：`TestOperandExpressionGuard` 新增用例⑥ —— 声明 `speed:REAL` 时
`ADD speed := speed + 1` 走浮点路径；`speed.0` 与 `%MW8` 参与 `MOVE` 时**不得**出现浮点 Op。

### 三轮测试结果

`ctest -C Release`：unit + e2e 全绿（详见下一节构建/复核）。

---

## 八、第四轮：复核前三轮 + 新修清单（2026-10-05 上午，独立复核）

本轮先把 §六/§七 的"已修"逐条对着代码验一遍（结论：EN/ENO 四类存取对称、IEC 地址端到端通、
`TODO(类型面)` 已关、LD 诊断带梯级坐标进上位机、`--shot` 退出码 0 —— 这些都成立），
然后修掉复核中发现的**只修了一半**与**新引入**的问题。全量门：`ctest -C Release -L unit` 31/31、
`-L e2e` 7/7、`ladderEditor --selftest` 与 `ladderRuntime --selftest samples/e2e_sample.ldproj`
都 `SELFTEST OK`；出图 A/B（同一个 exe、只换 `ladder.dll`）105 张里 104 张逐字节相同，
唯一差异是 `st_monitor.png` 多出"已进入在线监视…只读"这条提示（本轮有意加的）。

### 8.1 对 §六/§七 的更正（三处"已修"当时并不成立）

| 项 | 当时的判定 | 实况（复核） | 本轮处置 |
| --- | --- | --- | --- |
| 框串接 | 已放开 | `circuit.cpp:1886` 只开了 `CanInsertOther`，`CanInsertEnd` 仍 `FALSEQ`；而 `AddMove`/`AddMath`/`AddCoil`/`AddRs`/`AddShiftRegister`/`AddLookUpTable`/`AddCounter(CTC)` 第一步就 `if(!CanInsertEnd) return` → 框后仍插不进第二个框和线圈。`TestBoxChaining` 是手写 JSON 绕过闸门的 | 两个闸门一起按"带 ENO 的方块"放开（线圈/JMP/LBL/RET 仍是终结符）；新增 `TestChainingGate` 走**真实闸门 + 真实插入**，并复核链上每个方块各自门控 |
| IO 位宽 | 4~32 位不再折叠 | ① 对话框允许 `bits=64`、`ProjectDoc.cpp:264` 原样写盘、`:393` 只认 1..32、`:1271` 整份装载 `return false` → **存完打不开**（已用 `ladderRuntime --selftest` 复现）；② 4/12/24 这类部分字节宽度仍被降成 1 位 | ① 读侧夹住 + 记 `ProjectDoc::loadWarnings` 点名，写侧同口径夹住，宿主装载后把降级打到消息面板；② `EsiImportDialog` 照抄 ESI 的 `BitLen`（≤32），运行期把占位取整到 IEC 的 1/2/4 字节档位，地址尺寸码跟着**实际占位**（`IoBitSlot::bytes`）而不是跟着 `bits` 猜 |
| ENO 留空 | 留空即不引出 | `simpledialog.cpp:51` 的 `NoCheckingOnBox` 声明了、`:380` 读了，**全树无赋值** → 空字段一律报 `Empty textbox; not permitted` 且不写回；填过的 ENO 再也删不掉（描述框同理） | 删掉这张死表，改由 `ShowSimpleDialogImpl(..., DWORD optionalMask)` 点名可选槽（ENO + 全部描述框，含定时器/计数器）；描述框按 `MAX_COMMENT_LEN` 收、其余按 `MAX_NAME_LEN` |

### 8.2 本轮新修（§四/§五 之外，复核时新发现的）

1. **在线监视态根本不锁编辑**（P0，CODESYS 差距里最刺眼的一条）：`IsMonitor()` 返回 `_fromLD`，
   而 `_fromLD` 只在 `Init(ld)` 传非空时为真，宿主永远 `mc->Init()`（`EditorWindow.cpp:3048`）→
   画布上 29 处 `IsSimulate()||IsMonitor()` 编辑闸门全部空转，实时值已经灌在图上却还能改元件。
   处置：`MainControl` 加独立的 `_monitorMode`（不复用 `_fromLD`，那个还带"工程来自 .ld"的菜单语义），
   `applyMonitorStateToTabs()` 把 `m_monitorState` 下发给每个 LD 页；进入监视态补一条只读提示。
2. **编辑器仿真不做声明位宽补注**（P0，静默错值）：`intcode.cpp` 把移位/旋转/按位 NOT 的 `literal`
   留 0 并注释"宿主装载期补注"，可 `StAnnotateOpBits` 只在 `RuntimeEngine.cpp:2647` 与
   `StDebugger.cpp:34` 调用，`Simulate::SimulateIntCode` 吃的是原始码 → 同一个 WORD 在画布仿真里
   按 2^64 涨、下机按 2^16 绕。处置：产码期就带上宽度（`LdVarTypeEntry` 新增 `bits`，由宿主用
   stengine 的基本类型表算好递进 —— ladder.dll 不链 stengine，不能在库里再写一张表）；
   顺带修 `simulate.cpp` 的 SHL 缺"移后再掩"（`IrInterpreter` 前后各掩一次）。
   回归：`TestShiftWidthLiteral`（WORD 目标→16、BYTE 源→8、无声明表→0 不许瞎猜）。
3. **`oops()` 在绘制/装载路径 = `exit(1)`**（P0，整个 IDE 消失）：`DM_BOUNDS` 越界走 `oops()`，
   而 `CheckBoundsUndoIfFails` 只在能撤销时兜底，装载后撤销栈是空的（`UndoFlush`）→
   一条宽度超过 `DISPLAY_MATRIX_X_SIZE=32` 的梯级就能带走进程。处置：新增 `DM_OUT_OF_BOUNDS`
   判据 + `DrawWidget::ReportRungTooWideOnce`（每轮重建最多报一条），越界改成"跳这一格 + 可见诊断"。
4. **显示矩阵越界读写**（P0，内存安全）：`ELEM_COMMENT` 铺行按 `ColsAvailable`（布局宽度，
   缩小视图时可远超 32）写 `DisplayMatrix[i][gy]`；`FindSelected` 的 `DisplayMatrix[i+1][j]`
   不夹表尾；`SelectElement`/`MoveCursorMouseClick`/`EditElementMouseDoubleclick` 只挡负数。
   处置：登记只到表宽、`i+1` 夹住、表外坐标一律"那里没有元件"。回归：`TestMatrixBoundsGuard`。
5. **属性对话框把操作数名截到 17/20 字符**（P0，静默重绑）：`contactsdialog.cpp:57-76`、
   `coildialog.cpp:38-45`、`resetdialog.cpp:116`、`lutdialog.cpp:384-387` 写死 16/20，
   而字段是 `MAX_NAME_LEN=128`、拖拽入格用全宽 → 先拖长名变量再双击确认，触点就被换成另一个名字。
   处置：新增 `LdUtil::CopyBack`（超长报可见诊断），四个对话框全部收口到它。
6. **`IsIO()` 换了一种厂商耦合**（P1）：`ibits>16||obits>16` 仍假设"过程数据前有 16 位状态头"，
   标准 16 点 DI 模块（`Ibits==16` 全是用户数据）照样判非 IO；且 `Config()` 现在会对这类从站跑
   `ConfigIO()`，写私有对象 `0xF050/0xF030`、重指派 `0x1c12/0x1c13` → 把第三方 ESI 自带的 PDO
   映射覆盖掉（SDO 返回值全丢）。处置：状态头降级成**型号属性** `HasIoStatusHeader()`，
   判 IO 只看拓扑（剥掉本型号状态头后还有过程数据），`GetIO/SetIO/GetInputCount/GetOutputCount`
   跟着它剥，`ConfigIO()` 只对本型号执行。
7. **LUT"按字符串编辑"读不写回**（P1）：`circuit.cpp:3612` 读 `EditAsString`，存盘分支不写 →
   勾选存盘即丢。处置：稀疏写回（false 是缺省）。回归：`TestLutEditAsStringRoundTrip`（正反两向）。
8. **交叉引用索引漏大半 LD 操作数**（P1）：`CrossRefIndex.cpp` 白名单只有
   `Name/Src/Dest/Op1/Op2/Instance`，缺 RANGE 的 `Max/Min/Base/Op`、RS 的 `Set/Reset/Q`、
   定时器 `Delay`、计数器 `Max`、LUT `Index`、伺服 5 个实参、以及新加的 `ENO`。
   处置：补齐白名单；ST_CALL 的 `Mapping` 单独只取等号右边（形参名不在工程变量空间）。
9. **`_comments` 跨工程残留**（P1）：装载只在键存在时覆盖、`NewProgram` 不清 →
   上一份工程的描述被写进新工程。处置：装载无条件覆盖、新建清空。
10. **`ST_CALL` 在画布仿真里静默不执行**（P1）：`simulate.cpp` 直接 `break`，画布上"点动没反应"
    而下机会动。处置：按 opcode 报一次诊断（不结束本段）。**真正的展开仍缺** ——
    需要 ladder.dll 复用 `StLink::ExpandStCalls`，而它不链 stengine，属架构级，见 8.3。

### 8.3 仍与 CODESYS 有差距（本轮评估后**有意没做**，附理由）

- **多选复制/剪切**：`CopyElement`/`MoveElement` 只序列化 `Selected` 一个，多选删除已实现。
  要补齐得先定"多个元件粘贴到光标处"的排布与冲突语义（跨梯级怎么办、锚点取谁），
  属设计而非改代码，不建议顺手做。
- **拖变量改操作数**：CODESYS 拖到已有元件上是改它的操作数，我们仍是插一个新触点
  （`AddOperandAtCursor` 的注释里写明"拖进来十有八九是想加条件"是刻意的）。
  要改就得先定"落在哪个槽"的规则（数学框有 Dest/Op1/Op2 三个），同样是设计题。
- **`ELEM_OPEN` 没有创建入口**：渲染/序列化/产码/仿真都在，只有菜单码 `MNU_INSERT_OPEN` 是空的。
  **这不是差距** —— "断路"是 LDmicro 的概念，CODESYS 的 LD 面板里没有它，补入口反而偏离标杆；
  保持"只读旧工程"。同理 `ELEM_SHORT`。
- **"线圈可进支路"经核对不是缺陷**：IEC/CODESYS 都允许并联腿末端各放一个线圈（双线圈写法），
  模型里线圈之后 `CanInsertEnd=FALSEQ` 已经保证它是所在串联链的末端。
- **~~FBD/SFC/IL 画布在线态不锁编辑~~ —— 已在 §8.5 补做**（本轮先记为欠账，随后同一天落地）。
- **`noEN` 只覆盖 4 类方块是**正确的**：CODESYS 里定时器/计数器/功能块调用总是带 EN/ENO，
  没有"无 EN/ENO 版本"。本轮补的是**点名**：工具箱那个开关是全局的，对不适用的元件
  现在会报一条"该元件总是有 EN/ENO"，不再默默按带 EN 的版本插。
- ~~其余结构性欠账不变：LD/SFC 的 PLCopenXML 交换~~（**已落 10-14**：LD/SFC 双向，判据 `plcopen_test`，
  落地记录 `docs/IEC61131-10-LD-SFC图形交换落地记录-2026-10-14.md`）、
  LD 断点与图上高亮（需要"Op → 元件 id"映射，与 FBD 同批做）、`PERSISTENT` 掉电落盘、
  热重装、`MAX_RUNGS=99` 与画布 32 列上限。

### 8.4 第五轮：FBD/SFC/IL 在线态锁编辑（同 8.2-1 口径补齐）

8.2-1 只锁住了 LD 画布。同一判据在另外三种语言上是缺的：**FBD/SFC 画布在线照改**，
而 ST/IL 正文的只读是 `startDebug`/`stopDebug` 里各写一遍 `setReadOnly` —— 两套独立写入
同一个标志，于是出现三种漏子：FBD/SFC 根本不锁、`stopDebug` 无条件解锁（还在线时把正文放开）、
`stopRemoteDebug` 那条分支提前 `return`（**设备调试退出后 ST/IL 正文永久只读**）。

处置是把"正文只读"收成**一个派生判据** `EditorWindow::applyBodyReadOnly()`：
判据 = `runtimeActive()`（在线引擎在跑 / 画布内建仿真 / 本地调试会话 / 设备调试会话），
按页签类型分发到各自的锁上 —— 文本控件 `setReadOnly`，图形画布 `SetEditLocked`
（画布不是文本控件，没有 readOnly，只能自己把改图入口停掉）。
`startDebug`/`stopDebug`/`stopRemoteDebug` 里原来那三段手写 `setReadOnly` 全部删掉，改为调它；
`applyMonitorStateToTabs()` 末尾也调它，所以运行中才新开的页签同样进得来。

画布侧新增：

- `FbdScene::SetLocked(bool)` + `FbdEditor::SetEditLocked(bool)`：右键菜单整条不走、
  `EditItemProperties`（双击与右键"属性…"的汇合点）直接返回、`mousePressEvent` 退回基类
  普通选中（拖引脚起线/抓端点改接停摆）、图元摘掉 `ItemIsMovable`、`DeleteSelected`/
  `AddStep`类改图命令早退；顺带把 Del 键从"直连 scene"改成走编辑器这一层，否则锁拦不住。
  选中、滚动、缩放、值芯片、诊断标红都不受影响。
- `SfcScene::SetLocked(bool)` + `SfcEditor::SetEditLocked(bool)`：同一形状。
  **注意**：锁的是手势（`SfcStepItem`/`SfcTransitionItem` 的 `mouseDoubleClickEvent`）
  而不是 `EditStepDialog`/`EditTransitionDialog`/`EditActionsDialog` 三个函数本身 ——
  `--shot` 的截图兜底路径要直开这些对话框（`main.cpp:1808` 起），锁函数会把视觉验收打断。
- `updateEditState()`（编辑菜单）：运行态下撤销/重做/剪切/粘贴/删除置灰，**复制留着**
  （它不改图，CODESYS 在线态也允许复制走）。否则用户只会觉得"点了没反应"。

验证（判据是"图有没有变"，并且带正对照，防止"命令本来就无效"被当成"锁生效了"）：

- `LD_UICHECK=1 ladderEditor` → `sfc: online edit lock: PASS (frozen=1 unlockedWorks=1)`；
- `ladderEditor --shot` → `fbd: online edit lock: PASS (frozen=1 unlockedWorks=1)`，109 张截图数量不变；
- 全量门：`ctest -C Release` unit 31/31、e2e 7/7、network 11/11 全绿，`--selftest` 两个 `SELFTEST OK`。

> 并行会话在这期间也往 `applyMonitorStateToTabs()` 里加了一份 FBD 下发、并在 `FbdEditor.cpp`
> 写了第二个 `SetEditLocked` 定义（`error C2084` 撞出来）。已归一：定义留一份，
> 画布锁**只由 `applyBodyReadOnly()` 单点下发**（判据 `runtimeActive()` 比 `m_monitorState` 宽，
> 本地调试会话也算），两处都写就是又回到"各锁各的"。


### 8.5 本轮改动清单（按文件）

`third_party/ladder/`：`maincontrols.h`（`_monitorMode`/`SetMonitorMode`）、`ldmicro.h`（`LdUtil::CopyBack`）、
`miscutil.cpp`（同上实现）、`draw.cpp`+`drawwindow.h`（`DM_OUT_OF_BOUNDS`、`ReportRungTooWideOnce`、
注释行登记夹到表宽、Tab/Shift+Tab 走格）、`circuit.cpp`+`circuit.h`（串接闸门、`NoteNoEnNotApplicable`、
LUT `EditAsString` 回写、`_comments` 清空、表外坐标与 `FindSelected` 夹住）、
`intcode.cpp`+`intcode.h`（`FindDeclaredBits` + 移位/NOT 产码带宽度）、`export.h`（`LdVarTypeEntry.bits`）、
`simulate.cpp`（SHL 移后掩码、ST_CALL 点名）、`simpledialog.cpp`（`optionalMask` 取代死表）、
`contactsdialog.cpp`/`coildialog.cpp`/`resetdialog.cpp`/`lutdialog.cpp`（收口到 `LdUtil::CopyBack`）。
`common/`：`ProjectDoc.hpp|.cpp`（`loadWarnings`、`bits` 读写两侧夹住）。
`runtime/`：`RuntimeEngine.h|.cpp`（`IoBitSlot::bytes`、占位取整、地址尺寸码跟占位走）、
`third_party/ethercat/EtherCatManager.h|.cpp`（`HasIoStatusHeader`/`IoHeaderBits`、`IsIO` 按拓扑、
`ConfigIO` 只对本型号）。`editor/`：`EditorWindow.cpp`（监视态下发 + 只读提示、装载降级点名、
`MakeLdVarTypes` 算 `bits`）、`EsiImportDialog.cpp`、`EtherCatConfigDialog.cpp`、`CrossRefIndex.cpp`。
测试：`test/e2e/ladder_ir_test.cpp`（`TestChainingGate`/`TestMatrixBoundsGuard`/
`TestShiftWidthLiteral`/`TestLutEditAsStringRoundTrip`）、`test/unit/common_test.cpp`
（`TestIoBitsWidthClamp`）。

第五轮（§8.4）另加：`editor/FbdEditor.h|.cpp`（`FbdScene::SetLocked` + `FbdEditor::SetEditLocked`
+ 各改图入口）、`editor/SfcEditor.h|.cpp`（`SfcScene::SetLocked` + `SfcEditor::SetEditLocked`
+ 两个图元的双击手势）、`editor/EditorWindow.h|.cpp`（`applyBodyReadOnly()` 单点派生、
删掉 `startDebug`/`stopDebug` 里两段手写 `setReadOnly`、`stopDebug` 的 Remote 分支补复位、
`updateEditMenuState` 运行态置灰）、`editor/main.cpp`（FBD/SFC 两条只读锁断言）。

> **ABI 提醒**：`LdVarTypeEntry` 加了 `bits` 字段，`ladder.dll` 与 `ladderEditor.exe` **必须同时重建**。
> 只换其中一边会让宿主按 2 字段布局递表、库按 3 字段读，`bits` 取到隔壁内存。
> 本轮 `build/editor/Release/ladder.dll` 因为程序正在运行被占用，post-build 拷贝没成功 ——
> 下次跑编辑器前先确认这条拷贝过了（或关掉程序再 `cmake --build build --config Release --target ladderEditor`）。

