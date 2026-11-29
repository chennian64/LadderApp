// ieccore：FBD 编译器实现。
// 拓扑排序决定求值顺序；每个块的输出落在内部临时变量（$f_<pou>_<node>_q[.n]），
// "out" 节点把输入值写到目标变量。布尔语义通过 3-Op 归一化（0/1）保证。
#include "ladderapp/iec/FbdCompiler.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/common/TimeText.hpp"

namespace ladderapp {

namespace {

// 常量节点的**时长字面量**（画布上的 "T#2s"，见 FbdNode::litText）→ 毫秒。
// FBD 内部定时器的 PT 与运行期的 TIME 同口径（毫秒，见 IecLib 的 TON 声明），
// 所以这里直接给出毫秒值；解析口径与 ST/IL/梯形图共用 common/TimeText 那一份。
// 失败时给出原文里的错因（写错的字面量要当场点名，不能静默当 0ms 计时）。
bool ConstLitMs(const FbdNode& n, long long* ms, std::string* why) {
    std::string e;
    if (ladderapp::ParseTimeText(ladderapp::TimeKind::Time, n.litText, ms, &e)) return true;
    if (why != nullptr) *why = e;
    return false;
}

constexpr int kSetBit = 1, kClearBit = 2;
constexpr int kVarToLit = 4, kVarToVar = 5;
constexpr int kInc = 6;
constexpr int kAdd = 7, kSub = 8, kMul = 9, kDiv = 10;
constexpr int kAnd = 24, kOr = 25, kXor = 26, kNot = 27, kMod = 28;
constexpr int kIfBitSet = 50, kIfBitClear = 51, kIfLesLit = 52, kIfEqVar = 53,
              kIfGrtVar = 54;
constexpr int kElse = 60, kEndIf = 61;
constexpr int kEndOfProgram = 255;
constexpr int kStCall = 114;    // ir::OP_ST_CALL（与 LD/ST/IL 同形的调用描述行）
constexpr int kTimeNow = 184;   // ir::OP_TIME_NOW：vars[n1] := 逻辑时钟 ms
// 浮点 Op 变体（ir::OP_F*）：类型分派在编译期完成，解释器不做隐式提升。
// 整型操作数喂进浮点 Op 时由 GetReal 加宽读（与 LD 的"整型→实型可隐式加宽"同口径）。
constexpr int kVarToReal = 130;   // ir::OP_SET_VAR_TO_REAL：vars[n1] := 实型字面量
constexpr int kFAdd = 131, kFSub = 132, kFMul = 133, kFDiv = 134;
constexpr int kFVarToVar = 138;   // ir::OP_FVAR_TO_VAR：vars[n1] := (double)vars[n2]
constexpr int kIfFLesLit = 57;    // ir::OP_IF_FVAR_LES_LITERAL（浮点 < 实型字面量）
constexpr int kIfFEqVar = 58;     // ir::OP_IF_FVAR_EQUALS_VARIABLE（浮点 ==）
constexpr int kFIfGrtVar = 59;    // ir::OP_IF_FVAR_GRT_VARIABLE（浮点 >；MIN/MAX 用）

bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}

// The real-type test for declaration text lives in FbdModel (shared): the
// editor's "pin modifier" menu disable-state and this file's real-channel
// selection must judge the very same thing.

// 操作数的实型判定，三态（与 LD 的 IntCodeBuilder::OperandKind 同构）：
// Real = 确定的实型（声明 REAL/LREAL 或实型字面量）；Int = 确定的非实型；
// Unknown = 查不到类型 —— 按整数路径走，产物与本功能引入前逐字节相同。
enum class OpndKind { Int, Real, Unknown };

// 聚合类型按**类型文本**识别：不是所有宿主都会给签名填 StParamInfo::agg（非 ST
// FB 的接口只从变量表派生，agg 恒 0），这里兜底认确定的形状——"ARRAY" 后跟
// 空格/'['（ARRAY [1..3] OF INT / ARRAY[1..3] OF INT）与 "STRUCT" 内嵌声明。
// 命名结构类型（AXIS_REF 等）与自定义名形状相同，按子串猜会把 "OLDSTRUCTX"
// 这类合法名误拦，所以文本判据不猜——它们由签名自带的 agg 判（见 EmitPouBlock）。
bool IsAggTypeText(const std::string& t) {
    auto ci = [&](char c) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    };
    // 就地改写用于比较的副本，所以不能是 const（const 串的 begin() 是
    // const_iterator，transform 往里写编译都过不去）
    std::string up5 = t.substr(0, 5);
    std::transform(up5.begin(), up5.end(), up5.begin(), ci);
    if (up5 == "array" && t.size() > 5 && (t[5] == ' ' || t[5] == '[')) return true;
    std::string up6 = t.substr(0, 6);
    std::transform(up6.begin(), up6.end(), up6.begin(), ci);
    return up6 == "struct";
}

// POU 块的引脚表：块节点的 blockType 命中 catalog 里的 FB/FUNCTION 时用。
// 规则本体在 FbdModel::FbdPinsFromIface（编辑器画布也调它，两边不许各算一套）。
FbdPouPins PinsOf(const StPouSignature& s) {
    std::vector<std::string> in, out, inOut;
    std::string ret;
    if (s.kind == StPouKind::Function) {
        for (const auto& d : s.varDecls) {
            if (IEquals(d.name, "EN") || IEquals(d.name, "ENO")) continue;
            in.push_back(d.name);
        }
        ret = s.retVar;
    } else {
        for (const auto& d : s.inputs) in.push_back(d.name);
        for (const auto& d : s.outputs) out.push_back(d.name);
        for (const auto& d : s.inOuts) inOut.push_back(d.name);
    }
    return FbdPinsFromIface(in, out, inOut, ret, s.kind == StPouKind::Function);
}

} // namespace

