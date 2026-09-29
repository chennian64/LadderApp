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

- `UNION` / `LTIME` 类型 / `LSTRING` / `PERSISTENT`（要掉电落盘介质）/
  `METHOD` / `INTERFACE` / `PROPERTY` / `EXTENDS` / `THIS^` / `SUPER`（要实例自我指针与虚表，
  与"加载期内联 + 平坦槽"冲突）。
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

**位模式复制（64 位）**：工具箱"数据处理 / 位模式复制"组给 32 位留的是
`BITS_AS_REAL` / `REAL_AS_BITS`，64 位档有 4 个入口：`CopyLwordToLreal`（长字→长实数）、
`CopyNumToLreal`（长整型→长实数）、`CopyLrealToLword`、`CopyLrealToNum`，配套拼法
`BITS_AS_LREAL` / `LREAL_AS_BITS`。全部做成引擎内建（ST 里没有"位型重解释"的写法，
进库只会撞"与内建函数同名"的拒绝，与 BCD 同一条判据）：新增两个 Op
`OP_BITS_TO_LREAL = 244` / `OP_LREAL_TO_BITS = 245`（`IrModel.hpp`；解释器按
`memcpy` 搬满 64 位，`IrInterpreter.cpp`），工具箱的 4 个入口加 2 个对称拼法共 6 个
名字，只映射到这两个 Op。
结果类型**定死**，不跟实参推断：`CopyLwordToLreal` / `CopyNumToLreal` → LREAL，
`CopyLrealToLword` → LWORD，`CopyLrealToNum` / `LREAL_AS_BITS` → LINT
（跟实参推断会把 LWORD 结果判成 LREAL，赋值时被"REAL 不能赋给位串"误拒）。
32 位那对仍只搬 32 位，双精度位型只能走 64 位档。测试锚点 `TestXinjeDataOps`。

**ROL/ROR 的旋转宽度**：按**第一实参的声明位宽**旋转（`StCodegen` 的共享
lowering 把 `bits` 经 Op 的 literal 下传，`IrInterpreter` 的 OP_ROL/ROR 按它取模，
宽度不是 1/2/4/8/16/32/64 时回落到 64 位存储宽度 —— 梯形图产物走的就是这条缺省）。
`ROL_DWORD(16#12345678, 8)` 只在 32 位内回绕，64 位档本来就在存储宽度内旋转，行为不变。
此前 32 位档按 64 位宽旋转，靠库侧掩码兜底；掩码已撤销，语义回到"宽度随类型"。