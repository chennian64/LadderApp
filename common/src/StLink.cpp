// ST_CALL 内联链接器实现。约定见 StLink.hpp 头注释。
#include "ladderapp/common/StLink.hpp"

#include "ladderapp/common/DirectAddr.hpp"

#include <algorithm>
#include <cctype>
#include <functional>
#include <utility>

namespace ladderapp {

namespace {

constexpr int kStCall = 114;   // ir::OP_ST_CALL
constexpr int kSetVarToVar = 5; // INT_SET_VARIABLE_TO_VARIABLE
constexpr int kSetVarToLit = 4; // INT_SET_VARIABLE_TO_LITERAL（EN 缺省注入用）
constexpr int kFVarToVar = ir::OP_FVAR_TO_VAR;  // 138：浮点槽拷贝
constexpr int kStrAssign = ir::OP_STR_ASSIGN;   // 166：字符串槽拷贝（aux=容量|宽标记）
constexpr int kEnoPush = 188;   // OP_ENO_PUSH：压入当次调用的 ENO 槽名
constexpr int kEnoPop = 189;    // OP_ENO_POP ：该次调用正常结束

bool IsJmpFamily(int op) { return op >= ir::OP_JMP && op <= ir::OP_JMP_IF_BIT_SET; }

// name3 承载**常量模式字**而非变量名的 Op（约定见 IrModel.hpp 各 Op 注释）：
// 大小写 "U"/"L"、裁剪 "L"/"R"、千分位 ""/"L"。体重写时这些必须豁免
// rebaseName，否则被前缀成 "fb_L" 之类而失效。注意 OP_FILE_OPEN 的 name3
// 也是**实参槽名**（模式串在槽值里，见 StCodegen __FILE_OPEN 发射点），
// 必须照常改址，不在此列。
bool IsModeName3Op(int op) {
    return op == ir::OP_STR_CASE || op == ir::OP_STR_TRIM ||
           op == ir::OP_STR_ADD_DELIM || op == ir::OP_STR_SUB_DELIM;
}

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
    // 基名：字母/下划线开头的标识符
    if (!(std::isalpha(static_cast<unsigned char>(s[i])) || s[i] == '_'))
        return false;
    for (; i < s.size(); ++i) {
        const char c = s[i];
        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_') continue;
        if (c == '.') {
            // 结构体成员段：'.' 后必须是标识符
            if (i + 1 >= s.size()) return false;
            ++i;
            if (!(std::isalpha(static_cast<unsigned char>(s[i])) || s[i] == '_'))
                return false;
            ++i;
            while (i < s.size() &&
                   (std::isalnum(static_cast<unsigned char>(s[i])) || s[i] == '_'))
                ++i;
            --i;  // 抵消 for 的 ++i
            continue;
        }
        if (c == '[') {
            // 常量下标段：'[' 后允许负号 + 至少一位数字 + ']'
            size_t k = i + 1;
            if (k < s.size() && s[k] == '-') ++k;
            if (k >= s.size() || !std::isdigit(static_cast<unsigned char>(s[k])))
                return false;
            while (k < s.size() && std::isdigit(static_cast<unsigned char>(s[k])))
                ++k;
            if (k >= s.size() || s[k] != ']') return false;
            i = k;
            continue;
        }
        return false;
    }
    return true;
}

// 大小写不敏感查找（IEC 标识符不区分大小写）；命中时 canon 置声明处规范名
static bool ContainsCI(const std::vector<std::string>& v, const std::string& s,
                       std::string* canon = nullptr) {
    for (const auto& x : v) {
        if (IEquals(x, s.c_str())) {
            if (canon != nullptr) *canon = x;
            return true;
        }
    }
    return false;
}

} // namespace

