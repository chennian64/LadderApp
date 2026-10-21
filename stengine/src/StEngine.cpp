#include "ladderapp/st/StEngine.hpp"

#include <map>
#include <set>
#include <utility>
#include <vector>

#include "StCodegen.hpp"
#include "StLexer.hpp"
#include "StParser.hpp"
#include "ladderapp/common/StDecl.hpp"

namespace ladderapp {

const char* PouKindName(StPouKind k) {
    switch (k) {
    case StPouKind::Program:       return "PROGRAM";
    case StPouKind::FunctionBlock: return "FUNCTION_BLOCK";
    case StPouKind::Function:      return "FUNCTION";
    case StPouKind::Interface:     return "INTERFACE";
    }
    return "?";
}

namespace {

bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}

bool IsPouStartKw(const std::string& text) {
    return IEquals(text, "PROGRAM") || IEquals(text, "FUNCTION_BLOCK") ||
           IEquals(text, "FUNCTION") || IEquals(text, "INTERFACE");
}

// END_* 结束关键字不能作为 POU 名（"FUNCTION_BLOCK\nEND_FUNCTION_BLOCK"
// 这类未写完的源码应报告缺名，而不是把 END 关键字当名字切出假 POU）
bool IsPouEndKw(const std::string& text) {
    return IEquals(text, "END_PROGRAM") || IEquals(text, "END_FUNCTION_BLOCK") ||
           IEquals(text, "END_FUNCTION") || IEquals(text, "END_INTERFACE");
}

}  // namespace

// ---- 基本数据类型表（单一事实源；见 StEngine.hpp 的说明）----
const std::vector<StBasicTypeInfo>& StBasicTypes() {
    static const std::vector<StBasicTypeInfo> kTypes = {
        {"BOOL", StBasicType::Bool, 1, false, false},
        {"BYTE", StBasicType::Byte, 8, true, false},
        {"WORD", StBasicType::Word, 16, true, false},
        {"DWORD", StBasicType::Dword, 32, true, false},
        {"LWORD", StBasicType::Lword, 64, true, false},
        {"SINT", StBasicType::Sint, 8, false, false},
        {"USINT", StBasicType::Usint, 8, true, false},
        {"INT", StBasicType::Int, 16, false, false},
        {"UINT", StBasicType::Uint, 16, true, false},
        {"DINT", StBasicType::Dint, 32, false, false},
        {"UDINT", StBasicType::Udint, 32, true, false},
        {"LINT", StBasicType::Lint, 64, false, false},
        {"ULINT", StBasicType::Ulint, 64, true, false},
        // TIME 运行期按存储宽度承载（无字面量/单位绑定，见审计 §7-C7）
        {"TIME", StBasicType::Time, 64, false, false},
        // 日期时间家族：DATE=天、TOD=当日毫秒、DT=epoch 毫秒，字面量在词法层
        // 就折成整数（见 StLexer 的类型化字面量）。TOD/TIME_OF_DAY 与
        // DT/DATE_AND_TIME 各是同一类型的两个拼法（对齐 matiec 的
        // tod_type_name_c / dt_type_name_c），因此同 id 两行；StFindBasic 取
        // 先出现的短名作规范名（与 standard_function_names.c 的 TOD_TO_*/DT_TO_* 一致）。
        {"DATE", StBasicType::Date, 64, false, false},
        {"TOD", StBasicType::Tod, 64, false, false},
        {"TIME_OF_DAY", StBasicType::Tod, 64, false, false},
        {"DT", StBasicType::Dt, 64, false, false},
        {"DATE_AND_TIME", StBasicType::Dt, 64, false, false},
        // 第 3 版 64 位时间族（见 StBasicType 的注释：与短版同量纲，差别是类型身份）
        {"LTIME", StBasicType::Ltime, 64, false, false},
        {"LDATE", StBasicType::Ldate, 64, false, false},
        {"LTOD", StBasicType::Ltod, 64, false, false},
        {"LDT", StBasicType::Ldt, 64, false, false},
        {"REAL", StBasicType::Real, 32, false, true, false},
        {"LREAL", StBasicType::Lreal, 64, false, true, false},
        // bits 对字符串而言是**默认容量**（字符数）；STRING[n]/WSTRING[n]/LSTRING[n]
        // 可覆盖。WSTRING/WCHAR 的容量与 LEN/LEFT/… 位置按码点计（isWide），
        // 窄串（STRING/CHAR/LSTRING）按字节计。
        {"STRING", StBasicType::String, 80, false, false, true, false},
        {"CHAR", StBasicType::Char, 1, false, false, true, false},
        {"WSTRING", StBasicType::Wstring, 80, false, false, true, true},
        {"WCHAR", StBasicType::Wchar, 1, false, false, true, true},
        // LSTRING 与 STRING 同路承载（运行期就是 std::string，容量在 Op 的 aux 里，
        // 那个域有 52 位、远够 LSTRING 的 65534）。它与 STRING 的区别只有两处：
        // 容量上限，以及作为独立类型身份参与转换族与同型检查。
        {"LSTRING", StBasicType::Lstring, 80, false, false, true, false},
    };
    return kTypes;
}

StBasicType StClassifyBasic(const std::string& name) {
    for (const auto& t : StBasicTypes())
        if (IEquals(name, t.name)) return t.id;
    return StBasicType::Unknown;
}

const StBasicTypeInfo* StFindBasic(StBasicType t) {
    if (t == StBasicType::Unknown) return nullptr;
    for (const auto& info : StBasicTypes())
        if (info.id == t) return &info;
    return nullptr;
}

bool StIsBasicType(const std::string& name) {
    return StClassifyBasic(name) != StBasicType::Unknown;
}

bool StIsTimeFamily(StBasicType t) {
    // L* 版一并算时间家族：它们的量纲与短版相同，比较/算术/位访问的判据也相同
    //（否则 `t2 := t2 + LTIME#1s` 会因为右操作数"不是时间"被拒）。
    return t == StBasicType::Time || t == StBasicType::Date ||
           t == StBasicType::Tod || t == StBasicType::Dt ||
           t == StBasicType::Ltime || t == StBasicType::Ldate ||
           t == StBasicType::Ltod || t == StBasicType::Ldt;
}

bool StIsIntegerBasic(StBasicType t) {
    switch (t) {
    case StBasicType::Sint:  case StBasicType::Usint: case StBasicType::Int:
    case StBasicType::Uint:  case StBasicType::Dint:  case StBasicType::Udint:
    case StBasicType::Lint:  case StBasicType::Ulint: return true;
    default: return false;
    }
}

// 前缀表对齐 matiec 的词法：T#/TIME# 是 TIME，D#/DATE# 是 DATE，
// TOD#/TIME_OF_DAY# 是 TOD，DT#/DATE_AND_TIME# 是 DT（iec_flex.ll 的
// time_type_name/date_type_name/tod_type_name/dt_type_name 及其缩写形式）。
// 第 3 版的 LTIME#/LDATE#/LTOD#/LDT# 给出各自的 L* 类型身份（不再归一成短版）：
// 归一成短版会让 `t : LTIME; t := LTIME#5s;` 在赋值的同型检查处两头对不上。
namespace {
struct TimePrefixEnt { const char* text; StBasicType id; };
const TimePrefixEnt kTimePrefixes[] = {
    {"T", StBasicType::Time},  {"TIME", StBasicType::Time},
    {"D", StBasicType::Date},  {"DATE", StBasicType::Date},
    {"TOD", StBasicType::Tod}, {"TIME_OF_DAY", StBasicType::Tod},
    {"DT", StBasicType::Dt},   {"DATE_AND_TIME", StBasicType::Dt},
    {"LTIME", StBasicType::Ltime},
    {"LDATE", StBasicType::Ldate},
    {"LTOD", StBasicType::Ltod},
    {"LDT", StBasicType::Ldt},
};
}  // namespace

