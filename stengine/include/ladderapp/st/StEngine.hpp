#pragma once
// stengine 模块：IEC 61131-3 ST 编译引擎（纯 C++，无 Qt）。
// 将 POU（PROGRAM / FUNCTION_BLOCK / FUNCTION）的 ST 源码编译为与梯形图一致的
// IR Op 序列。语言范围（2026-09-28 校订，逐条有测试锚点，见 test/stengine_test.cpp）：
//   - 类型：13 个整型 + TIME + REAL/LREAL + STRING[n]/CHAR + WSTRING[n]/WCHAR +
//     LWORD + DATE/TOD/DT + 第 3 版的 LTIME/LDATE/LTOD/LDT 与 LSTRING[n]
//     （L* 时间族与短版**同量纲**，差别是类型身份；LSTRING 的容量上限 65534）
//     + TYPE...END_TYPE：STRUCT / 枚举 / 别名 / **UNION**（成员共享一段存储，
//     访问按成员类型重解释该段位模式）；
//   - 泛型形参（ANY/ANY_NUM/ANY_INT/ANY_BIT）：只允许形参位置，调用点检查实参
//     类型；泛型体按整数形态生成，因此只支持这四个整数族约束；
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
//     {attribute ...} pragma；
//   - OOP（第 3 版，**静态分派**）：FUNCTION_BLOCK ABSTRACT / FINAL / EXTENDS、
//     METHOD（含 ABSTRACT / OVERRIDE / FINAL）、THIS、SUPER.M()、实例方法调用
//     inst.M(...)。方法编译成独立的 FUNCTION POU（展平名 "<类型>_<方法>"，体内
//     的裸成员访问改写成隐藏前缀 __self），调用点按接收者的**静态类型**沿
//     EXTENDS 链取最派生的实现 —— 语义是完备的而不是近似：FB 实例不是值、不可
//     赋值/传参，所以"运行期才知道接收者类型"的场景在现有类型系统里不存在。
//     真虚分派（把派生实例当基类用）架构上明确不做，报错文案点名。
//     INTERFACE/IMPLEMENTS 已落（M2：接口 = 方法签名集合，FB 的 IMPLEMENTS 在编译期
//     核对契约；纯编译期约束、运行期零表示）；仍缺 PROPERTY（源码内声明形态）；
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
// 不支持的语法一律报出行列与具体原因，不做静默降级；刻意未实现的（PERSISTENT、
// 安全类型族 SAFE*、PROPERTY、字符串递归函数 DEPTH）在报错文案里点名并给原因 ——
// 见 StCodegen 的 StUnsupportedTypeNote（"标准里有、本实现没有"vs"拼错了"）。
// 调用模型：FUNCTION_BLOCK/FUNCTION 不单独执行，由 common/StLink 的
// ExpandStCalls 在加载期按实例前缀内联展开进执行段。
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/common/ProjectDoc.hpp"   // VarDecl：StMemberCompileInput.vars 成组用

