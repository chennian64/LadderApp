#include "AIChatRender.h"
#include <QGuiApplication>
#include <QScreen>
#include <QCoreApplication>
#include <QTimer>
#ifdef _WIN32
#include <windows.h>
#endif
#include <QClipboard>
#include <QMimeData>
#include <QFileDialog>
#include <QDir>
#include <QImage>
#include <QBuffer>
#include <QFile>
#include <QMimeDatabase>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>
#include <QProcess>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QDirIterator>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrentRun>
#include <QRunnable>
#include <QFontDatabase>
#include <QHash>
#include <QSet>
#include <QDateTime>
#include <QKeySequence>
#include <QPair>
#include <QPointer>

// ── GUI-thread cost probe for the Q_INVOKABLE endpoints ──
// Compiled in with MV_PERF_PROBE (see MarkdownRender.pro). Put MV_PROBE_INVOKE("<name>") as
// the first statement of an invokable; the guard reports the call on return, and only when
// it overran the threshold. This is what turns "guiStall drift≈cpu: the GUI thread was
// busy" into "getMessagesCompressed was busy", which is otherwise unanswerable from the
// front-end probe alone.
#ifdef MV_PERF_PROBE
#define MV_PROBE_INVOKE(name)                                                     \
    const qint64 _mvProbeT0 = QDateTime::currentMSecsSinceEpoch();                \
    struct _MvProbeGuard {                                                        \
        const AIChatRender* self; const char* n; qint64 t0;                       \
        ~_MvProbeGuard() {                                                        \
            self->recordInvokeCost(n, QDateTime::currentMSecsSinceEpoch() - t0);  \
        }                                                                         \
    };                                                                            \
    const _MvProbeGuard _mvProbeGuard{this, name, _mvProbeT0}

// Same guard, plus a queued follow-up that measures what the response costs AFTER the
// invokable returns (wrapResult + QJsonDocument::toJson + transport send). Only for the
// endpoints that are cheap themselves yet still show up next to a 200ms stall.
#define MV_PROBE_INVOKE_REPLY(name)                                               \
    const qint64 _mvProbeT0 = QDateTime::currentMSecsSinceEpoch();                \
    struct _MvProbeGuard {                                                        \
        const AIChatRender* self; const char* n; qint64 t0;                       \
        ~_MvProbeGuard() {                                                        \
            const qint64 t1 = QDateTime::currentMSecsSinceEpoch();                \
            self->recordInvokeCost(n, t1 - t0);                                   \
            auto* owner = const_cast<AIChatRender*>(self);                        \
            const char* nm = n;   /* 成员不能在 lambda 里隐式捕获 */             \
            QMetaObject::invokeMethod(owner, [owner, nm, t1]() {                  \
                owner->recordReplyCost(nm, QDateTime::currentMSecsSinceEpoch() - t1); \
            }, Qt::QueuedConnection);                                             \
        }                                                                         \
    };                                                                            \
    const _MvProbeGuard _mvProbeGuard{this, name, _mvProbeT0}
#else
#define MV_PROBE_INVOKE(name) do { } while (0)
#define MV_PROBE_INVOKE_REPLY(name) do { } while (0)
#endif


#ifdef _WIN32
namespace {
// 全局热键：一个动作一个 id，注册/注销/派发都按 id 走
constexpr int kScreenshotHotkeyId = 0xA1C5;
constexpr int kToggleWindowHotkeyId = 0xA1C6;

// action -> {hotkeyId, 已注册的组合键}。RegisterHotKey(nullptr) 把热键挂在线程消息
// 队列上，是进程级资源：重置 WebEngine / 重复 showDialog 会留下多个 AIChatRender
// 实例，共用这一份注册表才不会互相踩（后建实例重复推同值 = 无操作）。
QHash<QString, QPair<int, QString>> s_registeredHotkeys;
// 最新实例：WM_HOTKEY 只由它派发。旧实例的过滤器仍在消息链上，若也响应，一次按键
// 会被处理多遍（截屏两次 / 显示隐藏连做两次互相抵消）。
QPointer<AIChatRender> s_activeRender;

int hotkeyIdFor(const QString& action)
{
    // 动作名直接用配置键名：设置页读写、失败回传都用同一批键，免去一张映射表
    if (action == QLatin1String("hotkeyScreenshot"))   return kScreenshotHotkeyId;
    if (action == QLatin1String("hotkeyToggleWindow")) return kToggleWindowHotkeyId;
    return 0;
}

// "Ctrl+Alt+S" -> MOD_CONTROL|MOD_ALT + 'S'。键名走 QKeySequence（与设置页录制格式
// 一致），表外的键判非法。裸键（无修饰）只放行功能键与 PrintScreen，见下。
bool parseHotkey(const QString& sequence, UINT* mods, UINT* vk)
{
    // 前端按 Windows 习惯显示 Win，QKeySequence 的键名是 Meta
    const QString text = QString(sequence).replace(QLatin1String("Win+"), QLatin1String("Meta+"));
    const QKeySequence seq = QKeySequence::fromString(text, QKeySequence::PortableText);
    if (seq.isEmpty()) return false;
    const QKeyCombination comb = seq[0];
    const int key = comb.key();
    UINT m = 0;
    if (comb.keyboardModifiers() & Qt::ControlModifier) m |= MOD_CONTROL;
    if (comb.keyboardModifiers() & Qt::AltModifier)     m |= MOD_ALT;
    if (comb.keyboardModifiers() & Qt::ShiftModifier)   m |= MOD_SHIFT;
    if (comb.keyboardModifiers() & Qt::MetaModifier)    m |= MOD_WIN;
    UINT v = 0;
    if (key >= Qt::Key_A && key <= Qt::Key_Z)          v = UINT('A' + (key - Qt::Key_A));
    else if (key >= Qt::Key_0 && key <= Qt::Key_9)     v = UINT('0' + (key - Qt::Key_0));
    else if (key >= Qt::Key_F1 && key <= Qt::Key_F24)  v = UINT(VK_F1 + (key - Qt::Key_F1));
    else switch (key) {
        case Qt::Key_Space:    v = VK_SPACE;    break;
        case Qt::Key_Left:     v = VK_LEFT;     break;
        case Qt::Key_Right:    v = VK_RIGHT;    break;
        case Qt::Key_Up:       v = VK_UP;       break;
        case Qt::Key_Down:     v = VK_DOWN;     break;
        case Qt::Key_Home:     v = VK_HOME;     break;
        case Qt::Key_End:      v = VK_END;      break;
        case Qt::Key_PageUp:   v = VK_PRIOR;    break;
        case Qt::Key_PageDown: v = VK_NEXT;     break;
        case Qt::Key_Insert:   v = VK_INSERT;   break;
        case Qt::Key_Delete:   v = VK_DELETE;   break;
        case Qt::Key_Print:    v = VK_SNAPSHOT; break;
        default: return false;
    }
    // 全局热键按下时不论焦点在哪个程序都会触发：裸字母/数字等于把该字符从全系统抢走
    // （之后哪里都打不出这个键），所以裸键只放行不产生文本输入的功能键与 PrintScreen。
    // 与设置页录制规则一致，改这里要同步 HOTKEY_BARE_KEYS。
    if (!m && !(key >= Qt::Key_F1 && key <= Qt::Key_F24) && key != Qt::Key_Print)
        return false;
    *mods = m;
    *vk = v;
    return true;
}
}
#endif

AIChatRender::AIChatRender(QObject *parent) : QObject(parent)
{
#ifdef _WIN32
    // 热键的实际组合键由 MVAIChat 侧按 Configuration("textEditor") 推过来（本库不链接
    // MVUtil，读不到配置）；这里只接管"谁派发 WM_HOTKEY"。
    s_activeRender = this;
    qApp->installNativeEventFilter(this);
#endif
    _config = QJsonObject{
        {QStringLiteral("showToolCalls"), true},
        {QStringLiteral("defaultThinkExpanded"), false},
        {QStringLiteral("enableCodeInsert"), true},
        {QStringLiteral("enableRewind"), true},
        {QStringLiteral("enableActionBar"), true},
        {QStringLiteral("enableTiming"), true},
        {QStringLiteral("enableExportMarkdown"), true},
        {QStringLiteral("enableDeleteMessage"), true}
    };
#ifdef MV_PERF_PROBE  // ===== perf probe (input-lag investigation 2026-09), off by default =====
    // perf_probe.log: guiStall heartbeat drift + frontend probe flush (30s batch)
    // Batch to disk every 30s to avoid per-event cross-process + file IO
    // polluting the measurement itself.
    _perfFlushTimer = new QTimer(this);
    _perfFlushTimer->setInterval(30 * 1000);
    connect(_perfFlushTimer, &QTimer::timeout, this, [this]() { flushPerfLog(); });
    _perfFlushTimer->start();
    // GUI-thread heartbeat: the actual interval drift of a 50ms timer equals
    // how long the main thread's event loop was occupied. QtWebEngine frame
    // scheduling is driven by the GUI thread, so large drifts here map
    // directly to renderer-side frameGap / input lag. Also records
    // GetThreadTimes user+kernel delta: cpu≈drift → thread was really
    // computing; cpu≪drift → thread was waiting (lock/IO/cross-process).
    _guiHeartbeatTimer = new QTimer(this);
    _guiHeartbeatTimer->setInterval(50);
    connect(_guiHeartbeatTimer, &QTimer::timeout, this, [this]() {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        qint64 busyMs = 0;
#ifdef _WIN32
        FILETIME ftCreate{}, ftExit{}, ftKernel{}, ftUser{};
        if (GetThreadTimes(GetCurrentThread(), &ftCreate, &ftExit, &ftKernel, &ftUser)) {
            auto toMs = [](const FILETIME& ft) {
                ULARGE_INTEGER v; v.LowPart = ft.dwLowDateTime; v.HighPart = ft.dwHighDateTime;
                return static_cast<qint64>(v.QuadPart / 10000);
            };
            const qint64 total = toMs(ftKernel) + toMs(ftUser);
            busyMs = _lastHeartbeatBusyMs >= 0 ? total - _lastHeartbeatBusyMs : 0;
            _lastHeartbeatBusyMs = total;
        }
#endif
        if (_lastHeartbeatMs > 0) {
            const qint64 drift = now - _lastHeartbeatMs - 50;
            if (drift > 200)
                perfLog(QStringLiteral("guiStall drift=%1ms cpu=%2ms").arg(drift).arg(busyMs));
        }
        _lastHeartbeatMs = now;
    });
    _guiHeartbeatTimer->start();
#endif  // ===== MV_PERF_PROBE end =====
}

AIChatRender::~AIChatRender()
{
#ifdef MV_PERF_PROBE
    flushPerfLog();  // [perf probe]
#endif
#ifdef _WIN32
    qApp->removeNativeEventFilter(this);
    // 热键注册表归最新实例：旧实例析构时若顺手注销，会把新实例刚注册的键一起带走
    if (s_activeRender == this) {
        s_activeRender = nullptr;
        for (auto it = s_registeredHotkeys.cbegin(); it != s_registeredHotkeys.cend(); ++it)
            UnregisterHotKey(nullptr, it.value().first);
        s_registeredHotkeys.clear();
    }
#endif
}

// 全局热键（action → 组合键）。空串 = 禁用该动作；注册失败（被占用/非法组合）回
// hotkeyRegistrationFailed 让设置页提示，而不是静默失效。
void AIChatRender::applyHotkeys(const QJsonObject& hotkeys)
{
#ifdef _WIN32
    for (auto it = hotkeys.constBegin(); it != hotkeys.constEnd(); ++it) {
        const int id = hotkeyIdFor(it.key());
        if (!id) continue;
        const QString sequence = it.value().toString().trimmed();
        const QPair<int, QString> prev = s_registeredHotkeys.value(it.key());
        if (prev.first == id && prev.second == sequence) continue;  // 无变化，别白折腾注册表
        if (prev.first) UnregisterHotKey(nullptr, prev.first);
        s_registeredHotkeys.remove(it.key());
        if (sequence.isEmpty()) continue;
        UINT mods = 0, vk = 0;
        if (parseHotkey(sequence, &mods, &vk) && RegisterHotKey(nullptr, id, mods, vk)) {
            s_registeredHotkeys.insert(it.key(), QPair<int, QString>(id, sequence));
        } else {
            Q_EMIT hotkeyRegistrationFailed(it.key(), sequence);
        }
    }
#else
    Q_UNUSED(hotkeys);
#endif
}

bool AIChatRender::nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result)
{
#ifdef _WIN32
    if (eventType == "windows_generic_MSG" || eventType == "windows_dispatcher_MSG") {
        const MSG* msg = static_cast<const MSG*>(message);
        if (msg->message == WM_HOTKEY && s_activeRender == this) {
            switch (static_cast<int>(msg->wParam)) {
            case kScreenshotHotkeyId: {
                const QString dataUrl = captureScreen();
                if (!dataUrl.isEmpty()) emit screenCaptured(dataUrl);
                break;
            }
            case kToggleWindowHotkeyId:
                Q_EMIT toggleWindowRequested();
                break;
            default:
                break;
            }
        }
    }
    Q_UNUSED(result);
#else
    Q_UNUSED(eventType); Q_UNUSED(message); Q_UNUSED(result);
#endif
    return false;
}

QJsonArray AIChatRender::getMessages() const
{
    MV_PROBE_INVOKE("getMessages");
    QJsonArray result;
    if (_chatHistory)
        result = *_chatHistory;
    return result;
}

void AIChatRender::perfLog(const QString& line)
{
#ifdef MV_PERF_PROBE
    // GUI 线程上的文件 IO + Defender 实时扫描会让 QtWebEngine 帧调度停摆
    // （表现为渲染进程 frameGap 几百 ms）——先缓冲，30s/500 行才落一次盘
    _perfBuffer.append(QDateTime::currentDateTime().toString(QStringLiteral("MM-dd HH:mm:ss.zzz ")) + line);
    if (_perfBuffer.size() >= 500)
        flushPerfLog();
#else
    // 探针关闭（2026-10-30 收工）：落盘定时器与所有 C++ 调用点都已随
    // MV_PERF_PROBE 一起编掉，这里只剩"前端还能不能看见这个方法"的语义 ——
    // 保留 Q_INVOKABLE 让它静默成功，但绝不缓冲（没有 flush 定时器时那会变成
    // 只涨不落的内存）。
    Q_UNUSED(line);
#endif
}

void AIChatRender::recordInvokeCost(const char* name, qint64 ms) const
{
    // 1ms: 这里量的是**函数体**，而卡顿几乎全发生在它之后（QWebChannel 的
    // wrapResult/toJson）。原来卡 8ms 门槛，等于把"构造 5ms + 序列化 500ms"这类
    // 真正的凶手整条丢掉，只留下恰好越过 8ms 的无关调用 —— 相关性分析就是被这条
    // 门槛带偏的。探针期间宁可多记，定位完再抬回去。
    // Never flushes inline -- a file write here would extend the very stall being
    // measured; the 30s timer or the next front-end perfLog drains it.
    // The cap is a safety valve for a pathological burst.
    if (ms < 1 || _perfBuffer.size() >= 3000) return;
    _perfBuffer.append(QDateTime::currentDateTime().toString(QStringLiteral("MM-dd HH:mm:ss.zzz "))
                       + QStringLiteral("invoke %1 took=%2ms")
                             .arg(QString::fromLatin1(name))
                             .arg(ms));
}

void AIChatRender::recordReplyCost(const char* name, qint64 ms) const
{
    // 这个数才是"invokable 返回之后、QWebChannel 把响应发出去"的代价：wrapResult 的
    // 逐节点 QVariant 化 + QJsonDocument::toJson + 交给 WebEngine 的 IPC。8ms 门槛
    // 是为了让热接口（getStreamingState 20 次/秒）不至于把缓冲刷爆 —— 我们要找的
    // 是几百 ms 那种，低于 8ms 的属于正常成本。上限同 recordInvokeCost：绝不在这里
    // 落盘，文件 IO 会把正在测的那次卡顿本身拉长。
    if (ms < 8 || _perfBuffer.size() >= 3000) return;
    _perfBuffer.append(QDateTime::currentDateTime().toString(QStringLiteral("MM-dd HH:mm:ss.zzz "))
                       + QStringLiteral("reply %1 post=%2ms")
                             .arg(QString::fromLatin1(name))
                             .arg(ms));
}

void AIChatRender::logBigJsonReply(const QString& invokeName, const QJsonValue& value) const
{
    // 只数结构与字符量：真正要测的是"序列化这份 JSON 要多久"，而序列化本身
    // （QJsonDocument::toJson）会额外付出我们要避免的成本，所以这里不真的序列化。
    //
    // chars 是全部字符串的 UTF-16 码元总数 —— QWebChannel 的响应体量几乎全由它决定
    // （键名/数字是小头）。中文按 UTF-8 传输还要 ×1.5，所以它可以当传输字节的下界。
    // maxStr 是最长的那一个字符串：流式全量重传时它会等于累积正文长度，是"为什么
    // 一次 getStreamingState 能把 GUI 线程按住几百 ms"的直接证据。
    struct Shape { int nodes = 0; int depth = 0; qint64 chars = 0; int maxStr = 0; };
    Shape s;
    // 迭代式遍历（显式栈）避免深树递归把 C 栈吃掉
    QVector<QPair<QJsonValue, int>> stack;
    stack.append({value, 0});
    while (!stack.isEmpty()) {
        const auto item = stack.takeLast();
        ++s.nodes;
        if (item.second > s.depth) s.depth = item.second;
        const QJsonValue& v = item.first;
        if (v.isString()) {
            // toString() 是隐式共享的拷贝，size() 免费；不要在这里 toUtf8()，
            // 那正是被测量的成本本身。
            const int n = v.toString().size();
            s.chars += n;
            if (n > s.maxStr) s.maxStr = n;
        } else if (v.isArray()) {
            const QJsonArray a = v.toArray();
            for (const auto& e : a) stack.append({e, item.second + 1});
        } else if (v.isObject()) {
            const QJsonObject o = v.toObject();
            for (auto it = o.constBegin(); it != o.constEnd(); ++it) stack.append({it.value(), item.second + 1});
        }
    }
    // 阈值：这里量的不是"JSON 有多大"，而是"QWebChannel 要走多少步"。
    // 一串大字符串只有几个节点、走树很便宜；反过来几万个**小对象**（每条消息、每个文件、
    // 每条 token 记录）节点数爆炸，wrapResult 为每个节点 new 一个 QVariant，那才是几百 ms
    // 的来源（栈顶全是 RtlAllocateHeap/RtlFreeHeap）。所以节点数门槛要低。
    if (s.nodes < 200 && s.chars < 4096 && s.depth < 6) return;
    // 去重键取 (接口名, 节点数, 字符量)：原来只看节点数/字符量，跨接口共用一个 static，
    // 会让"A 接口记过、B 接口刚好同尺寸"的那次被吞掉。
    static QString s_lastName;
    static qint64 s_lastNodes = -1;
    static qint64 s_lastChars = -1;
    if (invokeName == s_lastName && s.nodes == s_lastNodes && s.chars == s_lastChars) return;
    s_lastName = invokeName;
    s_lastNodes = s.nodes;
    s_lastChars = s.chars;
    // perfLog 非 const：探针只往缓冲里追加（与同文件里 const_cast 发信号的既有用法同性质）
    const_cast<AIChatRender*>(this)->perfLog(
        QStringLiteral("payload %1 nodes=%2 depth=%3 chars=%4 maxStr=%5")
            .arg(invokeName).arg(s.nodes).arg(s.depth).arg(s.chars).arg(s.maxStr));
}

