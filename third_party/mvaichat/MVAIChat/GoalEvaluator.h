#ifndef GOALEVALUATOR_H
#define GOALEVALUATOR_H

#include <QObject>
#include <QString>
#include <QJsonArray>
#include <QPointer>
#include <functional>
#include "MVAIChat_global.h"

class SubagentSession;

/// Goal 模式独立评估器：用一个独立（通常更小、更快）的模型在每轮流式结束后
/// 判定目标是否达成，复刻 Claude Code / Codex 的「执行模型 + 评估模型分离」架构。
///
/// 内部使用 SubagentSession 进行 API 通信和流式输出，复用子代理基础设施。
/// 评估器只读对话证据，不调用任何工具——判定只基于 AI 已在对话中呈现的内容。
class MVAICHAT_EXPORT GoalEvaluator : public QObject
{
    Q_OBJECT
public:
    /// 评估裁决
    enum class Verdict {
        Continue,   // 目标未达成，继续推进
        Done,       // 目标达成
        Blocked     // 目标受阻，无法继续
    };
    Q_ENUM(Verdict)

    /// 子代理会话工厂：AIChatDialog 注入，用于创建配置好的 SubagentSession。
    /// 参数：agentName, prompt（goal+transcript）, 返回创建的 SubagentSession 指针。
    using SessionFactory = std::function<SubagentSession*(
        const QString& agentName, const QString& prompt)>;

    explicit GoalEvaluator(QObject* parent = nullptr);
    ~GoalEvaluator() override;

    /// 设置子代理会话工厂。必须在首次 evaluate() 之前调用。
    void setSessionFactory(SessionFactory factory);

    /// 评估器工厂是否已注入（仅表示可以创建 SubagentSession，不代表已为
    /// "goal-evaluator" 指定模型）。是否启用独立评估由调用方根据用户配置决定，
    /// 未配置模型时应回退主 AI 的 <goal-complete>/<goal-blocked> 自报标记。
    bool isConfigured() const;

    /// 是否有进行中的请求
    bool isBusy() const;

    /// 取消当前请求（若有）。会触发 failed(reqId, "aborted") 信号。
    void cancel();

    /// 发起一次评估请求。
    /// @param requestId 调用方提供，在结果信号中原样回传，便于区分请求批次。
    /// @param goal      当前追求的目标描述。
    /// @param transcript 最近若干轮对话的纯文本摘要（user/assistant），评估器据此判断。
    void evaluate(const QString& requestId, const QString& goal, const QString& transcript);

Q_SIGNALS:
    /// 评估成功完成。reason 为评估模型给出的简短理由（可能为空）。
    void finished(const QString& requestId, GoalEvaluator::Verdict verdict, const QString& reason);
    /// 评估失败（网络错误、超时、解析错误、用户取消）。调用方应回退到保守策略。
    void failed(const QString& requestId, const QString& errorMessage);

private:
    QString buildUserPrompt(const QString& goal, const QString& transcript) const;
    static Verdict parseVerdict(const QString& text, QString& outReason);

public:
    /// 评估系统提示词（公开静态，供 AIChatDialog 构建 SubagentSession 时注入）
    static QString buildSystemPrompt();

    /// 内部子代理会话创建和信号连接
    void startSession(const QString& requestId, const QString& goal, const QString& transcript);
    void onSessionFinished(const QString& result, const QString& status);

    SessionFactory _sessionFactory;
    SubagentSession* _session{nullptr};
    QString _currentRequestId;
    QString _currentGoal;       // 缓存当前目标，用于重入/取消时的信号
};

#endif // GOALEVALUATOR_H
