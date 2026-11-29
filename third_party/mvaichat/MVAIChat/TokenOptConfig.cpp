#include "TokenOptConfig.h"
#include "Config.hpp"
#include <QJsonDocument>
#include <QJsonArray>
#include <QUuid>
#include <QtDebug>

TokenOptConfig::TokenOptConfig(QObject *parent)
    : QObject(parent)
{
}

void TokenOptConfig::loadFromConfig()
{
    Configuration cfg("textEditor", true);
    m_pruneMinimum = cfg.getInt32("tokenOpt.pruneMinimum", 20000);
    m_pruneProtect = cfg.getInt32("tokenOpt.pruneProtect", 40000);
    m_tailTurns = cfg.getInt32("tokenOpt.tailTurns", 2);
    m_preserveRecentBudgetMin = cfg.getInt32("tokenOpt.preserveRecentBudgetMin", 2000);
    m_preserveRecentBudgetMax = cfg.getInt32("tokenOpt.preserveRecentBudgetMax", 8000);
    m_compactionAuto = cfg.getBoolean("tokenOpt.compactionAuto", true);
    m_compactionReserved = cfg.getInt32("tokenOpt.compactionReserved", 0);
    // 默认 100%：触发点由 detectOverflow 的 ZCode 上限（window − 21K 输出预留 − 13K 缓冲）
    // 决定；用户调低百分比仍然生效（更早压缩）。
    m_compactionPercent = cfg.getDouble("tokenOpt.compactionPercent", 100.0);
    // 微压缩默认关闭（对齐 ZCode：opt-in，因为它用"丢工具结果原文"换 token，
    // 模型后面若还要引用那段内容就得重读）。开启后清掉的结果会写回内存历史，
    // 不会每轮从原始历史重算。
    m_microcompactEnabled = cfg.getBoolean("tokenOpt.microcompactEnabled", false);
    // 兼容旧版本：早期以小数值(0.1~1.0 表示 10%~100%)存储，自动迁移为百分比(50~100)
    if (m_compactionPercent > 0.0 && m_compactionPercent <= 1.0) {
        m_compactionPercent *= 100.0;
        cfg.set("tokenOpt.compactionPercent", m_compactionPercent);
    }
    m_maxLines = cfg.getInt32("tokenOpt.maxLines", 2000);
    m_maxBytes = cfg.getInt32("tokenOpt.maxBytes", 51200);
    m_preserveRecentBudgetRatio = cfg.getDouble("tokenOpt.preserveRecentBudgetRatio", 0.25);
    m_pruneProtectedTools = cfg.getStringList("tokenOpt.pruneProtectedTools", QStringList{"skill"});
    m_passthrough = cfg.getBoolean("tokenOpt.passthrough", false);
    m_firstTokenTimeoutMin = cfg.getInt32("tokenOpt.firstTokenTimeoutMin", 5);
    m_requestDelayMs = cfg.getInt32("tokenOpt.requestDelayMs", 0);
    // 单条工具结果回显上限（字符）。4000 = ZCode 落盘预览（2000）的 2 倍，读文件时能一次
    // 看到约 80-100 行带行号代码，减少 offset/limit 往返。旧版本写死 16000，迁移时按默认值
    // 处理即可（用户没配过就该用新默认）。
    m_toolResultMaxChars = cfg.getInt32("tokenOpt.toolResultMaxChars", 4000);
    validate();
}