// 标准功能块的引脚在 IEC 61131-3 第 2 版与第 3 版之间改过名。标准库已统一按
// 第 3 版声明（RESET/LOAD/SET1/RESET1/EN），但现场存量工程与老上位机的图形是
// 按第 2 版拼的（R/LD/S1/R1/IN）—— 直接改名会让它们全部报"未声明形参"。
// 这里给出**旧名 → 新名**的单向别名，命中时按新名绑定（同一个槽，不是两个）。
//
// 为什么是单向：库里已经不存在旧名了，别名只用于"兼容旧写法"；反过来（工程写
// 新名、库里是旧名）不存在这个组合。IN 在这里是安全的 —— 带 IN 形参的 TON/TOF/TP
// 会被 ContainsCI 先命中，走不到别名。
const char* StFormalAlias(const std::string& name) {
    static const std::pair<const char*, const char*> kAliases[] = {
        {"R", "RESET"},     // CTU / CTUD
        {"LD", "LOAD"},     // CTD / CTUD
        {"S1", "SET1"},     // SR
        {"R1", "RESET1"},   // RS
        {"S", "SET"},       // RS
        // 这里**没有** {"IN","EN"}：RTC 的标准引脚在第 3 版是 EN，但 stengine 给
        // 每个 FB 注入的隐式使能门也叫 EN（体首 ENO := EN + IF EN THEN 包体）。
        // 两个 EN 语义不同（一个是"使能输出/保持时间"，一个是"这段体跑不跑"），
        // 靠别名把它们并到一起会让 EN=FALSE 的调用把 RTC 的 ELSE 分支一起吞掉。
        // 结果：RTC 保留第 2 版的 IN，其余标准引脚照第 3 版改名。
    };
    for (const auto& a : kAliases)
        if (IEquals(a.first, name.c_str())) return a.second;
    return nullptr;
}

// 形参查找（含标准引脚别名回退）。canon 给声明处的规范名 —— 调用方要拿它去
// 拼前缀槽名，给别名会拼出 <实例>_R 这种不存在的槽。
bool StFindFormal(const std::vector<std::string>& v, const std::string& s,
                  std::string* canon) {
    if (ContainsCI(v, s, canon)) return true;
    const char* alias = StFormalAlias(s);
    if (alias != nullptr && ContainsCI(v, alias, canon)) return true;
    return false;
}

