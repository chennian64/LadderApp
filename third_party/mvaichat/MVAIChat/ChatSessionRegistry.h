#ifndef CHATSESSIONREGISTRY_H
#define CHATSESSIONREGISTRY_H
#include <QObject>
#include <QMap>
#include <QList>
#include "MVAIChat_global.h"

class ChatSession;

/// 单工程内的会话注册表：管理该工程下所有 ChatSession，跟踪 active 会话。
class MVAICHAT_EXPORT ChatSessionRegistry : public QObject
{
    Q_OBJECT
public:
    explicit ChatSessionRegistry(QObject* parent = nullptr);

    ChatSession* createSession();
    /// 建会话并绑定 bot 身份（Personal Agent · Phase 0）。botId 空 = 不绑定（普通任务，
    /// 老行为）。无参重载同样不绑定：bot 只由显式入口（侧栏 Bot 按钮/选择器）绑定，
    /// 普通新建与 Bot 会话严格隔离，互不影响。
    ChatSession* createSession(const QString& botId);
    /// 辅助对话（右侧面板）：同一工程可同时开多个，只活在内存里（见 ChatSession::isEphemeral）。
    /// 刻意**不激活** —— 辅助对话在右侧面板里独立渲染，若在这里 setActiveSession，
    /// 中间主聊天区会被顶成辅助会话。
    ChatSession* createEphemeralSession();
    ChatSession* openSession(const QString& file);
    ChatSession* session(const QString& id) const;
    QList<ChatSession*> sessions() const;
    void closeSession(const QString& id);
    void closeAll();

    ChatSession* activeSession() const;
    void setActiveSession(const QString& id);

Q_SIGNALS:
    void sessionCreated(const QString& id);
    void sessionClosed(const QString& id);
    void activeSessionChanged(const QString& id);

private:
    QMap<QString, ChatSession*> _sessions;
    QString _activeId;
    // 会话 id 计数在 .cpp 里进程级共享（见 nextSessionSeq）：registry 每工程一份实例，
    // 实例成员计数会让不同工程的会话撞同一个 "sess_N"，而后台任务归属（日志目录名 +
    // BackgroundTaskWatcher 注册表）是全局按 id 认领的 —— 撞号 = 完成通知投错会话。
};
#endif // CHATSESSIONREGISTRY_H