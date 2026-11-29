#include "BashPermissionEvaluator.h"
#include "BashArity.h"
#include "AIChatHelper.h"
#include "ProjectPathMath.h"
// shellIsGitBash()：find 的接管判据跟执行层 shell 有关（Git Bash 保留 GNU find）。
#include "ShellResolver.h"
#include <QRegularExpression>
#include <QFileInfo>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <algorithm>

namespace ShellToolSets {

const QSet<QString> CWD = {
    QStringLiteral("cd"), QStringLiteral("chdir"),
    QStringLiteral("popd"), QStringLiteral("pushd"),
    QStringLiteral("push-location"), QStringLiteral("set-location")
};

const QSet<QString> FILES = {
    // CWD commands also count as FILES for cwd tracking
    QStringLiteral("cd"), QStringLiteral("chdir"),
    QStringLiteral("popd"), QStringLiteral("pushd"),
    QStringLiteral("push-location"), QStringLiteral("set-location"),
    // File operations
    QStringLiteral("rm"), QStringLiteral("cp"), QStringLiteral("mv"),
    QStringLiteral("mkdir"), QStringLiteral("touch"),
    QStringLiteral("chmod"), QStringLiteral("chown"),
    QStringLiteral("cat"),
    // PowerShell file ops
    QStringLiteral("get-content"), QStringLiteral("set-content"),
    QStringLiteral("add-content"), QStringLiteral("copy-item"),
    QStringLiteral("move-item"), QStringLiteral("remove-item"),
    QStringLiteral("new-item"), QStringLiteral("rename-item"),
};

const QSet<QString> CMD_FILES = {
    QStringLiteral("copy"), QStringLiteral("del"),
    QStringLiteral("dir"), QStringLiteral("erase"),
    QStringLiteral("md"), QStringLiteral("mkdir"),
    QStringLiteral("move"), QStringLiteral("rd"),
    QStringLiteral("ren"), QStringLiteral("rename"),
    QStringLiteral("rmdir"), QStringLiteral("type"),
};

} // namespace ShellToolSets

