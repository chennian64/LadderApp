# stengine 与 matiec 的差异清单

基准实现：`OpenPLC_v3/utils/matiec_src`（`stage1_2/iec_flex.ll` 词法、`stage1_2/iec_bison.yy`
语法、`lib/standard_functions.txt` + `stage1_2/standard_function_names.c` 标准函数名、
`stage4/generate_c*.cc` 语义）。

审查按 P0→P4 分级。P0–P2 已修（每个都有 `test/stengine_test.cpp` 用例），P3/P4 是**有意保留**
的已知差异，改语言前先看这里。

## 已对齐（P0–P2）

- **`&` = AND**（不是字符串连接/取地址）：`StParser::ParseAnd`；前缀 `&x` 仍在 `ParseUnary`。
- **基本类型表**（含 LWORD、DATE/TOD/DT 家族）以 `StEngine.hpp` 的 `StBasicTypes()` 为单一事实源。
- **FB 实例调用 / 命名实参 / `=>` 输出绑定**：`StParser` 调用语句 + `StCodegen::EmitPouCall`。
- **CONTINUE**：落点 = 循环步进点（FOR）或条件求值点（WHILE/REPEAT），见 `continueFixups_`。
- **`T#1.5s` 小数时长**、**TYPE 块 ARRAY/STRING[n]/子范围别名**（使用点展开）、
  **`name : INT (0..100)` 子范围声明**：常量侧编译期判死，编译期判不出来的（形参注入、
  `FOR` 上限为变量）走运行期 `OP_TRAP_RANGE=179`（告警一次 + 停止本段，坏值不落进变量）。
- **R_EDGE / F_EDGE**：`VAR_INPUT` 上的边沿限定符在**体首**生成真过滤
  （`cur := clk; clk := clk AND NOT clk$edge; clk$edge := cur`），不再是"只收标记"。
- **标准运算符函数**（`ADD/SUB/MUL/DIV/MOD/AND/OR/XOR/EQ/NE/LT/LE/GT/GE/MOVE` 与时间算术
  `ADD_TIME/…/CONCAT_DATE_TOD`）在语法层折成运算符链，复用既有类型规则。
  `CONCAT_DATE_TOD` 是 IEC 标准名；旧拼写 `CONCAT_DAT_TOD` 保留为别名。
- **可扩展/固定元数**（matiec `lib/standard_functions.txt`）：`ADD/MUL/AND/OR/XOR/MIN/MAX/CONCAT`
  是 `IN 1 ..`（1 个实参起），`SUB/DIV/MOD` 与比较、时间算术固定 2 目，`MUX` 是 `K + IN 0 ..`。
- **类型限定字面量** `INT#5 / DINT#7 / UINT#8#17 / WORD#16#FF / REAL#1.5 / BOOL#TRUE|FALSE|0|1`
  （`StParser::ParseTypedLitValue`；matiec `iec_bison.yy:1979/2027/2060`、`:2132-2157`）。
- **表达式阶梯**：`OR → XOR → AND → = <> → < > <= >= → + - → * / MOD → ** (左结合) → 一元 → 原子`
  （matiec 靠非终结符阶梯编码优先级，`iec_bison.yy:7498-7740`）。
- **DIV/MOD 负数语义与 C 一致**（商向零截断、余数符号随被除数，同 matiec `generate_c_st.cc:699`）：
  `IrInterpreter.cpp` OP_DIV/OP_MOD/OP_FMOD 与 `third_party/ladder/simulate.cpp` 两处，
  回归测试 `test/irvm_test.cpp` 的 `TestDivModSemantics`。
- **FOR 控制变量与步长必须是整型**（IEC 的 ANY_INT，matiec `narrow_candidate_datatypes.cc:1800-1830`）。

## P3：可移植性差异（非缺陷，不打算修）

我们更宽（matiec 会报错，我们放行）：

- 比较与算术无同型要求：`i = d`、`INT + REAL`、`bool AND byte`、`uint1 - uint2` 等都放行
  （matiec 要求两侧 `typeid` 精确相同，见 `datatype_functions.cc` 的 widen 表）。
- 赋值层只拦 REAL→整型，其余跨宽度/位串↔整型/BOOL↔整型放行。
- 字符串 `+` 当连接用（matiec 只有 `CONCAT`）；`1e5`、`1.` 视为 REAL；`10#`、小写 hex、
  任意位置下划线；`T#100`（无单位）、`us/ns`、`LTIME#`。
- 一元 `+`、一元链（`--x`、`NOT NOT x`）、前缀 `&x`、表达式里丢弃函数返回值、`x^` 解引用
  默认可用（matiec 需 `-r`）。
