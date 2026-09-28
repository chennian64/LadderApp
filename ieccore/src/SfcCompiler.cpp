// ieccore：SFC 编译器实现。转换条件/动作体经 stengine 合成 PROGRAM 编译，
// 步状态机方程直接发射 IR（见 SfcCompiler.hpp 周期语义）。
//
// 动作限定符的语义照 matiec 的 stage4/generate_c/generate_c_sfc.cc:545-655
// （action_qualifier 的 visit）实现：
//   N  步激活期间执行；P/P1 激活沿一次；P0 失活沿一次；
//   S  置位存储、R 复位存储（同拍同时请求时 R 优先）；
//   L  步激活期间至多执行 t（到点后即使步还激活也停）；
//   D  步激活后延时 t 才开始执行（步失活即停）；
//   SD 激活时开始计时，t 到即置位存储（此后与步状态无关，直到 R）；
//   DS 同 SD，但计时未到就失活则取消（已置位的仍保持）；
//   SL 激活沿置位存储，t 后再自动复位。
// 与参考的差异写在各自的发射点旁。
#include "ladderapp/iec/SfcCompiler.hpp"

#include <cctype>
#include <map>
#include <set>

#include "ladderapp/common/TimeText.hpp"
#include "ladderapp/st/StEngine.hpp"

