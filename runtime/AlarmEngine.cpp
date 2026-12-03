#include "AlarmEngine.h"

#include "ladderapp/common/ExprEval.hpp"

#include <algorithm>
#include <cctype>
#include <iterator>
#include <map>

namespace ladderapp {
namespace rt {

namespace {

std::string LowerAscii(const std::string& s)
{
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out += static_cast<char>(std::tolower(c));
    return out;
}

// Name comparison uses the same rule as the project side (IEC identifiers are
// case-insensitive).
bool SameName(const std::string& a, const std::string& b)
{
    return LowerAscii(a) == LowerAscii(b);
}

std::string TrimName(const std::string& s)
{
    const char* ws = " \t\r\n";
    const auto b = s.find_first_not_of(ws);
    if (b == std::string::npos) return std::string();
    return s.substr(b, s.find_last_not_of(ws) - b + 1);
}

}  // namespace

const std::vector<AlarmEngine::Event>& AlarmEngine::RequiredEvents(AlarmAckMethod m)
{
    using E = Event;
    static const std::vector<E> kAck{E::Ack};
    static const std::vector<E> kRep{E::Deactivate};
    static const std::vector<E> kRepAck{E::Deactivate, E::Ack};
    static const std::vector<E> kAckRep{E::Ack, E::Deactivate};
    static const std::vector<E> kAckRepAck{E::Ack, E::Deactivate, E::Ack};
    switch (m) {
        case AlarmAckMethod::Rep:       return kRep;
        case AlarmAckMethod::RepAck:    return kRepAck;
        case AlarmAckMethod::AckRep:    return kAckRep;
        case AlarmAckMethod::AckRepAck: return kAckRepAck;
        case AlarmAckMethod::Ack:       break;
    }
    return kAck;
}

void AlarmEngine::Advance(const std::vector<Event>& seq, std::uint32_t& consumed,
                          bool holds, bool& closed, bool& unacked, bool& active)
{
    // "原因消失"在这里是**状态**而不是边沿：还在等的"消因"步骤，只要此刻条件已不成立
    // 就一并吃掉，不等下一拍 —— 否则"原因早已消失、人才点确认"这条最常见的路径会
    // 永远收不了口。
    for (std::size_t i = 0; i < seq.size(); ++i) {
        if ((consumed & (1u << i)) == 0 && seq[i] == Event::Deactivate && !holds)
            consumed |= (1u << i);
    }
    closed = true;
    unacked = false;
    for (std::size_t i = 0; i < seq.size(); ++i) {
        if (consumed & (1u << i)) continue;
        closed = false;
        if (seq[i] == Event::Ack) unacked = true;
    }
    // 锁存不写死在某一档上，而是从序列本身推：**没有"消因"这一步**（ACK 档的状态图里
    // 只有 Activate/Confirm）= 原因消失不该让它退出活动态，只能由人确认收口。
    // 有序因步骤的档位，条件一消失就转"等待确认"（对侧 AlarmState.WaitingForConfirmation）。
    const bool noDeactivate =
        std::none_of(seq.begin(), seq.end(), [](Event e) { return e == Event::Deactivate; });
    active = closed ? false : (holds || noDeactivate);
    if (closed) consumed = 0;
}

void AlarmEngine::Configure(const AlarmConfig& cfg)
{
    std::lock_guard<std::mutex> lk(mtx_);
    // 组是容器，引擎只看展平后的行（未分组在前）：这样容器化不改 LA1，也不让
    // 实时侧关心归属。组名按同序记下来，GetAlarms 要用它回话。
    defs_ = cfg.FlatAlarms();
    groupOf_ = cfg.FlatGroups();
    states_.assign(defs_.size(), AlarmRuntime{});
    slots_.assign(defs_.size(), Slot{});
    // 类按名字解析（工程侧校验已保证引用存在；这里解析不到就走保守档：要确认、不归档）。
    cls_.clear();
    cls_.reserve(defs_.size());
    for (const auto& d : defs_) {
        AlarmClassState c;
        c.name = d.className;
        c.archiving = false;
        c.ack = AlarmAckMethod::Ack;
        if (const AlarmClassDef* def = FindAlarmClass(cfg, d.className)) {
            c.name = def->name;
            c.priority = def->priority;
            c.archiving = def->archiving;
            c.ack = def->ack;
            c.acknowledgeSeparately = def->acknowledgeSeparately;
            c.minAckGroup = def->minAckGroup;
            c.displayOptions = def->displayOptions;
            c.notificationActions = def->notificationActions;
        }
        cls_.push_back(std::move(c));
    }
    for (std::size_t i = 0; i < states_.size(); ++i) {
        states_[i].cls = cls_[i];
        if (i < groupOf_.size()) states_[i].group = groupOf_[i];
    }
    // 组级抑制表达式按组名解析（行是展平的；归属容器在 Configure 时已经不在了）。
    groupDeact_.assign(defs_.size(), std::string());
    anyDeact_ = false;
    for (std::size_t i = 0; i < defs_.size() && i < groupOf_.size(); ++i) {
        const std::string want = LowerAscii(TrimName(groupOf_[i]));
        if (want.empty()) continue;
        for (const auto& g : cfg.groups) {
            if (LowerAscii(TrimName(g.name)) == want) {
                groupDeact_[i] = TrimName(g.deactivation);
                if (!groupDeact_[i].empty()) anyDeact_ = true;
                break;
            }
        }
    }
    // 预解析每条报警的热路径字段，避免每 1ms 扫描周期在锁内重复 TrimName 与字符串比较
    auto looksLikeExpr = [](const std::string& s) -> bool {
        if (s.empty()) return false;
        for (unsigned char ch : s) {
            if (!(std::isalnum(ch) || ch == '_' || ch == '.' || ch == '$' ||
                  ch == '%' || ch == '[' || ch == ']'))
                return true;
        }
        return false;
    };
    for (std::size_t i = 0; i < defs_.size(); ++i) {
        Slot& sl = slots_[i];
        sl.varTrimmed = TrimName(defs_[i].var);
        sl.deactTrimmed = TrimName(defs_[i].deactivation);
        if (!sl.deactTrimmed.empty()) anyDeact_ = true;
        sl.varIsExpr = looksLikeExpr(sl.varTrimmed);
        const std::string lop = TrimName(defs_[i].limitOp);
        const std::string hop = TrimName(defs_[i].limitHighOp);
        sl.loStrict = (defs_[i].kind == AlarmKind::Below) ? (lop == "<") : (lop == ">");
        sl.hiStrict = (hop == "<");
        sl.loIncl = (lop == "<=");
        sl.hiIncl = (hop == ">=");
    }
    // 文本列表按组名（小写）存一份快照；空列表不存（取词时直接回落报警名/消息）。
    // 组引用共享对象时先解析成对象里的那张表 —— 运行期不再回看工程。
    textListsByGroup_.clear();
    for (const auto& g : cfg.groups) {
        const AlarmTextList* list = EffectiveGroupTextList(cfg, g);
        if (list != nullptr && !list->IsDefault())
            textListsByGroup_[LowerAscii(TrimName(g.name))] = *list;
    }
    // 存储对象：每个组按引用解析成（对象名, 条数上限）。缺省档也用 "" 登记一份 ——
    // 未分组报警与"没引用对象"的组都落在它上面。
    storageByGroup_.clear();
    storageCaps_.clear();
    storageCfgs_.clear();
    storageCaps_[""] = AlarmStorageRecords(cfg.storage, kAlarmStorageHardCap);
    storageCfgs_[""] = cfg.storage;
    for (const auto& g : cfg.groups) {
        std::string name;
        const AlarmStorageConfig sc = EffectiveGroupStorage(cfg, g, &name);
        const std::size_t cap = AlarmStorageRecords(sc, kAlarmStorageHardCap);
        storageByGroup_[LowerAscii(TrimName(g.name))] = name;
        storageCaps_[name] = cap;
        storageCfgs_[name] = sc;
    }
    std::size_t totalCap = 0;
    for (const auto& kv : storageCaps_) totalCap += kv.second;
    // 内存总量仍有顶：对侧每个存储对象一个文件，条数各算各的；我方是嵌入进程，
    // 多对象相加不能把内存撑爆（每对象各自的上限仍按各自档位生效）。
    capacity_ = totalCap == 0 ? kMaxEvents
                              : std::min<std::size_t>(totalCap, kAlarmStorageHardCap);
    // 上级报警按下标解析（工程侧已校验存在、非自指、不成环）
    parentIdx_.assign(defs_.size(), -1);
    for (std::size_t i = 0; i < defs_.size(); ++i) {
        const std::string want = LowerAscii(TrimName(defs_[i].higherPrioName));
        if (want.empty()) continue;
        for (std::size_t k = 0; k < defs_.size(); ++k) {
            if (LowerAscii(TrimName(defs_[k].name)) == want) {
                parentIdx_[i] = static_cast<int>(k);
                break;
            }
        }
    }
    events_.clear();
    eventCountByStorage_.clear();
    storageFull_.clear();
    pending_.clear();
    nextEventSeq_ = 1;
}

std::size_t AlarmEngine::Capacity() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    return capacity_;
}

std::size_t AlarmEngine::CapOfLocked(const std::string& storage) const
{
    const auto it = storageCaps_.find(storage);
    return it == storageCaps_.end() ? kMaxEvents : it->second;
}

std::size_t AlarmEngine::StorageCapacity(const std::string& name) const
{
    std::lock_guard<std::mutex> lk(mtx_);
    return CapOfLocked(name);
}

AlarmStorageConfig AlarmEngine::StorageConfigOf(const std::string& name) const
{
    std::lock_guard<std::mutex> lk(mtx_);
    const auto it = storageCfgs_.find(name);
    if (it != storageCfgs_.end()) return it->second;
    const auto def = storageCfgs_.find(std::string());
    return def == storageCfgs_.end() ? AlarmStorageConfig{} : def->second;
}

std::vector<std::string> AlarmEngine::StorageNames() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<std::string> out;
    // 缺省档排最前：它的文件就是老文件名，老历史因此照读，不用迁移。
    if (storageCaps_.count(std::string()) != 0) out.push_back(std::string());
    for (const auto& kv : storageCaps_)
        if (!kv.first.empty()) out.push_back(kv.first);
    return out;
}