- 空语句块与独立 `;`（`IF a THEN END_IF`）、无标签/仅 ELSE 的 `CASE`、`CASE` 用 BOOL 选择器。
- 顶层 POU 后多余 `;`、尾随分号更宽松；块注释支持嵌套（IEC 与 matiec 都不嵌套），
  行注释 `//` 是扩展。
- **FOR 的 TO/BY 只求值一次**（快照到临时）；matiec 生成 C 时每轮重新求值
  （`generate_c_st.cc:1244-1341`）。IEC 未明确，CODESYS/TwinCAT 同我们；副作用改边界时才不同。

我们更严（matiec 接受，我们拒绝；都是少见写法，报错信息会说明原因）：

- FB 调用的位置实参、FUNCTION 调用少传形参（matiec 只校验调用侧给出的实参）。
- `EXIT`/`CONTINUE` 在循环外、`BY 0`、日期时间字面量超范围 —— 我们编译期就报，matiec 要到
  C 编译期或运行期才暴露。

## P4：未实现（用了会报精确错误，不静默放过）

按 2026-09-29 与参考（`matiec-default` 与 `OpenPLC_v3/utils/matiec_src` 的语言定义文件
逐字节相同，见审计文档 §27）实测对差后重列：

**参考接受、我们仍拒绝（有意保留，不是漏做）**

- `SAFE*` 族（参考需 `-s`）：参考的 C 后端也只把它退化成基类型、零安全语义。本项目没有
  安全运行时，收进 `StBasicTypes()` 就等于"语法收下、语义丢弃"，比报错更糟 ⇒ 精确拒绝。
- `EXIT`/`CONTINUE` 在循环外：参考把 `break/continue` 直接写进 C 让编译器处置。
- 条件编译 pragma `{if}/{else}/{end_if}/{define}` 与 `{__SET_VAR(...)}`：前者跳过会静默
  改变程序内容，后者是往 C 后端塞表达式、本项目运行期是 IR 解释器没有对应物。
- `REF_TO` **作**数组/结构体成员（`STRUCT p : POINTER TO INT` 这类）：运行期没有指针算术
  支撑成员槽的第二身份，解析时点名拒绝（以前会静默降级成被指向类型、数据错位）。

**2026-10 已补齐（指针进阶，对齐 matiec `-r` 的最小可用集）**：多层 `REF_TO REF_TO T`
（`pp^^` 读写，层级不足点名拒绝）、指向数组的指针（`pa^[i]` 常量/变量下标、多维 `pm^[i,j]`，
经 `OP_ELEM_VBASE=126`：指针槽值 = 槽编号+1，运行期反查基名）、指针进结构体（`ps^.field`）、
`DREF(p)` 作**左值**（`DREF(p) := v`，EmitAssign 的 Call 目标分支）。指针指向数组的**整组**
解引用（`pa^` 当值读/写）仍精确拒绝——没有"一行当数组值"的身份（同整行赋值 `a[1] := b[1]`
的判据）。

**2026-10 已补齐（matiec 默认能力的缺口）**：

- **VOID 函数**（matiec `-b`）：`FUNCTION f : VOID` 语句调用生效；表达式位调用按"没有
  返回值"点名拒绝；函数体内写函数名按未声明变量报错。链接目录靠 `StLinkedPou::isFunction`
  区分函数与 FB（VOID 函数 retVar 为空，不能只靠 retVar 判）。
- **`fb(NOT ENO => err)`**（matiec `not_paramassign`）：BOOL 输出取反后拷给实参；
  非 BOOL 输出点名拒绝。
- **CASE 标签重叠/重复检测**：同分支重复、跨分支重复、范围互相覆盖都编译期报错
  （matiec `case_elements` 查重）。
- **数组/子范围边界的常量表达式**：`ARRAY[0..N-1]` / `INT(0..N*2)` 里的 N 可以是
  本 POU 已声明的 `VAR CONSTANT`（先声明后引用，编译期折叠）；真变量上界仍按变界数组
  拒绝。matiec 默认也只收字面量，`-a` 才放开符号常量。
- **VAR_GLOBAL / VAR_EXTERNAL 在 POU 展开时不加实例前缀**（`StLinkedPou::sharedVars`
  豁免，与 FB 实例化同判据）：以前被调 FUNCTION/FB 体内写全局会被静默重定向到
  "每次调用一份"的前缀拷贝，调用方永远看不见。
- **TASK SINGLE**（单发任务）：`TASK t(SINGLE := x, INTERVAL := t#20ms)` 经
  `SetTaskControl` 接入 `ApplyTaskRequests`；触发消费与周期任务 `nextDueUs` 推进同位置
  （任务被选中时消费一次触发，跑一次后停）。调度测试见 `runtime_task_test`。