namespace ladderapp {

// POU 类型：PROGRAM（独立执行段）/ FUNCTION_BLOCK（实例状态，可被梯形图调用）/
// FUNCTION（无状态，函数名即返回值变量，可被梯形图调用）/
// INTERFACE（OOP M2：**只有方法签名、没有实例也没有体**。它不进执行段、不能实例化、
// 不能被调用；存在的唯一意义是给 FUNCTION_BLOCK 的 IMPLEMENTS 提供"契约清单"，
// 由 StCodegen::ValidateClass 在编译期核对。纯编译期约束，运行期零表示）
enum class StPouKind { Program, FunctionBlock, Function, Interface };
const char* PouKindName(StPouKind k);  // "PROGRAM"/"FUNCTION_BLOCK"/"FUNCTION"/"INTERFACE"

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
    // 第 3 版的 64 位时间族。本实现的 TIME/DATE/TOD/DT 本来就是 int64 承载
    //（不是标准的 32 位），所以 L* 版与短版共用同一量纲（LTIME≡TIME=毫秒、
    // LDT≡DT=epoch 毫秒、LDATE≡DATE=天、LTOD≡TOD=当日毫秒）。差别是**类型身份**：
    // 赋值/比较的同型检查与转换族名字要能区分它们，这也是"标准名可写"的前提。
    // 也就是说这里的 L 版不是"精度更高的另一套存储"，而是同一存储的标准别名。
    Ltime, Ldate, Ltod, Ldt,
    Real, Lreal,
    String, Char,
    Wstring, Wchar,       // 宽字符族（IEC 的 WSTRING/WCHAR，按码点计数），见 isWide
    Lstring               // 第 3 版长字符串（容量上限 65534，与 STRING 同路承载）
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

// 同一张表的前缀名单（"T"、"TIME"、…）。编辑器高亮按它拼正则，不再抄第二份清单。
const std::vector<std::string>& StTimeLiteralPrefixes();

// ---- IEC 61131-3 的泛型类型层级（ANY_*，第 3 版 §3.3.1）----
//
// 泛型**不是类型**，是形参上的约束：它描述"这一位能收哪些具体类型"。
// 本实现把它落在接口层 —— 声明合法、调用点逐项检查实参类型是否满足约束 ——
// 而不做"按实参实例化的泛型体"（那需要为每组实参生成一份代码；本项目的
// FUNCTION/FB 在装载期由 StLink 内联展开，被调方体已经是按声明类型生成的 IR）。
//
// 于是边界必须写清楚，且由代码而不是文档来守：
//   · 泛型形参在**体内按整数形态**生成（IR 槽的默认形态），因此调用点的实参
//     必须是整型/位串族；实参是 REAL/LREAL/字符串/时间时在**调用点**拒绝，
//     而不是让一段按整数生成的代码去处理浮点槽（那会静默给出错值）。
//   · 泛型**只能出现在形参位置**（VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT / FUNCTION
//     的 VAR 形参域）；写进 VAR_TEMP/VAR_GLOBAL 这类真实存储位置要报错 ——
//     "任意类型"不是一个可分配存储的类型。
enum class StGenericClass : unsigned char {
    None = 0,
    Any,         // ANY：任意基本类型
    AnyNum,      // ANY_NUM：整型 + 实型
    AnyInt,      // ANY_INT：整型（SINT..ULINT）
    AnyReal,     // ANY_REAL：REAL/LREAL
    AnyBit,      // ANY_BIT：BOOL/BYTE/WORD/DWORD/LWORD
    AnyString,   // ANY_STRING：STRING/WSTRING/LSTRING/CHAR/WCHAR
    AnyDate,     // ANY_DATE：TIME/DATE/TOD/DT 与 L* 族
    AnyDerived,  // ANY_DERIVED：结构体/枚举/数组/FB 实例
};
// 名字（大小写不敏感）→ 泛型类；不是泛型名返回 None
StGenericClass StGenericOf(const std::string& name);
// 规范拼写（"ANY_NUM"…）；None 返回空串。报错文案与签名展示共用一处。
const char* StGenericName(StGenericClass g);
// 具体基本类型是否满足该泛型约束（None 恒 false）
bool StGenericAccepts(StGenericClass g, StBasicType t);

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
    // 泛型形参约束（ANY_*）：None = 具体类型。非 None 时 type 是泛型名的原文，
    // 调用点据此检查实参类型（见 StGenericAccepts）。
    // 注意泛型形参**不携带具体宽度**，所以调用点注入按整数形态走（见 StEngine.hpp
    // 的 StGenericClass 说明：体内按整数生成，浮点/字符串实参在调用点拒绝）。
    StGenericClass generic = StGenericClass::None;
    // 聚合形参类别：0=标量/枚举/FB 实例，1=命名结构体（type 为结构体名），
    // 2=定界数组（type 为元素类型名，维界在 dims）。VAR_INPUT/VAR_IN_OUT 支持
    // 结构体与数组（MC_* 的 AXIS_REF 与 LREAL 缓冲引脚依赖它）；VAR_OUTPUT 暂不支持。
    int agg = 0;
    // agg==2 时的声明维界 [lo..hi]（行主序，与数组平面名 "[i][j]" 同序）
    std::vector<std::pair<long long, long long>> dims;
};

// ---------------------------------------------------------------------------
// OOP（IEC 61131-3 第 3 版 METHOD/EXTENDS/...）：见 docs/OOP实施计划.md
// ---------------------------------------------------------------------------
// 本实现的 OOP 是**静态分派**（按接收者的静态类型解算），没有运行期对象/虚表：
//   · METHOD 编译成一个普通 FUNCTION POU，展平名 "<类型>_<方法>"，方法体里的裸
//     成员访问在编译期改写成 "<自我前缀>_<成员>"（见 StPouSignature::selfVar）；
//   · EXTENDS 靠**声明继承**表达：派生 FB 编译时把基类声明的成员（含初值）并进
//     自己的声明段 —— 实例状态是扁平槽 "<实例>_<成员>"，槽的创建与初始化由声明
//     段产生，继承只能这么落地；
//   · 调用点按接收者的静态 FB 类型沿 EXTENDS 链找**最派生**的实现，发射成与其
//     它跨 POU 调用完全同形的 OP_ST_CALL，装载期由 common/StLink 内联展开。

