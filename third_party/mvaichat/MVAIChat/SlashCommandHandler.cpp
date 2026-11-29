#include "SlashCommandHandler.h"
#include <QJsonObject>

SlashCommandHandler::SlashCommandHandler(QObject *parent)
    : QObject(parent)
{
}

void SlashCommandHandler::registerCommand(const SlashCommandDef& def)
{
    for (auto& cmd : _commands) {
        if (cmd.commandName == def.commandName) {
            cmd = def;
            return;
        }
    }
    _commands.append(def);
}

QJsonArray SlashCommandHandler::commandsJson() const
{
    QJsonArray arr;
    for (const auto& cmd : _commands) {
        bool available = !cmd.isAvailable || cmd.isAvailable();
        QJsonObject obj;
        obj[QStringLiteral("commandName")] = cmd.commandName;
        obj[QStringLiteral("description")] = cmd.description;
        obj[QStringLiteral("available")] = available;
        arr.append(obj);
    }
    return arr;
}

bool SlashCommandHandler::handleCommand(const QString& command, const QString& args)
{
    if (command == QStringLiteral("/compact")) {
        Q_EMIT compactRequested();
        return true;
    }
    // /rewind 已移除（ZCode 对齐）：回退是「用户消息上的动作」+ messageID 寻址，
    // 不再是一条作用于压缩点的斜杠命令 —— 压缩点不是用户的回退目标。
    if (command == QStringLiteral("/init")) {
        Q_EMIT initRequested();
        return true;
    }
    if (command == QStringLiteral("/spec")) {
        Q_EMIT specRequested(args);
        return true;
    }
    if (command == QStringLiteral("/goal")) {
        // 子命令：pause / resume / clear / status；空 args 也走 status（裸 /goal）
        // 其余非空 args 视为目标文本
        QString lower = args.trimmed().toLower();
        if (lower == QStringLiteral("pause") || lower == QStringLiteral("resume")
            || lower == QStringLiteral("clear") || lower == QStringLiteral("status")
            || lower.isEmpty()) {
            QString sub = lower.isEmpty() ? QStringLiteral("status") : lower;
            Q_EMIT goalLifecycleRequested(sub);
        } else {
            Q_EMIT goalRequested(args);
        }
        return true;
    }
    if (command == QStringLiteral("/review")) {
        Q_EMIT reviewRequested();
        return true;
    }
    if (command == QStringLiteral("/new")) {
        Q_EMIT newRequested();
        return true;
    }
    return false;
}

bool SlashCommandHandler::isSlashCommand(const QString& text)
{
    return text.trimmed().startsWith(QLatin1Char('/'));
}

QString SlashCommandHandler::parseCommand(const QString& text)
{
    QString trimmed = text.trimmed();
    if (!trimmed.startsWith(QLatin1Char('/')))
        return QString();
    int spaceIdx = trimmed.indexOf(QLatin1Char(' '));
    return spaceIdx > 0 ? trimmed.left(spaceIdx) : trimmed;
}

QString SlashCommandHandler::parseArgs(const QString& text)
{
    QString trimmed = text.trimmed();
    int spaceIdx = trimmed.indexOf(QLatin1Char(' '));
    return spaceIdx > 0 ? trimmed.mid(spaceIdx + 1).trimmed() : QString();
}
