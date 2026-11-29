#ifndef HOOKMANAGER_H
#define HOOKMANAGER_H

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QList>
#include "MVAIChat_global.h"

/// 本地 Hooks 管理器（参考 Codex hooks）：事件发生时执行用户配置的本地命令，
/// 通过 stdin 传入 JSON 事件数据。通知型 hooks——不阻断主流程、退出码仅记录日志。
///
/// 事件（snake_case，与 Codex 风格一致）：
///   user_prompt.submit             用户提交消息
///   session.created                新会话首次落盘
///   assistant_message.completed    AI 文本回复落盘（工具前奏轮 tool_followup=true）
///   tool_use.post                  一轮工具调用完成（payload.data.tools 数组）
///   stream.error                   流式最终失败（自动重试中不触发）
///   recording.started              宏录制开始
///   recording.stopped              宏录制停止（data 含 tool_call_count）
///   skill.created                  录制宏生成技能成功
class MVAICHAT_EXPORT HookManager : public QObject
{
    Q_OBJECT
public:
    struct HookDef {
        QString id;
        QString name;
        QString event;
        QString command;
        bool enabled{true};
        QJsonObject toJson() const;
        static HookDef fromJson(const QJsonObject& obj);
    };

    explicit HookManager(QObject* parent = nullptr);
    ~HookManager() override;

    /// 事件分发：异步启动所有匹配的启用 hook（fire-and-forget）
    void notify(const QString& event, const QJsonObject& data);
    void notify(const QString& event) { notify(event, QJsonObject()); }

    Q_INVOKABLE QJsonArray hooksJson() const;
    Q_INVOKABLE bool addOrUpdateSimple(const QJsonObject& def);
    Q_INVOKABLE bool remove(const QString& id);
    Q_INVOKABLE bool setEnabled(const QString& id, bool enabled);
    /// 发送测试事件（event=hook 配置的事件，data 标记 test=true）
    Q_INVOKABLE bool testHook(const QString& id);

Q_SIGNALS:
    void hookListChanged();

private:
    void loadPersisted();
    void persist();
    QString resolvePersistPath() const;
    void runHook(const HookDef& hook, const QJsonObject& payload);
    static QString makeId();

    QList<HookDef> m_hooks;
    QString m_persistDir;
};

#endif // HOOKMANAGER_H