StBasicType StTimeLiteralType(const std::string& typePrefix) {
    for (const TimePrefixEnt& e : kTimePrefixes)
        if (IEquals(typePrefix, e.text)) return e.id;
    return StBasicType::Unknown;
}

const std::vector<std::string>& StTimeLiteralPrefixes() {
    // 编辑器高亮按这张表拼正则。清单只有这一份：抄第二份的话，词法认 LTIME#
    // 而高亮不认（或反过来）谁都不会报错，只有用户看得出。
    static const std::vector<std::string> kNames = [] {
        std::vector<std::string> v;
        for (const TimePrefixEnt& e : kTimePrefixes) v.push_back(e.text);
        return v;
    }();
    return kNames;
}

// ---- 泛型类型层级（ANY_*）：见 StEngine.hpp 的说明 ----
StGenericClass StGenericOf(const std::string& name) {
    struct Ent { const char* text; StGenericClass g; };
    static const Ent kEnts[] = {
        {"ANY", StGenericClass::Any},
        {"ANY_NUM", StGenericClass::AnyNum},
        {"ANY_INT", StGenericClass::AnyInt},
        {"ANY_REAL", StGenericClass::AnyReal},
        {"ANY_BIT", StGenericClass::AnyBit},
        {"ANY_STRING", StGenericClass::AnyString},
        {"ANY_CHAR", StGenericClass::AnyString},   // IEC 把 CHAR 归在字符串族
        {"ANY_DATE", StGenericClass::AnyDate},
        {"ANY_DERIVED", StGenericClass::AnyDerived},
        // 第 3 版的另外两个：本实现没有安全类型族（精确拒绝），元素类泛型
        // （ANY_ELEMENTARY）在语义上等于 ANY —— 收下它而不是报未知，是因为
        // 它在标准里确实存在、且与 ANY 同义，拒掉只会让用户以为拼错了。
        {"ANY_ELEMENTARY", StGenericClass::Any},
        {"ANY_MAGNITUDE", StGenericClass::AnyNum},
        {"ANY_DURATION", StGenericClass::AnyDate},
    };
    for (const Ent& e : kEnts)
        if (IEquals(name, e.text)) return e.g;
    return StGenericClass::None;
}

const char* StGenericName(StGenericClass g) {
    switch (g) {
        case StGenericClass::Any:        return "ANY";
        case StGenericClass::AnyNum:     return "ANY_NUM";
        case StGenericClass::AnyInt:     return "ANY_INT";
        case StGenericClass::AnyReal:    return "ANY_REAL";
        case StGenericClass::AnyBit:     return "ANY_BIT";
        case StGenericClass::AnyString:  return "ANY_STRING";
        case StGenericClass::AnyDate:    return "ANY_DATE";
        case StGenericClass::AnyDerived: return "ANY_DERIVED";
        case StGenericClass::None:       return "";
    }
    return "";
}

bool StGenericAccepts(StGenericClass g, StBasicType t) {
    if (g == StGenericClass::None || t == StBasicType::Unknown) return false;
    const StBasicTypeInfo* i = StFindBasic(t);
    const bool isReal = i != nullptr && i->isReal;
    const bool isStr = i != nullptr && i->isString;
    const bool isBit = t == StBasicType::Bool || t == StBasicType::Byte ||
                       t == StBasicType::Word || t == StBasicType::Dword ||
                       t == StBasicType::Lword;
    const bool isInt = StIsIntegerBasic(t);
    const bool isTime = StIsTimeFamily(t);
    switch (g) {
        // ANY 收全部基本类型。结构体/数组/FB 实例不在基本类型表里，自然进不来
        //（ANY_DERIVED 那条也因此在当前实现下没有可接受的实参）。
        case StGenericClass::Any:       return true;
        case StGenericClass::AnyNum:    return isInt || isReal;
        case StGenericClass::AnyInt:    return isInt;
        case StGenericClass::AnyReal:   return isReal;
        case StGenericClass::AnyBit:    return isBit;
        case StGenericClass::AnyString: return isStr;
        case StGenericClass::AnyDate:   return isTime;
        case StGenericClass::AnyDerived: return false;   // 见上：本实现没有可落入者
        case StGenericClass::None:      return false;
    }
    return false;
}

// ---- EN/ENO 的 AST 注入 ----
// 只做三件事，全部复用已经测过的路径，不新开通道：
//   1) 接口补两个声明：EN（VAR_INPUT, BOOL）、ENO（VAR_OUTPUT, BOOL）。补在 decls
//      最前面，于是 inputs[0]=EN、outputs[0]=ENO，调用点的 `EN := e` / `ENO => v`
//      走的就是现成的形参绑定，不需要任何特判。
//   2) 体首补 `ENO := EN;`（标准：实现没写 ENO 时它跟随 EN；实现里再写
//      `ENO := FALSE` 表示"这次调用失败"，会覆盖这一条）。
//   3) 原语句整体包进 `IF EN THEN ... END_IF` —— EN=FALSE 时体不执行，输出保持
//      上一次的值（IEC 明确要求的语义）。用现成的 IF 代码生成而不是自己拼跳转，
//      因为 IF 的结构扫描（ELSE/END_IF 回扫）已经在成环用例里验过。
namespace {

st::StExprPtr VarExpr(const std::string& name, const st::StPos& pos) {
    auto e = std::make_unique<st::StExpr>();
    e->kind = st::StExprKind::Var;
    e->name = name;
    e->pos = pos;
    return e;
}

bool Declared(const st::StProgram& prog, const char* name) {
    for (const auto& d : prog.decls)
        if (IEquals(d.name, name)) return true;   // 标识符不区分大小写
    return false;
}

} // namespace

void InjectEnEno(st::StProgram& prog) {
    const bool hasEn = Declared(prog, "EN");
    const bool hasEno = Declared(prog, "ENO");
    std::vector<st::StVarDecl> implicitDecls;
    if (!hasEn) {
        st::StVarDecl en;
        en.name = "EN";
        en.type = "BOOL";
        en.dir = st::StVarDecl::Dir::In;
        en.pos = prog.namePos;
        implicitDecls.push_back(std::move(en));
    }
    if (!hasEno) {
        st::StVarDecl eno;
        eno.name = "ENO";
        eno.type = "BOOL";
        eno.dir = st::StVarDecl::Dir::Out;
        eno.pos = prog.namePos;
        implicitDecls.push_back(std::move(eno));
    }
    if (!implicitDecls.empty())
        prog.decls.insert(prog.decls.begin(), implicitDecls.begin(), implicitDecls.end());

    // 体首：ENO := EN;
    auto head = std::make_unique<st::StStmt>();
    head->kind = st::StStmt::Kind::Assign;
    head->pos = prog.namePos;
    head->target = VarExpr("ENO", prog.namePos);
    head->value = VarExpr("EN", prog.namePos);

    // 包体：IF EN THEN <原语句> END_IF
    auto guard = std::make_unique<st::StStmt>();
    guard->kind = st::StStmt::Kind::If;
    guard->pos = prog.namePos;
    st::StIfBranch br;
    br.cond = VarExpr("EN", prog.namePos);
    br.body = std::move(prog.body);
    guard->ifBranches.push_back(std::move(br));

    prog.body.clear();
    prog.body.push_back(std::move(head));
    prog.body.push_back(std::move(guard));
}

// 定义在下面（Compile 里编方法时也要用同一份判据：签名必须与宿主累加 catalog
// 时完全一致，否则"方法能不能被调用"在两处会给出不同结论）
static StPouSignature SignatureOf(const StCompileResult& r, const std::string& name);