void TokenOptConfig::validate()
{
    auto clamp = [](int& val, int lo, int hi, int defVal, const char* name) {
        if (val < lo || val > hi) {
            qWarning() << "TokenOptConfig:" << name << "value" << val
                       << "out of range [" << lo << "," << hi << "], resetting to" << defVal;
            val = defVal;
        }
    };
    clamp(m_pruneMinimum, 0, 1000000, 20000, "pruneMinimum");
    clamp(m_pruneProtect, 0, 1000000, 40000, "pruneProtect");
    clamp(m_tailTurns, 1, 50, 2, "tailTurns");
    clamp(m_preserveRecentBudgetMin, 100, 100000, 2000, "preserveRecentBudgetMin");
    clamp(m_preserveRecentBudgetMax, 1000, 100000, 8000, "preserveRecentBudgetMax");
    clamp(m_compactionReserved, 0, 1000000, 0, "compactionReserved");
    clamp(m_maxLines, 10, 100000, 2000, "maxLines");
    clamp(m_maxBytes, 1024, 10 * 1024 * 1024, 51200, "maxBytes");
    if (m_preserveRecentBudgetRatio < 0.01 || m_preserveRecentBudgetRatio > 1.0) {
        qWarning() << "TokenOptConfig: preserveRecentBudgetRatio" << m_preserveRecentBudgetRatio
                    << "out of range [0.01,1.0], resetting to 0.25";
        m_preserveRecentBudgetRatio = 0.25;
    }
    if (m_preserveRecentBudgetMin > m_preserveRecentBudgetMax) {
        qWarning() << "TokenOptConfig: preserveRecentBudgetMin > max, swapping";
        std::swap(m_preserveRecentBudgetMin, m_preserveRecentBudgetMax);
    }
    if (m_compactionPercent < 50.0 || m_compactionPercent > 100.0) {
        qWarning() << "TokenOptConfig: compactionPercent" << m_compactionPercent
                    << "out of range [50,100], resetting to 100";
        m_compactionPercent = 100.0;
    }
    // 首字等待超时（分钟）：0 = 关闭看门狗，上限 120 防误设
    clamp(m_firstTokenTimeoutMin, 0, 120, 5, "firstTokenTimeoutMin");
    // AI 完成后延时发送（毫秒）：0 = 不限速，上限 10 分钟防误设
    clamp(m_requestDelayMs, 0, 600000, 0, "requestDelayMs");
    // 单条工具结果回显上限（字符）：默认 4000；下限 200 防止"什么都看不到"，
    // 上限 200000 防止误设成等于不裁剪（那会让单条 bash 输出吃掉整个上下文）。
    clamp(m_toolResultMaxChars, 200, 200000, 4000, "toolResultMaxChars");
}

QJsonObject TokenOptConfig::toJson() const
{
    QJsonArray protectedArr;
    for (const auto& s : m_pruneProtectedTools)
        protectedArr.append(s);
    QJsonObject obj;
    obj["pruneMinimum"] = m_pruneMinimum;
    obj["pruneProtect"] = m_pruneProtect;
    obj["pruneProtectedTools"] = protectedArr;
    obj["tailTurns"] = m_tailTurns;
    obj["preserveRecentBudgetMin"] = m_preserveRecentBudgetMin;
    obj["preserveRecentBudgetMax"] = m_preserveRecentBudgetMax;
    obj["preserveRecentBudgetRatio"] = m_preserveRecentBudgetRatio;
    obj["compactionAuto"] = m_compactionAuto;
    obj["compactionReserved"] = m_compactionReserved;
    obj["compactionPercent"] = m_compactionPercent;
    obj["microcompactEnabled"] = m_microcompactEnabled;
    obj["maxLines"] = m_maxLines;
    obj["maxBytes"] = m_maxBytes;
    obj["toolResultMaxChars"] = m_toolResultMaxChars;
    obj["passthrough"] = m_passthrough;
    return obj;
}

void TokenOptConfig::fromJson(const QJsonObject& obj)
{
    m_pruneMinimum = obj["pruneMinimum"].toInt(20000);
    m_pruneProtect = obj["pruneProtect"].toInt(40000);
    m_tailTurns = obj["tailTurns"].toInt(2);
    m_preserveRecentBudgetMin = obj["preserveRecentBudgetMin"].toInt(2000);
    m_preserveRecentBudgetMax = obj["preserveRecentBudgetMax"].toInt(8000);
    m_preserveRecentBudgetRatio = obj["preserveRecentBudgetRatio"].toDouble(0.25);
    m_compactionAuto = obj["compactionAuto"].toBool(true);
    m_compactionReserved = obj["compactionReserved"].toInt(0);
    m_compactionPercent = obj["compactionPercent"].toDouble(100.0);
    m_microcompactEnabled = obj["microcompactEnabled"].toBool(false);
    m_maxLines = obj["maxLines"].toInt(2000);
    m_maxBytes = obj["maxBytes"].toInt(51200);
    m_toolResultMaxChars = obj["toolResultMaxChars"].toInt(4000);
    m_passthrough = obj["passthrough"].toBool(false);
    auto arr = obj["pruneProtectedTools"].toArray();
    m_pruneProtectedTools.clear();
    for (int i = 0; i < arr.size(); i++)
        m_pruneProtectedTools.append(arr[i].toString());
    if (m_pruneProtectedTools.isEmpty()) m_pruneProtectedTools = QStringList{"skill"};
    validate();
}
