#ifndef BOTWORKDIR_H
#define BOTWORKDIR_H

#include <QDir>
#include <QFileInfo>
#include <QString>

/// Pure BotDef.workDir validation shared by the create_bot / update_bot executors and their
/// self-test (header-only, no QObject/moc/DLL — same shape as SecretRedact.h / AskUserCard.h /
/// BotInbox.h). Applying a cleaned value to a live session stays in AIChatDialog.
namespace MVBotWorkDir {

/// Clean a bot's work_dir argument (Batch 8), mirroring DS Bot's cleanWorkDir:
///   * empty  -> empty (follow the current project; nothing to validate)
///   * else   -> must be an absolute path to an existing **folder**; returns the cleaned
///               real path. On failure ok=false and errorOut explains why.
inline QString clean(const QString& raw, bool& ok, QString& errorOut)
{
    ok = true;
    const QString text = raw.trimmed();
    if (text.isEmpty())
        return QString();
    if (!QDir::isAbsolutePath(text)) {
        ok = false;
        errorOut = QStringLiteral("give the full path of the folder, not \"%1\"").arg(text);
        return QString();
    }
    const QFileInfo fi(text);
    if (!fi.exists()) {
        ok = false;
        errorOut = QStringLiteral("there is no folder at \"%1\"").arg(text);
        return QString();
    }
    if (!fi.isDir()) {
        ok = false;
        errorOut = QStringLiteral("\"%1\" is a file, not a folder").arg(text);
        return QString();
    }
    return QDir::cleanPath(fi.absoluteFilePath());
}

} // namespace MVBotWorkDir

#endif // BOTWORKDIR_H