// 方法的**占位签名**：只从声明段推出"能不能被调用、实参怎么对位"，不产码。
// 为什么需要它：方法体里可以出现对本方法的调用（递归）或对**本轮还没编成功**的
// 兄弟方法的调用（互递归），那时 catalog 里没有它的签名，调用点就无从对位。
// 先按声明登记一份占位签名，编成功后由真实签名覆盖 —— 两者都从同一份声明段推出，
// 形参名/类型/个数必然一致；递归/互递归在装载期由 StLink 的环检测拦下（本运行时
// 按内联展开执行、没有调用栈，既有限制，报错文案会点名）。
static StPouSignature MethodStubSignature(const std::string& owner,
                                          const st::StMethodDecl& md,
                                          const StTypeTable* types) {
    StPouSignature s;
    s.name = st::MethodFlatName(owner, md.name);
    s.kind = StPouKind::Function;
    s.ownerFb = owner;
    s.baseName = md.name;
    s.selfVar = "__self";
    if (!IEquals(md.retType, "VOID")) {
        s.retVar = md.name;      // FUNCTION 口径：返回槽名就是方法原名
        s.retType = md.retType;
    }
    // EN/ENO 隐式接口（与 InjectEnEno 同口径：没有同名声明才注入，且在声明段最前）
    const auto declDir = [&md](const char* nm) -> int {
        for (const auto& d : md.decls)
            if (IEquals(d.name, nm)) return 1;
        return 0;
    };
    auto push = [&](std::vector<StParamInfo>* list, const st::StVarDecl& d) {
        StParamInfo p;
        p.name = d.name;
        p.type = d.type;
        p.generic = d.generic;
        p.hasSub = d.hasSub;
        p.subLo = d.subLo;
        p.subHi = d.subHi;
        if (!d.dims.empty()) {
            p.agg = 2;
            p.dims = d.dims;
        } else if (types != nullptr && types->structs.count(d.type)) {
            p.agg = 1;
        }
        // STRING[n] 容量：声明带的优先，否则用基本类型的默认容量（与 ParamInfoOf 同）
        long long cap = d.strLen;
        if (cap == 0 && StIsBasicType(d.type)) {
            const StBasicTypeInfo* bi = StFindBasic(StClassifyBasic(d.type));
            if (bi != nullptr && bi->isString) cap = bi->bits;
        }
        p.strCap = cap;
        if (list != nullptr) list->push_back(p);
        s.varDecls.push_back(std::move(p));
    };
    if (!declDir("EN")) {
        StParamInfo en;
        en.name = "EN";
        en.type = "BOOL";
        s.inputs.push_back(en);
        s.varDecls.push_back(std::move(en));
    }
    if (!declDir("ENO")) {
        StParamInfo eno;
        eno.name = "ENO";
        eno.type = "BOOL";
        s.outputs.push_back(eno);
        s.varDecls.push_back(std::move(eno));
    }
    for (const auto& d : md.decls) {
        if (d.dir == st::StVarDecl::Dir::Temp || d.dir == st::StVarDecl::Dir::Global ||
            d.dir == st::StVarDecl::Dir::External || d.dir == st::StVarDecl::Dir::Stat)
            continue;   // 局部量/共享名不是形参（与 Run 的 varDecls 判据一致）
        if (d.dir == st::StVarDecl::Dir::In) push(&s.inputs, d);
        else if (d.dir == st::StVarDecl::Dir::Out) push(&s.outputs, d);
        else if (d.dir == st::StVarDecl::Dir::InOut) push(&s.inOuts, d);
    }
    return s;
}