FbdCompileResult FbdCompiler::Compile(const std::string& pouName, const FbdGraph& graph,
                                      const std::vector<std::string>& externalVars,
                                      const StPouCatalog* catalog,
                                      const std::vector<std::pair<std::string, std::string>>* typedVars,
                                      const std::vector<std::pair<std::string, std::string>>* ownerVars,
                                      const std::string& selfPrefix) {
    FbdCompileResult r;
    const FbdGraph& g = graph;

    // 块的"引脚数/引脚名"取数：内建块走块库，POU 块走 catalog 签名。
    // 三条校验（块类型未知、引脚号越界、实例名唯一）都过这一层，POU 块才能和
    // 内建块在同一套判据下被检查，而不是另开一条容易漏的路径。
    auto pouSig = [&](const std::string& type) -> const StPouSignature* {
        if (catalog == nullptr || type.empty()) return nullptr;
        for (const auto& s : *catalog) {
            if (!IEquals(s.name, type.c_str())) continue;
            // INTERFACE 不是可调用块（只有方法签名、没有实现，不产码）：这里当作
            // "不存在"，让块校验落到"未知功能块类型…（也不是工程里可调用的
            // FB/FUNCTION）"那条点名错误上。放它过去就会按 FB 发一条指向空体的调用，
            // 编辑期看不出问题、装载期才以"未定义的 POU"暴露，文案还对不上。
            if (s.kind == StPouKind::Interface) return nullptr;
            return &s;
        }
        return nullptr;
    };
    auto isPouBlock = [&](const std::string& type) { return pouSig(type) != nullptr; };
    // Effective pin count of a node (extra input pins and EN/ENO included).
    // Single source for both the edge-number validation and the emission --
    // computing this twice is how "compiles but the canvas drew it differently"
    // bugs are born. Layout: inputs = [lib pins][extra][EN], outputs =
    // [lib pins][ENO].
    auto nodePinCount = [&](const FbdNode& n, bool inputSide) -> int {
        if (const FbdBlockInfo* b = FbdFindBlock(n.blockType)) {
            const int base = inputSide ? b->inputs : b->outputs;
            const int extra =
                inputSide ? std::max(0, n.extraInputs) : 0;   // extra pins live on the input side
            return base + extra + (n.hasEn ? 1 : 0);
        }
        if (const StPouSignature* s = pouSig(n.blockType)) {
            const FbdPouPins p = PinsOf(*s);
            return static_cast<int>(inputSide ? p.in.size() : p.out.size());
        }
        return 0;
    };

    auto err = [&](const std::string& nodeId, const std::string& msg) {
        r.errors.push_back({nodeId, msg});
    };
    std::unordered_map<std::string, const FbdNode*> nodeIndex;
    nodeIndex.reserve(g.nodes.size());
    for (const auto& n : g.nodes) nodeIndex.emplace(n.id, &n);
    auto nodeById = [&](const std::string& id) -> const FbdNode* {
        auto it = nodeIndex.find(id);
        return it == nodeIndex.end() ? nullptr : it->second;
    };
    auto outTemp = [&](const std::string& id, int pin) -> std::string {
        return "$f_" + pouName + "_" + id +
               (pin == 0 ? std::string("_q") : "_q" + std::to_string(pin + 1));
    };
    auto inTemp = [&](const std::string& id, int pin) -> std::string {
        return "$f_" + pouName + "_" + id + "_i" + std::to_string(pin);
    };

    // 可见变量表（严格模式的判据）：与 IL 的 IlContext 同一口径 —— 表里没有的名字
    // 点名，而不是编成一条指向不存在槽位的 Op。解释器是"读即建 0"，所以拼错的变量
    // 名过去在 FBD 里既不报错也没人发现（审计 §3 的 [半成品]、§7-C8 同族）。
    std::set<std::string> known;
    for (const auto& v : externalVars) {
        std::string low;
        for (unsigned char ch : v) low += static_cast<char>(std::tolower(ch));
        known.insert(low);
    }
    // 宿主变量（动作/访问器体）：加入可见表，严格校验放行；与本 POU 局部同名时
    // 局部优先（known 里已有，不再占 ownerSlot_）。
    std::set<std::string> ownerSlot;
    if (ownerVars != nullptr) {
        for (const auto& [n, t] : *ownerVars) {
            std::string low;
            for (unsigned char ch : n) low += static_cast<char>(std::tolower(ch));
            if (known.insert(low).second) ownerSlot.insert(low);
        }
    }
    const bool strict = !externalVars.empty() || !ownerSlot.empty();
    auto nameVisible = [&](const std::string& name) {
        if (!name.empty() && name[0] == '%') return true;   // 直接寻址：住在字节映像里
        // 成员/下标链（s.x、a[1]）：提取首段基名校验可见性，拦截拼错基名的变量
        const size_t sep = name.find_first_of(".[");
        const std::string base = sep == std::string::npos ? name : name.substr(0, sep);
        std::string low;
        for (unsigned char ch : base) low += static_cast<char>(std::tolower(ch));
        return known.count(low) > 0;
    };
    // 槽名改写：裸宿主名 / 以宿主名为首段的链 → selfPrefix 前缀（StLink 折回实例槽）。
    auto slotOf = [&](const std::string& label) -> std::string {
        if (label.empty() || label[0] == '%' || ownerSlot.empty()) return label;
        const size_t sep = label.find_first_of(".[");
        const std::string first =
            sep == std::string::npos ? label : label.substr(0, sep);
        std::string low;
        for (unsigned char ch : first) low += static_cast<char>(std::tolower(ch));
        if (!ownerSlot.count(low)) return label;
        return selfPrefix + "_" + label;
    };

    // 操作数实型判定（取数侧）：带类型的声明表是唯一依据，查不到 = Unknown。
    // 直接寻址（%MD0…）与成员/下标链（s.x、a[1]）不判：前者住字节映像，后者手上
    // 没有成员类型表 —— 按整数路径走，与 LD 的"不猜"同一条路。
    auto declKind = [&](const std::string& name) -> OpndKind {
        if (typedVars == nullptr || name.empty()) return OpndKind::Unknown;
        if (name[0] == '%') return OpndKind::Unknown;
        if (name.find('.') != std::string::npos ||
            name.find('[') != std::string::npos) return OpndKind::Unknown;
        for (const auto& [n, t] : *typedVars) {
            if (IEquals(name, n.c_str()))
                return FbdIsRealTypeText(t) ? OpndKind::Real : OpndKind::Int;
        }
        return OpndKind::Unknown;
    };

    // POU 块指定输出引脚的实型性：FUNCTION 看返回类型，FB 看 outputs/inOuts 的声明。
    auto pouOutIsReal = [&](const StPouSignature& s, int pin) -> bool {
        const FbdPouPins pins = PinsOf(s);
        if (pin < 0 || static_cast<size_t>(pin) >= pins.out.size()) return false;
        if (s.kind == StPouKind::Function)
            return !s.retVar.empty() && FbdIsRealTypeText(s.retType);
        const std::string& nm = pins.out[static_cast<size_t>(pin)];
        for (const auto& d : s.outputs)
            if (IEquals(nm, d.name.c_str())) return FbdIsRealTypeText(d.type);
        for (const auto& d : s.inOuts)
            if (IEquals(nm, d.name.c_str())) return FbdIsRealTypeText(d.type);
        return false;
    };

    // ---- 校验 ----
    std::set<std::string> ids;
    for (const auto& n : g.nodes) {
        if (n.id.empty()) { err("", "节点缺少 id"); continue; }
        if (!ids.insert(n.id).second) { err(n.id, "重复节点 id '" + n.id + "'"); continue; }
        if (n.kind == "block") {
            // 内建块库 或 catalog 里的 FB/FUNCTION —— 都不是才报错。
            if (FbdFindBlock(n.blockType) == nullptr && !isPouBlock(n.blockType)) {
                err(n.id, "未知功能块类型 '" + n.blockType +
                          "'（也不是工程里可调用的 FB/FUNCTION）");
            } else {
                // Pin-layout flags: extensible inputs and EN/ENO are built-in
                // block features only (POU blocks own their EN via the callee
                // interface); a pin nobody could ever wire is an error, not a
                // silent no-op.
                const bool builtin = FbdFindBlock(n.blockType) != nullptr;
                if (n.extraInputs < 0)
                    err(n.id, "扩展输入脚数不能为负（extraInputs=" +
                                  std::to_string(n.extraInputs) + "）");
                else if (n.extraInputs > 0 &&
                         !(builtin && FbdBlockExtensible(n.blockType)))
                    err(n.id, "该块类型不支持扩展输入脚（仅 AND/OR/XOR/ADD/MUL 可加脚）");
                if (n.hasEn && !builtin)
                    err(n.id, "EN/ENO 装载只支持内建块（POU 块的 EN 由被调 POU 的"
                              "接口声明）");
            }
        } else if (n.kind == "var" || n.kind == "out") {
            if (n.label.empty())
                err(n.id, n.kind == "var" ? "变量节点未命名" : "输出节点未命名");
            else if (strict && !nameVisible(n.label))
                err(n.id, "节点 '" + n.label + "' 引用了本 POU 看不见的变量：FBD 的变量名"
                          "必须来自 POU 接口 / 工程全局 / IO 位 / 轴状态（拼错不再凭空"
                          "建一个 0 值槽）");
        } else if (n.kind == "const") {
            // value 即数据，无需校验
        } else {
            err(n.id, "未知节点类型 '" + n.kind + "'");
        }
    }
    // 定时器/计数器/边沿实例名唯一（内部状态变量按实例名派生）
    std::map<std::string, std::string> instOwner;  // 实例名 -> 节点 id
    for (const auto& n : g.nodes) {
        if (n.kind != "block") continue;
        const FbdBlockInfo* b = FbdFindBlock(n.blockType);
        const StPouSignature* sig = b == nullptr ? pouSig(n.blockType) : nullptr;
        if (b == nullptr && sig == nullptr) continue;
        // POU 块里的 FUNCTION_BLOCK 同样按实例名持有跨周期状态（<实例>_<成员>），
        // 所以与 TON/CTU 一样要求实例名非空且唯一。
        const bool hasState =
            (b != nullptr &&
             (b->type == std::string("TON") || b->type == std::string("TOF") ||
              b->type == std::string("CTU") || b->type == std::string("CTD") ||
              b->type == std::string("R_TRIG") || b->type == std::string("F_TRIG"))) ||
            (sig != nullptr && sig->kind != StPouKind::Function);
        if (!hasState) continue;
        if (n.label.empty()) {
            err(n.id, n.blockType + " 实例名不能为空");
            continue;
        }
        std::string lowLabel;
        lowLabel.reserve(n.label.size());
        for (unsigned char ch : n.label)
            lowLabel += static_cast<char>(std::tolower(ch));
        auto it = instOwner.find(lowLabel);
        if (it != instOwner.end()) {
            err(n.id, "重复实例名 '" + n.label + "'（已由节点 " + it->second + " 使用）");
        } else {
            instOwner[lowLabel] = n.id;
        }
    }

    // 输入引脚唯一驱动 + 引脚号范围
    std::map<std::pair<std::string, int>, const FbdEdge*> inEdge;  // (to,toPin)->edge
    for (const auto& e : g.edges) {
        auto key = std::make_pair(e.to, e.toPin);
        if (inEdge.count(key)) {
            err(e.to, "节点 " + e.to + " 的输入引脚 " + std::to_string(e.toPin) +
                          " 被多条连线驱动");
            continue;
        }
        const FbdNode* src = nodeById(e.from);
        const FbdNode* dst = nodeById(e.to);
        if (src == nullptr || dst == nullptr) {
            err(src == nullptr ? e.from : e.to, "连线引用不存在的节点");
            continue;
        }
        if (src->kind == "block") {
            if (e.fromPin < 0 || e.fromPin >= nodePinCount(*src, false)) {
                err(src->id, "输出引脚号越界 " + std::to_string(e.fromPin));
                continue;
            }
        } else if (src->kind != "var" && src->kind != "const") {
            err(src->id, "该节点类型不能作为连线源");
            continue;
        }
        if (dst->kind == "block") {
            if (e.toPin < 0 || e.toPin >= nodePinCount(*dst, true)) {
                err(dst->id, "输入引脚号越界 " + std::to_string(e.toPin));
                continue;
            }
        } else if (dst->kind == "out") {
            if (e.toPin != 0) {
                err(dst->id, "输出节点只有 1 个输入引脚");
                continue;
            }
        } else {
            err(dst->id, "该节点类型不能作为连线目标");
            continue;
        }
        // Pin-modifier syntax check (name list shared with the editor menu via
        // FbdValidMod). The edge is still registered below on purpose: the
        // modifier is broken, not the wire, so we must not cascade a second
        // "pin not connected" error on top of this one.
        if (!FbdValidMod(e.mod)) {
            err(e.to, "非法引脚修饰 '" + e.mod +
                          "'（合法值：N 取反 / S 置位 / R 复位 / P 上升沿 / F 下降沿）");
        } else {
            const std::string emod = FbdCanonMod(e.mod);
            // S/R is "conditionally write the target" -- it only exists on out
            // assignment nodes (IEC set/reset coil semantics).
            if ((emod == "S" || emod == "R") && dst->kind != "out")
                err(e.to, "S/R 修饰只能作用于输出赋值节点（out）：对功能块输入引脚"
                          "没有对应语义");
        }
        inEdge[key] = &e;
    }

    // ---- 拓扑排序（仅 block/out 依赖其它节点）----
    std::unordered_map<std::string, std::vector<const FbdNode*>> deps;
    deps.reserve(g.nodes.size());
    for (const auto& e : g.edges) {
        const FbdNode* src = nodeById(e.from);
        if (src && (src->kind == "block" || src->kind == "out"))
            deps[e.to].push_back(src);
    }
    std::unordered_map<std::string, int> state;  // 0 未访问 1 访问中 2 完成
    state.reserve(g.nodes.size());
    std::vector<const FbdNode*> order;
    bool cycle = false;
    std::string cycleNode;
    std::function<void(const FbdNode*)> visit = [&](const FbdNode* n) {
        if (cycle || n == nullptr) return;
        int& s = state[n->id];
        if (s == 2) return;
        if (s == 1) { cycle = true; cycleNode = n->id; return; }
        s = 1;
        auto dit = deps.find(n->id);
        if (dit != deps.end()) {
            for (const FbdNode* src : dit->second) {
                visit(src);
                if (cycle) return;
            }
        }
        s = 2;
        order.push_back(n);
    };
    for (const auto& n : g.nodes)
        if (n.kind == "block" || n.kind == "out") visit(&n);
    if (cycle) {
        r.errors.push_back({cycleNode, "存在反馈环（FBD 不允许组合环，请改用 SFC/ST）"});
        return r;
    }
    // visit 为后序（依赖先入序），order 已是 源->汇 的拓扑序

    // ---- Main-output realness (the emitter's source-side typing) ----
    // The propagation (arithmetic follows its wired inputs, MOVE follows its
    // source, POU blocks their signature, everything else is int/bit) lives in
    // FbdModel: the editor's pin-modifier menu computes the very same table to
    // disable entries this emission would reject -- one rule, two consumers.
    // The compiler needs it for source-side typing: ADD(REAL, x)'s output temp
    // is a real slot, and an unaware downstream MUL would read it through the
    // integer view (GetVar truncation), losing the fraction in chain two.
    const FbdRealness realness = FbdComputeRealness(
        g, [&](const std::string& nm) { return declKind(nm) == OpndKind::Real; },
        [&](const std::string& t, int pin) {
            const StPouSignature* s = pouSig(t);
            return s != nullptr && pouOutIsReal(*s, pin);
        });
    auto sourceKind = [&](const FbdNode& src, int outPin) -> OpndKind {
        if (src.kind == "var") return declKind(src.label);
        if (src.kind == "const") return src.isReal ? OpndKind::Real : OpndKind::Int;
        if (src.kind == "block") {
            const std::string key =
                outPin == 0 ? src.id : src.id + "#" + std::to_string(outPin);
            auto it = realness.outReal.find(key);
            return (it != realness.outReal.end() && it->second) ? OpndKind::Real
                                                               : OpndKind::Int;
        }
        return OpndKind::Unknown;   // out 节点不能作源（校验已拦）
    };
    auto inputKind = [&](const FbdNode& n, int pin) -> OpndKind {
        auto it = inEdge.find({n.id, pin});
        if (it == inEdge.end()) return OpndKind::Unknown;
        const FbdNode* src = nodeById(it->second->from);
        if (src == nullptr) return OpndKind::Unknown;
        return sourceKind(*src, it->second->fromPin);
    };

    // ---- 发射 ----
    std::vector<IrOp>& ops = r.ops;
    auto Emit = [&](int op, const std::string& n1 = "", const std::string& n2 = "",
                    const std::string& n3 = "", long long lit = 0) {
        IrOp o;
        o.op = op;
        o.name1 = n1;
        o.name2 = n2;
        o.name3 = n3;
        o.literal = lit;
        ops.push_back(std::move(o));
    };

    // 系统常量（每周期刷新，跨 POU 共享同一名字，幂等）
    Emit(kVarToLit, "$sys_1000", "", "", 1000);
    Emit(kVarToLit, "$sys_1", "", "", 1);
    Emit(kVarToLit, "$sys_0", "", "", 0);

    // $sys_cycleUs = **本 POU 本次与上次被调用的真实间隔**（μs），由解释器逻辑时钟
    // 现算，不再用编译期写死的 ethercat.cycleUs。
    // 原来的常量做法在两种配置下算错：① 有任务表时，解释器的基周期是**最快任务**的
    // 间隔（RuntimeEngine::BasePeriodUs + 2329 行的 SetCycleTimeUs），而挂在更慢
    // 任务上的 FBD POU 每 N 拍才跑一次，"每拍加一个基周期"会让定时器按 N 倍速跑；
    // ② 即使没有任务表，ethercat.cycleUs 也未必等于实际扫描周期（见 RuntimeEngine
    // 815 行那段"基周期取最快任务周期（工程扫描周期 … 不同）"的告警）。
    // 改成取差分后，累加的 Δ 之和恒等于真实经过时间，量化误差不累积 —— 这正是
    // SfcCompiler 早就改用 OP_TIME_NOW 的同一条理由（见该文件 295-300 行注释）。
    // 首拍用 _dtinit 标志把 prev 对齐到当前时刻，避免把"从开机到首拍"的总时长
    // 当成一拍累加进去。
    // 这几个是**跨周期状态**，不能像上面那批常量那样跨 POU 共用名字：共用的话
    // A 段写完 prev、B 段紧接着再算一次差分就只剩两段之间的零头，下一拍 A 拿到的
    // Δ 会小于一个真实周期。故一律带 pouName 前缀。
    const std::string dNow = "$sys_" + pouName + "_nowms";
    const std::string dPrev = "$sys_" + pouName + "_prevms";
    const std::string dDt = "$sys_" + pouName + "_dtms";
    const std::string dInit = "$sys_" + pouName + "_dtinit";
    const std::string dUs = "$sys_" + pouName + "_cycleUs";
    Emit(kTimeNow, dNow);
    Emit(kIfBitClear, dInit);
        Emit(kVarToVar, dPrev, dNow);
        Emit(kSetBit, dInit);
    Emit(kEndIf);
    Emit(kSub, dDt, dNow, dPrev);
    Emit(kMul, dUs, dDt, "$sys_1000");   // ms -> μs
    Emit(kVarToVar, dPrev, dNow);

    std::set<std::string> emittedConsts;
    // 预扫描所有常量节点并在无条件顶层物化：若常量同时喂给带 EN 门控的块和其它块，
    // 按需物化会把初始化指令放进 IF EN 内，导致 EN 为假时下游读到未初始化的 0。
    for (const auto& cn : g.nodes) {
        if (cn.kind != "const") continue;
        std::string t = "$f_" + pouName + "_" + cn.id + "_c";
        if (!emittedConsts.insert(t).second) continue;
        if (cn.isReal) {
            Emit(kVarToReal, t);
            ops.back().literal = IrValue::FromReal(cn.realValue);
        } else {
            long long v = cn.value;
            if (!cn.litText.empty()) {
                std::string why;
                if (!ConstLitMs(cn, &v, &why))
                    err(cn.id, "常量 '" + cn.litText + "' 不是合法时长：" + why);
            }
            Emit(kVarToLit, t, "", "", v);
        }
    }

    // 跨周期状态槽登记：解释器"读即建 0"，但**没人能从外面看到它们**（编辑器
    // 调试面板列的是运行期槽，能看到；OPC UA / Modbus 侧按 VisibleVarDecls 枚举，
    // 那是工程声明表，收不到这些编译期派生名）。把名字+类型报给宿主登记，
    // 定时器的累计时间/计数器的当前值才对外可读可强制。
    std::set<std::string> declaredState;
    auto DeclareState = [&](const std::string& name, const char* type) {
        if (!declaredState.insert(name).second) return;
        r.stateVars.emplace_back(name, type);
    };

    // Boolean normalization: nb := 0; IF x; nb := 1; END_IF
    auto NormBool = [&](const std::string& x) -> std::string {
        std::string nb = "$f_" + pouName + "_" + x + "_b";
        // x may be a temp name; derive the normalized name directly (unique
        // within one cycle)
        Emit(kVarToLit, nb, "", "", 0);
        Emit(kIfBitSet, x);
        Emit(kVarToLit, nb, "", "", 1);
        Emit(kEndIf);
        return nb;
    };

    // Raw input value (no pin modifier): no edge -> error (empty string);
    // const -> materialized into a temp. Modifier wrapping is the single
    // choke point in InputRef right below.
    auto RawInputRef = [&](const FbdNode& n, int pin) -> std::string {
        auto it = inEdge.find({n.id, pin});
        if (it == inEdge.end()) {
            err(n.id, "输入引脚 " + std::to_string(pin) + " 未连线");
            return {};
        }
        const FbdNode* src = nodeById(it->second->from);
        if (src == nullptr) {
            err(n.id, "连线源节点不存在");
            return {};
        }
        if (src->kind == "var") return slotOf(src->label);
        if (src->kind == "block") return outTemp(src->id, it->second->fromPin);
        if (src->kind == "const") {
            std::string t = "$f_" + pouName + "_" + src->id + "_c";
            if (emittedConsts.insert(t).second) {
                // 实型字面量物化成实型槽（Op 130 + real 字面量）：整数 Op 绝不能
                // 写实型常量 —— 常量槽被按整数读，小数部分静默丢。
                if (src->isReal) {
                    Emit(kVarToReal, t);
                    ops.back().literal = IrValue::FromReal(src->realValue);
                } else {
                    // 时长字面量（T#2s）按毫秒物化：TIME 形参（PT 等）要的就是这个值，
                    // 与 value 那条路同一个槽，下游不用关心常量是哪种写法
                    long long v = src->value;
                    if (!src->litText.empty()) {
                        std::string why;
                        if (!ConstLitMs(*src, &v, &why))
                            err(src->id, "常量 '" + src->litText + "' 不是合法时长：" + why);
                    }
                    Emit(kVarToLit, t, "", "", v);
                }
            }
            return t;
        }
        err(n.id, "连线源节点类型无效");
        return {};
    };

    // Modifier-wrapped input read -- the single point every input value goes
    // through. N = logical negation (OP_NOT tests truthiness on its own).
    // P/F = edge detection with a declared per-pin state slot; the result is
    // resolved once per (to,pin) because the detect-then-update sequence must
    // not run twice (a second run would always see the fresh prev).
    // S/R is NOT handled here: it means "conditionally write the target" and
    // only exists on out nodes (see the out branch in the emission loop).
    std::map<std::string, std::string> modResolved;
    auto InputRef = [&](const FbdNode& n, int pin) -> std::string {
        auto it = inEdge.find({n.id, pin});
        if (it == inEdge.end()) return RawInputRef(n, pin);   // not wired: raw path reports it
        const std::string m = FbdCanonMod(it->second->mod);
        if (m != "N" && m != "P" && m != "F") return RawInputRef(n, pin);
        const std::string rk = n.id + "#" + std::to_string(pin);
        const auto hit = modResolved.find(rk);
        if (hit != modResolved.end()) return hit->second;
        const std::string v = RawInputRef(n, pin);
        if (v.empty()) return {};
        const FbdNode* src = nodeById(it->second->from);
        if (src != nullptr && sourceKind(*src, it->second->fromPin) == OpndKind::Real) {
            // Reject on reals (same rule as the editor menu's disable-state):
            // logical negation / edge detection are bit semantics, not scalar.
            err(n.id, "引脚修饰 " + m + " 不能作用在实型值上（" +
                          std::to_string(pin) + " 号输入引脚）");
            return {};
        }
        const std::string base =
            "$f_" + pouName + "_" + n.id + "_m" + std::to_string(pin);
        std::string outV;
        if (m == "N") {
            outV = base + "_n";
            Emit(kNot, outV, v);
        } else {   // P / F edge detection
            const std::string prev =
                "$" + pouName + "_" + n.id + "_m" + std::to_string(pin) + "_p";
            DeclareState(prev, "BOOL");
            const std::string sb = NormBool(v);
            const std::string nn = base + "_r";
            outV = base + "_q";
            // P: q := sb AND NOT prev ; F: q := NOT sb AND prev ; then prev := sb
            Emit(kNot, nn, m == "P" ? prev : sb);
            Emit(kAnd, outV, m == "P" ? sb : nn, m == "P" ? nn : prev);
            Emit(kVarToVar, prev, sb);
        }
        modResolved[rk] = outV;
        return outV;
    };

    // ---- POU 块（blockType = catalog 里的 FB / FUNCTION）----
    // 编成与 LD 的 ELEM_ST_CALL、ST/IL 的调用点**同形**的 OP_ST_CALL(114)：
    // name1=POU 名、name2=实例名、name3="形参=实参" 分块（literal 0 描述行 / 1 续行）。
    // 由宿主在装载期 ExpandStCalls 内联展开 —— FBD 自己不产调用栈，也不需要。
    // 实参必须是变量名（StLink 的 IsIdent 契约）：InputRef 返回的都是槽名（变量 /
    // 上游块的输出临时 / 常量物化临时），天然满足。
    auto EmitPouBlock = [&](const FbdNode& n, const StPouSignature& s) {
        const FbdPouPins pins = PinsOf(s);
        std::vector<std::string> args;
        bool bad = false;
        for (size_t i = 0; i < pins.in.size(); ++i) {
            // 未连线的输入引脚 = "形参走缺省"（与 LD 的 ST_CALL 同口径：映射里
            // 没有这个形参，FB 用实例槽原值/初值，FUNCTION 的形参槽读 0）——
            // 这正是画布"隐藏默认参数"的语义基础：没接线的引脚才是默认参数。
            // EN 不连 = IEC 的"隐式为真"，同样由 StLink 注入缺省（原版把注入的
            // EN 当成 0 号**必填**输入，画布上不接 EN 就报"输入引脚 0 未连线" ——
            // 既违 IEC，也违 FbdModel.hpp 自己的注释"EN/ENO 是隐式接口，不占引脚"）。
            // 留空占位而不是跳过，是为了不移动后面引脚的下标（IN_OUT 的实参按
            // pins.in 的下标回查 args）。内建块（TON/CTU/AND…）没有"缺省形参"
            // 的概念，仍按"输入必须连线"报错（见下面 InputRef 的原路径）。
            if (inEdge.find({n.id, static_cast<int>(i)}) == inEdge.end()) {
                args.emplace_back();
                continue;
            }
            std::string a = InputRef(n, static_cast<int>(i));
            if (a.empty()) { bad = true; break; }
            args.push_back(a);
        }
        if (bad) return;
        // 输出引脚：先让调用把值拷进一个实参槽，再搬到本块的输出临时（下游只读
        // outTemp，不关心它是不是直接来自被调方）。
        // VAR_IN_OUT 例外：它不是"拷进来再搬出去"，而是**同一个实参**两侧共用 ——
        // 体内改的就是调用方那一格。给它单独的实参槽再搬回去等于值在中间被截断，
        // 而且映射两次会被 StLink 判成"形参 ACC 重复映射"直接拒绝链接
        // （见 StLink.cpp 重复形参检查）。所以 IN_OUT 的输出侧直接接输入侧那个实参。
        std::vector<std::string> outSlots;
        std::vector<bool> outIsInOut(pins.out.size(), false);
        for (size_t i = 0; i < pins.out.size(); ++i) {
            const bool io = std::find(pins.inOutOut.begin(), pins.inOutOut.end(), i) !=
                            pins.inOutOut.end();
            outIsInOut[i] = io;
            if (io) {
                // 与输入侧同名形参对齐：in 里 IN_OUT 的次序与 out 里一致
                const size_t k = static_cast<size_t>(
                    std::distance(pins.inOutOut.begin(),
                                  std::find(pins.inOutOut.begin(), pins.inOutOut.end(), i)));
                const size_t srcIn = k < pins.inOutIn.size() ? pins.inOutIn[k] : 0;
                outSlots.push_back(srcIn < args.size() ? args[srcIn] : std::string());
            } else {
                outSlots.push_back(outTemp(n.id, static_cast<int>(i)) + "_a");
            }
        }

        // 形参=实参：输入侧全映射；输出侧只映射**非 IN_OUT** 的（IN_OUT 已在输入侧
        // 映射过，且两侧共用同一个实参）。
        std::vector<std::pair<std::string, std::string>> pairs;
        for (size_t i = 0; i < pins.in.size(); ++i)
            if (!args[i].empty()) pairs.push_back({pins.in[i], args[i]});
        for (size_t i = 0; i < pins.out.size(); ++i)
            if (!outIsInOut[i]) pairs.push_back({pins.out[i], outSlots[i]});

        // 聚合形参（数组/结构）点名拒绝：FBD 引脚只承载单个值，聚合实参的逐成员
        // 拷入/拷出计划不在 FBD 的调用映射范围内——装作能编，等价于把基名槽上的
        // 0 当成员值拷来拷去（非 ST 被调方根本没有聚合计划，IN_OUT 聚合的输出
        // 临时也只会同步到基名槽的幽灵值）。发 Op 前拦下，点名块与形参。
        // 判据：签名里的 StParamInfo::agg（命名结构体/定界数组由被调方编译期解析
        // 后随签名带走，AXIS_REF 这类命名结构体由此收口）或类型文本本身就是
        // ARRAY/STRUCT 形状（agg 缺填时的兜底，见 IsAggTypeText）。
        auto formalParam = [&](const std::string& name) -> const StParamInfo* {
            for (const auto& p : s.varDecls) if (IEquals(p.name, name.c_str())) return &p;
            for (const auto& p : s.inputs)   if (IEquals(p.name, name.c_str())) return &p;
            for (const auto& p : s.outputs)  if (IEquals(p.name, name.c_str())) return &p;
            for (const auto& p : s.inOuts)   if (IEquals(p.name, name.c_str())) return &p;
            return nullptr;
        };
        for (const auto& [formal, actual] : pairs) {
            const StParamInfo* fp = formalParam(formal);
            if (fp == nullptr) continue;
            if (fp->agg == 0 && !IsAggTypeText(fp->type)) continue;
            err(n.id, "POU 块 '" + s.name + "' 的形参 '" + formal + "' 是聚合类型（" +
                          fp->type + "）：FBD 画布的引脚传不了聚合值，请改在 ST/IL 中调用"
                          "，或把实参按成员/元素拆成标量后再连");
            return;
        }

        // 分块发射（与 stengine 的 EmitStCallOp 同一形态，块上限取小值即可）
        constexpr size_t kChunk = 8;
        std::string inst = slotOf(n.label);
        if (s.kind != StPouKind::Function && inst.empty())
            inst = "$f_" + pouName + "_" + n.id;   // FB 必须有实例名（状态槽靠它派生）
        bool first = true;
        for (size_t i = 0; i < pairs.size(); i += kChunk) {
            std::string chunk;
            for (size_t j = i; j < pairs.size() && j < i + kChunk; ++j) {
                if (!chunk.empty()) chunk += ',';
                chunk += pairs[j].first + "=" + pairs[j].second;
            }
            if (pairs.empty()) chunk = std::string();
            Emit(kStCall, s.name, inst, chunk, first ? 0 : 1);
            first = false;
        }
        if (pairs.empty())   // 无引脚的 POU（VOID 函数）：描述行也要发，否则调用丢失
            Emit(kStCall, s.name, inst, std::string(), 0);
        // 输出侧搬回本块临时：IN_OUT 也搬（体内已写回实参，这里只是把值同步到输出
        // 临时，让下游按普通输出引脚读得到 —— 画布上它就画在输出侧）。
        for (size_t i = 0; i < pins.out.size(); ++i)
            if (!outSlots[i].empty())
                Emit(pouOutIsReal(s, static_cast<int>(i)) ? kFVarToVar : kVarToVar,
                     outTemp(n.id, static_cast<int>(i)), outSlots[i]);
    };

    // 块类型大小写归一：FbdFindBlock 是大小写不敏感的（见 FbdModel.hpp，刻意兼容
    // 手改工程文件的小写形式），但下面整条分派链全是精确串比较。不归一的话小写
    // "ton" 能过校验、画布也照画（引脚名同样大小写不敏感），到分派这里却落进
    // "未知功能块类型 'ton'"。命中块库就取库里的规范拼写，否则原样（POU 块按
    // 工程里的真实拼写去查 catalog，不归一）。
    auto CanonType = [](const std::string& t) -> std::string {
        const FbdBlockInfo* b = FbdFindBlock(t);
        return b != nullptr ? std::string(b->type) : t;
    };

    // Node->ops span bookkeeping uses "close the previous round at the top of the next": this loop has
    // several continue branches (out modifiers/type forks, unknown blocks, unconnected pins...), and a
    // close at the loop body's end would be skipped by them -- showing up as "some nodes in the table,
    // some not", harder to trace than the whole table missing.
    std::string spanPrev;
    size_t spanFirst = ops.size();
    auto closeSpan = [&](const char* who) {
        if (spanPrev.empty()) return;
        const size_t upto = ops.size();
        if (upto > spanFirst)
            r.nodeSpans.push_back({spanPrev, int(spanFirst), int(upto)});
        (void)who;
    };
    for (const FbdNode* np : order) {
        const FbdNode& n = *np;
        closeSpan("next");
        spanFirst = ops.size();
        spanPrev = n.id;
        if (n.kind == "out") {
            std::string v = InputRef(n, 0);
            if (v.empty()) continue;
            const OpndKind tk = declKind(n.label);
            // S/R pin modifier = conditional set / reset (IEC set/reset coil):
            // IF v THEN target := 1/0 END_IF, otherwise the target keeps its
            // previous value. Syntax-checked to out targets in the edge loop;
            // reals are rejected on both sides (set/reset are bit semantics).
            const auto eit = inEdge.find({n.id, 0});
            const std::string emod =
                eit == inEdge.end() ? std::string() : FbdCanonMod(eit->second->mod);
            if (emod == "S" || emod == "R") {
                if (tk == OpndKind::Real) {
                    err(n.id, "S/R 修饰的目标 '" + n.label + "' 声明为实型：置位/复位是"
                              "位语义（目标请用 BOOL/整型，或改直连赋值）");
                    continue;
                }
                if (inputKind(n, 0) == OpndKind::Real) {
                    err(n.id, "S/R 修饰的条件值不能来自实型（'" + n.label + "'）");
                    continue;
                }
                Emit(kIfBitSet, v);
                    Emit(kVarToLit, slotOf(n.label), "", "", emod == "S" ? 1 : 0);
                Emit(kEndIf);
                continue;
            }
            // 目标声明为实型：一律用浮点写（v 无论是实型槽还是整型槽，GetReal 都
            // 给出正确值）——"REAL 槽绝不能被整数 Op 写"这条硬约束在 FBD 侧的落点。
            // 目标声明为整型而值是实型：点名拒绝（与 LD 的 MOVE 同一判据），
            // 静默截断或静默把槽翻形态都比"吭一声"更糟。
            if (tk == OpndKind::Int && inputKind(n, 0) == OpndKind::Real) {
                err(n.id, "输出节点 '" + n.label + "' 声明为非实型，实型值不能写入"
                          "（在 ST 里显式取整，或把 '" + n.label + "' 声明为 REAL）");
                continue;
            }
            if (tk == OpndKind::Real) Emit(kFVarToVar, slotOf(n.label), v);
            else Emit(kVarToVar, slotOf(n.label), v);
            continue;
        }
        if (n.kind != "block") continue;  // var/const 无操作
        const std::string bt = CanonType(n.blockType);
        const FbdBlockInfo* b = FbdFindBlock(bt);
        const StPouSignature* psig = b == nullptr ? pouSig(bt) : nullptr;
        if (b == nullptr && psig == nullptr) continue;
        const std::string q = outTemp(n.id, 0);
        if (psig != nullptr) {   // POU 块：调工程/库里的 FB / FUNCTION
            EmitPouBlock(n, *psig);
            continue;
        }

        // EN gating (opt-in per block, built-in blocks only -- validated above).
        // Layout: EN is the last input pin, ENO the last output pin. The whole
        // body is skipped when EN is false (IEC: block not executed; stateful
        // blocks hold their state). ENO mirrors EN, written after the gate.
        const bool gated = n.hasEn;
        std::string enb;
        if (gated) {
            const int enIdx = b->inputs + std::max(0, n.extraInputs);
            if (inEdge.find({n.id, enIdx}) == inEdge.end()) {
                // Clearer than the generic "input pin N is not wired": EN is a
                // deliberately added pin, the fix is either wiring it or
                // turning the EN/ENO load off.
                err(n.id, bt + " 已装载 EN/ENO：EN 引脚必须连线（或关掉 EN/ENO 装载）");
                continue;
            }
            std::string en = InputRef(n, enIdx);
            if (en.empty()) continue;
            enb = NormBool(en);
            Emit(kIfBitSet, enb);
        }

        if (bt == "AND" || bt == "OR" || bt == "XOR") {
            // Left fold over every input pin (extras included). The last fold
            // writes straight into q, so the 2-input op stream stays
            // byte-identical to the fixed-arity form.
            const int nIn = b->inputs + std::max(0, n.extraInputs);
            std::string acc;
            bool bad = false;
            for (int i = 0; i < nIn; ++i) {
                std::string x = InputRef(n, i);
                if (x.empty()) { bad = true; break; }
                std::string xb = NormBool(x);
                if (i == 0) { acc = xb; continue; }
                const std::string dst =
                    i == nIn - 1 ? q
                                 : "$f_" + pouName + "_" + n.id + "_f" +
                                       std::to_string(i);
                Emit(bt == "AND" ? kAnd : bt == "OR" ? kOr : kXor, dst, acc, xb);
                acc = dst;
            }
            if (bad) continue;
        } else if (bt == "NOT") {
            std::string a = InputRef(n, 0);
            if (a.empty()) continue;
            Emit(kNot, q, NormBool(a));  // OP_NOT = 逻辑非（0/1）
        } else if (bt == "ADD" || bt == "SUB" || bt == "MUL" || bt == "DIV" ||
                   bt == "MOD") {
            // ADD/MUL accept extra commutative pins and fold left to right;
            // SUB/DIV/MOD stay binary (not extensible). The last fold writes
            // into q, so the 2-input stream stays byte-identical.
            const int nIn = b->inputs + std::max(0, n.extraInputs);
            // 实型通道只覆盖四则（MOD 在 IEC 里只对 ANY_INT 定义，永不升级；
            // 按位/移位族语义上也不该有浮点形态 —— 与 LD 的 isArith 同一条）。
            // 任一操作脚确定是实型 → 浮点变体，整型操作数由 GetReal 加宽读。
            bool realPath = false;
            if (bt != "MOD")
                for (int i = 0; i < nIn; ++i)
                    if (inputKind(n, i) == OpndKind::Real) { realPath = true; break; }
            std::string acc;
            bool bad = false;
            for (int i = 0; i < nIn; ++i) {
                std::string x = InputRef(n, i);
                if (x.empty()) { bad = true; break; }
                if (i == 0) { acc = x; continue; }
                const std::string dst =
                    i == nIn - 1 ? q
                                 : "$f_" + pouName + "_" + n.id + "_f" +
                                       std::to_string(i);
                const int op = realPath
                                   ? (bt == "ADD" ? kFAdd : bt == "SUB" ? kFSub
                                                          : bt == "MUL" ? kFMul : kFDiv)
                                   : (bt == "ADD" ? kAdd
                                                  : bt == "SUB" ? kSub
                                                                : bt == "MUL" ? kMul
                                                                              : bt == "DIV"
                                                                                    ? kDiv
                                                                                    : kMod);
                Emit(op, dst, acc, x);
                acc = dst;
            }
            if (bad) continue;
        } else if (bt == "MIN" || bt == "MAX") {
            // 最值：**不引入新运行期算子** —— 累加器（本节点的输出临时量 q）从第 0
            // 脚起，逐脚比较、需要替换才拷贝。与 ST/IL 侧 EmitSharedBuiltin 的
            // MIN/MAX lowering 是同一条语义（那边用"位 + JMP_IF_BIT_CLEAR"跳过拷贝，
            // 这里直接用 IF/END_IF：同一判断的两种写法，结果一致）。
            // 累加器必须是**每节点独立临时量**：拿某个实参当累加器会让 MIN(a, b)
            // 静默改写 a —— 共享 lowering 的头注释专门点过这个坑。
            const int nIn = b->inputs + std::max(0, n.extraInputs);
            // 实型通道：任一输入脚确定是实型 → 浮点比较/拷贝，整型操作数由 GetReal
            // 加宽读（与算术族、比较族同一条判据；结果是值不是位，判松不会造成
            // 静默错值）。
            bool realPath = false;
            for (int i = 0; i < nIn; ++i)
                if (inputKind(n, i) == OpndKind::Real) { realPath = true; break; }
            std::string x0 = InputRef(n, 0);
            if (x0.empty()) continue;
            Emit(realPath ? kFVarToVar : kVarToVar, q, x0);
            bool bad = false;
            for (int i = 1; i < nIn; ++i) {
                std::string x = InputRef(n, i);
                if (x.empty()) { bad = true; break; }
                // MIN: q > x → q := x ；MAX: x > q → q := x
                if (bt == "MIN") Emit(realPath ? kFIfGrtVar : kIfGrtVar, q, x);
                else             Emit(realPath ? kFIfGrtVar : kIfGrtVar, x, q);
                Emit(realPath ? kFVarToVar : kVarToVar, q, x);
                Emit(kEndIf);
            }
            if (bad) continue;
        } else if (bt == "MOVE") {
            std::string a = InputRef(n, 0);
            if (a.empty()) continue;
            Emit(inputKind(n, 0) == OpndKind::Real ? kFVarToVar : kVarToVar, q, a);
        } else if (bt == "EQ" || bt == "NE" || bt == "GT" || bt == "LT" ||
                   bt == "GE" || bt == "LE") {
            std::string a = InputRef(n, 0), c = InputRef(n, 1);
            if (a.empty() || c.empty()) continue;
            // 比较的实型通道判得比算术松：任一侧确定实型就整体按浮点比
            // （另一侧由 GetReal 加宽读）—— 结果是位，没有"实型槽被整数写坏"
            // 的风险，判松不会造成静默错值（与 LD 的比较族同一条）。
            const bool realCmp = inputKind(n, 0) == OpndKind::Real ||
                                 inputKind(n, 1) == OpndKind::Real;
            if (bt == "EQ" || bt == "NE") {
                const bool isEq = bt == "EQ";
                Emit(kVarToLit, q, "", "", isEq ? 0 : 1);
                Emit(realCmp ? kIfFEqVar : kIfEqVar, a, c);   // 比较两个输入（q 独立，无混叠）
                Emit(kVarToLit, q, "", "", isEq ? 1 : 0);
                Emit(kEndIf);
            } else {
                // LT/GE: T = a - c；GT/LE: T = c - a（实型走 FSUB，T 是实型槽）
                const bool lhsIsA = bt == "LT" || bt == "GE";
                const std::string t = "$f_" + pouName + "_" + n.id + "_d";
                Emit(realCmp ? kFSub : kSub, t, lhsIsA ? a : c, lhsIsA ? c : a);
                const bool invert = bt == "GE" || bt == "LE";
                Emit(kVarToLit, q, "", "", invert ? 1 : 0);
                if (realCmp) {
                    Emit(kIfFLesLit, t);
                    ops.back().literal = IrValue::FromReal(0.0);
                } else {
                    Emit(kIfLesLit, t, "", "", 0);
                }
                Emit(kVarToLit, q, "", "", invert ? 0 : 1);
                Emit(kEndIf);
            }
        } else if (bt == "TON" || bt == "TOF") {
            std::string in = InputRef(n, 0);
            std::string pt = InputRef(n, 1);
            if (in.empty() || pt.empty()) continue;
            // PT 须为常数（const 节点物化的临时恒定；直接取值校验）
            long long ptMs = 0;
            bool ptOk = false;
            bool ptBad = false;    // 接了写错的时长字面量：点名拒（会静默当 0ms 计时）
            bool ptReal = false;   // 接了实型常量：value 是 0，会静默当 0ms 计时，点名拒
            if (pt.rfind("$f_" + pouName + "_", 0) == 0 &&
                pt.size() > 2 && pt.substr(pt.size() - 2) == "_c") {
                for (const auto& src : g.nodes) {
                    if (src.kind == "const" && "$f_" + pouName + "_" + src.id + "_c" == pt) {
                        ptOk = true;
                        if (!src.litText.empty()) {
                            // 时长字面量（T#2s）：标准格式，按毫秒换算
                            std::string why;
                            if (!ConstLitMs(src, &ptMs, &why)) {
                                err(n.id, bt + " 的 PT 字面量 '" + src.litText +
                                             "' 不是合法时长：" + why);
                                ptBad = true;
                            }
                        } else {
                            ptMs = src.value;
                            ptReal = src.isReal;
                        }
                        break;
                    }
                }
            }
            if (ptBad) continue;
            if (!ptOk) {
                err(n.id, bt + " 的 PT 必须接常数节点");
                continue;
            }
            if (ptReal) {
                err(n.id, bt + " 的 PT 必须是整数毫秒常量或时长字面量"
                             "（T#2s 这类；实型常量请写成整数）");
                continue;
            }
            if (ptMs < 0 || ptMs > (9223372036854775807LL / 1000)) {
                err(n.id, bt + " 的 PT 超出范围（0.." +
                              std::to_string(9223372036854775807LL / 1000) + " ms）");
                continue;
            }
            // IEC 语义（IEC 61131-3 表 TON/TOF 体）：
            //   acc 以微秒累加，饱和在 PT 精确值（不是差一拍的周期数）；
            //   TON: Q := acc >= PT（IN 置位期间计时，断开清零）；
            //   TOF: Q := acc < PT（IN 断开后计时，置位清零）；
            //   ET(ms) := acc / 1000，Q 置位拍起 ET 恒等于 PT。
            // PT 小于一个扫描周期时下一拍即触发（不再报"定时时间过短"）。
            const long long ptUs = ptMs * 1000;
            const std::string acc = "$" + pouName + "_" + n.label + "_acc";
            DeclareState(acc, "UDINT");   // 微秒累计值；对外更常用的是下面的 ET
            const std::string ptUsV = "$f_" + pouName + "_" + n.id + "_ptus";
            const std::string nb = NormBool(in);
            Emit(kVarToLit, ptUsV, "", "", ptUs);   // PT 微秒常数（每拍重写，幂等）
            if (bt == "TON") {
                Emit(kIfBitSet, nb);
                    // tmp := acc + cycleUs；IF PT > tmp THEN acc := tmp ELSE acc := PT
                    const std::string tmp = "$f_" + pouName + "_" + n.id + "_t";
                    Emit(kAdd, tmp, acc, dUs);
                    Emit(kIfGrtVar, ptUsV, tmp);
                        Emit(kVarToVar, acc, tmp);
                    Emit(kElse);
                        Emit(kVarToVar, acc, ptUsV);
                    Emit(kEndIf);
                    // Q := acc >= PT（即 NOT (PT > acc)）
                    Emit(kVarToLit, q, "", "", 1);
                    Emit(kIfGrtVar, ptUsV, acc);
                        Emit(kClearBit, q);
                    Emit(kEndIf);
                Emit(kElse);
                    Emit(kClearBit, q);
                    Emit(kVarToLit, acc, "", "", 0);
                Emit(kEndIf);
            } else {  // TOF（IN 断开后 Q 延时断开）
                // 上电 anti-glitch（与 third_party/ladder intcode.cpp 的 TOF 修正
                // 同法）：上电时 IN 常态为 0，acc 从 0 起算会令 Q 在最初
                // ⌈PT/周期⌉ 拍错误置位（假脉冲）。首拍把 acc 预载到 PT，此后
                // else 分支里 acc 饱和在 PT、Q 恒 0；首拍 IN 已为 1 时走 IfBitSet
                // 分支正常清零，预载被覆盖。
                const std::string fg = "$f_" + pouName + "_" + n.id + "_fg";
                Emit(kIfBitClear, fg);
                    Emit(kVarToVar, acc, ptUsV);
                    Emit(kSetBit, fg);
                Emit(kEndIf);
                Emit(kIfBitSet, nb);
                    Emit(kVarToLit, acc, "", "", 0);
                    Emit(kSetBit, q);
                Emit(kElse);
                    // tmp := acc + cycleUs；IF PT > tmp THEN acc := tmp ELSE acc := PT
                    const std::string tmp = "$f_" + pouName + "_" + n.id + "_t";
                    Emit(kAdd, tmp, acc, dUs);
                    Emit(kIfGrtVar, ptUsV, tmp);
                        Emit(kVarToVar, acc, tmp);
                    Emit(kElse);
                        Emit(kVarToVar, acc, ptUsV);
                    Emit(kEndIf);
                    // Q := acc < PT（即 PT > acc）
                    Emit(kClearBit, q);
                    Emit(kIfGrtVar, ptUsV, acc);
                        Emit(kSetBit, q);
                    Emit(kEndIf);
                Emit(kEndIf);
            }
            // ET 输出（ms）：acc 饱和在 PT 微秒值，故 Q 置位后 ET 恒等于 PT
            const std::string et = outTemp(n.id, 1);
            Emit(kDiv, et, acc, "$sys_1000");
            // TOF 的 anti-glitch 首拍标志也一并登记（同名会自己去重）
            if (bt == "TOF")
                DeclareState("$f_" + pouName + "_" + n.id + "_fg", "BOOL");
        } else if (bt == "CTU" || bt == "CTD") {
            std::string cu = InputRef(n, 0);
            std::string rst = InputRef(n, 1);
            std::string pv = InputRef(n, 2);
            if (cu.empty() || rst.empty() || pv.empty()) continue;
            const std::string cv = "$" + pouName + "_" + n.label + "_cv";
            const std::string clkP = "$" + pouName + "_" + n.label + "_clkp";
            DeclareState(cv, "UDINT");      // 计数器当前值：上位机最常读的一个
            DeclareState(clkP, "BOOL");     // 上一拍的 CLK 边沿记忆
            // 边沿检测：E := CU AND NOT CU_PREV
            Emit(kNot, "$f_" + pouName + "_" + n.id + "_nn", clkP);
            Emit(kAnd, "$f_" + pouName + "_" + n.id + "_e", NormBool(cu),
                 "$f_" + pouName + "_" + n.id + "_nn");
            const std::string e = "$f_" + pouName + "_" + n.id + "_e";
            Emit(kIfBitSet, e);
                if (bt == "CTU") {
                    // IEC：CV 只在 CV < 类型上限时递增（int64 上限，防溢出回绕）
                    Emit(kIfLesLit, cv, "", "", 9223372036854775807LL);
                        Emit(kInc, cv);
                    Emit(kEndIf);
                } else {
                    // IEC：CV 只在 CV > 0 时递减（不下穿零）
                    Emit(kIfGrtVar, cv, "$sys_0");
                        Emit(kSub, cv, cv, "$sys_1");
                    Emit(kEndIf);
                }
            Emit(kEndIf);
            // 复位/装载
            if (bt == "CTU") {
                const std::string rb = NormBool(rst);
                Emit(kIfBitSet, rb);
                    Emit(kVarToLit, cv, "", "", 0);
                Emit(kEndIf);
            } else {
                const std::string lb = NormBool(rst);  // LD 装载
                Emit(kIfBitSet, lb);
                    Emit(kVarToVar, cv, pv);
                Emit(kEndIf);
            }
            // Q
            if (bt == "CTU") {
                // Q := CV >= PV（PV 常数；var 源用两变量比较）
                Emit(kVarToLit, q, "", "", 1);
                bool pvLit = false;
                bool pvReal = false;
                long long pvVal = 0;
                const std::string constPrefix = "$f_" + pouName + "_";
                if (pv.rfind(constPrefix, 0) == 0 && pv.size() > 2 &&
                    pv.substr(pv.size() - 2) == "_c") {
                    for (const auto& src : g.nodes) {
                        if (src.kind == "const" &&
                            constPrefix + src.id + "_c" == pv) {
                            pvReal = src.isReal;
                            pvVal = src.value;
                            pvLit = true;
                            break;
                        }
                    }
                }
                if (pvReal) {
                    err(n.id, bt + " 的 PV 必须是整数常量（实型常量请写成整数）");
                    continue;
                }
                if (pvLit) {
                    Emit(kIfLesLit, cv, "", "", pvVal);
                    Emit(kClearBit, q);
                    Emit(kEndIf);
                } else {
                    Emit(kIfGrtVar, pv, cv);
                    Emit(kClearBit, q);
                    Emit(kEndIf);
                }
            } else {
                // Q := CV <= 0
                Emit(kClearBit, q);
                Emit(kIfLesLit, cv, "", "", 1);
                Emit(kSetBit, q);
                Emit(kEndIf);
            }
            Emit(kVarToVar, outTemp(n.id, 1), cv);  // CV 输出
            Emit(kVarToVar, clkP, NormBool(cu));    // 保存上一拍 CLK
        } else if (bt == "R_TRIG" || bt == "F_TRIG") {
            std::string clk = InputRef(n, 0);
            if (clk.empty()) continue;
            const std::string clkP = "$" + pouName + "_" + n.label + "_clkp";
            DeclareState(clkP, "BOOL");
            const std::string cb = NormBool(clk);
            Emit(kNot, "$f_" + pouName + "_" + n.id + "_nc", bt == "R_TRIG" ? clkP : cb);
            if (bt == "R_TRIG") Emit(kAnd, q, cb, "$f_" + pouName + "_" + n.id + "_nc");
            else Emit(kAnd, q, "$f_" + pouName + "_" + n.id + "_nc", clkP);
            Emit(kVarToVar, clkP, cb);
        } else {
            err(n.id, "未知功能块类型 '" + bt + "'");
        }
        if (gated) {
            // Close the EN gate and publish ENO (mirrors EN, so downstream
            // blocks can chain on "did this one run").
            Emit(kEndIf);
            Emit(kVarToVar, outTemp(n.id, b->outputs), enb);
        }
    }
    closeSpan("last");   // close the last round: no next iteration will do it

    Emit(kEndOfProgram);

    if (!r.errors.empty()) {
        r.ok = false;
        r.ops.clear();
        // The span table lives and dies with ops: products cleared but stale indices kept would still
        // "look usable", and consumers (canvas breakpoints) would push breakpoints at out-of-range pcs.
        r.nodeSpans.clear();
        return r;
    }
    r.ok = true;
    return r;
}

} // namespace ladderapp