void AIChatRender::flushPerfLog()
{
    if (_perfBuffer.isEmpty()) return;
    const qint64 t0 = QDateTime::currentMSecsSinceEpoch();
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dir.isEmpty()) { _perfBuffer.clear(); return; }
    const QString path = dir + QStringLiteral("/perf_probe.log");
    // 诊断日志：超 2MB 直接重开（丢旧保新），防无限增长
    QFileInfo fi(path);
    QFile f(path);
    if (fi.size() > 2 * 1024 * 1024)
        f.open(QIODevice::WriteOnly | QIODevice::Truncate);
    else
        f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text);
    if (f.isOpen()) {
        for (const QString& l : std::as_const(_perfBuffer)) {
            f.write(l.toUtf8());
            f.write("\n");
        }
        f.write(QDateTime::currentDateTime()
                    .toString(QStringLiteral("MM-dd HH:mm:ss.zzz "))
                    .toUtf8()
                + "perfFlush took=" + QByteArray::number(QDateTime::currentMSecsSinceEpoch() - t0)
                + "ms lines=" + QByteArray::number(_perfBuffer.size()) + "\n");
    }
    _perfBuffer.clear();
}

// Dedicated pool for payload encoding. The global pool also serves the background search
// and other work, and a megabyte-level deflate must not starve them; a single worker is
// enough because the encodes are rare and already serialised by the GUI thread starting
// them.
static QThreadPool* payloadPool()
{
    static QThreadPool* pool = nullptr;
    if (pool == nullptr) {
        pool = new QThreadPool();
        pool->setMaxThreadCount(1);
    }
    return pool;
}

QFuture<QString> AIChatRender::getMessagesCompressed() const
{
    MV_PROBE_INVOKE_REPLY("getMessagesCompressed");
    if (!_chatHistory)
        return QtConcurrent::run(payloadPool(), [] { return QString(); });
    // Snapshotted here, on the GUI thread: QJsonArray is copy-on-write, so this copy only
    // bumps an atomic refcount (O(1)), and the worker then holds a buffer that can no
    // longer be mutated in place -- the next append()/removeAt() on the history detaches
    // into a new buffer instead of writing into what the worker is reading. Nothing else is
    // captured, in particular not `this`.
    const QJsonArray snapshot = *_chatHistory;
    return QtConcurrent::run(payloadPool(), [snapshot]() -> QString {
        const QByteArray json = QJsonDocument(snapshot).toJson(QJsonDocument::Compact);
        // level 1: the payload is mostly base64 image data, which deflate barely helps but
        // costs a lot of time at higher levels -- the same trade-off the synchronous
        // version made.
        return QString::fromLatin1(qCompress(json, 1).toBase64());
    });
}

QJsonArray AIChatRender::getMessagesFrom(int fromIndex) const
{
    MV_PROBE_INVOKE("getMessagesFrom");
    QJsonArray result;
    if (_chatHistory) {
        for (int i = fromIndex; i < _chatHistory->size(); ++i)
            result.append(_chatHistory->at(i));
    }
    return result;
}

void AIChatRender::ackTailOnlyGrowth()
{
    if (_tailOnlyGrowthAck) _tailOnlyGrowthAck();
}

int AIChatRender::getMessageCount() const
{
    MV_PROBE_INVOKE("getMessageCount");
    return _chatHistory ? _chatHistory->size() : 0;
}

QJsonObject AIChatRender::getSyncBundle(int sinceCount) const
{
    MV_PROBE_INVOKE_REPLY("getSyncBundle");
    QJsonObject bundle;
    bundle[QStringLiteral("rev")] = _messagesRevision ? *_messagesRevision : -1;
    bundle[QStringLiteral("displaysRev")] = _subagentDisplaysRevision;
    bundle[QStringLiteral("running")] = _isRunning;
    bundle[QStringLiteral("pendingConfirm")] = !_cachedPendingOutsideDirConfirms.isEmpty();

    const int count = _chatHistory ? _chatHistory->size() : 0;
    const bool tailOnly = _tailOnlyGrowth ? *_tailOnlyGrowth : false;
    bundle[QStringLiteral("count")] = count;
    bundle[QStringLiteral("tailOnly")] = tailOnly;

    // Tail window (only meaningful when the history is still an unrewritten prefix):
    // start ONE entry back from the synced count so the window covers both a pure
    // append and a streaming rewrite of the last entry. The frontend used to compute
    // this itself and then re-read the flag afterwards to close the check/pull race;
    // computing count/from/messages in one synchronous snapshot removes that race
    // entirely, which is why the follow-up flag read is gone from bridge.ts.
    if (_chatHistory && tailOnly && sinceCount >= 0 && count >= sinceCount) {
        const int from = qMax(0, qMin(sinceCount, count) - 1);
        QJsonArray tail;
        for (int i = from; i < count; ++i)
            tail.append(_chatHistory->at(i));
        bundle[QStringLiteral("from")] = from;
        bundle[QStringLiteral("messages")] = tail;
    }
    // 切会话/流式补拉时这段可能带整条消息历史（含 toolCalls 与正文），是最容易一次
    // 上百 KB 的响应。慢一点也要量出来。
    logBigJsonReply(QStringLiteral("getSyncBundle"), bundle);
    return bundle;
}

QJsonObject AIChatRender::getSwitchSnapshot() const
{
    MV_PROBE_INVOKE("getSwitchSnapshot");
    // One synchronous snapshot for everything activeSessionChanged used to fetch with
    // separate QWebChannel round trips. Reading the cached fields directly is deliberate:
    // pushing 12 small replies through QMetaObjectPublisher costs more than one object with
    // the same payload, and the values are already kept current by the host's setters.
    QJsonObject o;
    o[QStringLiteral("displays")] = getSubagentDisplays();
    o[QStringLiteral("projId")] = _activeProjectId;
    o[QStringLiteral("sessions")] = _cachedSessions;
    o[QStringLiteral("sessId")] = _activeSessionId;
    o[QStringLiteral("todos")] = getTodos();
    // getTokenUsage() refreshes _cachedTokenUsage from the active session first; keep that
    // side effect so the snapshot carries the same value the per-field path returned.
    o[QStringLiteral("tokenUsage")] = getTokenUsage();
    o[QStringLiteral("fileChanges")] = getFileChanges();
    o[QStringLiteral("pendingPromptCount")] = _pendingPromptCount;
    o[QStringLiteral("pendingQuestions")] = _cachedPendingQuestions;
    o[QStringLiteral("outsideDirConfirms")] = _cachedPendingOutsideDirConfirms;
    o[QStringLiteral("autoAllowOutsideDir")] = autoAllowOutsideDir();
    o[QStringLiteral("messagesRev")] = _messagesRevision ? *_messagesRevision : -1;
    return o;
}

QString AIChatRender::getStreamingContent() const
{
    if (_aiAccumulated)
        return *_aiAccumulated;
    return QString();
}

// 增量尾部打包：{total, text}。from 非法（<0 或 >total，如后端已清空/重开流）
// 时退回全量文本，前端据此自愈重建本地缓冲。
static QJsonObject packStreamingTail(const QString& s, int from)
{
    const int total = s.size();
    if (from < 0 || from > total)
        return QJsonObject{{QStringLiteral("total"), total}, {QStringLiteral("text"), s}};
    return QJsonObject{{QStringLiteral("total"), total}, {QStringLiteral("text"), s.mid(from)}};
}

QJsonObject AIChatRender::getStreamingState(int contentFrom, int thinkingFrom, int toolInputFrom) const
{
    MV_PROBE_INVOKE("getStreamingState");
    QJsonObject o;
    o[QStringLiteral("content")] = packStreamingTail(_aiAccumulated ? *_aiAccumulated : QString(), contentFrom);
    o[QStringLiteral("thinking")] = packStreamingTail(_aiThinking ? *_aiThinking : QString(), thinkingFrom);
    o[QStringLiteral("agent")] = _streamingAgent;
    // 工具输入按 offset 增量回传，语义与 content/thinking 一致：from 越界（工具已切换、
    // _deltaInput 被 clearToolInputDelta 清空重开）时返回全量，前端据此自愈。
    // 这里不再用 getToolInputDelta()（那是给 toolInputDeltaUpdated 信号单独拉取的全量
    // 接口，返回 {id,name,input}），两者格式不同但共用同一份 _deltaInput 累积值。
    o[QStringLiteral("toolInput")] = packStreamingTail(_deltaInput, toolInputFrom);
    o[QStringLiteral("persona")] = _streamingPersona;
    // 流式期间这个接口每 200~500ms 一次；content/thinking/toolInput 三段一旦有一段落回
    // 全量（offset 越界时后端的自愈行为），响应体量就等于当前整轮累积，序列化 + IPC +
    // 渲染进程 JSON.parse 会连锁按住 GUI 线程。这行探针就是量它有多大。
    logBigJsonReply(QStringLiteral("getStreamingState"), o);
    return o;
}

QString AIChatRender::getStreamingThinking() const
{
    if (_aiThinking)
        return *_aiThinking;
    return QString();
}

QJsonArray AIChatRender::getToolCallStatus() const
{
    QJsonArray result;
    if (_pendingToolCalls)
        result = *_pendingToolCalls;
    return result;
}

QString AIChatRender::getTheme() const
{
    return _theme;
}

QJsonObject AIChatRender::getConfig() const
{
    MV_PROBE_INVOKE("getConfig");
    return _config;
}

void AIChatRender::rewind(const QString& messageId, int fallbackIndex)
{
    Q_EMIT rewindRequested(messageId, fallbackIndex);
}

void AIChatRender::applyRewindFiles()
{
    Q_EMIT applyRewindFilesRequested();
}

void AIChatRender::applyRewindFilesWithForce(bool force)
{
    Q_EMIT applyRewindFilesWithForceRequested(force);
}

QJsonObject AIChatRender::lastRewindResult() const
{
    // 放动态属性而不是成员：AIChatRender 的 sizeof 是两个宿主共用的 ABI。
    return property("lastRewindResult").toJsonObject();
}

int AIChatRender::resolveMessageIndex(const QString& messageId, int fallbackIndex) const
{
    // 历史是本对象持有的指针（ChatHistory::versionPtr 同款约定），永远是最新数组。
    // 找不到就退回前端给的下标；两者都无效时返回 -1，调用方自己判。
    if (_chatHistory && !messageId.isEmpty()) {
        for (int i = 0; i < _chatHistory->size(); ++i) {
            if (_chatHistory->at(i).toObject().value(QStringLiteral("id")).toString() == messageId)
                return i;
        }
    }
    return fallbackIndex;
}

void AIChatRender::insertCode()
{
    QString code;
    if (_aiAccumulated)
        code = *_aiAccumulated;
    if (code.isEmpty()) return;
    Q_EMIT insertCodeRequested(code);
}

void AIChatRender::exportMarkdown(int messageIndex)
{
    Q_EMIT exportMarkdownRequested(messageIndex);
}

void AIChatRender::deleteMessage(int messageIndex)
{
    Q_EMIT deleteMessageRequested(messageIndex);
}

void AIChatRender::refreshMessage(int messageIndex)
{
    Q_EMIT refreshMessageRequested(messageIndex);
}

void AIChatRender::branchFromMessage(int messageIndex)
{
    Q_EMIT branchFromMessageRequested(messageIndex);
}

void AIChatRender::exportCodeToFile(const QString& code, const QString& ext)
{
    Q_EMIT exportCodeRequested(code, ext);
}

void AIChatRender::copyToClipboard(const QString& text)
{
    if(!text.isEmpty())
        QGuiApplication::clipboard()->setText(text);
}

void AIChatRender::copyImageToClipboard(const QString& dataUrl)
{
    // data:image/png;base64,... → 系统剪贴板位图；SVG 存原始 mime 数据
    const int comma = dataUrl.indexOf(',');
    if (comma < 0) return;
    const QString header = dataUrl.left(comma);
    const QByteArray payload = QByteArray::fromBase64(dataUrl.mid(comma + 1).toUtf8());
    if (payload.isEmpty()) return;
    QMimeData *mime = new QMimeData;
    if (header.contains(QLatin1String("svg"))) {
        mime->setData(QStringLiteral("image/svg+xml"), payload);
    } else {
        QImage img;
        if (!img.loadFromData(payload)) { delete mime; return; }
        mime->setImageData(img);
    }
    QGuiApplication::clipboard()->setMimeData(mime);
}

void AIChatRender::setChatHistory(const QJsonArray* history)
{
    _chatHistory = history;
}

void AIChatRender::setStreamingData(const QString* accumulated, const QString* thinking)
{
    _aiAccumulated = accumulated;
    _aiThinking = thinking;
}

void AIChatRender::setPendingToolCalls(const QJsonArray* pending)
{
    _pendingToolCalls = pending;
}

void AIChatRender::setTheme(const QString& theme)
{
    if (_theme != theme) {
        _theme = theme;
        Q_EMIT themeChanged(theme);
    }
}

void AIChatRender::setLanguage(const QString& language)
{
    _language = language;
}

QString AIChatRender::getLanguage() const
{
    return _language;
}

void AIChatRender::setConfig(const QJsonObject& config)
{
    _config = config;
}

void AIChatRender::notifyMessagesUpdated()
{
    Q_EMIT messagesUpdated();
}

void AIChatRender::notifySubagentDisplaysUpdated()
{
    Q_EMIT subagentDisplaysUpdated();
}

// Dynamic property instead of a data member: AIChatRender's sizeof is shared by both
// hosts (MVAIChat / MVisionAIChat), and adding a member here would change the layout
// the consumers were compiled against. Same reasoning as "lastRewindResult" below.
static const char kStreamNotifiedLensProp[] = "_streamNotifiedLens";

QVariantList AIChatRender::streamingLengths() const
{
    // Same three sources getStreamingState() slices from, so "already notified" and
    // "what the frontend can pull" can never drift apart.
    return QVariantList{_aiAccumulated ? _aiAccumulated->size() : 0,
                        _aiThinking ? _aiThinking->size() : 0,
                        _deltaInput.size()};
}

void AIChatRender::notifyStreamingUpdate()
{
    // Immediate flavour: the stream state was reset or rebound (stop, clear, session
    // switch), so the frontend must re-pull even when the lengths happen to look
    // unchanged (full=true). Seeding the notified lengths here also keeps a throttled
    // notification landing right after this one from re-reporting the same values.
    const QVariantList lens = streamingLengths();
    setProperty(kStreamNotifiedLensProp, lens);
    Q_EMIT streamingUpdate(lens.at(0).toInt(), lens.at(1).toInt(), lens.at(2).toInt(), true);
}

void AIChatRender::notifyStreamingUpdateThrottled()
{
    // 节流间隔与环境变量 MV_STREAM_NOTIFY_MS（10..2000，默认 50）对齐，
    // 与 AIChatStreamController::streamNotifyIntervalMs 同源（模块间不便共享代码）。
    // 2026-09 内存排查定论：不回落主体在 Chromium（宿主 PartitionAlloc + webEng 子进程），
    // 非每 tick 推送积压，故恢复 50ms 保证流式顺滑。
    static const int kNotifyMs = [] {
        bool ok = false;
        const int n = qEnvironmentVariableIntValue("MV_STREAM_NOTIFY_MS", &ok);
        return (ok && n >= 10 && n <= 2000) ? n : 50;
    }();
    if (!_streamNotifyTimer) {
        _streamNotifyTimer = new QTimer(this);
        _streamNotifyTimer->setSingleShot(true);
        connect(_streamNotifyTimer, &QTimer::timeout, this, [this]() {
            const QVariantList lens = streamingLengths();
            // Nothing accumulated during the window (keepalive chunks, a repeated
            // write-preview notification): emitting here would only make the frontend
            // pay a cross-process round trip for a state it already has.
            if (property(kStreamNotifiedLensProp).toList() == lens) return;
            setProperty(kStreamNotifiedLensProp, lens);
            Q_EMIT streamingUpdate(lens.at(0).toInt(), lens.at(1).toInt(), lens.at(2).toInt(), false);
        });
    }
    if (!_streamNotifyTimer->isActive())
        _streamNotifyTimer->start(kNotifyMs);
}

QString AIChatRender::getRunningTool() const
{
    return _runningTool;
}

void AIChatRender::setRunningTool(const QString& toolName)
{
    _runningTool = toolName;
}

void AIChatRender::setToolInputDelta(const QString& id, const QString& name, const QString& input)
{
    if (!id.isEmpty()) _deltaCallId = id;
    if (!name.isEmpty()) _deltaToolName = name;
    _deltaInput = input;
}

void AIChatRender::clearToolInputDelta()
{
    _deltaCallId.clear();
    _deltaToolName.clear();
    _deltaInput.clear();
}

