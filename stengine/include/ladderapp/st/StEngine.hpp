#pragma once
// stengine 模块：IEC 61131-3 ST 编译引擎（纯 C++，无 Qt）。
// 将 POU（PROGRAM / FUNCTION_BLOCK / FUNCTION）的 ST 源码编译为与梯形图一致的
// IR Op 序列。语言范围（2026-09-28 校订，逐条有测试锚点，见 test/stengine_test.cpp）：
//   - 类型：13 个整型 + TIME + REAL/LREAL + STRING[n]/CHAR + WSTRING[n]/WCHAR +
//     LWORD + DATE/TOD/DT（可声明的类型身份）+ TYPE...END_TYPE：STRUCT / 枚举 / 别名；
//     仍缺 LTIME（LTIME# 字面量归一成 TIME）、LSTRING、UNION；
//   - 数组：ARRAY [lo..hi, ...] OF 元素类型（多维；元素可为结构体/字符串）；
//     成员/元素访问链 a.b[i].c，变量下标走 OP_ELEM_* 间接寻址；
//   - 指针：POINTER TO T 与 &x / ADR / p^ / NULL（整数化的"槽编号+1"表示）；
//     REFERENCE TO 自动解引用、LOC / BITADR 已落地；
//   - 直接变量：%I/%Q/%M + X/B/W/D/L 前缀（matiec 词法同口径，只认大写），
//     "x AT %MW8000" 让地址与声明变量归一到同一槽，裸地址可直接读写；
//     未完成定位 "x AT %I*" 只做声明（区已定、偏移待组态补），登记进
//     StCompileResult::incompleteLocs 交给宿主；
//   - 声明段与限定符：VAR / VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT / VAR_TEMP /
//     VAR_GLOBAL / VAR_EXTERNAL / VAR_STAT / VAR_ACCESS / VAR_CONFIG；块级
//     CONSTANT / RETAIN / NON_RETAIN、逐条 AT 地址、BOOL 的 R_EDGE/F_EDGE 语法位、
//     {attribute ...} pragma。仍缺 PERSISTENT、UNION；
//   - 编译指示：{#include "file"} 的文件展开**不在这里**（stengine 无文件 I/O），
//     由 common/StIncludeMap 在宿主侧展开后把文本喂进来；{disable code generation}
//     到 {enable code generation} 区间的 POU 做完整语义检查与接口抽取但不产码
//     （StCompileResult::declarationOnly，链接期调用它会被拒）；
//   - POU 互调：ST 源码里调用其它 POU 编成与梯形图 ELEM_ST_CALL **同形**的
//     OP_ST_CALL，由 common/StLink 在装载期递归内联展开（含调用环检测）；
//     宿主可用 CompileInDependencyOrder 批量编译，按依赖序重试到不动点，
//     环给出"互相调用"总结 —— 调用方不必自己排 POU 顺序；
//   - 初始化：标量 := 字面量、数组 := [v1, v2, ...]（首次进入 POU 生效，
//     $st_init_<pou> 标志守卫；FB 展开后按实例一次）；
//   - 语句：赋值、IF/ELSIF/ELSE、CASE（整数/枚举/子范围/ELSE）、FOR（正负步长）、
//     WHILE、REPEAT/UNTIL、EXIT、CONTINUE、RETURN、FB 实例调用语句（formal := 表达式 /
//     formal => 变量）、FUNCTION 调用表达式；
//   - 函数：40+ 具名内建（算术/三角/指数/选择/位移/字符串）+ 完整
//     <源>_TO_<目标> / ANY_TO_<目标> / TO_<目标> 转换族 + 字符串函数族；
//   - (* *) 与 // 注释；关键字与标识符大小写不敏感（生成 Op 一律用声明处大小写
//     作为规范名；同一 POU 内不同大小写的同名声明视为重复声明）。
// 不支持的语法一律报出行列与具体原因，不做静默降级；刻意未实现的（LTIME/LSTRING/
// UNION/PERSISTENT、字符串递归函数 DEPTH）在报错文案里点名。
// 调用模型：FUNCTION_BLOCK/FUNCTION 不单独执行，由 common/StLink 的
// ExpandStCalls 在加载期按实例前缀内联展开进执行段。
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {

// POU 类型：PROGRAM（独立执行段）/ FUNCTION_BLOCK（实例状态，可被梯形图调用）/
// FUNCTION（无状态，函数名即返回值变量，可被梯形图调用）
enum class StPouKind { Program, FunctionBlock, Function };
const char* PouKindName(StPouKind k);  // "PROGRAM"/"FUNCTION_BLOCK"/"FUNCTION"

// ---- IEC 61131-3 基本数据类型表（单一事实源）----
// 语法分析（StParser）、代码生成（StCodegen）与编辑器变量表下拉共用这一张表。
// 此前是三份各自硬编码的清单，且已经漂移（编辑器缺 LINT/ULINT）；宽度与符号性
// 在这里登记后，赋值范围检查/无符号比较/浮点分派才有唯一判据。
enum class StBasicType : unsigned char {
    Unknown = 0,
    Bool, Byte, Word, Dword, Lword,
    Sint, Usint, Int, Uint,
    Dint, Udint, Lint, Ulint,
    Time, Date, Tod, Dt,   // 日期时间家族，见 StIsTimeFamily
    Real, Lreal,
    String, Char,
    Wstring, Wchar        // 宽字符族（IEC 的 WSTRING/WCHAR，按码点计数），见 isWide
};

struct StBasicTypeInfo {
    const char* name;      // 规范大写名（用于展示与 IR 符号表 type 字段）
    StBasicType id;
    int bits;              // 声明位宽；日期时间家族按运行期存储宽度记 64；
                           // STRING/WSTRING 此处记**默认容量**（字符/码点数）
    bool isUnsigned;       // 数值符号性（日期时间/Real/String 不参与，取 false）
    bool isReal;           // REAL/LREAL：生成期据此选择浮点 Op 变体
    bool isString;         // STRING/CHAR/WSTRING/WCHAR：走字符串 Op，容量可被 [n] 覆盖
    // 宽字符族：容量与 LEN/LEFT/RIGHT/MID/FIND 的位置一律按**码点**计，
    // 窄字符串（STRING/CHAR）按字节计。运行期两种形态共用字符串 Op，差别由
    // Op 的 aux 高位标记带下去（见 IrModel.hpp 的字符串 Op 段）。
    bool isWide = false;
};

const std::vector<StBasicTypeInfo>& StBasicTypes();
StBasicType StClassifyBasic(const std::string& name);  // 大小写不敏感；未知返回 Unknown
const StBasicTypeInfo* StFindBasic(StBasicType t);     // Unknown 返回 nullptr
bool StIsBasicType(const std::string& name);
// 日期时间家族（TIME/DATE/TOD/DT）：int64 承载，但不是整数 —— 位访问 .N、
// 位运算与 TO_STRING 都按"时间"处理（对齐 matiec 的 time/tod/dt_type_name_c）
bool StIsTimeFamily(StBasicType t);
// 整型基本类型（SINT/USINT … LINT/ULINT，不含位串/BOOL/时间/实型/String）；
// 子范围约束与 FOR 控制变量只认这一族（matiec 的 ANY_INT）
bool StIsIntegerBasic(StBasicType t);

// 日期时间字面量的类型前缀归类（"T"/"TIME"/"LTIME" → TIME，…）；非该族 Unknown。
// 词法器、语法分析与代码生成的比较同型检查共用这一处前缀表，避免各自硬编码漂移。
StBasicType StTimeLiteralType(const std::string& typePrefix);

struct StError {
    std::string pou;
    int line = 0, col = 0;
    std::string message;
    // 未解析的名字（可空）：见 StDiag::symbol。前向引用重试按它判定"这条错误是
    // 不是只因为被调方还没编译"，不去匹配错误文本。
    std::string symbol;
};

// POU 接口的一个参数（名 + 声明类型名）。类型名可能是基本类型，也可能是
// TYPE 声明的结构体/枚举/别名 —— 调用侧按名字在目标 POU 的类型表里解析，
// 拿不到时退化为"只校验名字与元数"（不把未知当成错误，避免跨 POU 的假报错）。
struct StParamInfo {
    std::string name;
    std::string type;
    // 形参的**声明约束**必须跟着签名走，否则调用点什么都查不了：
    //  · strCap：STRING[n] 形参的容量（0 = 用基本类型默认）。注入是 StLink 的
    //    整槽拷贝，不在调用点截断就会把超出声明容量的串塞进被调方形参。
    //  · hasSub/subLo/subHi：子界形参（x : INT(0..100)）的边界，调用点据此在
    //    注入前插运行期越界陷阱。
    long long strCap = 0;
    bool hasSub = false;
    long long subLo = 0, subHi = 0;
    // 聚合形参类别：0=标量/枚举/FB 实例，1=命名结构体（type 为结构体名），
    // 2=定界数组（type 为元素类型名，维界在 dims）。VAR_INPUT/VAR_IN_OUT 支持
    // 结构体与数组（MC_* 的 AXIS_REF 与 LREAL 缓冲引脚依赖它）；VAR_OUTPUT 暂不支持。
    int agg = 0;
    // agg==2 时的声明维界 [lo..hi]（行主序，与数组平面名 "[i][j]" 同序）
    std::vector<std::pair<long long, long long>> dims;
};

// 可被调用的 POU 签名（POU 互调用）。由宿主在编译完一个 POU 后累加：
// RuntimeEngine/EditorWindow 都是先编 FB/FUNCTION、后编 PROGRAM，所以调用点上
// 被调方的签名一定已经就位。
struct StPouSignature {
    std::string name;
    StPouKind kind = StPouKind::Function;
    std::vector<StParamInfo> inputs;    // VAR_INPUT（FB）
    std::vector<StParamInfo> outputs;   // VAR_OUTPUT（FB）
    std::vector<StParamInfo> inOuts;    // VAR_IN_OUT（FB）
    std::vector<StParamInfo> varDecls;  // FUNCTION 的形参域 = 全部 VAR 声明
    std::string retVar;                 // 仅 FUNCTION：返回值变量名（= POU 名）
    std::string retType;                // 仅 FUNCTION：返回值类型名
};
using StPouCatalog = std::vector<StPouSignature>;

// ---- 数据类型表（TYPE...END_TYPE 解析产物，供编译期类型解析）----
struct StStructMember {
    std::string name;
    std::string type;                                     // 元素类型名
    std::vector<std::pair<long long, long long>> dims;    // 数组维度（空=标量）
    long long strLen = 0;   // 成员为 STRING[n] 时的容量（0=默认；ARRAY 时指元素）
};
// TYPE 别名：MyInt : INT; / MyArr : ARRAY[1..3] OF INT; / MyStr : STRING[10];
// 后两种在使用点展开成声明自带的 dims/strLen（见 StParser::ParseTypeSpec），
// 于是下游（codegen/编辑器）只需处理"声明自己带维度/容量"这一种形态。
struct StTypeAlias {
    std::string type;                                     // 目标类型名
                                                          //（dims 非空时是元素类型名）
    std::vector<std::pair<long long, long long>> dims;    // 数组维度（空=标量别名）
    long long strLen = 0;                                 // STRING[n]（0=默认容量）
    // 子范围约束（IEC 61131-3 4.3.4 的 derived datatype：TYPE MyR : INT(0..100)）：
    // hasSub 为真时，赋给该类型的常量必须落在 [subLo, subHi] 内
    bool hasSub = false;
    long long subLo = 0, subHi = 0;
};
struct StTypeTable {
    // 结构体名 -> 成员（有序）
    std::map<std::string, std::vector<StStructMember>> structs;
    // 枚举名 -> (值名, 数值)（有序）
    std::map<std::string, std::vector<std::pair<std::string, long long>>> enums;
    // 别名 -> 目标类型（可为基本类型、另一命名类型，或数组/定长字符串）
    std::map<std::string, StTypeAlias> aliases;

    bool HasType(const std::string& name) const {
        return structs.count(name) || enums.count(name) || aliases.count(name);
    }
};

// 聚合 VAR_INPUT 形参（结构体/定界数组）逐槽拷贝计划中的一槽。
// suffix 是相对形参基名的平面片段：".Id" / "[0]" / ".m[1]"（不含基名）。
// kind 决定 StLink 在调用前缀合成的拷贝算子：0=整数/BOOL（OP 5），
// 1=浮点 REAL/LREAL（OP_FVAR_TO_VAR），2=字符串（OP_STR_ASSIGN，cap=容量）。
// VAR_IN_OUT 聚合形参不拷贝，由 StLink 按标识符段边界重定址（见 inOutRefs）。
struct StAggSlot {
    std::string suffix;
    int kind = 0;
    long long cap = 0;
};

struct StAggInputPlan {
    std::string formal;                 // 形参规范名（声明处大小写）
    std::vector<StAggSlot> leaves;      // 行主序展开的全部叶子槽
};

struct StCompileResult {
    bool ok = false;
    StPouKind kind = StPouKind::Program;    // 本 POU 的种类（SignatureOf 带走进 catalog）
    std::vector<IrOp> ops;                  // 编译产物（失败时为空）
    std::vector<int> opLines;               // 与 ops 平行的源码行号（1 基；-1=无源行，
                                            // 如表达式中间临时 Op 归属语句行）。调试断点用
    std::vector<std::string> declaredVars;  // 全部 VAR 声明的基名（按声明顺序；
                                            // 数组/结构体变量只列基名）
    // VAR_GLOBAL / VAR_EXTERNAL 声明的名字（declaredVars 的子集）。实例化一个 PROGRAM
    // 时要把局部变量改成 "实例名.变量"，这两个段的名字必须留在共享作用域里不动。
    std::vector<std::string> sharedVars;
    std::vector<std::string> inputs;        // 仅 FB：VAR_INPUT 名（声明顺序）
    std::vector<std::string> outputs;       // 仅 FB：VAR_OUTPUT 名（声明顺序）
    std::vector<std::string> inOuts;        // 仅 FB：VAR_IN_OUT 名（声明顺序）
    std::vector<std::string> temps;         // VAR_TEMP 名（调用期工作区，不进接口）
    std::vector<std::string> retains;       // VAR RETAIN 段的变量名
    std::vector<std::string> constants;     // VAR CONSTANT 段的变量名
    std::vector<std::pair<std::string, std::string>> addrOf;  // 变量名 -> AT 地址
    // 变量名 -> 未完成定位原文（"sensor" -> "%I*"）。IEC 61131-3 的
    // incomplete_located_var_decl：区已定、偏移由软件配置补。编译侧只登记不绑定
    // （没有具体格子可指，变量就是普通内部槽），补全交给组态侧（编辑器"映像 I/O"）。
    std::vector<std::pair<std::string, std::string>> incompleteLocs;
    // 带类型的接口（与上面三组名字同序）。调用侧的类型检查与"实参求值到什么
    // 形态的槽"必须有唯一判据；此前只有名字列表，所以 POU 互调无法校验实参。
    std::vector<StParamInfo> inputDecls;
    std::vector<StParamInfo> outputDecls;
    std::vector<StParamInfo> inOutDecls;
    std::vector<StParamInfo> varDecls;      // FUNCTION 的形参域 = 全部 VAR 声明
    // 聚合 VAR_INPUT（结构体/数组）形参的逐槽拷贝计划，StLink 展开调用时据此合成
    // 实参→前缀_形参 的逐槽拷贝；标量形参不在此列（走单槽拷贝）
    std::vector<StAggInputPlan> inputAggPlans;
    // 聚合 VAR_OUTPUT 形参的逐槽拷回计划（IEC 61131-3 允许聚合输出）；VAR_IN_OUT
    // 聚合的计划同时登记进上面两份，展开器按方向各取所需
    std::vector<StAggInputPlan> outputAggPlans;
    std::string retVar;                     // 仅 FUNCTION：返回值变量（= POU 名）
    std::string retType;                    // 仅 FUNCTION：返回值类型名
    // 声明的 POU 落在 {disable code generation} 段里（matiec 标准库文件的写法）：
    // 语法分析与类型检查照常，签名可以进目录供调用侧校验，但**没有可执行体**
    //（ops 为空）。宿主必须把它当"只有声明"处理——调用它要精确报错，不能当成
    // 空实现的 POU 静默跑过去。
    bool declarationOnly = false;
    std::vector<StError> errors;
};

// 多 POU 源文本拆分结果条目（词法级拆分，不做完整语法检查）
struct StPouInfo {
    std::string name;
    StPouKind kind = StPouKind::Program;
    std::string source;       // 该 POU 的完整源码切片（含头尾关键字）
    size_t startOffset = 0;   // 切片在原文本中的字节偏移（编辑器映射文档行号用）
};

// CompileInDependencyOrder 的输入条目：一段 POU 源码 + 它的名字与外部变量集。
struct StPouSource {
    std::string name;
    std::string text;       // {#include} 已由宿主展开（stengine 不做文件 I/O）
    std::vector<std::string> externals;   // 仅 PROGRAM 用；FB/FUNCTION 留空
};

// ---- CONFIGURATION / RESOURCE（IEC 61131-3 6.6：配置决定"谁在什么时候跑"）----
// 语法口径取 matiec（iec_bison.yy:5958-6215 的 configuration/resource/task/program
// 产生式）与标准 Annex B，实例样例见 matiec 的 webserver/st_files/blank_program.st：
//   CONFIGURATION Config0
//     RESOURCE Res0 ON PLC
//       VAR_GLOBAL g : INT := 5; END_VAR
//       TASK Main (INTERVAL := T#50ms, PRIORITY := 0);
//       PROGRAM Inst0 WITH Main : prog0 (in1 := %IX0.0, out1 => %QX0.0);
//     END_RESOURCE
//   END_CONFIGURATION
// 任务初始化三项（SINGLE / INTERVAL / PRIORITY）在 matiec 的词法里**只在 TASK 括号内**
// 才是关键字（iec_flex.ll:1684-1688），别处仍是普通标识符 —— 本解析器同口径。

// TASK t ( ... );
struct StConfigTask {
    std::string name;
    bool hasInterval = false;
    long long intervalUs = 0;
    bool hasPriority = false;
    int priority = 0;
    bool hasSingle = false;
    std::string singleSource;   // SINGLE := 的右侧原文（事件触发源）
    int line = 0, col = 0;
};

// PROGRAM 实例括号里的连接：`var := 源` 灌输入、`var => 汇` 送输出
struct StConfigConn {
    std::string var;            // 实例内变量名（接口变量：VAR_INPUT/VAR_OUTPUT）
    std::string other;          // 另一端原文：直接变量 %IX0.0 / 全局名 / 实例路径
    bool output = false;        // true = "=>"（实例 → 外部），false = ":="（外部 → 实例）
    int line = 0, col = 0;
};

// PROGRAM [RETAIN|NON_RETAIN] 实例名 [WITH 任务] : PROGRAM 类型 [ (连接) ];
struct StConfigInstance {
    std::string name;           // 实例名（变量存储按 "实例名.变量" 定名）
    std::string pou;            // 被实例化的 PROGRAM 名
    std::string task;           // WITH 的任务名（空 = 资源里只有一个任务时跟随它）
    bool retain = false;
    std::vector<StConfigConn> conns;
    int line = 0, col = 0;
};

// VAR_GLOBAL 里的一条。配置级全局与工程全局表（ProjectDoc::globals）同源，
// 所以类型只带"标量能表达"的信息；派生类型（ARRAY/STRING[n]/POINTER/REFERENCE/
// 结构体）在装载期点名拒绝，不是悄悄丢掉 —— 全局表这条管道本身还不支持它们。
struct StConfigVar {
    std::string name;
    std::string type;
    bool hasInit = false;
    IrValue init;
    std::string initText;       // 非数值初值原文（FALSE / Mode#OFF / 'abc'）
    std::string addr;           // AT %MW0 的直接地址（空 = 未定位）
    bool retain = false;
    bool persistent = false;
    bool constant = false;
    int line = 0, col = 0;
};

// VAR_ACCESS 的一条访问声明：accessName : 路径 : 类型 [READ_ONLY|READ_WRITE]
// 路径可以是直接变量（%QX0.0）、实例路径（A.c1 / R1.A.c1）或 FB 实例成员路径
// （A.Counter.acc）。标准里 non_generic_type_name 必须与目标声明类型一致，
// 装载期按类型表核对。
struct StAccessDecl {
    std::string name;
    std::string path;           // 目标路径原文（点分）
    std::string type;
    bool readOnly = false;
    int line = 0, col = 0;
};

// VAR_CONFIG 的一条：路径 [AT 直接变量] : 类型 [:= 初值]
// matiec 的产生式（iec_bison.yy:6683）左边是 res.prog.fb.var，右边带 AT 定位或
// FB 批量初始化；后者本版本点名拒绝。
struct StVarConfigDecl {
    std::string path;
    std::string addr;           // AT %QX0.0（空 = 只重命名，不定位）
    std::string type;
    bool hasInit = false;
    IrValue init;
    int line = 0, col = 0;
};

// RESOURCE r ON 类型 ... END_RESOURCE
struct StConfigResource {
    std::string name;
    std::string type;           // ON 后面的资源类型名（实现定义，matiec 接受任意标识符）
    std::vector<StConfigVar> globals;
    std::vector<StConfigTask> tasks;
    std::vector<StConfigInstance> instances;
    std::vector<StAccessDecl> accesses;      // VAR_ACCESS（配置级）
    std::vector<StVarConfigDecl> varConfigs; // VAR_CONFIG（配置级）
    int line = 0, col = 0;
};

struct StConfiguration {
    std::string name;
    std::vector<StConfigVar> globals;      // 配置级 VAR_GLOBAL
    std::vector<StConfigTask> tasks;       // 配置级 TASK（不包在 RESOURCE 里的写法）
    std::vector<StConfigInstance> instances;
    std::vector<StConfigResource> resources;
    std::vector<StAccessDecl> accesses;    // 配置级 VAR_ACCESS
    std::vector<StVarConfigDecl> varConfigs;
};

class StEngine {
public:
    // 编译一个 POU（类型由源码首关键字决定）。externalVars 为外部（梯形图侧）
    // 已存在、可直接引用的变量名（基名；结构体成员/数组元素访问的外部基变量
    // 只需列基名）；仅 PROGRAM 可引用外部变量，FUNCTION_BLOCK/FUNCTION
    // 自包含（引用外部未声明变量报错）。types 为工程 TYPE 声明（可空）。
    // catalog 为**已被调 POU 的签名表**（POU 互调用；可空）。单独调 Compile
    // 时要自己保证"被调方先编"；一次编一批请用 CompileInDependencyOrder。
    StCompileResult Compile(const std::string& pouName,
                            const std::string& source,
                            const std::vector<std::string>& externalVars = {},
                            const StTypeTable* types = nullptr,
                            const StPouCatalog* catalog = nullptr,
                            const std::vector<std::string>* tasks = nullptr,
                            const std::vector<std::pair<std::string,
                                                          std::string>>* externalDecls = nullptr);
    // externalDecls：外部变量带类型表（名字, 类型名），可空。给了类型，PROGRAM 里
    // 才能对外部结构体（工程自动生成的 AX0:AXIS_REF）做成员访问；类型解析不出按
    // 无类型标量处理。tasks 见下。
    // tasks = 工程里的任务名清单（tasks 段或 CONFIGURATION 的 TASK）。任务服务调用
    // `T1.STOP()` 要照着它校验任务名：不传就是"编出一个运行期才知道对不对的调用"，
    // 所以调用它而没给表会直接报错。

    // 按依赖顺序编译一批 POU（前向引用）。matiec 用 `-p` 跑一遍预处理解析 +
    // stage3 的 remove_forward_dependencies 重排 AST 达到同一目的；这里等价地
    // "重试到不动点"：一轮里编成功的 POU 签名进表，只因为"被调方 / 实例类型还没
    // 编进来"而失败的留到下一轮。一轮没有任何进展就停 —— 剩下的就是真编不过的，
    // 其中错误里互相点名的那批附一句"互相引用"的说明（本运行时按内联展开，不支持
    // 递归调用）。
    //
    // out：与 sources 同序（条目的 ok 为真才有效）。catalog 非空则在末尾追加本轮
    // 全部成功的签名（顺序 = 实际编译顺序）。errs：全部错误。
    static bool CompileInDependencyOrder(const std::vector<StPouSource>& sources,
                                         const StTypeTable* types,
                                         std::vector<StCompileResult>* out,
                                         StPouCatalog* catalog = nullptr,
                                         std::vector<StError>* errs = nullptr);

    // 将一个源文本按顶层 POU 声明关键字（PROGRAM/FUNCTION_BLOCK/FUNCTION）
    // 拆分为多个 POU 源码切片（词法级：跳过注释，POU 头取后续标识符为名）。
    // 头后无名字等词法问题记入 errs（可空）；普通语法错误不在拆分阶段报告。
    // 空文本/无 POU 声明返回空列表。
    static std::vector<StPouInfo> SplitPous(const std::string& source,
                                            std::vector<StError>* errs = nullptr);

    // 解析 TYPE...END_TYPE 数据类型声明源（可含多个 TYPE 块、别名/结构体/枚举）。
    // 成功返回 true（errs 空）；语法/语义错误逐条记入 errs 并返回 false
    //（out 内容以成功解析部分为准）。
    static bool ParseTypes(const std::string& typeSource, StTypeTable& out,
                           std::vector<StError>* errs = nullptr);

    // 解析 CONFIGURATION 源文本（一个或多个 CONFIGURATION 块；多个时只有第一个
    // 会被后端使用，故直接报错而不是假装支持）。语法/语义错误逐条进 errs，
    // 返回 false。VAR_ACCESS / VAR_CONFIG 在本版本点名拒绝（见审计文档）。
    static bool ParseConfiguration(const std::string& source, StConfiguration& out,
                                   const StTypeTable* types = nullptr,
                                   std::vector<StError>* errs = nullptr);

    // 词法级收集全部 VAR/VAR_INPUT/VAR_OUTPUT 声明的变量名（按出现顺序去重）。
    // 容错：源码有语法错误时返回已收集部分。用于代码补全——PROGRAM 编译失败
    // 时仍能给出局部变量候选。
    static std::vector<std::string> CollectDeclaredVars(const std::string& source);
};

namespace st {
// IEC 字符串字面量的解码：$ 转义族（$$ $' $" $L $N $R $T、$xx、$(hex)）、引号翻倍、
// "$换行" 续行；宽串按码点（$XXXX / $(hex)，代理区 D800..DFFF 拒）。
// 放公开头只为了一个理由：让 IL 侧共用 stengine 这一份实现。两处各写一遍 $ 转义，
// 迟早一个认 $(10000) 另一个不认 —— 这类漂移最难查。
// s[at] 必须是开引号；成功写 out/consumed（含两侧引号的字符数）与 lineDelta/colDelta，
// 失败写 err（未闭合、未知转义、码点越界…）。
bool ScanIecStringLiteral(const std::string& s, size_t at, bool wide,
                          std::string* out, std::string* err, size_t* consumed,
                          int* lineDelta = nullptr, int* colDelta = nullptr);
}  // namespace st

} // namespace ladderapp
