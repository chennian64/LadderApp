#pragma once
// ST 语法分析器（stengine 内部头）：递归下降解析单个 POU（PROGRAM/
// FUNCTION_BLOCK/FUNCTION）与 TYPE...END_TYPE 数据类型块，表达式按优先级爬升。
// 解析失败抛出 StDiag（行/列/消息）。
#include <initializer_list>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "StAst.hpp"
#include "StLexer.hpp"
#include "ladderapp/st/StEngine.hpp"  // StTypeTable（ParseTypeDecls 输出）

namespace ladderapp::st {

// 是否是 IEC 的标准"运算符函数"名（ADD/SUB/…/GE/MOVE/CONCAT_DAT_TOD 等，见
// StParser.cpp 的 kOpFuncs）。这些名字在调用点会被折成运算符，因此 POU 不能与
// 它们同名（codegen 在 Run 里据此报错）。
bool StIsOpFuncName(const std::string& name);

// 标准函数/内建的形参名表（定义见 StParser.cpp，含信捷指令族的登记）。
// 表达式调用（解析期命名实参对位）与调用语句（codegen 对位变异型内建）共用。
// 返回 false = 不在表里（用户 FUNCTION / 未登记的调用）。
bool StBuiltinCallFormals(const std::string& callee, size_t argc,
                          std::vector<std::string>* out);

class StParser {
public:
    // types：POU 编译时传入工程类型表，供别名（含 ARRAY / STRING[n] 别名）
    // 在使用点展开；解析 TYPE 块本身时不需要（ParseTypeDecls 自带表）。
    explicit StParser(std::vector<StToken> tokens, const StTypeTable* types = nullptr)
        : tk_(std::move(tokens)), types_(types) {}

    // 解析一个 POU（PROGRAM/FUNCTION_BLOCK/FUNCTION 任一，按首关键字区分）
    StProgram ParseProgram();

    // 解析连续的 TYPE...END_TYPE 数据类型块直到源码结束（别名/结构体/枚举）。
    // 结果并入 out；任何错误抛 StDiag。
    void ParseTypeDecls(StTypeTable& out);

    // ---- CONFIGURATION / RESOURCE（产物见 StEngine.hpp 的 StConfiguration）----
    // 从当前位置起解析全部 CONFIGURATION 块直到源码结束（多于一个当场报错：
    // 多配置的调度与内存隔离本版本没有）。文法取 matiec（iec_bison.yy:5958-6215
    // 的 configuration/resource，:6343-6500 的 task/program_configuration）与
    // 标准 Annex B：
    //   configuration ::= 'CONFIGURATION' name {VAR_GLOBAL} {TASK} {PROGRAM}
    //                     {resource} 'END_CONFIGURATION'
    //   resource      ::= 'RESOURCE' name 'ON' 资源类型名
    //                     {VAR_GLOBAL} {TASK} {PROGRAM} 'END_RESOURCE'
    //   task          ::= 'TASK' name '(' [INTERVAL ':=' TIME ',']
    //                     [PRIORITY ':=' INT] ')' ';'      （SINGLE := 事件源标识符，
    //                                                      与 INTERVAL 互斥）
    //   program_inst  ::= 'PROGRAM' [RETAIN|NON_RETAIN] name ['WITH' task] ':' pou
    //                     ['(' name ':=' 源 | name '=>' 汇 {',' …} ')'] ';'
    // 顺序按 matiec 的 task_configuration_list program_configuration_list：
    // 任务声明必须写在程序实例之前。
    void ParseConfiguration(StConfiguration& out);

private:
    // ---- 词法游标 ----
    const StToken& Peek(size_t off = 0) const;
    const StToken& Next();
    bool IsKw(const char* kw, size_t off = 0) const;
    [[noreturn]] void Fail(const StToken& t, const std::string& msg) const;
    // AST 节点只有行列（StPos）：常量表达式求值这类"脱离词法游标"的错误走这里
    [[noreturn]] void Fail(const StPos& p, const std::string& msg) const {
        throw StDiag{p.line, p.col, msg};
    }
    void ExpectKw(const char* kw, const std::string& blockName);
    StToken Expect(StTokKind kind, const std::string& what);
    std::string ExpectIdent(const std::string& what);
    static bool IsKeyword(const std::string& text);