StCompileResult StEngine::Compile(const std::string& pouName,
                                  const std::string& source,
                                  const std::vector<std::string>& externalVars,
                                  const StTypeTable* types,
                                  const StPouCatalog* catalog,
                                  const std::vector<std::string>* tasks,
                                  const std::vector<std::pair<std::string,
                                                                std::string>>* externalDecls) {
    StCompileResult result;

    const auto wrap = [&pouName](const st::StDiag& d) {
        StError e;
        e.pou = pouName;
        e.line = d.line;
        e.col = d.col;
        e.message = d.msg;
        e.symbol = d.symbol;  // 前向引用重试按它判定，漏了就成了"永远编不过"
        return e;
    };

    // 词法分析（词法级不支持的语法以诊断记录）
    st::StLexer lexer(source);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    if (!diags.empty()) {
        for (const auto& d : diags) result.errors.push_back(wrap(d));
        return result;
    }

    // 语法分析 + 语义检查 + IR 生成
    try {
        st::StParser parser(std::move(tokens), types);
        st::StProgram prog = parser.ParseProgram();
        result.kind = prog.kind;
        result.declarationOnly = prog.codeGenDisabled;

        // catalog 里按名字找签名（大小写不敏感；与 codegen 的 FindCallee 同口径）
        const auto findSig = [catalog](const std::string& name) -> const StPouSignature* {
            if (catalog == nullptr) return nullptr;
            for (const auto& s : *catalog)
                if (IEquals(s.name, name.c_str())) return &s;
            return nullptr;
        };

        // ---- OOP M2：INTERFACE（只有方法签名，不产码、无实例状态）----
        // 父接口链在这里只做"存在性 + 类型正确"的核对：本接口的方法表就是**自己声明的
        // 那些**（契约清单在 IMPLEMENTS 核对时沿 extendsName 现走一遍，见 ValidateClass），
        // 不把父接口的方法并进来 —— 并进来会让同一份方法在多个接口里各有一条记录，
        // 出错时"契约来自哪个接口"就说不清了。
        if (prog.kind == StPouKind::Interface) {
            if (!prog.extendsName.empty()) {
                const StPouSignature* base = findSig(prog.extendsName);
                if (base == nullptr || base->kind != StPouKind::Interface)
                    throw st::StDiag{prog.extendsPos.line, prog.extendsPos.col,
                                     "EXTENDS 的父接口 '" + prog.extendsName +
                                         "' 不是已编译的 INTERFACE（父接口必须先编译成功；"
                                         "宿主按依赖序重试时会自动排顺序）",
                                     prog.extendsName};
            }
        }

        // ---- OOP：EXTENDS（声明继承）----
        // 实例状态是扁平槽 "<实例>_<成员>"，槽的**创建与初始化**都由声明段产生
        // （EmitInits 的 $st_init_<pou> 守卫也挂在声明的 POU 上），所以派生 FB 必须
        // 把基类链上的状态成员**重建**成自己的声明。VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL
        // 不在成员表里（前者是调用期工作区，后两者是共享作用域），自然不参与继承。
        size_t inheritedDecls = 0;
        if (prog.kind == StPouKind::FunctionBlock && !prog.extendsName.empty()) {
            const StPouSignature* base = findSig(prog.extendsName);
            if (base == nullptr || base->kind != StPouKind::FunctionBlock)
                throw st::StDiag{prog.extendsPos.line, prog.extendsPos.col,
                                 "EXTENDS 的基类 '" + prog.extendsName +
                                     "' 不是已编译的 FUNCTION_BLOCK（基类必须先编译成功；"
                                     "宿主按依赖序重试时会自动排顺序）",
                                 prog.extendsName};
            if (base->isFinal)
                throw st::StDiag{prog.extendsPos.line, prog.extendsPos.col,
                                 "不能 EXTENDS '" + base->name +
                                     "'：它标了 FINAL（禁止被继承）"};
            std::vector<st::StVarDecl> inherited;
            inherited.reserve(base->members.size());
            for (const StFbMember& m : base->members)
                inherited.push_back(st::FromFbMember(m));
            inheritedDecls = inherited.size();
            prog.decls.insert(prog.decls.begin(), inherited.begin(), inherited.end());
        }

        // EN/ENO 隐式接口（IEC 61131-3 表：function_declaration / function_block_declaration
        // 的 var1_declarations 里 EN/ENO 是隐式存在的；matiec 的 en_param_declaration
        // iec_bison.yy:3808 / eno_param_declaration:4093 同口径）。
        // PROGRAM 由任务驱动、没有调用点，所以不加；INTERFACE 没有体也没有调用点，同理。
        // 必须在拼进基类声明**之后**：基类已经声明过 EN/ENO 时不能再注入一份
        //（派生实例只有一组前缀槽，两份 EN 会撞"重复声明"）。
        if (prog.kind != StPouKind::Program && prog.kind != StPouKind::Interface)
            InjectEnEno(prog);

        // ---- OOP：METHOD ----
        // 每个方法编译成一个**独立的 FUNCTION POU**（展平名 "<类型>_<方法>"，体内多
        // 一个隐藏的实例前缀 __self）。方法之间可以互相调用（含前向引用），所以按与
        // CompileInDependencyOrder 同一套"重试到不动点"编译：一轮里编成功的方法签名
        // 进本地目录，只因为"被调方法还没编进来"而失败的留到下一轮。
        std::vector<StMethodResult> methodResults;
        std::vector<StMethodInfo> selfMethods;
        bool methodsOk = true;   // 任一方法编不过 -> 整条编译失败（错误已进 result.errors）
        // 方法编译与 FB 自己的编译共用一张目录：方法签名先攒进去，FB 体里的
        // THIS.M() / SUPER.M() 才能解析到自己的方法。**不写回调用方的 catalog**
        //（它是 const 的）：宿主从 result.methods 自行登记（见 StMethodResult）。
        StPouCatalog combined;
        if (catalog != nullptr) combined = *catalog;
        if (prog.kind == StPouKind::FunctionBlock && !prog.methods.empty()) {
            const size_t nm = prog.methods.size();
            methodResults.resize(nm);
            selfMethods = st::MethodInfosOf(prog.name, prog.methods);

            // 本类（含继承链）的有效成员表：方法体里的裸成员名 / THIS.x 靠它解析；
            // 也是"符号 -> 扁平槽 <__self>_<成员>"的登记来源。
            const std::vector<StFbMember> selfMembers = st::FbMembersOf(prog.decls);

            std::vector<st::StProgram> methodProgs(nm);
            for (size_t i = 0; i < nm; ++i) {
                st::StMethodDecl& md = prog.methods[i];
                StMethodResult& mr = methodResults[i];
                mr.sig.name = st::MethodFlatName(prog.name, md.name);
                mr.sig.kind = StPouKind::Function;
                mr.sig.ownerFb = prog.name;
                mr.sig.baseName = md.name;
                mr.sig.selfVar = "__self";
                mr.selfVar = "__self";
                if (md.isAbstract) continue;   // 抽象方法没有体，不产码也不进目录
                st::StProgram& mp = methodProgs[i];
                mp.kind = StPouKind::Function;
                // 体里的返回值变量名 = **方法原名**（FUNCTION 的"函数名即返回值变量"
                // 同一条约定：`M := ...`）。它的展平名（<类型>_<方法>）走签名里的
                // retVar/name，由 codegen 的 pouName 参数（mcg 的第一个实参）承载，
                // 两者不能混：混了方法体里就没有 `M` 这个变量了。
                mp.name = md.name;
                mp.namePos = md.pos;
                mp.returnType = md.retType;
                mp.returnStrLen = md.retStrLen;
                // decls 拷贝、body 移动：Run 的 ValidateClass 之后还要拿 md.decls
                // 比 OVERRIDE 的签名（那一步在 FB 自己的编译里做）
                mp.decls = md.decls;
                mp.body = std::move(md.body);
                // 方法与其它可调用 POU 同口径地拿到 EN/ENO 隐式接口：运行期故障
                // （子界越界/空引用/数组越界）才能沿 ENO 调用栈报到调用方。
                InjectEnEno(mp);
            }

            // 先按声明登记占位签名（见 MethodStubSignature）：方法体里的递归/互递归
            // 在**本轮**就能完成调用点对位，失败留给 StLink 的环检测（既有限制）。
            // 编成功后用真实签名原地覆盖（同一个下标），于是"宿主看到的签名"与
            // "被调体是按哪份声明生成的"始终是同一份。
            std::vector<size_t> catIdx(nm, static_cast<size_t>(-1));
            for (size_t i = 0; i < nm; ++i) {
                if (prog.methods[i].isAbstract) continue;
                catIdx[i] = combined.size();
                combined.push_back(MethodStubSignature(prog.name, prog.methods[i], types));
            }

            std::vector<char> done(nm, 0);
            std::vector<size_t> pending;
            for (size_t i = 0; i < nm; ++i) {
                if (prog.methods[i].isAbstract) done[i] = 1;
                else pending.push_back(i);
            }
            std::vector<StError> methodErrs;
            while (!pending.empty()) {
                std::vector<size_t> next;
                bool progressed = false;
                for (size_t i : pending) {
                    // 空目录传 nullptr（不是空 vector）：codegen 用"目录非空"区分
                    // "工程里还没有别的 POU"与"名字根本不存在"两种错误文案。
                    const StPouCatalog* catPtr = combined.empty() ? nullptr : &combined;
                    st::StCodegen mcg(methodResults[i].sig.name, StPouKind::Function,
                                      methodProgs[i].returnType, {}, types, catPtr,
                                      tasks, nullptr, [&] {
                                          st::StCodegen::OopContext c;
                                          c.selfClass = prog.name;
                                          c.selfBase = prog.extendsName;
                                          c.selfMembers = &selfMembers;
                                          c.selfMethods = &selfMethods;
                                          return c;
                                      }());
                    StCompileResult r;
                    r.kind = StPouKind::Function;
                    try {
                        st::StCodegen::RunResult mrr;
                        mcg.Run(methodProgs[i], r.ops, mrr);
                        r.opLines = std::move(mrr.opLines);
                        r.declaredVars = std::move(mrr.declaredVars);
                        r.sharedVars = std::move(mrr.sharedVars);
                        r.inputs = std::move(mrr.inputs);
                        r.outputs = std::move(mrr.outputs);
                        r.inOuts = std::move(mrr.inOuts);
                        r.inputDecls = std::move(mrr.inputDecls);
                        r.outputDecls = std::move(mrr.outputDecls);
                        r.inOutDecls = std::move(mrr.inOutDecls);
                        r.varDecls = std::move(mrr.varDecls);
                        r.retVar = std::move(mrr.retVar);
                        r.retType = mrr.retType;
                        r.selfVar = std::move(mrr.selfVar);
                        r.warnings = std::move(mrr.warnings);
                        r.ok = true;
                        // 签名名 = **展平名**（catalog 的键、StLink 的 name1）：
                        // methodProgs[i].name 是方法原名（体内返回值变量的名字），
                        // 两者不是一回事，混了 catalog 里就会出现一条叫 "M" 的签名。
                        // ownerFb/baseName 是方法专用字段，SignatureOf 不认识"方法"，
                        // 必须在它之后覆盖回去。
                        StPouSignature sig = SignatureOf(r, methodResults[i].sig.name);
                        sig.ownerFb = prog.name;
                        sig.baseName = prog.methods[i].name;
                        sig.selfVar = "__self";
                        combined[catIdx[i]] = sig;   // 原地替换占位签名
                        StMethodResult& mr = methodResults[i];
                        mr.sig = std::move(sig);
                        mr.ok = true;
                        mr.ops = std::move(r.ops);
                        mr.opLines = std::move(r.opLines);
                        mr.declaredVars = std::move(r.declaredVars);
                        mr.sharedVars = std::move(r.sharedVars);
                        for (const auto& e : r.warnings) result.warnings.push_back(e);
                        done[i] = 1;
                        progressed = true;
                    } catch (const st::StDiag& d) {
                        // 只因为"被调方法 / 实例类型还没编进来"而失败 -> 留到下一轮
                        bool defer = !d.symbol.empty();
                        if (defer) {
                            // 未解析的名字是**还没编成功的方法**（展平名）才推迟：
                            // 只比对 flat 名，别拿原名去碰运气（原名与展平名不同）。
                            bool hit = false;
                            for (size_t k : pending)
                                if (!done[k] &&
                                    IEquals(methodResults[k].sig.name, d.symbol.c_str()))
                                    hit = true;
                            defer = hit;
                        }
                        if (defer) {
                            next.push_back(i);
                            continue;
                        }
                        StError e = wrap(d);
                        e.message = "方法 '" + methodResults[i].sig.name + "'：" + e.message;
                        methodErrs.push_back(std::move(e));
                    }
                }
                if (!progressed) break;   // 不动点：剩下的互相牵着手（或真的编不过）
                pending = std::move(next);
            }
            for (size_t i : pending) {
                StError e;
                e.pou = pouName;
                e.line = prog.methods[i].pos.line;
                e.col = prog.methods[i].pos.col;
                e.message = "方法 '" + methodResults[i].sig.name +
                            "' 编不过（很可能与其它方法互相调用）：本运行时按内联展开"
                            "执行、没有调用栈，方法递归/互相递归不受支持";
                methodErrs.push_back(std::move(e));
            }
            for (const auto& e : methodErrs) result.errors.push_back(e);
            methodsOk = methodErrs.empty();
        }

        st::StCodegen::OopContext oop;
        // 只有 FB 才有实例自我前缀（PROGRAM/FUNCTION 不属于任何类，成员名就是普通变量）
        oop.selfClass = prog.kind == StPouKind::FunctionBlock ? prog.name : std::string();
        oop.selfBase = prog.extendsName;
        oop.inheritedDecls = inheritedDecls;
        const std::vector<StFbMember> selfMembers = st::FbMembersOf(prog.decls);
        oop.selfMembers = &selfMembers;
        oop.selfMethods = &selfMethods;
        // 空目录传 nullptr（不是空 vector）：codegen 用"目录非空"区分"工程里还没有
        // 别的 POU 可供调用"与"这个名字根本不存在"两种错误文案，传空 vector 会把
        // 前者变成后者（历史行为不能变）。
        st::StCodegen cg(pouName, prog.kind, prog.returnType, externalVars, types,
                         combined.empty() ? nullptr : &combined, tasks, externalDecls,
                         oop);
        st::StCodegen::RunResult rr;
        cg.Run(prog, result.ops, rr);
        result.opLines = std::move(rr.opLines);
        if (result.declarationOnly) {
            // {disable code generation}：上面的 Run 已经做完整语义检查（未声明名字
            // 照样报错）、抽出接口，但执行体不落地（matiec 里实现落在 C 侧）。
            // 留着 ops 等于把"只有声明"的 POU 变成空实现混过去，链接期就查不出了。
            result.ops.clear();
            result.opLines.clear();
        }
        result.declaredVars = std::move(rr.declaredVars);
        result.sharedVars = std::move(rr.sharedVars);
        result.inputs = std::move(rr.inputs);
        result.outputs = std::move(rr.outputs);
        result.inOuts = std::move(rr.inOuts);
        result.temps = std::move(rr.temps);
        result.retains = std::move(rr.retains);
        result.persistents = std::move(rr.persistents);
        result.constants = std::move(rr.constants);
        result.addrOf = std::move(rr.addrOf);
        result.incompleteLocs = std::move(rr.incompleteLocs);
        // 带类型接口 + 返回类型：宿主据此累加 catalog，调用侧才能校验实参类型
        // （此前只有名字列表，POU 互调的实参类型无处可查）
        result.inputDecls = std::move(rr.inputDecls);
        result.outputDecls = std::move(rr.outputDecls);
        result.inOutDecls = std::move(rr.inOutDecls);
        result.varDecls = std::move(rr.varDecls);
        result.inputAggPlans = std::move(rr.inputAggPlans);
        result.outputAggPlans = std::move(rr.outputAggPlans);
        result.retType = rr.retType;
        result.retVar = std::move(rr.retVar);
        // ---- OOP 元数据 ----
        result.selfVar = std::move(rr.selfVar);
        result.extendsName = std::move(rr.extendsName);
        result.isAbstract = rr.isAbstract;
        result.isFinal = rr.isFinal;
        result.fbMembers = std::move(rr.fbMembers);
        result.methodDecls = std::move(rr.methodDecls);
        // OOP M2：接口契约清单（IMPLEMENTS 后面的名字）。RunResult 不带它（codegen 只
        // 需要它做校验，不需要回传），这里从 AST 直接带出去供宿主/编辑器展示。
        result.implementsNames = prog.implementsNames;
        for (const auto& w : rr.warnings) result.warnings.push_back(w);
        result.methods = std::move(methodResults);
        // 方法的错误已经进了 result.errors：有一个编不过就整条失败（宿主按 ok 判定，
        // 不能出现"报了一堆错还 ok=true"）。
        result.ok = methodsOk;
    } catch (const st::StDiag& d) {
        result.ops.clear();          // 编译失败不产生 IR
        result.declaredVars.clear();
        result.inputs.clear();
        result.outputs.clear();
        result.inOuts.clear();
        result.temps.clear();
        result.retains.clear();
        result.constants.clear();
        result.addrOf.clear();
        result.retVar.clear();
        result.errors.push_back(wrap(d));
    }
    return result;
}

