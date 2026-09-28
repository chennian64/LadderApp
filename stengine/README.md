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
  **`name : INT (0..100)` 子范围声明**（只收语法、不做范围检查，同 matiec `generate_c.cc:338`）。
- **R_EDGE / F_EDGE**：只接受标记，不生成边沿过滤（同 matiec `generate_c_vardecl.cc:1338`）。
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

- 表达式里的命名实参 `SIN(IN := 1.0)`（成为语句的 FB 调用已支持命名实参）。
- FB 调用的位置实参、FUNCTION 调用少传形参（matiec 只校验调用侧给出的实参）。
- `EXIT`/`CONTINUE` 在循环外、`BY 0`、日期时间字面量超范围 —— 我们编译期就报，matiec 要到
  C 编译期或运行期才暴露。

## P4：未实现（用了会报精确错误，不静默放过）

- `WSTRING` / 双字节字符串字面量（需要 UTF-16 值模型）。
- `REFERENCE TO`（依赖 FB 的引用传递）、`VAR_CONFIG` / `VAR_ACCESS`、`CONFIGURATION` /
  `RESOURCE` / `TASK` 等配置元素。
- 子范围**不做**范围检查（对齐 matiec 的 C 后端行为，见上）。