void AIChatRender::notifyToolInputDelta()
{
    Q_EMIT toolInputDeltaUpdated();
}

QJsonObject AIChatRender::getToolInputDelta() const
{
    MV_PROBE_INVOKE("getToolInputDelta");
    if (_deltaCallId.isEmpty() || _deltaInput.isEmpty())
        return QJsonObject();
    return QJsonObject{
        {QStringLiteral("id"), _deltaCallId},
        {QStringLiteral("name"), _deltaToolName},
        {QStringLiteral("input"), _deltaInput}
    };
}

void AIChatRender::clearRunningTool()
{
    _runningTool.clear();
}

QString AIChatRender::getStreamingAgent() const
{
    return _streamingAgent;
}

void AIChatRender::setStreamingAgent(const QString& agent)
{
    _streamingAgent = agent;
}

QJsonObject AIChatRender::getStreamingPersona() const
{
    return _streamingPersona;
}

void AIChatRender::setStreamingPersona(const QString& name, const QString& avatar)
{
    _streamingPersona = QJsonObject{
        {QStringLiteral("name"), name},
        {QStringLiteral("avatar"), avatar}
    };
}

bool AIChatRender::isRunning() const
{
    MV_PROBE_INVOKE("isRunning");
    return _isRunning;
}

void AIChatRender::setRunning(bool running)
{
    if (_isRunning == running) return;
    _isRunning = running;
    Q_EMIT runningChanged(_isRunning);
}

void AIChatRender::setCompacting(bool active)
{
    if (_compacting == active) return;
    _compacting = active;
    Q_EMIT compactionStateChanged(_compacting);
}

// 后端阶段：心跳每秒算一次，payload 不变就不发。状态走动态属性而不是数据成员 ——
// 两个宿主都自己 new AIChatRender，加成员会漂 sizeof（同 kChatListRevProp 的约定）。
void AIChatRender::setStreamPhase(const QJsonObject& phase)
{
    static const char kProp[] = "_mvStreamPhase";
    if (property(kProp).toJsonObject() == phase) return;
    setProperty(kProp, phase);
    Q_EMIT streamPhaseChanged(phase);
}

QJsonObject AIChatRender::getStreamPhase() const
{
    return property("_mvStreamPhase").toJsonObject();
}

void AIChatRender::notifyFilePanelOpenChanged()
{
    Q_EMIT filePanelOpenChanged(_filePanelOpen);
}

// 会话列表的"版本号 + 预序列化结果"缓存放动态属性，不加数据成员：加成员会改
// sizeof(AIChatRender)，而 MVAIChat / MVisionAIChat 两个宿主都自己 new 它，
// 一改就得连带重编（同 AIChatDialog::scheduleChatListUpdated 的做法）。
// 打包成 QVariantList{ int rev, QString json } 存一个键，省一次属性查找。
static const char kChatListRevProp[] = "_mvChatListRev";
static const char kChatListPackProp[] = "_mvChatListPack";

int AIChatRender::chatListRevision() const
{
    return const_cast<AIChatRender*>(this)->property(kChatListRevProp).toInt();
}

void AIChatRender::bumpChatListRevision(const char* why)
{
    const int next = property(kChatListRevProp).toInt() + 1;
    setProperty(kChatListRevProp, next);
#ifdef MV_PERF_PROBE
    // 归因探针：rev 每变一次，前端下次拉取就要重新序列化 59KB（实测 20~45ms）。
    // 谁在不停让它变，这里直接点名，别再靠猜。
    perfLog(QStringLiteral("chatList bump rev=%1 why=%2")
                .arg(next)
                .arg(QString::fromLatin1(why ? why : "?")));
#else
    Q_UNUSED(why);   // 关闭探针后 why 只服务于归因日志
#endif
}

void AIChatRender::updateCachedChatRunning(const QString& filePath, bool running)
{
    if (filePath.isEmpty()) return;
    bool listChanged = false;
    for (int gi = 0; gi < _cachedChatList.size(); ++gi) {
        auto go = _cachedChatList[gi].toObject();
        auto chats = go[QStringLiteral("chats")].toArray();
        bool changed = false;
        for (int i = 0; i < chats.size(); ++i) {
            auto co = chats[i].toObject();
            if (co[QStringLiteral("filePath")].toString() == filePath) {
                // 值没变就立刻收手：调用方按秒级节拍同步运行态（同一轮里连续三次
                // running=true 很常见），无条件写回会让版本号空转，前端跟着白拉
                // 一次 59KB —— 探针实测一分钟十几次，全是内容不变的假失效。
                const QJsonValue cur = co.value(QStringLiteral("running"));
                if (cur.isBool() && cur.toBool() == running) break;
                co[QStringLiteral("running")] = running;
                chats[i] = co;
                changed = true;
                break;
            }
        }
        if (changed) {
            go[QStringLiteral("chats")] = chats;
            _cachedChatList[gi] = go;
            listChanged = true;
        }
    }
    if (listChanged) bumpChatListRevision("running");
    // 同步会话 Tab 缓存（RightSidebar 会话列表的转圈）
    for (int i = 0; i < _cachedSessions.size(); ++i) {
        auto so = _cachedSessions[i].toObject();
        if (so[QStringLiteral("chatFile")].toString() == filePath) {
            const QJsonValue cur = so.value(QStringLiteral("running"));
            if (cur.isBool() && cur.toBool() == running) continue;
            so[QStringLiteral("running")] = running;
            _cachedSessions[i] = so;
        }
    }
}

void AIChatRender::invalidateChatListCache()
{
    _chatListStale = true;
}

void AIChatRender::markChatListCacheFresh()
{
    _chatListStale = false;
    _chatListScanClock.start();   // 心跳从"这次重建真的开始了"起算
}

// 分组身份键：与 AIChatHelper::buildChatList 完全一致 —— uri 非空用 uri，否则用目录。
// 远程工程的目录可能是 "/home/dev/app" 这种跨机器重名的串，键算错就会把条目
// 插进另一台主机的分组里。
static QString chatListGroupKey(const QJsonObject& group)
{
    const QString uri = group.value(QStringLiteral("projectUri")).toString();
    return uri.isEmpty() ? group.value(QStringLiteral("projectDir")).toString() : uri;
}

void AIChatRender::upsertCachedChat(const QJsonObject& chatItem, const QString& projectDir,
    const QString& projectUri, const QString& projectName)
{
    const QString filePath = chatItem.value(QStringLiteral("filePath")).toString();
    if (filePath.isEmpty()) return;
    const QString projKey = projectUri.isEmpty() ? projectDir : projectUri;
    if (projKey.isEmpty()) return;   // 无工程归属的会话不进列表（同 buildChatList）

    int gi = -1;
    for (int i = 0; i < _cachedChatList.size(); ++i) {
        if (chatListGroupKey(_cachedChatList[i].toObject()) == projKey) { gi = i; break; }
    }

    if (gi < 0) {
        QJsonObject folder;
        folder[QStringLiteral("projectName")] = projectName;
        folder[QStringLiteral("projectDir")] = projectDir;
        folder[QStringLiteral("projectUri")] = projectUri;
        folder[QStringLiteral("chats")] = QJsonArray{ chatItem };
        // buildChatList 用 QMap<projKey> 收集，输出顺序是键升序；插到同样的位置，
        // 乐观条目和随后扫描结果对前端就完全没有差别（不会闪一下换位置）。
        int at = _cachedChatList.size();
        for (int i = 0; i < _cachedChatList.size(); ++i) {
            if (chatListGroupKey(_cachedChatList[i].toObject()) > projKey) { at = i; break; }
        }
        _cachedChatList.insert(at, folder);
        bumpChatListRevision("upsert.newGroup");
        return;
    }

    auto go = _cachedChatList[gi].toObject();
    auto chats = go[QStringLiteral("chats")].toArray();
    for (int i = 0; i < chats.size(); ++i) {
        if (chats[i].toObject().value(QStringLiteral("filePath")).toString() != filePath)
            continue;
        auto co = chats[i].toObject();
        const QJsonObject before = co;
        // 合并而不是整条替换：调用方常常只带来它知道的那几个字段。空值
        // （null/undefined/空串）视为"没带这个字段"，保留原有值；bool false 与
        // int 0 是有效信息（running:false、messageCount:0），不算空。
        auto isBlank = [](const QJsonValue& v) {
            return v.isNull() || v.isUndefined() || (v.isString() && v.toString().isEmpty());
        };
        for (auto it = chatItem.constBegin(); it != chatItem.constEnd(); ++it) {
            const QJsonValue v = it.value();
            if (isBlank(v) && co.contains(it.key())) continue;
            co[it.key()] = v;
        }
        // 空转不写回、也不动版本号：工具轮之间反复收尾时这条会话常常原封不动，
        // 宿主据此就不会误判"列表变了"而去惊动前端回拉一次 59KB。
        if (co == before)
            return;
        chats[i] = co;
        go[QStringLiteral("chats")] = chats;
        _cachedChatList[gi] = go;
        bumpChatListRevision("upsert.merge");
        return;
    }
    // 列表按 updated 倒序，新会话/刚结束的会话就是本组最新的一条
    chats.prepend(chatItem);
    go[QStringLiteral("chats")] = chats;
    _cachedChatList[gi] = go;
    bumpChatListRevision("upsert.prepend");
}

void AIChatRender::removeCachedChat(const QString& filePath)
{
    if (filePath.isEmpty()) return;
    for (int gi = 0; gi < _cachedChatList.size(); ++gi) {
        auto go = _cachedChatList[gi].toObject();
        auto chats = go[QStringLiteral("chats")].toArray();
        for (int i = 0; i < chats.size(); ++i) {
            if (chats[i].toObject().value(QStringLiteral("filePath")).toString() != filePath)
                continue;
            chats.removeAt(i);
            go[QStringLiteral("chats")] = chats;
            _cachedChatList[gi] = go;
            bumpChatListRevision("remove");
            break;
        }
    }
}

int AIChatRender::pendingPromptCount() const
{
    MV_PROBE_INVOKE("pendingPromptCount");
    return _pendingPromptCount;
}

void AIChatRender::setPendingPromptCount(int count)
{
    if (_pendingPromptCount == count) return;
    _pendingPromptCount = count;
    Q_EMIT pendingPromptUpdated();
}

void AIChatRender::notifyPendingPromptUpdated()
{
    Q_EMIT pendingPromptUpdated();
}

void AIChatRender::cancelCurrentPending()
{
    Q_EMIT cancelCurrentPendingRequested();
}

void AIChatRender::cancelAllPending()
{
    Q_EMIT cancelAllPendingRequested();
}

void AIChatRender::sendPendingNow(int index)
{
    Q_EMIT sendPendingNowRequested(index);
}

QJsonObject AIChatRender::editLastPendingPrompt() const
{
    // 同线程直连调用：provider（AIChatDialog 注入）内同步弹出队列尾并组装返回；
    // 未接线（如 MVisionFlow 复用本 render）时返回空对象，前端据此忽略
    return _pendingPromptEditProvider ? _pendingPromptEditProvider() : QJsonObject();
}

QJsonObject AIChatRender::getGroupMemberActivity(const QString& groupId, const QString& botId,
                                                 const QString& knownRev, int tailLimit) const
{
    // 与 editLastPendingPrompt 同一契约：provider（AIChatDialog 注入）在本线程同步读数据；
    // 未接线时回 {ok:false}，前端把抽屉停在"暂无活动"就不渲染轮询。
    // knownRev 透传：provider 侧 rev 一致时短路成 {unchanged:true} 小回执。
    // tailLimit 透传：窗口大小（<0 全部 / 0 默认 / >0 指定），前端「显示更早」靠它放大。
    if (!_groupMemberActivityProvider)
        return QJsonObject{{QStringLiteral("ok"), false}};
    return _groupMemberActivityProvider(groupId, botId, knownRev, tailLimit);
}

QFuture<QJsonObject> AIChatRender::getGroupActivity(const QString& groupId,
                                                    const QString& knownRev) const
{
    // 同 getGroupMemberActivity 的契约，区别是返回 QFuture：provider（AIChatDialog 注入）
    // 在 GUI 线程只取快照，JSON 构造与 MD5 在 worker 上跑，QWebChannel 等 future 完成才应答。
    // 未接线（如 MVisionFlow 复用本 render）时回 {ok:false}，前端据此不渲染这一块。
    // knownRev 透传：provider 侧 rev 一致时短路成 {unchanged:true} 小回执。
    if (!_groupActivityProvider)
        return QtFuture::makeReadyValueFuture(QJsonObject{{QStringLiteral("ok"), false}});
    return _groupActivityProvider(groupId, knownRev);
}

void AIChatRender::undoGroupFileChange(const QString& groupId, const QString& botId,
                                       const QString& filePath)
{
    if (_groupFileChangeOpProvider)
        _groupFileChangeOpProvider(groupId, botId, filePath, QStringLiteral("undo"));
}

void AIChatRender::acceptGroupFileChange(const QString& groupId, const QString& botId,
                                         const QString& filePath)
{
    if (_groupFileChangeOpProvider)
        _groupFileChangeOpProvider(groupId, botId, filePath, QStringLiteral("accept"));
}

void AIChatRender::acceptAllGroupFileChanges(const QString& groupId)
{
    if (_groupFileChangeOpProvider)
        _groupFileChangeOpProvider(groupId, QString(), QString(), QStringLiteral("accept_all"));
}

QJsonArray AIChatRender::pendingPrompts() const
{
    MV_PROBE_INVOKE("pendingPrompts");
    // Same direct-call contract as editLastPendingPrompt: the provider runs on this
    // thread while the owner still has the session in context.
    return _pendingPromptOps.list ? _pendingPromptOps.list() : QJsonArray();
}

void AIChatRender::movePendingPrompt(int from, int to)
{
    if (_pendingPromptOps.move) _pendingPromptOps.move(from, to);
}

void AIChatRender::removePendingPrompt(int index)
{
    if (_pendingPromptOps.remove) _pendingPromptOps.remove(index);
}

QJsonObject AIChatRender::takePendingPrompt(int index)
{
    return _pendingPromptOps.take ? _pendingPromptOps.take(index) : QJsonObject();
}

void AIChatRender::setPendingPromptGap(int index, bool on)
{
    if (_pendingPromptOps.setGap) _pendingPromptOps.setGap(index, on);
}

bool AIChatRender::setSubagentDisplays(const QJsonArray& displays)
{
    // 修订号是前端唯一的「要全量拉卡片」门控。原先每 100ms 无条件自增，
    // 于是即使这一拍没有任何可见变化，前端也要把整份卡片数组（含每个 live
    // 子代理的摘要正文）跨 QWebChannel 拉一遍。这里只在内容真正变化时自增；
    // content 已在 C++ 侧截断到 UI 消费量级，深比较成本可以忽略。
    if (_subagentDisplays == displays)
        return false;
    _subagentDisplays = displays;
    _subagentDisplaysRevision++;
    return true;
}

QJsonArray AIChatRender::getSubagentDisplays() const
{
    MV_PROBE_INVOKE("getSubagentDisplays");
    logBigJsonReply(QStringLiteral("getSubagentDisplays"), _subagentDisplays);
    return _subagentDisplays;
}

QVariantMap AIChatRender::getSubagentHistorySince(const QString& id, int fromVersion)
{
    MV_PROBE_INVOKE("getSubagentHistorySince");
    QVariantMap result;
    if (_subagentHistoryProvider)
        result = _subagentHistoryProvider(id.toULongLong(), fromVersion);
    return result;
}

void AIChatRender::dismissSubagentDisplay(const QString& id)
{
    Q_EMIT dismissSubagentDisplayRequested(id);
}

void AIChatRender::setTodoSource(QObject* source)
{
    _todoSource = source;
}

QJsonArray AIChatRender::getTodos() const
{
    MV_PROBE_INVOKE("getTodos");
    QJsonArray result;
    if (!_todoSource.isNull())
        QMetaObject::invokeMethod(_todoSource.data(), "toJsonArray", Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result));
    logBigJsonReply(QStringLiteral("getTodos"), result);
    return result;
}

void AIChatRender::addTodo(const QString& title, const QString& priority, const QString& ownerKey)
{
    if (!_todoSource.isNull())
        QMetaObject::invokeMethod(_todoSource.data(), "addItem", Qt::DirectConnection, Q_ARG(QString, title), Q_ARG(QString, priority), Q_ARG(QString, ownerKey));
}

void AIChatRender::removeTodo(const QString& id)
{
    if (!_todoSource.isNull())
        QMetaObject::invokeMethod(_todoSource.data(), "removeItem", Qt::DirectConnection, Q_ARG(QString, id));
}

void AIChatRender::cycleTodoStatus(const QString& id)
{
    if (!_todoSource.isNull())
        QMetaObject::invokeMethod(_todoSource.data(), "cycleStatus", Qt::DirectConnection, Q_ARG(QString, id));
}

void AIChatRender::sendMessage(const QString& text, const QString& displaySegmentsJson)
{
    Q_EMIT sendMessageRequested(text, displaySegmentsJson);
}

void AIChatRender::setGenUiState(const QString& pageId, const QString& json)
{
    Q_EMIT genUiStateRequested(pageId, json);
}

void AIChatRender::stopMessage()
{
    Q_EMIT stopMessageRequested();
}

QJsonArray AIChatRender::getAgents() const
{
    Q_EMIT const_cast<AIChatRender*>(this)->agentsRequested();
    return _cachedAgents;
}

QJsonArray AIChatRender::getSkills() const
{
    Q_EMIT const_cast<AIChatRender*>(this)->skillsRequested();
    return _cachedSkills;
}

QJsonArray AIChatRender::getAvailableCommands() const
{
    Q_EMIT const_cast<AIChatRender*>(this)->commandsRequested();
    return _cachedCommands;
}

void AIChatRender::injectFileReference(const QString& filePath)
{
    Q_EMIT injectFileReferenceRequested(filePath);
}

void AIChatRender::sendAudioData(const QString& base64Data, const QString& mimeType)
{
    Q_EMIT audioTranscribeRequested(base64Data, mimeType);
}

void AIChatRender::sendAttachedImages(const QString& jsonImages)
{
    Q_EMIT attachedImagesReceived(jsonImages);
}