StMethodResult StEngine::CompileMember(const StMemberCompileInput& in,
                                       const StTypeTable* types,
                                       const StPouCatalog* catalog,
                                       const std::vector<std::string>* tasks) {
    StMethodResult mr;
    mr.sig.name = in.flatName;
    mr.sig.kind = StPouKind::Function;
    mr.sig.ownerFb = in.ownerType;
    mr.sig.baseName = in.baseName;
    mr.sig.selfVar = "__self";
    mr.selfVar = "__self";

    // 1) 组 FUNCTION 源：头用 baseName（体内返回槽=成员原名，同源码内 METHOD），
    //    形参/Value 由声明文本生成。无返回值的成员（动作/Set）走既有的 VOID 约定
    //    （解析器不接受无 ':' 的 FUNCTION；VOID 函数 retVar 空、表达式位调用被拒）。
    std::string src = "FUNCTION " + in.baseName +
                      " : " + (in.retType.empty() ? "VOID" : in.retType) + "\n";
    // GenerateStDeclText 会剥掉末尾换行，这里补一个，避免 END_VAR 与体首行粘连
    const std::string declText = GenerateStDeclText(in.vars);
    if (!declText.empty()) src += declText + "\n";
    src += in.bodyText;
    if (!in.bodyText.empty() && in.bodyText.back() != '\n') src += "\n";
    src += "END_FUNCTION\n";

    const auto wrapDiag = [&](const st::StDiag& d) {
        StError e;
        e.pou = in.flatName;
        e.line = d.line;
        e.col = d.col;
        e.message = "成员 '" + in.flatName + "'：" + d.msg;
        e.symbol = d.symbol;
        return e;
    };

    st::StLexer lexer(src);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    if (!diags.empty()) {
        for (const auto& d : diags) mr.errors.push_back(wrapDiag(d));
        return mr;
    }

    try {
        st::StParser parser(std::move(tokens), types);
        st::StProgram prog = parser.ParseProgram();
        // 与源码内 METHOD 同口径注入 EN/ENO（运行期故障沿 ENO 报调用方）
        InjectEnEno(prog);

        const auto findSig = [catalog](const std::string& name)
                                 -> const StPouSignature* {
            if (catalog == nullptr) return nullptr;
            for (const auto& s : *catalog)
                if (IEquals(s.name, name.c_str())) return &s;
            return nullptr;
        };

        // 宿主信息：成员表（selfMembers 解析 __self.成员）、宿主自己的方法、基类
        const StPouSignature* owner = findSig(in.ownerType);
        std::vector<StFbMember> selfMembers;
        std::vector<StMethodInfo> selfMethods;
        std::string extendsName;
        if (owner != nullptr) {
            selfMembers = owner->members;
            selfMethods = owner->methods;
            extendsName = owner->extendsName;
        }

        // 2) 重写校验（仅方法、宿主是 FB 时链上才有同名方法）
        if (in.isMethod && owner != nullptr &&
            owner->kind == StPouKind::FunctionBlock) {
            // 继承链（近 -> 远）
            std::vector<const StPouSignature*> chain;
            for (const StPouSignature* c =
                     extendsName.empty() ? nullptr : findSig(extendsName);
                 c != nullptr && c->kind == StPouKind::FunctionBlock &&
                 chain.size() < 32;) {
                chain.push_back(c);
                if (c->extendsName.empty()) break;
                c = findSig(c->extendsName);
            }
            const StMethodInfo* base = nullptr;
            const StPouSignature* baseOwner = nullptr;
            for (const StPouSignature* c : chain) {
                for (const auto& bm : c->methods)
                    if (IEquals(bm.name, in.baseName.c_str())) {
                        base = &bm;
                        baseOwner = c;
                        break;
                    }
                if (base != nullptr) break;
            }
            if (in.isOverride) {
                if (base == nullptr)
                    throw st::StDiag{prog.namePos.line, prog.namePos.col,
                        "方法 '" + in.baseName + "' 标了 OVERRIDE，但继承链上（'" +
                            extendsName + "' 往上的基类）没有同名方法"};
                if (base->isFinal)
                    throw st::StDiag{prog.namePos.line, prog.namePos.col,
                        "不能 OVERRIDE '" + baseOwner->name + "." + base->name +
                            "'：它是 FINAL"};
                // 签名比较：返回类型 + 形参（名:型，跳过隐式 EN/ENO）
                const StPouSignature* bs = findSig(base->flatName);
                const std::string bret =
                    bs != nullptr ? bs->retType : base->retType;
                if (!IEquals(bret, in.retType.c_str()))
                    throw st::StDiag{prog.namePos.line, prog.namePos.col,
                        "OVERRIDE '" + in.ownerType + "." + in.baseName +
                            "' 的返回类型必须与基类一致（基类是 '" +
                            (bret.empty() ? "无返回值" : bret) + "'，这里是 '" +
                            (in.retType.empty() ? "无返回值" : in.retType) +
                            "'）"};
                if (bs != nullptr) {
                    std::vector<std::string> bp, dp;
                    for (const auto& p : bs->varDecls)
                        if (!IEquals(p.name, "EN") && !IEquals(p.name, "ENO"))
                            bp.push_back(p.name + ":" + p.type);
                    for (const auto& d : in.vars) {
                        if (d.cls != "INPUT" && d.cls != "OUTPUT" &&
                            d.cls != "IN_OUT")
                            continue;
                        dp.push_back(d.name + ":" + d.type);
                    }
                    bool same = bp.size() == dp.size();
                    if (same)
                        for (size_t i = 0; i < bp.size(); ++i)
                            if (!IEquals(bp[i], dp[i].c_str())) {
                                same = false;
                                break;
                            }
                    if (!same)
                        throw st::StDiag{prog.namePos.line, prog.namePos.col,
                            "OVERRIDE '" + in.ownerType + "." + in.baseName +
                                "' 的形参列表必须与基类一致"};
                }
            } else if (base != nullptr) {
                throw st::StDiag{prog.namePos.line, prog.namePos.col,
                    "基类 '" + baseOwner->name + "' 已有同名方法 '" + base->name +
                        "'，重写必须显式写 OVERRIDE（IEC 语义：不写 OVERRIDE 就是"
                        "另一个新方法，会静默隐藏基类实现）"};
            }
        }

        // 3) 代码生成（与源码内 METHOD 同一条 codegen 路径）
        st::StCodegen::OopContext oop;
        oop.selfClass = in.ownerType;
        oop.selfBase = extendsName;
        oop.selfMembers = &selfMembers;
        oop.selfMethods = &selfMethods;
        const StPouCatalog* catPtr =
            catalog == nullptr || catalog->empty() ? nullptr : catalog;
        st::StCodegen cg(in.flatName, StPouKind::Function, prog.returnType, {},
                         types, catPtr, tasks, nullptr, oop);
        st::StCodegen::RunResult mrr;
        cg.Run(prog, mr.ops, mrr);

        StCompileResult r;
        r.kind = StPouKind::Function;
        r.ops = mr.ops;
        r.opLines = mrr.opLines;
        r.declaredVars = mrr.declaredVars;
        r.sharedVars = mrr.sharedVars;
        r.inputs = mrr.inputs;
        r.outputs = mrr.outputs;
        r.inOuts = mrr.inOuts;
        r.inputDecls = mrr.inputDecls;
        r.outputDecls = mrr.outputDecls;
        r.inOutDecls = mrr.inOutDecls;
        r.varDecls = mrr.varDecls;
        r.retVar = mrr.retVar;
        r.retType = mrr.retType;
        r.selfVar = mrr.selfVar;
        r.warnings = mrr.warnings;
        r.ok = true;

        mr.opLines = std::move(mrr.opLines);
        mr.declaredVars = std::move(mrr.declaredVars);
        mr.sharedVars = std::move(mrr.sharedVars);

        // 签名 = 展平名（catalog 键/StLink name1）；ownerFb/baseName 覆盖
        StPouSignature sig = SignatureOf(r, in.flatName);
        sig.ownerFb = in.ownerType;
        sig.baseName = in.baseName;
        sig.selfVar = "__self";
        mr.sig = std::move(sig);
        mr.ok = true;
    } catch (const st::StDiag& d) {
        mr.ops.clear();
        mr.declaredVars.clear();
        mr.errors.push_back(wrapDiag(d));
    }
    return mr;
}

