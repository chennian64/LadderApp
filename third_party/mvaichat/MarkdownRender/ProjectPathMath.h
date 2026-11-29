#ifndef PROJECTPATHMATH_H
#define PROJECTPATHMATH_H

#include <QChar>
#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QStringList>

// ──────────────────────────────────────────────────────────────────────
//  同一个路径字符串在"Windows 本机"和"远端 POSIX 主机"上含义不同。
//
//  这套判定原先在三个地方各写一遍（ToolExecutionDispatcher、BashPermissionEvaluator、
//  AIChatDialog::isPathOutsideProject），全部按 Windows 本机口径。远程工程打开后它们
//  会一起失效：QFileInfo::isAbsolute() 在 Windows 上对 /home/dev/app 返回 **false**
//  （它要求盘符或 UNC），于是绝对性判定直接不成立，absoluteFilePath() 还会给它拼上
//  本地盘符变成 C:/home/dev/app —— 结果是每条远程工具调用都被判成"工程目录之外"，
//  而工程目录本身永远匹配不上任何路径。
//
//  所以这里只放纯字符串运算：**一个 stat、一次 canonicalFilePath 都不做**。
//  远端的存在性只能问远端（IRemoteFileSystem::stat），在 GUI 线程上想都不该想。
//
//  放 MarkdownRender 是因为用的是 FileToolEngine 的导出宏所在模块：链接方向是
//  MVAIChat → MarkdownRender，工具实现和沙箱判定要能共用同一份口径。
//  header-only + inline，不产生符号，也不需要 MDLIB_EXPORT。
// ──────────────────────────────────────────────────────────────────────
namespace ProjectPath {

/// remote=true 表示这条路径属于远端 POSIX 主机（'/' 分隔、大小写敏感、没有盘符）。
inline bool isAbsolute(const QString& path, bool remote)
{
    if (remote)
        return path.startsWith(QLatin1Char('/'));
    return QDir::isAbsolutePath(path);
}

/// 绝对化，**不碰磁盘**。相对路径一律相对工程目录解析——沙箱判定必须和工具实际
/// 落盘用的基准一致（FileToolEngine::resolvePathIn 就是相对工程目录），否则会出现
/// "按进程工作目录判、按工程目录写"的错位。
inline QString absolute(const QString& rootDir, const QString& path, bool remote)
{
    if (remote) {
        const QString p = QDir::cleanPath(path);
        if (p.startsWith(QLatin1Char('/')))
            return p;
        if (rootDir.isEmpty())
            return p;
        return QDir::cleanPath(rootDir + QLatin1Char('/') + p);
    }
    if (QDir::isAbsolutePath(path))
        return QDir::cleanPath(path);
    if (!rootDir.isEmpty())
        return QDir::cleanPath(QDir(rootDir).absoluteFilePath(path));
    return QDir::cleanPath(QFileInfo(path).absoluteFilePath());
}

/// 大小写规则跟着**文件系统**走，不跟着编译平台走：远端是 Linux 就是大小写敏感的，
/// 把 /home/dev/App 当成 /home/dev/app 的兄弟目录放进来就是越权。
inline bool equalsIgnoreCaseOnHost(const QString& a, const QString& b, bool remote)
{
    if (remote)
        return a == b;
#ifdef Q_OS_WIN
    return a.compare(b, Qt::CaseInsensitive) == 0;
#else
    return a == b;
#endif
}

/// 目录前缀匹配，带分隔符边界。少了这道边界，工程 /home/dev/app 会匹配上
/// /home/dev/apptest/secret —— 兄弟目录越权。AIChatDialog 里原本只有这一处写对了。
inline bool startsWithDir(const QString& dir, const QString& absPath, bool remote)
{
    if (dir.isEmpty() || absPath.isEmpty())
        return false;
    const QString d = QDir::cleanPath(dir);
    const QString p = QDir::cleanPath(absPath);
    if (p.length() == d.length())
        return equalsIgnoreCaseOnHost(p, d, remote);
    if (p.length() < d.length())
        return false;
    // 根目录是所有绝对路径的前缀（等长分支只覆盖 p=="/" 本身）。
    if (d == QLatin1String("/"))
        return true;
    const QChar sep = p.at(d.length());
    // 远端只认 '/'；本地（Windows）同时认 '/' 与 '\\'。
    // 旧写法 `(!remote && sep != '\\')` 在 remote=true 时守卫恒假，
    // /home/dev/app 能放行进 /home/dev/apptest。
    if (sep != QLatin1Char('/') && (remote || sep != QLatin1Char('\\')))
        return false;
    return equalsIgnoreCaseOnHost(p.left(d.length()), d, remote);
}

/// absPath 是否落在 dirs 中的某一个之内（含目录本身）。
inline bool containsAny(const QStringList& dirs, const QString& absPath, bool remote)
{
    for (const QString& d : dirs)
        if (!d.isEmpty() && startsWithDir(d, absPath, remote))
            return true;
    return false;
}

}  // namespace ProjectPath

#endif  // PROJECTPATHMATH_H