void AlarmEngine::ClearStates()
{
    std::lock_guard<std::mutex> lk(mtx_);
    states_.assign(defs_.size(), AlarmRuntime{});
    slots_.assign(defs_.size(), Slot{});
    for (std::size_t i = 0; i < states_.size() && i < cls_.size(); ++i) {
        states_[i].cls = cls_[i];
        if (i < groupOf_.size()) states_[i].group = groupOf_[i];
    }
}

void AlarmEngine::PushEvent(long long uptimeMs, const Clock& clock, const AlarmDef& def,
                            const AlarmClassState& cls, const std::string& group,
                            const char* event, double value,
                            const std::vector<std::pair<std::string, double>>& latchValues,
                            const std::vector<std::pair<std::string, std::string>>& latchTexts,
                            const Notifier& notifier, const Suppressor& suppressor,
                            const std::string& ackUser, const std::string& ackComment,
                            bool isConfirm)
{
    AlarmEvent e;
    e.uptimeMs = uptimeMs;
    // Only events ask for the wall clock: taking it every scan would be pure
    // overhead on the hot path (and nothing would consume it).
    e.wallClock = clock ? clock() : std::string();
    e.name = def.name;
    e.messageId = def.name;   // 主消息 ID = 报警名（文本列表行按同一个键）
    e.group = group;
    // 归档到哪个存储对象：组引用给的名字（空 = 项目缺省档）。历史文件按它分开。
    {
        const auto it = storageByGroup_.find(LowerAscii(TrimName(group)));
        e.storage = it == storageByGroup_.end() ? std::string() : it->second;
    }
    e.message = def.message.empty() ? def.name : def.message;
    // 历史文件写的也是**缺省语言**的文本（不是报警行上的回落串）；查询时
    // Snapshot 再按请求语言用 messageId 重新取词。
    const auto textList = textListsByGroup_.find(LowerAscii(TrimName(group)));
    if (textList != textListsByGroup_.end()) {
        e.message = LocalizedAlarmText(textList->second, def.name, e.message, std::string());
    }
    // 等级/优先级是**当时**那个类的值：类后来改名或删掉，历史里这条仍是发生时的档。
    e.className = cls.name;
    e.priority = cls.priority;
    e.event = event;
    e.value = value;
    e.latchValues = latchValues;
    e.latchTexts = latchTexts;
    e.ackUser = ackUser;
    e.ackComment = ackComment;
    bool stopWhenFull = false;
    {
        const auto cfgIt = storageCfgs_.find(e.storage);
        if (cfgIt != storageCfgs_.end()) {
            stopWhenFull = cfgIt->second.stopWhenFull;
        } else {
            const auto defIt = storageCfgs_.find(std::string());
            if (defIt != storageCfgs_.end()) stopWhenFull = defIt->second.stopWhenFull;
        }
    }
    const std::size_t cap = CapOfLocked(e.storage);
    std::size_t& same = eventCountByStorage_[e.storage];
    bool recorded = true;
    if (stopWhenFull && (storageFull_[e.storage] || same >= cap)) {
        // 满容量停止写入：不消耗 seq（避免历史序号空洞），保留已有历史不被覆盖，
        // 仅继续执行报警类的通知动作。
        storageFull_[e.storage] = true;
        recorded = false;
    } else {
        e.seq = nextEventSeq_++;
        events_.push_back(e);
        ++same;
        if (stopWhenFull && same >= cap) storageFull_[e.storage] = true;
        // 每个存储对象各自保留：只丢这一档最旧的记录。若按全局 FIFO 丢，引用小容量
        // 存储的组会把别的组的记录挤掉 —— 那等于容量配置没落地。
        for (auto it = events_.begin(); it != events_.end() && same > cap;) {
            if (it->storage == e.storage) {
                it = events_.erase(it);
                --same;
            } else {
                ++it;
            }
        }
        // 内存总量的硬顶（多个存储对象相加不能无界；每对象的档位仍各自生效）
        while (events_.size() > kAlarmStorageHardCap) {
            auto& frontCnt = eventCountByStorage_[events_.front().storage];
            if (frontCnt > 0) --frontCnt;
            events_.pop_front();
        }
    }
    // 归档由类决定（对侧 Archiving 就是"这条报警进不进报警存储"）。不归档的仍在
    // 查询环形里，界面上看得到 —— 只是不进那个要跨重启活下来的文件。
    // 落盘队列同样封顶：调用方若长时间不取（单测直接驱动引擎、或落盘一直失败），
    // 队列不能无界增长。
    if (recorded && cls.archiving) {
        pending_.push_back(events_.back());
        while (pending_.size() > capacity_) pending_.pop_front();
    }
    // Fire class-level notification actions matching this transition (unless deactivated).
    if (notifier && !cls.notificationActions.empty()) {
        const std::string evLow = LowerAscii(event != nullptr ? event : "");
        for (const auto& na : cls.notificationActions) {
            bool match = na.transitions.empty();
            const char* matchedTr = event;
            for (const auto& tr : na.transitions) {
                const std::string trLow = LowerAscii(TrimName(tr));
                if (trLow == evLow) {
                    match = true;
                    matchedTr = event;
                    break;
                }
                if (isConfirm && trLow == "confirm") {
                    match = true;
                    matchedTr = "confirm";
                    break;
                }
            }
            if (!match) continue;
            if (!TrimName(na.deactivation).empty() && suppressor) {
                bool sup = false;
                if (suppressor(na.deactivation, sup) && sup) continue;
            }
            notifier(na, def, matchedTr);
        }
    }
}