// FB 的一个状态成员。字段与 stengine 内部的 StVarDecl 的数据部分一一对应：
// EXTENDS 的继承需要在**公共头**里搬运基类的声明（含初值/形状/定位），派生 FB
// 才能在自己的声明段里重建它们。
struct StFbMember {
    std::string name;
    std::string type;                                     // 元素/标量类型名
    std::vector<std::pair<long long, long long>> dims;    // 数组维度（空=标量）
    long long strLen = 0;                                 // STRING[n] 容量（0=默认）
    bool isPointer = false;
    bool isReference = false;
    int ptrDepth = 1;
    // 声明段别（与 stengine 内部的 StVarDecl::Dir 同序）：
    // 0=VAR（实例内部）/1=VAR_INPUT/2=VAR_OUTPUT/3=VAR_IN_OUT/4=VAR_TEMP/
    // 5=VAR_GLOBAL/6=VAR_EXTERNAL/7=VAR_STAT。成员表里只出现 0..3 与 7
    // （VAR_TEMP 是每次调用的工作区，GLOBAL/EXTERNAL 是共享作用域，都不构成继承的实例状态）。
    int dir = 0;
    bool hasSub = false;
    long long subLo = 0, subHi = 0;
    std::string addr;                  // AT 直接变量（空=未定位）
    bool incompleteAddr = false;
    bool retain = false;
    bool persistent = false;
    bool constant = false;
    int edge = 0;                      // VAR_INPUT 的 R_EDGE(1)/F_EDGE(2)
    bool hasInit = false;
    IrValue init;
    bool initBitString = false;
    std::string enumInit;
    std::vector<IrValue> arrayInit;
    std::vector<std::string> arrayInitEnums;
    int line = 0, col = 0;
};

// OOP 访问修饰符（CODESYS / IEC 61131-3 Ed.3）：默认 Public 保持向后兼容。
enum class StAccess { Public = 0, Private, Protected, Internal };

// 一个 METHOD 的声明（FB 头里随 FB 一起被解析出来；供调用点做继承链解析）
struct StMethodInfo {
    std::string name;       // 方法原名（声明处大小写）
    std::string flatName;   // 展平名 "<类型>_<方法>"（catalog 里的键、StLink 的 name1）
    std::string retType;    // 返回类型名（空 = 无返回值）
    long long retStrLen = 0;
    // 形参表（按声明序，只含 VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT；不含隐式 EN/ENO）。
    // IMPLEMENTS 的契约核对靠它：接口方法与实现方法的"返回类型 + 形参逐项"必须一致。
    // （OVERRIDE 那条路走 catalog 里的编译签名，这里不参与，见 CheckOverrideSignature。）
    std::vector<StParamInfo> params;
    StAccess access = StAccess::Public;
    bool isAbstract = false;
    bool isOverride = false;
    bool isFinal = false;
};

// POU 属性（PROPERTY 子对象）元数据。成员编译阶段把模型里的属性注入其
// 宿主签名：外部 POU 与成员体里的 inst.P 据此解析为 <类型>_P_Get/_Set 调用。
struct StPropertyInfo {
    std::string name;       // 属性原名（声明处大小写）
    std::string type;       // 属性类型名
    bool hasGet = false;    // 存在 Get 访问器
    bool hasSet = false;    // 存在 Set 访问器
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
    // ---- OOP 元数据（非 OOP 的 POU 全部留空/false，行为与历史完全一致）----
    // FB 的基类名（FUNCTION_BLOCK ... EXTENDS X）。调用点沿它向上找方法的实现，
    // 也用它做"抽象方法是否都实现了"的静态校验。
    std::string extendsName;
    bool isAbstract = false;   // FUNCTION_BLOCK ABSTRACT：不能实例化
    bool isFinal = false;      // FUNCTION_BLOCK FINAL：不能被 EXTENDS
    // ---- OOP M2：INTERFACE / IMPLEMENTS（纯编译期约束）----
    // FB 声明的接口清单（FUNCTION_BLOCK … IMPLEMENTS I1, I2，声明序）。编译期由
    // ValidateClass 核对"接口存在、且本类沿继承链把接口的每个方法都实现掉（签名一致）"。
    // INTERFACE 自身的签名里放它自己的方法（methods），extendsName 是父接口。
    std::vector<std::string> implementsNames;
    // FB 的全部**状态**成员（含沿 EXTENDS 链继承来的，基类在前），供：
    //   · 派生 FB 编译时重建基类的声明（槽的创建与初值）；
    //   · 方法体内 "__self.成员"（含私有成员）的类型解析。
    // VAR_TEMP 不进这里 —— 它是每次调用的工作区，不构成继承的实例状态。
    std::vector<StFbMember> members;
    // 本类**自己声明**的方法（不含继承的）。调用点从静态类型所在类起沿链向上，
    // 第一个声明了该方法名的类就是最派生的实现（OVERRIDE 的兑现点）。
    std::vector<StMethodInfo> methods;
    // 方法签名专用：非空 = 本签名是一个 METHOD，值是它所属的 FB 类型名；
    // baseName 是方法原名（展示与诊断用）。
    std::string ownerFb;
    std::string baseName;
    // 方法/FB 体里的实例自我前缀（"__self"）。装载期展开时按它折回真正的实例前缀
    // （__self_x → <实例>_x、单独的 __self → <实例>），见 common/StLink 与
    // docs/OOP实施计划.md 3.4。
    std::string selfVar;
    // POU 子对象：本 POU 声明的属性（含沿 EXTENDS 链解析，见 FindFbProperty）。
    std::vector<StPropertyInfo> properties;
};
using StPouCatalog = std::vector<StPouSignature>;