namespace {

// 搜索/枚举策略（与 ZCode 对齐）：dedicated 工具（glob，以及无 shell agent 的 grep
// 工具；ripgrep 后端、工程 exclude 规则、权限检查）优先；有 bash 的 agent 内容搜索走
// shell 的 grep 函数（随包 ugrep）。shell 只保留"非递归、单目标"的一次性形态。
// 拒绝面只保留递归/全仓形态（`Get-ChildItem -Recurse`、`dir /s`、`findstr /s`、
// `git grep`）：它们既绕开工程 exclude 规则和权限检查，输出体积也不是一次 round trip
// 能承受的；而单文件 `Select-String -Path a.cs -Pattern X` 这类工具表达力覆盖不到的
// 一步，拦下来的代价同样是一整个 round trip，收益不成正比。
// 嵌套 shell payload（`powershell -Command "..."`、`cmd /c`、`bash -c`）与 .ps1/.bat/
// .cmd/.sh 脚本**不再单列严格档**：它们与顶层命令行走同一套判据（见 narrowedScanDenied）。
// 曾经"嵌套一律拒绝"的代价是自相矛盾——顶层放行的一层 `dir`、单文件 `Select-String`，
// 套一层 `-Command` 就被拒，而模型给命令加包装往往只是因为参数里有空格或 `&&`。
// Kept in one place so the AST check, the narrowed raw scan and the script-content scan
// cannot drift apart again.
const QSet<QString>& shellEnumCommands()
{
    static const QSet<QString> kCommands = {
        QStringLiteral("get-childitem"), QStringLiteral("gci"),
        QStringLiteral("dir"), QStringLiteral("ls")
    };
    return kCommands;
}

// 递归枚举标记：Get-ChildItem -Recurse / dir /s / ls -R。tokens 已转小写，
// `-R` 与 `-r` 同形（ls -r 是反序，极罕见，按递归处理偏保守可接受）。
bool hasRecursiveEnumFlag(const QStringList& lowerTokens)
{
    for (const QString& t : lowerTokens) {
        if (t == QStringLiteral("-recurse") || t == QStringLiteral("-recurse:")
            || t == QStringLiteral("/s") || t == QStringLiteral("-r")
            || t == QStringLiteral("--recursive"))
            return true;
    }
    return false;
}

// 递归搜索标记：grep 的短 flag 可合并（-rn / -ri），r 在 grep 里就是 recursive；
// findstr 只有 /s（/r 是正则，不是递归）；Select-String 没有递归 flag —— 它的递归
// 形态来自 `Get-ChildItem -Recurse | Select-String`，由枚举规则那一侧拦住。
bool hasRecursiveSearchFlag(const QString& cmdName, const QStringList& lowerTokens)
{
    if (cmdName == QStringLiteral("findstr"))
        return lowerTokens.contains(QStringLiteral("/s"));
    if (cmdName != QStringLiteral("grep"))
        return false;
    for (const QString& t : lowerTokens) {
        if (t == QStringLiteral("--recursive") || t == QStringLiteral("-recurse"))
            return true;
        if (t.size() >= 2 && t.startsWith(QLatin1Char('-'))
            && !t.startsWith(QStringLiteral("--")) && t.contains(QLatin1Char('r')))
            return true;
    }
    return false;
}

// shell 侧 grep / rg / find 的放行判据（与 FileToolEngine 注入的 prelude 一一对应，
// 每次 shell 启动前注入；PowerShell 走 function，Git Bash 走 shell function）：
//   - grep：转发随包 ugrep.exe（GNU grep 语义 + --ignore-files），rg：转发随包 rg.exe。
//     只要对应二进制随包存在，命令真正跑的就是带 ignore 规则的引擎，“绕过 exclude 规则”
//     这个拒绝理由不成立 —— 放行。二进制缺失的机器仍按旧规则拒绝（那条路径上真的是
//     系统 grep，或者干脆没有 grep）。
//   - find：两个档位都放行，理由不同。
//       Git Bash — 不接管 find（对齐 ZCode 的 shouldWrapFind：它也只是"不包 find"，
//                   不是"禁止 find"），模型拿到真 GNU find。代价是不读 .gitignore，
//                   提示词里要求优先用 glob。
//       PowerShell — find 被预置段翻译成 `rg --files`（同引擎、同 ignore 语义），
//                   等价于 glob，拒绝理由不成立。
//   - mdfind：转发不到任何引擎，始终拒绝。
//
// 注意范围：嵌套 shell（pwsh -Command "..."、bash -c "..."）与 .ps1/.sh 脚本**拿不到**
// 预置段，内层没有 grep 这个函数（PowerShell 档会 CommandNotFound，Git Bash 档退化成
// 系统 grep、不读 ignore 规则）。这是运行时差异，不是拒绝理由：判据与顶层命令一致，
// 提示词里只建议"能在顶层跑就别套一层"。
bool shellBundledToolExists(const char* name)
{
    static QHash<QString, bool> cache;
    const QString path = QCoreApplication::applicationDirPath() + QLatin1Char('/')
                         + QLatin1String(name);
    auto it = cache.constFind(path);
    if (it != cache.constEnd())
        return it.value();
    const bool exists = QFileInfo::exists(path);
    cache.insert(path, exists);
    return exists;
}

bool shellGrepShimActive()
{
    return shellBundledToolExists("ugrep.exe");
}

bool shellRgShimActive()
{
    return shellBundledToolExists("rg.exe");
}

bool shellFindShimActive()
{
    // 两个档位都放行，但理由不同：
    //   Git Bash — 不接管 find，模型拿到的是真正的 GNU find。对齐 ZCode 的
    //              shouldWrapFind：它也只是"不包 find"，不是"禁止 find"。
    //              代价是这条路径不读 .gitignore，所以提示词里要求优先用 glob。
    //   PowerShell — find 被预置段翻译成 `rg --files`（同引擎、同 ignore 语义），
    //              等价于 glob，拒绝理由不成立。
    if (shellIsGitBash())
        return true;
    return shellBundledToolExists("rg.exe");
}

QString shellSearchDeniedMessage()
{
    return QStringLiteral(
        "This shell search form is disabled: it scans recursively without the project's "
        "ignore rules (findstr /s, `Get-ChildItem -Recurse | Select-String`, `git grep`). "
        "Use the shell grep function instead: it runs the bundled ugrep with the project's "
        "ignore rules (--ignore-files), so node_modules / build / .git never show up, and it "
        "keeps GNU grep semantics (BRE by default, -E/-P/--include/--exclude native). "
        "`rg` likewise runs the bundled ripgrep.");
}

QString shellEnumDeniedMessage()
{
    return QStringLiteral(
        "Recursive directory enumeration through the shell is disabled: use the glob "
        "tool instead (pattern such as \"**/*.cs\" honours the project's exclude rules "
        "and returns path, size in bytes and last-modified time), or the read tool with "
        "the directory path. A one-level `dir`/`ls` is allowed, as are plain existence "
        "checks (`test -f` in bash, `Test-Path` in PowerShell).");
}

} // namespace

