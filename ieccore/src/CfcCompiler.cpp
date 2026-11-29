// ieccore 模块：CFC 编译器实现（路线与偏离项见 CfcCompiler.hpp 头注释）。
#include "ladderapp/iec/CfcCompiler.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "ladderapp/common/DirectAddr.hpp"

namespace ladderapp {

namespace {

std::string LowerStr(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (unsigned char ch : s) r.push_back(static_cast<char>(std::tolower(ch)));
    return r;
}

bool IEq(const std::string& a, const std::string& b) {
    return LowerStr(a) == LowerStr(b);
}

std::string Trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

bool IsNumericLiteral(const std::string& t) {
    if (t.empty()) return false;
    char c = t[0];
    return std::isdigit(static_cast<unsigned char>(c)) || c == '-' || c == '+' || c == '.';
}

std::string DirectAddrType(const std::string& s) {
    const DirectAddr da = ParseDirectAddr(s);
    if (!da.ok) return {};
    switch (da.bits) {
    case 8:  return "BYTE";
    case 16: return "WORD";
    case 32: return "DWORD";
    case 64: return "LWORD";
    default: return "BOOL";
    }
}

// 字面量的类型归类（只用于隐式变量的声明类型；实参形态由 ST 编译器自己判）。
std::string LiteralType(const std::string& t) {
    const std::string s = Trim(t);
    if (s.empty()) return {};
    std::string low = LowerStr(s);
    if (low == "true" || low == "false") return "BOOL";
    if (low.size() > 1 && low[0] == 't' && low[1] == '#') return "TIME";
    if (low.size() > 1 && low[0] == 'd' && low[1] == '#') return "DWORD";
    if (!s.empty() && s[0] == '%') {
        const std::string dt = DirectAddrType(s);
        if (!dt.empty()) return dt;
    }
    if (!s.empty() && s[0] == '\'') return "STRING";
    if (!IsNumericLiteral(s)) return {};
    // 带小数点/指数的一律 LREAL；纯整数给最宽的 LINT，免得中间量在 INT 上溢出
    // （对侧是 __LAZY 由编译器按上下文推，我们没有那个通道 —— 见头注释偏离 3）。
    return (low.find('.') != std::string::npos || low.find('e') != std::string::npos)
               ? "LREAL" : "LINT";
}

// 复合数据类型元件（构造器/选择器）的类型名文本。对侧把它存成元件自己的一个文本项
// （构造器是 Texts[Inputs.Count]，第一个输出脚标签的位置：[CE]CFCComposerElementCell.cs:24
// 的分隔线正好画在它左边），我方模型另有 typeName 字段，两处任取其一即可。
std::string CompositeTypeName(const CfcElement& e) {
    if (!Trim(e.typeName).empty()) return Trim(e.typeName);
    return Trim(e.name());
}

} // namespace

// 运算符表：盒名同时收 CODESYS 拼法（& | + - …，[CO]CFCBoxElement.cs:1011-1078 的
// OPERATORS 别名对）与我方 FBD 块库拼法（ADD/LT/…，editor/ToolboxWidget 的
// kFbdBlocks 那批键），工具箱因此不必为 CFC 再造一张表。
const std::vector<CfcOperatorInfo>& CfcOperatorTable() {
    static const std::vector<CfcOperatorInfo> table = {
        {"AND", -1, true, "AND", "BOOL"},   {"&", -1, true, "AND", "BOOL"},
        {"OR", -1, true, "OR", "BOOL"},     {"|", -1, true, "OR", "BOOL"},
        {"XOR", -1, true, "XOR", "BOOL"},
        {"NOT", 1, false, "NOT", "BOOL"},
        {"ADD", -1, true, "+", "NUM"},      {"+", -1, true, "+", "NUM"},
        {"SUB", -1, true, "-", "NUM"},      {"-", -1, true, "-", "NUM"},
        {"MUL", -1, true, "*", "NUM"},      {"*", -1, true, "*", "NUM"},
        {"DIV", -1, true, "/", "NUM"},      {"/", -1, true, "/", "NUM"},
        {"MOD", -1, true, "MOD", "NUM"},
        {"LT", 2, true, "<", "BOOL"},       {"<", 2, true, "<", "BOOL"},
        {"GT", 2, true, ">", "BOOL"},       {">", 2, true, ">", "BOOL"},
        {"LE", 2, true, "<=", "BOOL"},      {"<=", 2, true, "<=", "BOOL"},
        {"GE", 2, true, ">=", "BOOL"},      {">=", 2, true, ">=", "BOOL"},
        {"EQ", 2, true, "=", "BOOL"},       {"=", 2, true, "=", "BOOL"},
        {"NE", 2, true, "<>", "BOOL"},      {"<>", 2, true, "<>", "BOOL"},
        {"MOVE", 1, false, "", "NUM"},      {":=", 1, false, "", "NUM"},
        {"SEL", 3, false, "SEL", "NUM"},
        {"MAX", -1, false, "MAX", "NUM"},   {"MIN", -1, false, "MIN", "NUM"},
        {"ABS", 1, false, "ABS", "NUM"},
        {"LIMIT", 3, false, "LIMIT", "NUM"},
        // 短路算子在 CFC 里被明令禁止（[CO]Common.cs:171-182、
        // CFCBoxElement.cs:1898-1905 ShortCircuitingOperatorNotSupported）：
        // 数据流语言里每个输入都得求值，短路会让网标的值取决于元件次序。
        // 所以这里**不放** AND_THEN/OR_ELSE，未知盒名会走"未知运算符"那条点名错误。
    };
    return table;
}

const CfcOperatorInfo* CfcFindOperator(const std::string& name) {
    for (const auto& o : CfcOperatorTable())
        if (IEq(o.name, name)) return &o;
    return nullptr;
}

bool CfcIsConversionName(const std::string& name, std::string& targetType) {
    // 对侧的判据就是名字里含 "_TO_"（[CO]CFCBoxElement.cs:782-806），
    // 以 TO_ 开头的是"重载转换"（目标类型由上下文定），这里按同一形态分。
    const std::string u = LowerStr(name);
    const size_t pos = u.find("_to_");
    if (pos == std::string::npos) return false;
    targetType = name.substr(pos + 4);
    return !targetType.empty();
}

namespace {

struct SrcCtx {
    const CfcGraph* g;
    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> bySource, byDest;
    const std::map<std::string, std::vector<int>>* marks;
};

// ---- 元件解析公共入口 ----
// 输入脚的表达式的来源只有两种：连线（取源的输出表达式）或**没连线**（POU 盒的
// 形参脚按"未接=走缺省"处理，运算符盒则点名 —— 与 CODESYS 对运算符盒的
// ExpressionExpectedAtTheInputOfTheBox2 同一条判据，[CO]CFCBoxElement.cs:1907-1930）。

} // namespace

CfcCompileResult CfcCompiler::Compile(
    const std::string& pouName, const CfcGraph& graph,
    const std::vector<std::string>& externalVars, const StTypeTable* types,
    const StPouCatalog* catalog,
    const std::vector<std::pair<std::string, std::string>>* externalDecls,
    CfcParamEmission paramEmission) {
    CfcCompileResult r;
    const CfcGraph& g = graph;

    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> bySource, byDest;
    g.BuildIndex(pins, bySource, byDest);

    std::map<std::string, std::vector<int>> marks;
    for (size_t i = 0; i < g.items.size(); ++i)
        if (g.items[i].kind == cfc::SourceMark || g.items[i].kind == cfc::SinkMark)
            if (!g.items[i].texts.empty())
                marks[LowerStr(g.items[i].texts[0].text)].push_back(static_cast<int>(i));

    std::unordered_map<long, int> elemIndex;
    elemIndex.reserve(g.items.size());
    for (size_t i = 0; i < g.items.size(); ++i)
        elemIndex[g.items[i].id] = static_cast<int>(i);
    auto elemById = [&](long id) -> int {
        auto it = elemIndex.find(id);
        return it == elemIndex.end() ? -1 : it->second;
    };
    auto err = [&](long elementId, const std::string& msg) {
        CfcError e;
        e.context = "元件 " + std::to_string(elementId);
        e.message = msg;
        e.element = std::to_string(elementId);
        r.errors.push_back(std::move(e));
    };

    const auto pouSig = [&](const std::string& name) -> const StPouSignature* {
        if (catalog == nullptr || name.empty()) return nullptr;
        for (const auto& s : *catalog) {
            if (!IEq(s.name, name)) continue;
            if (s.kind == StPouKind::Interface) return nullptr;   // 接口不可调，同 FBD 口径
            return &s;
        }
        return nullptr;
    };

    // 工程声明表的变量类型（输入元件取名时判类型用）。基础名匹配（a.b / a[1] 取首段）。
    std::map<std::string, std::string> declTypes;
    if (externalDecls != nullptr)
        for (const auto& kv : *externalDecls) declTypes[LowerStr(kv.first)] = kv.second;
    auto typeOfName = [&](const std::string& raw) -> std::string {
        const std::string s = Trim(raw);
        if (s.empty()) return {};
        if (s[0] == '%') {
            const std::string dt = DirectAddrType(s);
            return dt.empty() ? std::string("BOOL") : dt;
        }
        const size_t cut = s.find_first_of(".[");
        const std::string base = cut == std::string::npos ? s : s.substr(0, cut);
        auto it = declTypes.find(LowerStr(base));
        if (it != declTypes.end()) return it->second;
        return LiteralType(s);   // 字面量写在输入元件上时的类型
    };

    // 严格模式可见表：与 FBD/IL 同一立场 —— 表里没有的名字点名，而不是编出一条
    // 指向不存在槽位的 Op（irvm 是"读即建 0"，不拦就永远看不见拼错的变量名）。
    std::set<std::string> known;
    for (const auto& v : externalVars) known.insert(LowerStr(v));
    for (const auto& kv : declTypes) known.insert(kv.first);
    const bool strict = !externalVars.empty() || !declTypes.empty();
    auto nameVisible = [&](const std::string& raw) {
        if (!strict) return true;
        const std::string s = Trim(raw);
        if (s.empty()) return true;
        if (s[0] == '%') return true;
        {   // 纯数字面量（含小数点/指数）不是变量名，不能拿去查可见表 ——
            // 否则 "1.5" 会因基名 "1" 不在表里被当成未声明变量点名。
            bool number = !s.empty();
            for (char ch : s) {
                const bool ok = std::isdigit(static_cast<unsigned char>(ch)) ||
                                ch == '.' || ch == 'e' || ch == 'E' || ch == '+' || ch == '-';
                if (!ok) { number = false; break; }
            }
            if (number) return true;
        }
        if (!IsNumericLiteral(s) && (s[0] == '\'' || s[0] == '"' || LowerStr(s).find("t#") == 0 ||
                                     LowerStr(s).find("time#") == 0 || LowerStr(s).find("real#") == 0))
            return true;
        const size_t cut = s.find_first_of(".[");
        const std::string base = cut == std::string::npos ? s : s.substr(0, cut);
        if (LiteralType(s) == "BOOL" && (LowerStr(s) == "true" || LowerStr(s) == "false")) return true;
        if (!IsNumericLiteral(s) && cut == std::string::npos &&
            LiteralType(s).empty()) {
            // 既不是名字也不是字面量（比如写了 "a + b" 这种表达式）：按其中的标识符逐个查
            std::string token;
            bool anyUnknown = false;
            for (size_t i = 0; i <= s.size(); ++i) {
                const char ch = i < s.size() ? s[i] : ' ';
                if (std::isalnum(static_cast<unsigned char>(ch)) || ch == '_' || ch == '.') {
                    token += ch;
                    continue;
                }
                if (!token.empty()) {
                    const std::string b = LowerStr(token.substr(0, token.find_first_of(".[")));
                    if (!b.empty() && known.count(b) == 0 && b != "true" && b != "false")
                        anyUnknown = true;
                    token.clear();
                }
            }
            return !anyUnknown;
        }
        return known.count(LowerStr(base)) > 0;
    };

    // ---- 反馈边（warning 用）----
    const CfcOrderInfo order = CfcAnalyzeOrder(g);
    for (const auto& kv : order.feedback) {
        CfcError w;
        w.context = "元件 " + std::to_string(kv.first.first);
        w.message = "输入脚 " + std::to_string(kv.first.second + 1) +
                    " 读的是上一拍的该网络值（反馈环按文档序断环）";
        w.element = std::to_string(kv.first.first);
        r.warnings.push_back(std::move(w));
    }

    // ---- 隐式变量：类型与声明 ----
    // 每个"产出值但不是实例输出"的输出脚一个变量（对侧同规则：只有
    // KindOfCall 1/4/8/9 与 EnEno 盒才声明隐式变量，[CO]CFCBoxElement.cs:251-324；
    // 2/3/5/6 那批直接读 <实例>.<输出>，因为 FB 的实例状态本来就驻留）。
    std::map<long, std::string> impVarTypes;   // 引脚 id -> 类型
    std::vector<long> impVarOrder;             // 声明序（稳定，便于 diff）
    auto pinOwner = [&](long pinId) -> int {
        auto it = pins.find(pinId);
        return it == pins.end() ? -1 : it->second.elementIndex;
    };
    auto isInstanceBox = [&](const CfcElement& e) {
        return e.kind == cfc::Box && (e.kindOfCall == cfc::KocInstance ||
                                      e.kindOfCall == cfc::KocQualifiedInstance ||
                                      e.kindOfCall == cfc::KocInstanceAlias);
    };
    auto isValueBox = [&](const CfcElement& e) {
        // 运算符/函数/副作用调用：输出脚的值要落到隐式变量上
        return e.kind == cfc::Box && !isInstanceBox(e);
    };
    std::set<std::pair<int, size_t>> srcTypeVis;
    std::map<std::pair<int, size_t>, std::string> srcTypeCache;
    std::function<std::string(int, size_t)> sourceType = [&](int ei, size_t outIdx) -> std::string {
        if (ei < 0 || static_cast<size_t>(ei) >= g.items.size()) return {};
        const std::pair<int, size_t> vkey{ei, outIdx};
        auto citCache = srcTypeCache.find(vkey);
        if (citCache != srcTypeCache.end()) return citCache->second;
        if (!srcTypeVis.insert(vkey).second) return {};
        struct PopGuard {
            std::set<std::pair<int, size_t>>& s;
            std::pair<int, size_t> k;
            ~PopGuard() { s.erase(k); }
        } popGuard{srcTypeVis, vkey};
        auto finish = [&](std::string res) -> std::string {
            srcTypeCache[vkey] = res;
            return res;
        };
        const CfcElement& e = g.items[ei];
        switch (e.kind) {
        case cfc::Input:
            return finish(typeOfName(e.name()));
        case cfc::SourceMark: {
            if (e.inputs.empty()) return finish({});
            auto cit = byDest.find(e.inputs[0].id);
            if (cit == byDest.end()) return finish(typeOfName(e.inputText(0)));
            auto sit = pins.find(cit->second->sourcePinId);
            if (sit == pins.end()) return finish({});
            return finish(sourceType(sit->second.elementIndex,
                                     static_cast<size_t>(sit->second.pinIndex)));
        }
        case cfc::SinkMark: {
            const CfcMarkResolve mr = CfcResolveMark(g, e);
            if (mr.source == nullptr) return finish({});
            const int si = elemById(mr.source->id);
            if (si < 0 || g.items[si].inputs.empty()) return finish({});
            return finish(sourceType(si, 0));   // 源标号的输入侧类型
        }
        case cfc::Box: {
            if (isInstanceBox(e)) {
                const StPouSignature* s = pouSig(e.name());
                if (s == nullptr) return finish({});
                for (const auto& d : s->outputs)
                    if (IEq(d.name, e.outputText(outIdx))) return finish(d.type);
                for (const auto& d : s->inOuts)
                    if (IEq(d.name, e.outputText(outIdx))) return finish(d.type);
                return finish({});
            }
            if (outIdx >= e.outputs.size()) return finish({});
            if (e.enEno && outIdx == 0) return finish("BOOL");   // ENO
            std::string tgt;
            if (CfcIsConversionName(e.name(), tgt)) return finish(tgt);
            if (const CfcOperatorInfo* op = CfcFindOperator(e.name())) {
                if (std::string(op->resultType) == "BOOL") return finish("BOOL");
                // NUM：任一实参实型则 LREAL，否则 LINT（与 FBD 的实型传播同源规则，
                // 见 FbdModel.hpp:139-164 那份单一事实源）
                bool real = false;
                for (size_t i = 0; i < e.inputs.size(); ++i) {
                    auto cit = byDest.find(e.inputs[i].id);
                    if (cit == byDest.end()) continue;
                    auto sit = pins.find(cit->second->sourcePinId);
                    if (sit == pins.end()) continue;
                    const auto& pr = sit->second;
                    const std::string t = sourceType(pr.elementIndex,
                                                     static_cast<size_t>(pr.pinIndex));
                    if (IEq(Trim(t), "REAL") || IEq(Trim(t), "LREAL")) { real = true; break; }
                }
                return finish(real ? "LREAL" : "LINT");
            }
            const StPouSignature* s = pouSig(e.name());
            if (s != nullptr) {
                if (s->kind == StPouKind::Function) return finish(s->retType);
                for (const auto& d : s->outputs)
                    if (IEq(d.name, e.outputText(outIdx))) return finish(d.type);
            }
            return finish({});
        }
        case cfc::Composer: {
            const std::string ty = CompositeTypeName(e);
            if (ty.empty() || outIdx >= e.outputs.size()) return finish({});
            return finish(ty);
        }
        case cfc::Selector: {
            if (e.inputs.size() != 1 || outIdx >= e.outputs.size()) return finish({});
            auto cit = byDest.find(e.inputs[0].id);
            if (cit == byDest.end()) return finish({});
            auto sit = pins.find(cit->second->sourcePinId);
            if (sit == pins.end()) return finish({});
            const std::string srcTy = sourceType(sit->second.elementIndex,
                                                 static_cast<size_t>(sit->second.pinIndex));
            if (srcTy.empty() || types == nullptr) return finish({});
            const std::string member = Trim(e.outputText(outIdx));
            auto it = types->structs.find(srcTy);
            if (it == types->structs.end()) return finish({});
            for (const auto& m : it->second)
                if (IEq(m.name, member)) return finish(m.type);
            return finish({});
        }
        default:
            return finish({});
        }
    };
    // 目的地优先定类型：对侧写 __LAZY 让编译器按上下文推（[CO]CFCLanguageModelBuilder.cs:229-237），
    // 我方没有那个通道就自己推 —— 而且必须由**目的地**定：网上的中间量与被调形参、
    // 被赋变量的声明类型一致，才不会撞在我方 ST"拒绝隐式收窄"那条正确判据上
    // （LINT 赋给 INT 会被拦）。多个目的地互相矛盾时返回空串，退回按源推断。
    // 穿过网标：源标号(1 入 0 出)是消费端、汇标号(0 入 1 出)是产出端，
    // 所以从产出脚往下看时，遇到的是源标号，要顺着同名汇标号继续往下找。
    std::unordered_map<long, std::vector<const CfcConnection*>> outConns;
    outConns.reserve(g.connections.size());
    for (const auto& c : g.connections) outConns[c.sourcePinId].push_back(&c);
    std::unordered_map<std::string, std::vector<const CfcElement*>> sinkMarksByName;
    for (const auto& e : g.items) {
        if (e.kind == cfc::SinkMark && !e.texts.empty() && !e.outputs.empty())
            sinkMarksByName[LowerStr(e.texts[0].text)].push_back(&e);
    }
    std::set<long> destTypeVis;
    std::unordered_map<long, std::string> destTypeCache;
    std::function<std::string(long)> destType;
    destType = [&](long pinId) -> std::string {
        auto cacheIt = destTypeCache.find(pinId);
        if (cacheIt != destTypeCache.end()) return cacheIt->second;
        if (!destTypeVis.insert(pinId).second) return std::string();
        struct PopPinGuard {
            std::set<long>& s;
            long k;
            ~PopPinGuard() { s.erase(k); }
        } popPinGuard{destTypeVis, pinId};
        std::string got;
        auto take = [&](const std::string& t) -> bool {
            if (t.empty()) return true;
            if (got.empty()) { got = t; return true; }
            return IEq(got, t);      // 矛盾由调用方看到 false 后放弃
        };
        auto oit = outConns.find(pinId);
        if (oit != outConns.end()) {
            for (const CfcConnection* cp : oit->second) {
                const CfcConnection& c = *cp;
                auto pit = pins.find(c.destPinId);
                if (pit == pins.end()) continue;
                const CfcElement& d = g.items[pit->second.elementIndex];
                if (d.kind == cfc::Output) {
                    auto it = declTypes.find(LowerStr(Trim(d.name())));
                    if (!take(it == declTypes.end() ? std::string() : it->second)) {
                        destTypeCache[pinId] = std::string();
                        return std::string();
                    }
                    continue;
                }
                if (d.kind == cfc::SourceMark) {
                    const std::string nm = d.texts.empty() ? std::string() : LowerStr(d.texts[0].text);
                    auto smit = sinkMarksByName.find(nm);
                    if (smit != sinkMarksByName.end()) {
                        for (const CfcElement* ep : smit->second) {
                            if (!take(destType(ep->outputs[0].id))) {
                                destTypeCache[pinId] = std::string();
                                return std::string();
                            }
                        }
                    }
                    continue;
                }
                if (d.kind != cfc::Box) continue;
                const StPouSignature* s = pouSig(d.name());
                if (s == nullptr) continue;
                const std::string want = d.inputText(static_cast<size_t>(pit->second.pinIndex));
                std::string t;
                for (const auto& p : s->inputs)
                    if (IEq(p.name, want)) { t = p.type; break; }
                if (t.empty())
                    for (const auto& p : s->inOuts)
                        if (IEq(p.name, want)) { t = p.type; break; }
                if (!take(t)) {
                    destTypeCache[pinId] = std::string();
                    return std::string();
                }
            }
        }
        destTypeCache[pinId] = got;
        return got;
    };
    auto ensureImpVar = [&](long pinId, const std::string& hint) -> std::string {
        auto it = impVarTypes.find(pinId);
        if (it != impVarTypes.end())
            return it->second.empty() ? std::string() : CfcImplicitVarName(pouName, pinId);
        // 目的地声明类型优先，其次才是从源推出来的类型
        std::string t = destType(pinId);
        if (t.empty()) t = hint;
        impVarTypes[pinId] = t;
        impVarOrder.push_back(pinId);
        return CfcImplicitVarName(pouName, pinId);
    };

    // ---- 实例名唯一性 ----
    // 对侧把这件事做成一个标志位：[CO]CFCParameterManager.cs:44,62-64 在收集参数表时
    // 发现第二个盒的实例文本与已登记的重复，就置 AmbigousInstanceUsage（它的语境是
    // "<实例>.<参数> 反查不到该归属哪一次调用"，不是编译错）。
    // 我方比它更严重一层，所以按死错处理：实例盒的输出是**内联**读 <实例>.<成员>
    // （下面 sourceExpr 的 Box 分支），两次同名调用之间的那个读拿到的是**后一次**调用的
    // 值——编译过了、结果是错的。与 FBD 同一条口径（FbdCompiler.cpp:301-306）。
    // 键取小写全量实例文本：IEC 标识符大小写不敏感（对侧用 InvariantCultureIgnoreCase），
    // 而限定实例（KocQualifiedInstance）的包前缀本来就在文本里，不同包不会被误并。
    {
        std::map<std::string, long> instOwner;   // 小写实例文本 -> 首个占用它的元件 id
        for (const auto& e : g.items) {
            if (!isInstanceBox(e)) continue;
            const std::string inst = Trim(e.instance());
            if (inst.empty()) continue;          // 空实例名由发射处逐条报，这里不重复报
            const std::string key = LowerStr(inst);
            auto it = instOwner.find(key);
            if (it == instOwner.end()) {
                instOwner[key] = e.id;
            } else {
                err(e.id, "重复实例名 \"" + inst + "\"（已由元件 " + std::to_string(it->second) +
                          " 使用）：同一个功能块实例在一个扫描周期里只能调用一次，"
                          "否则对 <实例>.<输出> 的读会取到后一次调用的值。"
                          "第二个盒请改用它自己的实例名");
            }
        }
    }

    // ---- 表达式生成 ----
    // 输出脚表达式的 negated 在**使用点**包 NOT()。值产出型的隐式变量因此保持
    // "未取反的原值"，多个读者各包一次，语义与对侧在源头取反等价。
    std::set<std::pair<int, size_t>> srcExprVis;
    std::function<std::string(int, size_t)> sourceExpr = [&](int ei, size_t outIdx) -> std::string {
        if (ei < 0 || static_cast<size_t>(ei) >= g.items.size()) return {};
        const std::pair<int, size_t> vkey{ei, outIdx};
        if (!srcExprVis.insert(vkey).second) {
            err(g.items[ei].id, "检测到循环组合/网标引用环，无法展开表达式");
            return {};
        }
        struct PopExprGuard {
            std::set<std::pair<int, size_t>>& s;
            std::pair<int, size_t> k;
            ~PopExprGuard() { s.erase(k); }
        } popExprGuard{srcExprVis, vkey};
        CfcElement& e = const_cast<CfcElement&>(g.items[ei]);
        switch (e.kind) {
        case cfc::Input: {
            const std::string t = Trim(e.name());
            if (t.empty()) return {};
            if (!nameVisible(t)) {
                err(e.id, "输入元件 \"" + t + "\" 不在可见变量表里（未声明的变量名）");
                return {};
            }
            // 输入元件自己的输出脚也可以带取反泡（修饰挂在引脚上，任何产出端都得认）
            const bool neg = !e.outputs.empty() && e.outputs[0].negated;
            return neg ? "NOT(" + t + ")" : t;
        }
        case cfc::SinkMark: {
            const CfcMarkResolve mr = CfcResolveMark(g, e);
            // 重名与"找不到"都要拦：mr.source 在重名时是第一个匹配项，
            // 只判空就会把"两个同名源标号"这张图悄悄编成按遍历序取第一个。
            if (!mr.error.empty()) { err(e.id, mr.error); return {}; }
            if (mr.source == nullptr) { err(e.id, "网标解析失败"); return {}; }
            const int si = elemById(mr.source->id);
            if (si < 0) return {};
            if (g.items[si].inputs.empty()) {
                err(e.id, "源连接标号 \"" + mr.source->texts[0].text + "\" 自己没接到任何信号");
                return {};
            }
            auto cit = byDest.find(g.items[si].inputs[0].id);
            if (cit == byDest.end()) {
                const std::string t = Trim(g.items[si].inputText(0));
                if (!t.empty()) {
                    std::string res = g.items[si].inputs[0].negated ? "NOT(" + t + ")" : t;
                    const bool sinkNeg = !e.outputs.empty() && e.outputs[0].negated;
                    return sinkNeg ? "NOT(" + res + ")" : res;
                }
                err(e.id, "源连接标号 \"" + mr.source->texts[0].text + "\" 的输入脚未连线");
                return {};
            }
            auto sit = pins.find(cit->second->sourcePinId);
            if (sit == pins.end()) return {};
            const auto& pr = sit->second;
            std::string s = sourceExpr(pr.elementIndex, static_cast<size_t>(pr.pinIndex));
            if (s.empty()) return {};
            // 源输出脚的取反已由上面的 sourceExpr 自身包过一次 NOT(...)，
            // 这里再补查源标号输入脚的取反泡以及汇标号自己的输出脚取反泡。
            if (g.items[si].inputs[0].negated) s = "NOT(" + s + ")";
            const bool sinkNeg = !e.outputs.empty() && e.outputs[0].negated;
            return sinkNeg ? "NOT(" + s + ")" : s;
        }
        case cfc::Selector: {
            // 选择器 = **取成员**（[CO]CFCSelectorElement.cs:283-300）：不发语句，
            // 只在被使用处内联 `<源表达式>.<输出脚标签>`。清点报告把它说成"多路选择器"，
            // 与代码不符 —— 按代码事实实现。
            if (e.inputs.size() != 1) {
                err(e.id, "选择器必须有且仅有一个输入脚（对侧 Min/MaxInputPinCount 都是 1）");
                return {};
            }
            // 入边取反被明令禁止（CannotNegateTheInputOfASelector）：成员访问上
            // 的取反只能落在输出脚，否则同一结构体的不同成员会共享一个 NOT 而语义走样
            if (e.inputs[0].negated) {
                err(e.id, "选择器的输入脚不能取反（对侧 CannotNegateTheInputOfASelector）");
                return {};
            }
            if (outIdx >= e.outputs.size()) return {};
            auto cit = byDest.find(e.inputs[0].id);
            if (cit == byDest.end()) {
                err(e.id, "选择器的输入脚没有连线"
                          "（对侧 ExpressionExpectedAtTheInputOfTheSelector）");
                return {};
            }
            auto sit = pins.find(cit->second->sourcePinId);
            if (sit == pins.end()) return {};
            const std::string base = sourceExpr(
                sit->second.elementIndex, static_cast<size_t>(sit->second.pinIndex));
            if (base.empty()) return {};
            const std::string member = Trim(e.outputText(outIdx));
            if (member.empty()) {
                err(e.id, "选择器第 " + std::to_string(outIdx + 1) +
                          " 输出脚没写成员名（成员访问凑不出 x.<成员>）");
                return {};
            }
            std::string v = base + "." + member;
            if (e.outputs[outIdx].negated) v = "NOT(" + v + ")";
            return v;
        }
        case cfc::Composer: {
            // 构造器 = 往一个隐藏的结构体变量里逐成员写（[CO]CFCComposerElement.cs:66-112）。
            // 它和"值产出型的盒"一样有一个隐式变量，声明类型就是它自己的类型名，
            // 写入的语句在下面按输入脚逐条发；未接线的成员不写（对侧同形：留类型缺省值）。
            const std::string ty = CompositeTypeName(e);
            if (ty.empty()) { err(e.id, "构造器缺少结构体/联合体类型名"); return {}; }
            if (outIdx >= e.outputs.size()) return {};
            const bool neg = e.outputs[outIdx].negated;
            const std::string imp = ensureImpVar(e.outputs[outIdx].id, ty);
            if (imp.empty()) return {};
            return neg ? "NOT(" + imp + ")" : imp;
        }
        case cfc::Box: {
            if (outIdx >= e.outputs.size()) return {};
            const bool neg = e.outputs[outIdx].negated;
            std::string base;
            if (isInstanceBox(e)) {
                const std::string inst = Trim(e.instance());
                const std::string out = Trim(e.outputText(outIdx));
                if (inst.empty() || out.empty()) {
                    err(e.id, "功能块实例调用需要先有实例名与被调块名");
                    return {};
                }
                base = inst + "." + out;
            } else {
                const long pinId = e.outputs[outIdx].id;
                std::string hint;
                if (e.enEno && outIdx == 0) hint = "BOOL";
                else hint = sourceType(ei, outIdx);
                base = ensureImpVar(pinId, hint);
                if (impVarTypes[pinId].empty() && base.size()) {
                    err(e.id, "无法确定该连线的数据类型：隐式变量 " + base +
                              " 既不能由源推断，也没有目标形参类型可依（对侧写 __LAZY 由"
                              "编译器延迟推导，本运行时没有该通道，宁可报错也不猜类型）");
                }
            }
            if (base.empty()) return {};
            return neg ? "NOT(" + base + ")" : base;
        }
        default:
            return {};
        }
    };

    // 赋值左值：与 sourceExpr 同一套隐式变量登记逻辑，但始终返回裸变量名（不套输出脚取反泡），
    // 取反泡统一只在读取端（sourceExpr）生效，避免生成 "NOT(__cfc_...) := ..." 非法左值。
    auto outputLhs = [&](size_t ei, size_t outIdx) -> std::string {
        const CfcElement& e = g.items[ei];
        if (outIdx >= e.outputs.size()) return {};
        if (e.kind == cfc::Composer) {
            const std::string ty = CompositeTypeName(e);
            if (ty.empty()) { err(e.id, "构造器缺少结构体/联合体类型名"); return {}; }
            return ensureImpVar(e.outputs[outIdx].id, ty);
        }
        if (e.kind == cfc::Box) {
            if (isInstanceBox(e)) {
                const std::string inst = Trim(e.instance());
                const std::string out = Trim(e.outputText(outIdx));
                if (inst.empty() || out.empty()) {
                    err(e.id, "功能块实例调用需要先有实例名与被调块名");
                    return {};
                }
                return inst + "." + out;
            }
            const long pinId = e.outputs[outIdx].id;
            std::string hint;
            if (e.enEno && outIdx == 0) hint = "BOOL";
            else hint = sourceType(ei, outIdx);
            std::string base = ensureImpVar(pinId, hint);
            if (impVarTypes[pinId].empty() && !base.empty()) {
                err(e.id, "无法确定该连线的数据类型：隐式变量 " + base +
                          " 既不能由源推断，也没有目标形参类型可依（对侧写 __LAZY 由"
                          "编译器延迟推导，本运行时没有该通道，宁可报错也不猜类型）");
            }
            return base;
        }
        return {};
    };

    // 某输入脚的实参表达式：连线取源；未连线时 POU 盒=走缺省（返回空串，调用点
    // 会跳过这个形参），运算符盒=点名报错（对侧 ExpressionExpectedAtTheInputOfTheBox2）。
    auto argExpr = [&](const CfcElement& e, size_t i, bool allowMissing) -> std::string {
        if (i >= e.inputs.size()) return {};
        auto cit = byDest.find(e.inputs[i].id);
        std::string s;
        if (cit != byDest.end()) {
            auto sit = pins.find(cit->second->sourcePinId);
            if (sit != pins.end()) {
                const auto& pr = sit->second;
                s = sourceExpr(pr.elementIndex, static_cast<size_t>(pr.pinIndex));
            }
        } else if (allowMissing) {
            return {};
        } else {
            err(e.id, "运算符盒 \"" + e.name() + "\" 的第 " + std::to_string(i + 1) +
                      " 输入脚未连线（CFC 里运算符盒的每个输入都必须有来源）");
            return {};
        }
        if (s.empty()) return {};
        if (e.inputs[i].negated) s = "NOT(" + s + ")";
        return s;
    };

    // 某输入脚**上游源的原始表达式**（不套目标侧取反泡）。选择器与构造器要用它：
    // 对侧两处都只取 GetInputConnection(0).GetExpression(0) —— 选择器对"入边取反"是
    // 直接报错（CannotNegateTheInputOfASelector），构造器则把取反套在写进去的值上，
    // 两者的判定都得先拿到没被修饰过的源表达式。
    auto rawInputExpr = [&](const CfcElement& e, size_t i) -> std::string {
        if (i >= e.inputs.size()) return {};
        auto cit = byDest.find(e.inputs[i].id);
        if (cit == byDest.end()) return {};
        auto sit = pins.find(cit->second->sourcePinId);
        if (sit == pins.end()) return {};
        const auto& pr = sit->second;
        return sourceExpr(pr.elementIndex, static_cast<size_t>(pr.pinIndex));
    };

    // ---- 工艺参数（[CO]CFCParameterManager.cs + CFCBoxElement.cs:441-455/944-966）----
    // prepared 表**不发**：对侧要先"接受准备值"（[CE]IncurPreparedParametersAction）把它
    // 提升进 parameters 才生效。直接发会让画布上还没接受的准备值抢跑写进实例。
    const CfcParamSet paramSet = CfcCollectParameters(g);
    std::map<long, std::vector<std::string>> inlineParams;      // 元件 id -> 发射行
    std::vector<std::pair<long, std::string>> valueParams;      // (元件 id, 行) 收集序
    for (const auto& pr : paramSet.params) {
        if (pr.prepared) continue;
        const std::string ident = Trim(pr.param.identifier);
        const std::string val = Trim(pr.param.value);
        if (ident.empty() || val.empty()) continue;   // 空值这条不发射（对侧 :212）
        const std::string line = pr.param.instance + "." + ident + " := " + val + ";";
        inlineParams[pr.elementId].push_back(line);
        valueParams.emplace_back(pr.elementId, line);
    }
    if (paramSet.ambiguousInstance && !valueParams.empty()) {
        // 对侧把它做成标志位而不是死错（[CO]CFCParameterManager.cs:44-46
        // AmbigousInstanceUsage）：同一实例名挂在两个盒上时"这条参数归谁"要靠元件序
        // 才说得清。照发但必须点名 —— 不点名的表现就是"改了参数没生效"。
        CfcError w;
        w.context = "CFC 图";
        w.message = "有两条以上工艺参数落在同一个实例名上（AmbigousInstanceUsage）" +
                    std::string("：按元件次序后者覆盖前者，请给每个盒用不同的实例名");
        r.warnings.push_back(std::move(w));
    }
    for (const auto& e : g.items) {
        if (e.kind != cfc::Box) continue;
        if (e.parameters.empty()) continue;
        if (Trim(e.instance()).empty())
            err(e.id, "盒 \"" + Trim(e.name()) + "\" 带了工艺参数但没有实例名：" +
                      "参数是写进 <实例>.<形参> 的，没有实例名就无处可写");
    }

    // ---- 语句生成：每元件一行（行号 -> 元件 id 是唯一的位置映射表）----
    std::vector<std::string> body;
    std::vector<std::string> bodyOwner;   // 与 body 平行；空 = 无归属（续行/合并行）
    auto addLine = [&](const std::string& line, long owner) {
        if (line.empty()) return;
        body.push_back(line);
        bodyOwner.push_back(owner >= 0 ? std::to_string(owner) : std::string());
    };

    for (size_t ei = 0; ei < g.items.size(); ++ei) {
        const CfcElement& e = g.items[ei];
        switch (e.kind) {
        case cfc::Page:
        case cfc::Comment:
        case cfc::Input:
        case cfc::SourceMark:
            // 不产语句：输入元件与源标号都是"表达式贡献"（对侧
            // CFCInputElement.cs:60-70 的 Statements/Declarations 全为 null）
            break;
        case cfc::SinkMark:
            // 同上：汇标号是别名，取值时由源标号展开（[CE]GfxEdAdapter.cs:1400-1422
            // 的 GetElementConnectedAtInput 也是这么透过去的）
            break;
        case cfc::Output: {
            if (e.inputs.empty()) break;
            const std::string lhs = Trim(e.name());
            if (lhs.empty()) { err(e.id, "输出元件没有名字（赋值目标为空）"); break; }
            const std::string rhs = argExpr(e, 0, /*allowMissing=*/true);
            if (rhs.empty()) {
                // 对侧在这里发的是 {error 'ExpressionExpectedAtTheInputOfTheOutput'}
                // （[CO]CFCOutputElement.cs:73-77）—— 等价于我方直接点名
                err(e.id, "输出元件 \"" + lhs + "\" 的输入脚没有连线");
                break;
            }
            const int sr = e.inputs[0].setReset;
            if (sr == cfc::SrrRef) {
                err(e.id, "REF= 引用赋值本运行时不支持（对侧 3.5.1 之前同样报 "
                          "RefAssignNotSupported）");
                break;
            }
            std::string stmt;
            if (sr == cfc::SrrSet || sr == cfc::SrrReset) {
                // 我方 ST 没有 S=/R=（StLexer 只有 :=），按等价的"条件写入"发，
                // 与 FBD 的置位/复位线圈同一口径
                stmt = "IF " + rhs + " THEN " + lhs + " := " +
                       (sr == cfc::SrrSet ? "TRUE" : "FALSE") + "; END_IF";
            } else {
                // ENO 门控：线来自一个开了 EN/ENO 的盒的**非 0 输出**时，
                // 只有该盒的 ENO 为真才写（[CO]CFCOutputElement.cs:88-97、111-115）
                std::string gate;
                auto cit = byDest.find(e.inputs[0].id);
                if (cit != byDest.end()) {
                    auto sit = pins.find(cit->second->sourcePinId);
                    if (sit != pins.end() && !sit->second.input && sit->second.pinIndex > 0) {
                        const CfcElement& src = g.items[sit->second.elementIndex];
                        if (src.kind == cfc::Box && src.enEno)
                            gate = outputLhs(static_cast<size_t>(sit->second.elementIndex), 0);
                    }
                }
                stmt = lhs + " := " + rhs + ";";
                if (!gate.empty()) stmt = "IF " + gate + " THEN " + stmt + " END_IF";
            }
            addLine(stmt, e.id);
            break;
        }
        case cfc::Box: {
            const std::string name = Trim(e.name());
            if (name.empty()) { err(e.id, "盒没有块名/运算符名"); break; }
            // 实参表：EN/ENO 盒的第 0 脚是 EN，不参与实参（对侧
            // GetArgListExcludingEN，[CO]CFCBoxElement.cs:1907 起的循环起点
            // `i = (EnEno ? 1 : 0)` 同一条规则）
            const size_t firstIn = e.enEno ? 1u : 0u;
            std::vector<std::string> args;
            std::string convProbe;
            const bool builtinOp = CfcFindOperator(name) != nullptr ||
                                   CfcIsConversionName(name, convProbe);
            const StPouSignature* sig = builtinOp ? nullptr : pouSig(name);
            for (size_t i = firstIn; i < e.inputs.size(); ++i) {
                const std::string a = argExpr(e, i, sig != nullptr);
                if (a.empty()) continue;
                if (sig != nullptr) {
                    const std::string formal = Trim(e.inputText(i));
                    // IN_OUT 的实参必须可写：它不是"传值进去"，而是把变量本身交给
                    // 被调方（StLink 的 both 分类：体前拷入、体后拷回），所以
                    // 字面量 / 取反 / 表达式结果都不是合法落点。对侧在 FBD 侧有
                    // RefAssignNeedsLValue 这条判据，CFC 侧靠 InputElement 天然只能
                    // 写标识符 —— 我方引脚文本可以写任意表达式，所以这道检查必须自己做。
                    if (sig != nullptr) {
                        bool formalIsInOut = false;
                        for (const auto& p : sig->inOuts)
                            if (IEq(p.name, formal)) { formalIsInOut = true; break; }
                        const bool pinMarkedInOut = i < e.inputs.size() && e.inputs[i].inOut;
                        if (formalIsInOut != pinMarkedInOut) {
                            err(e.id, "引脚 " + formal + " 的 IN_OUT 标记与被调方接口不符（" +
                                      (formalIsInOut ? std::string("它是 IN_OUT 形参")
                                                     : std::string("它不是 IN_OUT 形参")) + "）");
                        }
                        if (formalIsInOut) {
                            const std::string v = Trim(a);
                            const bool notAssignable =
                                v.empty() || std::isdigit(static_cast<unsigned char>(v[0])) ||
                                v[0] == '\'' || v[0] == '"' || IEq(v, "true") || IEq(v, "false") ||
                                v.compare(0, 4, "NOT(") == 0;
                            if (notAssignable)
                                err(e.id, "IN_OUT 形参 " + formal +
                                          " 的实参必须是可写变量，不能是字面量或表达式结果");
                        }
                    }
                    args.push_back((formal.empty() ? std::string() : formal + " := ") + a);
                } else {
                    args.push_back(a);
                }
            }
            std::string call;
            if (isInstanceBox(e) || e.kindOfCall == cfc::KocSideEffectOnly) {
                // 调用语句：FB 用实例名，副作用调用用块名
                const std::string callee = isInstanceBox(e) ? Trim(e.instance()) : name;
                if (callee.empty()) { err(e.id, "功能块调用缺少实例名"); break; }
                if (isInstanceBox(e) && Trim(e.instance()).empty()) {
                    err(e.id, "功能块 \"" + name + "\" 需要实例名（与 FBD 同一判据）");
                    break;
                }
                call = callee + "(";
                for (size_t k = 0; k < args.size(); ++k) { if (k) call += ", "; call += args[k]; }
                call += ");";
            } else if (builtinOp) {
                if (const CfcOperatorInfo* op = CfcFindOperator(name)) {
                    const size_t minInputs =
                        op->arity < 0 ? 2u : static_cast<size_t>(op->arity);
                    if (args.size() < minInputs) {
                        err(e.id, "运算符盒 \"" + name + "\" 至少需要 " +
                                      std::to_string(minInputs) + " 个有效输入（当前 " +
                                      std::to_string(args.size()) + " 个）");
                        break;
                    }
                    std::string val;
                    if (op->infix) {
                        val = "(" + args[0] + ") " + op->stText + " (" + args[1] + ")";
                        for (size_t k = 2; k < args.size(); ++k)
                            val = "(" + val + ") " + op->stText + " (" + args[k] + ")";
                    } else if (IEq(op->name, "MOVE") || std::string(op->name) == ":=") {
                        val = args[0];
                    } else {
                        val = std::string(op->stText) + "(";
                        for (size_t k = 0; k < args.size(); ++k) {
                            if (k) val += ", ";
                            val += args[k];
                        }
                        val += ")";
                    }
                    // 值产出：每个输出脚各发一行赋值（左值取裸隐式变量名，取反泡只在读取端生效）
                    for (size_t o = 0; o < e.outputs.size(); ++o) {
                        const std::string lhs = outputLhs(ei, o);
                        if (lhs.empty()) break;
                        addLine(lhs + " := " + val + ";", e.id);
                    }
                    call.clear();
                } else {
                    std::string tgt;
                    if (!CfcIsConversionName(name, tgt)) { err(e.id, "未知运算符 \"" + name + "\""); break; }
                    if (args.empty()) { err(e.id, "转换盒 \"" + name + "\" 没有输入"); break; }
                    // 转换按 **X_TO_Y 函数族**发（对侧的转换盒名就是这个形态），
                    // 而不是 REAL(x) 那种类型构造写法 —— 我方 ST 只认函数族，
                    // 见 StChecker 的"不支持的函数"清单尾句。目标类型只用来定隐式变量。
                    const std::string val = name + "(" + args[0] + ")";
                    for (size_t o = 0; o < e.outputs.size(); ++o) {
                        const std::string lhs = outputLhs(ei, o);
                        if (lhs.empty()) break;
                        addLine(lhs + " := " + val + ";", e.id);
                    }
                    call.clear();
                }
            } else if (sig != nullptr) {
                // FUNCTION：结果写隐式变量；无返回值时按调用语句发。
                // 取值输出只允许一路 —— 我方 FUNCTION 的接口就是"返回值 + 形参域"
                // （FbdPinsFromIface 对 isFunction 传空 outputs/inOuts，同一口径）。
                // 多挂的输出脚会被 sourceExpr 造出一个**永不写入**的隐式变量，
                // 表现是"编译过了、读出来永远是 0"，所以这里点名而不是照发。
                const size_t mainOut = e.enEno ? 1u : 0u;   // 开了 EN/ENO 时 0 号脚是 ENO
                if (e.outputs.size() > mainOut + 1)
                    err(e.id, "被调 POU \"" + name + "\" 的盒只能有一个取值输出脚：" +
                              "多出来的脚会读到一个永不写入的中间量。"
                              "要多路输出请改调功能块实例，按 <实例>.<输出> 读回");
                std::string lhs;
                if (sig->kind == StPouKind::Function && mainOut < e.outputs.size())
                    lhs = outputLhs(ei, mainOut);
                std::string c = name + "(";
                for (size_t k = 0; k < args.size(); ++k) { if (k) c += ", "; c += args[k]; }
                c += ")";
                // 交给下面与功能块调用共用的 EN/ENO 包装：自己 addLine 会漏掉
                // "IF EN THEN …" 与 "ENO := EN"（曾经就是这么错的）
                call = lhs.empty() ? (c + ";") : (lhs + " := " + c + ";");
            } else {
                err(e.id, "盒 \"" + name + "\" 既不是运算符，也不在可调用 POU 表里"
                          "（未知功能块类型）");
                break;
            }
            if (!call.empty()) {
                // 内联档（FUNCTION，以及我方编译成合成 FUNCTION POU 的成员体）：参数写在
                // 调用**之前**、每拍生效 —— 对侧这条在 [CO]CFCBoxElement.cs:441-455，
                // KindOfCall 的实例调用分支就是先把每条 `<实例>.<形参> := <值>;` 拼进
                // 同一个语句缓冲、再拼调用，所以 EN 门包住的是"参数 + 调用"整段。
                std::vector<std::string> paramPre;
                if (paramEmission == CfcParamEmission::InlineEachScan && isInstanceBox(e)) {
                    auto pit = inlineParams.find(e.id);
                    if (pit != inlineParams.end()) paramPre = pit->second;
                }
                if (e.enEno) {
                    const std::string en = argExpr(e, 0, false);
                    if (en.empty()) { err(e.id, "盒 \"" + name + "\" 开了 EN/ENO 但 EN 没有来源"); break; }
                    const std::string eno = outputLhs(ei, 0);
                    // 对侧形状：IF <EN> THEN <call> END_IF <ENO> := <EN>;
                    // argExpr 已按 inputs[0].negated 包过取反，eno 左值取裸名、输出取反只在读取端生效
                    std::string s = "IF " + en + " THEN ";
                    for (const std::string& pl : paramPre) s += pl + " ";
                    s += call + " END_IF";
                    if (!eno.empty())
                        s += " " + eno + " := " + en + ";";
                    addLine(s, e.id);
                } else {
                    for (const std::string& pl : paramPre) addLine(pl, e.id);
                    addLine(call, e.id);
                }
            } else if (e.enEno) {
                err(e.id, "EN/ENO 门只对有调用体的盒有意义（运算符盒请先关掉 EN/ENO）");
            }
            break;
        }
        case cfc::Label: {
            // 对侧形状：`lbl:`（[CO]CFCLabelElement.cs:60）
            const std::string nm = Trim(e.name());
            if (nm.empty()) { err(e.id, "标签元件没有名字"); break; }
            addLine(nm + ":", e.id);
            break;
        }
        case cfc::Jump: {
            // 对侧形状：IF <条件> THEN JMP <标签>; END_IF（argExpr 已处理 inputs[0].negated）
            const std::string lbl = Trim(e.name());
            if (lbl.empty()) { err(e.id, "跳转元件缺少目标标签名"); break; }
            const std::string c = argExpr(e, 0, false);
            if (c.empty()) { err(e.id, "跳转元件的输入脚没有条件表达式"); break; }
            addLine("IF " + c + " THEN JMP " + lbl + "; END_IF", e.id);
            break;
        }
        case cfc::Return: {
            const std::string c = argExpr(e, 0, false);
            if (c.empty()) { err(e.id, "返回元件的输入脚没有条件表达式"); break; }
            addLine("IF " + c + " THEN RETURN; END_IF", e.id);
            break;
        }
        case cfc::Selector: {
            // 选择器不发语句（[CO]CFCSelectorElement.cs:66-68 的 Statements 恒为 null），
            // 但校验**不能只在被使用的时候做**：对侧的 PragmaStatements 与是否被消费无关
            // （[CO]CFCSelectorElement.cs:77-100），空着一个没人读的选择器照样要报
            // "输入脚没连线/入边不能取反"，否则用户面对的就是一张看着没问题、
            // 实际写错了的图。
            bool bad = false;
            if (e.inputs.size() != 1) {
                err(e.id, "选择器必须有且仅有一个输入脚（对侧 Min/MaxInputPinCount 都是 1）");
                bad = true;
            }
            if (!bad && e.inputs[0].negated) {
                err(e.id, "选择器的输入脚不能取反（对侧 CannotNegateTheInputOfASelector）");
                bad = true;
            }
            if (!bad && e.inputs.size() == 1 && rawInputExpr(e, 0).empty()) {
                err(e.id, "选择器的输入脚没有连线"
                          "（对侧 ExpressionExpectedAtTheInputOfTheSelector）");
                bad = true;
            }
            if (!bad) {
                for (size_t j = 0; j < e.outputs.size(); ++j)
                    if (Trim(e.outputText(j)).empty())
                        err(e.id, "选择器第 " + std::to_string(j + 1) +
                                  " 输出脚没写成员名（成员访问凑不出 x.<成员>）");
            }
            break;
        }
        case cfc::Composer: {
            const std::string ty = CompositeTypeName(e);
            if (ty.empty()) { err(e.id, "构造器缺少结构体/联合体类型名"); break; }
            if (types != nullptr && types->enums.count(ty) != 0) {
                // 对侧用 {assert(NOT isenumtype(Name), …)} 拦（[CO]CFCComposerElement.cs:80-84），
                // 我方没有这条 pragma 通道，就在编译期直接点名，判据等价
                err(e.id, "构造器不支持枚举类型 \"" + ty + "\"（对侧 ComposerNotSupportedForEnums）");
                break;
            }
            if (!e.outputs.empty() && e.outputs[0].negated)
                err(e.id, "构造器的输出脚不能取反（对侧 CannotNegateTheOutputOfAComposer）");
            const std::string imp = outputLhs(ei, 0);
            if (imp.empty()) break;
            for (size_t i = 0; i < e.inputs.size(); ++i) {
                const std::string member = Trim(e.inputText(i));
                const std::string v = rawInputExpr(e, i);
                if (v.empty()) continue;   // 未接线的成员不写：留着类型的缺省值
                if (member.empty()) {
                    err(e.id, "构造器第 " + std::to_string(i + 1) +
                              " 输入脚没写成员名（写不出 <变量>.<成员>）");
                    continue;
                }
                addLine(imp + "." + member + " := " +
                            (e.inputs[i].negated ? "NOT(" + v + ")" : v) + ";",
                        e.id);
            }
            break;
        }
        }
    }

    if (!r.errors.empty()) return r;

    // 复位期一次性档的守卫块。对侧不写守卫：它把隐藏方法的返回值喂给声明初值
    // （[CO]CFCBoxElement.cs:944-966 的 `{attribute 'hide'} __bInitParameters_<POU> : BOOL
    //  := __InitializeParameters_<POU>();`），靠"声明初值只在复位期执行"达到同样效果。
    // 我方 ST 的声明初值不接受函数调用 ⇒ 换成同效的一次性守卫：标志位声明出来是假，
    // 复位后第一拍执行一次并置真，之后在线改这些形参槽留得住（观测行为与对侧一致）。
    std::vector<std::pair<long, std::string>> prelude;   // (元件 id, 行)；id<0 = 无归属
    const bool initGuard = paramEmission == CfcParamEmission::InitOncePerReset &&
                           !valueParams.empty();
    if (initGuard) {
        const std::string flag = CfcParameterInitVariableName(pouName);
        prelude.emplace_back(-1, "IF NOT " + flag + " THEN");
        prelude.emplace_back(-1, flag + " := TRUE;");
        for (const auto& p : valueParams) prelude.push_back(p);
        prelude.emplace_back(-1, "END_IF");
    }

    if (body.empty() && prelude.empty()) {
        // 空图：发一条空 POU 体。这里不报错是因为"新建 CFC POU 还没画东西"
        // 是正常状态，编辑期由编辑器提示，编译期给一个可下载的空产物。
        std::vector<std::string> ext2 = externalVars;
        StEngine st;
        StCompileResult cr = st.Compile(pouName,
                                        "PROGRAM " + pouName + "\nEND_PROGRAM\n",
                                        ext2, types, catalog, nullptr, externalDecls);
        r.ok = cr.ok;
        r.ops = cr.ops;
        r.generatedSt = "PROGRAM " + pouName + "\nEND_PROGRAM\n";
        for (const auto& e : cr.errors) {
            CfcError ce;
            ce.context = "CFC 图";
            ce.message = "ST(" + std::to_string(e.line) + ":" + std::to_string(e.col) +
                         "): " + e.message;
            r.errors.push_back(std::move(ce));
        }
        return r;
    }

    // ---- 组装文本：头 + 隐式变量声明 + 体 ----
    std::string declBlock;
    int declLines = 0;
    for (long pinId : impVarOrder) {
        const std::string t = impVarTypes[pinId];
        if (t.empty()) continue;   // 已在这之前报过类型错误
        // {attribute 'hide'} 我方解析器会原样吞掉（StParser::ConsumePragmas 只认
        // retain/persistent/constant），写在这里是为了让"生成的 ST"读起来与
        // CODESYS 同形，并作为 hide 语义的落点标记。
        declBlock += "  {attribute 'hide'}\n  " + CfcImplicitVarName(pouName, pinId) +
                     " : " + t + ";\n";
        declLines += 2;
        r.implicitVars.emplace_back(CfcImplicitVarName(pouName, pinId), t);
    }
    if (initGuard) {
        // 守卫用的标志位与隐式网变量同一本账（hide 通道）：工程声明表看不到它，
        // 但在线监视寻址得到。名字照对侧拼法（[CO]Common.cs:55 ST_PARAMETERVARIABLE）。
        const std::string flag = CfcParameterInitVariableName(pouName);
        declBlock += "  {attribute 'hide'}\n  " + flag + " : BOOL;\n";
        declLines += 2;
        r.implicitVars.emplace_back(flag, "BOOL");
    }
    std::string src = "PROGRAM " + pouName + "\n";
    if (!declBlock.empty()) src += "VAR\n" + declBlock + "END_VAR\n";
    for (const auto& pl : prelude) src += pl.second + "\n";
    for (size_t i = 0; i < body.size(); ++i) src += body[i] + "\n";
    src += "END_PROGRAM\n";
    r.generatedSt = src;

    // 体里第 i 行的绝对行号：PROGRAM(1) [VAR + 声明 + END_VAR] 之后从下一行起
    const int bodyStart = 1 + (declBlock.empty() ? 0 : 1 + declLines + 1) + 1;
    // 两张表分开：**诊断**定位要认守卫里的参数行（那条表达式写错了得点亮宿主盒，
    // 对侧靠语句里的 `{p <元件 id>}` 做同一件事），**断点/单步区间**不认 —— 守卫只在
    // 复位后首拍执行，把参数行算进元件区间会让断点落在"永远停不住"的那枚 op 上
    // （与 FBD/SFC 把纯源节点排除出区间表是同一条理由）。
    std::map<int, std::string> lineToElement;
    std::map<int, std::string> spanLineToElement;
    for (size_t i = 0; i < prelude.size(); ++i)
        if (prelude[i].first >= 0)
            lineToElement[bodyStart + static_cast<int>(i)] = std::to_string(prelude[i].first);
    for (size_t i = 0; i < body.size(); ++i)
        if (!bodyOwner[i].empty()) {
            const int ln = bodyStart + static_cast<int>(prelude.size()) + static_cast<int>(i);
            lineToElement[ln] = bodyOwner[i];
            spanLineToElement[ln] = bodyOwner[i];
        }

    StEngine st;
    StCompileResult cr = st.Compile(pouName, src, externalVars, types, catalog,
                                    nullptr, externalDecls);
    for (const auto& e : cr.errors) {
        CfcError ce;
        auto it = lineToElement.find(e.line);
        ce.element = it == lineToElement.end() ? std::string() : it->second;
        ce.context = ce.element.empty() ? "CFC 图" : "元件 " + ce.element;
        ce.message = "ST(" + std::to_string(e.line) + ":" + std::to_string(e.col) +
                     "): " + e.message;
        r.errors.push_back(std::move(ce));
    }
    if (!cr.ok) return r;
    r.ok = true;
    r.ops = std::move(cr.ops);

    // 元件 -> ops 区间：opLines 给每个 Op 的源行，行号反查元件，取首尾。
    // 与 FBD/SFC 同一契约（编译期下标，ExpandStCalls 后由宿主重算）。
    std::map<std::string, std::pair<int, int>> spans;
    for (size_t k = 0; k < r.ops.size(); ++k) {
        const int line = k < cr.opLines.size() ? cr.opLines[k] : -1;
        auto it = spanLineToElement.find(line);
        if (it == spanLineToElement.end()) continue;
        auto& sp = spans[it->second];
        if (sp.second == 0) sp.first = static_cast<int>(k);
        sp.second = static_cast<int>(k + 1);
    }
    for (const auto& e : g.items) {
        if (e.kind == cfc::Page || e.kind == cfc::Comment) continue;
        auto it = spans.find(std::to_string(e.id));
        if (it == spans.end()) continue;
        CfcElementSpan s;
        s.element = it->first;
        s.firstOp = it->second.first;
        s.lastOp = it->second.second;
        r.elementSpans.push_back(std::move(s));
    }
    return r;
}

} // namespace ladderapp
