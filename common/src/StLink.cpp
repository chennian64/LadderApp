// ST_CALL 内联链接器实现。约定见 StLink.hpp 头注释。
#include "ladderapp/common/StLink.hpp"

#include "ladderapp/common/DirectAddr.hpp"

#include <cctype>
#include <functional>
#include <utility>

namespace ladderapp {

namespace {

constexpr int kStCall = 114;   // ir::OP_ST_CALL
constexpr int kSetVarToVar = 5; // INT_SET_VARIABLE_TO_VARIABLE
constexpr int kSetVarToLit = 4; // INT_SET_VARIABLE_TO_LITERAL（EN 缺省注入用）

bool IsJmpFamily(int op) { return op >= ir::OP_JMP && op <= ir::OP_JMP_IF_BIT_SET; }

bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}

bool IsIdent(const std::string& s) {
    if (s.empty()) return false;
    size_t i = 0;
    if (s[0] == '%') {
        // IEC 直接变量（%QX0.3 / %MW8000）：本项目的存储模型里地址就是变量的
        // 另一个名字（AT 声明与裸地址引用归一到同一槽），所以它当然是合法的
        // ST_CALL 实参名——"Q => %QX0.3" 是标准写法，不能卡在链接期。
        for (size_t k = 1; k < s.size(); ++k) {
            const char c = s[k];
            if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '.' ||
                  c == '_'))
                return false;
        }
        return s.size() > 1;
    }
    if (s[0] == '$') {
        // 梯形图编译器内部变量（$rung_top / $oneShot_* / $wf_... 喂养线）：
        // 运行期即普通变量名，ST_CALL 实参侧合法
        i = 1;
        if (s.size() == 1) return false;
    }
    for (; i < s.size(); ++i) {
        const char c = s[i];
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_')) return false;
    }
    return true;
}

// 大小写不敏感查找（IEC 标识符不区分大小写）；命中时 canon 置声明处规范名
bool ContainsCI(const std::vector<std::string>& v, const std::string& s,
                std::string* canon = nullptr) {
    for (const auto& x : v) {
        if (IEquals(x, s.c_str())) {
            if (canon != nullptr) *canon = x;
            return true;
        }
    }
    return false;
}

// "f1=a1,f2=a2" → [(f,a)]；空串 = 无映射。严格校验格式与名字合法性。
bool ParseMapping(const std::string& s,
                  std::vector<std::pair<std::string, std::string>>& out,
                  std::string& err) {
    out.clear();
    err.clear();
    if (s.empty()) return true;
    size_t i = 0;
    for (;;) {
        size_t comma = s.find(',', i);
        if (comma == std::string::npos) comma = s.size();
        std::string item = s.substr(i, comma - i);
        size_t eq = item.find('=');
        if (eq == std::string::npos) {
            err = "参数映射缺少 '=': \"" + item + "\"";
            return false;
        }
        std::string formal = item.substr(0, eq);
        std::string actual = item.substr(eq + 1);
        if (!IsIdent(formal) || !IsIdent(actual)) {
            err = "参数映射名字非法: \"" + item + "\"（形参/实参须为标识符，实参不支持字面量）";
            return false;
        }
        out.emplace_back(std::move(formal), std::move(actual));
        if (comma == s.size()) break;
        i = comma + 1;
    }
    return true;
}

// 里层名字按外层实例前缀重定址："<前缀>_<名字>"。
// 两种名字不能这么拼：
//  · 直接地址（%MW0 一类）是绝对量，加前缀会造出既非标识符也非地址的野名字；
//  · 以 '$' 开头的编译器内部临时量（$st_<POU>_N / $st_<POU>_init）必须保持 '$'
//    打头 —— "w1_$st_Wrap_0" 不是标识符（$ 只能在首位），下一遍展开解析映射时
//    会被整条拒掉：凡是"FB 体内再调 FB/FUNCTION"（组合型 FB，如 PID 调 INTEGRAL）
//    都会在装载期失败。前缀挪到 '$' 之后，两边（定义与引用）走同一个函数，仍一致。
std::string PrefixName(const std::string& nm, const std::string& prefix) {
    if (IsDirectAddrText(nm)) return nm;
    if (!nm.empty() && nm[0] == '$') return "$" + prefix + "_" + nm.substr(1);
    return prefix + "_" + nm;
}

