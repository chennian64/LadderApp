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

#include <algorithm>
#include <cctype>
#include <map>
#include <set>

#include "ladderapp/common/TimeText.hpp"
#include "ladderapp/st/StEngine.hpp"

namespace ladderapp {

namespace {

constexpr int kSetBit = 1, kClearBit = 2;
constexpr int kVarToLit = 4, kVarToVar = 5;
constexpr int kAdd = 7, kSub = 8;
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
                                      const std::vector<std::string>& externalVars,
                                      const IlContext* ilCtx) {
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
        // 同时多源又多目标：IEC 61131-3 是并行汇合与并行分叉两个图形，一个转换
        // 画两件事没有对应语义。此前静默按"先汇合再分叉"编译 —— 图形上没有双横线
        // 的提示，用户以为画的是别的（见 audit §20.2）。点名，不猜
        if (t.from.size() > 1 && t.to.size() > 1)
            err("转换 " + t.id,
                "同时有 " + std::to_string(t.from.size()) + " 个源步和 " +
                    std::to_string(t.to.size()) +
                    " 个目标步：IEC 61131-3 里并行汇合与并行分叉各是一个转换，"
                    "请拆成两条（先汇合到一个步，再由它分叉）");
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

    // IL 动作体 -> IR：与 IL POU 同一个引擎、同一张声明表（宿主传 ilCtx）。
    // 没给表就**拒绝**而不硬编：没有声明表的 IL 是"名字照写、类型未知"的退化模式，
    // 未声明名不点名、REAL/位串不分流，产物看着编过了但语义全靠猜。
    auto CompileIl = [&](const std::string& segName, const std::string& statements,
                         const std::string& context, std::vector<IrOp>* out) -> bool {
        if (ilCtx == nullptr) {
            err(context, "IL 动作体需要宿主给声明表（IlContext）才能编译：没有它"
                         "未声明名不点名、类型不分流，宁可拒绝也不产一份"
                         "看着能跑、语义靠猜的码");
            return false;
        }
        IlEngine il;
        IlCompileResult cr = il.Compile(segName, statements, *ilCtx);
        if (!cr.ok) {
            for (const auto& e : cr.errors)
                err(context, "IL(动作体第 " + std::to_string(e.line) + " 行 " +
                                  std::to_string(e.col) + " 列): " + e.message);
            return false;
        }
        *out = std::move(cr.ops);
        return true;
    };

    // 动作体语言：空串按 ST（旧工程），大小写不敏感；名单只有一处
    //（SfcSupportedActionLanguages）。校验放在编译期是因为 SfcChart 也可以由编辑器
    // 或测试直接搭出来，不一定过 JSON 那道校验。
    auto langIs = [](const std::string& got, const char* want) {
        std::string up;
        for (char ch : got)
            up += static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        return up == want;
    };
    auto actionLangIsIl = [&](const SfcAction& a) { return langIs(a.language, "IL"); };
    auto checkActionLang = [&](const SfcAction& a, const std::string& context) -> bool {
        if (SfcIsValidActionLanguage(a.language)) return true;
        std::string list;
        for (const std::string& l : SfcSupportedActionLanguages())
            list += (list.empty() ? std::string() : " / ") + l;
        err(context, "动作 " + a.name + " 的语言 '" + a.language +
                         "' 不受支持（可用：" + list + "；不填按 ST）");
        return false;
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
    // IEC 演化规则：共享同一前级步的多个转换条件同拍为真时，只允许排序最前的
    // 一个触发；其余 fire 在此抑制。排序键 = (priority 升序, 声明顺序)，与参考
    // matiec 的 transition_list 插入规则一致（未指定 = 0 按序追加，带优先级的按
    // 升序插到第一个严格更大者之前；因此未指定者排在正优先级之前、负优先级之后）。
    // 参考对未带优先级的转换延后复位源步，于是参考里两条"都未指定"且同真的同源
    // 转换会同拍都触发；本项目对同源组一律互斥（图形顺序兜底），这条差异是刻意的
    //（test/sfc_test.cpp 第 10、12 组的断言就是这条语义）。
    std::vector<size_t> rank(c.transitions.size());
    {
        std::vector<size_t> order(c.transitions.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            if (c.transitions[a].priority != c.transitions[b].priority)
                return c.transitions[a].priority < c.transitions[b].priority;
            return a < b;  // 同优先级：图形（声明）顺序
        });
        for (size_t r = 0; r < order.size(); ++r) rank[order[r]] = r;
    }
    std::vector<std::string> effVars(c.transitions.size());
    for (size_t i = 0; i < c.transitions.size(); ++i) {
        std::vector<size_t> blockers;  // 与 i 共享源步且排序更前的转换
        for (size_t j = 0; j < c.transitions.size(); ++j) {
            if (j == i || rank[j] > rank[i]) continue;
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

    // ---- 3.5 进入沿/离开沿与定时量装订 ----
    // activated = X AND NOT P（本拍刚进入该步）；deactivated = NOT X AND P（刚离开）。
    // P 是上一拍结束时的 X（第 6 节保存），所以这两沿就是参考关联段里的
    // activated/desactivated。按需发射，同一步的两沿各共用一份临时量。
    std::map<std::string, std::string> enterVar, leaveVar;
    auto edgeOf = [&](const std::string& stepName, bool enter) -> std::string {
        std::map<std::string, std::string>& m = enter ? enterVar : leaveVar;
        const auto it = m.find(stepName);
        if (it != m.end()) return it->second;
        const std::string v = pre + (enter ? "_act_" : "_dea_") + stepName;
        const std::string t = pre + (enter ? "_actn_" : "_dean_") + stepName;
        Emit(kVarToVar, t, enter ? stepP(stepName) : stepX(stepName));
        Emit(kNot, t, t);
        if (enter) Emit(kAnd, v, stepX(stepName), t);
        else       Emit(kAnd, v, t, stepP(stepName));
        m.emplace(stepName, v);
        return v;
    };
    // 定时量槽名 _<kind>_<动作>_<步>（与 1.5 的动作时间槽 _at_ 同构；同一
    //（动作, 步）挂多次同一限定符时槽同名 —— 各处先写后读，顺序发射不互相污染）
    auto slot = [&](const char* kind, const std::string& act,
                    const std::string& stepName) {
        return pre + "_" + kind + "_" + act + "_" + stepName;
    };

    // 装订（4a）：
    //   L/D   —— 记进入时刻 _t0_<步>（参考在 set_step 里把步的 T.value 清零，等价）。
    //            守卫处每周期重算 elapsed = now - t0，所以"动作时间写变量"与参考
    //            一致：每周期取变量的当前值。
    //   SD/DS —— 进入沿起表：_srt_ = now + 动作时间，armed 位 _srton_ 置 1。参考用
    //            "剩余时间倒数、0 = 无待定"的哨兵（SD, T#0ms 会被静默吞掉），这里
    //            换成显式 armed 位 + 绝对截止时刻：T#0ms 就是"立即"。
    //   DS    —— 再在离开沿撤表（SD 不撤，这是两个限定符的定义差别），见 4d。
    //   SL    —— 置位与复位表在 4b/4c，因为同拍 S/R 冲突要 R 优先。
    std::set<std::string> t0Armed;
    for (const auto& s : c.steps) {
        for (const auto& as : s.actions) {
            if (!SfcIsTimedQualifier(as.qualifier)) continue;
            const auto it = actionCanon.find(ToLowerCopy(as.action));
            if (it == actionCanon.end()) continue;  // 校验已拦截
            const std::string q = as.qualifier;
            if (q == "L" || q == "D") {
                if (!t0Armed.insert(s.name).second) continue;
                Emit(kIfBitSet, edgeOf(s.name, true));
                Emit(kVarToVar, pre + "_t0_" + s.name, now);
                Emit(kEndIf);
            } else if (q == "SD" || q == "DS") {
                const std::string srt = slot("srt", it->second, s.name);
                Emit(kIfBitSet, edgeOf(s.name, true));
                Emit(kVarToVar, srt, now);
                Emit(kAdd, srt, srt, slot("at", it->second, s.name));
                Emit(kVarToLit, slot("srton", it->second, s.name), "", "", 1);
                Emit(kEndIf);
            }
        }
    }

    // ---- 4b. 置位遍（S / SL 置位与复位表 / SD / DS 到点）----
    for (const auto& s : c.steps) {
        for (const auto& as : s.actions) {
            const auto it = actionCanon.find(ToLowerCopy(as.action));
            if (it == actionCanon.end()) continue;  // 校验已拦截
            const std::string flag = pre + "_s_" + it->second;
            const std::string q = as.qualifier;
            if (q == "S") {
                Emit(kIfBitSet, stepX(s.name));
                Emit(kSetBit, flag);
                Emit(kEndIf);
            } else if (q == "SL") {
                // 激活沿置位存储 + 起复位表：t 后自动复位
                const std::string rrt = slot("rrt", it->second, s.name);
                Emit(kIfBitSet, edgeOf(s.name, true));
                Emit(kSetBit, flag);
                Emit(kVarToVar, rrt, now);
                Emit(kAdd, rrt, rrt, slot("at", it->second, s.name));
                Emit(kVarToLit, slot("rrton", it->second, s.name), "", "", 1);
                Emit(kEndIf);
            } else if (q == "SD" || q == "DS") {
                const std::string on = slot("srton", it->second, s.name);
                Emit(kIfBitSet, on);
                Emit(kIfVarGrtVar, slot("srt", it->second, s.name), now);
                Emit(kElse);  // 到点：置位存储 + 收表（只置位一次）
                Emit(kSetBit, flag);
                Emit(kVarToLit, on, "", "", 0);
                Emit(kEndIf);
                Emit(kEndIf);
            }
        }
    }

    // ---- 4c. 复位遍（R / SL 到点复位）—— 置于置位遍之后：同拍冲突 R 优先 ----
    for (const auto& s : c.steps) {
        for (const auto& as : s.actions) {
            const auto it = actionCanon.find(ToLowerCopy(as.action));
            if (it == actionCanon.end()) continue;  // 校验已拦截
            const std::string flag = pre + "_s_" + it->second;
            const std::string q = as.qualifier;
            if (q == "R") {
                Emit(kIfBitSet, stepX(s.name));
                Emit(kClearBit, flag);
                Emit(kEndIf);
            } else if (q == "SL") {
                const std::string on = slot("rrton", it->second, s.name);
                Emit(kIfBitSet, on);
                Emit(kIfVarGrtVar, slot("rrt", it->second, s.name), now);
                Emit(kElse);  // t 到：自动复位（之后可再被 S/SL 置位）
                Emit(kClearBit, flag);
                Emit(kVarToLit, on, "", "", 0);
                Emit(kEndIf);
                Emit(kEndIf);
            }
        }
    }

    // ---- 4d. DS 离开沿撤表 ----
    // 放在到点判定之后：同一拍既到点又离开时，参考的实现次序（周期头先减定时器、
    // 关联段再撤）是到点为先。撤表只停掉未到点的计时，已置位的存储不受影响。
    for (const auto& s : c.steps) {
        for (const auto& as : s.actions) {
            if (as.qualifier != "DS") continue;
            const auto it = actionCanon.find(ToLowerCopy(as.action));
            if (it == actionCanon.end()) continue;  // 校验已拦截
            Emit(kIfBitSet, edgeOf(s.name, false));
            Emit(kVarToLit, slot("srton", it->second, s.name), "", "", 0);
            Emit(kEndIf);
        }
    }

    // ---- 5. 动作守卫 + 体 ----
    // 守卫 = OR(各挂接条件的贡献)。存储类限定符（S/R/SD/DS/SL）的贡献都是存储
    // 标志本身 —— 与参考"state |= stored"一致；L/D 是纯电平（不存储），P0 是
    // 离开沿，N 是激活电平。
    for (const auto& a : c.actions) {
        const std::string guard = pre + "_g_" + a.name;
        const std::string flag = pre + "_s_" + a.name;
        bool hasGuard = false;
        auto contribute = [&](const std::string& cond) {
            if (hasGuard) Emit(kOr, guard, guard, cond);
            else Emit(kVarToVar, guard, cond);
            hasGuard = true;
        };
        for (const auto& s : c.steps) {
            for (const auto& as : s.actions) {
                if (!IEquals(as.action, a.name.c_str())) continue;
                const std::string q = as.qualifier;
                if (q == "S" || q == "R" || q == "SD" || q == "DS" || q == "SL") {
                    contribute(flag);
                } else if (q == "P" || q == "P1") {
                    contribute(edgeOf(s.name, true));  // 激活沿一次
                } else if (q == "P0") {
                    contribute(edgeOf(s.name, false));  // 失活沿一次
                } else if (q == "L" || q == "D") {
                    // L：X AND elapsed < 时间；D：X AND elapsed >= 时间
                    //（参考的 __time_cmp(T.value, t) 同序：比较的两个操作数
                    // 一个来自步、一个每周期现取）
                    const std::string atv = slot("at", a.name, s.name);
                    const std::string el = slot("el", a.name, s.name);
                    const std::string qv = slot("q", a.name, s.name);
                    Emit(kVarToVar, el, now);
                    Emit(kSub, el, el, pre + "_t0_" + s.name);
                    Emit(kVarToLit, qv, "", "", 0);
                    Emit(kIfBitSet, stepX(s.name));
                    Emit(kIfVarGrtVar, atv, el);  // 时间 > 已过 = 还没到点
                    if (q == "L") Emit(kVarToLit, qv, "", "", 1);
                    else {
                        Emit(kElse);
                        Emit(kVarToLit, qv, "", "", 1);
                    }
                    Emit(kEndIf);
                    Emit(kEndIf);
                    contribute(qv);
                } else {  // N
                    contribute(stepX(s.name));
                }
            }
        }
        if (!hasGuard) continue;  // 未被任何步引用（校验已报错）
        // 体（非空时在守卫内执行）
        if (a.body.find_first_not_of(" \t\r\n") != std::string::npos) {
            const std::string ctxName = "动作 " + a.name;
            if (!checkActionLang(a, ctxName)) return r;
            const std::string seg = "SFC_" + pouName + "_A_" + a.name;
            const bool asIl = actionLangIsIl(a);
            std::vector<IrOp> body;
            if (!(asIl ? CompileIl(seg, a.body, ctxName + "（IL）", &body)
                       : CompileSt(seg, a.body, ctxName, &body)))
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