// ---- 数据类型表（TYPE...END_TYPE 解析产物，供编译期类型解析）----
struct StStructMember {
    std::string name;
    std::string type;                                     // 元素类型名
    std::vector<std::pair<long long, long long>> dims;    // 数组维度（空=标量）
    long long strLen = 0;   // 成员为 STRING[n] 时的容量（0=默认；ARRAY 时指元素）
    // 成员声明上的 pragma 原文（"{attribute 'symbol' := 'read'}" 里的
    // "attribute 'symbol' := 'read'"）。CODESYS 允许在 STRUCT 成员上单独设
    // 符号访问权；展开成叶子时下传，符号页与 OPC UA 节点按它覆盖根声明。
    std::string attrs;
    // 成员声明上的注释（行尾 `a : INT; (* 说明 *)` 优先，其次成员前独立成行的
    // 注释）。CODESYS 的"扩展 OPC UA 信息 / 包含属性"会把成员注释带到类型节点上，
    // 叶子因此要能答"这个成员自己的说明"；空 = 没有，展开时回退外层/根注释。
    std::string comment;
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
    // 联合体名 -> 成员（有序）。成员与结构体共用 StStructMember 的表示，
    // 但语义不同：它们**共享同一段存储**，差别只在"按哪个类型解释这段位模式"。
    // 因此 UNION 变量只占一个槽（宽度 = 最宽成员），成员访问不产生子槽，
    // 由 codegen 插位模式转换（见 StCodegen::ResolveAccess 的 UNION 分支）。
    std::map<std::string, std::vector<StStructMember>> unions;
    // 枚举名 -> (值名, 数值)（有序）
    std::map<std::string, std::vector<std::pair<std::string, long long>>> enums;
    // {attribute 'qualified_only'} 枚举：禁止裸值名，必须使用 Type#Value
    std::set<std::string> qualifiedEnums;
    // {attribute 'strict'} 枚举：禁止与普通整数/其他枚举隐式混用及算术/位运算
    std::set<std::string> strictEnums;
    // 别名 -> 目标类型（可为基本类型、另一命名类型，或数组/定长字符串）
    std::map<std::string, StTypeAlias> aliases;

