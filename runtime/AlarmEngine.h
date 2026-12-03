#pragma once
// runtime module: alarm evaluation engine (plain C++17, no Qt).
//
// Position: AlarmConfig in the project file is the **definition** ("what to watch, what
// counts as an alarm"); this class is its runtime **state machine** - who is active now,
// who has not been acknowledged yet, when it fired. Neither the state nor the history
// goes into the project file (same rule as the Trace sample points: that is field data,
// not a document).
//
// Evaluation rules:
//   - digital : variable is non-zero = condition holds;
//   - above   : while normal, value >= limit holds; while active, it only resets once
//               value < limit - deadband (the deadband keeps threshold chatter from
//               flooding the event list);
//   - below   : while normal, value <= limit holds; while active, it only resets once
//               value > limit + deadband.
//   - delayMs : the condition must hold continuously for that long before the alarm is
//               really raised; any break in between resets the timer. 0 = raise on the
//               same scan (the setting most checks use). While the timer runs the alarm is
//               reported as pending (the opposite model has an AlarmState.Pending for it).
//
// Acknowledgement is **per class**, and the class says which events an alarm still has to
// see before it is settled (AlarmManager's own wording of the five methods):
//   rep        = [cause gone]                      - 不需要人，也不用确认
//   ack        = [acknowledged]                    - 只能由人确认收口
//   rep_ack    = [cause gone, acknowledged]        - 原因消失后仍挂在"待确认"
//   ack_rep    = [acknowledged, cause gone]        - 确认后回到"已确认仍活动"，等原因消失
//   ack_rep_ack= [acknowledged, cause gone, acknowledged]
// An alarm whose cause disappears before its sequence is finished keeps occupying the
// list (active or waiting-for-confirmation) - silently dropping it would lose the very
// event the operator has to confirm. Acknowledgement is taken **strictly in order**: only
// "the next outstanding event is an acknowledgement" accepts one, which is what the
// opposite side's per-method transition sets say ([AO]StateGraph*.cs: ack_rep /
// ack_rep_ack have the ACK transition = 活动期确认, rep_ack has only Confirm = 退出活动
// 之后再确认, rep has no acknowledgement at all). When a sequence is settled while the
// cause is still true, the alarm re-arms only after the cause has been gone once,
// otherwise one confirmation would be followed by an immediate re-raise on the next scan.
//
// An unreadable variable (misspelled / undeclared) counts as "condition does not hold"
// and records readable=false in the state: silently treating it as 0 would make "below"
// alarms fire forever on a typo, which is harder to diagnose than not alarming at all.
//
// Deactivation (row `AlarmDef::deactivation` / group `AlarmGroupDef::deactivation`):
// the expression is an **activation gate**, not a state reset. While it is TRUE a new
// alarm does not open (and a pending delay is cancelled — after it drops the cause must
// hold for delayMs again). An alarm that was already active still runs its own
// cause/acknowledge sequence: suppression is neither "clear" nor "acknowledge". This is
// the position of the opposite side's generated code, which asks IsDeactivated only in
// the Activate branch ([AO]AlarmGroupSTCodeGenerator.cs:527, DeactivatorGenerator.cs:42-47).
// An expression that cannot be evaluated is treated as "not suppressed" and reported by
// the host (RuntimeEngine) once per expression — a silently suppressed alarm is the worst
// possible failure mode here.
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {
namespace rt {

// Effective class properties (project-side definition is AlarmClassDef; this is the copy
// the state machine works with). See ProjectDoc.hpp for where the five acknowledge
// methods and the built-in three classes come from.
struct AlarmClassState {
    std::string name;
    int priority = 100;             // 0..255, smaller = more urgent
    bool archiving = false;         // events of this class go to the alarm history
    AlarmAckMethod ack = AlarmAckMethod::Ack;
    bool acknowledgeSeparately = false;
    std::string minAckGroup;
    std::vector<AlarmDisplayOption> displayOptions;
    std::vector<AlarmNotificationAction> notificationActions;
};

// Current state of one alarm (each item of alarms[] in GetAlarms)
struct AlarmRuntime {
    bool active = false;          // condition holds and the delay has elapsed
    bool unacked = false;         // raised and not acknowledged yet (kept after clear)
    bool pending = false;         // condition holds but the delay has not elapsed yet
    bool shadowed = false;        // 被"活动中的上级报警"自动确认掉了（纹波抑制）
    bool deactivated = false;     // 当前拍行/组抑制表达式为真（只门控激活，不代消因）
    bool deactivationReadable = true;  // 表达式求不出来 = false（诊断用；按不抑制处理）
    bool readable = false;        // could the variable be read on the last evaluation
    double value = 0.0;           // last value read (meaningless when readable=false)
    long long activeSinceMs = 0;  // when this activation started (uptime ms)
    long long clearedSinceMs = 0; // when it last cleared (valid while active=false)
    long long ackedSinceMs = 0;   // when it was last acknowledged (uptime ms)
    std::string ackUser;          // user who last acknowledged
    std::string ackComment;       // optional acknowledgement comment
    unsigned raises = 0;          // how many times it raised since load
    // Resolved class of this alarm (the class table is configuration; the engine keeps
    // the effective copy so the caller does not have to look the name up again).
    // An alarm whose class cannot be resolved keeps the conservative pair
    // "needs acknowledgement / not archived": a stray alarm must not be auto-acknowledged
    // and must not silently occupy the archive.
    AlarmClassState cls;
    std::string group;              // 归属组（容器给出的那个名字；未分组 = 空串）
    // Snapshot of latchVars captured at activation (cleared when alarm settles).
    std::vector<std::pair<std::string, double>> latchValues;
    std::vector<std::pair<std::string, std::string>> latchTexts;
};

// One alarm history event (each item of events[] in GetAlarms)
struct AlarmEvent {
    std::uint64_t seq = 0;        // monotonically increasing (locator for paging/ack)
    long long uptimeMs = 0;       // relative to runtime start
    std::string wallClock;        // local wall clock ("YYYY-MM-DD HH:MM:SS.mmm")
    std::string name;
    std::string message;          // 缺省语言文本（历史文件里仍可读）
    // 文本列表取词用：messageId 是主消息 ID（我方 = 报警名），group 定位组的文本列表。
    // 老历史记录没有这两个字段（空），Snapshot 直接用 message。
    std::string messageId;
    std::string group;
    std::string className;        // 类是名字，不是枚举（归档时把生效的类一起钉进记录：
                                  // 类后来被改名/删掉，历史里那条仍是当时的等级）
    int priority = 100;           // 记录时的优先级（同上，钉死在事件里）
    std::string event;            // "raised" / "cleared" / "ack"
    double value = 0.0;
    // Runtime-only views (never written to the history file): the storage object the
    // record belongs to ("" = project default) and every message text of the alarm in the
    // language that was asked for (main first, then the additional messages).
    std::string storage;
    std::vector<std::string> messages;
    std::vector<std::pair<std::string, double>> latchValues;
    std::vector<std::pair<std::string, std::string>> latchTexts;
    std::string ackUser;
    std::string ackComment;
};

struct AlarmSnapshot {
    int configured = 0;
    int active = 0;
    int unacked = 0;
    std::vector<AlarmDef> defs;             // same order as states (copied: used cross-thread)
    std::vector<std::vector<std::string>> defMessages;  // parallel to defs (main + additional)
    std::vector<AlarmRuntime> states;
    std::vector<AlarmEvent> events;         // oldest -> newest (at most maxEvents)
};

class AlarmEngine {
public:
    // 默认/兜底上限：工程没配报警存储时就是这个数（老行为）。生效上限见 Capacity()，
    // 由 Configure 按 AlarmStorageConfig 换算（对侧 FileLimit 三档，见 ProjectDoc.hpp）。
    static constexpr std::size_t kMaxEvents = 500;

    // Swap in a configuration: drops all runtime state and history (new project / re-download).
    void Configure(const AlarmConfig& cfg);
    void ClearStates();

    // 当前保留条数上限（查询/落盘共用一个数：不能"文件里有、界面上没有"）
    std::size_t Capacity() const;
    // Storage objects the project actually uses ("" = the project default), first-use
    // order; the history layer keeps one file per name, so it must not invent a file for
    // an object that no group references.
    std::vector<std::string> StorageNames() const;
    std::size_t StorageCapacity(const std::string& name) const;
    AlarmStorageConfig StorageConfigOf(const std::string& name) const;

    // Evaluate one scan. read returns false = the variable does not exist (that alarm is
    // treated as "condition does not hold"). clock is called only when an event is really
    // produced (taking the wall clock every scan would be wasted work).
    using Reader = std::function<bool(const std::string&, double*)>;
    using TextReader = std::function<bool(const std::string&, std::string*)>;
    using Clock = std::function<std::string()>;
    // 抑制表达式求值器（Deactivation）。suppressed 只在返回 true 时有效；返回 false
    // = 表达式/变量求不出来，调用方按"不抑制"处理并自己记诊断。引擎不认识表达式语法，
    // 只认"这一拍要不要挡住激活"，于是监视表与报警共用 common/ExprEval 那一份实现。
    using Suppressor = std::function<bool(const std::string&, bool& suppressed)>;
    // Optional callback invoked when a class-level notification action fires on a
    // matching state transition (and is not deactivated).
    using Notifier = std::function<void(const AlarmNotificationAction&, const AlarmDef&,
                                        const char* transition)>;
    void Evaluate(long long uptimeMs, const Reader& read, const Clock& clock,
                  const Suppressor& suppressor = Suppressor(),
                  const Notifier& notifier = Notifier(),
                  const TextReader& readText = TextReader());

    // CODESYS EventObservation.RaiseEvent: explicitly raise an Event-kind alarm by name
    // (independent of polling a variable). Honors enabled & deactivation suppression,
    // samples latch variables, and fires class notification actions.
    bool RaiseEvent(const std::string& alarmName, long long uptimeMs, const Clock& clock,
                    const Suppressor& suppressor = Suppressor(),
                    const Notifier& notifier = Notifier(),
                    const Reader& read = Reader(),
                    const TextReader& readText = TextReader());

    // Acknowledge: names empty and all=true acknowledges every unacknowledged alarm
    // (skipping classes with acknowledgeSeparately=true when all=true).
    // Optional allowAck filters by class permission; disallowed alarms are appended to
    // denied (if non-null) rather than silently acknowledged.
    using AckFilter = std::function<bool(const AlarmClassState&)>;
    int Acknowledge(const std::vector<std::string>& names, bool all, long long uptimeMs,
                    const Clock& clock, std::vector<std::string>* unknown,
                    const AckFilter& allowAck = AckFilter(),
                    std::vector<std::string>* denied = nullptr,
                    const Notifier& notifier = Notifier(),
                    const Suppressor& suppressor = Suppressor(),
                    const std::string& ackUser = std::string(),
                    const std::string& ackComment = std::string());

    // language 空 = 用各文本列表的缺省列；否则按语言代码取词（找不到回落缺省列）。
    // 事件也一并按 messageId + group 重新取词，所以切换语言能翻历史。
    AlarmSnapshot Snapshot(std::size_t maxEvents,
                           const std::string& language = std::string()) const;

    // ---- 落盘接缝 ----
    // PushEvent 同时写入 events_（查询用）和 pending_（落盘用）：历史要能跨重启，
    // 但扫描线程不该在求值过程中碰文件。调用方（RuntimeEngine）在锁外取走并追加，
    // 取走即清空 —— 同一批事件不会被写两遍。
    std::vector<AlarmEvent> TakePendingEvents();
    // 启动时恢复历史（不改变 active/unacked：历史是"发生过什么"，不是"现在是什么"）。
    // 传入记录按 seq 排序，超过 kMaxEvents 只留最新的一批；新事件的 seq 接着往下走，
    // 否则重启后新旧记录会在按 seq 分页时交错。
    void RestoreHistory(std::vector<AlarmEvent> events);
    // 清空内存历史与待落盘队列（完整下载：旧工程的报警名对新程序没有意义）。
    void ClearHistory();

private:
    // One scan's outcome for one alarm: the two events the sequence model consumes.
    enum class Event { Deactivate, Ack };

    // 每档确认方式要求的**事件次序**（AlarmManager 库自己写的释义：
    // Rep=[原因消失]，Ack=[确认]，RepAck=[原因消失, 确认]，AckRep=[确认, 原因消失]，
    // AckRepAck=[确认, 原因消失, 确认]）。走完序列，报警才算收口。
    static const std::vector<Event>& RequiredEvents(AlarmAckMethod m);
    // 推进事件序列：还在等的"消因"步骤只要此刻条件已不成立就一并吃掉；剩下没走完的
    // 步骤里还有"确认"= 未确认。closed = 序列走完（会话收口）。
    // active 的锁存性质不写死在某一档上，而是看序列里**有没有**"消因"这一步。
    static void Advance(const std::vector<Event>& seq, std::uint32_t& consumed, bool holds,
                        bool& closed, bool& unacked, bool& active);

    void PushEvent(long long uptimeMs, const Clock& clock, const AlarmDef& def,
                   const AlarmClassState& cls, const std::string& group,
                   const char* event, double value,
                   const std::vector<std::pair<std::string, double>>& latchValues,
                   const std::vector<std::pair<std::string, std::string>>& latchTexts = {},
                   const Notifier& notifier = Notifier(),
                   const Suppressor& suppressor = Suppressor(),
                   const std::string& ackUser = std::string(),
                   const std::string& ackComment = std::string(),
                   bool isConfirm = false);
    // Lock-free cap lookup for callers that already hold mtx_ (PushEvent/RestoreHistory).
    std::size_t CapOfLocked(const std::string& storage) const;

    // 一条报警的会话状态（序列走到哪、延时计时、确认后条件仍成立时的再触发闸门）。
    struct Slot {
        long long pendingSince = -1;  // -1 = 条件当前不成立（延时计时未开始）
        std::uint32_t consumed = 0;   // 必需事件序列的已走完位图（bit i = seq[i]）
        bool open = false;            // 有一条未收口的报警
        bool holdsLast = false;       // 上一次求值时条件是否成立
        bool activeShown = false;     // 上一次对外是否显示为"活动"（决定 cleared 边沿）
        bool rearmBlocked = false;    // 确认时条件仍成立：等原因消失一次才允许再触发
        bool explicitHeld = false;    // RaiseEvent 显式触发且需先确认：在确认前保持激活
        bool hasPrev = false;         // previous readable sample exists (Change / Event)
        double prevValue = 0.0;       // previous readable sample value
        // Configure 期预解析缓存（避免每 1ms 扫描周期在锁内重复 TrimName / 字符串比较 / 误入表达式解析）
        std::string varTrimmed;
        std::string deactTrimmed;
        bool varIsExpr = false;       // 含运算符/空格/括号等，需要走 expreval::Eval 回退
        bool loStrict = false;        // Above: ">", Below: "<", InArea: ">"
        bool hiStrict = false;        // InArea: "<"
        bool loIncl = false;          // OutOfArea: "<="
        bool hiIncl = false;          // OutOfArea: ">="
    };

    mutable std::mutex mtx_;
    std::vector<AlarmDef> defs_;
    std::vector<AlarmRuntime> states_;
    std::vector<AlarmClassState> cls_;
    // 每条报警的上级报警下标（-1 = 没有）。对侧是 SetHigherPrioAlarm(那条报警的对象)，
    // 语义"上级活动时自动确认本报警"，所以引擎每拍走完判定后再走一遍这一层。
    std::vector<int> parentIdx_;
    // 每条报警的归属组（与 defs_ 同序；未分组 = 空串），只用于对外回话
    std::vector<std::string> groupOf_;
    // 每条报警的组级抑制表达式（与 defs_ 同序；未分组/组没填 = 空串）。行自己的
    // 表达式在 defs_[i].deactivation 里 —— 两者任一为 TRUE 即挡住这一拍的激活。
    std::vector<std::string> groupDeact_;
    // 组名（小写）-> 文本列表。Snapshot 取词用；Configure 时拷贝，配置换掉即整体替换。
    // 组引用的共享列表在 Configure 时按引用解析后拷进来（运行期不再回看工程）。
    std::map<std::string, AlarmTextList> textListsByGroup_;
    // 组名（小写）-> 存储对象名（空 = 项目缺省存储）。事件的 storage 标记与保留上限
    // 都按它走；历史文件也按存储对象分开。
    std::map<std::string, std::string> storageByGroup_;
    // 存储对象名 -> 生效条数上限（含 "" = 缺省档）与配置（落盘预算要用）
    std::map<std::string, std::size_t> storageCaps_;
    std::map<std::string, AlarmStorageConfig> storageCfgs_;
    std::vector<Slot> slots_;
    bool anyDeact_ = false;                   // 是否存在任意行级或组级抑制表达式（快速跳过 suppressCache）
    std::deque<AlarmEvent> events_;
    std::map<std::string, std::size_t> eventCountByStorage_;  // O(1) 每存储对象条数统计
    std::map<std::string, bool> storageFull_;                 // stopWhenFull 已满锁存（不受全局硬顶驱逐影响）
    std::deque<AlarmEvent> pending_;        // 尚未落盘的记录（TakePendingEvents 取走）
    std::size_t capacity_ = kMaxEvents;     // 生效保留上限（Configure 按报警存储算）
    std::uint64_t nextEventSeq_ = 1;
};

}  // namespace rt
}  // namespace ladderapp
