// ieccore：FBD 编译器实现。
// 拓扑排序决定求值顺序；每个块的输出落在内部临时变量（$f_<pou>_<node>_q[.n]），
// "out" 节点把输入值写到目标变量。布尔语义通过 3-Op 归一化（0/1）保证。
#include "ladderapp/iec/FbdCompiler.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <map>
#include <set>

namespace ladderapp {

namespace {

constexpr int kSetBit = 1, kClearBit = 2;
constexpr int kVarToLit = 4, kVarToVar = 5;
constexpr int kInc = 6;
constexpr int kAdd = 7, kSub = 8, kMul = 9, kDiv = 10;
constexpr int kAnd = 24, kOr = 25, kXor = 26, kNot = 27, kMod = 28;
constexpr int kIfBitSet = 50, kIfBitClear = 51, kIfLesLit = 52, kIfEqVar = 53,
              kIfGrtVar = 54;
constexpr int kElse = 60, kEndIf = 61;
constexpr int kEndOfProgram = 255;

} // namespace

FbdCompileResult FbdCompiler::Compile(const std::string& pouName, const FbdGraph& graph,
                                      const std::vector<std::string>& externalVars) {
    FbdCompileResult r;
    const FbdGraph& g = graph;

    auto err = [&](const std::string& nodeId, const std::string& msg) {
        r.errors.push_back({nodeId, msg});
    };
    auto nodeById = [&](const std::string& id) -> const FbdNode* {
        for (const auto& n : g.nodes)
            if (n.id == id) return &n;
        return nullptr;
    };
    auto outTemp = [&](const std::string& id, int pin) -> std::string {
        return "$f_" + pouName + "_" + id + (pin == 0 ? "_q" : "_q2");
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
    const bool strict = !externalVars.empty();
    auto nameVisible = [&](const std::string& name) {
        if (!name.empty() && name[0] == '%') return true;   // 直接寻址：住在字节映像里
        // 成员/下标链（s.x、a[1]）：FBD 编译器手上没有类型表，判不了成员名，放行
        if (name.find('.') != std::string::npos ||
            name.find('[') != std::string::npos) return true;
        std::string low;
        for (unsigned char ch : name) low += static_cast<char>(std::tolower(ch));
        return known.count(low) > 0;
    };

    // ---- 校验 ----
    std::set<std::string> ids;
    for (const auto& n : g.nodes) {
        if (n.id.empty()) { err("", "节点缺少 id"); continue; }
        if (!ids.insert(n.id).second) { err(n.id, "重复节点 id '" + n.id + "'"); continue; }
        if (n.kind == "block") {
            if (FbdFindBlock(n.blockType) == nullptr)
                err(n.id, "未知功能块类型 '" + n.blockType + "'");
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
        if (b == nullptr) continue;
        const bool hasState = n.blockType == "TON" || n.blockType == "TOF" ||
                              n.blockType == "CTU" || n.blockType == "CTD" ||
                              n.blockType == "R_TRIG" || n.blockType == "F_TRIG";
        if (!hasState) continue;
        if (n.label.empty()) {
            err(n.id, n.blockType + " 实例名不能为空");
            continue;
        }
        auto it = instOwner.find(n.label);
        if (it != instOwner.end()) {
            err(n.id, "重复实例名 '" + n.label + "'（已由节点 " + it->second + " 使用）");
        } else {
            instOwner[n.label] = n.id;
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
            const FbdBlockInfo* sb = FbdFindBlock(src->blockType);
            if (sb == nullptr || e.fromPin < 0 || e.fromPin >= sb->outputs) {
                err(src->id, "输出引脚号越界 " + std::to_string(e.fromPin));
                continue;
            }
        } else if (src->kind != "var" && src->kind != "const") {
            err(src->id, "该节点类型不能作为连线源");
            continue;
        }
        if (dst->kind == "block") {
            const FbdBlockInfo* db = FbdFindBlock(dst->blockType);
            if (db == nullptr || e.toPin < 0 || e.toPin >= db->inputs) {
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
        inEdge[key] = &e;
    }

    // ---- 拓扑排序（仅 block/out 依赖其它节点）----
    std::map<std::string, int> state;  // 0 未访问 1 访问中 2 完成
    std::vector<const FbdNode*> order;
    bool cycle = false;
    std::string cycleNode;
    std::function<void(const FbdNode*)> visit = [&](const FbdNode* n) {
        if (cycle || n == nullptr) return;
        int& s = state[n->id];
        if (s == 2) return;
        if (s == 1) { cycle = true; cycleNode = n->id; return; }
        s = 1;
        for (const auto& e : g.edges) {
            if (e.to != n->id) continue;
            const FbdNode* src = nodeById(e.from);
            if (src && (src->kind == "block" || src->kind == "out"))
                visit(src);
            if (cycle) return;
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
    Emit(kVarToLit, "$sys_cycleUs", "", "", cycleUs_ > 0 ? cycleUs_ : 1);
    Emit(kVarToLit, "$sys_1000", "", "", 1000);
    Emit(kVarToLit, "$sys_1", "", "", 1);
    Emit(kVarToLit, "$sys_0", "", "", 0);

    std::set<std::string> emittedConsts;

    // 输入引脚取值名：无连线 -> 错误（返回空串）；const -> 物化到临时
    auto InputRef = [&](const FbdNode& n, int pin) -> std::string {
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
        if (src->kind == "var") return src->label;
        if (src->kind == "block") return outTemp(src->id, it->second->fromPin);
        if (src->kind == "const") {
            std::string t = "$f_" + pouName + "_" + src->id + "_c";
            if (emittedConsts.insert(t).second)
                Emit(kVarToLit, t, "", "", src->value);
            return t;
        }
        err(n.id, "连线源节点类型无效");
        return {};
    };

    // 布尔归一化：nb := 0; IF x; nb := 1; END_IF
    auto NormBool = [&](const std::string& x) -> std::string {
        std::string nb = "$f_" + pouName + "_" + x + "_b";
        // x 可能是临时名，直接派生归一化名（同周期内唯一）
        Emit(kVarToLit, nb, "", "", 0);
        Emit(kIfBitSet, x);
        Emit(kVarToLit, nb, "", "", 1);
        Emit(kEndIf);
        return nb;
    };

    for (const FbdNode* np : order) {
        const FbdNode& n = *np;
        if (n.kind == "out") {
            std::string v = InputRef(n, 0);
            if (v.empty()) continue;
            Emit(kVarToVar, n.label, v);
            continue;
        }
        if (n.kind != "block") continue;  // var/const 无操作
        const FbdBlockInfo* b = FbdFindBlock(n.blockType);
        if (b == nullptr) continue;
        const std::string& bt = n.blockType;
        const std::string q = outTemp(n.id, 0);

        if (bt == "AND" || bt == "OR" || bt == "XOR") {
            std::string a = InputRef(n, 0), c = InputRef(n, 1);
            if (a.empty() || c.empty()) continue;
            std::string ab = NormBool(a), cb = NormBool(c);
            Emit(bt == "AND" ? kAnd : bt == "OR" ? kOr : kXor, q, ab, cb);
        } else if (bt == "NOT") {
            std::string a = InputRef(n, 0);
            if (a.empty()) continue;
            Emit(kNot, q, NormBool(a));  // OP_NOT = 逻辑非（0/1）
        } else if (bt == "ADD" || bt == "SUB" || bt == "MUL" || bt == "DIV" ||
                   bt == "MOD") {
            std::string a = InputRef(n, 0), c = InputRef(n, 1);
            if (a.empty() || c.empty()) continue;
            const int op = bt == "ADD" ? kAdd
                         : bt == "SUB" ? kSub
                         : bt == "MUL" ? kMul
                         : bt == "DIV" ? kDiv : kMod;
            Emit(op, q, a, c);
        } else if (bt == "MOVE") {
            std::string a = InputRef(n, 0);
            if (a.empty()) continue;
            Emit(kVarToVar, q, a);
        } else if (bt == "EQ" || bt == "NE" || bt == "GT" || bt == "LT" ||
                   bt == "GE" || bt == "LE") {
            std::string a = InputRef(n, 0), c = InputRef(n, 1);
            if (a.empty() || c.empty()) continue;
            if (bt == "EQ" || bt == "NE") {
                const bool isEq = bt == "EQ";
                Emit(kVarToLit, q, "", "", isEq ? 0 : 1);
                Emit(kIfEqVar, a, c);   // 比较两个输入（q 独立，无混叠）
                Emit(kVarToLit, q, "", "", isEq ? 1 : 0);
                Emit(kEndIf);
            } else {
                // LT/GE: T = a - c；GT/LE: T = c - a
                const bool lhsIsA = bt == "LT" || bt == "GE";
                const std::string t = "$f_" + pouName + "_" + n.id + "_d";
                Emit(kSub, t, lhsIsA ? a : c, lhsIsA ? c : a);
                const bool invert = bt == "GE" || bt == "LE";
                Emit(kVarToLit, q, "", "", invert ? 1 : 0);
                Emit(kIfLesLit, t, "", "", 0);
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
            if (pt.rfind("$f_" + pouName + "_", 0) == 0 &&
                pt.size() > 2 && pt.substr(pt.size() - 2) == "_c") {
                for (const auto& src : g.nodes) {
                    if (src.kind == "const" && "$f_" + pouName + "_" + src.id + "_c" == pt) {
                        ptMs = src.value;
                        ptOk = true;
                        break;
                    }
                }
            }
            if (!ptOk) {
                err(n.id, bt + " 的 PT 必须接常数节点");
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
            const std::string ptUsV = "$f_" + pouName + "_" + n.id + "_ptus";
            const std::string nb = NormBool(in);
            Emit(kVarToLit, ptUsV, "", "", ptUs);   // PT 微秒常数（每拍重写，幂等）
            if (bt == "TON") {
                Emit(kIfBitSet, nb);
                    // tmp := acc + cycleUs；IF PT > tmp THEN acc := tmp ELSE acc := PT
                    const std::string tmp = "$f_" + pouName + "_" + n.id + "_t";
                    Emit(kAdd, tmp, acc, "$sys_cycleUs");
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
                    Emit(kAdd, tmp, acc, "$sys_cycleUs");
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
        } else if (bt == "CTU" || bt == "CTD") {
            std::string cu = InputRef(n, 0);
            std::string rst = InputRef(n, 1);
            std::string pv = InputRef(n, 2);
            if (cu.empty() || rst.empty() || pv.empty()) continue;
            const std::string cv = "$" + pouName + "_" + n.label + "_cv";
            const std::string clkP = "$" + pouName + "_" + n.label + "_clkp";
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
                long long pvVal = 0;
                const std::string constPrefix = "$f_" + pouName + "_";
                if (pv.rfind(constPrefix, 0) == 0 && pv.size() > 2 &&
                    pv.substr(pv.size() - 2) == "_c") {
                    for (const auto& src : g.nodes) {
                        if (src.kind == "const" &&
                            constPrefix + src.id + "_c" == pv) {
                            pvVal = src.value;
                            pvLit = true;
                            break;
                        }
                    }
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
            const std::string cb = NormBool(clk);
            Emit(kNot, "$f_" + pouName + "_" + n.id + "_nc", bt == "R_TRIG" ? clkP : cb);
            if (bt == "R_TRIG") Emit(kAnd, q, cb, "$f_" + pouName + "_" + n.id + "_nc");
            else Emit(kAnd, q, "$f_" + pouName + "_" + n.id + "_nc", clkP);
            Emit(kVarToVar, clkP, cb);
        } else {
            err(n.id, "未知功能块类型 '" + bt + "'");
        }
    }

    Emit(kEndOfProgram);

    if (!r.errors.empty()) {
        r.ok = false;
        r.ops.clear();
        return r;
    }
    r.ok = true;
    return r;
}

} // namespace ladderapp
