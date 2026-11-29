#ifndef SPECWORKFLOWCONTROLLER_H
#define SPECWORKFLOWCONTROLLER_H

#include <QObject>
#include <QString>
#include <QJsonArray>
#include <QDir>
#include "MVAIChat_global.h"

class AIChatManager;
class AgentRegistry;

/// Spec 工作流控制器：管理 spec → design → task → execute 四步流程。
///
/// 职责：
///   - 维护步骤状态、目录、审批
///   - 构建各步骤 prompt
///   - 解析子智能体结果提取 spec 目录
///   - 处理用户审批/修订
///
/// 不直接操作 UI/网络，通过信号通知宿主执行实际操作。
class MVAICHAT_EXPORT SpecWorkflowController : public QObject
{
    Q_OBJECT
public:
    explicit SpecWorkflowController(AIChatManager* mgr, AgentRegistry* registry,
                                    QObject* parent = nullptr);

    /// 工作流是否进行中（step 1~4）
    bool isActive() const { return _specStep > 0 && _specStep <= 4; }

    /// 当前步骤（0=未激活, 1~4）
    int currentStep() const { return _specStep; }

    /// 启动工作流（step=1）
    void start(const QString& input, const QString& projectDir);

    /// 处理子智能体结果（step1 中提取 spec 目录）
    void handleSubagentResult(const QString& agentName, const QString& result,
                              const QString& errorStr, const QJsonArray& displayHistory);

    /// 处理用户审批回答
    void handleApproval(const QString& answer);

    /// 重置状态
    void reset();

Q_SIGNALS:
    /// 步骤开始，宿主应将 prompt 追加到聊天并启动流式处理
    void stepStarted(int step, const QString& prompt, const QString& stepInput);

    /// 工作流完成（step 4 审批通过）
    void workflowCompleted();

private:
    /// 推进到下一步
    void advanceStep();

    /// 用修订内容重新执行当前步骤
    void reviseStep(const QString& revision);

    /// 构建步骤 prompt
    QString buildStepPrompt(int step, const QString& input) const;

    /// 获取项目目录
    QString projectDir() const { return _projectDir; }

    AIChatManager* _chatManager{nullptr};
    AgentRegistry* _agentRegistry{nullptr};
    QString _projectDir{};
    int _specStep{0};
    QString _specInput{};
    QString _specDir{};
    bool _specStepApproved{false};
};

#endif // SPECWORKFLOWCONTROLLER_H
