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
//
// 扩展特性（模型见 SfcModel.hpp；都是"非默认才出现"的增量，不用扩展的旧工程
// 产物与之前逐字节一致）：
//   宏步   —— SfcStep.subchart 非空 = 子图。每个图（根 + 每层子图）是一个编译
//             单元（Unit），各用一套内部变量前缀 "$SFC_<pou>_M<seq>"；子图的
//             条件/动作体可引用自己 + 祖先层的步名（同名遮蔽），父图看不到子图。
//             子图从宿主步的激活沿开始（初始步同一拍进入）、宿主失活即整体复位、
//             再次激活重新开始（fire 与步方程都被宿主 X 门控）。
//   互锁   —— 动作挂接上的布尔表达式，为假时该动作这一拍不执行。只闸执行：
//             S/SL/SD/DS 的置位与 R 的复位不受影响（那是步的存储语义）。
//   指示器 —— 动作守卫（含互锁）为真写 TRUE、否则 FALSE 的已声明变量。
//   步超时 —— 步连续激活达 timeout 后把 timeoutFlag（工程变量）写 1，否则写 0。
//   步的 T（累计激活时间，毫秒）= X ? now - t0 : 0，只在文本里出现 <步>.T 或该步
//   带超时监视时才维护；t0（进入时刻）同样按需装订。
//
// 运行期标志（CODESYS FlagDefinition 15 项，本文件 0~0.8 节与 4e/5.5 节发射）：
//   SFCInit/SFCReset 重初始化、SFCPause/SFCQuitError 冻结跳拍、SFCTrans 单拍
//   脉冲、错误三元组 SFCError/SFCErrorStep/SFCErrorPOU（步超限时置，初始化/
//   暂停/确认时清）、SFCCurrentStep 当前步名、tip 族（SFCTip/SFCTipMode +
//   TipEdge/TipSave 两个内部辅助槽）的单步与条件闸。槽名契约见 SfcFlags.hpp；
//   用户条件/动作体里的裸标志名经改名表落回有效目标（工程同名变量优先）。
#include "ladderapp/iec/SfcCompiler.hpp"

#include <cctype>

#include <algorithm>
#include <cctype>
#include <deque>
#include <functional>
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

// 片段拼接前的跳转重定位。ST/IL 编译器产出的跳转 literal 是**片段内 0 基下标**
//（在同一份 ops 上回填，见 StCodegen::Fixup / IlEngine::ResolveJumps），不平移
// 直接拼进 SFC 段会跳进 SFC 自己生成的初始化/步方程代码 —— FOR/WHILE/CASE 这类
// 动作体于是挂在单个周期里（解释器没有步预算，watchdog 是事后判）。
// IL 的 RET/RETC 编成 255（IlEngine.cpp），语义是"结束本 POU"：留着会把整个
// SFC 段当段尾截断（解释器 case 255 直接 pc=n; return），剥掉又会直落 ——
// 统一改写为"跳到片段尾"的 kJmp（fragEnd = 紧随片段的那个 Op）。
void RebaseFragment(std::vector<IrOp>& frag, long long base) {
    const long long fragEnd = base + static_cast<long long>(frag.size());
    for (IrOp& o : frag) {
        if (o.op == ir::OP_END_OF_PROGRAM) {
            o.op = ir::OP_JMP;
            o.literal = IrValue(fragEnd);
        } else if (o.op == ir::OP_JMP || o.op == ir::OP_JMP_IF_BIT_CLEAR ||
                   o.op == ir::OP_JMP_IF_BIT_SET) {
            o.literal = IrValue(o.literal.AsInt() + base);
        }
    }
}

} // namespace