void AlarmEngine::Evaluate(long long uptimeMs, const Reader& read, const Clock& clock,
                           const Suppressor& suppressor, const Notifier& notifier,
                           const TextReader& readText)
{
    std::lock_guard<std::mutex> lk(mtx_);
    // 同一段表达式（尤其是组级）在一拍里只求一次；仅在配置含抑制表达式时才会写入。
    std::vector<std::pair<std::string, std::pair<bool, bool>>> suppressCache;
    const auto isSuppressed = [&](const std::string& expr, bool& readable) -> bool {
        if (expr.empty() || !suppressor) return false;
        for (const auto& kv : suppressCache) {
            if (kv.first == expr) {
                readable = kv.second.second;
                return kv.second.first;
            }
        }
        bool suppressed = false;
        const bool ok = suppressor(expr, suppressed);
        if (!ok) suppressed = false;   // 求不出来按"不抑制"，宁可报出来也别静默藏掉
        suppressCache.emplace_back(expr, std::make_pair(suppressed, ok));
        readable = ok;
        return suppressed;
    };
    const std::size_t n = std::min(defs_.size(), std::min(states_.size(), slots_.size()));
    for (std::size_t i = 0; i < n; ++i) {
        const AlarmDef& def = defs_[i];
        AlarmRuntime& st = states_[i];
        Slot& slot = slots_[i];
        const AlarmClassState& cls = cls_[i];
        const auto& seq = RequiredEvents(cls.ack);

        // Deactivation 只在"激活"前门控（对侧生成码：Activate 事件前查
        // IsDeactivated，[AO]AlarmGroupSTCodeGenerator.cs:527）。已经活动的报警
        // 不因抑制而改变状态 —— 抑制不是消因，也不是自动确认。
        bool deactReadable = true;
        bool deact = false;
        if (anyDeact_) {
            deact = isSuppressed(slot.deactTrimmed, deactReadable);
            if (!deact && i < groupDeact_.size() && !groupDeact_[i].empty()) {
                bool groupReadable = true;
                if (isSuppressed(groupDeact_[i], groupReadable)) deact = true;
                deactReadable = deactReadable && groupReadable;
            }
        }
        st.deactivated = deact;
        st.deactivationReadable = deactReadable;

        double value = 0.0;
        bool readable = false;
        const std::string& exprStr = slot.varTrimmed;
        if (!exprStr.empty()) {
            if (read && read(exprStr, &value)) {
                readable = true;
            } else if (slot.varIsExpr && (read || readText)) {
                // 支持完整 IEC 表达式作为报警观测条件（对侧 ExpressionObservation）
                const auto lookup = [&](const std::string& nm, expreval::Value& out) -> bool {
                    if (readText) {
                        std::string s;
                        if (readText(nm, &s)) {
                            out = expreval::Value::Str(std::move(s));
                            return true;
                        }
                    }
                    if (read) {
                        double d = 0.0;
                        if (read(nm, &d)) {
                            out = expreval::Value::Real(d);
                            return true;
                        }
                    }
                    return false;
                };
                expreval::Value ev;
                std::string why;
                if (expreval::Eval(exprStr, lookup, {}, ev, why)) {
                    if (ev.kind == expreval::Kind::Bool) {
                        value = ev.i != 0 ? 1.0 : 0.0;
                        readable = true;
                    } else if (ev.kind == expreval::Kind::Int) {
                        value = static_cast<double>(ev.i);
                        readable = true;
                    } else if (ev.kind == expreval::Kind::Real) {
                        value = ev.d;
                        readable = true;
                    }
                }
            }
        }
        if (def.kind == AlarmKind::Event && exprStr.empty()) {
            // 纯显式事件报警（RaiseEvent 驱动、无轮询变量）：不因 var 为空判坏质量
            readable = true;
            value = 0.0;
        }
        st.readable = readable;
        if (readable && !(def.kind == AlarmKind::Event && exprStr.empty())) st.value = value;

        bool cond = false;
        if (def.enabled && readable) {
            switch (def.kind) {
                case AlarmKind::Digital:
                    cond = value != 0.0;
                    break;
                case AlarmKind::Above: {
                    const double holdLimit = def.limit - def.deadband;
                    cond = st.active
                               ? (slot.loStrict ? (value > holdLimit) : (value >= holdLimit))
                               : (slot.loStrict ? (value > def.limit) : (value >= def.limit));
                    break;
                }
                case AlarmKind::Below: {
                    const double holdLimit = def.limit + def.deadband;
                    cond = st.active
                               ? (slot.loStrict ? (value < holdLimit) : (value <= holdLimit))
                               : (slot.loStrict ? (value < def.limit) : (value <= def.limit));
                    break;
                }
                case AlarmKind::Change:
                    // First readable scan establishes baseline without spuriously firing.
                    cond = slot.hasPrev && (value != slot.prevValue);
                    break;
                case AlarmKind::InArea: {
                    const double holdLo = def.limit - def.deadband;
                    const double holdHi = def.limitHigh + def.deadband;
                    cond = st.active
                               ? ((slot.loStrict ? (value > holdLo) : (value >= holdLo)) &&
                                  (slot.hiStrict ? (value < holdHi) : (value <= holdHi)))
                               : ((slot.loStrict ? (value > def.limit) : (value >= def.limit)) &&
                                  (slot.hiStrict ? (value < def.limitHigh) : (value <= def.limitHigh)));
                    break;
                }
                case AlarmKind::OutOfArea: {
                    const double holdLo = def.limit + def.deadband;
                    const double holdHi = def.limitHigh - def.deadband;
                    cond = st.active
                               ? ((slot.loIncl ? (value <= holdLo) : (value < holdLo)) ||
                                  (slot.hiIncl ? (value >= holdHi) : (value > holdHi)))
                               : ((slot.loIncl ? (value <= def.limit) : (value < def.limit)) ||
                                  (slot.hiIncl ? (value >= def.limitHigh) : (value > def.limitHigh)));
                    break;
                }
                case AlarmKind::Event:
                    // Rising edge (0 -> non-zero); next scan with constant non-zero clears cond.
                    cond = slot.hasPrev ? (slot.prevValue == 0.0 && value != 0.0)
                                        : (value != 0.0);
                    break;
            }
            slot.prevValue = value;
            slot.hasPrev = true;
        }

        if (!slot.open) {
            st.pending = false;
            if (deact) {
                // 抑制期间不累计待定延时：解除后必须重新连续满足 delayMs 才激活。
                // 对侧把 Deactivation 查在 Activate 事件处理处，抑制拍不会留下
                // "待定已攒够"的半截状态。
                slot.pendingSince = -1;
                if (!cond) slot.rearmBlocked = false;
            } else if (!cond) {
                slot.pendingSince = -1;
                slot.rearmBlocked = false;   // 原因消失一次 = 允许重新触发
            } else if (slot.rearmBlocked) {
                // 上一次收口时原因还在（只有确认能收口的那几档）：等条件消失一次才算
                // 新报警，否则一次确认之后下一拍就又是一条新的。
            } else {
                if (slot.pendingSince < 0) slot.pendingSince = uptimeMs;
                if (uptimeMs - slot.pendingSince >= def.delayMs) {
                    slot.open = true;
                    slot.consumed = 0;
                    slot.pendingSince = -1;
                    ++st.raises;
                    st.activeSinceMs = uptimeMs;
                    st.clearedSinceMs = 0;
                    st.ackedSinceMs = 0;
                    st.ackUser.clear();
                    st.ackComment.clear();
                    // Sample latch variables at activation time (STRING via readText, numeric via read).
                    st.latchValues.clear();
            st.latchTexts.clear();
                    if ((read || readText) && !def.latchVars.empty()) {
                        for (const auto& lv : def.latchVars) {
                            std::string txt;
                            if (readText && readText(lv, &txt)) {
                                st.latchTexts.emplace_back(lv, std::move(txt));
                            } else if (read) {
                                double v = 0.0;
                                if (read(lv, &v)) st.latchValues.emplace_back(lv, v);
                            }
                        }
                    }
                    bool openClosed = false;
                    Advance(seq, slot.consumed, cond, openClosed, st.unacked, st.active);
                    slot.activeShown = st.active;
                    slot.holdsLast = cond;
                    PushEvent(uptimeMs, clock, def, cls, groupOf_[i], "raised", value,
                              st.latchValues, st.latchTexts, notifier, suppressor);
                } else {
                    st.pending = true;   // 条件成立、延时未到：对侧的 AlarmState.Pending
                }
            }
        } else {
            const bool wasActive = slot.activeShown;
            // CODESYS MinPendingTime: keep alarm active for at least minPendingTimeMs.
            const bool holdMinPending =
                wasActive && def.minPendingTimeMs > 0 &&
                (uptimeMs - st.activeSinceMs) < def.minPendingTimeMs;
            const bool effCond = cond || holdMinPending || slot.explicitHeld;
            bool closed = false;
            Advance(seq, slot.consumed, effCond, closed, st.unacked, st.active);
            st.pending = false;
            const auto eventLatches = st.latchValues;
        const auto eventLatchTexts = st.latchTexts;
            if (closed) {
                slot.open = false;
                slot.explicitHeld = false;
                slot.rearmBlocked = cond;
                st.latchValues.clear();
            st.latchTexts.clear();
            }
            if (st.active) {
                st.clearedSinceMs = 0;
            } else if (wasActive) {
                st.clearedSinceMs = uptimeMs;
                PushEvent(uptimeMs, clock, def, cls, groupOf_[i], "cleared", value,
                          eventLatches, eventLatchTexts, notifier, suppressor);
            }
            slot.activeShown = st.active;
            slot.holdsLast = effCond;
        }
        st.cls = cls;
    }

    // 纹波抑制：库里的原话是"指向一个更高优先级报警 B 的可选引用，当 B 活动时本报警
    // 被自动确认（automatically acknowledged by such an alarm）"。所以它**不是**"让下级
    // 不触发"，而是"下级照旧活动，只是不用人去确认了"。放在整排判定之后统一做，
    // 这样谁先算不影响结果（上级可能排在下级后面）。
    for (std::size_t i = 0; i < states_.size() && i < parentIdx_.size(); ++i) {
        const int p = parentIdx_[i];
        if (p < 0 || static_cast<std::size_t>(p) >= states_.size()) {
            states_[i].shadowed = false;
            continue;
        }
        states_[i].shadowed = states_[static_cast<std::size_t>(p)].active;
        if (!states_[i].shadowed || !states_[i].unacked) continue;
        Slot& slot = slots_[static_cast<std::size_t>(i)];
        const auto& seq = RequiredEvents(cls_[i].ack);
        bool consumed = false;
        for (std::size_t k = 0; k < seq.size(); ++k) {
            if ((slot.consumed & (1u << k)) != 0 || seq[k] != Event::Ack) continue;
            slot.consumed |= (1u << k);
            consumed = true;
            break;
        }
        AlarmRuntime& st = states_[i];
        if (consumed) {
            const auto eventLatches = st.latchValues;
        const auto eventLatchTexts = st.latchTexts;
            bool closed = false;
            Advance(seq, slot.consumed, slot.holdsLast, closed, st.unacked, st.active);
            if (closed) {
                slot.open = false;
                slot.rearmBlocked = slot.holdsLast;
                st.latchValues.clear();
            st.latchTexts.clear();
            }
            PushEvent(uptimeMs, clock, defs_[i], cls_[i], groupOf_[i], "autoack", st.value,
                      eventLatches, eventLatchTexts, notifier, suppressor);
        } else {
            st.unacked = false;
        }
    }
}