**2026-09-29 已补齐（审计 §27.8）**：具名转换（`INT_TO_BYTE` 这类受检形式）的非常量实参
越界，运行期由 `OP_TRAP_RANGE` 拦住（告警一次 + 停止本段，坏值不落进结果）；位串侧、
实→整、64 位目标三类不判，理由写在 `StCodegen::EmitConversion` 的注释里。上位机
`SetValues` 现在写得进字符串槽（按声明容量截断）。

**2026-09-29 已补齐（语言面）**：`REF_TO` 拼写 + `DREF()` 右值、FB 调用的位置实参
（按 `VAR_INPUT` 声明序；顺带补上语句位缺失的"位置/命名混用"禁令——原来只有表达式位有，
混着写会让后给的实参静默改绑）、语句位的 `{attribute …}` pragma、`INSERT` 的
`(IN1, IN2, P)` 形参表（原来落在二目表里）、**ENO 沿调用链上溯**。

**IEC 本体要求、参考也没有 —— 已补（2026-09-29）**

- `ARRAY OF ARRAY`：`ParseTypeSpec` 把内层维度并到外层之后，数组别名作元素（`TYPE B :
  ARRAY[0..1] OF A`）沿别名链累积维度，结构体成员同规则；`a[1][2]` 与 `a[1,2]` 取同一
  元素，越界下标点名。**整行赋值 `a[1] := b[1]` 仍精确拒绝**（需要"一行当数组值"的身份）。

**判定为非标准、不做（不是漏做）**

- 变界数组 `ARRAY[1..n]`（n 是普通变量）：IEC 61131-3 要求数组边界 non-varying，matiec
  的 `-a` 明说是非标准扩展。**边界为常量表达式已放开**（见上面 2026-10 条目），只剩
  真变量上界维持精确拒绝。

**架构性依赖未满足，暂不承诺**

- `INTERFACE`+`IMPLEMENTS`（M2 剩余的编译期约束，
  见 `docs/OOP实施计划.md` 第五节；原列在此处的 PROPERTY 已随 POU 子对象交付，见
  2026-10-08 条目）。
- **`SAFE*` 安全类型族**：刻意不做，见上文 P4 第一条的理由（没有安全运行时，
  收下语法等于丢掉语义）。

> `UNION` / `LTIME` / `LSTRING` 原来也在这张表里，已在 2026-10-01 补齐，见下节。
- **ENO 的网络级截断**：故障现在会把调用链上的 ENO 整条置假（`OP_ENO_PUSH/POP` 上下文栈 +
  `IrInterpreter::Fault`），但 ENO=FALSE 之后本 POU 余下语句仍会跑完 —— IEC 的"停在这一网络"
  是图形语言里的概念，文本语言里等价于程序员自己写 `IF ENO THEN`，我们不做静默截断。

**已实现、以前误记为缺口的**（2026-09-29 校正）：`WSTRING`/`WCHAR`（按码点计数、UTF-8 存储）、
`REFERENCE TO` + `REF=` + `LOC`、`VAR_ACCESS` / `VAR_CONFIG` / `CONFIGURATION` / `RESOURCE` /
`TASK`（`runtime/RuntimeEngine.cpp:1122-1158` 真解访问路径）、子界范围检查、`R_EDGE`/`F_EDGE`
过滤、表达式位的命名实参 `SIN(IN := r)`。

## 2026-09-29 语义修正与扩展指令库

**FUNCTION 的裸 `VAR` 段是局部变量，不是形参**（对此 matiec 与 IEC 61131-3 一致：
matiec 的 `private_vt` 在 FUNCTION 里同样是每次调用重建的局部量，证据见
`generate_c.cc` 的 "Function local variable declaration"）。解析侧
（`StParser::ParseVarBlock`）把 FUNCTION 的裸 VAR 落成 `VAR_TEMP` 同语义：不进接口
（调用方不必绑定）、跨调用不保持。此前"VAR 即形参域"的注释归因错误
（"matiec 同口径"一句已删），形参只来自 `VAR_INPUT` / `VAR_OUTPUT` / `VAR_IN_OUT`。
既有受影响测试已按标准拼法改写。

**扩展指令库**（`common/src/IecExtLib.cpp`，`IecExtensionLibrary()`）：仿
`IecStandardLibrary` 的纯 ST POU 一批（约 130 个 / 13 类：日期时间、字符串、队列、
格雷码、模拟监视、模拟波形、滤波、PID、表格区间、文件操作、诊断、系统），需要宿主
能力的部分走 C++ 内建 + 新 IR op（221+：`__SYS_EPOCH_MS` 墙上时钟、
`__TIME_MS` 之外的文件操作族等；`__` 前缀 = 库私有命名空间）。装载链路：
工程 POU 在前、库在后，同名用户定义覆盖库版本（editor `EditorWindow.cpp` /
runtime `RuntimeEngine.cpp` 同一口径）。