BashPermissionEvaluator::BashPermissionEvaluator(const QString& projectDir,
                                                  const QString& worktreeDir,
                                                  PermissionEngine& engine,
                                                  const SandboxConfig& sandbox,
                                                  bool autoAllowAll,
                                                  const QSharedPointer<IRemoteFileSystem>& remoteFs)
    : m_projectDir(projectDir)
    , m_worktreeDir(worktreeDir)
    , m_remoteFs(remoteFs)
    , m_permissionEngine(engine)
    , m_sandboxConfig(sandbox)
    , m_autoAllowAll(autoAllowAll)
{
    m_astParser.init();
}

BashPermissionEvaluator::ShellKind BashPermissionEvaluator::detectShellKind(const QString& shellName) const
{
    QString name = shellName.toLower();
    if (name.contains(QStringLiteral("powershell")) || name.contains(QStringLiteral("pwsh")))
        return ShellPowerShell;
    if (name.contains(QStringLiteral("cmd")) || name.contains(QStringLiteral("command")))
        return ShellCmd;
    return ShellBash;
}

QString BashPermissionEvaluator::unquote(const QString& text) const
{
    if (text.length() < 2) return text;
    QChar first = text[0];
    QChar last = text[text.length() - 1];
    if ((first == QLatin1Char('"') || first == QLatin1Char('\'')) && first == last)
        return text.mid(1, text.length() - 2);
    return text;
}

bool BashPermissionEvaluator::isDynamicArg(const QString& text, ShellKind kind) const
{
    if (text.startsWith(QLatin1Char('(')) || text.startsWith(QStringLiteral("@(")))
        return true;
    if (text.contains(QStringLiteral("$(")) || text.contains(QStringLiteral("${")) || text.contains(QLatin1Char('`')))
        return true;
    if (kind == ShellPowerShell)
        return text.contains(QLatin1Char('$'));
    return text.contains(QLatin1Char('$'));
}

QString BashPermissionEvaluator::resolveArgPath(const QString& arg, const QString& cwd, ShellKind kind) const
{
    QString text = unquote(arg);

    // Home expansion for ~
    if (text == QStringLiteral("~"))
        text = QDir::homePath();
    else if (text.startsWith(QStringLiteral("~/")))
        text = QDir::homePath() + text.mid(1);

    // Get prefix before first glob character
    static const QRegularExpression globRe(QStringLiteral("[?*[]"));
    int globIdx = text.indexOf(globRe);
    QString file = (globIdx >= 0) ? text.left(globIdx) : text;

    if (file.isEmpty() || isDynamicArg(file, kind))
        return {};

    // Resolve relative/absolute path
    if (m_remoteFs) {
        // 远端是纯字符串运算：QFileInfo 在 Windows 上会把 /home/dev/app 判成相对路径
        // 并拼上本地盘符，之后跟工程目录的比较就永远对不上。
        // '~' 保留原样——对端的家目录本机不知道，展开成本地 C:\Users\... 更糟。
        if (text.startsWith(QLatin1Char('~')))
            return {};
        return ProjectPath::absolute(cwd.isEmpty() ? m_projectDir : cwd, file, true);
    }
    QFileInfo fi(file);
    if (fi.isAbsolute())
        return QDir::cleanPath(fi.absoluteFilePath());

    if (!cwd.isEmpty()) {
        QDir base(cwd);
        return QDir::cleanPath(base.absoluteFilePath(file));
    }

    return QDir::cleanPath(fi.absoluteFilePath());
}