int AlarmEngine::Acknowledge(const std::vector<std::string>& names, bool all,
                             long long uptimeMs, const Clock& clock,
                             std::vector<std::string>* unknown,
                             const AckFilter& allowAck,
                             std::vector<std::string>* denied,
                             const Notifier& notifier,
                             const Suppressor& suppressor,
                             const std::string& ackUser,
                             const std::string& ackComment)
{
    std::lock_guard<std::mutex> lk(mtx_);
    int acked = 0;
    const auto ackOne = [&](std::size_t i, bool bulk) {
        if (i >= slots_.size() || i >= states_.size() || i >= defs_.size() ||
            i >= cls_.size())
            return;
        // CODESYS AcknowledgeSeparately: skipped by "Ack All"; must be acknowledged by name.
        if (bulk && cls_[i].acknowledgeSeparately) return;
        Slot& slot = slots_[i];
        AlarmRuntime& st = states_[i];
        const auto& seq = RequiredEvents(cls_[i].ack);
        if (!slot.open) return;
        bool closed = false, unacked = false, active = false;
        Advance(seq, slot.consumed, slot.holdsLast, closed, unacked, active);
        if (!unacked) return;   // rep 档根本没有确认这一步 / 已经确认完了
        // **严格按顺序**：只有"下一个待走事件就是确认"才接受这次确认。依据是各档状态图
        // 的转换集合（[AO]StateGraph*.cs）：ack_rep / ack_rep_ack 里有 ACK（活动期确认），
        // rep_ack 里只有 Confirm（报警退出活动之后再确认），所以活动期点 rep_ack 的确认
        // 不该被吃掉 —— 早先版本在这里允许乱序确认，等于替对侧发明了它没有的那条转换。
        std::size_t head = 0;
        while (head < seq.size() && (slot.consumed & (1u << head)) != 0) ++head;
        if (head >= seq.size() || seq[head] != Event::Ack) return;
        if (allowAck && !allowAck(cls_[i])) {
            if (denied != nullptr) denied->push_back(defs_[i].name);
            return;
        }
        slot.consumed |= (1u << head);
        if (slot.explicitHeld) {
            // 显式事件报警在确认后释放保持态，使其按状态序列收口或进入 cleared
            slot.explicitHeld = false;
            slot.holdsLast = false;
        }
        ++acked;
        st.ackedSinceMs = uptimeMs;
        st.ackUser = ackUser;
        st.ackComment = ackComment;
        const auto eventLatches = st.latchValues;
        const auto eventLatchTexts = st.latchTexts;
        const bool isConfirm = (head > 0 || cls_[i].ack == AlarmAckMethod::RepAck);
        PushEvent(uptimeMs, clock, defs_[i], cls_[i], groupOf_[i], "ack", st.value,
                  eventLatches, eventLatchTexts, notifier, suppressor, ackUser, ackComment,
                  isConfirm);
        const bool wasActive = slot.activeShown;
        Advance(seq, slot.consumed, slot.holdsLast, closed, st.unacked, st.active);
        if (closed) {
            slot.open = false;
            slot.rearmBlocked = slot.holdsLast;
            st.latchValues.clear();
            st.latchTexts.clear();
        }
        if (wasActive && !st.active) {
            st.clearedSinceMs = uptimeMs;
            PushEvent(uptimeMs, clock, defs_[i], cls_[i], groupOf_[i], "cleared", st.value,
                      eventLatches, eventLatchTexts, notifier, suppressor);
        }
        slot.activeShown = st.active;
    };

    if (all) {
        for (std::size_t i = 0; i < defs_.size(); ++i) ackOne(i, true);
        return acked;
    }
    for (const std::string& raw : names) {
        int found = -1;
        for (std::size_t i = 0; i < defs_.size(); ++i) {
            if (SameName(defs_[i].name, raw)) { found = int(i); break; }
        }
        if (found < 0) {
            if (unknown != nullptr) unknown->push_back(raw);
            continue;
        }
        ackOne(std::size_t(found), false);
    }
    return acked;
}

