#pragma once
// ST 语法树（stengine 内部头）。
#include <memory>
#include <string>
#include <vector>

#include "ladderapp/st/StEngine.hpp"  // StPouKind（公共枚举）

namespace ladderapp::st {

struct StPos {
    int line = 0, col = 0;
};

enum class StExprKind { Literal, Var, Unary, Binary, Call, MethodCall };
enum class StUnaryOp { Neg, Plus, Not, AddrOf };
enum class StBinaryOp {
    Add, Sub, Mul, Div, Mod, Pow,
    And, Or, Xor,
    Eq, Ne, Lt, Gt, Le, Ge,
    // 移位运算符（IEC 61131-3 第 3 版）。与 SHL()/SHR() 函数写法同义，
    // 优先级按 §6.6.2 排在关系运算之上、加减之下。
    Shl, Shr,
};

struct StExpr;
using StExprPtr = std::unique_ptr<StExpr>;

// Var 后缀链的一段：成员访问 .name、数组下标 [expr]、位访问 .3、指针解引用 ^
// （如 pt.arr[i].x → Var(pt) + Member(arr) + Index(i) + Member(x)）
struct StSuffix {
    enum class Kind { Member, Index, Deref, Bit };
    Kind kind = Kind::Member;
    StPos pos;
    std::string member;  // Member
    StExprPtr index;     // Index
    long long bit = -1;  // Bit：位号（词法给的十进制数字）
};

struct StExpr {
    StExprKind kind = StExprKind::Literal;
    StPos pos;
    IrValue literal;                  // Literal：整数或 REAL 字面量（带 kind）
    // TRUE/FALSE 是 BOOL 字面量：值上就是 1/0，但类型身份必须留住，否则
    // TO_STRING(TRUE) 会按整数给出 '1'（IEC 规定 ANY_TO_STRING(BOOL) 给
    // 'TRUE'/'FALSE'），具名转换函数的实参类型校验也无从判起。
    bool isBoolLit = false;
    // "…"(双引号) 是 WSTRING/WCHAR 字面量：值同样是字符序列（UTF-8 承载），但
    // 容量与 LEN/LEFT/… 的位置按**码点**计，且与 STRING 之间必须显式转码。
    // 类型身份留住在这里，codegen 才知道该给 Op 的 aux 打宽标记。
    bool isWideLit = false;
    // 位串字面量（2#/8#/16# 前缀）：按位模式而非有符号数值参与范围检查，
    // 因此 16#FFFFFFFF 可以合法赋给 DINT（IEC 61131-3 的 ANY_BIT 字面量规则）
    bool bitString = false;
    // 整数类字面量的词法原文（"5" / "16#FF" / "T#1.5s"）。比较的同型检查据此把
    // 日期时间字面量与普通整数分开（StCodegen::ComparisonCands）。
    std::string litText;
    bool IsRealLit() const {
        return kind == StExprKind::Literal && literal.IsReal();
    }
    bool IsStrLit() const {
        return kind == StExprKind::Literal && literal.IsStr();
    }
    std::string name;                 // Var（基名，后接 suffix 链）
    std::vector<StSuffix> suffix;     // Var 后缀链（可为空）
    StUnaryOp uop = StUnaryOp::Neg;   // Unary
    StBinaryOp bop = StBinaryOp::Add; // Binary
    // Call（内建函数 / FUNCTION）：ABS/MIN/MAX/LIMIT/SQRT/SHL(IN := w, N := 1)…
    // MethodCall（OOP）：a 是接收者表达式（Var 链，如 inst / inst.inner / THIS），
    // callee 是方法名。接收者的静态类型必须是 FB 实例，方法按继承链静态解算。
    std::string callee;
    std::vector<StExprPtr> args;
    // 与 args 平行：非空 = 该实参是命名实参（形参名）。matiec 允许命名实参写进
    // 表达式里的函数调用（iec_bison.yy 的 formal_expression_call），形参名按
    // 标准函数库（lib/standard_functions.txt）取。空串 = 位置实参。
    std::vector<std::string> argNames;
    bool named = false;   // 形参名调用（内建已按形参表对位；POU 由 codegen 对位）
    // Unary 用 a；Binary 用 a/b
    StExprPtr a, b;
};

struct StStmt;
using StStmtPtr = std::unique_ptr<StStmt>;

struct StIfBranch {
    StExprPtr cond;
    std::vector<StStmtPtr> body;
};

// CASE 标签：整数值 | 限定枚举名（Type#Value）| 裸枚举值名
struct StCaseLabel {
    enum class Kind { Int, EnumScoped, EnumBare } kind = Kind::Int;
    long long value = 0;
    std::string text;  // EnumScoped: "Type#Value"；EnumBare: 值名
};
// CASE 子范围标签 lo..hi
struct StCaseRange { long long lo = 0, hi = 0; };

struct StCaseBranch {
    std::vector<StCaseLabel> labels;
    std::vector<StCaseRange> ranges;
    StPos pos;
    std::vector<StStmtPtr> body;
};

// 调用语句的一个实参（fbInst(IN := x, Q => y)）：
// - formal 为空 = 位置实参（按被调者形参声明顺序对齐）；
// - isOutput=true（`formal => var`）表示把输出形参拷到 var（FB 调用的输出读法）。
struct StCallArg {
    StPos pos;
    std::string formal;
    bool isOutput = false;
    // NOT 取反输出绑定（matiec 扩展：fb(NOT ENO => err)）：拷贝时把 BOOL 输出取反。
    // 只对 '=>' 输出形参合法，codegen 校验形参类型必须是 BOOL。
    bool negated = false;
    StExprPtr value;
};

struct StStmt {
    enum class Kind { Empty, Assign, RefAssign, Call, MethodCall, TaskCtl, If, Case, For,
                      While, Repeat, Exit, Continue, Return, Jump, Label };
    Kind kind = Kind::Empty;
    StPos pos;
    // Assign：target 为 Var 表达式（含后缀链：标量/成员/下标元素）
    // RefAssign：`r REF= x` —— REFERENCE TO 的绑定。绑定与写穿必须分开：
    //   := 在引用上是"写进被指变量"（隐式解引用），所以绑定另用 REF= 表达
    //   （IEC 61131-3 v3 / CODESYS 的 Data Type: REFERENCE TO 同一口径）
    std::unique_ptr<StExpr> target;
    StExprPtr value;
    // Jump/Label：标签名。JMP 是 IEC 61131-3 的派生语言元素，CFC 的页内跳转元件
    // 就发它（[CO]CFCJumpElement.cs:62-89 的形状 IF c THEN JMP lbl; END_IF、
    // [CO]CFCLabelElement.cs:60 的 lbl:）。名字按 IEC 标识符口径比较（不区分大小写），
    // 所以这里存原文、解析与产码各自折叠。
    std::string label;
    // Call：被调名（FB 实例名或 FUNCTION 名）与实参表
    std::string callee;
    std::vector<StCallArg> callArgs;
    // TaskCtl：任务服务调用 `T1.STOP()`。task=任务名原文、service=大写后的服务名；
    // 名字对不对由代码生成对着工程任务表判，语法层不猜
    std::string task;
    std::string service;
    // If
    std::vector<StIfBranch> ifBranches;  // IF + ELSIF*，elseBody 为 ELSE 体
    // Case
    StExprPtr selector;
    std::vector<StCaseBranch> caseBranches;
    // For
    std::string loopVar;
    StPos loopVarPos;
    StExprPtr from, to, by;
    // While/Repeat 条件；Repeat 为 UNTIL 条件
    StExprPtr cond;
    // While/Repeat/For 循环体；If/Case 的 ELSE 体
    std::vector<StStmtPtr> body;
    std::vector<StStmtPtr> elseBody;
};

// 数组维度 [lo..hi]
using StDim = std::pair<long long, long long>;

struct StVarDecl {
    std::string name;
    std::string type;  // 元素类型名（基本类型 / 别名 / 结构体 / 枚举名）
    // 泛型形参约束（ANY_*，见 StEngine.hpp 的 StGenericClass）。
    // None = 普通具体类型。只允许出现在**形参位置**（Parser 负责拦 VAR/VAR_TEMP/
    // VAR_GLOBAL 上的泛型），体内按整数形态生成（IR 槽的默认形态）。
    StGenericClass generic = StGenericClass::None;
    std::vector<StDim> dims;  // 数组维度（空 = 标量）
    bool isPointer = false;   // POINTER TO <type>：type 即最内层被指向的类型
    int ptrDepth = 1;   // 指针层级：REF_TO REF_TO T 为 2（matiec -R 的多级扩展）
    // REFERENCE TO <type>：存储与指针相同（"槽编号+1"，0=未绑定），但使用侧不同：
    // 访问隐式解引用（不需要 ^），绑定走 REF= 而不是 :=
    bool isReference = false;
    long long strLen = 0;     // STRING[n] 的容量；0 = 用类型表里的默认容量
    // 边沿声明（matiec iec_bison.yy:3778 的 edge_declaration，只在 input_declaration
    // 里出现）：0=无，1=R_EDGE，2=F_EDGE。语义是"每次执行体之前，把本次注入的形参
    // 值与上次保存的原始值比较，只保留跳变那一拍"，所以过滤必须发生在体的最前面
    //（写入方是调用期的实参注入，不是体内的赋值语句）。
    int edge = 0;
    // 初始化：标量 hasInit=init 值（IrValue 带 kind，REAL 初值不再被截断）；
    // 枚举型标量用 enumInit（"类型名#值"，编译期查类型表解析）；
    // 数组 arrayInit 按元素平铺（长度 ≤ 元素总数）
    bool hasInit = false;
    IrValue init;
    bool initBitString = false;   // 初值是 2#/8#/16# 位串字面量（范围检查按无符号宽度）
    std::string enumInit;
    std::vector<IrValue> arrayInit;
    // 与 arrayInit 逐下标对齐的枚举元素原文（"类型名#值" 或裸值名；空 = 普通字面
    // 量元素）。数组初始化里的枚举值在解析期拿不到值（类型表还没查），只能先记
    // 文本，代码生成期按元素类型解析——与标量 enumInit 同一条路。重复形式 n(elem)
    // 展开时两表同步复制，长度恒等。
    std::vector<std::string> arrayInitEnums;
    // 形参方向（仅 FUNCTION_BLOCK 的 VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT 有意义）；
    // In: VAR_INPUT, Out: VAR_OUTPUT, InOut: VAR_IN_OUT（按引用）, Internal: VAR,
    // Temp: VAR_TEMP, Global: VAR_GLOBAL, External: VAR_EXTERNAL（引用同名全局）
    enum class Dir { Internal, In, Out, InOut, Temp, Global, External, Stat } dir =
        StVarDecl::Dir::Internal;
    // AT 直接变量（IEC located variable）：原文地址串（"%MW8000"），空 = 未定位。
    // 语义按 matiec 的口径：地址只是同一存储单元的另一个句柄，matiec 自己不计算
    // 字节基址/位偏移（stage4 把 %MW8000 透传成 extern 指针，重叠与否由 target
    // 决定），所以我们这边同样落成"别名"，不做 %X0/%B0/%W0 的地址换算。
    std::string addr;
    // addr 是**未完成**定位（%I* / %Q* / %M*，可带宽度字母 %IX*）：区与宽度已定，
    // 偏移由配置填。IEC 的 incomplete_located_var_decl，词法见 matiec
    // iec_flex.ll:936（%[IQM]\*）。这类声明不落成映像别名（还没有具体格子可指），
    // 变量就是一个普通内部槽，同时经 StCompileResult.incompleteLocs 报给宿主，
    // 由组态侧（编辑器的映像 I/O）决定补到哪一格。
    bool incompleteAddr = false;
    bool retain = false;      // 块限定符 RETAIN
    // 块限定符 PERSISTENT（IEC 61131-3 第 3 版）：掉电保持 + **跨下载/冷复位保留**。
    // 与 RETAIN 的差别只在"什么时候被清掉"：RETAIN 在冷复位时归初值，PERSISTENT
    // 连冷复位都不清，只有显式的"删除保持数据"才清。两者的介质也分开落盘
    //（boot/retain.dat 与 boot/persistent.dat），因为它们的生命周期不同。
    bool persistent = false;
    bool constant = false;    // 块限定符 CONSTANT（赋值在代码生成期即报错）
    // 子范围约束 name : INT(0..100)（matiec subrange_specification）：
    // hasSub 为真时，赋给该变量的常量必须落在 [subLo, subHi] 内
    bool hasSub = false;
    long long subLo = 0, subHi = 0;
    StPos pos;
};

// METHOD 声明块（IEC 61131-3 第 3 版）：FB 体内可多个。
//   METHOD [ABSTRACT|FINAL] [OVERRIDE] 名 [: 返回类型]
//     VAR_INPUT … END_VAR
//     体
//   END_METHOD
// 本实现把它编译成**独立的 FUNCTION POU**（展平名 "<类型>_<方法>"），体内多一个
// 隐藏的实例前缀 __self（见 StCodegen 的 selfVar_）。
struct StMethodDecl {
    std::string name;
    StPos pos;
    std::string retType;          // 空 = 无返回值
    long long retStrLen = 0;
    StAccess access = StAccess::Public;
    bool isAbstract = false;      // 无体；派生类必须 OVERRIDE 出具体实现
    bool isOverride = false;      // 重写继承链上的同名方法（不写就是错误，IEC 语义）
    bool isFinal = false;         // 不允许再被派生类重写
    std::vector<StVarDecl> decls;
    std::vector<StStmtPtr> body;
};

// POU 类型：StPouKind（公共枚举，见 StEngine.hpp）
struct StProgram {
    StPouKind kind = StPouKind::Program;
    std::string name;
    StPos namePos;
    // ---- OOP（FUNCTION_BLOCK / INTERFACE 有意义）----
    std::string extendsName;   // FUNCTION_BLOCK … EXTENDS <名>；INTERFACE … EXTENDS <接口>
    StPos extendsPos;
    // FUNCTION_BLOCK … IMPLEMENTS I1, I2：接口契约清单（声明序）。编译期由
    // ValidateClass 核对"接口存在 + 本类沿继承链实现了接口的每个方法（签名一致）"。
    std::vector<std::string> implementsNames;
    StPos implementsPos;
    bool isAbstract = false;   // FUNCTION_BLOCK ABSTRACT：不能实例化
    bool isFinal = false;      // FUNCTION_BLOCK FINAL：不能被 EXTENDS
    std::vector<StMethodDecl> methods;
    std::string returnType;  // 仅 FUNCTION：返回类型名
    long long returnStrLen = 0;  // 返回类型为 STRING[n] 时的容量（0=默认）
    // POU 声明前写了 {disable code generation}：仍全量解析与类型检查（签名进
    // 调用表，调用点能校验实参），但不生成可执行体。参考的 lib/standard_FB.txt
    // 与 lib/standard_functions.txt 就是整段包在这个开关里（实现放在 C 里）；
    // 本工程的 POU 全部由 IR 执行，所以"不生成"的后果是"只有声明没有实现"，
    // 调用点必须在装载期精确报错，不能静默当空体执行。
    bool codeGenDisabled = false;
    std::vector<StVarDecl> decls;
    std::vector<StStmtPtr> body;
};

} // namespace ladderapp::st