void AIChatRender::optimizePrompt(const QString& requestId, const QString& input)
{
    Q_EMIT optimizePromptRequested(requestId, input);
}

void AIChatRender::cancelPromptOptimize()
{
    Q_EMIT cancelPromptOptimizeRequested();
}

void AIChatRender::executeCommand(const QString& commandName)
{
    Q_EMIT executeCommandRequested(commandName);
}

QJsonObject AIChatRender::getConfig(const QString& key) const
{
    Q_EMIT const_cast<AIChatRender*>(this)->configRequested(key);
    QJsonObject result;
    if (key == QStringLiteral("all")) {
        result = _cachedConfig;
        // _cachedConfig 由 UI 层动态重建，可能遗漏 _config 中的静态 UI 配置
        // （showToolCalls/defaultThinkExpanded 等），合并补漏，防止前端读到 undefined。
        // ponytail: 补漏按 key 判断（_cachedConfig 优先），不会覆盖 UI 层动态值
        for (auto it = _config.constBegin(); it != _config.constEnd(); ++it) {
            if (!result.contains(it.key()))
                result.insert(it.key(), it.value());
        }
    } else {
        result = QJsonObject{{key, _cachedConfig.value(key).toString()}};
    }
    return result;
}

void AIChatRender::setConfig(const QString& key, const QString& value)
{
    Q_EMIT setConfigRequested(key, value);
}

// 只读缓存，不触发枚举。QFontDatabase 枚举（families + 每族 isFixedPitch）是重活，
// 旧实现直接在桥调用里同步跑：QWebChannel 的 invoke 在 GUI 线程执行，字体下拉一拉
// 就把 Qt 界面卡住。现在前端拿空结果时调 requestSystemFonts 触发后台枚举，
// 完成后 systemFontsUpdated 通知重取。
QJsonObject AIChatRender::getSystemFonts() const
{
    return _cachedSystemFonts;
}

// 显式请求枚举：实际枚举在线程池执行，完成后回 GUI 线程赋值并 emit systemFontsUpdated
void AIChatRender::requestSystemFonts()
{
    Q_EMIT systemFontsRequested();
}

// 枚举本体：在线程池里跑，只碰 QFontDatabase（Qt6 静态查询线程安全），不碰 GUI 状态
QJsonObject AIChatRender::buildSystemFonts()
{
    QJsonObject result;
    QJsonArray families;
    QJsonArray mono;
    const QStringList all = QFontDatabase::families();
    for (const QString& family : all) {
        families.append(family);
        if (QFontDatabase::isFixedPitch(family))
            mono.append(family);
    }
    result.insert(QStringLiteral("families"), families);
    result.insert(QStringLiteral("mono"), mono);
    return result;
}

void AIChatRender::runCompileCommand(const QString& command)
{
    Q_EMIT runCompileCommandRequested(command);
}

void AIChatRender::detectCompileEnvironments()
{
    Q_EMIT detectCompileEnvironmentsRequested();
}

// 只读缓存，不触发重建。
// 旧实现每次调用都 emit directoryTreeRequested，而前端在 directoryUpdated 回调里又要
// 调本函数取树 → "重建 → directoryUpdated → 取树 → 再重建" 无限循环：目录遍历把 GUI
// 线程占满，输入 '#' 打开文件弹窗后界面直接卡死。需要重建请显式调 refreshDirectoryTree()。
QJsonArray AIChatRender::getDirectoryTree() const
{
    logBigJsonReply(QStringLiteral("getDirectoryTree"), _cachedDirectoryTree);
    return _cachedDirectoryTree;
}

// 显式请求重建：实际遍历在线程池执行，完成后回 GUI 线程赋值并 emit directoryUpdated
void AIChatRender::refreshDirectoryTree()
{
    Q_EMIT directoryTreeRequested();
}

QJsonObject AIChatRender::getTokenUsage() const
{
    MV_PROBE_INVOKE("getTokenUsage");
    Q_EMIT const_cast<AIChatRender*>(this)->tokenUsageRequested();
    logBigJsonReply(QStringLiteral("getTokenUsage"), _cachedTokenUsage);
    return _cachedTokenUsage;
}

QJsonObject AIChatRender::getUsageStatistics() const
{
    Q_EMIT const_cast<AIChatRender*>(this)->usageStatisticsRequested();
    return _cachedUsageStatistics;
}

void AIChatRender::testModelConnection(const QString& requestId,
                                       const QString& url,
                                       const QString& apiKey,
                                       const QString& model,
                                       const QString& apiType)
{
    Q_EMIT testModelConnectionRequested(requestId, url, apiKey, model, apiType);
}

// ── DeepSeek Harness（~/.dsh）模型配置读取 ──────────────────────────────────
namespace {

/// 单文件上限：真实的 settings.yaml / cordis.patch.yml 只有几 KB~几十 KB，
/// 到这个量级只可能是被误指到大文件；截断比把整块内存搬过 WebChannel 划算。
constexpr qint64 kDshMaxFileBytes = 4 * 1024 * 1024;

QString dshReadTextFile(const QString& path)
{
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return QString();
    return QString::fromUtf8(f.read(kDshMaxFileBytes));
}

/// `.env`（NAME=value）与 `.credentials.yaml`（refs 段 NAME: value）都是
/// 「大写名 + 分隔符 + 值」的窄形态。只认 `[A-Za-z_][A-Za-z0-9_]*` 作名字，
/// credentials 里 `version:` / `secret:` 这类小写键自然被滤掉。
void dshCollectEnvPairs(const QString& text, QHash<QString, QString>* out)
{
    if (text.isEmpty()) return;
    static const QRegularExpression re(
        QStringLiteral("^[ \\t]*([A-Za-z_][A-Za-z0-9_]*)[ \\t]*[:=][ \\t]*(.+?)[ \\t]*$"));
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (const QString& rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        const QRegularExpressionMatch m = re.match(line);
        if (!m.hasMatch()) continue;
        QString value = m.captured(2).trimmed();
        if (value.size() >= 2
            && (value.startsWith(QLatin1Char('"')) || value.startsWith(QLatin1Char('\'')))
            && value.endsWith(value.at(0)))
            value = value.mid(1, value.size() - 2);
        if (!value.isEmpty()) out->insert(m.captured(1), value);
    }
}

} // namespace

QJsonObject AIChatRender::readDeepSeekHarnessConfig() const
{
    MV_PROBE_INVOKE("readDeepSeekHarnessConfig");

    const QString root = QDir(QDir::homePath()).filePath(QStringLiteral(".dsh"));
    QJsonObject result;
    result.insert(QStringLiteral("root"), root);
    const QJsonArray noFiles;
    if (!QFileInfo(root).isDir()) {
        result.insert(QStringLiteral("ok"), false);
        result.insert(QStringLiteral("error"), QStringLiteral("harness-not-found"));
        result.insert(QStringLiteral("files"), noFiles);
        result.insert(QStringLiteral("keys"), QJsonObject());
        result.insert(QStringLiteral("missing"), QJsonArray());
        return result;
    }

    struct Candidate { QString kind; QString profile; QString path; };
    QList<Candidate> candidates;
    const QString settingsPath = root + QStringLiteral("/settings.yaml");
    if (QFileInfo::exists(settingsPath))
        candidates.append({QStringLiteral("settings"), QString(), settingsPath});

    // profiles/<name>/cordis.patch.yml：用户在 DeepSeek Harness 界面里新增的 provider/model
    // 落在各自 profile 的 patch 层（它覆盖 bundle 层），所以比 settings.yaml 更"新"。
    // 顺序按目录名排，前端按 files 数组顺序做「后者覆盖前者」。
    const QDir profilesDir(root + QStringLiteral("/profiles"));
    if (profilesDir.exists()) {
        const QStringList names = profilesDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        for (const QString& name : names) {
            const QString patch = profilesDir.filePath(name + QStringLiteral("/cordis.patch.yml"));
            if (QFileInfo::exists(patch))
                candidates.append({QStringLiteral("profile"), name, patch});
        }
    }

    QJsonArray files;
    QStringList texts;
    for (const Candidate& c : candidates) {
        const QString text = dshReadTextFile(c.path);
        if (text.isEmpty()) continue;
        QJsonObject entry;
        entry.insert(QStringLiteral("kind"), c.kind);
        if (!c.profile.isEmpty()) entry.insert(QStringLiteral("profile"), c.profile);
        entry.insert(QStringLiteral("path"), c.path);
        entry.insert(QStringLiteral("text"), text);
        files.append(entry);
        texts.append(text);
    }

    // 只有被 apiKeyEnv 点名的变量才解引用：credentials.yaml 里还有会话 token 之类的东西，
    // 没必要（也不该）整份交给渲染进程。
    QSet<QString> referenced;
    static const QRegularExpression envRe(
        QStringLiteral("apiKeyEnv[ \\t]*:[ \\t]*[\"']?([A-Za-z_][A-Za-z0-9_]*)"));
    for (const QString& text : texts) {
        QRegularExpressionMatchIterator it = envRe.globalMatch(text);
        while (it.hasNext()) referenced.insert(it.next().captured(1));
    }

    QHash<QString, QString> dotEnv;
    QHash<QString, QString> creds;
    dshCollectEnvPairs(dshReadTextFile(root + QStringLiteral("/.env")), &dotEnv);
    dshCollectEnvPairs(dshReadTextFile(root + QStringLiteral("/.credentials.yaml")), &creds);

    // 优先级与 harness 自身一致：进程环境变量 > .env > credentials.yaml
    QJsonObject keys;
    QJsonArray missing;
    for (const QString& name : referenced) {
        QString value = qEnvironmentVariable(name.toUtf8().constData());
        if (value.isEmpty()) value = dotEnv.value(name);
        if (value.isEmpty()) value = creds.value(name);
        if (value.isEmpty()) missing.append(name);
        else keys.insert(name, value);
    }

    result.insert(QStringLiteral("ok"), !files.isEmpty());
    if (files.isEmpty()) result.insert(QStringLiteral("error"), QStringLiteral("no-config"));
    result.insert(QStringLiteral("files"), files);
    result.insert(QStringLiteral("keys"), keys);
    result.insert(QStringLiteral("missing"), missing);
    return result;
}

void AIChatRender::expandDirectory(const QString& path)
{
    Q_EMIT expandDirectoryRequested(path);
}

void AIChatRender::selectFile(const QString& path)
{
    Q_EMIT selectFileRequested(path);
}

// 历史列表心跳兜底窗口：见 getChatList 的门控注释。这个扫描要逐个 readAll + 全量
// 解析所有工程的 chat_*.json（大会话实测单份 704ms），所以只当保险丝用 —— 新会话、
// 改名、整轮结束都不靠它，全部走就地更新；5 分钟足够兜住"宿主没通知到的磁盘变化"。
static constexpr qint64 kChatListHeartbeatMs = 5 * 60 * 1000;

void AIChatRender::requestChatListRebuildIfNeeded() const
{
    // 拉模式：前端每次收到 chatListUpdated 都会回拉一次。以前每一拉都无条件踢一次
    // 整目录扫描（把所有工程的 chat_*.json 逐个 readAll + 全量解析，只为取
    // title/updated/messageCount），实测一轮对话能打出六百余次 —— 扫描在后台线程
    // 抢 CPU，同时把"新会话要等两次拉取才可见"的延迟放大。改成只有缓存过期
    // （删除/改名/归档/导入/切工程这类内存看不见的磁盘变化）才发起重建；
    // running、新会话、整轮结束都由宿主就地写进缓存（upsertCachedChat）。
    // 过期位由 onChatListRequested 在真正开始扫描时清掉，扫描结果被 seq 作废时再放回去。
    // 再加一道分钟级心跳，兜住"宿主不知道的磁盘变化"（外部改动、其它模块直接落盘）。
    const bool overdue = !_chatListScanClock.isValid()
        || _chatListScanClock.elapsed() >= kChatListHeartbeatMs;
    if (_chatListStale || overdue) {
        // 探针：谁在反复踢整目录扫描。stale=1 说明有东西不断让缓存过期，overdue=1
        // 说明只是心跳；两者都为 0 却仍每 5s 拉一次，那就是前端在空转。
        const_cast<AIChatRender*>(this)->perfLog(
            QStringLiteral("chatList kick stale=%1 overdue=%2")
                .arg(_chatListStale ? 1 : 0).arg(overdue ? 1 : 0));
        Q_EMIT const_cast<AIChatRender*>(this)->chatListRequested();
    }
}

QJsonArray AIChatRender::getChatList() const
{
    MV_PROBE_INVOKE_REPLY("getChatList");
    requestChatListRebuildIfNeeded();
    logBigJsonReply(QStringLiteral("getChatList"), _cachedChatList);
    return _cachedChatList;
}

QString AIChatRender::getChatListJson() const
{
    MV_PROBE_INVOKE_REPLY("getChatListJson");
    requestChatListRebuildIfNeeded();

    // 预序列化缓存：这份列表 1500+ 节点 / 59KB，toJson 实测 18~77ms（比微基准里
    // 同规模数组慢一个数量级 —— 长驻的 QJsonArray 早被 detach 过，走的是"通用
    // CBOR→JSON"路径），而前端一分钟要拉七八次。内容没变时没必要重复付这笔钱。
    // 键用 chatListRevision()：只有真改动才自增，不必拿内容去比对。
    auto* self = const_cast<AIChatRender*>(this);
    const int rev = chatListRevision();
    const QVariantList slot = self->property(kChatListPackProp).toList();
    if (slot.size() == 2 && slot.at(0).toInt() == rev)
        return slot.at(1).toString();

#ifdef MV_PERF_PROBE
    // 关键对照数据：这份数据在本进程里**自己序列化**要多久。若这里只有 1~2ms 而
    // `reply getChatList post=` 是 130ms，就证明那 130ms 全花在 QWebChannel 的逐节点
    // wrap 上，而不是数据本身有问题（那样改 QString 通道就没用，得回头查数据）。
    const qint64 t0 = QDateTime::currentMSecsSinceEpoch();
#endif
    const QByteArray packed = QJsonDocument(_cachedChatList).toJson(QJsonDocument::Compact);
#ifdef MV_PERF_PROBE
    const qint64 ser = QDateTime::currentMSecsSinceEpoch() - t0;
    if (ser >= 2)
        self->perfLog(
            QStringLiteral("chatList ser=%1ms bytes=%2 rev=%3").arg(ser).arg(packed.size()).arg(rev));
#endif
    QString out = QString::fromUtf8(packed);
    self->setProperty(kChatListPackProp, QVariantList{ rev, out });
    return out;
}

void AIChatRender::requestNewChat()
{
    Q_EMIT newChatRequested();
}

void AIChatRender::requestNewBotChat()
{
    Q_EMIT newBotChatRequested();
}

void AIChatRender::requestNewChatWithBot(const QString& botId)
{
    // The id travels through the signal instead of being stashed in a member: this
    // class is created from outside the module (MVisionFlow, MVToolBase) and must not
    // gain data members.
    Q_EMIT newBotChatWithIdRequested(botId);
}

void AIChatRender::requestOpenProject(const QString& projectDir)
{
    Q_EMIT openProjectRequested(projectDir);
}

void AIChatRender::requestLoadChat(const QString& filePath)
{
    Q_EMIT loadChatRequested(filePath);
}

void AIChatRender::requestDeleteChat(const QString& filePath)
{
    Q_EMIT deleteChatRequested(filePath);
}

void AIChatRender::requestRenameChat(const QString& filePath, const QString& newName)
{
    Q_EMIT renameChatRequested(filePath, newName);
}

void AIChatRender::requestArchiveChat(const QString& filePath, bool archived)
{
    Q_EMIT archiveChatRequested(filePath, archived);
}

void AIChatRender::requestDeleteFolderChats(const QString& projectDir, const QString& projectUri)
{
    Q_EMIT deleteFolderChatsRequested(projectDir, projectUri);
}

void AIChatRender::requestRenameFolder(const QString& projectDir, const QString& newName,
                                       const QString& projectUri)
{
    Q_EMIT renameFolderRequested(projectDir, newName, projectUri);
}

void AIChatRender::requestExportChats()
{
    Q_EMIT exportChatsRequested();
}

void AIChatRender::requestImportChats()
{
    Q_EMIT importChatsRequested();
}

void AIChatRender::requestClearAllChats()
{
    Q_EMIT clearAllChatsRequested();
}

void AIChatRender::openDirectory(const QString& dirPath)
{
    Q_EMIT openDirectoryRequested(dirPath);
}

QString AIChatRender::getChatDirectory() const
{
    return _chatDirectory;
}

QString AIChatRender::getCurrentProjectDir() const
{
    return _cachedConfig.value(QStringLiteral("projectDir")).toString();
}

QString AIChatRender::getCurrentChatFile() const
{
    return _currentChatFile;
}

void AIChatRender::setCurrentChatFile(const QString& filePath)
{
    // 仅当值变化时 emit，避免 ChatList 频繁重渲染。
    if (_currentChatFile == filePath) return;
    _currentChatFile = filePath;
    Q_EMIT currentChatChanged(filePath);
}

// ── 多工程 × 多会话（plan.md Phase 2+；信号转发给 AIChatDialog） ──
void AIChatRender::switchProject(const QString& id) { Q_EMIT switchProjectRequested(id); }
void AIChatRender::switchSession(const QString& id) { Q_EMIT switchSessionRequested(id); }
void AIChatRender::openProjectByDir(const QString& dir) { Q_EMIT openProjectByDirRequested(dir); }
void AIChatRender::createNewSession() { Q_EMIT createNewSessionRequested(); }
void AIChatRender::closeSession(const QString& id) { Q_EMIT closeSessionRequested(id); }
QJsonArray AIChatRender::getProjects() const {
    MV_PROBE_INVOKE("getProjects"); return _cachedProjects; }
QJsonArray AIChatRender::getSessions() const {
    MV_PROBE_INVOKE("getSessions"); return _cachedSessions; }
