#ifndef SECRETREDACT_H
#define SECRETREDACT_H

#include <QList>
#include <QPair>
#include <QRegularExpression>
#include <QString>
#include <QStringList>

#include <algorithm>

/// Secrets 掩码的**纯函数核心**（Personal Agent · Phase 3 §3）。
///
/// 语义与 DS Bot `ds-bot/src/host/secrets.js` 的 redactor 一致：
///   * 长度 < 4 的值不替换（太短会误伤普通词）；
///   * 长度 4..7 的值仅在两侧都不是字母/数字时替换（"独立成词"，短的 PIN/口令不会
///     命中单词内部）；
///   * 长度 >= 8 的值按字面整体替换；
///   * 一次替换写出的 `[secret:NAME]` 不会再被更短的值二次命中（单遍语义）。
///
/// 只做文本替换，不读盘、不依赖 Configuration —— 便于单文件自检；实际取密文/拼替换表
/// 在 SecretStore::redactForBot（它才有 bot 作用域与 JSON 转义形态）。
namespace MVSecret {

struct Redaction {
    QString value;   // 待替换的字面（含 JSON 转义形态）
    QString label;   // 替换成的标签，如 "[secret:GITHUB_TOKEN]"
    bool whole{false}; // 只在"独立成词"时替换（4..7 的短值）
};

inline QString redactText(const QList<Redaction>& pairs, const QString& text)
{
    if (text.isEmpty() || pairs.isEmpty()) return text;

    // 便宜的前置判断：一个值都没出现就原样返回，避免为每次请求复制/正则整段文本。
    bool any = false;
    for (const Redaction& p : pairs) {
        if (text.contains(p.value)) { any = true; break; }
    }
    if (!any) return text;

    // 最长优先：值 A 是值 B 的子串时，先替换 A，B 就不会再命中 A 已替换掉的那段。
    QList<Redaction> sorted = pairs;
    std::sort(sorted.begin(), sorted.end(),
              [](const Redaction& a, const Redaction& b) { return a.value.size() > b.value.size(); });

    QString out = text;
    QStringList sentinels;
    sentinels.reserve(sorted.size());
    // 先替换为哨兵（含控制字符，值几乎不可能与之相同），避免一次替换写出的
    // "[secret:NAME]" 又被后一个更短的值命中 —— 等价于单遍交替替换。
    for (int i = 0; i < sorted.size(); ++i) {
        const Redaction& p = sorted[i];
        const QString sentinel = QString(QChar(0x1)) + QString::number(i) + QString(QChar(0x2));
        sentinels.append(sentinel);
        if (p.whole) {
            const QRegularExpression re(
                QStringLiteral("(?<![\\p{L}\\p{N}])")
                + QRegularExpression::escape(p.value)
                + QStringLiteral("(?![\\p{L}\\p{N}])"));
            out.replace(re, sentinel);
        } else {
            out.replace(p.value, sentinel);
        }
    }
    for (int i = 0; i < sorted.size(); ++i)
        out.replace(sentinels[i], sorted[i].label);
    return out;
}

} // namespace MVSecret

#endif // SECRETREDACT_H