    // ---- 类型 ----
    // 基本类型名（int64 承载）：BOOL/BYTE/WORD/DWORD/LWORD/SINT/USINT/INT/
    // UINT/DINT/UDINT/LINT/ULINT/TIME/DATE/TOD/DT（完整表见 StBasicTypes）
    static bool IsElemType(const std::string& t);
    // 类型名是否可解析：基本类型 | 表内别名（含别名链，检测循环）| 结构体 | 枚举
    static bool TypeResolvable(const std::string& t, const StTypeTable& tab);
    // 别名展开：name 是表内别名时返回 true，并带回最终类型名、数组维度
    // （非空表示别名是 ARRAY 类型，此时 type 是元素类型名）与 STRING[n] 容量。
    static bool ExpandAlias(const std::string& name, const StTypeTable& tab,
                            std::string* type, std::vector<StDim>* dims,
                            long long* strLen);
    // 类型规格（VAR 声明/结构体成员共用）：基本类型 | 命名类型 Ident |
    // STRING[n] | ARRAY [lo..hi{, lo..hi}] OF (基本类型|Ident)。
    // 返回 (类型名, 维度)；isPointer 带回 POINTER TO/REF_TO，isReference 带回 REFERENCE TO，
    // strLen 带回 STRING[n] 容量，ptrDepth 带回指针层级（REF_TO REF_TO T 为 2）。
    std::pair<std::string, std::vector<StDim>> ParseTypeSpec(
        bool* isPointer = nullptr, long long* strLen = nullptr,
        bool* isReference = nullptr, int* ptrDepth = nullptr);
    // STRING[n] 的容量（非 STRING 类型带 [n] 直接报错；无 [n] 返回 0=默认容量）。
    // 调用点已消费类型名，这里只看紧随其后的 '['。
    long long ParseStringCapacity(const std::string& typeName);