namespace ladderapp {

namespace {

constexpr int kSetBit = 1, kClearBit = 2;
constexpr int kVarToLit = 4, kVarToVar = 5;
constexpr int kAdd = 7;
constexpr int kAnd = 24, kOr = 25, kNot = 27;
constexpr int kIfBitSet = 50, kIfBitClear = 51;
constexpr int kIfVarGrtVar = 54;   // vars[n1] > vars[n2]（倒过来写 = "小于"）
constexpr int kElse = 60, kEndIf = 61;
constexpr int kEndOfProgram = 255;

bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}

std::string ToLowerCopy(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

std::string TrimCopy(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

// 动作时间写成变量名时的形态判据（IEC 标识符，不含前缀/符号）
bool IsIdentText(const std::string& s) {
    if (s.empty()) return false;
    if (!(std::isalpha(static_cast<unsigned char>(s[0])) || s[0] == '_')) return false;
    for (char c : s)
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) return false;
    return true;
}

} // namespace

SfcCompileResult SfcCompiler::Compile(const std::string& pouName, const SfcChart& chart,
                                      const std::vector<std::string>& externalVars) {
    SfcCompileResult r;
    const SfcChart& c = chart;

    auto err = [&](const std::string& context, const std::string& msg) {
        r.errors.push_back({context, msg});
    };

    // ---- 校验（步名/动作名大小写不敏感 —— IEC 标识符；小写名 -> 声明规范名）----
    std::set<std::string> stepIds, stepNames, actionNames;
    std::map<std::string, std::string> actionCanon;  // 小写动作名 -> 声明名
    int initialCount = 0;
    for (const auto& s : c.steps) {
        if (s.id.empty() || s.name.empty()) {
            err("", "步缺少 id/name");
            continue;
        }
        if (!stepIds.insert(s.id).second) err("步 " + s.name, "重复步 id '" + s.id + "'");
        if (!stepNames.insert(ToLowerCopy(s.name)).second)
            err("步 " + s.name, "重复步名 '" + s.name + "'");
        if (s.initial) ++initialCount;
        for (const auto& as : s.actions) {
            if (!SfcIsValidQualifier(as.qualifier)) {
                std::string list;
                for (const auto& ok : SfcSupportedQualifiers())
                    list += (list.empty() ? "" : "/") + ok;
                err("步 " + s.name,
                    "动作限定符无效 '" + as.qualifier + "'（须为 " + list + "）");
            } else if (SfcIsTimedQualifier(as.qualifier) && TrimCopy(as.time).empty()) {
                err("步 " + s.name,
                    "定时限定符 '" + as.qualifier + "' 需要动作时间（TIME 字面量如 "
                    "T#100ms，或一个已声明的变量名）—— 动作 '" + as.action + "'");
            } else if (!SfcIsTimedQualifier(as.qualifier) &&
                       !TrimCopy(as.time).empty()) {
                // 非定时限定符带动作时间：标准里这个位置不写时间，静默丢掉会让
                // 用户以为 "N, T#1s" 是个限时动作 —— 点名，不猜
                err("步 " + s.name,
                    "限定符 '" + as.qualifier + "' 不接受动作时间（'" + as.time +
                        "'）：只有 L/D/SD/DS/SL 允许写时间");
            }
        }
    }
    if (initialCount != 1)
        err("", "SFC 必须恰好有一个初始步（当前 " + std::to_string(initialCount) + " 个）");
    for (const auto& a : c.actions) {
        if (a.name.empty()) { err("", "动作缺少名称"); continue; }
        if (!actionNames.insert(ToLowerCopy(a.name)).second)
            err("动作 " + a.name, "重复动作名 '" + a.name + "'");
        else
            actionCanon[ToLowerCopy(a.name)] = a.name;
    }
    for (const auto& t : c.transitions) {
        if (t.from.empty() || t.to.empty()) {
            err("转换 " + t.id, "转换缺少源步或目标步");
            continue;
        }
        bool bad = false;
        for (const auto& f : t.from) {
            if (stepIds.count(f) == 0) {
                err("转换 " + t.id, "源步不存在 '" + f + "'");
                bad = true;
            }
        }
        for (const auto& tt : t.to) {
            if (stepIds.count(tt) == 0) {
                err("转换 " + t.id, "目标步不存在 '" + tt + "'");
                bad = true;
            }
        }
        if (bad) continue;
        if (t.condition.find_first_not_of(" \t\r\n") == std::string::npos)
            err("转换 " + t.id, "转换条件不能为空");
    }
    for (const auto& s : c.steps) {
        for (const auto& as : s.actions) {
            if (actionCanon.count(ToLowerCopy(as.action)) == 0)
                err("步 " + s.name, "引用未定义动作 '" + as.action + "'");
        }
    }
    if (!r.errors.empty()) return r;

    const std::string pre = "$SFC_" + pouName;  // 内部状态变量前缀
    auto stepX = [&](const std::string& stepName) { return pre + "_X_" + stepName; };
    auto stepP = [&](const std::string& stepName) { return pre + "_P_" + stepName; };
    // 步 id -> 步名
    std::map<std::string, std::string> nameOfId;
    for (const auto& s : c.steps) nameOfId[s.id] = s.name;
    // 转换端点描述（诊断用）：f1,f2 -> t1,t2
    auto joinNames = [&](const std::vector<std::string>& ids) {
        std::string d;
        for (size_t i = 0; i < ids.size(); ++i) {
            if (i) d += ",";
            const auto it = nameOfId.find(ids[i]);
            d += it != nameOfId.end() ? it->second : ids[i];
        }
        return d;
    };
    auto endpDesc = [&](const SfcTransition& t) {
        return joinNames(t.from) + "->" + joinNames(t.to);
    };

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

    // ST 片段编译（PROGRAM 包装）：wrapName 须为合法 ST 标识符。
    // 合成目标变量（条件结果 sfc_<pou>_tN）一并加入外部集，否则 ST 语义检查
    // 会报未声明。
    std::vector<std::string> ext = externalVars;
    auto CompileSt = [&](const std::string& wrapName, const std::string& statements,
                         const std::string& context, std::vector<IrOp>* out) -> bool {
        const std::string src =
            "PROGRAM " + wrapName + "\n" + statements + "\nEND_PROGRAM\n";
        StEngine st;
        StCompileResult cr = st.Compile(wrapName, src, ext);
        if (!cr.ok) {
            for (const auto& e : cr.errors)
                err(context, "ST(" + std::to_string(e.line) + ":" +
                                 std::to_string(e.col) + "): " + e.message);
            return false;
        }
        *out = std::move(cr.ops);
        return true;
    };

    // 转换条件 -> 目标变量（0/1）
    auto CompileCondition = [&](const SfcTransition& t, int idx,
                                std::string* target) -> bool {
        *target = "sfc_" + pouName + "_t" + std::to_string(idx);
        ext.push_back(*target);
        const std::string stmts = "IF " + t.condition + " THEN\n    " + *target +
                                  " := 1;\nELSE\n    " + *target + " := 0;\nEND_IF;";
        std::vector<IrOp> body;
        if (!CompileSt("SFC_" + pouName + "_W" + std::to_string(idx), stmts,
                       "转换 " + endpDesc(t) + " 条件", &body))
            return false;
        ops.insert(ops.end(), body.begin(), body.end());
        return true;
    };

    // ---- 1. 首周期初始化 ----
    const std::string init = pre + "_INIT";
    Emit(kIfBitClear, init);
    for (const auto& s : c.steps)
        Emit(kVarToLit, stepX(s.name), "", "", s.initial ? 1 : 0);
    Emit(kSetBit, init);
    Emit(kEndIf);

    // ---- 1.5 定时动作的时基与动作时间 ----
    // now = 解释器逻辑时钟（毫秒，按基周期推进）。定时限定符一律拿它算截止时刻：
    // 既不用 SfcCompiler::cycleUs_（段可能挂在比基周期更慢的任务上，per-cycle 计数
    // 会跑快），也不用墙上时钟（selftest/单步里无法确定性复现）。
    const std::string now = pre + "_now";
    Emit(ir::OP_TIME_NOW, now);

    // 动作时间取值：TIME 字面量折成毫秒；变量名在周期头读进 _at_<动作>_<步> 槽。
    // matiec 的 action_time 两种都收（iec_bison.yy 的 action_time 允许变量），
    // 且对 L/D 是"每周期取当前值"—— 这里同样每周期读一次，语义对齐。
    // 名字写错/字面量非法都点名报错：静默按 0 处理会让"延时 1 秒"变成"立即"。
    // 每个（动作, 步）挂接一个定时量槽：_at_<动作>_<步>。同一（动作, 步）挂两次
    // 不同限定符时槽名相同 —— 两处发射各自先写后读，顺序发射所以不会互相污染
    //（与守卫贡献临时量同一个道理）。
    auto emitActionTimes = [&]() -> bool {
        for (const auto& s : c.steps) {
            for (const auto& as : s.actions) {
                if (!SfcIsTimedQualifier(as.qualifier)) continue;
                const auto it = actionCanon.find(ToLowerCopy(as.action));
                if (it == actionCanon.end()) continue;  // 校验已拦截
                const std::string ctx = "步 " + s.name + " 动作 '" + it->second + "'";
                const std::string atVar = pre + "_at_" + it->second + "_" + s.name;
                const std::string t = TrimCopy(as.time);
                long long ms = 0;
                std::string perr;
                if (ParseTimeText(TimeKind::Time, t, &ms, &perr)) {
                    if (ms < 0) {
                        err(ctx, "动作时间不能为负（'" + t + "'）");
                        return false;
                    }
                    Emit(kVarToLit, atVar, "", "", ms);
                    continue;
                }
                if (IsIdentText(t)) {
                    bool found = false;
                    for (const auto& n : externalVars) {
                        if (IEquals(n, t.c_str())) {
                            Emit(kVarToVar, atVar, n);
                            found = true;
                            break;
                        }
                    }
                    if (found) continue;
                    err(ctx, "动作时间 '" + t +
                                 "' 不在工程变量表里（变量做动作时间必须在某个 POU 的"
                                 "变量表里声明；名字不区分大小写）");
                    return false;
                }
                err(ctx, "动作时间 '" + t + "' 无法解析：" + perr +
                             "；也不是变量名（动作时间只能是 TIME 字面量或已声明的变量）");
                return false;
            }
        }
        return true;
    };
    if (!emitActionTimes()) return r;

    // ---- 2. 转换条件与 fire ----
    std::vector<std::string> fireVars(c.transitions.size());
    for (size_t i = 0; i < c.transitions.size(); ++i) {
        const SfcTransition& t = c.transitions[i];
        std::string condVar;
        if (!CompileCondition(t, static_cast<int>(i), &condVar)) return r;
        // fire = 条件 AND 所有源步激活（多源 = 并行汇合，IEC 双横线语义）
        const std::string f = pre + "_f" + std::to_string(i);
        Emit(kVarToVar, f, condVar);
        for (const auto& fid : t.from) {
            const auto it = nameOfId.find(fid);
            if (it == nameOfId.end()) continue;  // 校验已拦截
            Emit(kAnd, f, f, stepX(it->second));
        }
        fireVars[i] = f;
    }

    // ---- 2.5 同源转换优先级互斥 ----
    // IEC 演化规则：共享同一前级步的多个转换条件同拍为真时，只允许图形上
    // 最左（本模型中即序号最小）的一个触发；其余 fire 在此抑制。无竞争的
    // 转换直接沿用原 fire 变量。
    std::vector<std::string> effVars(c.transitions.size());
    for (size_t i = 0; i < c.transitions.size(); ++i) {
        std::vector<size_t> blockers;  // 与 i 共享源步且序号更小的转换
        for (size_t j = 0; j < i; ++j) {
            bool shared = false;
            for (const auto& fid : c.transitions[i].from) {
                for (const auto& fjd : c.transitions[j].from) {
                    if (fid == fjd) { shared = true; break; }
                }
                if (shared) break;
            }
            if (shared) blockers.push_back(j);
        }
        if (blockers.empty()) {
            effVars[i] = fireVars[i];
            continue;
        }
        const std::string ef = pre + "_e" + std::to_string(i);
        Emit(kVarToVar, ef, fireVars[i]);
        for (size_t j : blockers) {
            const std::string nb = pre + "_nb" + std::to_string(i) + "_" +
                                   std::to_string(j);
            Emit(kNot, nb, fireVars[j]);
            Emit(kAnd, ef, ef, nb);
        }
        effVars[i] = ef;
    }

    // ---- 3. 步状态方程 ----
    for (const auto& s : c.steps) {
        const std::string inV = pre + "_in_" + s.name;
        const std::string outV = pre + "_out_" + s.name;
        bool hasIn = false, hasOut = false;
        for (size_t i = 0; i < c.transitions.size(); ++i) {
            const SfcTransition& t = c.transitions[i];
            // 多目标（分叉）：fire 命中后所有目标步同时激活
            bool isIn = false;
            for (const auto& tt : t.to) isIn = isIn || tt == s.id;
            if (isIn) {
                if (hasIn) Emit(kOr, inV, inV, effVars[i]);
                else Emit(kVarToVar, inV, effVars[i]);
                hasIn = true;
            }
            bool isFrom = false;
            for (const auto& f : t.from) isFrom = isFrom || f == s.id;
            if (isFrom) {
                if (hasOut) Emit(kOr, outV, outV, effVars[i]);
                else Emit(kVarToVar, outV, effVars[i]);
                hasOut = true;
            }
        }
        if (!hasIn) Emit(kVarToLit, inV, "", "", 0);
        if (!hasOut) Emit(kVarToLit, outV, "", "", 0);
        // X' = (X AND NOT out) OR in
        const std::string u1 = pre + "_u1_" + s.name;
        const std::string u2 = pre + "_u2_" + s.name;
        Emit(kVarToVar, u1, outV);
        Emit(kNot, u1, u1);                       // 逻辑非（0/1）
        Emit(kVarToVar, u2, stepX(s.name));
        Emit(kAnd, u2, u2, u1);
        Emit(kOr, u2, u2, inV);
        Emit(kVarToVar, stepX(s.name), u2);
    }

    // ---- 4. S/R 存储标志（IEC：同拍 S/R 冲突 R 优先 —— 先 S 后 R 两遍处理）----
    for (int pass = 0; pass < 2; ++pass) {
        const bool isSet = pass == 0;
        for (const auto& s : c.steps) {
            for (const auto& [action, q] : s.actions) {
                auto it = actionCanon.find(ToLowerCopy(action));
                if (it == actionCanon.end()) continue;  // 校验已拦截
                if (isSet && q == "S") {
                    Emit(kIfBitSet, stepX(s.name));
                    Emit(kSetBit, pre + "_s_" + it->second);
                    Emit(kEndIf);
                } else if (!isSet && q == "R") {
                    Emit(kIfBitSet, stepX(s.name));
                    Emit(kClearBit, pre + "_s_" + it->second);
                    Emit(kEndIf);
                }
            }
        }
    }

    // ---- 5. 动作守卫 + 体 ----
    for (const auto& a : c.actions) {
        // 守卫 = OR(各挂接条件的贡献)
        const std::string guard = pre + "_g_" + a.name;
        bool hasGuard = false;
        for (const auto& s : c.steps) {
            for (const auto& [action, q] : s.actions) {
                if (!IEquals(action, a.name.c_str())) continue;
                std::string cond;
                if (q == "S" || q == "R") {
                    cond = pre + "_s_" + a.name;
                } else if (q == "P") {
                    // 激活沿：X AND NOT P
                    const std::string e = pre + "_pe_" + a.name + "_" + s.name;
                    const std::string np = pre + "_np_" + a.name + "_" + s.name;
                    Emit(kVarToVar, np, stepP(s.name));
                    Emit(kNot, np, np);
                    Emit(kAnd, e, stepX(s.name), np);
                    cond = e;
                } else {  // N
                    cond = stepX(s.name);
                }
                if (hasGuard) Emit(kOr, guard, guard, cond);
                else Emit(kVarToVar, guard, cond);
                hasGuard = true;
            }
        }
        if (!hasGuard) continue;  // 未被任何步引用（校验已报错）
        // 体（非空时在守卫内执行）
        if (a.body.find_first_not_of(" \t\r\n") != std::string::npos) {
            std::vector<IrOp> body;
            if (!CompileSt("SFC_" + pouName + "_A_" + a.name, a.body,
                           "动作 " + a.name, &body))
                return r;
            Emit(kIfBitSet, guard);
            ops.insert(ops.end(), body.begin(), body.end());
            Emit(kEndIf);
        }
    }

    // ---- 6. 步上一拍状态 ----
    for (const auto& s : c.steps)
        Emit(kVarToVar, stepP(s.name), stepX(s.name));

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
