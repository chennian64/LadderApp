#ifndef SKILLSUMMARIZER_H
#define SKILLSUMMARIZER_H

#include <QObject>
#include <QJsonObject>
#include <QPointer>
#include "AIProvider.h"
#include "MVAIChat_global.h"

/// 技能提炼器：把录制的操作 trace（MacroRecorder digest）交给当前模型，
/// 一次性总结成可复用的技能定义 {name, description, prompt, tools}。
/// 与 AIChatTitleGenerator 同模式：AIProvider::simpleComplete 非流式请求，
/// 不接入聊天历史，结果只通过 finished/failed 信号回传。
class MVAICHAT_EXPORT SkillSummarizer : public QObject
{
    Q_OBJECT
public:
    explicit SkillSummarizer(QObject* parent = nullptr);
    ~SkillSummarizer() override;

    void setProvider(AIProvider* provider);
    /// headers 为模型条目的自定义请求头（{session} 已由调用方替换）
    void setEndpoint(const QString& apiUrl, const QString& apiKey,
                     const QString& model, const QString& apiType,
                     const QJsonObject& headers = QJsonObject());
    /// 辅助请求思考模式：调用方按模型支持列表传入（默认 off；
    /// reasoning-only 模型不支持 off，由 AIConfigManager::auxRequestThinkingMode 解析）
    void setThinkingMode(const QString& m) { m_thinkingMode = m; }
    bool isBusy() const;
    void cancel();

    /// digest 为 MacroRecorder::buildDigest 的文本。结果 skill 含
    /// name/description/prompt/tools 四个字段（均可能缺省，调用方兜底）。
    void summarize(const QString& requestId, const QString& digest);

Q_SIGNALS:
    void finished(const QString& requestId, const QJsonObject& skill);
    void failed(const QString& requestId, const QString& errorMessage);

private:
    void onSimpleCompleteFinished(bool ok, const QString& text, const QString& errorMessage);
    QJsonObject parseSkillJson(QString text) const;

    AIProvider* m_provider{nullptr};
    bool m_busy{false};
    QString m_currentRequestId;
    QString m_apiUrl;
    QString m_apiKey;
    QString m_model;
    QString m_apiType;
    QString m_thinkingMode{QStringLiteral("off")};
    QJsonObject m_headers;
};

#endif // SKILLSUMMARIZER_H