bool AlarmEngine::RaiseEvent(const std::string& alarmName, long long uptimeMs,
                             const Clock& clock, const Suppressor& suppressor,
                             const Notifier& notifier, const Reader& read,
                             const TextReader& readText)
{
    std::lock_guard<std::mutex> lk(mtx_);
    for (std::size_t i = 0; i < defs_.size(); ++i) {
        if (!SameName(defs_[i].name, alarmName)) continue;
        const AlarmDef& def = defs_[i];
        if (!def.enabled || def.kind != AlarmKind::Event) return false;
        AlarmRuntime& st = states_[i];
        Slot& slot = slots_[i];
        const AlarmClassState& cls = cls_[i];
        // Honor deactivation expressions (row and group)
        if (!TrimName(def.deactivation).empty() && suppressor) {
            bool sup = false;
            if (suppressor(def.deactivation, sup) && sup) {
                st.deactivated = true;
                return false;
            }
        }
        if (i < groupDeact_.size() && !TrimName(groupDeact_[i]).empty() && suppressor) {
            bool sup = false;
            if (suppressor(groupDeact_[i], sup) && sup) {
                st.deactivated = true;
                return false;
            }
        }
        st.deactivated = false;
        st.readable = true;
        st.value = 1.0;
        slot.open = true;
        slot.consumed = 0;
        slot.pendingSince = -1;
        slot.rearmBlocked = false;
        ++st.raises;
        st.activeSinceMs = uptimeMs;
        st.clearedSinceMs = 0;
        st.ackedSinceMs = 0;
        st.ackUser.clear();
        st.ackComment.clear();
        st.latchValues.clear();
        st.latchTexts.clear();
        if ((read || readText) && !def.latchVars.empty()) {
            for (const auto& lv : def.latchVars) {
                std::string txt;
                if (readText && readText(lv, &txt)) {
                    st.latchTexts.emplace_back(lv, std::move(txt));
                } else if (read) {
                    double v = 0.0;
                    if (read(lv, &v)) st.latchValues.emplace_back(lv, v);
                }
            }
        }
        const auto& seq = RequiredEvents(cls.ack);
        const bool holdUntilAck = !seq.empty() && seq[0] == Event::Ack;
        slot.explicitHeld = holdUntilAck;
        bool openClosed = false;
        Advance(seq, slot.consumed, true, openClosed, st.unacked, st.active);
        slot.activeShown = st.active;
        slot.holdsLast = holdUntilAck;
        st.cls = cls;
        PushEvent(uptimeMs, clock, def, cls, groupOf_[i], "raised", 1.0,
                  st.latchValues, st.latchTexts, notifier, suppressor);
        return true;
    }
    return false;
}