配套机制修正：
- **已声明 POU 优先于转换族名字形状**：`EmitCall` 里 `FindCallee → EmitPouCall`
  移到 `ParseConvName` 判定之前，否则库里 `GRAY_TO_BYTE` 这类 helper 会被
  `<源>_TO_<目标>` 拼法劫持成非法转换（`TypeOfExpr` 的 Call 分支本来就是 POU 优先，
  两侧已对齐）。`__` 前缀名字同时从两侧转换拼法匹配里排除。
- **BCD 码转换不重复进库**：引擎原生转换族已实现同拼法同语义（显式
  `<BIN>_TO_BCD_<BITS>`、同宽简写、`<BITS>_BCD_TO_<BIN>`、解码简写，含容量告警与
  非法半字节运行期告警，见 `TestBcdConversions`），库里再供一份只会撞
  "与内建函数同名"的拒绝。
- **日期换算的纪元偏移**：库内 `__DATE_TO_DAYS` / `__CIVIL_PACK` 补 Howard
  Hinnant 算法的 719468 偏移（civil 纪元 → unix 纪元），否则 unix 天数会被解释成
  公元 53 年，GetWeekOfYear / GetSystemDate 一系全错。

仿真口径：`GetSystemDate` 走 `__SYS_EPOCH_MS`（本地时区的真实墙上时钟，与
`__TIME_MS` 的逻辑时钟不同源——定时器要可复现，日期指令要真值）；文件族
`__FILE_READ_VAL` 读到值后跳过值间空白探测流尾，`xEOF` 反映"后面还有没有值"
（fscanf 停在空白时 feof 不置位，不探测会恒 FALSE）。

## 2026-09-29 指令补齐收尾：64 位位模式复制与宽度感知旋转

**位模式复制（64 位）**：信捷 XDPPro 工具箱"数据处理 / 位模式复制"组给 32 位留的是
`BITS_AS_REAL` / `REAL_AS_BITS`，64 位档有 4 个入口：`CopyLwordToLreal`（长字→长实数）、
`CopyNumToLreal`（长整型→长实数）、`CopyLrealToLword`、`CopyLrealToNum`，配套拼法
`BITS_AS_LREAL` / `LREAL_AS_BITS`。全部做成引擎内建（ST 里没有"位型重解释"的写法，
进库只会撞"与内建函数同名"的拒绝，与 BCD 同一条判据）：新增两个 Op
`OP_BITS_TO_LREAL = 244` / `OP_LREAL_TO_BITS = 245`（`IrModel.hpp`；解释器按
`memcpy` 搬满 64 位，`IrInterpreter.cpp`），这 4 个入口加 2 个对称拼法共 6 个
名字，只映射到这两个 Op。
结果类型**定死**，不跟实参推断：`CopyLwordToLreal` / `CopyNumToLreal` → LREAL，
`CopyLrealToLword` → LWORD，`CopyLrealToNum` / `LREAL_AS_BITS` → LINT
（跟实参推断会把 LWORD 结果判成 LREAL，赋值时被"REAL 不能赋给位串"误拒）。
32 位那对仍只搬 32 位，双精度位型只能走 64 位档。

> **可达性（2026-09-30 核对，与本节原措辞有出入）**：这 6 个名字**只存在于引擎侧**
> （`StParser` 的 `StBuiltinCallFormals`、`StCodegen` 的 `IsKnownCall`/`TypeOfExpr`/
> `EmitCall`），**编辑器工具箱里没有对应条目**，`ToolboxWidget.cpp` 的
> `kLdData`（"数据处理"组）目前只有一条"查表 LUT"。ST 片段组也只放 IF/CASE/FOR
> 这类控制流模板，不列内建函数；`StHighlighter.cpp` 的关键字表同样只有关键字，
> 没有内建函数补全表。**结论：这 6 个名字当前只能手打调用，没有图形化入口。**
> 本节原先写"工具箱的 4 个入口加 2 个对称拼法共 6 个名字"，是照搬信捷工具箱的
> 命名，未核实本工程编辑器是否真的挂了这 6 个条目 —— 实测没有，按实情更正。
> 本节末句提到的测试锚点 `TestXinjeDataOps` **也不存在**（`test/` 下无此符号），
> 即这批 64 位档逻辑目前没有测试覆盖。

