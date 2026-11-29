#include "TokenOptimizer.h"
#include "AIStreamProcessor.h"
#include "CompactionPoint.h"
#include <QDebug>
#include <QtDebug>

TokenOptimizer::TokenOptimizer(TokenOptConfig& config, QObject *parent)
    : QObject(parent), m_config(config)
{
}

int TokenOptimizer::autoCompactThreshold(int modelContextLimit, int modelOutputLimit) const
{
    return thresholdForWindow(modelContextLimit, modelOutputLimit,
                              m_config.compactionPercent(), m_config.compactionReserved());
}

int TokenOptimizer::thresholdForWindow(int modelContextLimit, int modelOutputLimit,
                                       double compactionPercent, int compactionReserved)
{
    // 无窗口信息时按 128k 兜底（原 detectOverflow 内联的同一常量）
    const int ctx = modelContextLimit > 0 ? modelContextLimit : 128000;

    // ZCode 预算表（compact/policy.ts getAutoCompactThreshold）：
    //   threshold = window − min(maxOutputTokens, 21_000) − 13_000
    // 21K 是输出预留上限（PREFLIGHT_AUTOCOMPACT_OUTPUT_RESERVE_TOKENS），13K 是安全缓冲
    // （AUTOCOMPACT_BUFFER_TOKENS）。输出预留**封顶**在 21K，配置 32K/48K 输出都不会把线
    // 再往下拖 —— 这正是旧实现（ctx − outputLimit 后还多切一刀）在 256K/48K 下算出
    // 214,144、而 ZCode 给出 228,144 的差因。
    constexpr int kZcodeOutputReserve = 21000;
    constexpr int kZcodeBuffer = 13000;
    const int outputReserve = (modelOutputLimit > 0)
        ? qMin(modelOutputLimit, kZcodeOutputReserve)
        : kZcodeOutputReserve;
    int zcodeLine = ctx - outputReserve - kZcodeBuffer;
    // 小窗口容不下 34K 预留时（1M 以下不会发生，但 8K/16K 端点会有），退到半窗，
    // 避免出现 0 或负阈值把判定钉死在"永远溢出"。
    if (zcodeLine <= 0)
        zcodeLine = qMax(1, ctx / 2);

    // 用户百分比只能把线**往前**挪（更早压缩）：
    //   compactionPercent < ZCode 线占比  → 用户值生效（如 256K 设 80% → 209,715）
    //   compactionPercent ≥ ZCode 线占比  → ZCode 值生效（设 95%/100% 仍是 228,144）
    // 规则与 ZCode 对齐：它自己恒用 100%，百分比字段不参与计算；这里把用户设置当成
    // "只允许收紧、不允许放宽"的旋钮，绝不越过 ZCode 的安全边界。
    double percent = compactionPercent;
    if (percent <= 0.0 || percent > 100.0) percent = 100.0;
    int userLine = qMax(1, (int)(ctx * percent / 100.0));
    if (compactionReserved > 0)
        userLine = qMax(1, userLine - compactionReserved);

    return qMax(1, qMin(userLine, zcodeLine));
}

OverflowStatus TokenOptimizer::detectOverflow(const QJsonArray& history,
                                               int modelContextLimit,
                                               int modelOutputLimit,
                                               int realTokenCount) const
{
    OverflowStatus status;

    // 窗口无效时统一按 128k 计（原逻辑在 usable <= 0 时改写 modelContextLimit，
    // 会让 m_windowLimit 与真实配置脱节；这里只影响本次判断的窗口值）。
    const int ctx = modelContextLimit > 0 ? modelContextLimit : 128000;
    const int threshold = autoCompactThreshold(ctx, modelOutputLimit);

    status.m_windowLimit = ctx;
    status.m_reservedTokens = qMax(0, ctx - threshold);

    if (realTokenCount >= 0) {
        status.m_currentTokens = realTokenCount;
        status.m_tokenSource = QStringLiteral("api");
    } else {
        status.m_currentTokens = AIStreamProcessor::estimateMessagesTokens(history);
        status.m_tokenSource = QStringLiteral("estimate");
    }

    status.m_isOverflow = status.m_currentTokens > threshold;
    return status;
}

QJsonArray TokenOptimizer::applyCaching(const QJsonArray& messages,
                                         const QString& providerId) const
{
    if (!providerId.contains(QStringLiteral("anthropic"), Qt::CaseInsensitive))
        return messages;

    QJsonArray result = messages;
    int systemCount = 0;
    for (int i = 0; i < result.size() && systemCount < 2; i++) {
        auto obj = result[i].toObject();
        if (obj["role"].toString() == "system") {
            obj["cache_control"] = QJsonObject{{"type", "ephemeral"}};
            result[i] = obj;
            systemCount++;
        }
    }

    int nonSystemCount = 0;
    for (int i = result.size() - 1; i >= 0 && nonSystemCount < 2; i--) {
        auto obj = result[i].toObject();
        if (obj["role"].toString() != "system") {
            obj["cache_control"] = QJsonObject{{"type", "ephemeral"}};
            result[i] = obj;
            nonSystemCount++;
        }
    }

    return result;
}