QStringList BashPermissionEvaluator::argPathParts(const AstCommand& cmd, const QString& /*cwd*/, ShellKind kind) const
{
    QStringList paths;
    QStringList tokens;
    for (const auto& p : cmd.parts)
        tokens.append(p.text);

    if (tokens.isEmpty())
        return paths;

    for (int i = 1; i < tokens.size(); ++i) {
        const QString& token = tokens[i];
        if (token.startsWith(QLatin1Char('-')))
            continue;
        if (kind == ShellCmd && token.startsWith(QLatin1Char('/')))
            continue;
        // Windows 单字母开关（/c /d /k /q 等）会被误解析为盘符根路径（如 /d → "D:/d"），
        // 统一跳过；长路径（如 /c/Program Files 的 MSYS 风格）不受影响。
        // 远端不适用：对端 '/' 一定是根目录，'cat /e' 这种真实外部路径不能漏判。
        if (!m_remoteFs && token.startsWith(QLatin1Char('/')) && token.length() <= 3)
            continue;
        if (tokens[0] == QStringLiteral("chmod") && token.startsWith(QLatin1Char('+')))
            continue;
        paths.append(token);
    }
    return paths;
}

// 命令自身是否是一个"程序文件"（可执行文件/带路径的命令）：
// 是 → 该命令只是启动一个程序，不读写文件数据。
bool BashPermissionEvaluator::isProgramFileCommand(const QString& token) const
{
    QString t = unquote(token).toLower();
    if (t.endsWith(QStringLiteral(".exe")) || t.endsWith(QStringLiteral(".com"))
        || t.endsWith(QStringLiteral(".bat")) || t.endsWith(QStringLiteral(".cmd")))
        return true;
    return t.contains(QLatin1Char('\\')) || t.contains(QLatin1Char('/'))
        || t.contains(QLatin1Char(':'));
}

bool BashPermissionEvaluator::containsPath(const QString& filePath) const
{
    if (filePath.isEmpty())
        return false;

    const bool remote = !m_remoteFs.isNull();
    const QString absPath = ProjectPath::absolute(m_projectDir, filePath, remote);
    if (!ProjectPath::isAbsolute(absPath, remote))
        return false;

    QStringList roots;
    roots << m_projectDir;
    // Worktree check (mirrors OpenCode's containsPath checking ctx.worktree)
    if (!m_worktreeDir.isEmpty() && m_worktreeDir != QStringLiteral("/"))
        roots << m_worktreeDir;
    return ProjectPath::containsAny(roots, absPath, remote);
}

bool BashPermissionEvaluator::isPathDenied(const QString& filePath) const
{
    if (m_sandboxConfig.m_denyReadPaths.isEmpty()) return false;
    const bool remote = !m_remoteFs.isNull();
    const QString absPath = QDir::cleanPath(ProjectPath::absolute(m_projectDir, filePath, remote));
    for (const auto& denied : m_sandboxConfig.m_denyReadPaths) {
        QString normalizedDenied = QDir::cleanPath(denied);
        if (!remote && normalizedDenied.startsWith(QStringLiteral("~/")))
            normalizedDenied = QDir::homePath() + normalizedDenied.mid(1);
        if (ProjectPath::startsWithDir(normalizedDenied, absPath, remote))
            return true;
    }
    return false;
}