**ROL/ROR 的旋转宽度**：按**第一实参的声明位宽**旋转（`StCodegen` 的共享
lowering 把 `bits` 经 Op 的 literal 下传，`IrInterpreter` 的 OP_ROL/ROR 按它取模，
宽度不是 1/2/4/8/16/32/64 时回落到 64 位存储宽度 —— 梯形图产物走的就是这条缺省）。
`ROL_DWORD(16#12345678, 8)` 只在 32 位内回绕，64 位档本来就在存储宽度内旋转，行为不变。
此前 32 位档按 64 位宽旋转，靠库侧掩码兜底；掩码已撤销，语义回到"宽度随类型"。

## 2026-09-30 位运算与移位的 IEC 语义补齐

上一节记的"仅 ST 侧完成、LD 侧与 SHL/SHR 仍按 64 位槽"这一条**已修复**。做法不是把
类型宽度塞进每个 Op（那是 codegen 的活），而是把位宽统一收敛到 Op 的 `literal` +
一个宿主装载期的补注后处理，让三条图形语言走同一条口径。

**位宽的载体**：`SHL/SHR/ROL/ROR/OP_BIT_NOT` 这几个 Op 的 `literal` 携带**声明位宽**
（8/16/32/64…）。两个读点都收敛到同两个助手函数（`IrInterpreter.cpp` 的
`DeclaredWidth`/`WidthMask`；`simulate.cpp` 里有一份同判据的拷贝，注释写明"两边必须
一致，否则同一工程在编辑器仿真与现场运行会给出不同结果"）。`literal` 缺省或非
1/2/4/8/16/32/64 时一律回 **64 位存储宽度** —— 这条缺省同时兜住"梯形图产物不带宽度"
和"名字在声明表里查不到"两种情况。

**四条路分别怎么拿到位宽**：
- **ST**：`StCodegen` 编译期就知道类型，直接下传。`SHL/SHR` 与 `ROL/ROR` 现在**同口径**
  （此前只有 ROL/ROR 带宽度，`SHL/SHR` 一直是 64 位槽语义，`w := SHL(w,1)` 在 WORD
  上一路涨过 2^16）。
- **LD**：元件只存变量名、编译期拿不到声明类型。字逻辑 `NOT` 因此改走**新 Op
  `OP_BIT_NOT = 246`**（`intcode.h` 的 `INT_SET_VARIABLE_BIT_NOT`），与 `OP_NOT(27)`
  分开 —— 27 是逻辑非，是 ST 里 `!`、边沿检测、布尔归一化的承重原语，改语义会波及
  十几处降级；两者对 BOOL 等价、对 WORD/DWORD/LINT 不等价。
- **FBD**：`NOT` 块在块库里标 `boolOut`，是 BOOL 函数，**按逻辑非是对的，不动**。
- **宿主装载期**：`stengine` 新增 `StAnnotateOpBits(ops, typeBits)`，按目标槽名
  （NOT 看 `name2`、其余看 `name1`）查声明表补 `literal`，**已带合法位宽的不覆盖**
  （ST 侧编译期算的更权威）。`RuntimeEngine::LoadProject` 与 `StDebugger::Build`
  各调一次，所以编辑器调试/仿真与现场运行的位宽口径一致。
  查不到声明类型就保持原样（解释器按 64 位兜底），不会把窄类型算错成更宽。

**新增 `<<` / `>>` 运算符**（IEC 61131-3 第 3 版 §6.6.2，此前完全缺失）。
词法（`StLexer`，排在 `<=`/`>=` 之后，`<>` 之前）→ AST（`StBinaryOp::Shl/Shr`）→
语法（新增 `StParser::ParseShift`，层级"关系 < 移位 < 加减 < 乘除"，左结合）→ 产码
（`StCodegen::EmitShiftOp` 复用 SHL/SHR 同一条 lowering，宽度/校验/文案不重复一份）。
结果类型取**左操作数**（IEC：移位不提升类型）。移位量是字面量负值时点名报错
（否则解释器的 `& 63` 会把 -1 变成"移 63 位"这种看着能跑的结果）。
`StHighlighter` 的关键字表补上 SHL/SHR/ROL/ROR。

**测试锚点**：`irvm_test.cpp::TestDeclaredWidthOps`（位宽感知，含 1/8/16/32/64 各位宽
与缺省回落）、`stengine_test.cpp::TestStandardFunctions` 内的 `SO`/`SP`/`SQ`/`SR2`
（运算符的宽度回绕、左结合、实型拒绝、负移位量拒绝）。另：`irnative_test` 的
「移位各宽度」用例正是拿机器码交叉验证这一条，解释器与生成的 C 必须给出同一位宽下的
同值 —— 那一处曾因为生成侧漏了移后掩码而失败，现两侧对称（见 `IrCWriter.cpp` 的
"移前移后各收一次"注释）。

## 2026-10-01 类型系统补齐（LSTRING / 64 位时间族 / ANY_* 泛型 / UNION）