// 变量区分类归一：VAR_INPUT -> INPUT（与 editor/runtime 侧同名辅助一致）。
static std::string VarClsOfStub(const std::string& cls) {
    std::string s;
    s.reserve(cls.size());
    for (char c : cls) s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const std::string kVar = "VAR";
    if (s.rfind(kVar, 0) == 0 && s.size() > kVar.size() && s[kVar.size()] == '_')
        s = s.substr(kVar.size() + 1);
    return s;
}

// 成员接口桩（成员体编译前登记）：SyntheticPou -> FUNCTION 签名。
// 返回槽约定：Get=属性名、方法/转移=成员名、Set/动作=无返回。
StPouSignature StEngine::MemberStubSignature(const SyntheticPou& sp) {
    StPouSignature sig;
    sig.name = sp.pou.name;
    sig.kind = StPouKind::Function;
    sig.ownerFb = sp.owner;
    sig.baseName = sp.member;
    sig.selfVar = "__self";
    sig.retType = sp.returnType.empty() ? "VOID" : sp.returnType;
    for (const auto& v : sp.pou.vars) {
        const std::string cls = VarClsOfStub(v.cls);
        StParamInfo p;
        p.name = v.name;
        p.type = v.type;
        if (cls == "INPUT") {
            sig.inputs.push_back(p);
            sig.varDecls.push_back(p);
        } else if (cls == "OUTPUT") {
            sig.outputs.push_back(p);
            sig.varDecls.push_back(p);
        } else if (cls == "IN_OUT") {
            sig.inOuts.push_back(p);
            sig.varDecls.push_back(p);
        }
    }
    if (sp.accessor == "Get" || sp.memberKind == PouMemberKind::Method ||
        sp.memberKind == PouMemberKind::Transition)
        sig.retVar = sp.member;
    return sig;
}

// 编译结果的接口部分 -> 调用签名（宿主累加进 StPouCatalog 用的同一份判据）
static StPouSignature SignatureOf(const StCompileResult& r, const std::string& name) {
    StPouSignature sig;
    sig.name = name;
    sig.kind = r.kind;
    sig.inputs = r.inputDecls;
    sig.outputs = r.outputDecls;
    sig.inOuts = r.inOutDecls;
    sig.varDecls = r.varDecls;
    sig.retVar = r.retVar;
    sig.retType = r.retType;
    // OOP 元数据：基类链、成员表、方法表都要跟着签名走 —— 调用点的继承链解算与
    // 派生类的声明继承全靠它们（见 StEngine.hpp 的 OOP 段）。ownerFb/baseName 是
    // 方法签名专用的，由方法编译的那条路自己填（SignatureOf 不认识"方法"）。
    sig.selfVar = r.selfVar;
    sig.extendsName = r.extendsName;
    sig.isAbstract = r.isAbstract;
    sig.isFinal = r.isFinal;
    sig.members = r.fbMembers;
    sig.methods = r.methodDecls;
    sig.implementsNames = r.implementsNames;
    return sig;
}