// 把映射串里的**实参侧**按外层实例前缀，形参侧原样保留。
// 用于内嵌 ST_CALL：里层的局部名在外层体内已被前缀，映射的实参必须同步；
// 而"形参=…"的形参是里层 POU 自己的接口名，下一遍展开还要用它查表，不能动。
// 分块（name3 的多段）之间不会把一个 "形参=实参" 对拆开（intcode.cpp 的发射规则），
// 因此可以逐段独立重写；前缀只会让段变长，收集器按 ',' 原样拼回，长度不影响读侧。
std::string PrefixMappingActuals(const std::string& mapping,
                                 const std::string& prefix) {
    if (mapping.empty()) return mapping;
    std::vector<std::pair<std::string, std::string>> pairs;
    std::string err;
    if (!ParseMapping(mapping, pairs, err)) return mapping;  // 非法串留给展开时报错
    std::string out;
    for (size_t i = 0; i < pairs.size(); ++i) {
        if (i) out += ',';
        out += pairs[i].first + "=";
        out += PrefixName(pairs[i].second, prefix);
    }
    return out;
}

// 一段 ops 里出现的全部被调 POU 名（只看描述行 literal==0，续行 name1 为空）
std::vector<std::string> CalleesOf(const std::vector<IrOp>& ops) {
    std::vector<std::string> out;
    for (const auto& o : ops)
        if (o.op == kStCall && o.literal.AsInt() == 0 && !o.name1.empty())
            out.push_back(o.name1);
    return out;
}

bool HasStCall(const std::vector<IrOp>& ops) {
    for (const auto& o : ops)
        if (o.op == kStCall) return true;
    return false;
}

// 被调图 DFS 找环。返回环路径（如 A→B→A）；无环返回空串。
// 只在 pous 里的节点之间连边：指向未定义 POU 的边由展开时报"未定义的 POU"。
std::string FindCallCycle(const std::map<std::string, StLinkedPou>& pous) {
    std::map<std::string, std::vector<std::string>> adj;  // 规范名 -> 被调规范名
    for (const auto& [nm, pou] : pous) {
        std::vector<std::string> eds;
        for (const auto& c : CalleesOf(pou.ops)) {
            auto it = pous.find(c);
            if (it == pous.end()) {  // 大小写可能不同，线性找一次
                bool found = false;
                for (const auto& [k, v] : pous)
                    if (IEquals(k, c.c_str())) { eds.push_back(k); found = true; break; }
                if (!found) continue;
            } else {
                eds.push_back(it->first);
            }
        }
        adj[nm] = std::move(eds);
    }
    // 0=未访问 1=在栈 2=已完成
    std::map<std::string, int> color;
    std::vector<std::string> stack;
    std::string cycle;
    std::function<bool(const std::string&)> dfs = [&](const std::string& u) {
        color[u] = 1;
        stack.push_back(u);
        for (const auto& v : adj[u]) {
            if (color[v] == 1) {  // 回边 -> 从 v 的首次出现处截出环
                size_t from = 0;
                for (size_t i = 0; i < stack.size(); ++i)
                    if (stack[i] == v) { from = i; break; }
                for (size_t i = from; i < stack.size(); ++i) {
                    cycle += cycle.empty() ? "" : " → ";
                    cycle += stack[i];
                }
                cycle += " → " + v;
                stack.pop_back();
                return true;
            }
            if (color[v] == 0 && dfs(v)) { stack.pop_back(); return true; }
        }
        stack.pop_back();
        color[u] = 2;
        return false;
    };
    for (const auto& [nm, eds] : adj)
        if (color[nm] == 0 && dfs(nm)) return cycle;
    return std::string();
}

} // namespace