四项都在 `StBasicTypes()` 这张单一事实源上落地，各自带端到端锚点
（`TestLongTypesEndToEnd` / `TestGenericAnyParams` / `TestUnionType`）。

**LSTRING**：类型表加成员，容量上限按标准取 65534（STRING 仍是 254 —— 把两者
放开成同一额度会让 `STRING[1000]` 这种超出标准的声明被静默收下）。
承载层**一行没改**：运行期本来就是 `std::string`，容量在 Op 的 aux 里（那个域有
52 位，远够 65534），转换族两端都在类型表里就自动可用（`LSTRING_TO_STRING` /
`STRING_TO_WSTRING` / `LSTRING_TO_WSTRING`…）。

**LTIME/LDATE/LTOD/LDT**：这四项不是"另一套更宽的存储"，而是同一量纲的
**标准别名** —— 本项目的 TIME/DATE/TOD/DT 本来就用 int64 承载（标准的 TIME 是
32 位毫秒），所以 L* 版与短版共用表示，差别是类型身份（赋值/比较的同型检查、
转换族名字）。字面量前缀 `LTIME#`/`LDATE#`/`LTOD#`/`LDT#` 现在给出各自的类型
（此前 `LTIME#` 被归一成 TIME），文本换算与短版共用 `ParseTimeBody`。

**ANY_* 泛型形参**：落在接口层 —— 声明合法（只许形参位置）、调用点逐项检查实参
类型。**边界由代码守而不是文档**：泛型体按整数形态生成（`ResolveType` 返回
DINT 记法），所以只支持 `ANY`/`ANY_NUM`/`ANY_INT`/`ANY_BIT` 四个整数族约束，
`ANY_REAL`/`ANY_STRING`/`ANY_DATE`/`ANY_DERIVED` 在声明时点名拒绝；浮点/字符串
实参在调用点拒绝（一并说明"体内按整数形态生成"）。
选 DINT 而不是 LINT 作体内记法：取 LINT 会让 `f : DINT; f := a + b;`（a、b 都是
泛型形参）报"LINT 收窄赋给 DINT" —— 那条检查是对的，场景是错的。取 DINT 后
16/32 位实参完全正常；64 位实参的槽仍是 64 位（StLink 整槽拷贝、OP_ADD 不掩码），
只有显式按位宽解释的操作按 32 位走。

**UNION**：**零运行期改动**的实现 —— UNION 变量只占一个槽（宽度 = 最宽成员，
进位到 8/16/32/64），成员访问是"把这段位模式按成员类型重新解释"：
`ResolveAccess` 遇到成员就发射读转换到一个视图临时槽（REAL/LREAL 走
`OP_BITS_TO_REAL/LREAL`，窄整数走 `OP_SEXT`/`OP_ZEXT` 按声明宽度取位），于是右值
路径（赋值右端、比较、实参）拿到的天然是成员值；左值路径由 `EmitAssign` 收尾
（写完临时槽再按同一形态转回基槽）。写成员 = **整段覆盖**（标准不跟踪活跃成员，
"保留其余成员的位"会把未定义的位模式当成有意义的旧值）。
解析期守住三条：成员只能是标量（数组/字符串需要子槽）、不能是指针/引用、
不能为空。符号扩展方向按成员类型的符号性取（取错会让 `u.i : INT` 读出的负数
变成大正数）。

## 2026-10-01 审查修复（9 项，回归 `stengine_test.cpp::TestReviewFixes202610`）

按 2026-10-01 全量审查列出的缺陷逐项落码。除注明外都在 `stengine` 内，全部由
`TestReviewFixes202610` 锚定；第 4、9 两条还跨到了 `common`/`irvm`。

1. **数组初始化列表只收数字字面量**：`[TRUE, FALSE, Mode#RUN, WORD#16#FF, 2(Mode#RUN)]`
   这类 IEC 合法元素此前一律报"期望数字"。`ParseArrayInitElem` 补四条分支：布尔
   TRUE/FALSE、类型限定字面量（复用 `ParseTypedLitValue`）、枚举元素（限定
   `Type#Value` 与裸值名，解析期记原文、占位 0）、重复形式对枚举原文同步展开。
   `StVarDecl` 新增 `arrayInitEnums`（与 `arrayInit` 逐下标对齐），`EmitInits` 在
   代码生成期按元素类型解析折整数——裸值名歧义（与多个枚举类型的值重名）在此点名报错。
2. **TASK INTERVAL 不校验时间族**：`DATE#2024-01-01` 也能当周期。改用与词法器同源的
   `StTimeLiteralType` 判前缀族（`StParser.cpp` 的 TASK 初始化项分支），只放行
   T#/TIME#/LTIME#，其余给出精确文案。
