#ifndef TOKENOPTIMIZER_H
#define TOKENOPTIMIZER_H
#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVector>
#include "MVAIChat_global.h"
#include "TokenOptConfig.h"

class AIStreamProcessor;

class MVAICHAT_EXPORT TokenOptimizer : public QObject {
    Q_OBJECT
public:
    explicit TokenOptimizer(TokenOptConfig& config, QObject *parent = nullptr);

    OverflowStatus detectOverflow(const QJsonArray& history, int modelContextLimit,
                                   int modelOutputLimit, int realTokenCount = -1) const;

    /// 自动压缩触发线（token）。从 detectOverflow 里抽出，让 microcompact 的阈值派生
    /// （ZCode: min(0.9 × autoThreshold, autoThreshold − 2000)）与压缩触发点共用同一套
    /// 预算表，避免两处各算一份、改了一边另一边悄悄漂移。
    int autoCompactThreshold(int modelContextLimit, int modelOutputLimit) const;

    /// 上面这条阈值的**纯函数版本**：子代理会话没有 TokenOptConfig/TokenOptimizer，
    /// 但压缩触发点必须与主代理同表（同一个 compactionPercent、同一条 ZCode 预算上限），
    /// 所以把参数拆出来单独暴露。
    static int thresholdForWindow(int modelContextLimit, int modelOutputLimit,
                                  double compactionPercent, int compactionReserved);

    QJsonArray applyCaching(const QJsonArray& messages, const QString& providerId) const;

private:
    TokenOptConfig& m_config;
};

#endif
