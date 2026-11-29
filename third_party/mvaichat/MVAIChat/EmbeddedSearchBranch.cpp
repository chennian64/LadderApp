#include "EmbeddedSearchBranch.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QString>

namespace {

// 未设置 → 开；只有显式 "0" / "false" / "off" 才关闭。
bool readBranchSwitch()
{
    const QString v = qEnvironmentVariable("MV_EMBEDDED_SEARCH_BRANCH").trimmed();
    if (v.isEmpty())
        return true;
    if (v == QLatin1String("0"))
        return false;
    if (v.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0)
        return false;
    if (v.compare(QLatin1String("off"), Qt::CaseInsensitive) == 0)
        return false;
    return true;
}

// 与 FileToolEngine::buildShellSearchPrelude 的判据一致：随包 ugrep.exe 在位 ⇒
// Git Bash 与 PowerShell 两档都定义了 grep 函数。这里重算一次而不跨模块调用，
// 是因为 MarkdownRender 不导出那个函数；判据本身只是文件存在性检查。
// 进程内 exe 目录不会变，静态缓存避免每次组 prompt / 过滤工具都打一次 stat。
bool shimDeliverable()
{
    static const bool kReady = QFileInfo::exists(
        QCoreApplication::applicationDirPath() + QStringLiteral("/ugrep.exe"));
    return kReady;
}

} // namespace

bool EmbeddedSearchBranch::enabled()
{
    static const bool kEnabled = readBranchSwitch();
    return kEnabled;
}

bool EmbeddedSearchBranch::usesShell(bool bashAvailable)
{
    return enabled() && bashAvailable && shimDeliverable();
}