    // ---- 语句 ----
    void ParseVarBlock(StProgram& prog);
    // METHOD 声明块（FB 体内）：产物是独立的声明段 + 语句表，编译成展平名
    // "<owner>_<方法名>" 的 FUNCTION POU（见 StMethodDecl / StEngine.hpp 的 OOP 段）。
    StMethodDecl ParseMethodBlock(const std::string& owner);
    // 接口方法（INTERFACE 体内）：**只有签名没有体**。允许的声明段只有
    // VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT（其余段在这里点名拒绝），体内出现任何
    // 语句都是错误 —— 接口不产码，编译期只拿它做 IMPLEMENTS 的契约核对。
    StMethodDecl ParseInterfaceMethod(const std::string& owner);
    // 调用实参表（位置/命名、'=>' 输出、NOT 取反输出）；光标停在 ')' 上。
    // FB 实例 / FUNCTION / 方法调用共用（实参语法必须完全一样）。
    void ParseCallArgs(std::vector<StCallArg>& out);
    // 表达式位调用（FUNCTION / 内建 / 方法）的实参表；光标停在 ')' 上。
    void ParseExprArgs(StExpr& e);
    // OOP 方法调用：形状探测（只看 token，不建 AST）与接收者路径解析
    bool AtMethodCallShape() const;
    StExprPtr ParseMethodReceiver();
    // ---- CONFIGURATION 的各段（由 ParseConfiguration 驱动）----
    // 一个作用域（配置本身或某个资源）内的声明，直到结束关键字或 RESOURCE。
    // endKw 只进报错文案：源码在这里到头时，要说出**缺的是哪个关键字**。
    void ParseConfigScope(const char* scope, const char* endKw,
                          std::vector<StConfigVar>& globals,
                          std::vector<StConfigTask>& tasks,
                          std::vector<StConfigInstance>& instances,
                          std::vector<StAccessDecl>& accesses,
                          std::vector<StVarConfigDecl>& varConfigs);
    // VAR_ACCESS 的一条 / VAR_CONFIG 的一条（路径 = Ident ('.' Ident)*）
    void ParseConfigAccess(std::vector<StAccessDecl>& out);
    void ParseConfigVarConfig(std::vector<StVarConfigDecl>& out);
    std::string ParseConfigDottedPath(const char* what);
    void ParseConfigGlobals(std::vector<StConfigVar>& out);
    void ParseConfigTask(std::vector<StConfigTask>& out);
    void ParseConfigProgram(std::vector<StConfigInstance>& out);
    // 连接右侧（%IX0.0 / 全局名 / 实例路径 / 常量）按原文收下，语义由宿主判
    std::string ParseConfigOperand(const char* what);
    // 声明段产物 -> 配置级全局变量；全局表带不动的形态（数组/指针/字符串/结构体）
    // 在这里点名拒绝，不收下再悄悄丢
    StConfigVar MakeConfigVar(const StVarDecl& d);    // 消费 {…} 编译指示，把 {attribute 'retain'/'non_retain'/'constant'} 折叠进
    // 声明标志；其余 pragma 原样略过（不参与代码生成，matiec 也只是透传给后端）。
    // retain / persistent 都是三态（-1 未提及 / 0 NON_x / 1 x），这样声明行的
    // {attribute 'non_retain'} 能盖住块级 RETAIN（与块限定符同语义）。
    void ConsumePragmas(bool& constant, int& retain, int& persistent);
    // 标量声明初值（:= 右侧）：TRUE/FALSE | 类型名#枚举值 | 带符号整数字面量
    void ParseScalarInit(StVarDecl& d);
    StStmtPtr ParseStatement();
    std::vector<StStmtPtr> ParseStmtsUntil(std::initializer_list<const char*> stopKws,
                                           const std::string& blockName,
                                           bool stopAtIntLit = false);
    StStmtPtr ParseIf();
    StStmtPtr ParseCase();
    StStmtPtr ParseFor();
    StStmtPtr ParseWhile();
    StStmtPtr ParseRepeat();
    // 解析一个 CASE 标签条目（整数值/限定枚举/裸枚举/子范围），追加到 cb
    void ParseCaseEntry(StCaseBranch& cb);
    // CASE 分支体边界探测：当前位置是否为下一分支的标签起点
    // （整数字面量含负号 | 限定枚举 Type#Value | 裸枚举 Ident ':'）
    bool AtCaseLabelStart() const;
    // 带符号整数字面量（初始化/CASE 标签/枚举值共用；-v/+v 折叠）
    long long ParseSignedInt();
    // 常量表达式边界（数组维度/子范围上下界）：整数字面量与**本 POU 此前声明的**
    // 整型 VAR CONSTANT 经 + - * / MOD 组合，编译期求值（matiec -a 的常量折叠；
    // 变界数组 ARRAY[1..n]（n 是普通变量）仍拒绝——IEC 要求 non-varying）。
    long long ParseConstIntBound(const char* what);
    bool EvalConstInt(const StExpr& e, long long* v);
    // 标量初值字面量：整数 / REAL / '字符串' / TRUE|FALSE（保留 kind）
    IrValue ParseScalarLiteral();
    // 数组初始化列表 [e, ...]（声明初值）：元素可为标量字面量（含 TRUE/FALSE、
    // 类型限定字面量与枚举值）、嵌套列表（按行主序递归打平）或 n(elem) 重复形式
    // （n 为整数字面量，elem 可为列表）。limit 是声明维度的元素总数，用于在展开
    // 重复形式前拦下超长初始化。enumTexts 与 out 逐下标对齐：枚举元素存原文
    // （"类型名#值" 或裸值名）代码生成期再解析，普通元素存空串。
    void ParseArrayInitElems(std::vector<IrValue>* out,
                             std::vector<std::string>* enumTexts, long long limit);
    void ParseArrayInitElem(std::vector<IrValue>* out,
                            std::vector<std::string>* enumTexts, long long limit);
    // 类型限定字面量 <基本类型名>#<字面量>（matiec integer_literal/real_literal/
    // bit_string_literal 与 BOOL#TRUE|FALSE|0|1），消费掉类型名与 '#'，返回值。
    // bitString 非空时写入"是否按位模式参与范围检查"。
    IrValue ParseTypedLitValue(const StToken& typeTok, bool* bitString = nullptr);
    // 声明处的子范围后缀 name : INT (0..100)（没有 '(' 时什么都不做）
    // 子范围约束 type(lo..hi)：返回是否消费了一个 (lo..hi)。bounds 非空时带回。
    // acceptOnly=true 用于"结构体成员"这种本版本不生效的位置——点名拒绝，
    // 而不是收下范围再悄悄丢掉（那等于给源码一个假的约束感）。
    bool ParseSubrangeSuffix(const std::string& type, bool isPtr, bool hasDims,
                             bool acceptOnly = false,
                             long long* lo = nullptr, long long* hi = nullptr);