bool StEngine::CompileInDependencyOrder(const std::vector<StPouSource>& sources,
                                        const StTypeTable* types,
                                        std::vector<StCompileResult>* out,
                                        StPouCatalog* catalog,
                                        std::vector<StError>* errs) {
    if (out != nullptr) out->assign(sources.size(), StCompileResult{});
    if (errs != nullptr) errs->clear();

    // 批内签名自洽：调用方没给目录（只关心"能不能编过"）时也要能解析批内前向引用，
    // 否则同一批 POU 换个调用方式结论就变了。
    StPouCatalog localCatalog;
    if (catalog == nullptr) catalog = &localCatalog;

    std::vector<char> done(sources.size(), 0);
    std::vector<size_t> pending;
    for (size_t i = 0; i < sources.size(); ++i) pending.push_back(i);

    // 递归到不动点：每轮被推迟的条目保留错误，最后原样报出来
    std::map<size_t, std::vector<StError>> deferredErrs;
    std::vector<std::pair<size_t, std::vector<StError>>> hardFailures;

    // 条目名 ≠ 声明名：宿主给的名字是文档/编辑器侧的，调用方按 POU **声明名**解析。
    // 重试判定与目录登记都按声明名走，两者不一致时才不会"这一轮编过了、下一轮仍叫不动"。
    std::vector<std::string> entryName(sources.size());
    for (size_t i = 0; i < sources.size(); ++i) {
        const std::vector<StPouInfo> infos = StEngine::SplitPous(sources[i].text, nullptr);
        entryName[i] = (!infos.empty() && !infos[0].name.empty()) ? infos[0].name
                                                                  : sources[i].name;
    }

    // "名字是不是还没编进来"：只看本轮还没成功的条目
    auto unresolvedName = [&](const std::string& sym) {
        for (size_t idx : pending) {
            if (done[idx]) continue;
            if (IEquals(entryName[idx], sym.c_str()) ||
                IEquals(sources[idx].name, sym.c_str()))
                return true;
        }
        return false;
    };

    while (!pending.empty()) {
        std::vector<size_t> next;
        bool progressed = false;
        for (size_t idx : pending) {
            StEngine st;
            StCompileResult r = st.Compile(sources[idx].name, sources[idx].text,
                                           sources[idx].externals, types, catalog);
            if (r.ok) {
                if (catalog != nullptr) {
                    catalog->push_back(SignatureOf(r, entryName[idx]));
                    // OOP：方法按普通 FUNCTION 进目录（展平名 <类型>_<方法>）。
                    // 少这一步，后面的 POU（含**派生类**的方法体里 SUPER.M()）就
                    // 解析不到基类方法的实现 —— 表现是"基类自己能编，派生类编不过"。
                    for (const auto& m : r.methods)
                        if (m.ok) catalog->push_back(m.sig);
                }
                done[idx] = 1;  // 本轮后面的条目就能看到它的签名了
                if (out != nullptr) (*out)[idx] = std::move(r);
                progressed = true;
                continue;
            }
            // 每条错误点的名字都还在等编译 -> 这条只是"轮到它时被调方还没编"，
            // 推迟到下一轮；其余是真错误，立刻收下（不再重试，避免刷屏）
            bool defer = !r.errors.empty();
            for (const auto& e : r.errors) {
                if (e.symbol.empty() || !unresolvedName(e.symbol)) { defer = false; break; }
            }
            if (defer) {
                deferredErrs[idx] = r.errors;
                next.push_back(idx);
            } else {
                hardFailures.emplace_back(idx, std::move(r.errors));
            }
        }
        if (!progressed) break;  // 不动点：剩下的互相牵着手（或真的编不过）
        pending = std::move(next);
    }

    bool ok = true;
    for (size_t i = 0; i < sources.size(); ++i)
        if (!done[i]) ok = false;

    if (errs != nullptr && !ok) {
        for (auto& [idx, es] : hardFailures)
            for (auto& e : es) errs->push_back(std::move(e));
        // 不动点后仍未编成功的：错误互相点名 = 循环引用。本运行时按内联展开
        //（没有调用栈），环无法支持，所以把原因说清楚而不是只丢每条错误。
        bool anyRing = false;
        for (size_t idx : pending) {
            auto it = deferredErrs.find(idx);
            if (it == deferredErrs.end()) continue;
            for (const auto& e : it->second) {
                if (e.symbol.empty()) continue;
                for (size_t other : pending) {
                    if (IEquals(entryName[other], e.symbol.c_str()) ||
                        IEquals(sources[other].name, e.symbol.c_str())) {
                        anyRing = true;
                        break;
                    }
                }
                if (anyRing) break;
            }
            if (anyRing) break;
        }
        for (size_t idx : pending) {
            auto it = deferredErrs.find(idx);
            if (it == deferredErrs.end()) continue;
            for (auto& e : it->second) errs->push_back(e);
        }
        if (anyRing) {
            StError e;
            e.pou = sources[pending.front()].name;
            e.message =
                "以上 POU 之间存在互相调用（或互相声明实例类型）：本运行时按内联展开执行，"
                "没有调用栈，不支持递归/互相调用；请把环上的一方改成单向依赖";
            errs->push_back(std::move(e));
        }
    }
    return ok;
}

std::vector<StPouInfo> StEngine::SplitPous(const std::string& source,
                                           std::vector<StError>* errs) {
    std::vector<StPouInfo> out;
    if (errs) errs->clear();

    st::StLexer lexer(source);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    // 词法诊断不在拆分阶段报告（完整编译时逐 POU 复现），仅用于边界扫描

    // 收集 POU 声明关键字位置：关键字 token 后必须紧跟标识符（POU 名）
    struct Start { size_t offset; size_t preOffset; std::string kw; std::string name; int line, col; };
    std::vector<Start> starts;
    for (size_t i = 0; i + 1 < tokens.size(); ++i) {
        const auto& t = tokens[i];
        if (t.kind != st::StTokKind::Ident || !IsPouStartKw(t.text)) continue;
        // POU 前的 pragma 归属这个 POU：{disable code generation} 写在声明前，
        // 切片把它丢掉就等于静默取消了这个开关（切片是从关键字处开始的）。
        size_t pre = t.offset;
        for (size_t k = i; k > 0 && tokens[k - 1].kind == st::StTokKind::Pragma; --k)
            pre = tokens[k - 1].offset;
        Start s{t.offset, pre, t.text, "", t.line, t.col};
        // 类修饰符（ABSTRACT / FINAL）允许写在**名字之前**（`FUNCTION_BLOCK ABSTRACT X`），
        // 取名字时要跳过它们 —— 否则登记名会变成 "ABSTRACT"，调用方按真名解析全部落空
        // （表现：派生类 EXTENDS 真名时找不到基类）。
        size_t ni = i + 1;
        while (ni < tokens.size() && tokens[ni].kind == st::StTokKind::Ident &&
               (IEquals(tokens[ni].text, "ABSTRACT") || IEquals(tokens[ni].text, "FINAL")))
            ++ni;
        if (ni < tokens.size()) {
            const auto& nm = tokens[ni];
            if (nm.kind == st::StTokKind::Ident && !IsPouStartKw(nm.text) &&
                !IsPouEndKw(nm.text))
                s.name = nm.text;
        }
        starts.push_back(std::move(s));
    }
    for (size_t i = 0; i < starts.size(); ++i) {
        if (starts[i].name.empty() && errs) {
            errs->push_back({"", starts[i].line, starts[i].col,
                             starts[i].kw + " 后缺少 POU 名称"});
        }
        const size_t begin = starts[i].preOffset;
        const size_t end = i + 1 < starts.size() ? starts[i + 1].preOffset : source.size();
        StPouInfo info;
        info.name = starts[i].name;
        info.startOffset = begin;
        info.kind = IEquals(starts[i].kw, "PROGRAM") ? StPouKind::Program
                  : IEquals(starts[i].kw, "FUNCTION_BLOCK") ? StPouKind::FunctionBlock
                  : IEquals(starts[i].kw, "INTERFACE") ? StPouKind::Interface
                                                            : StPouKind::Function;
        // 去掉切片尾部多余空白
        size_t e = end;
        while (e > begin && (source[e - 1] == '\n' || source[e - 1] == '\r' ||
                             source[e - 1] == ' ' || source[e - 1] == '\t'))
            --e;
        info.source = source.substr(begin, e - begin);
        out.push_back(std::move(info));
    }
    return out;
}

