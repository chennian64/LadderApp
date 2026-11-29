#ifndef SCHEDULEDTASKMANAGER_H
#define SCHEDULEDTASKMANAGER_H

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include <functional>
#include "MVAIChat_global.h"

/// 定时任务。rule 支持四种格式（MVP 后扩展）：
///   once   "<yyyy-MM-dd HH:mm>" — 一次性，到点触发后自动禁用
///   daily  "<HH:mm>"            — 每天定时
///   interval "<N>m|<N>h"        — 相对间隔（分钟/小时），自上次触发起算
///   cron   "<min> <hour> <dom> <month> <dow>" — 完整 cron（* 通配，dow 0=周日，
///           dom 与 dow 均有限制时按标准 cron 取 OR）
/// ceiling: cron 不支持步进/逗号/范围语法（"*/5"、"0,30"、"1-5"）；需要时在
///          computeCronNext 扩展解析即可。
struct MVAICHAT_EXPORT ScheduledTask
{
    QString id;
    QString name;
    bool enabled{true};
    QString rule;
    QString prompt;          // 到点自动提交给 agent 的提示词
    QString projectDir;      // 目标工程；触发时活动工程必须匹配，否则跳过
    QString model;           // 空 = 用会话默认
    QString agent;           // 空 = 用会话默认
    QString thinkingMode;    // 空 = 用会话默认
    bool autoConfirm{false}; // 兼容旧数据：视为 always_allow_session
    QString autoAllow;       // 权限：空/prompt/allow_non_system/always_allow_session/read_only
    QString questionAnswer;  // 自动放行时 question 的预设答案；空 = 取第一个选项
    qint64 lastRunAt{0};     // epoch 秒
    qint64 nextRunAt{0};     // epoch 秒，0 = 无后续触发
    QString status;          // idle | running | completed | skipped
    QJsonArray runs;         // 结构化历史：[{time,status,chatFile,note}]

    QJsonObject toJson() const;
    void fromJson(const QJsonObject& o);
};

/// 定时任务调度器（单例）。UI 线程 1s tick，到点回调触发 handler。
/// handler 由 AIChatDialog 注册，负责把 prompt 投递到后台会话执行。
class MVAICHAT_EXPORT ScheduledTaskManager : public QObject
{
    Q_OBJECT
public:
    static ScheduledTaskManager* self();
    void start();   // 启动 tick（需事件循环运行中；showDialog 的 exec 期间调用）
    void load();
    void save();

    QList<ScheduledTask> tasks() const { return _tasks; }
    QString addTask(const ScheduledTask& t);         // 返回生成的 id
    bool removeTask(const QString& id);
    bool updateTask(const ScheduledTask& t);
    bool setEnabled(const QString& id, bool v);

    /// 到点触发回调，由宿主（AIChatDialog）注册。
    void setTriggerHandler(std::function<void(const ScheduledTask&)> h) { _handler = std::move(h); }

    // ── QWebChannel 桥接接口（供 AIChatRender 转发；与前端 JSON 约定一致） ──
    Q_INVOKABLE QJsonArray scheduledTasksJson() const;
    Q_INVOKABLE bool addTaskJson(const QJsonObject& o);   // o.id 命中则更新，否则新增
    Q_INVOKABLE bool removeTaskJson(const QString& id);
    Q_INVOKABLE bool setTaskEnabledJson(const QString& id, bool v);
    /// 记录一次任务运行结果（由 AIChatDialog 在触发/完成/跳过时调用）。
    Q_INVOKABLE void recordRunJson(const QString& id, const QString& status,
                                   const QString& chatFile = QString(), const QString& note = QString());

    /// 计算 rule 的下一次触发时间（epoch 秒）。once 且时间已过返回 0（不会再次触发）。
    static qint64 computeNextRun(const ScheduledTask& t, qint64 now, qint64 lastRunAt);

Q_SIGNALS:
    void taskListUpdated();

private:
    ScheduledTaskManager(QObject* parent = nullptr);
    ~ScheduledTaskManager() override;
    void tick();
    void runSelfCheck();          // 最小自检：验证三种 rule 的 computeNextRun
    QString configPath() const;

    QTimer* _timer{nullptr};
    QList<ScheduledTask> _tasks;
    std::function<void(const ScheduledTask&)> _handler;
    bool _loaded{false};
};

#endif // SCHEDULEDTASKMANAGER_H