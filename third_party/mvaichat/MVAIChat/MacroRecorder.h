#ifndef MACRORECORDER_H
#define MACRORECORDER_H

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "MVAIChat_global.h"

/// 录制 AI 操作宏（Record Macro）：录制期间捕获用户消息与工具调用轮
/// （名称/参数/结果摘要），停止后生成可注册为 skill 的数据。
/// 纯数据容器，状态通知由 AIChatDialog 驱动；仅主线程使用。
class MVAICHAT_EXPORT MacroRecorder
{
public:
    void start(const QString& sessionId);
    void cancel();
    bool isActive() const { return _active; }
    bool isActiveFor(const QString& sessionId) const { return _active && sessionId == _sessionId; }
    const QString& sessionId() const { return _sessionId; }

    /// 记录一条用户消息（录制会话内才生效）
    void recordUserMessage(const QString& text);
    /// 记录一轮工具调用。assistantToolCalls 为 OpenAI 格式 tool_calls 数组，
    /// toolResults 各项含 tool_call_id / result / error（onAllToolCallsCompleted 入参）。
    void recordToolRound(const QJsonArray& assistantToolCalls, const QJsonArray& toolResults);

    /// 取走录制数据并复位。返回 {"events":[...], "session": "..."}；空录制返回空对象。
    QJsonObject takeRecording();
    bool isEmpty() const { return _events.isEmpty(); }
    int toolCallCount() const { return _toolCallCount; }

    QString firstUserMessage() const;
    QStringList usedTools() const;
    /// 无 LLM 时的降级产物：把原始步骤格式化为 skill extraPrompt
    QString buildStepPrompt() const;
    /// 喂给 LLM 提炼的文本 digest（含截断控制）
    QString buildDigest(int maxToolCalls = 120) const;

private:
    bool _active{false};
    QString _sessionId;
    QJsonArray _events;   // {"type":"user","text":...} / {"type":"tool","tool":...,"args":{},"ok":...,"summary":...}
    int _toolCallCount{0};
};

#endif // MACRORECORDER_H
