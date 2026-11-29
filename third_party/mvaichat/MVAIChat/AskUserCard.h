#ifndef ASKUSERCARD_H
#define ASKUSERCARD_H

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QList>
#include <QString>
#include <QStringList>

/// ask_user（Personal Agent · Phase 2）非阻塞提问卡的纯渲染核心。
///
/// 与 SecretRedact.h 同定位：header-only、无 QObject/moc、无全局状态，供
/// ToolExecutionDispatcher::executeAskUserTool 与自检复用。DS Bot 语义：
/// 卡片是"即答即走"的一屏文案，用户的回答在**下一条消息**里产生，不悬挂交互。
namespace MVAskUser {

struct Option {
    QString label;        // 选项上显示的短语（必填，空则丢弃）
    QString description;  // 选项下的一行说明（可选）
    bool isEmpty() const { return label.isEmpty(); }
};

/// 解析 ask_user 的 "options" 参数：元素可为字符串或 {label, description}。
/// 空 label 丢弃；保留顺序，最多 maxOptions 个（DS Bot 建议 2~4、硬上限 6）。
inline QList<Option> parseOptions(const QJsonArray& raw, int maxOptions = 6)
{
    QList<Option> out;
    for (const QJsonValue& v : raw) {
        Option o;
        if (v.isObject()) {
            const QJsonObject obj = v.toObject();
            o.label = obj.value(QStringLiteral("label")).toString().trimmed();
            o.description = obj.value(QStringLiteral("description")).toString().trimmed();
        } else if (v.isString()) {
            o.label = v.toString().trimmed();
        }
        if (!o.label.isEmpty())
            out.append(o);
        if (out.size() >= maxOptions)
            break;
    }
    return out;
}

/// 渲染卡片（markdown）：问题 + 可选说明 + 编号选项 + 作答提示。
/// question 为空 / options 为空 → 返回空串并写 errorOut。成功返回非空卡片文本。
inline QString renderCard(const QString& question, const QList<Option>& options,
                          const QString& detail, bool multiSelect, bool allowCustom,
                          QString* errorOut)
{
    if (errorOut) errorOut->clear();
    if (question.trimmed().isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("ask_user requires a non-empty \"question\"");
        return QString();
    }
    if (options.isEmpty()) {
        if (errorOut)
            *errorOut = QStringLiteral("ask_user needs at least one option with a non-empty label");
        return QString();
    }
    QStringList lines;
    lines << QStringLiteral("**%1**").arg(question.trimmed());
    const QString d = detail.trimmed();
    if (!d.isEmpty())
        lines << QStringLiteral("_%1_").arg(d);
    lines << QString();
    for (int i = 0; i < options.size(); ++i) {
        const Option& o = options.at(i);
        lines << (o.description.isEmpty()
            ? QStringLiteral("%1. %2").arg(QString::number(i + 1), o.label)
            : QStringLiteral("%1. %2 — %3").arg(QString::number(i + 1), o.label, o.description));
    }
    QString hint = multiSelect ? QStringLiteral("Reply with one or more numbers")
                               : QStringLiteral("Reply with the number");
    if (allowCustom)
        hint += QStringLiteral(" or your own answer");
    lines << QString();
    lines << QStringLiteral("%1.").arg(hint);
    return lines.join(QLatin1Char('\n'));
}

} // namespace MVAskUser

#endif // ASKUSERCARD_H