std::vector<AlarmEvent> AlarmEngine::TakePendingEvents()
{
    std::lock_guard<std::mutex> lk(mtx_);
    std::vector<AlarmEvent> out(pending_.begin(), pending_.end());
    pending_.clear();
    return out;
}

void AlarmEngine::RestoreHistory(std::vector<AlarmEvent> events)
{
    std::lock_guard<std::mutex> lk(mtx_);
    // 文件里的顺序通常就是 seq 顺序；按 seq 排一次是防"合并过文件/手工编辑"，
    // 稳定排序保证同 seq 时保持原有先后。
    std::stable_sort(events.begin(), events.end(),
                     [](const AlarmEvent& a, const AlarmEvent& b) { return a.seq < b.seq; });
    // 每个存储对象各自保留最近 cap 条（文件可能被手工合并过，不能只信条数），
    // 再套一层内存硬顶。倒着扫、每档数够就停 —— 与运行期 Push 的丢法方向一致。
    std::map<std::string, std::size_t> keptPerStorage;
    std::vector<AlarmEvent> kept;
    kept.reserve(events.size());
    for (auto it = events.rbegin(); it != events.rend(); ++it) {
        const std::size_t cap = CapOfLocked(it->storage);
        std::size_t& n = keptPerStorage[it->storage];
        if (n >= cap) continue;
        ++n;
        kept.push_back(std::move(*it));
    }
    std::reverse(kept.begin(), kept.end());
    if (kept.size() > kAlarmStorageHardCap)
        kept.erase(kept.begin(), kept.end() - static_cast<std::ptrdiff_t>(kAlarmStorageHardCap));
    events_.assign(std::make_move_iterator(kept.begin()),
                   std::make_move_iterator(kept.end()));
    eventCountByStorage_.clear();
    storageFull_.clear();
    for (const auto& ev : events_) ++eventCountByStorage_[ev.storage];
    for (const auto& [stName, cnt] : eventCountByStorage_) {
        if (cnt >= CapOfLocked(stName)) storageFull_[stName] = true;
    }
    pending_.clear();   // 从文件读回来的记录不该被当成"新事件"再写一遍
    std::uint64_t maxSeq = 0;
    for (const auto& e : events_) maxSeq = std::max(maxSeq, e.seq);
    nextEventSeq_ = maxSeq + 1;
}

