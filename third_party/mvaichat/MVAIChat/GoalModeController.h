#ifndef GOALMODECONTROLLER_H
#define GOALMODECONTROLLER_H

#include <QObject>
#include <QString>
#include "MVAIChat_global.h"

/// Goal 模式控制器：轻量自治循环状态机，复刻 Codex /goal 语义。
///
/// 与 SpecWorkflowController 的多步固定流程不同，Goal 模式只有一个持续
/// 追求的目标：每轮流式结束后由宿主调用 evaluateTurn() 判定是否继续。
/// 目标常驻于初始 user 消息 + 每轮「继续」提示词重述；本控制器不操作 UI
/// 与网络，仅维护状态、解析完成标记、构建提示词，通过信号通知宿主。
///
/// 生命周期：Clarifying（第 0 步，向用户确认验收标准）→ Pursuing（自主推进）
/// 验收标准由澄清轮输出 <goal-criteria>…</goal-criteria>，宿主解析后经
/// applyCriteria() 存入，此后每轮提示词都会带上它 —— 这也是评估器判定完成的依据。
///
/// 停止条件：
///   - 未配置独立评估器时：AI 在回复中输出 <goal-complete>（Completed，自报模式）
///   - AI 输出 <goal-blocked>（Blocked，对应 Codex blocked；两种模式都生效）
///   - 达到迭代上限 maxIterations（防 token 失控）
///   - 用户执行 pause/resume/clear
///   - 配置独立评估器时：<goal-complete> 被忽略，完成只能由评估器裁决（applyExternalVerdict）
class MVAICHAT_EXPORT GoalModeController : public QObject
{
    Q_OBJECT
public:
    /// 生命周期状态
    enum class State {
        Idle,       // 未激活
        Clarifying, // 第 0 步：向用户确认验收标准，尚未开始推进
        Pursuing,   // 正在自主追求目标
        Paused,     // 用户暂停（保留状态）
        Completed,  // AI 自报完成
        Blocked     // AI 自报阻塞
    };
    Q_ENUM(State)

    /// 单轮评估结果
    enum class TurnOutcome {
        Idle,               // 控制器未激活，宿主无需处理
        Continue,           // 注入「继续」提示词并重新开流
        Completed,          // 目标达成，停止循环
        Blocked,            // 目标阻塞，停止循环
        MaxIterationsReached,// 达到迭代上限，停止循环
        Pending             // 已委托独立评估器异步裁决，宿主应等待 applyExternalVerdict()
    };
    Q_ENUM(TurnOutcome)

    /// 外部评估器裁决（与 GoalEvaluator::Verdict 对应，避免反向依赖）
    enum class ExternalVerdict {
        Continue,   // 目标未达成，继续推进
        Done,       // 目标达成
        Blocked     // 目标受阻
    };
    Q_ENUM(ExternalVerdict)

    explicit GoalModeController(QObject *parent = nullptr);

    /// 工作流是否进行中（Clarifying / Pursuing / Paused）
    bool isActive() const { return _state == State::Clarifying || _state == State::Pursuing || _state == State::Paused; }
    bool isPursuing() const { return _state == State::Pursuing; }
    bool isClarifying() const { return _state == State::Clarifying; }

    State state() const { return _state; }
    QString currentGoal() const { return _goal; }
    int iteration() const { return _iteration; }
    int maxIterations() const { return _maxIterations; }
    void setMaxIterations(int n) { _maxIterations = n > 0 ? n : _maxIterations; }

    /// 与用户确认过的验收标准（applyCriteria 之后非空）。空表示仍在澄清阶段。
    QString criteria() const { return _criteria; }
    /// 目标启动时刻（epoch ms），供 UI 显示已处理时长。
    qint64 startedAtMs() const { return _startedAtMs; }

    /// 是否启用独立评估器模式。由宿主根据「评估器是否配置了独立模型」设置。
    /// 启用后 evaluateTurn() 返回 Pending（除非命中标记/上限），宿主改走异步评估。
    bool useExternalEvaluator() const { return _useExternalEvaluator; }
    void setUseExternalEvaluator(bool v) { _useExternalEvaluator = v; }

    /// 评估器上一轮给出的理由（注入下一轮「继续」提示词作为引导）。
    QString lastReason() const { return _lastReason; }
    void setLastReason(const QString& r) { _lastReason = r; }

    /// 评估器完整输出（评估器的最终 assistant 消息全文），注入下一轮「继续」提示词。
    QString lastEvaluatorOutput() const { return _lastEvaluatorOutput; }
    void setLastEvaluatorOutput(const QString& output) { _lastEvaluatorOutput = output; }

    /// 启动新目标。若已激活返回 false（宿主应提示用户先 clear）。
    bool start(const QString& goal);