namespace {

// 展开器内部沿用旧名（少改几处调用点），语义与上面两个公开入口一致
const char* FormalAlias(const std::string& n) { return StFormalAlias(n); }
bool FindFormal(const std::vector<std::string>& v, const std::string& s,
                std::string* canon = nullptr) {
    return StFindFormal(v, s, canon);
}

// 不要在这里加"别名归一表"来给判重键用：别名是上下文相关的（同一个 IN
// 对 TOUPPER 是 IN、对 RTC 才是 EN），拿一张全局表归一会在 seen 里塞进目标块
// 根本没有的名字，进而误伤"EN 缺省为真"的注入。判重键只能是解析出来的 canon。

// "f1=a1,f2=a2" → [(f,a)]；空串 = 无映射。严格校验格式与名字合法性。
// 空实参（"f="）跳过：未连接的形参不该进 ST 展开（IEC 语义 —— 未连接即用
// 形参默认值/实例原值，不是传一个空名进去）。来源：LD 侧默认映射（输入/输出
// 都不预填实参），FBD 侧未接的插槽也会这样落盘。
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
        if (!actual.empty()) {
            if (!IsIdent(formal) || !IsIdent(actual)) {
                // 时长字面量（T#2s）在梯形图/FBD 侧就已物化进暂存槽（见 intcode.cpp 的
                // StCallMapping 与 FbdCompiler 的常量节点），能走到这里的字面量只剩裸
                // 数字和写错的文本 —— 报错提示"怎么写才对"，别让人以为 T# 不被支持。
                err = "参数映射名字非法: \"" + item + "\"（形参/实参须为标识符；时长实参写 T#2s 这类标准格式）";
                return false;
            }
            out.emplace_back(std::move(formal), std::move(actual));
        }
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

// 把映射串里的**实参侧**按本层重定址规则改写，形参侧原样保留。
// 用于内嵌 ST_CALL：里层的局部名在外层体内已被重定址，映射的实参必须同步；
// 而"形参=…"的形参是里层 POU 自己的接口名，下一遍展开还要用它查表，不能动。
// rebase 同时覆盖：普通局部名加前缀、聚合 VAR_IN_OUT 形参基名替换为实参、
// 全局/外部名豁免、'$' 临时量与直接地址的特殊拼法。
// 分块（name3 的多段）之间不会把一个 "形参=实参" 对拆开（intcode.cpp 的发射规则），
// 因此可以逐段独立重写；收集器按 ',' 原样拼回，长度不影响读侧。
std::string RebaseMappingActuals(
    const std::string& mapping,
    const std::function<std::string(const std::string&)>& rebase) {
    if (mapping.empty()) return mapping;
    std::vector<std::pair<std::string, std::string>> pairs;
    std::string err;
    if (!ParseMapping(mapping, pairs, err)) return mapping;  // 非法串留给展开时报错
    std::string out;
    for (size_t i = 0; i < pairs.size(); ++i) {
        if (i) out += ',';
        out += pairs[i].first + "=";
        out += rebase(pairs[i].second);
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
                   const std::vector<std::string>* inLinePous,
                   std::vector<std::string>* outElem,
                   const std::vector<std::string>* inElem,
                   const std::set<std::string>* expandOnly) {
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
    bool expandedAny = false;   // 批BP：每遍的重置在循环里；铺开后置 true
    auto runPass = [&](const std::vector<IrOp>& in, const std::vector<int>& inL,
                       const std::vector<std::string>& inLP,
                       const std::vector<std::string>& inE, std::vector<IrOp>& out,
                       std::vector<int>& outL,
                       std::vector<std::string>& outLP,
                       std::vector<std::string>& outE) -> bool {
        out.clear();
        outL.clear();
        outLP.clear();
        outE.clear();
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
                               const std::string& le, size_t inIdx) {
            inToOut[inIdx] = static_cast<long long>(out.size());
            if (IsJmpFamily(o.op)) jmps.push_back({out.size(), o.literal.AsInt()});
            out.push_back(o);
            outL.push_back(ln);
            outLP.push_back(lp);
            outE.push_back(le);
        };
        // 本次展开自己造出来的算子（输入/输出拷贝）：不是输入 op，既不参与
        // inToOut 映射，也绝不可能是 JMP（只有 kSetVarToVar）
        auto pushSynth = [&](IrOp&& o) {
            out.push_back(std::move(o));
            outL.push_back(-1);
            outLP.emplace_back();
            outE.emplace_back();
        };

        // ST_CALL 分组：literal=0 描述行 + 其后 literal=1 续行（映射分块，
        // 见 intcode.cpp ELEM_ST_CALL），合并为一个调用后再展开。
        auto inExpandOnly = [&](const std::string& nm) -> bool {
            if (expandOnly == nullptr) return true;
            if (expandOnly->find(nm) != expandOnly->end()) return true;
            for (const auto& k : *expandOnly)
                if (IEquals(k, nm.c_str())) return true;
            return false;
        };
        const int n = static_cast<int>(in.size());
        for (int idx = 0; idx < n;) {
            const IrOp& call = in[idx];
            // 批BP：expandOnly 名单外的调用**整组原样留下**（含 literal=1 续行），
            // 交给下游那一次真展开（设备侧运行期自己展工程具名 POU）。这里若不
            // 连续行一起放过，续行会被下面判成"孤立的 ST_CALL 续行"而误报链接错。
            if (call.op != kStCall || !inExpandOnly(call.name1)) {
                pushThrough(call, idx < (int)inL.size() ? inL[idx] : -1,
                            idx < (int)inLP.size() ? inLP[idx] : std::string(),
                            idx < (int)inE.size() ? inE[idx] : std::string(),
                            static_cast<size_t>(idx));
                ++idx;
                if (call.op == kStCall) {
                    while (idx < n && in[idx].op == kStCall &&
                           in[idx].literal.AsInt() == 1) {
                        pushThrough(in[idx], idx < (int)inL.size() ? inL[idx] : -1,
                                    idx < (int)inLP.size() ? inLP[idx] : std::string(),
                                    idx < (int)inE.size() ? inE[idx] : std::string(),
                                    static_cast<size_t>(idx));
                        ++idx;
                    }
                }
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
            // 精确匹配优先，其次才大小写不敏感：IEC 标识符大小写不敏感，而调用
            // 方（编辑器 CompileFbBatch / runtime LoadAndCompile）都按"工程同名
            // 覆盖库版本"建表，pous 里同名条目最多一条 —— 但工程写 Fifo、标准库里
            // 有 FIFO 时，线性 IEquals 扫描按 map 键序先撞上库版本（'I' < 'i'），
            // 形参表就变成库那一套，调用点形参被判成不存在。所以先精确再回退。
            auto exact = pous.find(pouName);
            if (exact != pous.end()) {
                pouPtr = &exact->second;
                expandedAny = true;   // 批BP：这一遍确实铺开了一段体（收工判据）
            } else {
                for (const auto& [k, v] : pous) {
                    if (IEquals(k, pouName.c_str())) {
                        pouPtr = &v;
                        expandedAny = true;
                        break;
                    }
                }
            }
            if (pouPtr == nullptr) {
                fail(idx, "ST_CALL 引用未定义的 POU '" + pouName + "'");
                idx = nextIdx;
                continue;
            }
            // 批BP：调用点那枚元件的归属（体内每条 Op 继承它；没传归属表时为空串 =
            // 与改动前逐字节一致）
            const std::string callOwner =
                idx < (int)inE.size() ? inE[idx] : std::string();
            if (pouPtr->declarationOnly) {
                fail(idx, "POU '" + pouName +
                              "' 只有声明没有实现（源码位于 {disable code generation} "
                              "段内，只做接口检查、不产生代码），不能调用");
                idx = nextIdx;
                continue;
            }
            const StLinkedPou& pou = *pouPtr;
            // isFunction 来自链接目录（VOID 函数 retVar 为空，不能只靠 retVar 判）
            const bool isFunc = pou.isFunction;

            // 前缀：FB 必须显式实例名；FUNCTION 可省略 → 自动 "<POU>_<序号>"。
            // PROGRAM 成员（programScope）没有实例：name2 空就是空前缀。
            std::string prefix = call.name2;
            if (prefix.empty()) {
                if (pou.programScope) {
                    prefix = "";
                } else {
                    if (!isFunc) {
                        fail(idx, "FUNCTION_BLOCK '" + pouName + "' 调用缺少实例名");
                        idx = nextIdx;
                        continue;
                    }
                    prefix = pouName + "_" +
                             std::to_string(++fnOrdinalsRef[pouName]);
                }
            }
            // 方法（OOP）：name2 是**接收者的实例前缀** —— 类的实例状态（成员槽）与
            // FB 的实例状态同构，所以按名字前缀化会落到 "<实例>_<成员>"，那正是我们要
            // 的。但方法的形参/返回槽/临时量不是实例状态：它们必须是**每次调用一份**，
            // 且不能与成员同名撞在同一个槽上（成员 x 与方法局部 x 会互相覆盖）。所以
            // 方法体里除 __self* 之外的名字按**调用点序号**给前缀（与 FUNCTION 省略
            // 实例名时的自动前缀同机制、同一张序号表，跨段唯一）。
            const bool isMethod = isFunc && !pou.selfVar.empty();
            const std::string localPrefix =
                isMethod ? pouName + "_" + std::to_string(++fnOrdinalsRef[pouName])
                         : prefix;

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
                // 判重**必须在解析出规范名之后**做，且判重键只能是规范名。
                //
                // 为什么不能用一张全局的"别名归一表"当判重键：别名是**上下文相关**的。
                // IN→EN 只在 RTC 这种"新名是 EN、库里没有 IN"的块上成立；对 TOUPPER /
                // SplitStr / Timer 这些**真的有 IN 形参**的块，IN 就是 IN。若把 IN 一律
                // 归一成 EN，seen 里会躺着一个凭空出现的 "EN"，下面"EN 缺省为真"的注入
                // 就以为调用方已经绑过 EN 而跳过 —— 那些块**整个体都不执行**，
                // 表现为所有输出保持初值（曾经的 stengine_test 20 处失败）。
                // 先解析（拿到声明处拼写 canon）+ 定方向，**再**判重 —— 判重键
                // 只能是 canon：别名是不是成立取决于目标块的形参表，解析之前
                // 谁也不知道 IN 到底该叫 IN 还是 EN。
                std::string canon;
                enum class Dir { None, Pre, Post, Both };
                Dir dir = Dir::None;
                if (isFunc) {
                    // 形参域用 pou.formals（不含 VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL）；
                    // 老产物没填该字段时回退 declaredVars，行为不变。
                    // VAR_IN_OUT 必须先于形参域判定：InOut 名同样进 formals
                    //（varDecls 含 InOut），先命中 domain 会被当成纯输入，
                    // 体内修改静默丢在 前缀_形参 槽里拷不回实参。
                    // VAR_OUTPUT（含注入的 ENO）同理：Dir::Out 也进 formals，
                    // 不先判 outputs 会落进 pre——体首 ENO := EN 写进前缀槽后
                    // 没有拷回调用点的 '=> ' 临时槽，ENO 恒读到残留值。
                    const auto& domain =
                        pou.formals.empty() ? pou.declaredVars : pou.formals;
                    if (IEquals(formal, pou.retVar.c_str())) {
                        canon = pou.retVar;
                        dir = Dir::Post;
                    } else if (ContainsCI(pou.inOuts, formal, &canon)) {
                        dir = Dir::Both;
                    } else if (ContainsCI(pou.outputs, formal, &canon)) {
                        dir = Dir::Post;
                    } else if (ContainsCI(domain, formal, &canon)) {
                        dir = Dir::Pre;
                    } else if (ContainsCI(pou.declaredVars, formal)) {
                        fail(idx, "ST_CALL '" + pouName + "': '" + formal +
                                      "' 是 VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL，"
                                      "不能作为实参绑定（形参只能是 VAR/VAR_INPUT）");
                    } else {
                        fail(idx, "ST_CALL '" + pouName + "': 未声明形参 '" + formal + "'");
                        bad = true;
                    }
                } else {
                    // FB 走 FindFormal：标准功能块的引脚在 IEC 61131-3 第 2/3 版
                    // 之间改过名（R→RESET、LD→LOAD、S1→SET1、R1→RESET1、IN→EN），
                    // 旧名经别名通道绑到同一个前缀槽，存量工程不必逐条改写。
                    if (FindFormal(pou.inputs, formal, &canon)) {
                        dir = Dir::Pre;
                    } else if (FindFormal(pou.outputs, formal, &canon)) {
                        dir = Dir::Post;
                    } else if (FindFormal(pou.inOuts, formal, &canon)) {
                        dir = Dir::Both;
                    } else {
                        fail(idx, "ST_CALL '" + pouName + "': '" + formal +
                                      "' 不是 VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT 形参");
                        bad = true;
                    }
                }
                if (bad) break;
                if (dir == Dir::None) continue;   // 已报错（VAR_TEMP 那类）
                if (ContainsCI(seen, canon)) {
                    fail(idx, "ST_CALL '" + pouName + "': 形参 '" + formal +
                                  "' 重复映射（后一个会静默覆盖前一个）");
                    bad = true;
                    break;
                }
                seen.push_back(canon);
                switch (dir) {
                case Dir::Pre:  pre.push_back({canon, actual});  break;
                case Dir::Post: post.push_back({canon, actual}); break;
                case Dir::Both: both.push_back({canon, actual}); break;
                case Dir::None: break;
                }
            }
            if (bad) {
                idx = nextIdx;
                continue;
            }

            // 聚合形参分流（元数据由编译器随签名提供；老 POU 不带即全标量，
            // 行为与历史一致）：
            //  · bothAgg：聚合 VAR_IN_OUT（结构体/数组）——不做体前/体后单槽拷贝，
            //    铺体时把体内以该形参为基名的访问按标识符段边界整串替换为实参
            //    平面名（真按引用："sp.Id"→"<实参>.Id"，"p[2]"→"<实参>[2]"）；
            //  · preAgg：聚合 VAR_INPUT——按编译器给的逐槽计划搬入，整数/浮点/
            //    字符串各走对应拷贝算子（单槽整数拷贝会把浮点槽清零）。
            std::vector<std::pair<std::string, std::string>> bothAgg;
            struct PreAggInj {
                std::string formal;
                std::string actual;
                const StLinkedAggPlan* plan;
            };
            std::vector<PreAggInj> preAgg;
            std::vector<PreAggInj> postAgg;   // 复用同一形态：聚合 VAR_OUTPUT 拷回
            {
                std::vector<std::pair<std::string, std::string>> kept;
                for (auto& pr : both) {
                    if (ContainsCI(pou.inOutAgg, pr.first))
                        bothAgg.push_back(std::move(pr));
                    else
                        kept.push_back(std::move(pr));
                }
                both.swap(kept);
                kept.clear();
                for (auto& pr : pre) {
                    const StLinkedAggPlan* plan = nullptr;
                    for (const auto& pl : pou.inputAgg) {
                        if (IEquals(pl.formal, pr.first.c_str())) {
                            plan = &pl;
                            break;
                        }
                    }
                    if (plan != nullptr)
                        preAgg.push_back({pr.first, pr.second, plan});
                    else
                        kept.push_back(std::move(pr));
                }
                pre.swap(kept);
                kept.clear();
                for (auto& pr : post) {
                    const StLinkedAggPlan* plan = nullptr;
                    for (const auto& pl : pou.outputAgg) {
                        if (IEquals(pl.formal, pr.first.c_str())) {
                            plan = &pl;
                            break;
                        }
                    }
                    if (plan != nullptr)
                        postAgg.push_back({pr.first, pr.second, plan});
                    else
                        kept.push_back(std::move(pr));
                }
                post.swap(kept);
            }

            // 体重写只服务"里层局部名"：直接地址与 '$' 临时量的特殊处理见 PrefixName。
            // sharedVars（全局/外部）是共享作用域：加前缀会把全局拷成每次调用一份，
            // FUNCTION/FB 体内写它就写到那份拷贝里，调用方永远看不见（同 FB 实例化
            // 的判据，见 StCodegen 铺 result.sharedVars 处的注释）。成员/下标平面名
            // （"g.f[0]"）按标识符段边界判共享，不能把 "g" 当整串查不到就加前缀。
            auto sharedAt = [&](const std::string& nm) {
                for (const auto& sv : pou.sharedVars) {
                    if (IEquals(nm, sv.c_str())) return true;
                    if (nm.size() > sv.size() &&
                        IEquals(nm.substr(0, sv.size()), sv.c_str()) &&
                        (nm[sv.size()] == '.' || nm[sv.size()] == '['))
                        return true;
                }
                return false;
            };
            auto renamed = [&](const std::string& nm) {
                if (sharedAt(nm)) return nm;
                // OOP：方法体/类体内的实例自我前缀 __self 就是 name2（实例名）的别名。
                // 方法体里的裸成员访问在编译期被改写成 __self_<成员>（编译期就知道
                // 它是本类实例的槽），展开时直接折成 <实例前缀>_<成员> —— 不能走普通
                // 前缀化，那会拼出 <实例>___self_<成员>（多一层、指向不存在的槽）。
                // 单独出现的 __self 只在"方法里再调本类/基类方法"时作为 name2 出现
                // （THIS.M() / SUPER.M()），折成实例前缀本身。
                if (!pou.selfVar.empty()) {
                    if (nm == pou.selfVar) return prefix;
                    if (nm.size() > pou.selfVar.size() + 1 &&
                        nm.compare(0, pou.selfVar.size(), pou.selfVar) == 0 &&
                        nm[pou.selfVar.size()] == '_') {
                        // PROGRAM 成员：__self_x → x（剥掉下划线）；
                        // FB 方法：__self_x → <实例>_x
                        if (prefix.empty())
                            return nm.substr(pou.selfVar.size() + 1);
                        return prefix + nm.substr(pou.selfVar.size());   // 含 '_'
                    }
                }
                // 普通名（含方法自己的形参/返回槽/临时量）：方法按调用点序号前缀化
                //（localPrefix），FB/FUNCTION 按实例前缀（两者相同）。
                return PrefixName(nm, localPrefix);
            };
            // 聚合 IN_OUT 的形参基名 → 实参平面名（长名优先，避免 "p" 抢先匹配
            // "pos"）。替换在标识符段边界发生（下一字符必须是 '.'/'['/串尾），
            // 允许链式：里层把外层聚合形参再传下去时，映射实参经一次 rebase 即可
            // 穿透多层。
            std::vector<std::pair<std::string, std::string>> aggRefs = bothAgg;
            std::sort(aggRefs.begin(), aggRefs.end(),
                      [](const std::pair<std::string, std::string>& a,
                         const std::pair<std::string, std::string>& b) {
                          return a.first.size() > b.first.size();
                      });
            auto rebaseName = [&](const std::string& nmIn) -> std::string {
                std::string nm = nmIn;
                if (IsDirectAddrText(nm)) return nm;
                if (!nm.empty() && nm[0] == '$') return renamed(nm);
                bool rebased = false;
                for (int guard = 0; guard < static_cast<int>(aggRefs.size()) + 2;
                     ++guard) {
                    bool hit = false;
                    for (const auto& [f, act] : aggRefs) {
                        const bool same = IEquals(nm, f.c_str());
                        const bool boundary =
                            nm.size() > f.size() &&
                            IEquals(nm.substr(0, f.size()), f.c_str()) &&
                            (nm[f.size()] == '.' || nm[f.size()] == '[');
                        if (same || boundary) {
                            nm = act + nm.substr(f.size());
                            hit = true;
                            rebased = true;
                            break;
                        }
                    }
                    if (!hit) break;
                }
                // 改址命中的名字属于调用方作用域（实参平面名），加前缀会写成
                // "ia_b[0]" 这种两边对不上的槽；只有没动过的里层局部名才需要前缀。
                return rebased ? nm : renamed(nm);
            };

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

            // ENO 上下文：被调体有 ENO 形参时把它的槽名压进解释器的调用栈。
            // 运行期故障（子界越界/空引用/数组越界/未知 Op）会把栈上全部 ENO 置 0
            // 再停段，于是"这次调用失败了"能沿调用链传到调用方乃至最高层，而不是
            // 只留下一句日志。见 ir::OP_ENO_PUSH 与 IrInterpreter::Fault。
            {
                std::string enoCanon;
                if (ContainsCI(pou.outputs, "ENO", &enoCanon)) {
                    IrOp c;
                    c.op = kEnoPush;
                    c.name1 = renamed(enoCanon);
                    pushSynth(std::move(c));
                }
            }

            // 1) 输入注入（VAR_INPUT + 标量 VAR_IN_OUT 拷入；聚合 IN_OUT 无拷贝，
            //    它在铺体时直接改址到实参存储）
            for (const auto& grp : {&pre, &both}) {
                for (const auto& [formal, actual] : *grp) {
                    IrOp c;
                    c.op = kSetVarToVar;
                    c.name1 = renamed(formal);
                    c.name2 = actual;
                    pushSynth(std::move(c));
                }
            }
            // 聚合 VAR_INPUT：按逐槽计划把实参叶子槽搬进前缀形参空间。实参侧是
            // 调用点已经生成好的临时空间（"$t<N>.Id"/"$t<N>[0]"），多层展开时
            // 它随普通名字一起被前缀，两侧始终同拼法。
            for (const PreAggInj& pa : preAgg) {
                for (const StLinkedAggSlot& s : pa.plan->leaves) {
                    IrOp c;
                    c.op = s.kind == 1 ? kFVarToVar
                           : s.kind == 2 ? kStrAssign : kSetVarToVar;
                    c.name1 = renamed(pa.formal) + s.suffix;
                    c.name2 = pa.actual + s.suffix;
                    c.aux = s.cap;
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
                    // 是"里层视角"的名字，必须一起前缀，否则跨实例状态会串在一起。
                    // 实参若是被调方的全局/外部名或聚合 IN_OUT 形参，按 rebase
                    // 规则豁免/整串改址。
                    c.name3 = RebaseMappingActuals(b.name3, rebaseName);
                    if (!b.name2.empty()) c.name2 = renamed(b.name2);
                    out.push_back(std::move(c));
                    outL.push_back(bi < pou.opLines.size() ? pou.opLines[bi] : -1);
                    outLP.push_back(pouName);
                    outE.emplace_back();   // body op belongs to no element on this segment's canvas
                    continue;   // 上面已 push，跳过公共尾部处理（循环的 ++bi 照常）
                }
                // OP_ELEM_APPEND_STR 的 name1 是常量片段（".成员"/"[下标]"）而非
                // 标识符，必须豁免重定址（name2 目标变量照常重定址）。
                // name3 同理有一类**模式字** Op：大小写/裁剪/千分位的 "U"/"L"/"R"
                // 与文件打开的 "r"/"w"/"a" 是常量标记，不是变量名 —— 走 rebaseName
                // 会被前缀成 "fb_L"（大小写翻转、裁剪方向错、文件模式失效）。
                // OP_ELEM_APPEND_STR 的 name1 是常量片段（".成员"/"[下标]"），
                // OP_TASK_CTL 的 name1 是工程任务名，OP_TRAP_ENUM 的 name1 是故障文案，
                // 都不是 POU 局部标识符，必须豁免重定址。
                if (!c.name1.empty() && c.op != ir::OP_ELEM_APPEND_STR &&
                    c.op != ir::OP_TASK_CTL && c.op != ir::OP_TRAP_ENUM)
                    c.name1 = rebaseName(c.name1);
                if (!c.name2.empty()) c.name2 = rebaseName(c.name2);
                if (!c.name3.empty() && !IsModeName3Op(c.op)) c.name3 = rebaseName(c.name3);
                if (IsJmpFamily(c.op)) {
                    // 体内跳转的目标必须是体内相对下标，或恰为体长（=体尾"提前返
                    // 回"：IL 的 RET/RETC/RETCN 编成 END_OF_PROGRAM，装载期
                    // PreparePouBodyForInline 把体内 255 改写成目标=体长的 JMP；
                    // LD 末端 ELEM_RET 的目标本来就是再往后一格）。越界说明产物
                    // 本身畸形 —— 报出来，不能让它静默平移到段外
                    const long long rel = c.literal.AsInt();
                    if (rel < 0 || rel > static_cast<long long>(pou.ops.size())) {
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
                // 批BP：铺进来的体内每条 Op **继承调用点那枚元件的归属**（原来一律留空）。
                // 留空对"节点自己发普通 Op、只有内联调用才走这里"的 FBD 影响不大，但对
                // LD 的执行块是致命的：那枚盒子的指令**全是**体内 Op，归属一空，
                // ElementBreakpointOps 就折不出 (seg,pc) —— 断点"打了不停"，等于把批 BO
                // 那条链在 EXEC 上断掉。暂停回显那条"从当前 pc 往下找最近的非空归属"
                // 不受影响：报的还是把它调进来的那枚。
                outE.push_back(callOwner);
            }
            if (bodyBad) {
                idx = nextIdx;
                continue;
            }

            // 被调体正常跑完：弹出它的 ENO 上下文（与上面的 push 成对）
            {
                std::string enoCanon;
                if (ContainsCI(pou.outputs, "ENO", &enoCanon)) {
                    IrOp c;
                    c.op = kEnoPop;
                    pushSynth(std::move(c));
                }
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
            // 聚合 VAR_OUTPUT：按计划逐槽拷回（形参侧是 前缀_形参 的各叶子槽，
            // 单槽拷贝只会碰不存在的基名槽 "DST"）。IEC 61131-3 允许 FB/FUNCTION
            // 输出聚合；'=>' 的目标在调用点已校验同型。
            for (const PreAggInj& pa : postAgg) {
                for (const StLinkedAggSlot& s : pa.plan->leaves) {
                    IrOp c;
                    c.op = s.kind == 1 ? kFVarToVar
                           : s.kind == 2 ? kStrAssign : kSetVarToVar;
                    c.name1 = pa.actual + s.suffix;
                    c.name2 = renamed(pa.formal) + s.suffix;
                    c.aux = s.cap;
                    pushSynth(std::move(c));
                }
            }

            idx = nextIdx;
        }

        // 输入侧 JMP 的目标全部按 inToOut 重映射（此时 out 里已经不再有未展开的
        // 组，插入量已定）。目标越界同样报错而不是留个悬空下标。
        for (const auto& j : jmps) {
            const long long t = j.targetIn;
            // 梯形图 ELEM_RET 的目标刻意是"再往后一格"（解释器主循环 pc >= 长度
            // 即结束本段，见 intcode.cpp ResolveJumps 的 isEnd 分支）。展开插入后
            // 这一格就是新段末尾，所以按 out.size() 顺延，不能当越界报错 ——
            // 否则任何带 RET 的梯形图都在装载期链接失败（JMP/LBL 仍要求落在真实 Op 上）。
            if (t == static_cast<long long>(inToOut.size())) {
                out[j.outIdx].literal = IrValue(static_cast<long long>(out.size()));
                continue;
            }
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
    std::vector<std::string> curE =
        inElem != nullptr ? *inElem : std::vector<std::string>{};
    std::vector<IrOp> nxt;
    std::vector<int> nxtL;
    std::vector<std::string> nxtLP;
    std::vector<std::string> nxtE;
    const size_t maxPasses = pous.size() + 2;
    size_t passes = 0;
    // 批BP：名单（expandOnly）之外的调用是**故意留下**给下游的，既不能算"还没收敛"，
    // 也不能触发下面那条"失败不落盘"的回滚 —— 否则段里只要有一个没进名单的调用，
    // 要么空转到上限报"展开未收敛"，要么把已经铺好的执行块整段回滚掉（两个症状都是
    // "存盘前铺平"白做）。收工条件改成"这一遍真的铺开了一段体"；入口仍用 HasStCall，
    // 所以"孤立的 ST_CALL 续行"（没有描述行的 literal=1）照旧进得来、被点名报错。
    while (HasStCall(cur)) {
        if (++passes > maxPasses) {
            fail(-1, "ST_CALL 展开未在 " + std::to_string(maxPasses) +
                        " 遍内收敛（调用链过深或存在未被检出的环）");
            break;
        }
        expandedAny = false;
        if (!runPass(cur, curL, curLP, curE, nxt, nxtL, nxtLP, nxtE)) break;
        cur.swap(nxt);
        curL.swap(nxtL);
        curLP.swap(nxtLP);
        curE.swap(nxtE);
        if (!expandedAny) break;   // 剩下的都是名单外的：本轮任务已完成
    }
    // 失败判据从"还剩调用"改成"记过错"：名单外故意留下的调用不该被误判成失败。
    // 其余路径（runPass 报错、超过 maxPasses）都必然先写过 localErrs，契约不变。
    if (!localErrs.empty()) cur = ops;   // 出错路径：保持"失败不落盘"的契约

    if (!localErrs.empty()) {
        if (errs) *errs = std::move(localErrs);
        return false;  // ops 保持原样
    }
    if (outLines) *outLines = std::move(curL);
    if (outLinePous) *outLinePous = std::move(curLP);
    if (outElem) *outElem = std::move(curE);
    ops.swap(cur);
    return true;
}

} // namespace ladderapp