void AlarmEngine::ClearHistory()
{
    std::lock_guard<std::mutex> lk(mtx_);
    events_.clear();
    eventCountByStorage_.clear();
    storageFull_.clear();
    pending_.clear();
    nextEventSeq_ = 1;
}

AlarmSnapshot AlarmEngine::Snapshot(std::size_t maxEvents,
                                    const std::string& language) const
{
    std::lock_guard<std::mutex> lk(mtx_);
    AlarmSnapshot s;
    s.defs = defs_;
    s.states = states_;
    s.configured = int(defs_.size());
    // 文本列表取词：配置里有列表才翻；没有列表的报警保持 AlarmDef::message（老工程
    // 的字节与显示都不变）。事件也走同一条路，所以历史能跟着当前语言翻。
    // defMessages / e.messages 是"主消息 + 附加消息"的完整一列，界面要显示多消息时用；
    // message 仍是主消息（老上位机只认这个字段）。
    s.defMessages.assign(s.defs.size(), std::vector<std::string>());
    for (std::size_t i = 0; i < s.defs.size(); ++i) {
        const std::string group = i < groupOf_.size() ? groupOf_[i] : std::string();
        const auto it = textListsByGroup_.find(LowerAscii(TrimName(group)));
        if (it == textListsByGroup_.end()) {
            s.defMessages[i] = {s.defs[i].message.empty() ? s.defs[i].name
                                                          : s.defs[i].message};
            continue;
        }
        s.defs[i].message =
            LocalizedAlarmText(it->second, s.defs[i].name, s.defs[i].message, language);
        s.defMessages[i] = LocalizedAlarmMessages(it->second, s.defs[i].name,
                                                  s.defs[i].message, language);
    }
    for (const auto& st : states_) {
        if (st.active) ++s.active;
        if (st.unacked) ++s.unacked;
    }
    const std::size_t take =
        maxEvents == 0 ? events_.size() : std::min<std::size_t>(maxEvents, events_.size());
    s.events.assign(events_.end() - static_cast<std::ptrdiff_t>(take), events_.end());
    for (auto& e : s.events) {
        if (e.messageId.empty()) {
            e.messages = {e.message};
            continue;
        }
        const auto it = textListsByGroup_.find(LowerAscii(TrimName(e.group)));
        if (it == textListsByGroup_.end()) {
            e.messages = {e.message};
            continue;
        }
        e.message = LocalizedAlarmText(it->second, e.messageId, e.message, language);
        e.messages = LocalizedAlarmMessages(it->second, e.messageId, e.message, language);
    }
    return s;
}

}  // namespace rt
}  // namespace ladderapp