void AIChatRender::setProjects(const QJsonArray& projects) { _cachedProjects = projects; }
void AIChatRender::setSessions(const QJsonArray& sessions) { _cachedSessions = sessions; }
QString AIChatRender::getActiveProjectId() const { return _activeProjectId; }
QString AIChatRender::getActiveSessionId() const { return _activeSessionId; }
void AIChatRender::setActiveProjectId(const QString& id) { _activeProjectId = id; }
void AIChatRender::setActiveSessionId(const QString& id) { _activeSessionId = id; }

QString AIChatRender::resolveFileDisplayPath(const QString& filePath) const
{
    QString path = QDir::cleanPath(filePath).replace(QLatin1Char('\\'), QLatin1Char('/'));
    QString projDir = QDir::cleanPath(_cachedConfig.value(QStringLiteral("projectDir")).toString())
                      .replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (!projDir.isEmpty() && path.startsWith(projDir + QLatin1Char('/'), Qt::CaseInsensitive)) {
        QString rel = path.mid(projDir.length() + 1);
        return QStringLiteral("#") + rel;
    }
    if (!projDir.isEmpty() && path.compare(projDir, Qt::CaseInsensitive) == 0)
        return QStringLiteral("#");
    return QStringLiteral("#") + path;
}

// === Question tool bridge ===
void AIChatRender::setPendingQuestion(const QString& id, const QString& text, const QJsonArray& choices, bool allowEmpty)
{
    _pendingQId = id;
    _pendingQText = text;
    _pendingQChoices = choices;
    _pendingQAllowEmpty = allowEmpty;
}

void AIChatRender::clearPendingQuestion()
{
    _pendingQId.clear();
    _pendingQText.clear();
    _pendingQChoices = QJsonArray();
    _pendingQAllowEmpty = false;
}

// 多弹窗统一管理：全量队列缓存（单值弹窗状态保留兼容，AIChatDialog 已切到队列推送）
void AIChatRender::setPendingQuestionQueue(const QJsonArray& queue) { _cachedPendingQuestions = queue; }
void AIChatRender::setPendingOutsideDirQueue(const QJsonArray& queue) { _cachedPendingOutsideDirConfirms = queue; }
QJsonArray AIChatRender::getPendingQuestions() const {
    MV_PROBE_INVOKE("getPendingQuestions"); return _cachedPendingQuestions; }
QJsonArray AIChatRender::getPendingOutsideDirConfirms() const {
    MV_PROBE_INVOKE("getPendingOutsideDirConfirms"); return _cachedPendingOutsideDirConfirms; }

QString AIChatRender::getPendingQuestionId() const { return _pendingQId; }
QString AIChatRender::getPendingQuestionText() const { return _pendingQText; }
QJsonArray AIChatRender::getPendingQuestionChoices() const { return _pendingQChoices; }
bool AIChatRender::getPendingQuestionAllowEmpty() const { return _pendingQAllowEmpty; }
bool AIChatRender::hasPendingQuestion() const { return !_pendingQId.isEmpty(); }

void AIChatRender::answerQuestion(const QString& id, const QString& answer)
{
    if (_questionSource)
        if (!QMetaObject::invokeMethod(_questionSource, "answerQuestion", Qt::DirectConnection,
            Q_ARG(QString, id), Q_ARG(QString, answer)))
            qWarning() << "[AIChatRender] invokeMethod answerQuestion failed on" << _questionSource;
}

void AIChatRender::answerSecret(const QString& id, const QString& payload)
{
    if (_questionSource)
        if (!QMetaObject::invokeMethod(_questionSource, "answerSecret", Qt::DirectConnection,
            Q_ARG(QString, id), Q_ARG(QString, payload)))
            qWarning() << "[AIChatRender] invokeMethod answerSecret failed on" << _questionSource;
}

void AIChatRender::setQuestionSource(QObject* source)
{
    _questionSource = source;
}

// === Outside dir confirm bridge ===
void AIChatRender::setOutsideDirConfirm(const QString& id, const QString& toolName, const QString& filePath, const QString& operation)
{
    _outsideDirConfirmId = id;
    _outsideDirConfirmTool = toolName;
    _outsideDirConfirmPath = filePath;
    _outsideDirConfirmOperation = operation;
    _hasPendingOutsideDirConfirm = true;
}

void AIChatRender::clearOutsideDirConfirm()
{
    _outsideDirConfirmId.clear();
    _outsideDirConfirmTool.clear();
    _outsideDirConfirmPath.clear();
    _outsideDirConfirmOperation.clear();
    _hasPendingOutsideDirConfirm = false;
}

QString AIChatRender::getOutsideDirConfirmId() const { return _outsideDirConfirmId; }
QString AIChatRender::getOutsideDirConfirmTool() const { return _outsideDirConfirmTool; }
QString AIChatRender::getOutsideDirConfirmPath() const { return _outsideDirConfirmPath; }
QString AIChatRender::getOutsideDirConfirmOperation() const { return _outsideDirConfirmOperation; }
// 新队列模式下 setOutsideDirConfirm/clearOutsideDirConfirm 已是死代码，_hasPendingOutsideDirConfirm
// 恒为 false → 前端 messagesUpdated 守卫每次都会清空弹窗（闪烁/覆盖新到弹窗）。
// 改为反映全量确认队列是否为空（含 outsideDir/bash/子代理权限），前端守卫才能正确工作。
// 注意：这里返回的是"是否存在任何待处理确认"，而非仅 outsideDir —— 命名 _cachedPendingOutsideDirConfirms
// 是历史遗留，实际内容是 pushInteractionQueueToFrontend 拼出的全部 confirm（含 bash/子代理）。
bool AIChatRender::hasPendingInteractionConfirm() const { return !_cachedPendingOutsideDirConfirms.isEmpty(); }

void AIChatRender::setOutsideDirSource(QObject* source)
{
    _outsideDirSource = source;
}

void AIChatRender::answerOutsideDirConfirm(const QString& id, bool allow)
{
    if (_outsideDirSource)
        if (!QMetaObject::invokeMethod(_outsideDirSource, "answerOutsideDirConfirm", Qt::DirectConnection,
            Q_ARG(QString, id), Q_ARG(bool, allow)))
            qWarning() << "[AIChatRender] invokeMethod answerOutsideDirConfirm failed on" << _outsideDirSource;
}

void AIChatRender::answerOutsideDirAlwaysAllow(const QString& id)
{
    if (_outsideDirSource)
        if (!QMetaObject::invokeMethod(_outsideDirSource, "answerOutsideDirAlwaysAllow", Qt::DirectConnection,
            Q_ARG(QString, id)))
            qWarning() << "[AIChatRender] invokeMethod answerOutsideDirAlwaysAllow failed on" << _outsideDirSource;
}

void AIChatRender::setAutoAllowOutsideDir(const QString& v)
{
    if (_outsideDirSource)
        if (!QMetaObject::invokeMethod(_outsideDirSource, "setAutoAllowOutsideDir", Qt::DirectConnection,
            Q_ARG(QString, v)))
            qWarning() << "[AIChatRender] invokeMethod setAutoAllowOutsideDir failed on" << _outsideDirSource;
}

void AIChatRender::setClosePrompt(bool pending, int runningCount)
{
    const bool changed = (_closePromptPending != pending) || (_closePromptRunningCount != runningCount);
    _closePromptPending = pending;
    _closePromptRunningCount = runningCount;
    // pending 时即使状态未变也重发：前端页面重载后可能丢失弹窗，需要重新拉起
    if (changed || pending)
        Q_EMIT closePromptUpdated();
}

QJsonObject AIChatRender::getClosePrompt() const
{
    QJsonObject o;
    o.insert(QStringLiteral("pending"), _closePromptPending);
    o.insert(QStringLiteral("runningCount"), _closePromptRunningCount);
    return o;
}

void AIChatRender::answerCloseAction(const QString& action, bool remember)
{
    // 弹窗已被消费：先收起状态，再由 AIChatDialog 决定真正执行哪种关闭行为
    setClosePrompt(false, 0);
    Q_EMIT closeActionAnswered(action, remember);
}

bool AIChatRender::autoAllowOutsideDir() const
{
    return _autoAllowOutsideDir;
}

void AIChatRender::notifyOutsideDirConfirmUpdated()
{
    Q_EMIT outsideDirConfirmUpdated();
}

void AIChatRender::notifyToolStatusUpdate()
{
    Q_EMIT toolStatusUpdate(_runningTool);
}

void AIChatRender::notifyCompletion(const QString& reason)
{
    Q_EMIT completedUpdated(reason);
}

void AIChatRender::notifyStreamError(const QString& message)
{
    Q_EMIT streamErrorOccurred(message);
}

void AIChatRender::notifyInfoNotice(const QString& message)
{
    Q_EMIT infoNoticeOccurred(message);
}

void AIChatRender::notifyQuestionsUpdated()
{
    Q_EMIT questionsUpdated();
}

void AIChatRender::setFileChangeSource(QObject* tracker)
{
    // 修复 BUG-13：先断旧 tracker 连接，避免会话切换后连接累积，
    // 后台会话 tracker 的 fileChangesUpdated 不再触发本 render
    if (!_fileChangeTracker.isNull() && _fileChangeTracker.data() != tracker) {
        disconnect(_fileChangeTracker.data(), SIGNAL(fileChangesUpdated()), this, SLOT(onFileChangesUpdated()));
        disconnect(_fileChangeTracker.data(), SIGNAL(undoConflictDetected(QString)), this, SLOT(onUndoConflictDetected(QString)));
    }
    _fileChangeTracker = tracker;
    if(tracker){
        connect(tracker, SIGNAL(fileChangesUpdated()), this, SLOT(onFileChangesUpdated()));
        connect(tracker, SIGNAL(undoConflictDetected(QString)), this, SLOT(onUndoConflictDetected(QString)));
    }
}

void AIChatRender::setSkillSource(QObject* manager)
{
    _skillManager = manager;
    if(manager){
        connect(manager, SIGNAL(skillListChanged()), this, SLOT(onSkillListUpdated()));
        connect(manager, SIGNAL(skillInstallFailed(QString)), this, SIGNAL(skillInstallFailed(QString)));
    }
}

// ── 宏录制（Record Macro）：经信号转发给 AIChatDialog 处理，状态缓存随 notifyRecordingChanged 更新 ──

void AIChatRender::startRecording()
{
    Q_EMIT startRecordingRequested();
}

void AIChatRender::stopRecording()
{
    Q_EMIT stopRecordingRequested();
}

bool AIChatRender::isRecordingActive() const
{
    return _macroRecording;
}

void AIChatRender::notifyRecordingChanged(bool active)
{
    if (_macroRecording == active) return;
    _macroRecording = active;
    Q_EMIT recordingChanged(active);
}

void AIChatRender::notifyNotificationRaised(const QString& title, const QString& body,
                                           const QString& targetChatFile)
{
    Q_EMIT notificationRaised(title, body, targetChatFile);
}

void AIChatRender::refineRecordedSkill()
{
    Q_EMIT refineRecordedSkillRequested();
}

void AIChatRender::createRecordedSkill(const QString& name, const QString& description,
                                       const QString& prompt, const QString& toolsCsv)
{
    Q_EMIT createRecordedSkillRequested(name, description, prompt, toolsCsv);
}

void AIChatRender::cancelRecordedSkill()
{
    Q_EMIT cancelRecordedSkillRequested();
}

void AIChatRender::notifyRecordDialogRequested(const QJsonObject& draft)
{
    Q_EMIT recordDialogRequested(draft);
}

void AIChatRender::notifyRecordSkillRefined(const QJsonObject& refined)
{
    Q_EMIT recordSkillRefined(refined);
}

void AIChatRender::notifyRecordSkillRefineFailed(const QString& error)
{
    Q_EMIT recordSkillRefineFailed(error);
}

void AIChatRender::notifyRecordSkillCreated(bool ok, const QString& error)
{
    Q_EMIT recordSkillCreated(ok, error);
}

// ── 本地 Hooks（Codex 风格）：QMetaObject 转发到 HookManager ──

void AIChatRender::setHookSource(QObject* manager)
{
    _hookManager = manager;
    if (manager)
        connect(manager, SIGNAL(hookListChanged()), this, SLOT(onHookListUpdated()));
}

QJsonArray AIChatRender::getHooks() const
{
    MV_PROBE_INVOKE("getHooks");
    if (!_hookManager) return QJsonArray();
    QJsonArray result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_hookManager), "hooksJson",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result));
    return result;
}

bool AIChatRender::addOrUpdateHook(const QJsonObject& def)
{
    if (!_hookManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_hookManager, "addOrUpdateSimple",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QJsonObject, def));
    return ok;
}

bool AIChatRender::removeHook(const QString& id)
{
    if (!_hookManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_hookManager, "remove",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, id));
    return ok;
}

bool AIChatRender::setHookEnabled(const QString& id, bool enabled)
{
    if (!_hookManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_hookManager, "setEnabled",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok),
        Q_ARG(QString, id), Q_ARG(bool, enabled));
    return ok;
}

bool AIChatRender::testHook(const QString& id)
{
    if (!_hookManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_hookManager, "testHook",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, id));
    return ok;
}

QJsonArray AIChatRender::getFileChanges() const
{
    MV_PROBE_INVOKE("getFileChanges");
    if (_fileChangeTracker.isNull()) return QJsonArray();
    // 使用 toJsonArrayFiltered 排除已接受的条目，保持 UI 整洁
    // 完整条目（含 accepted）由 toJsonArray 持久化，供 rewind 撤销使用
    QJsonArray result;
    QMetaObject::invokeMethod(_fileChangeTracker.data(), "toJsonArrayFiltered",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result));
    return result;
}

QJsonObject AIChatRender::getGoalState() const
{
    MV_PROBE_INVOKE("getGoalState");
    return _goalStateProvider ? _goalStateProvider() : QJsonObject{{QStringLiteral("active"), false}};
}

QFuture<QJsonObject> AIChatRender::rewindPreviewAsync(const QString& messageId, int fallbackIndex) const
{
    // 会话层在 GUI 线程快照状态（纯内存），git 子进程在其单线程池里跑 ——
    // QWebChannel 等 future 完成才应答，前端 await 的就是同一个 Promise。
    if (!_rewindPreviewProvider)
        return QtFuture::makeReadyValueFuture(QJsonObject{{QStringLiteral("available"), false}});
    return _rewindPreviewProvider(messageId, fallbackIndex);
}

QFuture<QJsonObject> AIChatRender::applyRewindFilesAsync(bool force)
{
    if (!_rewindApplyProvider)
        return QtFuture::makeReadyValueFuture(QJsonObject{{QStringLiteral("ok"), false}});
    return _rewindApplyProvider(force);
}

QJsonObject AIChatRender::listFileChangesForRewind(const QString& messageId, int fallbackIndex) const
{
    // 主路径：会话层按 git checkpoint 给出 safe/unsafe/ignored 分组
    // （provider 由 AIChatDialog 在绑会话时挂到本对象的动态属性上，库不反向依赖 MVAIChat）。
    if (QObject* provider = property("rewindProvider").value<QObject*>()) {
        QJsonObject out;
        if (QMetaObject::invokeMethod(provider, "rewindFilesPreview", Qt::DirectConnection,
                                      Q_RETURN_ARG(QJsonObject, out),
                                      Q_ARG(QString, messageId), Q_ARG(int, fallbackIndex))
            && !out.isEmpty()) {
            return out;
        }
    }

    // 兜底：只有改动记录，没有分组（老路径 / 非 git 工程）
    QJsonObject legacy;
    legacy[QStringLiteral("available")] = false;
    legacy[QStringLiteral("safe")] = QJsonArray();
    legacy[QStringLiteral("unsafe")] = QJsonArray();
    legacy[QStringLiteral("ignored")] = QJsonArray();
    if (_fileChangeTracker.isNull()) return legacy;
    const int idx = resolveMessageIndex(messageId, fallbackIndex);
    if (idx < 0) return legacy;
    QJsonArray result;
    QMetaObject::invokeMethod(_fileChangeTracker.data(), "listFilesForRewind",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result), Q_ARG(int, idx));
    QJsonArray safe;
    for (const auto& v : result) {
        QJsonObject f;
        f[QStringLiteral("path")] = v.toString();
        f[QStringLiteral("kind")] = QStringLiteral("modified");
        safe.append(f);
    }
    legacy[QStringLiteral("safe")] = safe;
    return legacy;
}

void AIChatRender::undoFileChange(const QString& filePath)
{
    if (_fileChangeTracker.isNull()) return;
    // 一律走 Async 入口：本地它就是在调用线程做完，远程则排到 tracker 的工作线程。
    // 这里不能再拿返回值当"撤销成功"—— 远程时调用返回那一刻它还没做完，
    // 成败只通过 fileChangesUpdated / undoConflictWarning 两个信号回前端。
    QMetaObject::invokeMethod(_fileChangeTracker.data(), "undoFileChangeAsync",
        Qt::DirectConnection, Q_ARG(QString, filePath));
}

void AIChatRender::acceptFileChange(const QString& filePath)
{
    if (_fileChangeTracker.isNull()) return;
    QMetaObject::invokeMethod(_fileChangeTracker.data(), "acceptFileChange",
        Qt::DirectConnection, Q_ARG(QString, filePath));
}

void AIChatRender::acceptAllFileChanges()
{
    if (_fileChangeTracker.isNull()) return;
    QMetaObject::invokeMethod(_fileChangeTracker.data(), "acceptAllFileChanges", Qt::DirectConnection);
}

QString AIChatRender::getOriginalFileContent(const QString& filePath) const
{
    if (_fileChangeTracker.isNull()) return QString();
    QString result;
    QMetaObject::invokeMethod(_fileChangeTracker.data(), "getOriginalFileContent",
        Qt::DirectConnection, Q_RETURN_ARG(QString, result), Q_ARG(QString, filePath));
    return result;
}

QJsonArray AIChatRender::getInstalledSkills() const
{
    MV_PROBE_INVOKE("getInstalledSkills");
    if(!_skillManager) return QJsonArray();
    QJsonArray result;
    QMetaObject::invokeMethod(_skillManager, "installedSkillsJson",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result));
    return result;
}

QString AIChatRender::browseForDirectory(const QString& title) const
{
    return QFileDialog::getExistingDirectory(nullptr, title.isEmpty() ? QStringLiteral("Select Directory") : title);
}