// 词法级收集变量声明名。语法：VAR[INPUT/OUTPUT] 名[,名...] : 类型 ; ... END_VAR。
// 状态机容错（ ': ' 后为类型区，';' 后回到名字区，块外标识符忽略），
// 源码残缺时仍返回已收集部分——仅供补全提示，不做语法裁决。
std::vector<std::string> StEngine::CollectDeclaredVars(const std::string& source) {
    std::vector<std::string> out;
    std::set<std::string> seen;

    st::StLexer lexer(source);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);  // 词法诊断忽略（容错收集）

    constexpr int kOutside = 0, kNames = 1, kType = 2;
    int state = kOutside;
    // 块关键字之后、名字之前可以跟 RETAIN/NON_RETAIN/CONSTANT（限定符只挂在块上，
    // 见 StParser 的同名规则）。不跳过的话会把 "RETAIN" 当成一个变量名收进候选表。
    bool afterBlockKw = false;
    for (const auto& t : tokens) {
        if (t.kind == st::StTokKind::Ident) {
            if (IEquals(t.text, "VAR") || IEquals(t.text, "VAR_INPUT") ||
                IEquals(t.text, "VAR_OUTPUT") || IEquals(t.text, "VAR_IN_OUT") ||
                IEquals(t.text, "VAR_TEMP") || IEquals(t.text, "VAR_GLOBAL") ||
                IEquals(t.text, "VAR_EXTERNAL") || IEquals(t.text, "VAR_STAT") ||
                IEquals(t.text, "VAR_CONFIG") || IEquals(t.text, "VAR_ACCESS")) {
                // VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL 的变量同样是可引用名，
                // 漏收会让补全在写完这些段之后整块失聪。
                // VAR_CONFIG/VAR_ACCESS 同样必须收：它们在 IEC 61131-3 里也是
                // 声明段（EDS/设备配置参数、可访问项），段内的名字是可引用名。
                // 早先漏了这两个，于是 `VAR_CONFIG CycleTime : INT := 100; END_VAR`
                // 里的 CycleTime 进不了符号表，正文 `CycleTime := 50;` 被编辑器
                // 判成"引用了未声明变量"——用户明明在配置段里声明过，仍满屏波浪线。
                // 这份名单要与 editor/VarScope.cpp 的 kVarBlockKw 对齐：两处各写
                // 一份，迟早漂。
                state = kNames;
                afterBlockKw = true;
            } else if (IEquals(t.text, "END_VAR")) {
                state = kOutside;
                afterBlockKw = false;
            } else if (afterBlockKw && (IEquals(t.text, "RETAIN") ||
                                        IEquals(t.text, "NON_RETAIN") ||
                                        IEquals(t.text, "CONSTANT"))) {
                continue;   // 块限定符，不是名字
            } else if (state == kNames && seen.insert(t.text).second) {
                out.push_back(t.text);
                afterBlockKw = false;
            }
        } else if (t.kind == st::StTokKind::Colon) {
            if (state == kNames) { state = kType; afterBlockKw = false; }
        } else if (t.kind == st::StTokKind::Semi) {
            if (state == kType) state = kNames;  // 同一 VAR 块内可接续一组声明
            if (state == kNames) afterBlockKw = false;
        }
    }
    return out;
}

// TYPE...END_TYPE 数据类型声明解析。out 先清空再填充（成功部分为准）；
// 词法/语法/语义错误逐条记入 errs（可空）并返回 false。
bool StEngine::ParseTypes(const std::string& typeSource, StTypeTable& out,
                          std::vector<StError>* errs) {
    if (errs) errs->clear();
    out = StTypeTable{};

    st::StLexer lexer(typeSource);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    if (!diags.empty()) {
        if (errs)
            for (const auto& d : diags) errs->push_back({"", d.line, d.col, d.msg});
        return false;
    }
    if (tokens.empty()) return true;  // 空声明 = 无类型

    try {
        st::StParser parser(std::move(tokens));
        parser.ParseTypeDecls(out);
        return true;
    } catch (const st::StDiag& d) {
        if (errs) errs->push_back({"", d.line, d.col, d.msg});
        return false;
    }
}

bool StEngine::ParseConfiguration(const std::string& source, StConfiguration& out,
                                  const StTypeTable* types,
                                  std::vector<StError>* errs) {
    if (errs) errs->clear();
    out = StConfiguration{};

    st::StLexer lexer(source);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    if (!diags.empty()) {
        if (errs)
            for (const auto& d : diags) errs->push_back({"", d.line, d.col, d.msg});
        return false;
    }
    if (tokens.empty()) return true;   // 空配置 = 不配置（工程按 tasks 段跑）

    try {
        st::StParser parser(std::move(tokens), types);
        parser.ParseConfiguration(out);
        return true;
    } catch (const st::StDiag& d) {
        if (errs) errs->push_back({"", d.line, d.col, d.msg});
        return false;
    }
}

namespace {
// 这几个 Op 的"位宽槽"取哪个操作数：
//   · SHL/SHR/ROL/ROR：name1（结果槽）。IEC 规定结果类型 = 操作数类型，而梯形图/FBD
//     的产物是"先算进目标槽再赋值"，目标槽就是声明了位宽的那个变量。
//   · 按位 NOT：name2（被取反的操作数）—— name1 是结果，取反的宽度由**输入**决定。
//     ST 侧已经按类型分流（BOOL 走逻辑非、位串展开成 XOR 掩码），不走这里。
int WidthSlotOf(int op) {
    switch (op) {
    case 20: case 21: case 22: case 23:      // SHL / SHR / ROL / ROR
        return 1;                              // name1
    case ladderapp::ir::OP_BIT_NOT:
        return 2;                              // name2
    default:
        return 0;
    }
}

bool IsLegalWidth(int w) {
    switch (w) {
    case 1: case 2: case 4: case 8: case 16: case 32: case 64: return true;
    default: return false;
    }
}
}  // namespace

std::size_t StAnnotateOpBits(std::vector<ladderapp::IrOp>& ops,
                             const std::map<std::string, int>& typeBits) {
    if (typeBits.empty()) return 0;
    std::size_t n = 0;
    for (auto& op : ops) {
        const int slot = WidthSlotOf(op.op);
        if (slot == 0) continue;
        // 已带合法位宽的不覆盖：ST 侧自己算出来的位宽与声明表一致，但那是编译期
        // 按 POU 内声明取的，权威性不低于宿主这张表，且覆盖会抹掉子界/别名等信息。
        if (IsLegalWidth(static_cast<int>(op.literal.AsInt()))) continue;
        const std::string* name = slot == 1 ? &op.name1 : &op.name2;
        if (name->empty()) continue;
        const auto it = typeBits.find(*name);
        if (it == typeBits.end()) continue;      // 查不到就保持原样（解释器按 64 位）
        if (!IsLegalWidth(it->second)) continue;
        op.literal = ladderapp::IrValue(static_cast<long long>(it->second));
        ++n;
    }
    return n;
}

} // namespace ladderapp