SfcCompileResult SfcCompiler::Compile(const std::string& pouName, const SfcChart& chart,
                                      const std::vector<std::string>& externalVars,
                                      const IlContext* ilCtx,
                                      const StTypeTable* types,
                                      const StPouCatalog* catalog,
                                      const std::vector<std::pair<std::string, std::string>>*
                                          externalDecls,
                                      const SfcOwnerMembers* ownerMembers) {
    SfcCompileResult r;
    const StTypeTable* typesPtr = types != nullptr ? types : types_;
    const StPouCatalog* catalogPtr = catalog != nullptr ? catalog : catalog_;
    SfcChart c = chart;   // 本地副本：内联动作体在此合成成命名动作（见下），下游只走一条路

    auto err = [&](const std::string& context, const std::string& msg,
                   const std::string& element = std::string()) {
        r.errors.push_back({context, msg, element});
    };
    // Every failure exit funnels through here: a failed compile must not leak a
    // partial ops/elementSpans stream. Consumers index into both tables, and a
    // "failed but non-empty" result is exactly the stale-index trap the element
    // spans were built to avoid -- the header promises "empty on failure", and
    // this is the one place that keeps the promise true on all paths.
    auto fail = [&]() -> SfcCompileResult {
        r.ok = false;
        r.ops.clear();
        r.elementSpans.clear();
        r.flagSlots.clear();
        return r;
    };
    auto warn = [&](const std::string& context, const std::string& msg,
                    const std::string& element = std::string()) {
        r.warnings.push_back({context, msg, element});
    };

    // ---- 内联动作体 -> 合成一条命名动作（整棵图树：宏步子图里的内联体一样合成）----
    // IEC 61131-3 的 action_block 有两种写法：引用已定义动作，或把体直接写在步旁
    //（没有动作名）。后者在这里翻译成一条动作定义 —— 名字由（步名, 序号）合成、
    // INL_ 前缀避开用户动作名 —— 于是守卫/存储标志/体编译/诊断对两种挂法走同一段
    // 代码，不必在十几处都写"if 内联 else 引用"。动作表只有根一份（子图的挂接
    // 也引用它），所以 used 集跨全树共享。
    {
        std::set<std::string> used;
        for (const auto& a : c.actions) used.insert(ToLowerCopy(a.name));
        std::function<void(SfcChart&)> synthInline = [&](SfcChart& ch) {
            for (auto& s : ch.steps) {
                int seq = 0;
                for (auto& as : s.actions) {
                    if (TrimCopy(as.body).empty()) continue;
                    ++seq;
                    std::string base = "INL_" + s.name + "_" + std::to_string(seq);
                    std::string nm = base;
                    int k = 1;
                    while (used.count(ToLowerCopy(nm))) nm = base + "_" + std::to_string(++k);
                    used.insert(ToLowerCopy(nm));
                    if (as.language.empty()) as.language = "ST";
                    c.actions.push_back({nm, as.body, as.language});
                    as.action = nm;
                    as.body.clear();
                    as.language = "ST";
                }
                if (!s.subchart.steps.empty()) synthInline(s.subchart);
            }
        };
        synthInline(c);
    }

    // ---- 宿主动作成员 -> 注入为命名动作（体=调用展平 FUNCTION）----
    // 走同一条动作机制：N/S/R 等限定符、守卫、互锁、指示器全部白拿。与图内已定义
    // 动作同名 = 冲突点名（不能静默让谁覆盖谁）。
    if (ownerMembers != nullptr) {
        std::set<std::string> have;
        for (const auto& a : c.actions) have.insert(ToLowerCopy(a.name));
        for (const auto& am : ownerMembers->actions) {
            const std::string low = ToLowerCopy(am.first);
            if (have.count(low)) {
                err("宿主 " + ownerMembers->owner + " 的动作成员",
                    "动作名 '" + am.first + "' 与图内已定义动作冲突");
                continue;
            }
            have.insert(low);
            SfcAction a;
            a.name = am.first;
            a.body = am.second + "();";
            a.language = "ST";
            c.actions.push_back(std::move(a));
        }
    }

    // ---- 校验（步名/动作名大小写不敏感 —— IEC 标识符；小写名 -> 声明规范名）----
    // 逐层校验：每层（根 + 每层宏步子图）各自恰有一个初始步、id/步名层内唯一、
    // 转换只引用本层步。诊断带 "宏步 X 的子图：" 前缀，元素 id 取最外层宿主宏步
    //（编辑器的画布只有根层图元，定位要指到能看见的东西）。
    std::set<std::string> allStepNames;   // 全树步名（跨层）
    std::map<std::string, std::string> writtenNames;  // 已被占用的可写变量（小写 -> 占用者）
    auto varInProject = [&](const std::string& nm) {
        for (const auto& n : externalVars)
            if (IEquals(n, nm.c_str())) return true;
        return false;
    };
    // 指示器/超时监视位共用的判据：合法标识符 + 已声明的工程变量 + 不借步名 +
    // 不被两处占（同一变量写两处，拍序无从定义；点名比静默后者覆盖前者好）
    auto checkWrittenName = [&](const std::string& ctx, const std::string& what,
                                const std::string& nm, const std::string& el) {
        if (!IsIdentText(nm)) {
            err(ctx, what + " '" + nm + "' 不是合法标识符", el);
            return;
        }
        if (allStepNames.count(ToLowerCopy(nm)) != 0) {
            err(ctx, what + " '" + nm + "' 是步名：步状态只读，不能当可写变量", el);
            return;
        }
        if (!varInProject(nm)) {
            err(ctx, what + " '" + nm + "' 不在工程变量表里（必须在某个 POU 的变量表里"
                             "声明；名字不区分大小写）", el);
            return;
        }
        const std::string low = ToLowerCopy(nm);
        const auto it = writtenNames.find(low);
        if (it == writtenNames.end())
            writtenNames.emplace(low, what + " '" + nm + "'");
        else
            err(ctx, what + " '" + nm + "' 已被" + it->second +
                         "占用（同一个变量只能挂一处）", el);
    };
    std::function<void(const SfcChart&, const std::string&, const std::string&)>
        walkStepNames = [&](const SfcChart& ch, const std::string& pfx,
                            const std::string& hostElem) {
            for (const auto& s : ch.steps) {
                allStepNames.insert(ToLowerCopy(s.name));
                if (!s.subchart.steps.empty())
                    walkStepNames(s.subchart, pfx + "宏步 " + s.name + " 的子图：",
                                  hostElem.empty() ? s.id : hostElem);
            }
        };
    walkStepNames(c, "", "");
    std::function<void(const SfcChart&, const std::string&, const std::string&)>
        validateSteps = [&](const SfcChart& ch, const std::string& pfx,
                            const std::string& hostElem) {
            std::set<std::string> stepIds, stepNames;
            int initialCount = 0;
            for (const auto& s : ch.steps) {
                const std::string el = hostElem.empty() ? s.id : hostElem;
                if (s.id.empty() || s.name.empty()) {
                    err(pfx, "步缺少 id/name");
                    continue;
                }
                if (!stepIds.insert(s.id).second)
                    err(pfx + "步 " + s.name, "重复步 id '" + s.id + "'", el);
                if (!stepNames.insert(ToLowerCopy(s.name)).second)
                    err(pfx + "步 " + s.name, "重复步名 '" + s.name + "'", el);
                if (s.initial) ++initialCount;
                // 初始步 = 起点、终止步 = 终点，同挂一个步上图表读不出"从哪开始"。
                // 编辑器已经互斥了复选框，这里对直改 JSON 的情形照样点名（不静默取其一）
                if (s.initial && s.final)
                    err(pfx + "步 " + s.name, "不能同时是初始步和终止步", el);
                // ---- 步超时：timeout/timeoutFlag 成对给出，取值口径与动作时间一致 ----
                const std::string sctx = pfx + "步 " + s.name;
                const std::string toT = TrimCopy(s.timeout);
                if (s.timeout.empty() != s.timeoutFlag.empty())
                    err(sctx,
                        "步超时需要成对给出 timeout（TIME 字面量或已声明变量）与 "
                        "timeoutFlag（监视位，已声明的变量）—— 只给一个不算监视", el);
                if (!toT.empty()) {
                    long long ms = 0;
                    std::string perr;
                    if (ParseTimeText(TimeKind::Time, toT, &ms, &perr)) {
                        if (ms < 0) err(sctx, "步超时不能为负（'" + toT + "'）", el);
                    } else if (!IsIdentText(toT)) {
                        err(sctx, "步超时 '" + toT + "' 无法解析：" + perr +
                                      "；也不是变量名（步超时只能是 TIME 字面量或"
                                      "已声明的变量）", el);
                    } else if (!varInProject(toT)) {
                        err(sctx, "步超时变量 '" + toT + "' 不在工程变量表里（必须在"
                                      "某个 POU 的变量表里声明；名字不区分大小写）", el);
                    }
                }
                if (!s.timeoutFlag.empty())
                    checkWrittenName(sctx, "超时监视位", s.timeoutFlag, el);
                // ---- MinTime (CODESYS): same value rules as the step timeout ----
                // TIME literal or a declared variable; negative / unparsable /
                // not-in-project are all named. No pairing (there is no companion
                // field); empty = no limit.
                const std::string mnT = TrimCopy(s.minTime);
                if (!mnT.empty()) {
                    long long ms = 0;
                    std::string perr;
                    if (ParseTimeText(TimeKind::Time, mnT, &ms, &perr)) {
                        if (ms < 0) err(sctx, "最短激活时间不能为负（'" + mnT + "'）", el);
                    } else if (!IsIdentText(mnT)) {
                        err(sctx, "最短激活时间 '" + mnT + "' 无法解析：" + perr +
                                      "；也不是变量名（最短激活时间只能是 TIME 字面量"
                                      "或已声明的变量）", el);
                    } else if (!varInProject(mnT)) {
                        err(sctx, "最短激活时间变量 '" + mnT + "' 不在工程变量表里（必须"
                                      "在某个 POU 的变量表里声明；名字不区分大小写）", el);
                    }
                }
                for (const auto& as : s.actions) {
                    if (!SfcIsValidQualifier(as.qualifier)) {
                        std::string list;
                        for (const auto& ok : SfcSupportedQualifiers())
                            list += (list.empty() ? "" : "/") + ok;
                        err(sctx, "动作限定符无效 '" + as.qualifier + "'（须为 " + list +
                                      "）", el);
                    } else if (SfcIsTimedQualifier(as.qualifier) && TrimCopy(as.time).empty()) {
                        err(sctx,
                            "定时限定符 '" + as.qualifier + "' 需要动作时间（TIME 字面量如 "
                            "T#100ms，或一个已声明的变量名）—— 动作 '" + as.action + "'", el);
                    } else if (!SfcIsTimedQualifier(as.qualifier) &&
                               !TrimCopy(as.time).empty()) {
                        // 非定时限定符带动作时间：标准里这个位置不写时间，静默丢掉会让
                        // 用户以为 "N, T#1s" 是个限时动作 —— 点名，不猜
                        err(sctx, "限定符 '" + as.qualifier + "' 不接受动作时间（'" +
                                      as.time + "'）：只有 L/D/SD/DS/SL 允许写时间", el);
                    }
                    // 指示器：动作生效期间写真的已声明变量（面向 HMI 的探针）
                    for (const auto& ind : as.indicators)
                        checkWrittenName(sctx, "指示器", ind, el);
                }
                if (!s.subchart.steps.empty())
                    validateSteps(s.subchart, pfx + "宏步 " + s.name + " 的子图：", el);
            }
            if (initialCount != 1)
                err(pfx, "SFC 必须恰好有一个初始步（当前 " + std::to_string(initialCount) +
                             " 个）");
        };
    validateSteps(c, "", "");
    // 动作表只有根一份（子图的挂接也引用它），动作名全局唯一
    std::set<std::string> actionNames;
    std::map<std::string, std::string> actionCanon;  // 小写动作名 -> 声明名
    for (const auto& a : c.actions) {
        if (a.name.empty()) { err("", "动作缺少名称"); continue; }
        if (!actionNames.insert(ToLowerCopy(a.name)).second)
            err("动作 " + a.name, "重复动作名 '" + a.name + "'");
        else
            actionCanon[ToLowerCopy(a.name)] = a.name;
    }
    std::function<void(const SfcChart&, const std::string&, const std::string&)>
        validateTrans = [&](const SfcChart& ch, const std::string& pfx,
                            const std::string& hostElem) {
            std::set<std::string> stepIds;
            for (const auto& s : ch.steps) stepIds.insert(s.id);
            std::set<std::string> transIds;
            for (const auto& t : ch.transitions) {
                const std::string el = hostElem.empty() ? t.id : hostElem;
                if (t.id.empty()) {
                    err(pfx + "转换", "转换缺少 id");
                    continue;
                }
                // 重复 id 会让"按 id 定位图元"（连线分组、F7 定位、级联删除）指到第一条，
                // 编辑时静默串数据 —— 与重复步名同级，必须拦。层内检查：子图的 id 由
                // 编辑器各自编号，跨层重复是常态。
                if (!transIds.insert(t.id).second) {
                    err(pfx + "转换 " + t.id, "重复转换 id '" + t.id + "'", el);
                    continue;
                }
                if (t.from.empty() || t.to.empty()) {
                    err(pfx + "转换 " + t.id, "转换缺少源步或目标步", el);
                    continue;
                }
                bool bad = false;
                for (const auto& f : t.from) {
                    if (stepIds.count(f) == 0) {
                        err(pfx + "转换 " + t.id, "源步不存在 '" + f + "'", el);
                        bad = true;
                    }
                }
                for (const auto& tt : t.to) {
                    if (stepIds.count(tt) == 0) {
                        err(pfx + "转换 " + t.id, "目标步不存在 '" + tt + "'", el);
                        bad = true;
                    }
                }
                // 同时多源又多目标：IEC 61131-3 是并行汇合与并行分叉两个图形，一个转换
                // 画两件事没有对应语义。此前静默按"先汇合再分叉"编译 —— 图形上没有双横线
                // 的提示，用户以为画的是别的（见 audit §20.2）。点名，不猜
                if (t.from.size() > 1 && t.to.size() > 1)
                    err(pfx + "转换 " + t.id,
                        "同时有 " + std::to_string(t.from.size()) + " 个源步和 " +
                            std::to_string(t.to.size()) +
                            " 个目标步：IEC 61131-3 里并行汇合与并行分叉各是一个转换，"
                            "请拆成两条（先汇合到一个步，再由它分叉）", el);
                if (bad) continue;
                if (t.condition.find_first_not_of(" \t\r\n") == std::string::npos)
                    err(pfx + "转换 " + t.id, "转换条件不能为空", el);
                // ---- 跳转的落点（对侧 [CO]SFCErrorCollector.cs:228-237）----
                // "Jumps may only be used at the end of a branch!"：跳转就是"这一路
                // 到此为止，改从别处续"，所以源步除了这条跳转不能再有别的出路。对侧
                // 报在编译期而不是拦在编辑动作上（画得出来、编不过），我方同形 ——
                // 编辑器里那条命令照样能点，理由在这里点名。
                if (t.jump) {
                    if (t.from.size() != 1)
                        err(pfx + "转换 " + t.id,
                            "跳转只能有一个源步（跳转是「这一路到此为止」，"
                            "多源汇合之后再跳要说清从哪一步跳）", el);
                    if (t.to.size() != 1)
                        err(pfx + "转换 " + t.id,
                            "跳转必须恰有 1 个目标步（箭头指向的那一步），现在是 " +
                                std::to_string(t.to.size()) + " 个", el);
                    int outs = 0;
                    for (const auto& o : ch.transitions)
                        for (const auto& f : o.from)
                            if (f == t.from[0]) ++outs;
                    if (t.from.size() == 1 && outs > 1)
                        err(pfx + "转换 " + t.id,
                            "跳转只能放在分支末端：步 " + t.from[0] + " 除了这条跳转还有 " +
                                std::to_string(outs - 1) +
                                " 条出路（要么把别的出路接到别处，要么这条不该是跳转）", el);
                }
            }
            for (const auto& s : ch.steps)
                if (!s.subchart.steps.empty())
                    validateTrans(s.subchart, pfx + "宏步 " + s.name + " 的子图：",
                                  hostElem.empty() ? s.id : hostElem);
        };
    validateTrans(c, "", "");
    std::function<void(const SfcChart&, const std::string&, const std::string&)>
        checkAssocAct = [&](const SfcChart& ch, const std::string& pfx,
                            const std::string& hostElem) {
            for (const auto& s : ch.steps) {
                const std::string el = hostElem.empty() ? s.id : hostElem;
                for (const auto& as : s.actions) {
                    if (as.action.empty())
                        err(pfx + "步 " + s.name, "动作挂接既没有动作名也没有内联体", el);
                    else if (actionCanon.count(ToLowerCopy(as.action)) == 0)
                        err(pfx + "步 " + s.name, "引用未定义动作 '" + as.action + "'", el);
                }
                // Entry/exit action cells (CODESYS E/X): they reference a named
                // action from the action table - same gate as associations, a
                // typo is reported instead of silently doing nothing.
                if (!s.entryAction.empty() &&
                    actionCanon.count(ToLowerCopy(s.entryAction)) == 0)
                    err(pfx + "步 " + s.name,
                        "进入动作引用未定义动作 '" + s.entryAction + "'", el);
                if (!s.exitAction.empty() &&
                    actionCanon.count(ToLowerCopy(s.exitAction)) == 0)
                    err(pfx + "步 " + s.name,
                        "离开动作引用未定义动作 '" + s.exitAction + "'", el);
                if (!s.subchart.steps.empty())
                    checkAssocAct(s.subchart, pfx + "宏步 " + s.name + " 的子图：", el);
            }
        };
    checkAssocAct(c, "", "");
    if (!r.errors.empty()) return fail();

    // ---- 校验（图结构层面的"警告"：不拦编译，但图上值得点出来）----
    // 死图：从初始步出发沿转换走不到的步永远不会激活 —— 多半是漏连了一条线。
    // 只发警告是因为"多画了一个备选分支"是合法写法，把它判成错误会让能跑的工程
    // 装不进去；宿主按严重度显示，双击可定位到那个步。每层各自算；子图里的死步
    // 宿主定位到最外层宏步（画布上看得见的东西）。
    {
        std::function<void(const SfcChart&, const std::string&, const std::string&)>
            warnLevel = [&](const SfcChart& ch, const std::string& pfx,
                            const std::string& hostElem) {
                std::set<std::string> reach;
                for (const auto& s : ch.steps)
                    if (s.initial) reach.insert(s.id);
                bool grew = true;
                while (grew) {
                    grew = false;
                    for (const auto& t : ch.transitions) {
                        bool srcOk = !t.from.empty();
                        for (const auto& f : t.from)
                            if (reach.count(f) == 0) { srcOk = false; break; }
                        if (!srcOk) continue;
                        for (const auto& to : t.to)
                            if (reach.insert(to).second) grew = true;
                    }
                }
                for (const auto& s : ch.steps)
                    if (reach.count(s.id) == 0)
                        warn(pfx + "步 " + s.name,
                             "从初始步不可达：没有任何转换能激活它（多半是漏连了线）",
                             hostElem.empty() ? s.id : hostElem);
                // 终止步是分支/流程的终点，自身又没有出边才算"到此为止"；有出边不报错
                //（IEC 允许从终止步继续走），只留给人看图时自己判断。
                for (const auto& s : ch.steps)
                    if (!s.subchart.steps.empty())
                        warnLevel(s.subchart, pfx + "宏步 " + s.name + " 的子图：",
                                  hostElem.empty() ? s.id : hostElem);
            };
        warnLevel(c, "", "");
    }

    // ---- 编译单元（根图 + 每层宏步子图）----
    // 每个图是一个 Unit：字节码各用一套内部前缀（根 "$SFC_<pou>"，子图
    // "$SFC_<pou>_M<seq>"），互不撞名。子图的"可见步名"= 自己 + 祖先层
    //（自己的同名遮蔽祖先的）；父图看不到子图的步。
    struct StepSym {
        std::string canon;               // 图上的规范步名
        std::string xVar;                // 内部步状态变量
        std::string tVar;                // 内部累计激活时间（毫秒）
        std::string tPlain;              // .T 的合成文本名（撞名时为空 = 不支持）
    };
    struct Unit {
        const SfcChart* ch = nullptr;
        std::string namePre;             // 根 = pouName；子 = 父 + "_M<n>"
        std::string pre;                 // "$SFC_" + namePre
        std::string ctxPfx;              // 嵌套诊断前缀（根为空串）
        Unit* parent = nullptr;
        const SfcStep* owner = nullptr;  // 宿主宏步（根为空）
        std::string gate, ownerP;        // 宿主步的 X / P 内部名
        std::string hostElem;            // 嵌套诊断的元素 id：最外层宿主宏步（根为空）
        // Layer-chain prefix of element ids (root diagram = empty; sub-diagram of macro step s2 = "s2/",
        // deeper = "s2/s5/"). Sub-diagram ids are re-issued from s0 in each diagram (editor and model both
        // enforce per-diagram uniqueness), so sub-diagram elements must carry the chain to stay
        // identifiable in the segment -- breakpoints use exactly this (the canvas concatenates the same string).
        std::string elemPfx;
        std::map<std::string, StepSym> visible;     // 小写步名 -> 符号（自己 + 祖先）
        std::map<std::string, std::string> idName;  // 本层步 id -> 步名（诊断用）
        std::map<std::string, const SfcStep*> byId; // this chart's step id -> step (MinTime gate)
        std::vector<std::string> ext;    // 片段编译的外部名表
        std::vector<std::pair<std::string, std::string>> decls;
        const std::vector<std::pair<std::string, std::string>>* declsPtr = nullptr;
        IlContext ilCtx;
        bool hasIl = false;
        std::map<std::string, std::string> renames;  // 小写文本名 -> 内部名
        std::map<std::string, std::string> enterVar, leaveVar;  // edgeOf 备忘
        std::map<std::string, std::string> minGateVar;          // MinTime gate memo
        int childSeq = 0;
    };
    // ---- SFC 运行期标志：有效写目标解析（边界见 SfcFlags.hpp 的 SfcFlagTarget）----
    // 每个已实现标志一行记账进 r.flagSlots（宿主/监控表/单测的对账面具）。
    // 与下面 buildUnit 的文本接管必须同一边界：工程变量表命中同名 → 不接管、
    // 机制写工程变量（CODESYS"标志即变量"）；否则接管、机制写内部槽。
    // 类型不符（给得出声明表时核对）直接编译失败 —— STRING 标志落到 INT 变量上
    // 会被解释器按 Str 形态改写槽，那是静默换值，比报错坏得多。
    //
    // Use/Declare 两档（CODESYS FlagUse*/FlagDeclare*）：
    //   use=false    机制完全不发射（对侧 FlagUsed 为假时整段不生成），slot 空；
    //   declare=false 本图不"声明"内部槽 —— 必须有工程/POU 同名变量兜底，否则
    //                 编译报错（对侧此时引用到未声明变量，同样编不过，只是报得晚）。
    // 空表 = 旧工程全开（见 SfcChart::flags 的注释）。
    auto flagCfg = [&](SfcFlag f) -> SfcChart::FlagOption {
        const auto it = chart.flags.find(SfcFlagName(f));
        if (it != chart.flags.end()) return it->second;
        return SfcChart::FlagOption{};
    };
    auto flagOn = [&](SfcFlag f) {
        return SfcFlagImplemented(f) && flagCfg(f).use;
    };
    std::map<int, std::string> flagSlot;   // SfcFlag(int) -> 有效写目标
    for (SfcFlag f : SfcImplementedFlags()) {
        const SfcChart::FlagOption cfg = flagCfg(f);
        if (!cfg.use) {
            flagSlot[static_cast<int>(f)] = std::string();
            r.flagSlots.push_back(
                {SfcFlagName(f), SfcFlagType(f), std::string(), false, false});
            continue;
        }
        std::string tgt, terr;
        bool bound = false;
        if (!SfcFlagTarget(pouName, f, externalVars, externalDecls, &tgt, &bound,
                           &terr)) {
            err("POU " + pouName + " 的 SFC 标志", terr);
            return fail();
        }
        if (!cfg.declare && !bound) {
            err("POU " + pouName + " 的 SFC 标志",
                std::string("标志 ") + SfcFlagName(f) +
                    " 设为不声明（Declare=FALSE），但 POU/工程变量表里没有同名变量"
                    "（CODESYS 此时要求用户自己声明该变量）");
            return fail();
        }
        flagSlot[static_cast<int>(f)] = tgt;
        r.flagSlots.push_back({SfcFlagName(f), SfcFlagType(f), tgt, bound, true});
    }
    std::deque<Unit> units;   // deque：递归构建时引用稳定（push_back 不作废引用）
    {
        // 步名可当布尔量引用（IEC：步的状态变量就是步名）：条件写 `IF Step3 THEN`、
        // 动作体写 `IF Step3 THEN` / `LD Step3`，编出来就是该步的内部状态变量。
        // 两条刻意的边界（沿用旧口径）：
        //   · 工程变量表里已有同名变量 → 变量优先（旧工程里这么写的代码行为不变）；
        //   · 同名的是被调 POU（函数/FB）或内部变量前缀 → 不接管，否则会把一次函数
        //     调用静默改成读步状态。
        // 片段里编出来的名字由 renameUnitRefs 改回内部名（片段编译时看到的是用户
        // 写的 Step3，跑的时候要读 $SFC_<pou>_X_Step3）。扩展写法 <步>.X / <步>.T
        // 先在 substStepMembers 里换成等价文本（.X -> 裸步名；.T -> 合成的
        // SFC_T_<步>，随后同样进改名表 —— 内部名带 $ 不是合法 ST 标识符，不能
        // 直接写进文本）。
        std::set<std::string> extLower;
        for (const auto& n : externalVars) extLower.insert(ToLowerCopy(n));
        std::set<std::string> pouLower;
        if (catalogPtr != nullptr)
            for (const auto& s : *catalogPtr) pouLower.insert(ToLowerCopy(s.name));
        std::function<void(const SfcChart&, Unit*, const SfcStep*)> buildUnit =
            [&](const SfcChart& ch, Unit* parent, const SfcStep* owner) {
                units.emplace_back();
                Unit& u = units.back();
                u.ch = &ch;
                u.parent = parent;
                u.owner = owner;
                if (parent == nullptr) {
                    u.namePre = pouName;
                } else {
                    u.namePre = parent->namePre + "_M" + std::to_string(parent->childSeq++);
                    u.ctxPfx = parent->ctxPfx + "宏步 " + owner->name + " 的子图：";
                    u.gate = parent->pre + "_X_" + owner->name;
                    u.ownerP = parent->pre + "_P_" + owner->name;
                    u.hostElem = parent->hostElem.empty() ? owner->id : parent->hostElem;
                    u.elemPfx = parent->elemPfx + owner->id + "/";
                }
                u.pre = "$SFC_" + u.namePre;
                if (parent != nullptr) u.visible = parent->visible;   // 先继承祖先
                for (const auto& s : ch.steps) {
                    u.idName[s.id] = s.name;
                    u.byId[s.id] = &s;
                    const std::string low = ToLowerCopy(s.name);
                    if (extLower.count(low) != 0 || pouLower.count(low) != 0) continue;
                    if (low.rfind("sfc_", 0) == 0 || s.name.find('$') != std::string::npos)
                        continue;   // 与内部变量命名空间撞车的步名不接管
                    StepSym sy;
                    sy.canon = s.name;
                    sy.xVar = u.pre + "_X_" + s.name;
                    sy.tVar = u.pre + "_T_" + s.name;
                    // .T 的文本名：撞上工程里已有名字就不给（.T 原样留着重编报错，
                    // 不悄悄指到别人的变量上）
                    const std::string tPlain = "SFC_T_" + s.name;
                    if (extLower.count(ToLowerCopy(tPlain)) == 0 &&
                        pouLower.count(ToLowerCopy(tPlain)) == 0)
                        sy.tPlain = tPlain;
                    u.visible[low] = std::move(sy);   // 自己的同名覆盖祖先的
                }
                // 外部名 + 声明表：宿主给的表/名单打底，可见步名（BOOL）与 .T
                // 合成名（TIME）逐个并入。宿主没给声明表就保持"没给"：另造半张
                // 表会让其余变量的类型解析与之前不同（半张表比没有表更容易骗人）。
                u.ext = externalVars;
                std::set<std::string> extSeen;
                for (const auto& n : externalVars) extSeen.insert(ToLowerCopy(n));
                for (const auto& kv : u.visible) {
                    const StepSym& sy = kv.second;
                    if (extSeen.insert(kv.first).second) u.ext.push_back(sy.canon);
                    u.renames[kv.first] = sy.xVar;
                    if (!sy.tPlain.empty()) {
                        u.ext.push_back(sy.tPlain);
                        u.renames[ToLowerCopy(sy.tPlain)] = sy.tVar;
                    }
                }
                // SFC 运行期标志（CODESYS FlagDefinition）：POU 级、各单元共享
                // 同一组目标。裸名进 ext/改名表，与步名同一条边界：撞上工程
                // 变量、被调 POU 名、或已被同名步接管就不接管（工程变量优先时
                // 用户文本写的裸名本来就指向该变量，机制写的也是它）。
                // unitFlags 是下面 decls / ilCtx 两个消费点的同源名单 ——
                // 同一判断只在这里做一次，避免三处走样。
                std::vector<SfcFlag> unitFlags;
                for (SfcFlag sf : SfcImplementedFlags()) {
                    // Use=false：对侧连声明都不发，用户文本里写这个裸名就是未声明
                    // 变量（编译报错）。这里不接管、不声明，把错误如实留给 ST 引擎。
                    if (!flagOn(sf)) continue;
                    const std::string nm = SfcFlagName(sf);
                    const std::string low = ToLowerCopy(nm);
                    if (extLower.count(low) != 0 || pouLower.count(low) != 0) continue;
                    if (u.renames.count(low) != 0) continue;   // 同名步已接管
                    unitFlags.push_back(sf);
                    if (extSeen.insert(low).second) u.ext.push_back(nm);
                    u.renames[low] = flagSlot[static_cast<int>(sf)];
                }
                if (externalDecls != nullptr) {
                    u.decls = *externalDecls;
                    for (const auto& kv : u.visible) {
                        u.decls.emplace_back(kv.second.canon, "BOOL");
                        if (!kv.second.tPlain.empty())
                            u.decls.emplace_back(kv.second.tPlain, "TIME");
                    }
                    for (SfcFlag sf : unitFlags)
                        u.decls.emplace_back(SfcFlagName(sf), SfcFlagType(sf));
                    u.declsPtr = &u.decls;
                }
                // IL 动作体：步名以 BOOL、.T 合成名以 TIME 进宿主声明表的副本
                //（宿主那张表是 const，不能就地改）
                if (ilCtx != nullptr) {
                    u.ilCtx = *ilCtx;
                    for (const auto& kv : u.visible) {
                        u.ilCtx.externals.push_back(IlVarDecl{kv.second.canon, "BOOL"});
                        if (!kv.second.tPlain.empty())
                            u.ilCtx.externals.push_back(IlVarDecl{kv.second.tPlain, "TIME"});
                    }
                    for (SfcFlag sf : unitFlags)
                        u.ilCtx.externals.push_back(
                            IlVarDecl{SfcFlagName(sf), SfcFlagType(sf)});
                    u.hasIl = true;
                }
                for (const auto& s : ch.steps)
                    if (!s.subchart.steps.empty()) buildUnit(s.subchart, &u, &s);
            };
        buildUnit(c, nullptr, nullptr);
    }
    // 根图（u.pre == "$SFC_" + pouName）的 X 槽就是 SfcStepActivationVarName 的口径 ——
    // 编辑器/运行期拿它做"置步"的强制目标（外部激活入口），改动这里的拼法要同步那条契约。
    auto xVarOf = [](const Unit& u, const std::string& nm) { return u.pre + "_X_" + nm; };
    auto pVarOf = [](const Unit& u, const std::string& nm) { return u.pre + "_P_" + nm; };
    auto tVarOf = [](const Unit& u, const std::string& nm) { return u.pre + "_T_" + nm; };
    // 转换端点描述（诊断用）：f1,f2 -> t1,t2（本层 id 表）
    auto endpDesc = [&](const Unit& u, const SfcTransition& t) {
        auto join = [&](const std::vector<std::string>& ids) {
            std::string d;
            for (size_t i = 0; i < ids.size(); ++i) {
                if (i) d += ",";
                const auto it = u.idName.find(ids[i]);
                d += it != u.idName.end() ? it->second : ids[i];
            }
            return d;
        };
        return join(t.from) + "->" + join(t.to);
    };
    // <步>.X / <步>.T 的文本替换（跳过单引号字符串）。只认"可见步名 + 紧邻的
    // .T/.X + 后随非标识符字符"；.T 换成合成名（随后经改名表落回内部变量），
    // Text substitution for <step>.X / <step>.T (single-quoted strings skipped). Only recognizes
    // "visible step name + adjacent .T/.X + following non-identifier char"; .T is replaced by the
    // synthesized name (later mapped back to the internal variable via the rename table),
    // .X 换成裸步名（改名表把步名映射到内部 X）。
    auto substStepMembers = [&](Unit& u, const std::string& in) {
        auto identCh = [](char c) {
            return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
        };
        std::string out;
        out.reserve(in.size());
        size_t i = 0;
        const size_t n = in.size();
        while (i < n) {
            const char c = in[i];
            if (c == '\'') {   // 字符串/字符字面量：整段照抄（'' 为双写转义）
                out += c;
                ++i;
                while (i < n) {
                    out += in[i];
                    if (in[i] == '\'') {
                        if (i + 1 < n && in[i + 1] == '\'') { out += in[i + 1]; i += 2; continue; }
                        ++i;
                        break;
                    }
                    ++i;
                }
                continue;
            }
            if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
                size_t j = i + 1;
                while (j < n && identCh(in[j])) ++j;
                const std::string ident = in.substr(i, j - i);
                const char mem = (j + 1 < n && in[j] == '.') ? in[j + 1] : '\0';
                const bool isT = mem == 'T' || mem == 't';
                const bool isX = mem == 'X' || mem == 'x';
                if ((isT || isX) && (j + 2 >= n || !identCh(in[j + 2]))) {
                    const auto it = u.visible.find(ToLowerCopy(ident));
                    if (it != u.visible.end()) {
                        const StepSym& sy = it->second;
                        if (isT) {
                            if (sy.tPlain.empty()) {
                                out += ident; out += '.'; out += mem;   // 撞名：原样留
                            } else {
                                out += sy.tPlain;
                            }
                        } else {
                            out += ident;   // .X -> 裸步名（改名表换成内部 X）
                        }
                        i = j + 2;
                        continue;
                    }
                }
                out += ident;
                i = j;
                continue;
            }
            out += c;
            ++i;
        }
        return out;
    };
    // There used to be a pre-scan pass here ("who writes <step>.T", deciding whether the step maintains
    // T / binds t0). T is now maintained for every step (see 1.6), so that pass has nothing to ask --
    // retired together with tRef.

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
    // 字符串槽写字面量（STRING 标志：SFCCurrentStep/SFCErrorStep/SFCErrorPOU）。
    // aux=0 = 不截断：内部槽没有声明容量这一真相源（CODESYS 的 STRING[80]
    // 截断在这里没有对应物，宁可不截）；绑到工程变量时同理，声明表只给类型。
    auto EmitStr = [&](const std::string& slot, const std::string& text) {
        IrOp o;
        o.op = ir::OP_SET_VAR_TO_STR;
        o.name1 = slot;
        o.literal = IrValue::FromStr(text);
        o.aux = 0;
        ops.push_back(std::move(o));
    };
    // "RETURN"（跳过本拍）：先发占位 JMP，收尾时统一回填到段尾指令下标
    // （解释器 case 255 = 结束本 POU）。Init/Pause/QuitError 三个块用它。
    std::vector<size_t> retJumps;
    auto EmitRet = [&]() {
        retJumps.push_back(ops.size());
        Emit(ir::OP_JMP);
    };
    // SFC 运行期标志的有效写目标（工程同名变量优先，见 SfcFlags.hpp）
    auto F = [&](SfcFlag f) -> const std::string& {
        return flagSlot[static_cast<int>(f)];
    };

    // （步名接管、外部名表、声明表、IL 上下文都已并进各 Unit —— 见上。）
    // 片段编译成功后把"文本名"改回内部名（步名 -> X 变量、.T 合成名 -> T 变量、
    // 互锁临时量 -> 内部槽）。名字匹配不区分大小写，与 IEC 标识符一致。
    auto renameUnitRefs = [&](Unit& u, std::vector<IrOp>& frag) {
        for (IrOp& o : frag)
            for (std::string* nm : {&o.name1, &o.name2, &o.name3}) {
                if (nm->empty()) continue;
                const auto it = u.renames.find(ToLowerCopy(*nm));
                if (it != u.renames.end()) *nm = it->second;
            }
    };

    auto CompileSt = [&](Unit& u, const std::string& wrapName, const std::string& statements,
                         const std::string& context, std::vector<IrOp>* out,
                         const std::string& element = std::string()) -> bool {
        const std::string src =
            "PROGRAM " + wrapName + "\n" + statements + "\nEND_PROGRAM\n";
        StEngine st;
        // types/catalog 必须传：动作体（和转换条件）里写 POU 调用时，没有类型表解析
        // 不出聚合引脚、没有签名表认不出被调 POU —— 以前两表都空着，动作体里的
        // `fb1(IN := x)` 只能退化成"未声明/未解析"，而装载期又不展开 SFC 段，
        // 于是"编辑器看着过了、下载后不干活"。
        StCompileResult cr = st.Compile(wrapName, src, u.ext, typesPtr, catalogPtr,
                                        nullptr, u.declsPtr);
        if (!cr.ok) {
            for (const auto& e : cr.errors)
                err(context, "ST(" + std::to_string(e.line) + ":" +
                                 std::to_string(e.col) + "): " + e.message, element);
            return false;
        }
        *out = std::move(cr.ops);
        renameUnitRefs(u, *out);
        return true;
    };

    // IL 动作体 -> IR：与 IL POU 同一个引擎、同一张声明表（宿主传 ilCtx）。
    // 没给表就**拒绝**而不硬编：没有声明表的 IL 是"名字照写、类型未知"的退化模式，
    // 未声明名不点名、REAL/位串不分流，产物看着编过了但语义全靠猜。
    // extraDecls：调用方临时补进声明表的变量（转移条件的 IL 写法要把内部条件变量
    // 存出来，那个名字不在宿主的表里）。用**局部拷贝**而不是改宿主的表 ——
    // 一张表被整份工程共用，往里面塞内部名会让后续每个 POU 都看得见它。
    auto CompileIl = [&](Unit& u, const std::string& segName, const std::string& statements,
                         const std::string& context, std::vector<IrOp>* out,
                         const std::string& element = std::string(),
                         const std::vector<IlVarDecl>* extraDecls = nullptr) -> bool {
        if (!u.hasIl) {
            err(context, "IL 动作体需要宿主给声明表（IlContext）才能编译：没有它"
                         "未声明名不点名、类型不分流，宁可拒绝也不产一份"
                         "看着能跑、语义靠猜的码", element);
            return false;
        }
        IlContext local;
        const IlContext* ctx = &u.ilCtx;
        if (extraDecls != nullptr && !extraDecls->empty()) {
            local = u.ilCtx;
            for (const auto& d : *extraDecls) local.decls.push_back(d);
            ctx = &local;
        }
        IlEngine il;
        IlCompileResult cr = il.Compile(segName, statements, *ctx);
        if (!cr.ok) {
            for (const auto& e : cr.errors)
                err(context, "IL(动作体第 " + std::to_string(e.line) + " 行 " +
                                  std::to_string(e.col) + " 列): " + e.message, element);
            return false;
        }
        *out = std::move(cr.ops);
        renameUnitRefs(u, *out);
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

    // 转换条件的语言校验：与动作体同一份名单（SfcSupportedActionLanguages）。
    // 放在编译期而不是只靠 JSON 载入校验 —— SfcChart 也能由编辑器或测试直接搭出来。
    auto checkTransitionLang = [&](const SfcTransition& t, const std::string& context) -> bool {
        if (SfcIsValidActionLanguage(t.language)) return true;
        std::string list;
        for (const std::string& l : SfcSupportedActionLanguages())
            list += (list.empty() ? std::string() : " / ") + l;
        err(context, "转换 " + t.id + " 的条件语言 '" + t.language +
                         "' 不受支持（可用：" + list + "；不填按 ST）", t.id);
        return false;
    };

    // 转换条件 -> 目标变量（0/1）
    auto CompileCondition = [&](Unit& u, const SfcTransition& t, int idx,
                                std::string* target, bool rawTemp) -> bool {
        // rawTemp：CalcActiveTransOnly 开启时条件先落 `<转换>__`（对侧同名临时量），
        // 再由“源步激活”门控写进真正的转换状态量（见第 2 节）。
        *target = "sfc_" + u.namePre + "_t" + std::to_string(idx) +
                  (rawTemp ? "__" : "");
        u.ext.push_back(*target);
        const std::string ctx = u.ctxPfx + "转换 " + t.id + "（" + endpDesc(u, t) + "）条件";
        const std::string segName = "SFC_" + u.namePre + "_W" + std::to_string(idx);
        // 命名转移：条件整文是宿主"转移"成员名（也接受 owner.名）-> 调用展平
        // FUNCTION 取其 BOOL 返回槽。条件是整文匹配（CODESYS 语义），不解析
        // 复合表达式里的裸名。
        std::string condText = TrimCopy(t.condition);
        if (ownerMembers != nullptr) {
            std::string memName = condText;
            if (!ownerMembers->owner.empty()) {
                const std::string pfx = ownerMembers->owner + ".";
                if (condText.size() > pfx.size() &&
                    IEquals(condText.substr(0, pfx.size()), pfx.c_str()))
                    memName = condText.substr(pfx.size());
            }
            if (IsIdentText(memName)) {
            for (const auto& tm : ownerMembers->transitions) {
                if (!IEquals(tm.first, memName.c_str())) continue;
                const std::string stmts = "IF " + tm.second + "() THEN\n    " +
                                          *target + " := 1;\nELSE\n    " + *target +
                                          " := 0;\nEND_IF;";
                std::vector<IrOp> body;
                if (!CompileSt(u, segName, stmts, ctx, &body, t.id)) return false;
                RebaseFragment(body, static_cast<long long>(ops.size()));
                ops.insert(ops.end(), body.begin(), body.end());
                return true;
            }
            }
        }
        // IL 条件（IEC 61131-3 §6.5：转移条件可以用任意 IEC 语言写）：
        // IL 没有"表达式"概念，条件就是**累加器里的值**，所以在用户指令之后显式
        // 追加 `ST <目标>` 把它存出来。累加器在段首由 IL 引擎清零，因此条件为空时
        // 等价于恒 0，而不是读到上一拍的残留值（那会让空条件偶尔为真）。
        if (langIs(t.language, "IL")) {
            std::string text = substStepMembers(u, t.condition);
            if (!text.empty() && text.back() != '\n') text += "\n";
            text += "ST " + *target + ";";
            // 条件变量是内部名，宿主的声明表里没有它 —— 临时补一条，否则 IL
            // 引擎会报"未声明变量 sfc_<pou>_t<n>"。
            const std::vector<IlVarDecl> extra = {IlVarDecl{*target, "BOOL"}};
            std::vector<IrOp> body;
            if (!CompileIl(u, segName, text, ctx, &body, t.id, &extra)) return false;
            RebaseFragment(body, static_cast<long long>(ops.size()));
            ops.insert(ops.end(), body.begin(), body.end());
            return true;
        }
        const std::string stmts = "IF " + substStepMembers(u, t.condition) +
                                  " THEN\n    " + *target + " := 1;\nELSE\n    " +
                                  *target + " := 0;\nEND_IF;";
        std::vector<IrOp> body;
        if (!CompileSt(u, segName, stmts, ctx, &body, t.id)) return false;
        RebaseFragment(body, static_cast<long long>(ops.size()));
        ops.insert(ops.end(), body.begin(), body.end());
        return true;
    };

    // ---- 0. 运行期标志段（CODESYS 生成式 ST 的周期头；对侧段序见
    // SFCImplementationsCollector.Implementations：tip 沿 → Init/Reset →
    // Pause/QuitError → TransFlag → …）----
    // 各段按 per-POU 的 Use 开关裁剪（CODESYS FlagUsed 同一结构）；旧的"每拍恒发
    // 全套"在标志全开时行为逐字不变。now 提前到本节：重初始化/冻结块要写 t0
    //（对侧 _t := TIME()）。
    const std::string rootPre = "$SFC_" + pouName;
    const std::string tipEdge = SfcTipEdgeVarName(pouName);
    const std::string tipSave = SfcTipSaveVarName(pouName);
    // SFCTip 关（Use=false）时对侧根本不生成沿检测两行；COND 也不做 tip 改写。
    if (flagOn(SfcFlag::Tip)) {
        const std::string nt = rootPre + "_ntip";
        Emit(kNot, nt, tipSave);
        Emit(kAnd, tipEdge, F(SfcFlag::Tip), nt);       // TipEdge := SFCTip AND NOT TipSave
        Emit(kVarToVar, tipSave, F(SfcFlag::Tip));      // TipSave := SFCTip
    }
    const std::string now = rootPre + "_now";
    Emit(ir::OP_TIME_NOW, now);
    const std::string prevNow = rootPre + "_prev_now";
    const std::string prevNowInit = rootPre + "_prev_now_init";
    const std::string dt = rootPre + "_dt";
    Emit(kVarToLit, dt, "", "", 0);
    Emit(kIfBitSet, prevNowInit);
    Emit(kSub, dt, now, prevNow);
    Emit(kEndIf);
    Emit(kVarToVar, prevNow, now);
    Emit(kSetBit, prevNowInit);

    // 定时量与存储来源槽名 _<kind>_<动作>_<步>_<挂接序号>：同一步同一动作挂多条
    // 限定符时按 assocIdx 隔离，避免多定时器互相覆盖。
    auto unitSlot = [&](Unit& u, const char* kind, const std::string& act,
                        const std::string& stepName, size_t assocIdx) {
        return u.pre + "_" + kind + "_" + act + "_" + stepName + "_" +
               std::to_string(assocIdx);
    };

    // ---- 0.1 SFCInit / SFCReset 重初始化（CODESYS _sbInitResetFlag + initFlagCode）----
    // 语义：清错误三元组 → 所有步按 initial 复位（根图按 initial 赋值、子图步
    // 一律归零 —— 子图方程里的宿主 gate 下一拍会兜底）→ t0 刷新使激活时间从 0
    // 起算（对侧：非初始步 _t := TIME()、激活时后继 ._t := TIME()/.t := t#0ms
    // 的合并等价）→ SFCCurrentStep := '<初始步>'（对侧只有初始步追加这一行）。
    // Init 额外**跳过本拍**（RETURN）；Reset 重初始化后本拍继续自然演化
    // （条件读到的就是刚复位的 X，与对侧一致）。
    // 已知单缓冲差异：对侧 Init 跳段尾时 x := _x（可见状态提交）也跳过，Init 的
    // 效果晚一拍可见；本实现直接写 X，当拍即生效（与第 1 节首周期门控同一边界）。
    {
        const bool useInit = flagOn(SfcFlag::Init);
        const bool useReset = flagOn(SfcFlag::Reset);
        std::string initStepName;
        for (const auto& s : c.steps)
            if (s.initial) { initStepName = s.name; break; }
        if (useInit || useReset) {
            const std::string ir = rootPre + "_initrst";
            // 单开一项时就用那一项作条件（对侧 IF SFCInit / IF SFCReset，不是恒读两个）
            Emit(kVarToVar, ir, F(useInit ? SfcFlag::Init : SfcFlag::Reset));
            if (useInit && useReset) Emit(kOr, ir, ir, F(SfcFlag::Reset));
            Emit(kIfBitSet, ir);
            if (flagOn(SfcFlag::Error))
                Emit(kVarToLit, F(SfcFlag::Error), "", "", 0);
            if (flagOn(SfcFlag::Error) && flagOn(SfcFlag::ErrorStep))
                EmitStr(F(SfcFlag::ErrorStep), "");
            if (flagOn(SfcFlag::Error) && flagOn(SfcFlag::ErrorPOU))
                EmitStr(F(SfcFlag::ErrorPOU), "");
            if (flagOn(SfcFlag::Error) && flagOn(SfcFlag::ErrorAnalyzation))
                EmitStr(F(SfcFlag::ErrorAnalyzation), "");
            for (const auto& s : c.steps)
                Emit(kVarToLit, xVarOf(units.front(), s.name), "", "", s.initial ? 1 : 0);
            for (size_t ui = 1; ui < units.size(); ++ui)
                for (const auto& s : units[ui].ch->steps)
                    Emit(kVarToLit, xVarOf(units[ui], s.name), "", "", 0);
            for (const auto& a : c.actions)
                Emit(kClearBit, rootPre + "_s_" + a.name);
            for (Unit& u : units) {
                for (const auto& s : u.ch->steps) {
                    Emit(kVarToLit, pVarOf(u, s.name), "", "", 0);
                    Emit(kVarToVar, u.pre + "_t0_" + s.name, now);
                    for (size_t ai = 0; ai < s.actions.size(); ++ai) {
                        const auto& as = s.actions[ai];
                        const auto ait = actionCanon.find(ToLowerCopy(as.action));
                        if (ait == actionCanon.end()) continue;
                        if (as.qualifier == "SD" || as.qualifier == "DS") {
                            Emit(kVarToLit, unitSlot(u, "srton", ait->second, s.name, ai),
                                 "", "", 0);
                            Emit(kVarToLit, unitSlot(u, "ssrc", ait->second, s.name, ai),
                                 "", "", 0);
                        } else if (as.qualifier == "SL") {
                            Emit(kVarToLit, unitSlot(u, "rrton", ait->second, s.name, ai),
                                 "", "", 0);
                            Emit(kVarToLit, unitSlot(u, "ssrc", ait->second, s.name, ai),
                                 "", "", 0);
                        } else if (as.qualifier == "S") {
                            Emit(kVarToLit, unitSlot(u, "ssrc", ait->second, s.name, ai),
                                 "", "", 0);
                        }
                    }
                }
            }
            if (!initStepName.empty() && flagOn(SfcFlag::CurrentStep))
                EmitStr(F(SfcFlag::CurrentStep), initStepName);
            Emit(kEndIf);
            // Init 才跳过本拍（对侧 IF SFCInit THEN RETURN）；Reset 复位后继续演化。
            if (useInit) {
                Emit(kIfBitSet, F(SfcFlag::Init));
                EmitRet();
                Emit(kEndIf);
            }
        }
    }

    // ---- 0.2 SFCPause / SFCQuitError（CODESYS _sbPauseFlag）----
    // 两者同构：清错误三元组 + 刷新 t0（对侧每步 _t := TIME()：暂停期间 T 保持
    // 现值不增长，释放后从 ~0 重新起算）+ 跳过本拍其余全部 —— 条件、步方程、
    // 动作全不跑，整棵树冻结。两段各自按 FlagUsed 裁剪；QuitError 在对侧还要求
    // Error 启用（没有错误标志可清时整段不生成）。
    for (int pi = 0; pi < 2; ++pi) {
        const SfcFlag f = pi == 0 ? SfcFlag::Pause : SfcFlag::QuitError;
        // 对侧：Pause 只看 FlagUsed(Pause)；QuitError 还要求 Error 启用
        // （没有错误标志可清时整段不生成）。
        if (!flagOn(f)) continue;
        if (f == SfcFlag::QuitError && !flagOn(SfcFlag::Error)) continue;
        Emit(kIfBitSet, F(f));
        if (flagOn(SfcFlag::Error))
            Emit(kVarToLit, F(SfcFlag::Error), "", "", 0);
        if (flagOn(SfcFlag::Error) && flagOn(SfcFlag::ErrorStep))
            EmitStr(F(SfcFlag::ErrorStep), "");
        if (flagOn(SfcFlag::Error) && flagOn(SfcFlag::ErrorPOU))
            EmitStr(F(SfcFlag::ErrorPOU), "");
        if (flagOn(SfcFlag::Error) && flagOn(SfcFlag::ErrorAnalyzation))
            EmitStr(F(SfcFlag::ErrorAnalyzation), "");
        for (Unit& u : units)
            for (const auto& s : u.ch->steps)
                Emit(kVarToVar, u.pre + "_t0_" + s.name, now);
        if (f == SfcFlag::Pause) {
            for (Unit& u : units) {
                for (const auto& s : u.ch->steps) {
                    for (size_t ai = 0; ai < s.actions.size(); ++ai) {
                        const auto& as = s.actions[ai];
                        const auto ait = actionCanon.find(ToLowerCopy(as.action));
                        if (ait == actionCanon.end()) continue;
                        if (as.qualifier == "SD" || as.qualifier == "DS") {
                            const std::string on = unitSlot(u, "srton", ait->second, s.name, ai);
                            const std::string srt = unitSlot(u, "srt", ait->second, s.name, ai);
                            Emit(kIfBitSet, on);
                            Emit(kAdd, srt, srt, dt);
                            Emit(kEndIf);
                        } else if (as.qualifier == "SL") {
                            const std::string on = unitSlot(u, "rrton", ait->second, s.name, ai);
                            const std::string rrt = unitSlot(u, "rrt", ait->second, s.name, ai);
                            Emit(kIfBitSet, on);
                            Emit(kAdd, rrt, rrt, dt);
                            Emit(kEndIf);
                        }
                    }
                }
            }
        }
        EmitRet();
        Emit(kEndIf);
    }

    // ---- 0.3 SFCTrans := FALSE（CODESYS _sbTransFlag）----
    // 每拍先清、转换触发段（5.5）再置 1 —— 它是"本拍有转换发生"的单拍脉冲。
    // 刻意放在 pause 块之后：暂停拍不清（对侧段序如此；释放后第一拍由这里收尾）。
    if (flagOn(SfcFlag::Trans))
        Emit(kVarToLit, F(SfcFlag::Trans), "", "", 0);

    // ---- 1. 首周期初始化（根图） ----
    // 子图的初始步不在这里：它们的进入由宿主步的激活沿驱动（见各单元的状态方程），
    // 于是"首次进入 / 失活后再进入"共用同一条路径。
    const std::string init = rootPre + "_INIT";
    Emit(kIfBitClear, init);
    std::string initStepName;
    for (const auto& s : c.steps) {
        Emit(kVarToLit, xVarOf(units.front(), s.name), "", "", s.initial ? 1 : 0);
        if (s.initial && initStepName.empty()) initStepName = s.name;
    }
    for (Unit& u : units)
        for (const auto& s : u.ch->steps)
            Emit(kVarToVar, u.pre + "_t0_" + s.name, now);
    if (!initStepName.empty() && flagOn(SfcFlag::CurrentStep))
        EmitStr(F(SfcFlag::CurrentStep), initStepName);
    Emit(kSetBit, init);
    Emit(kEndIf);

    // ---- 1.6 步累计激活时间 T = X ? now - t0 : 0（每一步都维护） ----
    // Why no longer "on demand": the canvas' "step online time" is a regular online-watch criterion
    // (the switch in CODESYS' OptionsHelper corresponds to it), and watches read the frame's slot
    // snapshot -- with T only on steps that reference .T or have timeout/MinTime, "wanting to see
    // another step's time" would mean "attach a timeout to it first", forcing the wrong tool for the
    // job. The extra cost is 5 integer slot ops per step per scan, on the order of one timing
    // qualifier action, buying deterministic readable online durations.
    // Deactivation zeroes it (not "stops at last value"): same rule as .T semantics and 4a's elapsed.
    // 周期开始时算一次：此刻 X 还是上一拍结束的状态、t0 是该次激活的进入时刻，
    // 于是"进入那一拍 T=0、此后逐拍增长、失活归零"。段内后续（条件、守卫、超时）
    // 读到的都是本拍刚算好的值。
    for (Unit& u : units) {
        for (const auto& s : u.ch->steps) {
            const std::string tv = tVarOf(u, s.name);
            Emit(kVarToLit, tv, "", "", 0);
            Emit(kIfBitSet, xVarOf(u, s.name));
            Emit(kVarToVar, tv, now);
            Emit(kSub, tv, tv, u.pre + "_t0_" + s.name);
            Emit(kEndIf);
        }
    }

    // 动作时间取值：TIME 字面量折成毫秒；变量名在周期头读进 _at_<动作>_<步> 槽。
    // matiec 的 action_time 两种都收（iec_bison.yy 的 action_time 允许变量），
    // 且对 L/D 是"每周期取当前值"—— 这里同样每周期读一次，语义对齐。
    // 名字写错/字面量非法都点名报错：静默按 0 处理会让"延时 1 秒"变成"立即"。
    // 每个（动作, 步）挂接一个定时量槽：_at_<动作>_<步>。同一（动作, 步）挂两次
    // 不同限定符时槽名相同 —— 两处发射各自先写后读，顺序发射所以不会互相污染
    //（与守卫贡献临时量同一个道理）。每个单元各自装订（槽名带单元前缀）。
    auto emitActionTimesOf = [&](Unit& u) -> bool {
        for (const auto& s : u.ch->steps) {
            for (size_t ai = 0; ai < s.actions.size(); ++ai) {
                const auto& as = s.actions[ai];
                if (!SfcIsTimedQualifier(as.qualifier)) continue;
                const auto it = actionCanon.find(ToLowerCopy(as.action));
                if (it == actionCanon.end()) continue;  // 校验已拦截
                const std::string eid = u.hostElem.empty() ? s.id : u.hostElem;
                const std::string ctx =
                    u.ctxPfx + "步 " + s.name + " 动作 '" + it->second + "'";
                const std::string atVar = unitSlot(u, "at", it->second, s.name, ai);
                const std::string t = TrimCopy(as.time);
                long long ms = 0;
                std::string perr;
                if (ParseTimeText(TimeKind::Time, t, &ms, &perr)) {
                    if (ms < 0) {
                        err(ctx, "动作时间不能为负（'" + t + "'）", eid);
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
                                 "变量表里声明；名字不区分大小写）", eid);
                    return false;
                }
                err(ctx, "动作时间 '" + t + "' 无法解析：" + perr +
                             "；也不是变量名（动作时间只能是 TIME 字面量或已声明的变量）",
                    eid);
                return false;
            }
        }
        return true;
    };
    for (Unit& u : units)
        if (!emitActionTimesOf(u)) return fail();

    // 进入沿/离开沿（按需发射、备忘在单元里）：P/P0 守卫与定时装订/超时会在不同
    // 节里请求同一条沿，各处共用一份临时量。
    auto unitEdgeOf = [&](Unit& u, const std::string& stepName, bool enter) -> std::string {
        std::map<std::string, std::string>& m = enter ? u.enterVar : u.leaveVar;
        const auto it = m.find(stepName);
        if (it != m.end()) return it->second;
        const std::string v = u.pre + (enter ? "_act_" : "_dea_") + stepName;
        const std::string t = u.pre + (enter ? "_actn_" : "_dean_") + stepName;
        Emit(kVarToVar, t, enter ? pVarOf(u, stepName) : xVarOf(u, stepName));
        Emit(kNot, t, t);
        if (enter) Emit(kAnd, v, xVarOf(u, stepName), t);
        else       Emit(kAnd, v, t, pVarOf(u, stepName));
        m.emplace(stepName, v);
        return v;
    };
    // MinTime gate (CODESYS semantics): 0 while the step has been active for
    // less than minTime, 1 once T >= minTime. Comparison mirrors the timeout
    // monitor in 4e ("MIN > T -> not reached yet", inverted); the limit is read
    // per cycle (literals go to the slot, variables by declared name - same
    // rules as action times / step timeout). A step sourcing several
    // transitions shares one gate (memoized per unit): emitted at first request,
    // later transitions just AND the same variable.
    auto unitMinTimeGate = [&](Unit& u, const SfcStep& s) -> std::string {
        const auto it = u.minGateVar.find(s.name);
        if (it != u.minGateVar.end()) return it->second;
        const std::string lim = u.pre + "_mnt_" + s.name;
        const std::string gv = u.pre + "_mng_" + s.name;
        const std::string t = TrimCopy(s.minTime);
        long long ms = 0;
        std::string perr;
        if (ParseTimeText(TimeKind::Time, t, &ms, &perr)) {
            Emit(kVarToLit, lim, "", "", ms);
        } else {   // validation confirmed a project variable (match the declared
                   // spelling to keep the case)
            for (const auto& n : externalVars)
                if (IEquals(n, t.c_str())) {
                    Emit(kVarToVar, lim, n);
                    break;
                }
        }
        Emit(kVarToLit, gv, "", "", 1);
        Emit(kIfVarGrtVar, lim, tVarOf(u, s.name));   // MIN > T -> not reached yet
        Emit(kVarToLit, gv, "", "", 0);
        Emit(kEndIf);
        u.minGateVar.emplace(s.name, gv);
        return gv;
    };
    // ---- 2~3. 逐单元发射（条件/fire、优先级互斥、步方程）----
    // 顺序 = units 的 DFS 序（父图先于子图）：子图方程读宿主步的 X 时读到的是
    // 本拍刚更新过的值 —— 宿主刚激活的那一拍子图的初始步就能进来。
    // transFlags：转换触发处的标志置位清单（CODESYS _sbTransitionAssignment 的
    // 位置在动作体之后、步提交之前，所以这里只记账、5.5 节才发射），每项 =
    // (触发条件 effVars, 后继步名)。多后继（分叉）只记**最后一个**目标名：
    // 对侧的 _stFlags 逐个后继追加、后者覆盖前者，顺序 ST 下最后者胜。
    struct TransFlagSet {
        std::string cond;
        std::string target;   // SFCCurrentStep := '<target>'
    };
    std::vector<TransFlagSet> transFlags;
    for (size_t ui = 0; ui < units.size(); ++ui) {
        Unit& u = units[ui];
        const SfcChart& ch = *u.ch;
        // ---- 2. 转换条件与 fire ----
        std::vector<std::string> fireVars(ch.transitions.size());
        for (size_t i = 0; i < ch.transitions.size(); ++i) {
            const SfcTransition& t = ch.transitions[i];
            // span start of the transition's main block (condition + fire); see SfcElementSpan
            const size_t spanFirst = ops.size();
            if (!checkTransitionLang(
                    t, u.ctxPfx + "转换 " + t.id + "（" + endpDesc(u, t) + "）条件"))
                return fail();
            std::string condVar;
            const bool calcActive = chart.calcActiveTransOnly;
            const std::string transVar = "sfc_" + u.namePre + "_t" + std::to_string(i);
            // CalcActiveTransOnly（CODESYS _sbTransitionAssignment + SFCGeneratorTrans）：
            //   tmp := StepCondition;              // 源步全激活（含 MinTime 门）
            //   IF tmp THEN trans := cond ELSE trans := 0 END_IF;
            // 开启时先算 sourceCond，将 CompileCondition 包在 IF sourceCond 内短路求值。
            std::string sourceCond;
            if (calcActive) {
                sourceCond = u.pre + "_sc" + std::to_string(i);
                bool firstSrc = true;
                for (const auto& fid : t.from) {
                    const auto it = u.idName.find(fid);
                    if (it == u.idName.end()) continue;   // 校验已拦截
                    if (firstSrc) {
                        Emit(kVarToVar, sourceCond, xVarOf(u, it->second));
                        firstSrc = false;
                    } else {
                        Emit(kAnd, sourceCond, sourceCond, xVarOf(u, it->second));
                    }
                    const auto sit = u.byId.find(fid);
                    if (sit == u.byId.end() || sit->second->minTime.empty()) continue;
                    Emit(kAnd, sourceCond, sourceCond,
                         unitMinTimeGate(u, *sit->second));
                }
                if (firstSrc)   // 校验保证至少一个源步；兜底成 0，绝不等于条件
                    Emit(kVarToLit, sourceCond, "", "", 0);
                // 子图：宿主步失活时源步条件也不算成立（与下面 fire 的 gate 同口径）
                if (u.owner != nullptr) Emit(kAnd, sourceCond, sourceCond, u.gate);
                Emit(kIfBitSet, sourceCond);
                if (!CompileCondition(u, t, static_cast<int>(i), &condVar, true))
                    return fail();
                Emit(kVarToVar, transVar, condVar);
                Emit(kElse);
                Emit(kVarToLit, transVar, "", "", 0);
                Emit(kVarToLit, condVar, "", "", 0);
                Emit(kEndIf);
            } else {
                if (!CompileCondition(u, t, static_cast<int>(i), &condVar, false))
                    return fail();
            }
            // tip 族改写（SFCTip 与 SFCTipMode 独立门控，各自按开关裁剪）：
            //   TipMode 启用：cond := cond AND NOT SFCTipMode
            //   Tip 启用：    cond := cond OR __SFCTipEdge
            if (flagOn(SfcFlag::Tip) || flagOn(SfcFlag::TipMode)) {
                const std::string tw = u.pre + "_tw" + std::to_string(i);
                Emit(kVarToVar, tw, condVar);
                if (flagOn(SfcFlag::TipMode)) {
                    const std::string tn = u.pre + "_tn" + std::to_string(i);
                    Emit(kNot, tn, F(SfcFlag::TipMode));
                    Emit(kAnd, tw, tw, tn);
                }
                if (flagOn(SfcFlag::Tip)) {
                    Emit(kOr, tw, tw, tipEdge);
                }
                condVar = tw;
            }
            // fire = 条件 AND 所有源步激活（多源 = 并行汇合，IEC 双横线语义）
            // Source-step contribution for steps with MinTime: X AND T >= MIN
            // (CODESYS: outgoing transitions are not judged before the minimum
            // activation time). T comes from 1.6, the gate from unitMinTimeGate.
            const std::string f = u.pre + "_f" + std::to_string(i);
            Emit(kVarToVar, f, condVar);
            if (calcActive) {
                // 与对侧 `IF (cond) AND (StepCondition)` 同构：源步条件只算一次
                Emit(kAnd, f, f, sourceCond);
            } else {
                for (const auto& fid : t.from) {
                    const auto it = u.idName.find(fid);
                    if (it == u.idName.end()) continue;  // 校验已拦截
                    Emit(kAnd, f, f, xVarOf(u, it->second));
                    const auto sit = u.byId.find(fid);
                    if (sit == u.byId.end() || sit->second->minTime.empty()) continue;
                    Emit(kAnd, f, f, unitMinTimeGate(u, *sit->second));
                }
            }
            // 子图：宿主步失活 → 全部 fire 熄灭（步方程还要再乘一道 gate 兜底）
            if (u.owner != nullptr) Emit(kAnd, f, f, u.gate);
            fireVars[i] = f;
            r.elementSpans.push_back({u.elemPfx + t.id, int(spanFirst), int(ops.size())});
        }

        // ---- 2.5 同源转换优先级互斥 ----
        // IEC 演化规则：共享同一前级步的多个转换条件同拍为真时，只允许排序最前的
        // 一个触发；其余 fire 在此抑制。排序键 = (priority 升序, 声明顺序)，与参考
        // matiec 的 transition_list 插入规则一致（未指定 = 0 按序追加，带优先级的按
        // 升序插到第一个严格更大者之前；因此未指定者排在正优先级之前、负优先级之后）。
        // 参考对未带优先级的转换延后复位源步，于是参考里两条"都未指定"且同真的同源
        // 转换会同拍都触发；本项目对同源组一律互斥（图形顺序兜底），这条差异是刻意的
        //（test/sfc_test.cpp 第 10、12 组的断言就是这条语义）。
        std::vector<size_t> rank(ch.transitions.size());
        std::vector<size_t> order(ch.transitions.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
            if (ch.transitions[a].priority != ch.transitions[b].priority)
                return ch.transitions[a].priority < ch.transitions[b].priority;
            return a < b;  // 同优先级：图形（声明）顺序
        });
        for (size_t r0 = 0; r0 < order.size(); ++r0) rank[order[r0]] = r0;
        std::vector<std::string> effVars(ch.transitions.size());
        // 按优先级次序依次算 effVars：低优先级转换只被高优先级中"真正生效的 effVars[j]"抑制，
        // 避免 A>B>C 且 A 与 B 共享步、B 与 C 共享另一独立步时，已被 A 抑制的 B 误拦 C。
        for (size_t ord = 0; ord < order.size(); ++ord) {
            const size_t i = order[ord];
            std::vector<size_t> blockers;  // 与 i 共享源步且排序更前的转换
            for (size_t prev = 0; prev < ord; ++prev) {
                const size_t j = order[prev];
                bool shared = false;
                for (const auto& fid : ch.transitions[i].from) {
                    for (const auto& fjd : ch.transitions[j].from) {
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
            const std::string ef = u.pre + "_e" + std::to_string(i);
            Emit(kVarToVar, ef, fireVars[i]);
            for (size_t j : blockers) {
                const std::string nb = u.pre + "_nb" + std::to_string(i) + "_" +
                                       std::to_string(j);
                Emit(kNot, nb, effVars[j]);
                Emit(kAnd, ef, ef, nb);
            }
            effVars[i] = ef;
        }

        // ---- 2.6 转换触发标志记账（发射在 5.5：CODESYS 的 TransitionAssignment
        // 位于动作体之后、步提交之前）----
        // 条件用**优先级互斥后**的 effVars：被抑制的转换不算"发生了转换"
        // （对侧靠 IF/ELSE 的分支结构达到同一效果）。SFCCurrentStep 记最后一个
        // 目标步名（分叉时对侧逐个后继追加、最后者胜）。
        for (size_t i = 0; i < ch.transitions.size(); ++i) {
            const SfcTransition& t = ch.transitions[i];
            std::string target;
            for (const auto& tid : t.to) {
                const auto it = u.idName.find(tid);
                if (it != u.idName.end()) target = it->second;   // 最后者胜
            }
            if (target.empty()) continue;
            transFlags.push_back({effVars[i], target});
        }

        // ---- 3. 步状态方程 ----
        // 子图：_pe = 宿主步的激活沿（X AND NOT P）→ 初始步在同一拍进入；步方程
        // 整体再乘宿主 X（gate）—— 宿主失活的那拍所有子图步清零（整体复位），
        // 再次激活时只有初始步经 _pe 重新进入（"重新开始"）。
        std::string pe, pen;
        if (u.owner != nullptr) {
            pe = u.pre + "_pe";
            pen = u.pre + "_pen";
            Emit(kVarToVar, pe, u.gate);
            Emit(kVarToVar, pen, u.ownerP);
            Emit(kNot, pen, pen);
            Emit(kAnd, pe, pe, pen);
        }
        for (const auto& s : ch.steps) {
            // span start of the step's main block (in/out resolution + state equation); see SfcElementSpan
            const size_t stepSpanFirst = ops.size();
            const std::string inV = u.pre + "_in_" + s.name;
            const std::string outV = u.pre + "_out_" + s.name;
            bool hasIn = false, hasOut = false;
            for (size_t i = 0; i < ch.transitions.size(); ++i) {
                const SfcTransition& t = ch.transitions[i];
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
            // X' = (X AND NOT out) OR in（子图再加 _pe / gate 两项）
            const std::string u1 = u.pre + "_u1_" + s.name;
            const std::string u2 = u.pre + "_u2_" + s.name;
            Emit(kVarToVar, u1, outV);
            Emit(kNot, u1, u1);                       // 逻辑非（0/1）
            Emit(kVarToVar, u2, xVarOf(u, s.name));
            Emit(kAnd, u2, u2, u1);
            Emit(kOr, u2, u2, inV);
            if (u.owner != nullptr) {
                if (s.initial) Emit(kOr, u2, u2, pe);
                Emit(kAnd, u2, u2, u.gate);
            }
            Emit(kVarToVar, xVarOf(u, s.name), u2);
            r.elementSpans.push_back({u.elemPfx + s.id, int(stepSpanFirst), int(ops.size())});
        }
    }   // ---- 结束：逐单元状态方程 ----

    // ---- 4a. 全树进入沿与定时量装订 ----
    for (Unit& u : units) {
        const SfcChart& ch = *u.ch;
        for (const auto& s : ch.steps) {
            Emit(kIfBitSet, unitEdgeOf(u, s.name, true));
            Emit(kVarToVar, u.pre + "_t0_" + s.name, now);
            Emit(kEndIf);
        }
        for (const auto& s : ch.steps) {
            for (size_t ai = 0; ai < s.actions.size(); ++ai) {
                const auto& as = s.actions[ai];
                const std::string q = as.qualifier;
                if (q != "SD" && q != "DS") continue;
                const auto it = actionCanon.find(ToLowerCopy(as.action));
                if (it == actionCanon.end()) continue;  // 校验已拦截
                const std::string srt = unitSlot(u, "srt", it->second, s.name, ai);
                Emit(kIfBitSet, unitEdgeOf(u, s.name, true));
                Emit(kVarToVar, srt, now);
                Emit(kAdd, srt, srt, unitSlot(u, "at", it->second, s.name, ai));
                Emit(kVarToLit, unitSlot(u, "srton", it->second, s.name, ai), "", "", 1);
                Emit(kEndIf);
            }
        }
    }

    // ---- 4b. 全树置位遍（S / SL 置位与复位表 / SD / DS 到点）----
    for (Unit& u : units) {
        const SfcChart& ch = *u.ch;
        for (const auto& s : ch.steps) {
            for (size_t ai = 0; ai < s.actions.size(); ++ai) {
                const auto& as = s.actions[ai];
                const auto it = actionCanon.find(ToLowerCopy(as.action));
                if (it == actionCanon.end()) continue;  // 校验已拦截
                const std::string flag = rootPre + "_s_" + it->second;
                const std::string ssrc = unitSlot(u, "ssrc", it->second, s.name, ai);
                const std::string q = as.qualifier;
                if (q == "S") {
                    Emit(kIfBitSet, xVarOf(u, s.name));
                    Emit(kSetBit, flag);
                    Emit(kSetBit, ssrc);
                    Emit(kEndIf);
                } else if (q == "SL") {
                    // 激活沿置位存储 + 起复位表：t 后自动复位
                    const std::string rrt = unitSlot(u, "rrt", it->second, s.name, ai);
                    Emit(kIfBitSet, unitEdgeOf(u, s.name, true));
                    Emit(kSetBit, flag);
                    Emit(kSetBit, ssrc);
                    Emit(kVarToVar, rrt, now);
                    Emit(kAdd, rrt, rrt, unitSlot(u, "at", it->second, s.name, ai));
                    Emit(kVarToLit, unitSlot(u, "rrton", it->second, s.name, ai), "", "", 1);
                    Emit(kEndIf);
                } else if (q == "SD" || q == "DS") {
                    const std::string on = unitSlot(u, "srton", it->second, s.name, ai);
                    Emit(kIfBitSet, on);
                    Emit(kIfVarGrtVar, unitSlot(u, "srt", it->second, s.name, ai), now);
                    Emit(kElse);  // 到点：置位存储 + 收表（只置位一次）
                    Emit(kSetBit, flag);
                    Emit(kSetBit, ssrc);
                    Emit(kVarToLit, on, "", "", 0);
                    Emit(kEndIf);
                    Emit(kEndIf);
                }
            }
        }
    }

    // ---- 4c. 全树复位遍（R / SL 到点复位）—— 置于全树置位遍之后：跨宏步边界同样 R 优先 ----
    auto emitClearActionStoredSources = [&](const std::string& canonAct) {
        for (Unit& ru : units) {
            for (const auto& rs : ru.ch->steps) {
                for (size_t rai = 0; rai < rs.actions.size(); ++rai) {
                    const auto& ras = rs.actions[rai];
                    const auto rit = actionCanon.find(ToLowerCopy(ras.action));
                    if (rit == actionCanon.end() || rit->second != canonAct) continue;
                    if (ras.qualifier == "S" || ras.qualifier == "SD" ||
                        ras.qualifier == "DS" || ras.qualifier == "SL") {
                        Emit(kVarToLit, unitSlot(ru, "ssrc", canonAct, rs.name, rai), "", "", 0);
                    }
                }
            }
        }
    };
    for (Unit& u : units) {
        const SfcChart& ch = *u.ch;
        for (const auto& s : ch.steps) {
            for (size_t ai = 0; ai < s.actions.size(); ++ai) {
                const auto& as = s.actions[ai];
                const auto it = actionCanon.find(ToLowerCopy(as.action));
                if (it == actionCanon.end()) continue;  // 校验已拦截
                const std::string flag = rootPre + "_s_" + it->second;
                const std::string q = as.qualifier;
                if (q == "R") {
                    Emit(kIfBitSet, xVarOf(u, s.name));
                    Emit(kClearBit, flag);
                    emitClearActionStoredSources(it->second);
                    // IEC 61131-3：R 复位不仅清存储位，也取消同动作挂起的 SD/DS/SL 定时器（跨全部单元）
                    for (Unit& ru : units) {
                        for (const auto& rs : ru.ch->steps) {
                            for (size_t rai = 0; rai < rs.actions.size(); ++rai) {
                                const auto& ras = rs.actions[rai];
                                const auto rit = actionCanon.find(ToLowerCopy(ras.action));
                                if (rit == actionCanon.end() || rit->second != it->second) continue;
                                if (ras.qualifier == "SD" || ras.qualifier == "DS") {
                                    Emit(kVarToLit, unitSlot(ru, "srton", it->second, rs.name, rai),
                                         "", "", 0);
                                } else if (ras.qualifier == "SL") {
                                    Emit(kVarToLit, unitSlot(ru, "rrton", it->second, rs.name, rai),
                                         "", "", 0);
                                }
                            }
                        }
                    }
                    Emit(kEndIf);
                } else if (q == "SL") {
                    const std::string on = unitSlot(u, "rrton", it->second, s.name, ai);
                    Emit(kIfBitSet, on);
                    Emit(kIfVarGrtVar, unitSlot(u, "rrt", it->second, s.name, ai), now);
                    Emit(kElse);  // t 到：自动复位（之后可再被 S/SL 置位）
                    Emit(kClearBit, flag);
                    emitClearActionStoredSources(it->second);
                    Emit(kVarToLit, on, "", "", 0);
                    Emit(kEndIf);
                    Emit(kEndIf);
                }
            }
        }
    }

    // ---- 4d. 全树 DS 离开沿撤表 ----
    // 放在到点判定之后：同一拍既到点又离开时，参考的实现次序（周期头先减定时器、
    // 关联段再撤）是到点为先。撤表只停掉未到点的计时，已置位的存储不受影响。
    for (Unit& u : units) {
        const SfcChart& ch = *u.ch;
        for (const auto& s : ch.steps) {
            for (size_t ai = 0; ai < s.actions.size(); ++ai) {
                const auto& as = s.actions[ai];
                if (as.qualifier != "DS") continue;
                const auto it = actionCanon.find(ToLowerCopy(as.action));
                if (it == actionCanon.end()) continue;  // 校验已拦截
                Emit(kIfBitSet, unitEdgeOf(u, s.name, false));
                Emit(kVarToLit, unitSlot(u, "srton", it->second, s.name, ai), "", "", 0);
                Emit(kEndIf);
            }
        }
    }

    // ---- 4e. 步超时监视 ----
    for (Unit& u : units) {
        const SfcChart& ch = *u.ch;
        // 限值每拍取一次（字面量写进槽；变量按声明名读，与动作时间同口径）；
        // 监视位 = X AND T >= lim：到点写 1，未到/失活写 0。timeoutFlag 是工程
        // 变量（不是内部量），每拍都写 —— 步离开、重启都会回到 0。
        //
        // 同一 lim 同时驱动 CODESYS 的 MaxTime 错误三元组（VisitStep 的
        // "IF SFCEnableLimit AND step.t >= max THEN" 分支）：激活且超限时写
        // SFCError := TRUE / SFCErrorStep := '<步>' / SFCErrorPOU := '<POU>'。
        // timeout 字段就是 MaxTime 的输入（模型里没有第二个时间字段），现有
        // timeoutFlag 监视与三元组是两个独立输出、互不影响。
        // 门控（对侧结构）：SFCEnableLimit 总闸（默认 0 = 不报，HMI/用户代码置 1
        // 武装）；SFCTipMode 置真 = 单步调试期，暂停报错（对侧 IF NOT SFCTipMode）。
        // 每拍满足即写（不是沿）—— 与对侧一致。
        for (const auto& s : ch.steps) {
            if (s.timeout.empty()) continue;   // 校验已保证与 timeoutFlag 成对
            const std::string lim = u.pre + "_lim_" + s.name;
            const std::string t = TrimCopy(s.timeout);
            long long ms = 0;
            std::string perr;
            if (ParseTimeText(TimeKind::Time, t, &ms, &perr)) {
                Emit(kVarToLit, lim, "", "", ms);
            } else {   // 校验已确认是工程变量（按声明名逐字对回，保大小写）
                for (const auto& n : externalVars)
                    if (IEquals(n, t.c_str())) {
                        Emit(kVarToVar, lim, n);
                        break;
                    }
            }
            std::string flagName = s.timeoutFlag;
            for (const auto& n : externalVars)
                if (IEquals(n, s.timeoutFlag.c_str())) {
                    flagName = n;
                    break;
                }
            Emit(kVarToLit, flagName, "", "", 0);
            Emit(kIfBitSet, xVarOf(u, s.name));
            Emit(kIfVarGrtVar, lim, tVarOf(u, s.name));   // lim > T → 还没到
            Emit(kElse);
            Emit(kVarToLit, flagName, "", "", 1);
            Emit(kEndIf);
            Emit(kEndIf);
            // CODESYS MaxTime 错误三元组（与上面共用本拍刚写的 lim 槽）。
            // Error 未启用（Use=false）时整段不生成（对侧 FlagUsed(5) 的外层 if）；
            // EnableLimit/TipMode/ErrorStep/ErrorPOU 各自按开关裁剪。
            if (flagOn(SfcFlag::Error)) {
                Emit(kIfBitSet, xVarOf(u, s.name));
                Emit(kIfVarGrtVar, lim, tVarOf(u, s.name));   // lim > T → 还没到
                Emit(kElse);
                if (flagOn(SfcFlag::EnableLimit))
                    Emit(kIfBitSet, F(SfcFlag::EnableLimit));
                if (flagOn(SfcFlag::TipMode))
                    Emit(kIfBitClear, F(SfcFlag::TipMode));
                Emit(kVarToLit, F(SfcFlag::Error), "", "", 1);
                if (flagOn(SfcFlag::ErrorStep))
                    EmitStr(F(SfcFlag::ErrorStep), s.name);
                if (flagOn(SfcFlag::ErrorPOU))
                    EmitStr(F(SfcFlag::ErrorPOU), pouName);
                if (flagOn(SfcFlag::ErrorAnalyzation)) {
                    std::string analysis;
                    for (const auto& tr : ch.transitions) {
                        bool fromThis = false;
                        for (const auto& fid : tr.from)
                            if (fid == s.id) { fromThis = true; break; }
                        if (!fromThis) continue;
                        if (!analysis.empty()) analysis += "; ";
                        const std::string ctext = TrimCopy(tr.condition);
                        analysis += ctext.empty() ? tr.id : ctext;
                    }
                    EmitStr(F(SfcFlag::ErrorAnalyzation), analysis);
                }
                if (flagOn(SfcFlag::TipMode)) Emit(kEndIf);
                if (flagOn(SfcFlag::EnableLimit)) Emit(kEndIf);
                Emit(kEndIf);
                Emit(kEndIf);
            }
        }
    }   // ---- 结束：逐单元发射 ----

    // ---- 5. 动作守卫 + 体 ----
    // 守卫 = OR(各挂接条件的贡献)。存储类限定符（S/R/SD/DS/SL）的贡献都是存储
    // 标志本身 —— 与参考"state |= stored"一致；L/D 是纯电平（不存储），P0 是
    // 离开沿，N 是激活电平。
    //
    // 发射次序按**动作标识符升序**，不是动作表声明序：参考从编译器版本
    // 3.2.1.20 起把每个挂接的激活/失活段攒到实现末尾，再按
    // ActionComparer（只比 Common.GetIdentifier(Name)）全局排序发
    // （[O]SFCImplementationsCollector.cs:103-120）。两个动作同拍写同一变量时，
    // 相对次序因此可观察：标识符大的后写、最终生效。排序键用小写名：对侧
    // String.CompareTo 对 ASCII 标识符与大小写不敏感序一致，而动作名已被校验
    // 为大小写不敏感唯一（见上面的重复检查），所以不会出现并列；stable_sort
    // 仍保留声明序作兜底，避免将来放宽唯一性时结果随机。
    std::vector<const SfcAction*> orderedActions;
    orderedActions.reserve(c.actions.size());
    for (const auto& a : c.actions) orderedActions.push_back(&a);
    std::stable_sort(orderedActions.begin(), orderedActions.end(),
                     [](const SfcAction* x, const SfcAction* y) {
                         return ToLowerCopy(x->name) < ToLowerCopy(y->name);
                     });
    for (const SfcAction* ap : orderedActions) {
        const SfcAction& a = *ap;
        const std::string guard = rootPre + "_g_" + a.name;
        const std::string flag = rootPre + "_s_" + a.name;
        bool hasGuard = false;
        std::string firstElem;             // 体出错时的画布定位点（最外层可见图元）
        Unit* bodyUnit = nullptr;          // 体的归属单元：第一个引用该动作的步所在层
        auto contribute = [&](const std::string& cond) {
            if (hasGuard) Emit(kOr, guard, guard, cond);
            else Emit(kVarToVar, guard, cond);
            hasGuard = true;
        };
        int ilSeq = 0;   // 互锁片段的包装名序号（动作/步名不保证是合法 ST 标识符）
        // 记录所有引用本动作的步动作块断点键（与 SfcBreakpointKeys 拼法逐字一致：`<pfx><step.id>#a<ai>`）
        std::vector<std::string> actionAssocKeys;
        const bool hasNonEmptyBody =
            a.body.find_first_not_of(" \t\r\n") != std::string::npos;
        // 逐单元扫描：同一动作可被多层图的多个步引用 —— 守卫 OR 全部贡献；守卫与
        // 存储标志按根前缀发射（跨层共享一份），因而命名不随单元走。
        for (Unit& u : units) {
            for (const auto& s : u.ch->steps) {
                for (size_t ai = 0; ai < s.actions.size(); ++ai) {
                    const auto& as = s.actions[ai];
                    if (!IEquals(as.action, a.name.c_str())) continue;
                    const std::string assocKey = u.elemPfx + s.id + "#a" + std::to_string(ai);
                    actionAssocKeys.push_back(assocKey);
                    const size_t assocSpanFirst = ops.size();
                    if (bodyUnit == nullptr) {
                        bodyUnit = &u;
                        firstElem = u.hostElem.empty() ? s.id : u.hostElem;
                    }
                    const std::string q = as.qualifier;
                    // R 仅负责复位存储与取消定时器，不作为动作执行贡献源，也不用 flag 驱动自身指示器
                    if (q == "R") {
                        for (const auto& ind : as.indicators) {
                            std::string indName = ind;
                            for (const auto& n : externalVars)
                                if (IEquals(n, ind.c_str())) { indName = n; break; }
                            Emit(kVarToLit, indName, "", "", 0);
                        }
                        continue;
                    }
                    std::string cv;   // 本条挂接的贡献（含互锁）
                    if (q == "S" || q == "SD" || q == "DS" || q == "SL") {
                        // 仅当本条挂接曾触发存储（ssrc=1）且存储标志仍为真时才贡献，
                        // 避免从未触发的非激活步 S 挂接绕过其他步的互锁保护。
                        const std::string scv = unitSlot(u, "scv", a.name, s.name, ai);
                        Emit(kAnd, scv, flag, unitSlot(u, "ssrc", a.name, s.name, ai));
                        cv = scv;
                    } else if (q == "P" || q == "P1") {
                        cv = unitEdgeOf(u, s.name, true);   // 激活沿一次
                    } else if (q == "P0") {
                        cv = unitEdgeOf(u, s.name, false);  // 失活沿一次
                    } else if (q == "L" || q == "D") {
                        // L：X AND elapsed < 时间；D：X AND elapsed >= 时间
                        //（参考的 __time_cmp(T.value, t) 同序：比较的两个操作数
                        // 一个来自步、一个每周期现取）
                        const std::string atv = unitSlot(u, "at", a.name, s.name, ai);
                        const std::string el = unitSlot(u, "el", a.name, s.name, ai);
                        const std::string qv = unitSlot(u, "q", a.name, s.name, ai);
                        Emit(kVarToVar, el, now);
                        Emit(kSub, el, el, u.pre + "_t0_" + s.name);
                        Emit(kVarToLit, qv, "", "", 0);
                        Emit(kIfBitSet, xVarOf(u, s.name));
                        Emit(kIfVarGrtVar, atv, el);  // 时间 > 已过 = 还没到点
                        if (q == "L") Emit(kVarToLit, qv, "", "", 1);
                        else {
                            Emit(kElse);
                            Emit(kVarToLit, qv, "", "", 1);
                        }
                        Emit(kEndIf);
                        Emit(kEndIf);
                        cv = qv;
                    } else {  // N
                        cv = xVarOf(u, s.name);
                    }
                    // 互锁：挂接上的 ST 布尔表达式（S7-GRAPH 风格）编成单元内的布尔
                    // 槽，贡献改为 cv AND 互锁 —— 只闸体的执行与指示器，不碰 4b/4c
                    // 已按限定符发射的存储置位/复位（存储语义与互锁正交）。
                    if (!TrimCopy(as.interlock).empty()) {
                        const std::string ilv = unitSlot(u, "il", a.name, s.name, ai);
                        const std::string plain =
                            "sfc_" + u.namePre + "_il_" + a.name + "_" + std::to_string(ilSeq);
                        u.ext.push_back(plain);
                        u.renames[ToLowerCopy(plain)] = ilv;
                        const std::string stmts =
                            "IF " + substStepMembers(u, as.interlock) +
                            " THEN\n    " + plain + " := 1;\nELSE\n    " + plain +
                            " := 0;\nEND_IF;";
                        const std::string ilctx =
                            u.ctxPfx + "步 " + s.name + " 动作 '" + a.name + "' 互锁";
                        const std::string seg =
                            "SFC_" + u.namePre + "_IL" + std::to_string(ilSeq++);
                        std::vector<IrOp> ilbody;
                        if (!CompileSt(u, seg, stmts, ilctx, &ilbody,
                                       u.hostElem.empty() ? s.id : u.hostElem))
                            return fail();
                        RebaseFragment(ilbody, static_cast<long long>(ops.size()));
                        ops.insert(ops.end(), ilbody.begin(), ilbody.end());
                        const std::string icv = unitSlot(u, "icv", a.name, s.name, ai);
                        Emit(kVarToVar, icv, cv);
                        Emit(kAnd, icv, icv, ilv);
                        cv = icv;
                    }
                    // 指示器（IEC Ed.3）：动作生效期间写真的已声明变量。写含互锁的
                    // 总贡献值，且每周期都写 —— 恒假时落回 0，不留悬空真值。
                    for (const auto& ind : as.indicators) {
                        std::string indName = ind;
                        for (const auto& n : externalVars)
                            if (IEquals(n, ind.c_str())) { indName = n; break; }
                        Emit(kVarToVar, indName, cv);
                    }
                    contribute(cv);
                    if (!hasNonEmptyBody && ops.size() > assocSpanFirst) {
                        r.elementSpans.push_back(
                            {assocKey, int(assocSpanFirst), int(ops.size())});
                    }
                }
                // Entry/exit action cells (CODESYS E/X): run once on the step's
                // activation / deactivation edge. Shares the very same edge
                // variables as qualifiers P/P0 (unitEdgeOf), so subchart gating
                // and edge memoization come for free. Interlock/indicators are
                // association-level concepts - a cell has no association, so
                // neither applies.
                for (int edge = 0; edge < 2; ++edge) {
                    const std::string& ref = edge == 0 ? s.entryAction : s.exitAction;
                    if (ref.empty() || !IEquals(ref.c_str(), a.name.c_str())) continue;
                    if (bodyUnit == nullptr) {
                        bodyUnit = &u;
                        firstElem = u.hostElem.empty() ? s.id : u.hostElem;
                    }
                    contribute(unitEdgeOf(u, s.name, edge == 0));
                }
            }
        }
        if (!hasGuard) continue;  // 未被任何步引用（校验已报错）
        // 体（非空时在守卫内执行）：只编一次，归属 = 第一个引用该动作的步所在单元
        //（步名/.T 的解析按那个单元的可见性做 —— 预扫描同序记账）。
        if (hasNonEmptyBody) {
            Unit& bu = *bodyUnit;
            const std::string ctxName = bu.ctxPfx + "动作 " + a.name;
            if (!checkActionLang(a, ctxName)) return fail();
            const std::string seg = "SFC_" + pouName + "_A_" + a.name;
            const bool asIl = actionLangIsIl(a);
            const std::string text = substStepMembers(bu, a.body);
            std::vector<IrOp> body;
            if (!(asIl ? CompileIl(bu, seg, text, ctxName + "（IL）", &body, firstElem)
                       : CompileSt(bu, seg, text, ctxName, &body, firstElem)))
                return fail();
            const size_t bodySpanFirst = ops.size();
            Emit(kIfBitSet, guard);
            RebaseFragment(body, static_cast<long long>(ops.size()));
            ops.insert(ops.end(), body.begin(), body.end());
            Emit(kEndIf);
            const int bodySpanEnd = int(ops.size());
            for (const std::string& ak : actionAssocKeys)
                r.elementSpans.push_back({ak, int(bodySpanFirst), bodySpanEnd});
        }
    }

    // ---- 5.5 转换触发标志（CODESYS _sbTransitionAssignment 的位置：动作体
    // 之后、步提交之前）----
    // 每拍由 5 的动作体先读 SFCCurrentStep —— 读到的是上一拍的值（对侧同序：
    // 动作在 TransitionAssignment 之前），下一拍起才是新的当前步名。
    const bool useTransFlag = flagOn(SfcFlag::Trans);
    const bool useCurStepFlag = flagOn(SfcFlag::CurrentStep);
    if (useTransFlag || useCurStepFlag) {
        for (const auto& tf : transFlags) {
            Emit(kIfBitSet, tf.cond);
            if (useTransFlag) Emit(kVarToLit, F(SfcFlag::Trans), "", "", 1);
            if (useCurStepFlag) EmitStr(F(SfcFlag::CurrentStep), tf.target);
            Emit(kEndIf);
        }
    }

    // ---- 6. 步上一拍状态 ----
    // 每单元各存一份：P = 上一拍结束时的 X。放在全部方程与动作体之后 —— 下一拍
    // 读的 P 就是这一拍结束的 X（激活/离开沿与子图 _pe 都靠它）。
    for (Unit& u : units)
        for (const auto& s : u.ch->steps)
            Emit(kVarToVar, pVarOf(u, s.name), xVarOf(u, s.name));

    // ---- 收尾：RETURN 占位回填到段尾（Init/Pause/QuitError 的"跳过本拍"）----
    // 目标 = 紧随其后的 END_OF_PROGRAM 下标：解释器 case 255 = 结束本 POU。
    for (size_t idx : retJumps)
        ops[idx].literal = IrValue(static_cast<long long>(ops.size()));
    Emit(kEndOfProgram);

    if (!r.errors.empty()) return fail();
    r.ok = true;
    return r;
}

} // namespace ladderapp