QString AIChatRender::browseForFile(const QString& title, const QString& filter) const
{
    return QFileDialog::getOpenFileName(nullptr,
        title.isEmpty() ? QStringLiteral("Select File") : title,
        QString(),
        filter.isEmpty() ? QStringLiteral("All Files (*.*)") : filter);
}

bool AIChatRender::installSkillFromLocal(const QString& dirPath)
{
    if(!_skillManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_skillManager, "installFromLocalSimple",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, dirPath));
    return ok;
}

bool AIChatRender::installSkillFromRemote(const QString& gitUrl)
{
    if(!_skillManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_skillManager, "installFromRemoteSimple",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, gitUrl));
    return ok;
}

bool AIChatRender::installSkillFromRemoteSubpath(const QString& gitUrl, const QString& subpath)
{
    if(!_skillManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_skillManager, "installFromRemoteSubpath",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok),
        Q_ARG(QString, gitUrl), Q_ARG(QString, subpath));
    return ok;
}

bool AIChatRender::uninstallSkill(const QString& name)
{
    if(!_skillManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_skillManager, "uninstall",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, name));
    return ok;
}

bool AIChatRender::setSkillEnabled(const QString& name, bool enabled)
{
    if(!_skillManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_skillManager, "setEnabled",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok),
        Q_ARG(QString, name), Q_ARG(bool, enabled));
    return ok;
}

// ==== MCP（Model Context Protocol）桥接实现 ====
void AIChatRender::setMCPSource(QObject* manager)
{
    _mcpManager = manager;
    if(manager){
        connect(manager, SIGNAL(mcpListChanged()), this, SLOT(onMCPListUpdated()));
        connect(manager, SIGNAL(mcpOperationFailed(QString)), this, SIGNAL(mcpOperationFailed(QString)));
        connect(manager, SIGNAL(serverStatusChanged(QString,QJsonObject)), this, SLOT(onMCPServerStatusChanged(QString,QJsonObject)));
        connect(manager, SIGNAL(authUrlReceived(QString,QString,QString)), this, SLOT(onMCPAuthUrlReceived(QString,QString,QString)));
    }
}

QJsonArray AIChatRender::getInstalledMCPs() const
{
    MV_PROBE_INVOKE("getInstalledMCPs");
    if(!_mcpManager) return QJsonArray();
    QJsonArray result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_mcpManager), "installedMCPsJson",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result));
    return result;
}

bool AIChatRender::addOrUpdateMCP(const QJsonObject& def)
{
    if(!_mcpManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_mcpManager, "addOrUpdateSimple",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QJsonObject, def));
    return ok;
}

bool AIChatRender::removeMCP(const QString& name)
{
    if(!_mcpManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_mcpManager, "remove",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, name));
    return ok;
}

bool AIChatRender::setMCPEnabled(const QString& name, bool enabled)
{
    if(!_mcpManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_mcpManager, "setEnabled",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok),
        Q_ARG(QString, name), Q_ARG(bool, enabled));
    return ok;
}

// ==== 定时任务桥接实现 ====
void AIChatRender::setTaskSource(QObject* manager)
{
    _taskManager = manager;
    if(manager){
        connect(manager, SIGNAL(taskListUpdated()), this, SLOT(onTaskListUpdated()));
    }
}

QJsonArray AIChatRender::getScheduledTasks() const
{
    MV_PROBE_INVOKE("getScheduledTasks");
    if(!_taskManager) return QJsonArray();
    QJsonArray result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_taskManager), "scheduledTasksJson",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result));
    return result;
}

bool AIChatRender::addOrUpdateTask(const QJsonObject& def)
{
    if(!_taskManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_taskManager, "addTaskJson",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QJsonObject, def));
    return ok;
}

bool AIChatRender::removeScheduledTask(const QString& id)
{
    if(!_taskManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_taskManager, "removeTaskJson",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, id));
    return ok;
}

bool AIChatRender::setTaskEnabled(const QString& id, bool enabled)
{
    if(!_taskManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_taskManager, "setTaskEnabledJson",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok),
        Q_ARG(QString, id), Q_ARG(bool, enabled));
    return ok;
}

// ==== Bot 身份桥接实现（Personal Agent · Phase 0） ====
void AIChatRender::setBotSource(QObject* manager)
{
    // 幂等：切会话会反复调用绑定，重复 connect 会让每次 botListChanged 被转发多次
    if(_botManager == manager) return;
    _botManager = manager;
    if(manager){
        connect(manager, SIGNAL(botListChanged()), this, SLOT(onBotListChanged()));
    }
}

QJsonArray AIChatRender::getBots() const
{
    if(!_botManager) return QJsonArray();
    QJsonArray result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_botManager), "botsJson",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result));
    return result;
}

bool AIChatRender::addOrUpdateBot(const QJsonObject& def)
{
    if(!_botManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_botManager, "addOrUpdateBotJson",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QJsonObject, def));
    return ok;
}

bool AIChatRender::removeBot(const QString& id)
{
    if(!_botManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_botManager, "removeBotJson",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, id));
    return ok;
}

bool AIChatRender::setBotMain(const QString& id, bool main)
{
    if(!_botManager) return false;
    bool ok = false;
    QMetaObject::invokeMethod(_botManager, "setBotMainJson",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok),
        Q_ARG(QString, id), Q_ARG(bool, main));
    return ok;
}

// ==== Per-bot capabilities（Phase 3 §5）====

QJsonObject AIChatRender::getBotCapabilities(const QString& botId) const
{
    QJsonObject skills;
    if (_skillManager) {
        QMetaObject::invokeMethod(const_cast<QObject*>(_skillManager), "botSkillOverrideJson",
            Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, skills), Q_ARG(QString, botId));
    }
    QJsonObject mcps;
    if (_mcpManager) {
        QMetaObject::invokeMethod(const_cast<QObject*>(_mcpManager), "botMCPOverrideJson",
            Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, mcps), Q_ARG(QString, botId));
    }
    QJsonObject out;
    out[QStringLiteral("botId")] = botId;
    out[QStringLiteral("skills")] = skills;
    out[QStringLiteral("mcps")] = mcps;
    return out;
}

bool AIChatRender::setBotCapability(const QString& botId, const QString& kind, const QVariantList& enabled)
{
    const bool isMCP = (kind == QStringLiteral("mcps"));
    QObject* target = isMCP ? _mcpManager : _skillManager;
    if (!target) return false;
    // WebChannel 侧给的是 QVariantList（JSON 数组的原生映射），这里自己收敛成 QStringList：
    // 直接把形参声明成 QStringList 的话，值要靠 QVariantList→QStringList 的隐式转换，
    // 转换不成时 QWebChannel 只警告一句，然后用空表调用，用户看到的是"一点全关了"。
    QStringList names;
    names.reserve(enabled.size());
    for (const QVariant& v : enabled) {
        const QString name = v.toString();
        if (!name.isEmpty()) names.append(name);
    }
    bool ok = false;
    QMetaObject::invokeMethod(target, isMCP ? "setBotMCPOverrideJson" : "setBotSkillOverrideJson",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok),
        Q_ARG(QString, botId), Q_ARG(QStringList, names));
    return ok;
}

bool AIChatRender::clearBotCapability(const QString& botId, const QString& kind)
{
    const bool isMCP = (kind == QStringLiteral("mcps"));
    QObject* target = isMCP ? _mcpManager : _skillManager;
    if (!target) return false;
    bool ok = false;
    QMetaObject::invokeMethod(target, isMCP ? "clearBotMCPOverrideJson" : "clearBotSkillOverrideJson",
        Qt::DirectConnection, Q_RETURN_ARG(bool, ok), Q_ARG(QString, botId));
    return ok;
}

QJsonObject AIChatRender::getMCPServerStatus(const QString& name) const
{
    if(!_mcpManager) return QJsonObject();
    QJsonObject result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_mcpManager), "getMCPServerStatus",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, result), Q_ARG(QString, name));
    return result;
}

void AIChatRender::startMCPOAuth(const QString& name)
{
    if(!_mcpManager) return;
    QMetaObject::invokeMethod(_mcpManager, "startOAuth", Qt::DirectConnection, Q_ARG(QString, name));
}

void AIChatRender::finishMCPOAuth(const QString& name, const QString& code, const QString& state)
{
    if(!_mcpManager) return;
    QMetaObject::invokeMethod(_mcpManager, "finishOAuth", Qt::DirectConnection,
        Q_ARG(QString, name), Q_ARG(QString, code), Q_ARG(QString, state));
}

void AIChatRender::removeMCPOAuth(const QString& name)
{
    if(!_mcpManager) return;
    QMetaObject::invokeMethod(_mcpManager, "removeOAuth", Qt::DirectConnection, Q_ARG(QString, name));
}

void AIChatRender::setWechatSource(QObject* source)
{
    _wechatSource = source;
}

void AIChatRender::wechatStart()
{
    if (_wechatSource)
        QMetaObject::invokeMethod(_wechatSource, "startWechatBridge", Qt::QueuedConnection);
}

void AIChatRender::wechatStop()
{
    if (_wechatSource)
        QMetaObject::invokeMethod(_wechatSource, "stopWechatBridge", Qt::QueuedConnection);
}

QString AIChatRender::wechatStatus() const
{
    if (!_wechatSource) return QStringLiteral("off");
    QString result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_wechatSource), "wechatStatus", Qt::DirectConnection, Q_RETURN_ARG(QString, result));
    return result;
}

QString AIChatRender::wechatLastError() const
{
    if (!_wechatSource) return QString();
    QString result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_wechatSource), "wechatLastError", Qt::DirectConnection, Q_RETURN_ARG(QString, result));
    return result;
}

QString AIChatRender::wechatLoggedInUser() const
{
    if (!_wechatSource) return QString();
    QString result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_wechatSource), "wechatLoggedInUser", Qt::DirectConnection, Q_RETURN_ARG(QString, result));
    return result;
}

void AIChatRender::wechatSendMessage(const QString& toId, const QString& text)
{
    if (_wechatSource)
        QMetaObject::invokeMethod(_wechatSource, "sendWechatMessage", Qt::QueuedConnection,
            Q_ARG(QString, toId), Q_ARG(QString, text));
}

void AIChatRender::wechatLogout()
{
    if (_wechatSource)
        QMetaObject::invokeMethod(_wechatSource, "wechatLogout", Qt::QueuedConnection);
}

QString AIChatRender::wechatQRCodeData() const
{
    if (!_wechatSource) return QString();
    QString result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_wechatSource), "wechatQRCodeData", Qt::DirectConnection, Q_RETURN_ARG(QString, result));
    return result;
}

void AIChatRender::notifyFileChangesUpdated()
{
    Q_EMIT fileChangesUpdated();
}

void AIChatRender::notifyMemoryFileChanged(const QString& scope)
{
    Q_EMIT memoryFileChanged(scope);
}

// === File editor bridge ===
void AIChatRender::openFile(const QString& filePath)
{
    Q_EMIT openFileRequested(filePath);
}

void AIChatRender::saveFile(const QString& filePath, const QString& content, const QString& encoding)
{
    Q_EMIT saveFileRequested(filePath, content, encoding);
}

QString AIChatRender::memoryFilePath(const QString& scope, const QString& botId) const
{
    // 多用户：数据根按活跃用户隔离。优先用 AIChatDialog 推来的**权威根**
    // （MVUserData::resolvedRoot() 的结果，见 setMemoryDataRoot 注释）；
    // 未推（旧宿主 / 推送前）时按活跃用户名自推导，保持旧行为。
    const QString dataRoot = !_memoryDataRoot.isEmpty()
        ? _memoryDataRoot
        : (_activeDataUser.isEmpty()
            ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
            : QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
              + QStringLiteral("/users/") + _activeDataUser);
    if (scope == QStringLiteral("global")) {
        return dataRoot + QStringLiteral("/memory.md");
    }
    if (scope == QStringLiteral("project")) {
        // MEM-6：projectDir 为空时不得落到根目录 /.memory.md
        const QString pd = getCurrentProjectDir();
        if (pd.isEmpty()) return QString();
        return pd + QStringLiteral("/.memory.md");
    }
    if (scope == QStringLiteral("bot")) {
        // per-bot 记忆（Personal Agent · Phase 0）：<userDataRoot>/bots/<botId>/MEMORY.md
        // 口径与 BotRegistry::configPath / MemoryMaintainer::memoryPathForScope 一致
        if (botId.isEmpty()) return QString();
        return dataRoot + QStringLiteral("/bots/") + botId + QStringLiteral("/MEMORY.md");
    }
    return QString();
}

// ==== 多用户桥接（UserManager 经 invokeMethod 转发）====
void AIChatRender::setUserSource(QObject* source)
{
    _userSource = source;
}

void AIChatRender::setActiveDataUser(const QString& user)
{
    _activeDataUser = user;
}

void AIChatRender::setMemoryDataRoot(const QString& root)
{
    _memoryDataRoot = root;
}

// 切用户时 render 对象不重建（resetAIChatWebView 复用同一个 render），
// 这些缓存全是按用户数据根派生的：不清则新用户页面首帧 pull 到旧用户数据。
// _cachedSystemFonts 是机器级全局缓存，不清。_compacting 是活动会话的瞬时
// UI 态，旧会话已 closeAll，置 false 防止新用户页面显示"压缩中"。
void AIChatRender::clearUserScopedCaches()
{
    _cachedChatList = QJsonArray();
    bumpChatListRevision("clearUser");
    _cachedSessions = QJsonArray();
    _cachedProjects = QJsonArray();
    _cachedConfig = QJsonObject();
    _cachedDirectoryTree = QJsonArray();
    _cachedTokenUsage = QJsonObject();
    _cachedUsageStatistics = QJsonObject();
    _cachedPendingQuestions = QJsonArray();
    _cachedPendingOutsideDirConfirms = QJsonArray();
    _cachedAgents = QJsonArray();
    _cachedSkills = QJsonArray();
    _cachedCommands = QJsonArray();
    _currentChatFile.clear();
    _activeProjectId.clear();
    _activeSessionId.clear();
    _compacting = false;
    _pendingPromptCount = 0;
    // per-session 数据源：旧会话已 closeAll，这些裸指针指向 ChatManager/ChatHistory
    // 的内部数据，判空挡不住悬垂——前端在途的 getMessages/getMessagesRevision/
    // getMessageCount/getStreamingContent 会解引用已释放内存，崩在 Qt6Core 的
    // QJsonArray::operator=（QAtomicOps::ref 踩野指针）。重新绑定由页面重载后的
    // bindActiveSessionToRender 完成，这里必须先断干净。
    _chatHistory = nullptr;
    _messagesRevision = nullptr;
    _tailOnlyGrowth = nullptr;
    _aiAccumulated = nullptr;
    _aiThinking = nullptr;
    _pendingToolCalls = nullptr;
    // ack 回调捕获的是旧会话的 ChatHistory（bindActiveSessionToRender 里
    // [h = ...history()]），窗口期内被前端调用一样会踩悬垂；子代理历史 provider
    // 一并清空，重绑时由 bindActiveSessionToRender 再注入。
    _tailOnlyGrowthAck = nullptr;
    _subagentHistoryProvider = nullptr;
    // 同上，会话归属的瞬时 UI 态在会话 closeAll 后已无 owner，而这些 getter 全是
    // Q_INVOKABLE：前端在网页重载后、1.5s 重放前就会 pull，不清则新用户首帧看到
    // 上一个用户的运行转圈/工具名/子代理块，甚至别人待确认的权限框。直接赋成员
    // 而不调 clearXxx()：页面正在拆除，这些状态不值得再发一轮信号。
    _isRunning = false;
    _streamingAgent.clear();
    _runningTool.clear();
    _streamingPersona = QJsonObject();
    _deltaCallId.clear();
    _deltaToolName.clear();
    _deltaInput.clear();
    _subagentDisplays = QJsonArray();
    _subagentDisplaysRevision = 0;
    _pendingQId.clear();
    _pendingQText.clear();
    _pendingQChoices = QJsonArray();
    _pendingQAllowEmpty = false;
    _outsideDirConfirmId.clear();
    _outsideDirConfirmTool.clear();
    _outsideDirConfirmPath.clear();
    _outsideDirConfirmOperation.clear();
    _hasPendingOutsideDirConfirm = false;
    _closePromptPending = false;
    _closePromptRunningCount = 0;
}

QJsonObject AIChatRender::getUserState() const
{
    QJsonObject state;
    state[QStringLiteral("activeUser")] = _activeDataUser;
    state[QStringLiteral("users")] = QJsonArray();
    if (!_userSource) return state;
    QJsonArray users;
    if (QMetaObject::invokeMethod(_userSource, "userList", Q_RETURN_ARG(QJsonArray, users)))
        state[QStringLiteral("users")] = users;
    state[QStringLiteral("hasUsers")] = !users.isEmpty();
    // 上次登录账户：登录页据此预填下拉（常见路径只剩输密码）。老 _userSource 没有该
    // 接口时留空，前端退回"选择用户"占位符。
    QString lastUser;
    if (QMetaObject::invokeMethod(_userSource, "lastUser", Q_RETURN_ARG(QString, lastUser)))
        state[QStringLiteral("lastUser")] = lastUser;
    // 已武装「下次自动登录」的账户：登录页勾选框据此回显（切到别的账户时自动取消勾选）
    QString autoUser;
    if (QMetaObject::invokeMethod(_userSource, "autoLoginUser", Q_RETURN_ARG(QString, autoUser)))
        state[QStringLiteral("autoUser")] = autoUser;
    // 当前用户的登录台账 + 等级（登录天数 / 连续登录 / 全量 Token / 分项加成）。
    // 等级规则与聚合口径都在 UserManager 里，前端只负责渲染；老 _userSource 没有该接口时
    // invokeMethod 失败，前端拿不到 stats 就不显示等级徽标。
    if (!_activeDataUser.isEmpty()) {
        QJsonObject stats;
        if (QMetaObject::invokeMethod(_userSource, "userStats", Q_RETURN_ARG(QJsonObject, stats),
                                      Q_ARG(QString, _activeDataUser))
            && !stats.isEmpty())
            state[QStringLiteral("stats")] = stats;
    }
    return state;
}