3. **无空格时间表达式被词法截断**：`T#1s+T#2s` 此前在体扫描处断错。体字符集改为
   字母数字 + `.` `:` `-`（及首字符 `+`），与 matiec flex 最长匹配等价——`+` 不在
   体内在首字符之外出现即结束字面量，`DT#2024-01-01-12:00:00` 的 `-`/`:` 不受影响。
4. **FUNCTION 语句调用显式绑 EN/ENO 两处断链**（`StCodegen.cpp` 的 `EmitCallStmt` +
   `common/src/StLink.cpp` 的形参分类）：
   - 绑定计数按 pairs 逐项剔除 `IsImplicitEnEno`，"绑全显式形参 + 显式给 EN"
     不再被误报缺参；
   - StLink 对 FUNCTION 的形参分类只查 retVar/InOut/形参域，注入的 ENO（Dir::Out
     同样进形参域）落进 pre——体首 `ENO := EN` 写在前缀槽里**没有拷回**调用点的
     `=> ` 临时槽。补一条 outputs 判定走 post，FUNCTION 的 `ENO => e` 从此取到当次值。
5. **聚合传参成员名大小写被静默放行**：`CheckAggCompatible` 的结构体分支改为成员名
   **逐字符一致**（原 `IEquals` 放行后，运行期按形参成员名读槽会把数据读丢）。
6. **枚举值/结构体成员重名静默通过**：`ParseTypeDecls` 补块内重复检查（`TYPE E : (A, A)`
   与 `STRUCT a : INT; a : BOOL` 都拒绝；`(A, B := 0, C)` 仍合法）。
7. **常量表达式移位量越界静默折叠**：`EvalConstInt` 的 SHL/SHR 分支要求移位量在
   0..63（负值无 IEC 语义、≥64 超出任何位串宽度），越界点名报错，不再拿硬件掩码把
   `1 << 64` 静默折成 1。（词形式 `SHL` 只有 `SHL(IN, N)` 函数调用形态，中缀写法是
   `<<`，与 matiec 一致——本条只约束常量折叠；运行期语义见上节位宽条目。）
8. **配置全局变量重名静默通过**：`ParseConfiguration` 补 seen 集合检查，同一
   VAR_GLOBAL 块内与跨 RESOURCE 的重名都拒绝。
9. **`NormalizeIntTo` 的符号回补依赖算术右移**：SINT_TO_INT(-56) 折算出 200、
   STRING_TO_INT('-12345') 折算出 53191。根因是它用 "SHL 后算术 SHR" 回补符号，而
   `kShr` 的运行期语义是**逻辑**右移（无符号域、按声明位宽掩码——IEC 正确口径）。
   改为不依赖移位符号行为的五步序列：与 `(1<<bits)-1` 截宽 → 提符号位 → 逻辑右移
   bits-1 位得 0/1 → 0 减它得 0/-1 → 与高位掩码 AND 后 OR 回（`StCodegen.cpp` 的
   `NormalizeIntTo`）。

## 2026-10-01 OOP（第 3 版 METHOD / EXTENDS / OVERRIDE / ABSTRACT / FINAL）

**静态分派，不引入运行期对象模型。** 设计口径与理由见 `docs/OOP实施计划.md`：调用点的
接收者类型在 PLC 工程里几乎总是编译期可知（FB 实例不是值、不能赋值/传参，所以"运行期才
知道类型"的场景在现有类型系统里**不存在**），因此语义是完备的而不是近似。

落地方式（四层各一小步，没有新运行期概念）：

- **METHOD 编译成普通 FUNCTION POU**，展平名 `<类型>_<方法>`（`MethodFlatName`，唯一定义处）。
  方法体内出现**裸标识符** `x` 时按"局部变量 → 形参 → **本类（含继承链）成员**"解析：
  命中成员就折成扁平槽 `<自我前缀>_<x>`。判据在 `StCodegen::VarType` 的 `selfAlias_`
  查表（排在 `canonNames_` **之后** —— 方法自己的局部/形参必须能遮住同名成员，这与
  matiec 的作用域口径一致）；局部遮住成员时给一条 warning（能编过，但不静默）。
- **`__self` 是 StLink 的 name2 别名**：`StLinkedPou::selfVar` 非空时展开器把
  `__self_<成员>` 折成 `<实例>_<成员>`、把单独的 `__self` 折成实例前缀本身。
  这是 `common/StLink` 唯一需要动的地方（约 15 行），语义上不新增任何运行期概念。
- **方法的形参/返回槽/临时量按"调用点序号"前缀化**（与 FUNCTION 省略实例名时的自动
  前缀同机制、同一张序号表）：方法没有自己的持久状态，而这些槽既不能与类的成员同名撞
  在一起，也必须每次调用一份 —— 所以它们**不是**实例状态，`__self*` 才是。