    // ---- 表达式 ----
    // 优先级低→高（对齐 matiec 的非终结符阶梯 iec_bison.yy:7498-7740）：
    //   OR → XOR → AND/& → 相等(= <>) → 关系(< > <= >=) → 加减 → 乘除/MOD
    //   → 幂 **（左结合）→ 一元(- + NOT) → 原子
    StExprPtr ParseExpr();
    StExprPtr ParseOr();
    StExprPtr ParseXor();
    StExprPtr ParseAnd();
    StExprPtr ParseEq();    // = <>（matiec 的 comparison）
    StExprPtr ParseRel();   // < > <= >=（matiec 的 equ_expression）
    StExprPtr ParseShift();  // << >>（matiec 的 shift_expression）；关系 < 移位 < 加减
    StExprPtr ParseAdd();
    StExprPtr ParseMul();
    StExprPtr ParsePower();  // ** 左结合
    StExprPtr ParseUnary();
    StExprPtr ParseAtom();
    // IEC 的"运算符函数"（ADD/SUB/MUL/DIV/MOD/AND/OR/XOR/EQ/NE/LT/LE/GT/GE/MOVE
    // 与时间算术 ADD_TIME/SUB_TIME/MULTIME/DIVTIME/…，matiec standard_function_names.c）
    // 折成等价的运算符表达式；不是这一类时返回 nullptr，调用方保留 Call 节点。
    StExprPtr DesugarOpFuncCall(StExpr& call, const StToken& nameTok);
    // 命名实参对位：标准函数/转换函数按形参表重排成位置实参（乱序也接受，
    // 形参名写错/重复报错）；名字不在表里（用户 FUNCTION）则保留形参名，
    // 由 codegen 按被调签名对位。
    void ResolveNamedBuiltinArgs(StExpr& call, const StToken& nameTok);
    // 标识符基名 + 后缀链（.成员 / [下标]），ParseAtom 与左值共用。
    // stopAtCall=true 时在 ". 方法名 (" 之前停下（方法调用的接收者路径）。
    StExprPtr ParseVarWithSuffix(const StToken& nameTok, bool stopAtCall = false);
    StExprPtr MakeBin(StBinaryOp op, StExprPtr l, StExprPtr r, const StToken& opTok);

    std::vector<StToken> tk_;
    size_t pos_ = 0;
    const StTypeTable* types_ = nullptr;  // POU 编译时的工程类型表（可空）
    // 已解析的整型 VAR CONSTANT（小写名 → 值），供数组/子范围边界的常量表达式引用。
    // 只收录"此前声明"的：声明序即可见序，与 TYPE 表的前向引用不同口径（matiec -a
    // 也是代码生成期折叠，同样只看得到先声明的）。
    std::map<std::string, long long> constInts_;
};

} // namespace ladderapp::st