void AIChatRender::userSetAutoLogin(const QString& name, bool enabled)
{
    if (!_userSource) return;
    QMetaObject::invokeMethod(_userSource, "setAutoLogin", Q_ARG(QString, name),
                              Q_ARG(bool, enabled));
}

bool AIChatRender::userVerify(const QString& name, const QString& password) const
{
    if (!_userSource) return false;
    bool result = false;
    const bool ok = QMetaObject::invokeMethod(_userSource, "verifyPassword",
        Q_RETURN_ARG(bool, result), Q_ARG(QString, name), Q_ARG(QString, password));
    return ok && result;
}

bool AIChatRender::userCreate(const QString& name, const QString& password,
                              const QString& displayName) const
{
    if (!_userSource) return false;
    bool result = false;
    const bool ok = QMetaObject::invokeMethod(_userSource, "createUser",
        Q_RETURN_ARG(bool, result), Q_ARG(QString, name), Q_ARG(QString, password),
        Q_ARG(QString, displayName), Q_ARG(bool, false));
    return ok && result;
}

bool AIChatRender::userChangePassword(const QString& name, const QString& oldPwd,
                                      const QString& newPwd) const
{
    if (!_userSource) return false;
    bool result = false;
    const bool ok = QMetaObject::invokeMethod(_userSource, "changePassword",
        Q_RETURN_ARG(bool, result), Q_ARG(QString, name), Q_ARG(QString, oldPwd),
        Q_ARG(QString, newPwd));
    return ok && result;
}

bool AIChatRender::userDelete(const QString& name) const
{
    if (!_userSource) return false;
    bool result = false;
    const bool ok = QMetaObject::invokeMethod(_userSource, "deleteUser",
        Q_RETURN_ARG(bool, result), Q_ARG(QString, name));
    return ok && result;
}

QString AIChatRender::userIssueAutoLoginToken(const QString& name) const
{
    if (!_userSource) return QString();
    QString result;
    const bool ok = QMetaObject::invokeMethod(_userSource, "issueAutoLoginToken",
        Q_RETURN_ARG(QString, result), Q_ARG(QString, name));
    return ok ? result : QString();
}

void AIChatRender::requestSwitchUser(const QString& name, const QString& token)
{
    Q_EMIT switchUserRequested(name, token);
}

void AIChatRender::requestLogout()
{
    Q_EMIT logoutRequested();
}

// ==== 更新检查桥接（UpdateChecker 经 invokeMethod 转发）====
void AIChatRender::setUpdateSource(QObject* source)
{
    _updateSource = source;
}

void AIChatRender::checkForUpdate()
{
    if (!_updateSource) return;
    // 返回值必须看：目标方法不是 Q_INVOKABLE/slot 时这里只会静默 false，
    // 前端就只能等它的 20s 兜底，表现为"检查失败: timeout"。
    if (!QMetaObject::invokeMethod(_updateSource, "checkNow"))
        qWarning() << "[AIChatRender] invokeMethod checkNow failed on" << _updateSource;
}

void AIChatRender::notifyUpdateCheckResult(const QJsonObject& result)
{
    Q_EMIT updateCheckResult(result);
}

void AIChatRender::downloadUpdate()
{
    if (!_updateSource) return;
    if (!QMetaObject::invokeMethod(_updateSource, "downloadAndInstall"))
        qWarning() << "[AIChatRender] invokeMethod downloadAndInstall failed on" << _updateSource;
}

void AIChatRender::notifyUpdateDownloadProgress(qint64 received, qint64 total)
{
    Q_EMIT updateDownloadProgress(received, total);
}

void AIChatRender::notifyUpdateDownloadFinished(bool ok, const QString& error)
{
    Q_EMIT updateDownloadFinished(ok, error);
}

QJsonObject AIChatRender::getMemoryFile(const QString& scope, const QString& botId) const
{
    QJsonObject result{{QStringLiteral("scope"), scope},
                       {QStringLiteral("path"), QString()},
                       {QStringLiteral("content"), QString()},
                       {QStringLiteral("exists"), false}};
    QString path = memoryFilePath(scope, botId);
    if (path.isEmpty()) return result;
    result[QStringLiteral("path")] = path;
    QFile f(path);
    if (!f.exists()) return result;
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return result;
    result[QStringLiteral("content")] = QString::fromUtf8(f.readAll());
    result[QStringLiteral("exists")] = true;
    return result;
}

bool AIChatRender::saveMemoryFile(const QString& scope, const QString& content, const QString& botId) const
{
    // User-initiated edit from settings UI (not the LLM tool sandbox); cap size to guard against front-end bugs.
    QString path = memoryFilePath(scope, botId);
    if (path.isEmpty() || content.toUtf8().size() > 200 * 1024) return false;
    // 全局/按 bot 记忆目录可能尚不存在（首次编辑），需先建目录；project 的 .memory.md 落在已有工程目录下
    if ((scope == QStringLiteral("global") || scope == QStringLiteral("bot"))
        && !QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    // MEM-4：校验写入成功（磁盘满/权限失败不得谎报"保存成功"）
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) return false;
    const QByteArray bytes = content.toUtf8();
    const qint64 written = f.write(bytes);
    f.flush();
    const bool ok = (written == bytes.size()) && (f.error() == QFileDevice::NoError);
    f.close();
    return ok;
}

void AIChatRender::revealInExplorer(const QString& filePath)
{
    Q_EMIT revealInExplorerRequested(filePath);
}

QString AIChatRender::showSaveFileDialog(const QString& defaultPath, const QString& defaultName)
{
    QString dir = defaultPath;
    if (dir.isEmpty() || !QDir(dir).exists()) {
        dir = _cachedConfig.value(QStringLiteral("projectDir")).toString();
    }
    QString path = QFileDialog::getSaveFileName(
        qobject_cast<QWidget*>(parent()),
        QStringLiteral("Save File As"),
        dir + QStringLiteral("/") + defaultName,
        QStringLiteral("All Files (*)")
    );
    return path;
}

QString AIChatRender::readClipboard() const
{
    return QGuiApplication::clipboard()->text();
}

QString AIChatRender::readClipboardImage() const
{
    QClipboard *cb = QGuiApplication::clipboard();
    QImage img = cb->image();
    if (img.isNull()) return QString();
    QByteArray ba;
    QBuffer buf(&ba);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return QStringLiteral("data:image/png;base64,") + ba.toBase64();
}

// 截取主屏全屏(物理分辨率, DPR 感知), 返回 dataURL 供前端预览窗口标注 AOI
QString AIChatRender::captureScreen() const
{
    // ponytail: QScreen::grabWindow 要求主线程; AIChatRender 由 QWebChannel 在主线程调用, 若未来改线程模型需投递主线程
    QScreen *screen = QGuiApplication::primaryScreen();
    if (!screen) return QString();
    QPixmap pm = screen->grabWindow(0);
    if (pm.isNull()) return QString();
    QImage img = pm.toImage();
    QByteArray ba;
    QBuffer buf(&ba);
    buf.open(QIODevice::WriteOnly);
    img.save(&buf, "PNG");
    return QStringLiteral("data:image/png;base64,") + ba.toBase64();
}

QString AIChatRender::readLocalFileBase64(const QString& filePath) const
{
    // 处理 file:///、mvimg://img/（及旧格式 mvimg:///）URL 和普通路径
    QString path = filePath;
    if (path.startsWith(QStringLiteral("file:///"))) {
        path = path.mid(8);  // remove "file:///"
    } else if (path.startsWith(QStringLiteral("file://"))) {
        path = path.mid(7);
    } else if (path.startsWith(QStringLiteral("mvimg://img/"))) {
        path = path.mid(12);  // remove "mvimg://img/"
    } else if (path.startsWith(QStringLiteral("mvimg:///"))) {
        path = path.mid(9);  // remove "mvimg:///"
    }
    // URL decode
    path = QUrl::fromPercentEncoding(path.toUtf8());
    
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QString();
    QByteArray data = f.readAll();
    f.close();
    
    QMimeDatabase mdb;
    QString mime = mdb.mimeTypeForFile(path).name();
    if (mime.isEmpty()) mime = QStringLiteral("application/octet-stream");
    
    return QStringLiteral("data:") + mime + QStringLiteral(";base64,") + data.toBase64();
}

void AIChatRender::notifyFileContentReady(const QString& filePath, const QString& content, const QString& language, const QString& encoding)
{
    Q_EMIT fileContentReady(filePath, content, language, encoding);
}

void AIChatRender::notifyFileSaved(const QString& filePath)
{
    Q_EMIT fileSaved(filePath);
}

void AIChatRender::notifyFileError(const QString& filePath, const QString& error)
{
    Q_EMIT fileError(filePath, error);
}

// === Terminal bridge ===
void AIChatRender::createTerminal(const QString& shell)
{
    Q_EMIT createTerminalRequested(shell);
}

void AIChatRender::writeTerminal(int terminalId, const QString& data)
{
    Q_EMIT writeTerminalRequested(terminalId, data);
}

void AIChatRender::resizeTerminal(int terminalId, int cols, int rows)
{
    Q_EMIT resizeTerminalRequested(terminalId, cols, rows);
}

void AIChatRender::closeTerminal(int terminalId)
{
    Q_EMIT closeTerminalRequested(terminalId);
}

void AIChatRender::notifyTerminalCreated(int terminalId, const QString& shell)
{
    Q_EMIT terminalCreated(terminalId, shell);
}

void AIChatRender::notifyTerminalOutput(int terminalId, const QString& data)
{
    Q_EMIT terminalOutput(terminalId, data);
}

void AIChatRender::tailBackgroundLog(const QString& logPath, const QString& title)
{
    Q_EMIT tailBackgroundLogRequested(logPath, title);
}

void AIChatRender::setBackgroundManagerProvider(std::function<BackgroundCommandManager*()> provider)
{
    _bgManagerProvider = std::move(provider);
}

QJsonArray AIChatRender::getBackgroundTasks(bool includeTail) const
{
    MV_PROBE_INVOKE_REPLY("getBackgroundTasks");
    auto* mgr = _bgManagerProvider ? _bgManagerProvider() : nullptr;
    QJsonArray r = mgr ? mgr->tasksJson(includeTail) : QJsonArray();
    logBigJsonReply(QStringLiteral("getBackgroundTasks"), r);
    return r;
}

void AIChatRender::killBackgroundTask(const QString& id)
{
    if (auto* mgr = _bgManagerProvider ? _bgManagerProvider() : nullptr)
        mgr->kill(id);
}

int AIChatRender::clearFinishedBackgroundTasks() const
{
    auto* mgr = _bgManagerProvider ? _bgManagerProvider() : nullptr;
    return mgr ? mgr->removeFinished() : 0;
}

// === Git bridge ===
// 所有方法转发到 GitManager（QObject*）。使用 QMetaObject::invokeMethod
// 调用其 Q_INVOKABLE 方法，避免 MarkdownRender 静态依赖 MVAIChat 头文件。
// 写操作/慢查询在 GitManager 侧异步执行并返回 QFuture——QWebChannel 对 QFuture
// 返回值会等到 future 完成才响应前端，转发时原样把 future 递出去即可（本层
// 立即返回，不阻塞 GUI 线程）。_gitSource 缺失时返回「已完成」的 future，
// 未启动的 QFuture 会让前端回调永远悬挂。
void AIChatRender::setGitSource(QObject* source)
{
    if (_gitSource && _gitSource != source)
        disconnect(_gitSource, SIGNAL(gitChanged()), this, SIGNAL(gitUpdated()));
    _gitSource = source;
    if (source) {
        // GitManager::gitChanged() → 推 gitUpdated() 给前端
        connect(source, SIGNAL(gitChanged()), this, SIGNAL(gitUpdated()));
    }
}

QJsonObject AIChatRender::getGitStatus() const
{
    if (!_gitSource) return QJsonObject();
    QJsonObject result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_gitSource), "status",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, result));
    return result;
}

// 提交历史：转发到 GitManager::log()（QFuture 异步），git log 子进程跑在后台线程池。
// 前端仍用「最后一个参数是回调」的用法 —— QWebChannel 对 QFuture 延迟响应，
// future 完成时把值送进同一个回调，调用方式不变。
QFuture<QJsonArray> AIChatRender::getGitLog(int limit) const
{
    QFuture<QJsonArray> result = QtFuture::makeReadyValueFuture(QJsonArray());
    if (!_gitSource) return result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_gitSource), "log",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonArray>, result), Q_ARG(int, limit));
    return result;
}

QFuture<bool> AIChatRender::gitStage(const QString& file)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "stage",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, file));
    return ok;
}

QFuture<bool> AIChatRender::gitUnstage(const QString& file)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "unstage",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, file));
    return ok;
}

QFuture<bool> AIChatRender::gitStageAll()
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "stageAll",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok));
    return ok;
}

QFuture<bool> AIChatRender::gitUnstageAll()
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "unstageAll",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok));
    return ok;
}

QFuture<bool> AIChatRender::gitDiscardFile(const QString& file)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "discardFile",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, file));
    return ok;
}

QFuture<bool> AIChatRender::gitCommit(const QString& message)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "commit",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, message));
    return ok;
}

QFuture<bool> AIChatRender::gitPush()
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "push",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok));
    return ok;
}

QFuture<bool> AIChatRender::gitPull()
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "pull",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok));
    return ok;
}

QFuture<bool> AIChatRender::gitFetch()
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "fetch",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok));
    return ok;
}

QFuture<QJsonObject> AIChatRender::gitBranchesForUi() const
{
    QFuture<QJsonObject> res = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return res;
    QMetaObject::invokeMethod(const_cast<QObject*>(_gitSource), "branchesForUi",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, res));
    return res;
}

QFuture<QJsonObject> AIChatRender::gitSwitchBranch(const QString& name, bool stashFirst)
{
    QFuture<QJsonObject> res = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return res;
    QMetaObject::invokeMethod(_gitSource, "switchBranch",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, res),
        Q_ARG(QString, name), Q_ARG(bool, stashFirst));
    return res;
}

QFuture<QJsonObject> AIChatRender::gitFetchAll()
{
    QFuture<QJsonObject> res = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return res;
    QMetaObject::invokeMethod(_gitSource, "fetchAll",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, res));
    return res;
}

QFuture<QJsonObject> AIChatRender::gitPullCurrent()
{
    QFuture<QJsonObject> res = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return res;
    QMetaObject::invokeMethod(_gitSource, "pullCurrent",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, res));
    return res;
}

QFuture<QJsonObject> AIChatRender::gitListWorktrees() const
{
    QFuture<QJsonObject> res = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return res;
    QMetaObject::invokeMethod(_gitSource, "listWorktrees",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, res));
    return res;
}

QFuture<QJsonObject> AIChatRender::gitCreateWorktree(const QString& baseRef, const QString& newBranch)
{
    QFuture<QJsonObject> res = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return res;
    QMetaObject::invokeMethod(_gitSource, "createWorktree",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, res),
        Q_ARG(QString, baseRef), Q_ARG(QString, newBranch));
    return res;
}

QFuture<QJsonObject> AIChatRender::gitRemoveWorktree(const QString& path, bool force)
{
    QFuture<QJsonObject> res = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return res;
    QMetaObject::invokeMethod(_gitSource, "removeWorktree",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, res),
        Q_ARG(QString, path), Q_ARG(bool, force));
    return res;
}

QFuture<bool> AIChatRender::gitStashPush()
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "stashPush",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok));
    return ok;
}

QFuture<bool> AIChatRender::gitStashPop()
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "stashPop",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok));
    return ok;
}

QFuture<bool> AIChatRender::gitCherryPick(const QString& hash)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "cherryPick",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, hash));
    return ok;
}

QFuture<bool> AIChatRender::gitRebase(const QString& branch)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "rebase",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, branch));
    return ok;
}

QFuture<bool> AIChatRender::gitCheckout(const QString& branch)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "checkoutBranch",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, branch));
    return ok;
}

QFuture<bool> AIChatRender::gitCreateBranch(const QString& name, bool checkout)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "createBranch",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, name), Q_ARG(bool, checkout));
    return ok;
}

QFuture<bool> AIChatRender::gitDeleteBranch(const QString& name, bool force)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "deleteBranch",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, name), Q_ARG(bool, force));
    return ok;
}

QFuture<bool> AIChatRender::gitDeleteRemoteBranch(const QString& name)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "deleteRemoteBranch",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, name));
    return ok;
}

QFuture<bool> AIChatRender::gitPublishBranch(const QString& name)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "publishBranch",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok), Q_ARG(QString, name));
    return ok;
}

QFuture<QJsonObject> AIChatRender::gitCreateRemoteRepo(const QString& provider, const QString& name,
                                                       bool isPrivate, const QString& token)
{
    // 未接 _gitSource 时回一个"已完成"的失败对象：未启动的 QFuture 会让 WebChannel
    // 永远不响应，前端 await 就悬挂在这里。
    QJsonObject unsupported;
    unsupported.insert(QStringLiteral("ok"), false);
    unsupported.insert(QStringLiteral("reason"), QStringLiteral("unsupported"));
    unsupported.insert(QStringLiteral("status"), 0);
    unsupported.insert(QStringLiteral("message"), QStringLiteral("git bridge is not connected"));
    QFuture<QJsonObject> res = QtFuture::makeReadyValueFuture(unsupported);
    if (!_gitSource) return res;
    QMetaObject::invokeMethod(_gitSource, "createRemoteRepo",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, res),
        Q_ARG(QString, provider), Q_ARG(QString, name),
        Q_ARG(bool, isPrivate), Q_ARG(QString, token));
    return res;
}

QFuture<bool> AIChatRender::gitInit(const QString& name, const QString& email)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "initRepo",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok),
        Q_ARG(QString, name), Q_ARG(QString, email));
    return ok;
}

QFuture<bool> AIChatRender::gitClone(const QString& gitUrl, const QString& targetDir)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "cloneRepo",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok),
        Q_ARG(QString, gitUrl), Q_ARG(QString, targetDir));
    return ok;
}