- **EXTENDS = 声明继承**：实例状态是扁平槽，槽的创建与初始化都由声明段产生，所以
  派生 FB 编译时把基类链的状态成员**重建**进自己的声明段（`StFbMember` 走公共头搬运，
  `StEngine::Compile` 完成；基类没编进来时填 `symbol` 交给宿主的依赖序重试）。
  接口（VAR_INPUT/OUTPUT/IN_OUT）随之自动继承，`inst.M()` / `inst.成员` 都能用。
- **类状态初始化与方法共享一个实例作用域的守卫**（`__self_st_init_<类>` → 展开成
  `<实例>_st_init_<类>`）：只调方法、从不调 `inst(...)` 的用法也能拿到成员的声明初值。
  不补这一条，`VAR cv : INT := 10;` 在"只调方法"的工程里形同虚设（读到 0）。
- **调用点静态解算**：从接收者的静态类型沿 EXTENDS 链向上，第一个声明了该方法名的类
  就是最派生的实现（OVERRIDE 的兑现点）；`SUPER.M()` 从基类起走同一条链。发射的
  `OP_ST_CALL` 与其它跨 POU 调用**完全同形**，装载期由同一个 `ExpandStCalls` 铺开。
- **编译期兜住的校验**：`EXTENDS` 的基类存在且非 FINAL、派生类不得重声明继承的成员、
  `OVERRIDE` 必须配对且**签名逐项一致**（返回类型 + 形参名/类型）、不写 OVERRIDE 的
  同名方法直接报错（IEC 语义：那会静默隐藏基类实现）、ABSTRACT 类不能实例化、
  非抽象类必须把继承来的抽象方法都实现掉、方法名与成员名共用一层作用域。
- **抽象方法没有体**：不产码、不进目录；调用点上沿链找不到具体实现就报错并点名
  "本实现的 OOP 为静态分派"，而不是留到装载期报"未定义的 POU"。

**既有限制（与 FB 现状一致，文档写明）**：本运行时是装载期内联展开、没有调用栈，所以
方法递归/互递归会在装载期被 `StLink` 的环检测拒绝（`oop_test.cpp` 有用例）。

**IL**：`CAL inst.M(...)` 与 ST 共用同一套静态解算（`IlEngine::FindMethodImpl` +
`EmitCallWithSig`），产出的 ST_CALL 完全同形。**FBD**：方法在目录里就是一条 FUNCTION
签名，引脚由 `FbdPinsFromIface` 生成，可以直接当块用；但 FBD 图里没有"接收者"的位置，
按展平名调用会用**匿名实例前缀**（各调用点一份状态），要共享实例状态请用 ST/IL 侧调用。

**M2 状态（2026-10-14 已补齐）**：`INTERFACE` / `IMPLEMENTS` 已按编译期契约约束交付（详见 `docs/OOP实施计划.md` 第十一节）；`PROPERTY` 已随 POU 子对象交付，见下条。

---

## 2026-10-08 POU 子对象（动作 / 方法 / 属性 / 转移）

参照 CODESYS"添加对象"，为 POU 增加四类外部子对象，五种语言（LD/ST/IL/FBD/SFC）
全开；PROGRAM 与 FUNCTION_BLOCK 可挂，FUNCTION 不可。规格见
`.trae/specs/pou-members/`，落地细节见 `docs/OOP实施计划.md` 第十节。

- **模型**：`PouDoc::members`（`PouMemberDoc`，common/ProjectDoc）；成员体按语言
  存放，与 POU 同构。
- **统一变形**：`ProjectDoc::SynthesizeMemberPous` 把成员展平成普通 FUNCTION
  `<宿主>_<成员>`，属性额外产生 `_Get/_Set`；宿主变量槽经 `__self` 前缀，
  StLink 展开时折为 `<实例>_<成员>`（FB）或裸名（PROGRAM）。
- **属性形态偏差**：不是源码内 `PROPERTY P : T` 声明，而是挂在设备树里的外部子对象，
  打开为 Get/Set 两个子页签，各自可独立选语言；语义仍等价 Get/Set 两个 FUNCTION。
- **成员编译 API**：`StEngine::CompileMember`（ST 成员体）、
  `StEngine::MemberStubSignature`（收集早期登记接口桩，支持前向引用）。
- **图形语言**：IL 引擎区分局部/宿主声明表；FBD 编译器 `Compile` 新增 `ownerVars`
  参数；SFC 编译器经 `SfcOwnerMembers` 支持命名动作/命名转移（`宿主.转移` 前缀）。
- **回归锚点**：`oop_test.cpp`（TestGraphicalMembers / TestGraphicalMethods /
  TestExternalGraphicalCalls）、`sfc_test.cpp` 第 16 节。