    bool HasType(const std::string& name) const {
        return structs.count(name) || unions.count(name) || enums.count(name) ||
               aliases.count(name);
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

// 一个 METHOD 的独立编译产物。方法是**独立的 FUNCTION POU**（展平名
// "<类型>_<方法>"），只是体内多了一个隐藏的实例前缀 __self；宿主把每条都按普通
// FUNCTION 登记进 catalog 与链接目录（StLinkedPou.selfVar 带上自我前缀）。
struct StMethodResult {
    StPouSignature sig;                  // 展平名签名（含 ownerFb/baseName/selfVar）
    bool ok = false;
    bool declarationOnly = false;
    std::vector<IrOp> ops;
    std::vector<int> opLines;
    std::vector<std::string> declaredVars;
    std::vector<std::string> sharedVars; // VAR_GLOBAL/VAR_EXTERNAL：展开时不加前缀
    std::string selfVar;                 // "__self"
    std::vector<StError> errors;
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
    // VAR PERSISTENT 段的变量名（IEC 61131-3 第 3 版）。与 retains 分开报，因为
    // 两者的落盘介质与清除时机不同：RETAIN 在冷复位时归初值，PERSISTENT 连冷复位
    // 都保留，只有显式的"删除保持数据"才清（见 RuntimeEngine::Reset / ClearPersistent）。
    std::vector<std::string> persistents;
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
    // ---- OOP ----
    // 本 POU 的实例自我前缀（"__self"）。FB 与其 METHOD 都非空：FB 体里调用自己的
    // 方法时 name2 写的就是它，装载期折成真正的实例前缀。宿主填 StLinkedPou::selfVar。
    std::string selfVar;
    // 本 POU 声明的 FB 元数据（仅 FUNCTION_BLOCK 有意义；SignatureOf 带进 catalog）
    std::string extendsName;
    bool isAbstract = false;
    bool isFinal = false;
    std::vector<StFbMember> fbMembers;
    std::vector<StMethodInfo> methodDecls;
    // ---- OOP M2：INTERFACE / IMPLEMENTS ----
    // FUNCTION_BLOCK 声明的接口清单（IMPLEMENTS 后面的名字，声明序）。宿主把它带进
    // catalog，编辑器据此展示"本 FB 实现了哪些接口"。INTERFACE 自己的方法表就是
    // methodDecls（它的方法没有体，只有签名）。
    std::vector<std::string> implementsNames;
    // 本 FB 声明的方法的独立编译产物（按声明序）。宿主把每条的 sig 推进 catalog、
    // 体推进链接目录，方法才能被装载期展开。
    std::vector<StMethodResult> methods;
    // 能编过但不该被静默放过的提醒（不与 errors 混：能跑的工程不能被判成失败）。
    // 目前只有 OOP 的"方法局部名遮住了同名成员"。
    std::vector<StError> warnings;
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

    // ---- POU 子对象（模型成员：动作/方法/属性/转移）的 ST 编译 ----
    // 与源码内 METHOD 完全同构：把成员体包成 FUNCTION（展平名、形参来自 vars、
    // 返回槽名=baseName），OopContext 指向宿主（selfClass=ownerType、
    // selfMembers=宿主全部变量），产物即 StMethodResult。宿主是 PROGRAM 时
    // 也走这条路（调用方按 programOwner 在链接目录里标记空实例前缀）。
    struct StMemberCompileInput {
        std::string flatName;      // 合成 POU 名（<宿主>_<成员>[_Get/_Set]）
        std::string ownerType;     // 宿主 POU 名
        std::string baseName;      // 成员原名（体内返回值变量名）
        std::string retType;       // 返回类型（""=无返回值）
        bool programOwner = false; // PROGRAM 宿主（空实例前缀）
        std::string bodyText;      // 成员体（ST 语句，无头无声明段）
        std::vector<VarDecl> vars; // 形参（方法）/ Set 的 Value
        // 方法重写校验（仅方法有意义；动作/转移/属性访问器留 false）
        bool isMethod = false;
        bool isOverride = false;
        bool isFinal = false;
        bool isAbstract = false;
    };
    static StMethodResult CompileMember(const StMemberCompileInput& in,
                                        const StTypeTable* types = nullptr,
                                        const StPouCatalog* catalog = nullptr,
                                        const std::vector<std::string>* tasks = nullptr);
    // 成员接口桩：成员体编译**前**登记进 catalog，让宿主/其它 POU 体对成员的调用
    // 在编译期就可解析（真实签名编译完后按名覆盖此桩）。
    static StPouSignature MemberStubSignature(const SyntheticPou& sp);
};

// ---------------------------------------------------------------------------
// 位宽补注（宿主装载期的一次后处理）
// ---------------------------------------------------------------------------
// 为什么要它：SHL/SHR/ROL/ROR/按位 NOT 的语义是"在**操作数声明位宽**内回绕"
// （IEC 61131-3：结果类型 = 操作数类型）。ST 侧 StCodegen 编译期就知道类型，直接
// 把位宽塞进 Op 的 literal；但梯形图元件与 FBD 图元只存变量名，编译期拿不到声明
// 类型，只能留给宿主 —— 宿主有工程的声明表。于是这两条语言的产物在装载期过一遍这个
// 函数，按**目标槽名**（NOT 看 name2，其余看 name1）查声明类型，把位宽补进 literal。
//
// 幂等：已经带了合法位宽的 Op 不覆盖（ST 侧自己算出来的更权威）。解析不到声明类型
// 就保持原样，解释器按 64 位存储宽度兜底 —— 与"没有位宽信息"的历史行为一致，
// 不会把窄类型算错成更宽。
//
// typeBits：变量名 -> 声明位宽。宿主从工程声明表（ProjectDoc::globals / pous[*].vars
// / 解析后的 ST VAR 段）建，直接寻址单元（%MW0 一类）也一并登记。
std::size_t StAnnotateOpBits(std::vector<ladderapp::IrOp>& ops,
                             const std::map<std::string, int>& typeBits);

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
