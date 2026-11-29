#ifndef BASHPERMISSIONEVALUATOR_H
#define BASHPERMISSIONEVALUATOR_H

#include <QString>
#include <QStringList>
#include <QSet>
#include <QSharedPointer>
#include "PermissionEngine.h"
#include "ToolExecutionTypes.h"
#include "BashAstParser.h"
#include "IRemoteFileSystem.h"

// OpenCode-compatible shell operation sets
namespace ShellToolSets {
    // Commands that change working directory
    extern const QSet<QString> CWD;
    // Bash file-manipulation commands that need path extraction
    extern const QSet<QString> FILES;
    // CMD-specific file commands
    extern const QSet<QString> CMD_FILES;
}

struct BashPermissionEvalResult
{
    bool denied = false;          // hard denied by policy
    QString error;                // error message if denied
    bool needAsk = false;         // need interactive confirmation
    QString permissionName;       // "external_directory" or "bash"
    QString displayPattern;       // what to show user (dirs or command)
    QString alwaysPattern;        // what to persist for "always allow"
};

class BashPermissionEvaluator
{
public:
    BashPermissionEvaluator(const QString& projectDir,
                            const QString& worktreeDir,
                            PermissionEngine& engine,
                            const SandboxConfig& sandbox,
                            bool autoAllowAll,
                            const QSharedPointer<IRemoteFileSystem>& remoteFs = nullptr);

    // Evaluate a bash/shell command permission.
    // Returns the final permission decision (denied / ask / allow).
    BashPermissionEvalResult evaluate(const QString& command,
                                       const QString& cwd = QString());

    // 目录与"本地/远端口径"必须成对更新：分开设置会让远程工程的 '/' 路径按 Windows
    // 规则判成相对路径，沙箱随即整体失效。
    void setProjectDir(const QString& dir, const QSharedPointer<IRemoteFileSystem>& remoteFs = nullptr)
    {
        m_projectDir = dir;
        m_remoteFs = remoteFs;
    }
    void setWorktreeDir(const QString& dir) { m_worktreeDir = dir; }
    void setSandboxConfig(const SandboxConfig& config) { m_sandboxConfig = config; }
    void setAutoAllowAll(bool enabled) { m_autoAllowAll = enabled; }

private:
    enum ShellKind { ShellBash, ShellPowerShell, ShellCmd };
    ShellKind detectShellKind(const QString& shellName) const;

    QString unquote(const QString& text) const;
    bool isDynamicArg(const QString& text, ShellKind kind) const;
    bool isProgramFileCommand(const QString& token) const;
    QString resolveArgPath(const QString& arg, const QString& cwd, ShellKind kind) const;
    QStringList argPathParts(const AstCommand& cmd, const QString& cwd, ShellKind kind) const;

    bool containsPath(const QString& filePath) const;
    bool isPathDenied(const QString& filePath) const;

    QString m_projectDir;
    QString m_worktreeDir;
    QSharedPointer<IRemoteFileSystem> m_remoteFs;   // null = 本地工程
    PermissionEngine& m_permissionEngine;
    SandboxConfig m_sandboxConfig;
    bool m_autoAllowAll = false;
    BashAstParser m_astParser;
};

#endif // BASHPERMISSIONEVALUATOR_H
