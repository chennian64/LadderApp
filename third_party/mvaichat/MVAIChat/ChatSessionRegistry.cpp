#include "ChatSessionRegistry.h"
#include "ChatSession.h"

namespace {
// 进程级会话 id 计数：sess_N 会成为后台任务的归属键（bgSessionDir 日志目录名 +
// BackgroundTaskWatcher 全局注册表），必须全进程唯一。registry 是 per-project 的
// （ProjectContainer 每工程一份实例），实例成员计数会让不同工程的第一个会话都叫
// "sess_1" —— watcher 的 QHash 按 id insert 覆盖，A 工程发起的后台任务完成时通知
// 会投给 B 工程同号的会话（实例 bug：通知落进一个新建空会话，被自动命名
// "[后台任务完成]"并盲跑几十条工具调用）。会话创建只在 GUI 线程，无需加锁。
int nextSessionSeq()
{
    static int seq = 0;
    return ++seq;
}
} // namespace

ChatSessionRegistry::ChatSessionRegistry(QObject* parent)
    : QObject(parent)
{
}

ChatSession* ChatSessionRegistry::createSession()
{
    // 普通新建 = 不绑 bot（老行为）。bot 绑定只发生在显式入口：侧栏「Bot」按钮 /
    // bot 选择器走 createSession(botId)。默认 bot 不暗中接管普通会话 —— 两类任务
    // （模型/技能集/身份层/记忆域）严格隔离。
    return createSession(QString());
}

ChatSession* ChatSessionRegistry::createSession(const QString& botId)
{
    QString id = QStringLiteral("sess_%1").arg(nextSessionSeq());
    auto* s = new ChatSession(id, this);
    if (!botId.isEmpty()) s->setBotId(botId);
    _sessions.insert(id, s);
    if (_activeId.isEmpty()) setActiveSession(id);
    Q_EMIT sessionCreated(id);
    return s;
}

ChatSession* ChatSessionRegistry::createEphemeralSession()
{
    // 不走 createSession()：那个在 _activeId 为空时会自动激活新会话。辅助对话
    // 绝不能成为活动会话（否则主聊天区的内容被它顶掉），所以这里自己插表。
    QString id = QStringLiteral("sess_%1").arg(nextSessionSeq());
    auto* s = new ChatSession(id, this);
    s->setEphemeral(true);
    _sessions.insert(id, s);
    Q_EMIT sessionCreated(id);
    return s;
}

ChatSession* ChatSessionRegistry::openSession(const QString& file)
{
    // 已打开同一文件的会话则直接激活
    for (auto* s : _sessions) {
        if (s->chatFile() == file) {
            setActiveSession(s->id());
            return s;
        }
    }
    auto* s = createSession();
    s->loadChat(file);
    return s;
}

ChatSession* ChatSessionRegistry::session(const QString& id) const
{
    return _sessions.value(id, nullptr);
}

QList<ChatSession*> ChatSessionRegistry::sessions() const
{
    return _sessions.values();
}

void ChatSessionRegistry::closeSession(const QString& id)
{
    auto* s = _sessions.take(id);
    if (!s) return;
    if (_activeId == id) {
        _activeId.clear();
        if (!_sessions.isEmpty())
            setActiveSession(_sessions.firstKey());
    }
    s->aiStop();
    s->deleteLater();
    Q_EMIT sessionClosed(id);
}

void ChatSessionRegistry::closeAll()
{
    for (auto* s : _sessions.values())
        s->aiStop();
    for (auto* s : _sessions.values())
        s->deleteLater();
    _sessions.clear();
    _activeId.clear();
}

ChatSession* ChatSessionRegistry::activeSession() const
{
    return _sessions.value(_activeId, nullptr);
}

void ChatSessionRegistry::setActiveSession(const QString& id)
{
    if (_activeId == id) return;
    _activeId = id;
    Q_EMIT activeSessionChanged(id);
}