BashPermissionEvalResult BashPermissionEvaluator::evaluate(const QString& command,
                                                            const QString& cwd)
{
    BashPermissionEvalResult result;

    if (command.isEmpty())
        return result;

    QString workDir = cwd;
    if (workDir.isEmpty())
        workDir = m_projectDir;

    // Parse using tree-sitter AST (mirrors OpenCode's parse())
    QVector<AstCommand> astCmds = m_astParser.parseCommands(command);

    // ═══ 搜索/枚举策略：工具优先，只拦递归与绕过形态 ═══
    // 放行：单文件/单目录的非递归一次性搜索（Select-String -Path a.cs、grep X a.cs、
    //       findstr X a.cs），以及单层 dir/ls/Get-ChildItem；find 两个档位都放行
    //       （见 shellFindShimActive，Git Bash 真 GNU find / PowerShell 翻译成 rg --files）。
    // 拒绝：递归/全仓形态（git grep、findstr /s、Get-ChildItem -Recurse | Select-String、
    //       Get-ChildItem -Recurse、dir /s、ls -R、mdfind）——它们绕开工程 exclude
    //       规则与权限检查。
    // 同一套判据覆盖嵌套 shell payload 与脚本：`powershell -Command "..."`、`cmd /c`、
    // `bash -c "..."`、.ps1/.bat/.cmd/.sh 不再单列更严的档位（见 narrowedScanDenied）。
    for (const auto& astCmd : astCmds) {
        QStringList tokens = m_astParser.getPartTexts(astCmd);
        if (tokens.isEmpty()) continue;
        QStringList lower;
        lower.reserve(tokens.size());
        for (const QString& t : tokens) lower.append(t.toLower());
        const QString cmdName = lower[0];

        // find 本身就是遍历器，没有"单目标"形态；mdfind 扫全盘索引。
        // find 现在两个档位都放行（见 shellFindShimActive）：Git Bash 保留真正的 GNU find
        // —— 对齐 ZCode 的 shouldWrapFind，它是"不接管"而不是"禁止"，代价是这条路径
        // 不读 .gitignore，所以提示词里要求优先用 glob；PowerShell 档则翻译成
        // `rg --files`，与 glob 同引擎、同 ignore 语义。
        // mdfind（Spotlight）转发不到 rg，始终拒绝。
        if (cmdName == QStringLiteral("find") || cmdName == QStringLiteral("mdfind")) {
            const bool shimmed = cmdName == QStringLiteral("find") && shellFindShimActive();
            if (!shimmed) {
                result.denied = true;
                result.error = shellEnumDeniedMessage();
                return result;
            }
        }

        // rg / git grep 默认递归，等价于全仓搜索。
        // - 裸 rg：已被 shell 接管成随包 rg.exe 的转发，放行；
        // - git grep：是 git 的子命令，接管覆盖不到，仍然拒绝。
        if (cmdName == QStringLiteral("rg")
            || (cmdName == QStringLiteral("git") && lower.size() > 1
                && lower[1] == QStringLiteral("grep"))) {
            const bool shimmed = cmdName == QStringLiteral("rg") && shellRgShimActive();
            if (!shimmed) {
                result.denied = true;
                result.error = shellSearchDeniedMessage();
                return result;
            }
        }

        const bool isSearch = cmdName == QStringLiteral("grep")
            || cmdName == QStringLiteral("findstr")
            || cmdName == QStringLiteral("select-string")
            || cmdName == QStringLiteral("sls");
        if (isSearch && hasRecursiveSearchFlag(cmdName, lower)) {
            // grep 被接管后放行；findstr / Select-String / sls 由宿主 shell 内置，
            // 转发不到 rg，仍然拒绝（它们才是真正绕过 ignore 规则的那条路）。
            const bool shimmed = cmdName == QStringLiteral("grep") && shellGrepShimActive();
            if (!shimmed) {
                result.denied = true;
                result.error = shellSearchDeniedMessage();
                return result;
            }
        }

        if (shellEnumCommands().contains(cmdName) && hasRecursiveEnumFlag(lower)) {
            result.denied = true;
            result.error = shellEnumDeniedMessage();
            return result;
        }
    }

    // ═══ 原始文本兜底扫描 ═══
    // AST 只认"首命令"，赋值/字符串拼接里的命令会漏网（`$x = Get-ChildItem -Recurse ...`）。
    // 只留一档：整条命令行（嵌套 payload 的原文也在这条命令行里）只找递归/全仓形态，
    // 单文件搜索与单层列举照样放过。嵌套 shell 与脚本内容走同一个 lambda —— 两档并存时
    // 它们必然漂移，实测漂成了"顶层放行的一层 dir、单文件 Select-String，套一层 -Command
    // 就被拒"，而模型加这层包装往往只是因为参数里有空格或 `&&`。
    auto narrowedScanDenied = [](const QString& text, BashPermissionEvalResult& r) -> bool {
        // 窗口内找递归 flag；`/s` 前必须有空白，避免把 `...\dir\src` 这类路径当成 dir /s。
        static const QRegularExpression kRecursiveEnum(
            QStringLiteral("(?<![\\w.-])(?:get-childitem|gci)\\b[^\\r\\n;|&]{0,160}?-recurse\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kRecursiveDir(
            QStringLiteral("\\bdir\\b[^\\r\\n;|&]{0,160}?\\s/s\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kRecursiveLs(
            QStringLiteral("\\bls\\b[^\\r\\n;|&]{0,160}?\\s-r\\b"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kRecursiveFindstr(
            QStringLiteral("\\bfindstr\\b[^\\r\\n;|&]{0,160}?\\s/s\\b"),
            QRegularExpression::CaseInsensitiveOption);
        // `git grep` / `mdfind` 本来由上面的 AST 档拦，但 AST 只看首命令；放开嵌套后
        // `bash -c "git grep ..."` 会整条溜过去，所以原文档要补上这两个形态。
        // 只认"git 后面跟 subcommand"的形状：`git log --grep=fix`、`-m "use grep"` 不算；
        // 命令名后面必须跟空白，否则 `mdfind.md` / `git grep.txt` 这类路径会被误判。
        static const QRegularExpression kGitGrep(
            QStringLiteral("\\bgit\\b\\s+(?:-{1,2}\\S+\\s+(?:[^\\s\"]\\S*\\s+)?)*grep\\b(?=\\s|$)"),
            QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kMdfind(
            QStringLiteral("\\bmdfind\\b(?=\\s|$)"),
            QRegularExpression::CaseInsensitiveOption);
        const bool enumHit = kRecursiveEnum.match(text).hasMatch()
            || kRecursiveDir.match(text).hasMatch() || kRecursiveLs.match(text).hasMatch()
            || kMdfind.match(text).hasMatch();
        if (enumHit) {
            r.denied = true;
            r.error = shellEnumDeniedMessage();
            return true;
        }
        if (kRecursiveFindstr.match(text).hasMatch() || kGitGrep.match(text).hasMatch()) {
            r.denied = true;
            r.error = shellSearchDeniedMessage();
            return true;
        }
        return false;
    };

    // -EncodedCommand <base64>：PowerShell 约定 UTF-16LE 编码的 base64。
    // 解码后按同一档扫描 —— 编码只是换了个壳，递归形态照样要拦（明文能拦住的没理由
    // 让 base64 版跑掉），单文件/单层形态照旧放行。
    static const QRegularExpression kEncodedCmd(
        QStringLiteral("\\b-Enc(?:odedCommand)?\\s+([A-Za-z0-9+/=]{16,})"),
        QRegularExpression::CaseInsensitiveOption);
    auto encM = kEncodedCmd.match(command);
    if (encM.hasMatch()) {
        const QByteArray raw = QByteArray::fromBase64(encM.captured(1).toLatin1());
        QString decoded = QString::fromRawData(reinterpret_cast<const QChar*>(raw.constData()),
                                               static_cast<qsizetype>(raw.size() / 2));
        if (decoded.contains(QChar(0xFFFD)))
            decoded = QString::fromUtf8(raw);   // 不是 UTF-16LE 就按 UTF-8 试
        if (narrowedScanDenied(decoded, result))
            return result;
    }

    if (narrowedScanDenied(command, result))
        return result;

    // 脚本内容不在命令行里，本地工程时读文件内容扫一遍（脚本通常由 write 工具在
    // 同轮先落盘）。远端不读（SFTP round-trip 不能花在 GUI 线程上），只扫命令行本身。
    // 判据与命令行同一档：脚本本身合法（`cmd /c build.bat` 放行），只有脚本里藏着
    // 递归/全仓形态才拒 —— 否则"写个 .ps1 绕过"仍然是把拦截变成一次 round trip。
    // 只认 -File 会漏掉调用运算符写法（`& .\x.ps1`、`.\x.ps1`、`cmd /c x.bat`），
    // 所以扫命令行里出现的**任意**脚本路径，带引号（可含空格）与裸 token 都收；
    // 最多读 5 个文件，避免病态命令行。
    if (!m_remoteFs) {
        static const QRegularExpression kScriptPath(
            QStringLiteral("\"([^\"\\r\\n]+\\.(?:ps1|bat|cmd|sh))\""
                           "|([^\\s\"'|;&<>]+\\.(?:ps1|bat|cmd|sh))"),
            QRegularExpression::CaseInsensitiveOption);
        auto scriptIt = kScriptPath.globalMatch(command);
        int scanned = 0;
        while (scriptIt.hasNext() && scanned < 5) {
            const auto scriptM = scriptIt.next();
            const QString scriptPath = (scriptM.captured(1).isEmpty()
                                            ? scriptM.captured(2) : scriptM.captured(1)).trimmed();
            if (scriptPath.isEmpty()) continue;
            ++scanned;
            QFile sf(scriptPath.startsWith(QLatin1Char('/')) || scriptPath.contains(QLatin1Char(':'))
                         ? scriptPath : workDir + QLatin1Char('/') + scriptPath);
            if (!sf.open(QIODevice::ReadOnly | QIODevice::Text)) continue;
            // 只扫前 256KB：脚本再大也几乎不可能是合法用途
            const QByteArray body = sf.read(256 * 1024);
            sf.close();
            BashPermissionEvalResult scriptResult;
            if (narrowedScanDenied(QString::fromUtf8(body), scriptResult)) {
                result.denied = true;
                result.error = QStringLiteral(
                    "The script %1 contains a recursive search or enumeration form "
                    "(Get-ChildItem -Recurse / dir /s / ls -R / findstr /s / git grep): use the "
                    "shell grep function or the glob tool instead — wrapping a recursive scan in "
                    "a script is still denied.").arg(scriptPath);
                return result;
            }
        }
    }

    // ═══ 预扫描：命令链是否"只启动程序" ═══
    // 程序文件（可执行文件/带路径命令）与 cd 类导航命令视为中性；
    // 只要出现一个"裸命令名"（make/npm/git…）或文件数据操作命令，整条链就不是纯启动。
    // 纯启动链（如 cd /d D:\Tools && app.exe、cmd.exe /c C:\Tools\app.exe）只是运行
    // 沙盒外的程序，不读写外部文件数据 → 免 external_directory/bash 确认。
    // (ponytail: 无法预知被启动程序会做什么，但权限弹窗本就不拦截程序行为——exe 以用户
    // 权限运行，弹窗只拦 AI 的文件数据操作；纯 cd 链同样豁免，因为每次 bash 调用都是
    // 独立进程，cd 不跨调用生效。)
    bool chainLaunchOnly = !astCmds.isEmpty();
    for (const auto& astCmd : astCmds) {
        QStringList tokens = m_astParser.getPartTexts(astCmd);
        if (tokens.isEmpty()) continue;
        QString cmdName = tokens[0].toLower();
        if (ShellToolSets::CWD.contains(cmdName))
            continue;
        if (isProgramFileCommand(tokens[0]))
            continue;
        chainLaunchOnly = false;
        break;
    }

    // Collect paths and patterns (mirrors OpenCode's collect())
    QStringList externalDirs;
    QStringList allResolvedPaths;
    QStringList bashPatterns;
    QStringList bashAlways;

    for (const auto& astCmd : astCmds) {
        QStringList tokens = m_astParser.getPartTexts(astCmd);
        if (tokens.isEmpty()) continue;

        QString cmdName = tokens[0].toLower();
        ShellKind kind = detectShellKind(tokens[0]);
        bool isFilesCmd = ShellToolSets::FILES.contains(cmdName)
            || (kind == ShellCmd && ShellToolSets::CMD_FILES.contains(cmdName));

        // Extract path-like arguments for all commands
        QStringList targetArgs = argPathParts(astCmd, workDir, kind);
        for (const auto& arg : targetArgs) {
            QString resolved = resolveArgPath(arg, workDir, kind);
            if (resolved.isEmpty()) continue;
            allResolvedPaths.append(resolved);
            // 纯启动链中的 cd 只是导航到程序所在目录，不视为外部数据访问
            if (isFilesCmd && !containsPath(resolved)
                && !(chainLaunchOnly && ShellToolSets::CWD.contains(cmdName))) {
                QString dir;
                if (m_remoteFs) {
                    // 本地分支靠一次 stat 区分"目录本身"和"文件的父目录"。这里不做远程
                    // stat：evaluate() 是 GUI 线程调用的（executeAll 里，见 AIChatDialog），
                    // 一次 SFTP round-trip 就是一次界面冻结。
                    // 取路径本身而不是父目录，是因为两者里只有它是**收窄**的：
                    // 父目录会连兄弟目录一起写进 "always"，而 always 会持久化。
                    dir = resolved;
                } else {
                    QFileInfo fi(resolved);
                    dir = fi.isDir() ? resolved : fi.absolutePath();
                }
                externalDirs.append(dir);
            }
        }

        // OpenCode: add pattern if tokens exist and command is not a CWD-only command
        if (!tokens.isEmpty() && (!cmdName.isEmpty()
            && !ShellToolSets::CWD.contains(cmdName))) {
            // Source: for redirected_statement, use parent text
            bashPatterns.append(astCmd.source);

            // Always: use BashArity prefix + " *"
            QStringList arityPrefix = BashArity::prefix(tokens);
            bashAlways.append(arityPrefix.join(QLatin1Char(' ')) + QStringLiteral(" *"));
        }
    }

    // Check CWD itself for external directory
    // 纯启动链不因 workdir 在沙盒外而弹权限（见上方 chainLaunchOnly 注释）
    if (!workDir.isEmpty() && !containsPath(workDir) && !chainLaunchOnly) {
        externalDirs.append(workDir);
    }

    // ═── OpenCode-style two-phase ask ──╮
    // 去重后的外部目录集合（Phase A/B 共用）
    QStringList uniqueDirs;
    for (const auto& d : externalDirs) {
        if (!uniqueDirs.contains(d))
            uniqueDirs.append(d);
    }
    // 所有外部目录都在程序自身可信路径（AppData 数据/系统 Temp）下，视为免确认
    const bool remoteMode = !m_remoteFs.isNull();
    const bool allExtInAppDataOrTemp = !uniqueDirs.isEmpty()
        && std::all_of(uniqueDirs.begin(), uniqueDirs.end(),
            [remoteMode](const QString& d) { return AIChatHelper::isInAppDataOrTempDir(d, remoteMode); });

    // Phase A: external_directory first
    if (!externalDirs.isEmpty()) {
        PermissionRequest extReq;
        extReq.permission = QStringLiteral("external_directory");
        for (const auto& dir : uniqueDirs) {
            extReq.patterns.append(dir);
            // Always allow both the directory itself and its children
            extReq.always.append(dir);
            extReq.always.append(dir + QStringLiteral("/*"));
        }

        PermissionAction extAction = m_permissionEngine.evaluateAll(extReq);
        if (extAction == PermissionAction::Deny) {
            result.denied = true;
            result.error = QStringLiteral("Access denied: path is outside the project directory.");
            return result;
        } else if (extAction == PermissionAction::Ask) {
            bool autoOk = m_autoAllowAll
                || m_sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess
                // 程序数据目录（全局记忆等程序自身数据）视为可信，免外部目录确认
                || allExtInAppDataOrTemp
                || (m_sandboxConfig.m_autoAllowNonSystemPaths
                    && std::none_of(uniqueDirs.begin(), uniqueDirs.end(),
                        [remoteMode](const QString& d) { return AIChatHelper::isSystemDirectory(d, remoteMode); }));
            if (!autoOk) {
                result.needAsk = true;
                result.permissionName = QStringLiteral("external_directory");
                result.displayPattern = uniqueDirs.join(QStringLiteral(", "));
                result.alwaysPattern = extReq.always.join(QStringLiteral("\n"));
                return result;
            }
        }
    }

    // Phase B: bash permission (only if no earlier error/interactive blocked)
    // 纯启动链等同"项目内"处理：程序启动不需要 bash 确认
    bool isWithinProject = chainLaunchOnly
        || (!workDir.isEmpty() && containsPath(workDir) && externalDirs.isEmpty());
    if (!bashPatterns.isEmpty() && !isWithinProject) {
        PermissionRequest bashReq;
        bashReq.permission = QStringLiteral("bash");
        bashReq.patterns = bashPatterns;
        bashReq.always = bashAlways;

        PermissionAction bashAction = m_permissionEngine.evaluateAll(bashReq);
        if (bashAction == PermissionAction::Deny) {
            result.denied = true;
            result.error = QStringLiteral("Command is not permitted by security policy.");
            return result;
        } else if (bashAction == PermissionAction::Ask) {
            bool autoOk = m_autoAllowAll
                || m_sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess
                // 命令目标均在程序自身可信路径（AppData/Temp）下，免 bash 确认
                || allExtInAppDataOrTemp;
            if (!autoOk) {
                result.needAsk = true;
                result.permissionName = QStringLiteral("bash");
                result.displayPattern = command;
                result.alwaysPattern = bashAlways.join(QStringLiteral("\n"));
                return result;
            }
        }
    }

    // Path blacklist check on resolved paths (was BashCommandParser)
    for (const auto& path : allResolvedPaths) {
        if (isPathDenied(path)) {
            result.denied = true;
            result.error = QStringLiteral("Access denied: path \"%1\" is restricted.").arg(path);
            return result;
        }
    }

    return result;
}
