#ifndef SHELLRESOLVER_H
#define SHELLRESOLVER_H

// ── 执行层 shell 探测（2026-11-02 与 ZCode 对齐）──────────────────────────
// Windows 上优先用 Git Bash（POSIX 语义，模型不需要写 PowerShell），探测不到才回退
// PowerShell 5.1。macOS / Linux 固定 POSIX sh。
//
// 为什么不是 CMD：ZCode 的 auto 档位是 Git Bash → CMD，因为它的工具集不依赖 CMD 的
// 任何特性。我们的 shell 搜索接管（grep/rg/find 转发到随包 ripgrep）靠 shell function
// 实现，CMD 没有函数也没有 UTF-8 重定向，退到 CMD 等于把能力砍掉一截；PowerShell 是
// 这个回退档里唯一还能保证"同一个搜索语义"的选择。Git Bash 缺失时行为与切换前逐字一致。
//
// 本文件 header-only：探测结果是函数内 static，进程内只算一次；不引入新的编译单元，
// 也就不会因为漏改 .pro 而在某个工程里缺符号。

#include <QString>
#include <QDir>
#include <QFileInfo>
#include <QCoreApplication>
#include <QStandardPaths>
#include <QProcessEnvironment>

enum class ShellDialect {
    GitBash,      // Windows：Git for Windows 的 bash.exe
    PowerShell,   // Windows：回退档，PowerShell 5.1
    PosixSh       // macOS / Linux
};

struct ShellLaunch {
    ShellDialect dialect = ShellDialect::PosixSh;
    QString program;              // bash.exe / powershell.exe / sh
};

// Git for Windows 的安装位置。安装器默认只把 <Git>\cmd 加进 PATH（那里只有 git.exe），
// bash.exe 在 <Git>\bin，所以只靠 PATH 找不到——必须补标准路径。
//
// 顺序上先查标准安装位置、最后才用 PATH：`C:\Windows\System32\bash.exe` 是 **WSL 的
// 启动器**，它跑在另一套文件系统命名空间里（D: 在那边是 /mnt/d），把 prelude 里的
// /d/... 路径和 rg.exe 全部变成无效路径。PATH 里它往往排在真正的 Git Bash 前面，
// 所以必须先排除系统目录，再用标准路径兜住。
inline bool isSystemBashPath(const QString& path)
{
    const QString s = QDir::fromNativeSeparators(path).toLower();
    return s.contains(QStringLiteral("/windows/system32/"))
        || s.contains(QStringLiteral("/windows/syswow64/"))
        || s.contains(QStringLiteral("/windowsapps/"));
}

inline QString detectGitBashExecutable()
{
#ifdef Q_OS_WIN
    QStringList candidates;
    candidates << QCoreApplication::applicationDirPath() + QStringLiteral("/bash.exe");

    const QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString programFiles = env.value(QStringLiteral("ProgramFiles"));
    const QString programFilesX86 = env.value(QStringLiteral("ProgramFiles(x86)"));
    const QString localAppData = env.value(QStringLiteral("LOCALAPPDATA"));
    if (!programFiles.isEmpty())
        candidates << programFiles + QStringLiteral("/Git/bin/bash.exe");
    if (!programFilesX86.isEmpty())
        candidates << programFilesX86 + QStringLiteral("/Git/bin/bash.exe");
    if (!localAppData.isEmpty())
        candidates << localAppData + QStringLiteral("/Programs/Git/bin/bash.exe");

    for (const QString& c : candidates) {
        if (isSystemBashPath(c))
            continue;
        if (QFileInfo::exists(c))
            return QFileInfo(c).absoluteFilePath();
    }
    // 只有在标准安装位置全都没有时才扫 PATH。原实现先无条件调
    // QStandardPaths::findExecutable（对 PATH 里**每个**目录做一次 QFileInfo::isFile），
    // 再把结果接在标准位置之后 —— 标准位置命中时那次扫描纯属浪费，而它正好落在
    // 首次 buildSystemPrompt（用户按下发送的瞬间）上：
    // 2026-11-11 stall_stack.log 实测 354ms，栈底 RtlFreeHeap ← QFileInfo::isFile ←
    // QStandardPaths::locateAll ← findExecutable ← detectGitBashExecutable。
    // 语义不变：原来标准位置也排在 PATH 结果前面，先命中先返回。
    const QString fromPath = QStandardPaths::findExecutable(QStringLiteral("bash"));
    if (!fromPath.isEmpty() && !isSystemBashPath(fromPath))
        return QFileInfo(fromPath).absoluteFilePath();

#endif
    return {};
}

inline const ShellLaunch& activeShell()
{
    static const ShellLaunch launch = [] {
#ifdef Q_OS_WIN
        // 现场逃生口：工控机上偶尔有"bash.exe 在但 MSYS 运行库不全"的残缺 Git，
        // 或者需要用旧行为复现问题。设 MV_SHELL_DIALECT=powershell 强制走回退档。
        const QString forced = qEnvironmentVariable("MV_SHELL_DIALECT").trimmed().toLower();
        if (forced == QStringLiteral("powershell"))
            return ShellLaunch{ShellDialect::PowerShell, QStringLiteral("powershell.exe")};
        const QString bash = detectGitBashExecutable();
        if (!bash.isEmpty())
            return ShellLaunch{ShellDialect::GitBash, bash};
        return ShellLaunch{ShellDialect::PowerShell, QStringLiteral("powershell.exe")};
#else
        return ShellLaunch{ShellDialect::PosixSh, QStringLiteral("sh")};
#endif
    }();
    return launch;
}

inline bool shellIsGitBash()
{
    return activeShell().dialect == ShellDialect::GitBash;
}

// 提示词里给模型看的名字。方言说明必须与实际执行层一致，否则又会出现
// "提示词说 bash、实际跑 PowerShell" 那类矛盾。
inline QString shellDialectName()
{
    switch (activeShell().dialect) {
    case ShellDialect::GitBash:    return QStringLiteral("Git Bash");
    case ShellDialect::PowerShell: return QStringLiteral("PowerShell 5.1");
    case ShellDialect::PosixSh:    return QStringLiteral("POSIX sh");
    }
    return QStringLiteral("POSIX sh");
}

// Windows 路径 → MSYS 形式（D:/Src/a → /d/Src/a）。bash 里 pwd 输出的就是这个形式，
// 模型很可能原样回传给 read/grep，所以工具层的路径解析必须认得它。
// 非 Windows 原样返回。
inline QString toMsysPath(const QString& path)
{
#ifdef Q_OS_WIN
    QString s = path;
    s.replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (s.size() >= 2 && s.at(1) == QLatin1Char(':')) {
        const QChar drive = s.at(0).toLower();
        if (drive >= QLatin1Char('a') && drive <= QLatin1Char('z'))
            return QLatin1Char('/') + QString(drive) + s.mid(2);
    }
    return s;
#else
    return path;
#endif
}

#endif // SHELLRESOLVER_H