QString AIChatRender::gitCloneProgress() const
{
    if (!_gitSource) return QString();
    QString result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_gitSource), "cloneProgress",
        Qt::DirectConnection, Q_RETURN_ARG(QString, result));
    return result;
}

QFuture<QJsonObject> AIChatRender::gitGetConfig() const
{
    QFuture<QJsonObject> result = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_gitSource), "getGitConfig",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, result));
    return result;
}

QFuture<bool> AIChatRender::gitSetConfig(const QString& name, const QString& email)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "setGitConfig",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok),
        Q_ARG(QString, name), Q_ARG(QString, email));
    return ok;
}

QFuture<QString> AIChatRender::gitGetRemote() const
{
    QFuture<QString> result = QtFuture::makeReadyValueFuture(QString());
    if (!_gitSource) return result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_gitSource), "getGitRemote",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QString>, result));
    return result;
}

QFuture<bool> AIChatRender::gitSetRemote(const QString& url)
{
    QFuture<bool> ok = QtFuture::makeReadyValueFuture(false);
    if (!_gitSource) return ok;
    QMetaObject::invokeMethod(_gitSource, "setGitRemote",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<bool>, ok),
        Q_ARG(QString, url));
    return ok;
}

// isGitRepo 已删除：它在 GUI 线程跑 'git rev-parse' 子进程，且无任何调用方（死代码）。
// 前端判断仓库身份走 getGitStatus（后台重建 + isRepo 字段）。

QFuture<QJsonObject> AIChatRender::getGitFileDiff(const QString& file) const
{
    QFuture<QJsonObject> result = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_gitSource) return result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_gitSource), "fileDiff",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, result), Q_ARG(QString, file));
    return result;
}

QString AIChatRender::gitLastError() const
{
    if (!_gitSource) return QString();
    QString result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_gitSource), "lastError",
        Qt::DirectConnection, Q_RETURN_ARG(QString, result));
    return result;
}

// === SSH 远程工程 bridge ===
// 转发到 SshProjectManager。同步的那几个（配置 CRUD、连接状态查询）读的是本地
// JSON 和 atomic 标志，GUI 线程上直接做完就返回；凡是要碰网络的都是 QFuture，
// 本层只负责把 future 原样递出去 —— 派发即返回，等待发生在管理器的工作线程里。
void AIChatRender::setSshSource(QObject* source)
{
    if (_sshSource && _sshSource != source)
        disconnect(_sshSource, SIGNAL(endpointLost(QString)), this, SIGNAL(sshEndpointLost(QString)));
    _sshSource = source;
    if (source) {
        connect(source, SIGNAL(endpointLost(QString)), this, SIGNAL(sshEndpointLost(QString)));
    }
}

void AIChatRender::notifySshConnectionsUpdated()
{
    Q_EMIT sshConnectionsChanged();
}

QJsonArray AIChatRender::sshListProfiles() const
{
    if (!_sshSource) return QJsonArray();
    QJsonArray result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_sshSource), "listProfiles",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonArray, result));
    return result;
}

QJsonObject AIChatRender::sshSaveProfile(const QString& profileJson)
{
    if (!_sshSource) return QJsonObject();
    const QJsonDocument doc = QJsonDocument::fromJson(profileJson.toUtf8());
    if (!doc.isObject()) {
        QJsonObject bad;
        bad[QStringLiteral("ok")] = false;
        bad[QStringLiteral("message")] = QStringLiteral("连接配置不是合法的 JSON 对象");
        return bad;
    }
    QJsonObject result;
    const QJsonObject profile = doc.object();
    QMetaObject::invokeMethod(const_cast<QObject*>(_sshSource), "saveProfile",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, result), Q_ARG(QJsonObject, profile));
    return result;
}

QJsonObject AIChatRender::sshRemoveProfile(const QString& profileId)
{
    if (!_sshSource) return QJsonObject();
    QJsonObject result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_sshSource), "removeProfile",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, result), Q_ARG(QString, profileId));
    return result;
}

QJsonObject AIChatRender::sshConnections() const
{
    if (!_sshSource) return QJsonObject();
    QJsonObject result;
    QMetaObject::invokeMethod(const_cast<QObject*>(_sshSource), "connections",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, result));
    return result;
}

QFuture<QJsonObject> AIChatRender::sshConnectHost(const QString& profileId)
{
    QFuture<QJsonObject> result = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_sshSource) return result;
    QMetaObject::invokeMethod(_sshSource, "connectHost",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, result), Q_ARG(QString, profileId));
    return result;
}

QFuture<QJsonObject> AIChatRender::sshTrustHostKey(const QString& profileId, const QString& fingerprint)
{
    QFuture<QJsonObject> result = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_sshSource) return result;
    QMetaObject::invokeMethod(_sshSource, "trustHostKey",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, result),
        Q_ARG(QString, profileId), Q_ARG(QString, fingerprint));
    return result;
}

QFuture<QJsonObject> AIChatRender::sshListDir(const QString& profileId, const QString& path)
{
    QFuture<QJsonObject> result = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_sshSource) return result;
    QMetaObject::invokeMethod(_sshSource, "listDir",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, result),
        Q_ARG(QString, profileId), Q_ARG(QString, path));
    return result;
}

QFuture<QJsonObject> AIChatRender::sshOpenProject(const QString& profileId, const QString& remotePath)
{
    QFuture<QJsonObject> result = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_sshSource) return result;
    QMetaObject::invokeMethod(_sshSource, "openProject",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, result),
        Q_ARG(QString, profileId), Q_ARG(QString, remotePath));
    return result;
}

QFuture<QJsonObject> AIChatRender::sshOpenProjectUri(const QString& uri)
{
    QFuture<QJsonObject> result = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_sshSource) return result;
    QMetaObject::invokeMethod(_sshSource, "openProjectUri",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, result), Q_ARG(QString, uri));
    return result;
}

QFuture<QJsonObject> AIChatRender::sshDisconnectHost(const QString& profileId)
{
    QFuture<QJsonObject> result = QtFuture::makeReadyValueFuture(QJsonObject());
    if (!_sshSource) return result;
    QMetaObject::invokeMethod(_sshSource, "disconnectHost",
        Qt::DirectConnection, Q_RETURN_ARG(QFuture<QJsonObject>, result), Q_ARG(QString, profileId));
    return result;
}

void AIChatRender::notifySkillListUpdated()
{
    Q_EMIT skillListUpdated();
}

void AIChatRender::notifyMCPListUpdated()
{
    Q_EMIT mcpListUpdated();
}

void AIChatRender::focusWindow()
{
    Q_EMIT focusWindowRequested();
}

void AIChatRender::openUrl(const QString& url)
{
    Q_EMIT openUrlRequested(url);
}

void AIChatRender::showNotification(const QString& title, const QString& body)
{
    // Frontend-initiated notifications (reply finished / pending confirmation) have no
    // "which conversation" semantics: the user is looking at this page already, so a click
    // only needs to raise the window.
    Q_EMIT showNotificationRequested(title, body, QString());
}

void AIChatRender::showNotificationAt(const QString& title, const QString& body,
                                      const QString& targetChatFile)
{
    Q_EMIT showNotificationRequested(title, body, targetChatFile);
}

void AIChatRender::toggleDevTools()
{
    Q_EMIT toggleDevToolsRequested();
}

// ── 搜索功能 ──
void AIChatRender::search(const QString& query, int maxResults)
{
    const QString projectDir = _cachedConfig.value(QStringLiteral("projectDir")).toString();
    const QString chatDir = _chatDirectory;
    auto chatSearch = _chatSearchProvider;
    AIChatRender* self = this;
    auto* task = QRunnable::create([self, query, maxResults, projectDir, chatDir, chatSearch]() {
        const QJsonObject result = AIChatRender::searchSync(query, maxResults, projectDir, chatDir, chatSearch);
        const QString json = QString::fromUtf8(QJsonDocument(result).toJson(QJsonDocument::Compact));
        QMetaObject::invokeMethod(self, [self, query, json]() {
            Q_EMIT self->searchResultsReady(query, json);
        }, Qt::QueuedConnection);
    });
    QThreadPool::globalInstance()->start(task);
}

QJsonObject AIChatRender::searchSync(const QString& query, int maxResults,
                                     const QString& projectDir, const QString& chatDir,
                                     const std::function<QJsonArray(const QString&, int)>& chatSearch)
{
    QJsonObject result;
    QJsonArray chatResults;
    QJsonArray fileResults;

    QString trimmed = query.trimmed();
    if (trimmed.isEmpty() || trimmed.length() < 1) {
        result[QStringLiteral("chats")] = chatResults;
        result[QStringLiteral("files")] = fileResults;
        return result;
    }

    const int maxChatResults = qMax(1, maxResults / 2);
    const int maxFileResults = maxResults - maxChatResults;

    // 1. 搜索所有已保存的聊天记录文件
    {
        QString searchChatDir = chatDir;
        if (searchChatDir.isEmpty()) {
            searchChatDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/chats");
        }

        if (chatSearch) {
            // 会话库由宿主注入：新会话只存库，磁盘上没有可扫的 chat_*.json
            chatResults = chatSearch(trimmed, maxChatResults);
        } else if (!searchChatDir.isEmpty() && QDir(searchChatDir).exists()) {
        int chatFileCount = 0;
        int totalMatchCount = 0;

        // 遍历所有子目录中的 chat_*.json 文件
        QDirIterator it(searchChatDir, {QStringLiteral("chat_*.json")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext() && chatFileCount < maxChatResults) {
            it.next();
            QString filePath = it.filePath();

            QFile f(filePath);
            if (!f.open(QIODevice::ReadOnly)) continue;

            QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
            f.close();
            if (!doc.isObject()) continue;

            QJsonObject obj = doc.object();
            QString chatTitle = obj[QStringLiteral("title")].toString();

            // 从 messages 数组中搜索
            QJsonArray messages = obj[QStringLiteral("messages")].toArray();
            if (messages.isEmpty()) continue;

            // 收集该文件中的匹配
            struct MsgMatch {
                int msgIdx;
                int lineIdx;
                QString lineText;
                int column;
                QString role;
                QString preview;
            };
            QList<MsgMatch> fileMatches;

            for (int mi = 0; mi < messages.size(); ++mi) {
                QJsonObject msg = messages[mi].toObject();
                QString role = msg[QStringLiteral("role")].toString();
                // 跳过 tool 消息（前端 adaptMessages 会合并到 assistant，没有独立 DOM 元素）
                if (role == QStringLiteral("tool")) continue;
                QString content;

                QJsonValue contentVal = msg[QStringLiteral("content")];
                if (contentVal.isString()) {
                    content = contentVal.toString();
                } else if (contentVal.isArray()) {
                    for (const auto& block : contentVal.toArray()) {
                        QJsonObject b = block.toObject();
                        if (b[QStringLiteral("type")].toString() == QStringLiteral("text")) {
                            content += b[QStringLiteral("text")].toString() + QStringLiteral("\n");
                        }
                    }
                }

                if (content.isEmpty()) continue;

                QStringList lines = content.split(QRegularExpression(QStringLiteral("\\r?\\n")));
                for (int li = 0; li < lines.size(); ++li) {
                    const QString& line = lines[li];
                    if (line.contains(trimmed, Qt::CaseInsensitive)) {
                        MsgMatch mm;
                        mm.msgIdx = mi;
                        mm.lineIdx = li;
                        mm.lineText = line.trimmed().left(200);
                        mm.column = line.indexOf(trimmed, 0, Qt::CaseInsensitive);
                        mm.role = role;
                        mm.preview = content.left(300).trimmed();
                        if (content.length() > 300) mm.preview += QStringLiteral("...");
                        fileMatches.append(mm);
                        ++totalMatchCount;

                        if (fileMatches.size() >= 3) break; // 每个文件最多 3 个匹配
                    }
                }
                if (fileMatches.size() >= 3) break;
            }

            if (!fileMatches.isEmpty()) {
                QJsonObject chatMatch;
                chatMatch[QStringLiteral("chatFilePath")] = filePath;
                chatMatch[QStringLiteral("title")] = chatTitle;
                chatMatch[QStringLiteral("fileName")] = QFileInfo(filePath).fileName();
                // 工程显示名回落到目录名（会话库的工程名由宿主 provider 提供）
                const QString parentDir = QFileInfo(filePath).absolutePath();
                const QString displayProjectName = QDir(parentDir).dirName();
                chatMatch[QStringLiteral("projectDirName")] = displayProjectName;

                QJsonArray matchesArr;
                for (const auto& mm : fileMatches) {
                    QJsonObject m;
                    m[QStringLiteral("messageIndex")] = mm.msgIdx;
                    m[QStringLiteral("line")] = mm.lineIdx;
                    m[QStringLiteral("text")] = mm.lineText;
                    m[QStringLiteral("column")] = mm.column;
                    m[QStringLiteral("role")] = mm.role;
                    m[QStringLiteral("preview")] = mm.preview;
                    matchesArr.append(m);
                }
                chatMatch[QStringLiteral("matches")] = matchesArr;
                chatResults.append(chatMatch);
                ++chatFileCount;
            }
        }
        }
    }

    // 2. 搜索项目文件（使用 ripgrep）
    if (!projectDir.isEmpty() && QDir(projectDir).exists()) {
        // 2a. 使用 rg 搜索文件内容
        QProcess rgProc;
        QStringList rgArgs;
        rgArgs << QStringLiteral("--json")
               << QStringLiteral("-i")
               << QStringLiteral("--max-count=3")
               << QStringLiteral("--context=0")
               << QStringLiteral("--no-heading")
               << QStringLiteral("-g")
               << QStringLiteral("!.git")
               << trimmed
               << projectDir;

        rgProc.start(QStringLiteral("rg"), rgArgs);
        QJsonObject fileMatchMap; // filePath -> QJsonObject

        if (rgProc.waitForFinished(15000)) {
            QByteArray output = rgProc.readAllStandardOutput();
            QList<QByteArray> lines = output.split('\n');
            for (const QByteArray& lineData : lines) {
                if (lineData.trimmed().isEmpty()) continue;

                QJsonParseError err;
                QJsonDocument doc = QJsonDocument::fromJson(lineData, &err);
                if (err.error != QJsonParseError::NoError) continue;

                QJsonObject obj = doc.object();
                QString type = obj[QStringLiteral("type")].toString();
                if (type != QStringLiteral("match")) continue;

                QJsonObject data = obj[QStringLiteral("data")].toObject();
                QString path = data[QStringLiteral("path")].toObject()[QStringLiteral("text")].toString();
                if (path.isEmpty()) continue;

                // 确保路径字段完整
                if (!QDir::isAbsolutePath(path)) {
                    path = projectDir + QStringLiteral("/") + path;
                }

                QJsonObject submatches = data[QStringLiteral("submatches")].toArray().first().toObject();
                int lineNumber = data[QStringLiteral("line_number")].toInt();
                QString lineText = data[QStringLiteral("lines")].toObject()[QStringLiteral("text")].toString().trimmed();

                if (!fileMatchMap.contains(path)) {
                    // 文件条目在下面统一添加，避免文件数超限
                    QJsonObject fileEntry;
                    fileEntry[QStringLiteral("filePath")] = path;
                    fileEntry[QStringLiteral("fileName")] = QFileInfo(path).fileName();
                    fileEntry[QStringLiteral("matches")] = QJsonArray();
                    fileEntry[QStringLiteral("matchCount")] = 0;
                    fileMatchMap[path] = fileEntry;
                }

                QJsonObject fileEntry = fileMatchMap[path].toObject();
                QJsonArray matches = fileEntry[QStringLiteral("matches")].toArray();
                int mcount = fileEntry[QStringLiteral("matchCount")].toInt();

                if (mcount < 3 && matches.size() < maxFileResults) {
                    QJsonObject match;
                    match[QStringLiteral("line")] = lineNumber;
                    match[QStringLiteral("text")] = lineText.left(200);
                    match[QStringLiteral("column")] = submatches[QStringLiteral("start")].toInt();
                    matches.append(match);
                    fileEntry[QStringLiteral("matches")] = matches;
                    fileEntry[QStringLiteral("matchCount")] = mcount + 1;
                    fileMatchMap[path] = fileEntry;
                }
            }
        }

        // 2b. 使用 rg --files 搜索文件名
        QProcess rgFilesProc;
        QStringList rgFilesArgs;
        rgFilesArgs << QStringLiteral("--files")
                    << projectDir
                    << QStringLiteral("--iglob")
                    << QStringLiteral("*") + trimmed + QStringLiteral("*");

        rgFilesProc.start(QStringLiteral("rg"), rgFilesArgs);
        if (rgFilesProc.waitForFinished(10000)) {
            QByteArray output = rgFilesProc.readAllStandardOutput();
            QList<QByteArray> fileLines = output.split('\n');
            for (const QByteArray& fileLine : fileLines) {
                QString filePath = QString::fromUtf8(fileLine).trimmed();
                if (filePath.isEmpty()) continue;

                // 确保路径是绝对的
                if (!QDir::isAbsolutePath(filePath)) {
                    filePath = projectDir + QStringLiteral("/") + filePath;
                }
                filePath = QDir::cleanPath(filePath);

                // 跳过 .git 目录
                if (filePath.contains(QStringLiteral("/.git/"))) continue;

                if (!fileMatchMap.contains(filePath)) {
                    QJsonObject fileEntry;
                    fileEntry[QStringLiteral("filePath")] = filePath;
                    fileEntry[QStringLiteral("fileName")] = QFileInfo(filePath).fileName();
                    fileEntry[QStringLiteral("matches")] = QJsonArray();
                    fileEntry[QStringLiteral("matchCount")] = 0;
                    fileEntry[QStringLiteral("nameMatch")] = true;
                    fileMatchMap[filePath] = fileEntry;
                }
            }
        }

        // 转换到数组并限制数量
        int fileCount = 0;
        for (auto it = fileMatchMap.constBegin(); it != fileMatchMap.constEnd() && fileCount < maxFileResults; ++it, ++fileCount) {
            fileResults.append(it.value());
        }
    }

    result[QStringLiteral("chats")] = chatResults;
    result[QStringLiteral("files")] = fileResults;
    return result;
}