bool ExpandStCalls(std::vector<IrOp>& ops,
                   const std::map<std::string, StLinkedPou>& pous,
                   std::vector<StLinkError>* errs,
                   std::vector<int>* outLines,
                   std::vector<std::string>* outLinePous,
                   std::map<std::string, int>* fnOrdinals,
                   const std::vector<int>* inLines,
                   const std::vector<std::string>* inLinePous) {
    std::vector<StLinkError> localErrs;
    auto fail = [&](int idx, const std::string& msg) {
        localErrs.push_back({idx, msg});
    };

    // 环检测先行：内联是无条件的展开，环会在装载期无限铺开。
    // 注意这里查的是"实际调用图"（POU 体里的 ST_CALL），不是源码书写顺序。
    if (HasStCall(ops) && !pous.empty()) {
        const std::string cyc = FindCallCycle(pous);
        if (!cyc.empty()) {
            fail(-1, "调用环（POU 互相调用无法内联展开）：" + cyc +
                        "；运行期没有调用栈，请改写为单向调用");
            if (errs) *errs = std::move(localErrs);
            return false;
        }
    }

    // FUNCTION 无实例名时的自动序号：调用方传入共享表则跨段唯一（否则两段各自
    // 从 1 起，同一个 FUNCTION 的局部槽会在两段之间相互别用）
    std::map<std::string, int> localOrdinals;
    std::map<std::string, int>& fnOrdinalsRef =
        fnOrdinals != nullptr ? *fnOrdinals : localOrdinals;

    // 一遍展开：把 in 里的全部 ST_CALL 铺开成 out。归属性数组同步随行。
    auto runPass = [&](const std::vector<IrOp>& in, const std::vector<int>& inL,
                       const std::vector<std::string>& inLP, std::vector<IrOp>& out,
                       std::vector<int>& outL,
                       std::vector<std::string>& outLP) -> bool {
        out.clear();
        outL.clear();
        outLP.clear();
        out.reserve(in.size() + 64);

        // JMP(111-113) 的 literal 是**目标 Op 的绝对下标**（解释器 pc=literal-1 后
        // 由 pc++ 落到 literal），而展开会在段中插入算子 → 下标全体后移。因此：
        //   inToOut[i] = 输入第 i 个 op 在输出里的落点（组头与它的续行/被替换成员
        //                  都记为"这次展开的第一个输出 op"）；
        //   从输入**透传**过来的 JMP（含上一遍已经展开过的 POU 体）目标按 inToOut
        //                  重映射；
        //   本遍刚铺开的 POU 体内 JMP 已按 bodyBase 平移成输出坐标，不再二次映射。
        // 前置假设：POU 体内的跳转只指向体内（ST 的 FOR/WHILE/RETURN/CASE 与 LD 的
        // 梯级跳转都满足），下面对越界体内外跳转会显式报错而不是静默算错。
        std::vector<long long> inToOut(in.size(), -1);
        struct PendingJmp { size_t outIdx; long long targetIn; };
        std::vector<PendingJmp> jmps;

        auto pushThrough = [&](const IrOp& o, int ln, const std::string& lp,
                               size_t inIdx) {
            inToOut[inIdx] = static_cast<long long>(out.size());
            if (IsJmpFamily(o.op)) jmps.push_back({out.size(), o.literal.AsInt()});
            out.push_back(o);
            outL.push_back(ln);
            outLP.push_back(lp);
        };
        // 本次展开自己造出来的算子（输入/输出拷贝）：不是输入 op，既不参与
        // inToOut 映射，也绝不可能是 JMP（只有 kSetVarToVar）
        auto pushSynth = [&](IrOp&& o) {
            out.push_back(std::move(o));
            outL.push_back(-1);
            outLP.emplace_back();
        };

        // ST_CALL 分组：literal=0 描述行 + 其后 literal=1 续行（映射分块，
        // 见 intcode.cpp ELEM_ST_CALL），合并为一个调用后再展开。
        const int n = static_cast<int>(in.size());
        for (int idx = 0; idx < n;) {
            const IrOp& call = in[idx];
            if (call.op != kStCall) {
                pushThrough(call, idx < (int)inL.size() ? inL[idx] : -1,
                            idx < (int)inLP.size() ? inLP[idx] : std::string(),
                            static_cast<size_t>(idx));
                ++idx;
                continue;
            }
            if (call.literal.AsInt() == 1) {
                fail(idx, "孤立的 ST_CALL 续行（缺少描述行）");
                ++idx;
                continue;
            }

            // 收集描述行 + 连续续行
            std::string mappingStr = call.name3;
            int last = idx;
            for (int j = idx + 1; j < n && in[j].op == kStCall &&
                                        in[j].literal.AsInt() == 1; ++j) {
                if (!in[j].name3.empty()) {
                    if (!mappingStr.empty()) mappingStr += ',';
                    mappingStr += in[j].name3;
                }
                last = j;
            }
            const int nextIdx = last + 1;

            const std::string& pouName = call.name1;
            const StLinkedPou* pouPtr = nullptr;  // POU 名大小写不敏感（IEC 标识符）
            for (const auto& [k, v] : pous) {
                if (IEquals(k, pouName.c_str())) { pouPtr = &v; break; }
            }
            if (pouPtr == nullptr) {
                fail(idx, "ST_CALL 引用未定义的 POU '" + pouName + "'");
                idx = nextIdx;
                continue;
            }
            if (pouPtr->declarationOnly) {
                fail(idx, "POU '" + pouName +
                              "' 只有声明没有实现（源码位于 {disable code generation} "
                              "段内，只做接口检查、不产生代码），不能调用");
                idx = nextIdx;
                continue;
            }
            const StLinkedPou& pou = *pouPtr;
            const bool isFunc = !pou.retVar.empty();

            // 前缀：FB 必须显式实例名；FUNCTION 可省略 → 自动 "<POU>_<序号>"
            std::string prefix = call.name2;
            if (prefix.empty()) {
                if (!isFunc) {
                    fail(idx, "FUNCTION_BLOCK '" + pouName + "' 调用缺少实例名");
                    idx = nextIdx;
                    continue;
                }
                prefix = pouName + "_" + std::to_string(++fnOrdinalsRef[pouName]);
            }

            std::vector<std::pair<std::string, std::string>> mapping;
            std::string merr;
            if (!ParseMapping(mappingStr, mapping, merr)) {
                fail(idx, "ST_CALL '" + pouName + "': " + merr);
                idx = nextIdx;
                continue;
            }

            // 形参校验 + 分类：pre = 实参→形参（体前），post = 形参→实参（体后），
            // both = VAR_IN_OUT（体前+体后各一次）。
            // 形参名大小写不敏感，规范化为声明处大小写（体内 Op 用声明名）。
            std::vector<std::pair<std::string, std::string>> pre, post, both;
            bool bad = false;
            // 重复形参必须报错：不查的话同一个前缀槽会被连写两次（后一个静默覆盖
            // 前一个），等于"看着能跑、结果来自另一个实参"。matiec 在
            // print_datatypes_error.cc:167 同样报 Duplicate parameter。
            std::vector<std::string> seen;
            for (const auto& [formal, actual] : mapping) {
                if (ContainsCI(seen, formal)) {
                    fail(idx, "ST_CALL '" + pouName + "': 形参 '" + formal +
                                  "' 重复映射（后一个会静默覆盖前一个）");
                    bad = true;
                    break;
                }
                seen.push_back(formal);
                std::string canon;
                if (isFunc) {
                    // 形参域用 pou.formals（不含 VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL）；
                    // 老产物没填该字段时回退 declaredVars，行为不变。
                    // VAR_IN_OUT 必须先于形参域判定：InOut 名同样进 formals
                    //（varDecls 含 InOut），先命中 domain 会被当成纯输入，
                    // 体内修改静默丢在 前缀_形参 槽里拷不回实参。
                    const auto& domain =
                        pou.formals.empty() ? pou.declaredVars : pou.formals;
                    if (IEquals(formal, pou.retVar.c_str()))
                        post.push_back({pou.retVar, actual});
                    else if (ContainsCI(pou.inOuts, formal, &canon))
                        both.push_back({canon, actual});
                    else if (ContainsCI(domain, formal, &canon))
                        pre.push_back({canon, actual});
                    else if (ContainsCI(pou.declaredVars, formal))
                        fail(idx, "ST_CALL '" + pouName + "': '" + formal +
                                      "' 是 VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL，"
                                      "不能作为实参绑定（形参只能是 VAR/VAR_INPUT）");
                    else {
                        fail(idx, "ST_CALL '" + pouName + "': 未声明形参 '" + formal + "'");
                        bad = true;
                    }
                } else {
                    if (ContainsCI(pou.inputs, formal, &canon))
                        pre.push_back({canon, actual});
                    else if (ContainsCI(pou.outputs, formal, &canon))
                        post.push_back({canon, actual});
                    else if (ContainsCI(pou.inOuts, formal, &canon))
                        both.push_back({canon, actual});
                    else {
                        fail(idx, "ST_CALL '" + pouName + "': '" + formal +
                                      "' 不是 VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT 形参");
                        bad = true;
                    }
                }
            }
            if (bad) {
                idx = nextIdx;
                continue;
            }

            // 体重写只服务"里层局部名"：直接地址与 '$' 临时量的特殊处理见 PrefixName
            auto renamed = [&](const std::string& nm) { return PrefixName(nm, prefix); };

            // 被这次展开消费的整组（描述行 + 续行）在输出里统一落到"展开的第一个
            // 算子"处：跳转理论上不会指向续行，但映射必须有定义，不能留 -1。
            const long long headOut = static_cast<long long>(out.size());
            for (int gi = idx; gi <= last && gi < n; ++gi) inToOut[gi] = headOut;

            // EN 缺省为真：IEC 里不写 EN 就是无条件调用。不补这一条，前缀槽
            // prefix_EN 会留着**上一次调用**的值 —— 上次传 FALSE、这次不写，体就
            // 静默不执行，属于"看着没生效"最难查的那一类。
            {
                std::string enCanon;
                if (!ContainsCI(seen, "EN") && ContainsCI(pou.inputs, "EN", &enCanon)) {
                    IrOp c;
                    c.op = kSetVarToLit;
                    c.name1 = renamed(enCanon);
                    c.literal = IrValue(1);
                    pushSynth(std::move(c));
                }
            }

            // 1) 输入注入（VAR_INPUT + VAR_IN_OUT 拷入）
            for (const auto& grp : {&pre, &both}) {
                for (const auto& [formal, actual] : *grp) {
                    IrOp c;
                    c.op = kSetVarToVar;
                    c.name1 = renamed(formal);
                    c.name2 = actual;
                    pushSynth(std::move(c));
                }
            }

            // 2) POU 体：全部名字重定址，JMP 目标平移。体内再出现的 ST_CALL 保留
            //    给下一遍展开，但实参侧/实例名必须先按本层前缀走（name1 与形参
            //    侧不动，它们要在下一遍里继续查表）。
            //    行号归属：体 op = POU 本地源码行号 + POU 名（FB 行断点映射）
            const long long bodyBase = static_cast<long long>(out.size());
            bool bodyBad = false;
            for (size_t bi = 0; bi < pou.ops.size(); ++bi) {
                const IrOp& b = pou.ops[bi];
                IrOp c = b;
                if (b.op == kStCall) {
                    // 描述行/续行都只重写 name3（实参侧）；FB 的实例名 name2 同样
                    // 是"里层视角"的名字，必须一起前缀，否则跨实例状态会串在一起
                    c.name3 = PrefixMappingActuals(b.name3, prefix);
                    if (!b.name2.empty()) c.name2 = renamed(b.name2);
                    out.push_back(std::move(c));
                    outL.push_back(bi < pou.opLines.size() ? pou.opLines[bi] : -1);
                    outLP.push_back(pouName);
                    continue;   // 上面已 push，跳过公共尾部处理（循环的 ++bi 照常）
                }
                // OP_ELEM_APPEND_STR 的 name1 是常量片段（".成员"/"[下标]"）而非
                // 标识符，必须豁免重定址（name2 目标变量照常重定址）
                if (!c.name1.empty() && c.op != ir::OP_ELEM_APPEND_STR)
                    c.name1 = renamed(c.name1);
                if (!c.name2.empty()) c.name2 = renamed(c.name2);
                if (!c.name3.empty()) c.name3 = renamed(c.name3);
                if (IsJmpFamily(c.op)) {
                    // 体内跳转的目标必须是体内相对下标（ST/LD 的生成器都保证这点）；
                    // 越界说明产物本身畸形 —— 报出来，不能让它静默平移到段外
                    const long long rel = c.literal.AsInt();
                    if (rel < 0 || rel >= static_cast<long long>(pou.ops.size())) {
                        fail(static_cast<int>(idx), "POU '" + pouName +
                                        "' 体内的跳转目标 #" + std::to_string(rel) +
                                        " 越出体外（体内共 " +
                                        std::to_string(pou.ops.size()) + " 个 Op）");
                        bodyBad = true;
                        break;
                    }
                    c.literal = IrValue(rel + bodyBase);
                }
                out.push_back(std::move(c));
                outL.push_back(bi < pou.opLines.size() ? pou.opLines[bi] : -1);
                outLP.push_back(pouName);
            }
            if (bodyBad) {
                idx = nextIdx;
                continue;
            }

            // 3) 输出/返回值拷出（VAR_OUTPUT + VAR_IN_OUT 拷出）
            for (const auto& grp : {&post, &both}) {
                for (const auto& [formal, actual] : *grp) {
                    IrOp c;
                    c.op = kSetVarToVar;
                    c.name1 = actual;
                    c.name2 = renamed(formal);
                    pushSynth(std::move(c));
                }
            }

            idx = nextIdx;
        }

        // 输入侧 JMP 的目标全部按 inToOut 重映射（此时 out 里已经不再有未展开的
        // 组，插入量已定）。目标越界同样报错而不是留个悬空下标。
        for (const auto& j : jmps) {
            const long long t = j.targetIn;
            if (t < 0 || t >= static_cast<long long>(inToOut.size()) ||
                inToOut[t] < 0) {
                fail(static_cast<int>(t), "跳转目标 #" + std::to_string(t) +
                              " 越界或落在未展开的位置");
                continue;
            }
            out[j.outIdx].literal = IrValue(inToOut[t]);
        }
        return localErrs.empty();
    };

    // 多遍直到段内不再含 ST_CALL。无环时上界是调用深度，这里给到
    // "POU 数 + 2"，超出即说明图分析没兜住（宁可报错也不要铺开不完的循环）。
    std::vector<IrOp> cur = ops;
    std::vector<int> curL = inLines != nullptr ? *inLines : std::vector<int>{};
    std::vector<std::string> curLP =
        inLinePous != nullptr ? *inLinePous : std::vector<std::string>{};
    std::vector<IrOp> nxt;
    std::vector<int> nxtL;
    std::vector<std::string> nxtLP;
    const size_t maxPasses = pous.size() + 2;
    size_t passes = 0;
    while (HasStCall(cur)) {
        if (++passes > maxPasses) {
            fail(-1, "ST_CALL 展开未在 " + std::to_string(maxPasses) +
                        " 遍内收敛（调用链过深或存在未被检出的环）");
            break;
        }
        if (!runPass(cur, curL, curLP, nxt, nxtL, nxtLP)) break;
        cur.swap(nxt);
        curL.swap(nxtL);
        curLP.swap(nxtLP);
    }
    if (HasStCall(cur)) cur = ops;   // 出错路径：保持"失败不落盘"的契约

    if (!localErrs.empty()) {
        if (errs) *errs = std::move(localErrs);
        return false;  // ops 保持原样
    }
    if (outLines) *outLines = std::move(curL);
    if (outLinePous) *outLinePous = std::move(curLP);
    ops.swap(cur);
    return true;
}

} // namespace ladderapp