    /// 暂停（仅 Pursuing→Paused）。返回是否成功转换。
    bool pause();

    /// 恢复（仅 Paused→Pursuing）。返回是否成功转换。
    bool resume();

    /// 清除目标（任意状态→Idle）。
    void clear();

    /// 评估上一轮流式结果，决定是否继续循环。
    /// 仅在 Pursuing 状态下有意义；其它状态返回 Idle。
    ///
    /// 行为取决于 useExternalEvaluator()：
    ///   - 关闭（默认）：检测 <goal-complete>/<goal-blocked> 标记 + 迭代上限，返回最终结论。
    ///     （无评估器时的兜底路径，完成靠主 AI 自报标记。）
    ///   - 开启：忽略主 AI 自报的 <goal-complete>（完成必须经评估器依据证据裁决），
    ///     仍保留 <goal-blocked> 短路（阻塞为「无法继续」的自陈，非成功声明）；
    ///     命中阻塞标记或迭代上限直接停止，否则返回 Pending，由宿主调用独立评估器后
    ///     通过 applyExternalVerdict() 推进。
    TurnOutcome evaluateTurn(const QString& lastAssistantContent);

    /// 接收独立评估器的异步裁决，完成本轮状态推进。
    /// 仅在 evaluateTurn() 返回 Pending 后调用才有意义；其它状态返回 Idle。
    /// 返回 Continue 时宿主应注入「继续」提示词重新开流；Completed/Blocked 时停止循环。
    /// @param reason 评估器理由，会被记录用于注入下一轮提示词。
    TurnOutcome applyExternalVerdict(ExternalVerdict verdict, const QString& reason);

    /// 首轮启动提示词（system_goal 模板 + 目标 + 项目目录）。
    /// @param goalTemplate 从 AgentRegistry::systemGoalPrompt() 取到的模板，含 %1/%2
    QString buildStartPrompt(const QString& goalTemplate, const QString& projectDir) const;

    /// 第 0 步「澄清轮」提示词：让 AI 先读代码、用 question 工具问清歧义，
    /// 最后输出 <goal-criteria> 验收标准，由宿主解析后经 applyCriteria() 生效。
    /// @param clarifyTemplate 从 AgentRegistry::systemGoalClarifyPrompt() 取到的模板，含 %1/%2
    QString buildClarifyPrompt(const QString& clarifyTemplate, const QString& projectDir) const;

    /// 从一轮 assistant 输出里提取 <goal-criteria>…</goal-criteria> 的正文。
    /// 命中返回 true 并写入 criteriaOut（已 trim）；未命中返回 false。
    static bool extractCriteria(const QString& text, QString* criteriaOut);

    /// 接收澄清轮产出的验收标准：Clarifying → Pursuing。
    /// 仅在 Clarifying 状态下、且标准非空时生效；返回是否成功推进。
    bool applyCriteria(const QString& criteria);

    /// 后续每轮「继续」提示词：重述目标 + 当前轮次 + 完成标记提醒。
    QString buildContinuePrompt() const;

    /// 从文本中剥离 <goal-complete> / <goal-blocked> 标记与 <goal-criteria> 整块
    /// （写入历史/渲染前调用；验收标准已单独存在控制器里，不需要在聊天流里重复）。
    /// 标记自身及紧邻的多余空白与孤立空行一并清理，避免历史中遗留视觉噪音。
    /// 原地修改入参，返回是否剥离了任何标记。
    static bool stripGoalMarkers(QString& text);

Q_SIGNALS:
    void goalStarted(const QString& goal);
    void criteriaEstablished(const QString& criteria); // 澄清轮结束、进入 Pursuing
    void goalCompleted();               // 宿主渲染：AI 最后一条消息本身就是总结
    void goalBlocked();                 // 宿主渲染：AI 最后一条消息说明阻塞原因
    void maxIterationsReached();
    void paused();
    void resumed();
    void cleared();

private:
    /// 验收标准段：非空时追加到每轮提示词末尾。
    QString criteriaSection() const;

    State _state{State::Idle};
    QString _goal;
    QString _criteria;          // 与用户确认的验收标准（澄清轮产出）
    qint64 _startedAtMs{0};     // 目标启动时刻，供 UI 计时
    int _iteration{0};          // 已完成的推进轮数
    int _maxIterations{40};     // 默认迭代上限
    bool _useExternalEvaluator{false};  // 是否启用独立评估器（由宿主按配置设置）
    QString _lastReason;        // 评估器上一轮理由，注入下一轮「继续」提示词
    QString _lastEvaluatorOutput; // 评估器完整输出，注入下一轮「继续」提示词
};

#endif // GOALMODECONTROLLER_H
