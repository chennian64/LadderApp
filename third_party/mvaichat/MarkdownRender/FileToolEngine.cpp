#include "FileToolEngine.h"
#include "ScreenCoordMath.h"
// 执行层 shell 探测（Git Bash / PowerShell / sh）。header-only，不加编译单元。
#include "ShellResolver.h"
// 文本编码探测与保真写回（对齐 ZCode adapters/fs/text-metadata.ts）。
// 探测结果只留在工具内部，模型永远看到 Unicode 逻辑文本。
#include "TextEncoding.h"
// 内嵌 ripgrep 引擎的 C ABI（实现在 rg_bridge/，Rust staticlib）。
// 头文件恒包含、调用点用 MV_EMBEDDED_RG 包住：.lib 没编出来时工程照样能过，
// grep 自动退回 rg.exe 路径。
#include "RgBridge.h"
// 命令的进程树容器（Job Object / 进程组）。与 BackgroundCommandManager 共用一份实现：
// taskkill /T 对 Git Bash 无效这条坑只该踩一次。header-only，不加编译单元。
#include "ProcessJob.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDirIterator>
#include <QDateTime>
#include <QElapsedTimer>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTimer>
#include <QStorageInfo>
#include <QByteArray>
#include <QCryptographicHash>
#include <QThread>
#include <QThreadPool>
#include <QMutex>
#include <QMutexLocker>
#include <QStringDecoder>
#include <QLocale>
#include <QStandardPaths>
#include <QCollator>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QRegularExpression>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QPixmap>
#include <QImage>
#include <QBuffer>
#include <QRect>
#include <QCursor>
#include <QPainter>
#include <QClipboard>
#include <QVector>
#include <functional>
#include <utility>
#include <algorithm>
#include <stdexcept>

// 进程组收尾（Unix）：ProcessJob::terminate 用 kill(-pid) 连组杀，
// 前提是子进程在 start 前已 setpgid(0,0) 自立门户 —— 见 executeShell。
#ifdef Q_OS_UNIX
#  include <signal.h>
#  include <unistd.h>
#endif

// ── 输入模拟平台头文件 ──
#ifdef Q_OS_WIN
#  include <windows.h>
#  include <UIAutomationClient.h>  // 仅 vtable 接口声明；GUID 手工定义，不链 UIA 导入库
#elif defined(Q_OS_LINUX)
#  include <X11/Xlib.h>
#  include <X11/Xatom.h>
#  include <X11/Xutil.h>
#  include <X11/extensions/XTest.h>
#  include <X11/keysym.h>
#  include <X11/keysymdef.h>
// Xlib defines Bool as an object-like macro, which expands inside Qt enum names
// such as QJsonValue::Bool and breaks this TU. Only Bool has to go: True, False,
// None and Success are genuine X11 argument values used below and must stay.
#  undef Bool
#elif defined(Q_OS_MACOS)
#  include <ApplicationServices/ApplicationServices.h>
#  include <Carbon/Carbon.h>
#endif

static const int DEFAULT_READ_LIMIT = 2000;
static const int MAX_LINE_LENGTH = 2000;

// grep 的一条命中/上下文行。三条产出路径（远端 rg 的 --json、内嵌引擎的回调、
// rg 不可用时的 C++ 兜底遍历）共用这一个结构，formatRgResult 才只有一份格式化
// 逻辑 —— 之前远端/本地各写一遍，缩进和排序已经漂过一轮。
struct GrepLineItem
{
    QString path;
    int     line = 0;
    QString text;
    bool    isMatch = true;
};

static const int MAX_BYTES = 50 * 1024;
static const int SAMPLE_BYTES = 4096;

// 编码探测的头部样本。4096 字节可能切在多字节 UTF-8 字符中间，按 ZCode
// detectEncodingFromHead 的做法只补足当前候选：补齐后再严格校验，既不会把
// 采样边界误判成二进制，也不会对真实 EOF 处的残缺序列放宽。
static QByteArray encodingSample(const QByteArray& bytes, int maxBytes = SAMPLE_BYTES)
{
    const QByteArray sample = bytes.left(maxBytes);
    const int missing = TextEnc::utf8CompletionBytes(sample);
    return missing > 0 ? bytes.left(maxBytes + missing) : sample;
}

static QByteArray peekEncodingSample(QFile& file, int maxBytes = SAMPLE_BYTES)
{
    const QByteArray sample = file.peek(maxBytes);
    const int missing = TextEnc::utf8CompletionBytes(sample);
    return missing > 0 ? file.peek(maxBytes + missing) : sample;
}

// 远端 read 的字节上限：SFTP 没有按行取数的便宜办法（分页偏移也得先把前面的字节
// 拉过来），不设上限就会把几百 MB 的文件拖过 WAN 塞进工具结果里。
static const qint64 kRemoteReadCapBytes = 4 * 1024 * 1024;
// 远端检索的整体预算：rg 在大仓库上跑几十秒是正常的，给足但不要无限等。
static const int kRemoteSearchTimeoutMs = 90 * 1000;
// 探测远端 rg 位置：一条 `command -v` 而已，等久了就是链路有问题。
static const int kRemoteProbeTimeoutMs = 8 * 1000;
// 远端图片一次拉取的字节上限：图片最终会被缩到模型分辨率，几十 MB 的原图纯属浪费带宽。
static const qint64 kRemoteMediaCapBytes = 20 * 1024 * 1024;

static const QStringList BINARY_EXTS = {
    ".zip",".tar",".gz",".exe",".dll",".so",".class",".jar",
    ".war",".7z",".doc",".docx",".xls",".xlsx",".ppt",".pptx",
    ".odt",".ods",".odp",".bin",".dat",".obj",".o",".a",".lib",
    ".wasm",".pyc",".pyo"
};

// Directories to skip during grep/glob (opencode style: rg --glob=!.git/*)
static const QStringList IGNORED_DIR_NAMES = {
    QStringLiteral(".git"), QStringLiteral("node_modules"),
    QStringLiteral("__pycache__"), QStringLiteral(".svn"), QStringLiteral(".hg"),
};

// Files to skip during grep (large/binary files that slip past binary detection)
static const QStringList IGNORED_FILE_NAMES = {
    QStringLiteral("*.exe"), QStringLiteral("*.dll"), QStringLiteral("*.obj"), QStringLiteral("*.o"),
    QStringLiteral("*.zip"), QStringLiteral("*.tar"), QStringLiteral("*.gz"),
    QStringLiteral("*.png"), QStringLiteral("*.jpg"), QStringLiteral("*.jpeg"),
    QStringLiteral("*.ico"), QStringLiteral("*.pdf"),
};

static bool hasIgnoredExtension(const QString& fileName)
{
    for (const auto& pattern : IGNORED_FILE_NAMES) {
        if (fileName.endsWith(pattern.mid(1), Qt::CaseInsensitive))
            return true;
    }
    return false;
}

// ============================================================
// 最小 .gitignore / .ignore 匹配器（rg 不可用时的 C++ fallback 用）
//
// 背景：ripgrep 默认就遵循 .gitignore/.ignore/.rgignore（我们从未传 --no-ignore，
// 与 opencode/codex 行为一致）。但 rg 缺失时走的 C++ fallback 之前完全无视
// ignore 文件，会把 train_env/venv/release 等被忽略的大目录也整树扫描 ——
// 这里补齐同一语义，保证两条路径行为一致。
//
// 支持 gitignore 常用语法子集：
//   * 空行、'#' 注释
//   * '!' 前缀：否定（重新包含）
//   * 尾部 '/'：仅匹配目录（子树裁剪在遍历时生效）
//   * 含 '/'（非尾部）的模式：相对该 ignore 文件所在目录锚定
//   * 不含 '/' 的模式：匹配任意层级的同名 basename
//   * '*' '?' '**' glob（'**' 跨目录）
//   未实现：[abc] 字符类、行尾反斜杠转义、'**' 之后的尾随字符细节 —— 常见仓库不受影响
// 规则顺序语义（与 git 一致）：同一 ignore 文件内"最后命中的规则"生效；
// 多层 ignore 文件（子目录/祖先）时，深度最深的文件优先，命中即停。
// ============================================================
static QString gitignoreGlobToRegex(const QString& pat)
{
    QString rx;
    const int n = pat.size();
    for (int i = 0; i < n; ++i) {
        const QChar c = pat.at(i);
        if (c == QLatin1Char('*')) {
            if (i + 1 < n && pat.at(i + 1) == QLatin1Char('*')) {
                if (i + 2 < n && pat.at(i + 2) == QLatin1Char('/')) {
                    rx += QStringLiteral("(?:[^/]+/)*");  // '**/' 匹配零个或多个目录段
                    i += 2;
                } else {
                    rx += QStringLiteral(".*");           // '**' 匹配任意字符
                    i += 1;
                }
                continue;
            }
            rx += QStringLiteral("[^/]*");
        } else if (c == QLatin1Char('?')) {
            rx += QStringLiteral("[^/]");
        } else {
            rx += QRegularExpression::escape(QString(c));
        }
    }
    return rx;
}

struct GitIgnoreRule {
    QString pattern;            // 去否定/尾部斜杠/开头斜杠后的 glob 模式
    bool negate = false;        // 以 '!' 开头 → 重新包含
    bool dirOnly = false;       // 以 '/' 结尾 → 仅匹配目录
    bool anchored = false;      // 含 '/' → 相对 ignore 文件所在目录锚定
    QRegularExpression re;      // 预编译正则
};

struct GitIgnoreFile {
    QString dir;                // ignore 文件所在目录（规范化，'/' 分隔）
    int depth = 0;              // 目录层级（越深优先级越高）
    QList<GitIgnoreRule> rules;
};

static void parseGitIgnoreText(const QString& text, GitIgnoreFile* out)
{
    const QStringList lines = text.split(QLatin1Char('\n'));
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r'))) line.chop(1);
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) continue;
        bool negate = false;
        if (line.startsWith(QLatin1Char('!'))) { negate = true; line.remove(0, 1); }
        while (line.startsWith(QLatin1Char('/'))) line.remove(0, 1);  // 锚定符本身无意义
        if (line.isEmpty()) continue;
        const bool dirOnly = line.endsWith(QLatin1Char('/'));
        if (dirOnly) line.chop(1);
        if (line.isEmpty()) continue;
        const bool anchored = line.contains(QLatin1Char('/'));
        GitIgnoreRule r;
        r.pattern = line;
        r.negate = negate;
        r.dirOnly = dirOnly;
        r.anchored = anchored;
#ifdef Q_OS_WIN
        r.re = QRegularExpression(gitignoreGlobToRegex(line),
                                  QRegularExpression::CaseInsensitiveOption);
#else
        r.re = QRegularExpression(gitignoreGlobToRegex(line));
#endif
        if (r.re.isValid())
            out->rules.append(r);
    }
}

// 把 ignore 文件吸收进列表；返回 true 表示确有规则可生效
static void loadGitIgnoreFile(const QString& path, QList<GitIgnoreFile>* ignores)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    GitIgnoreFile gf;
    gf.dir = QFileInfo(path).absolutePath().replace('\\', '/');
    gf.depth = gf.dir.count(QLatin1Char('/'));
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    parseGitIgnoreText(text, &gf);
    // 仅保留能产生效果的层级（有规则才入表，避免空表占位影响深度排序）
    if (!gf.rules.isEmpty())
        ignores->append(gf);
}

// 收集搜索根及其所有祖先层的 .gitignore/.ignore（与 rg 向上找 ignore 文件一致）
static void collectGitIgnoreFiles(const QString& rootAbs, QList<GitIgnoreFile>* ignores)
{
    QDir d(rootAbs);
    while (d.exists()) {
        const QString dir = d.absolutePath().replace('\\', '/');
        loadGitIgnoreFile(dir + QStringLiteral("/.ignore"), ignores);
        loadGitIgnoreFile(dir + QStringLiteral("/.gitignore"), ignores);
        if (!d.cdUp()) break;   // 到达文件系统根
    }
}

// 深度深 → 浅排序（匹配时深者优先）
static void sortGitIgnoreFiles(QList<GitIgnoreFile>* ignores)
{
    std::stable_sort(ignores->begin(), ignores->end(), [](const GitIgnoreFile& a, const GitIgnoreFile& b) {
        return a.depth > b.depth;
    });
}

// gitignore 判定：relPath 相对搜索结果列出，isDir 标识目录。
// 返回 -1 无判定（继续上层）、0=包含、1=排除。
static int gitIgnoreDecide(const QList<GitIgnoreFile>& ignores, const QString& relPath, bool isDir)
{
    for (const GitIgnoreFile& gf : ignores) {  // 已按深度从深到浅
        // 只处理"覆盖得到"该条目的 ignore 文件（条目位于 ignore 文件所在目录下）
        if (!relPath.startsWith(gf.dir + QStringLiteral("/")) && relPath != gf.dir)
            continue;
        QString rel = relPath.mid(gf.dir.size());
        while (rel.startsWith(QLatin1Char('/'))) rel.remove(0, 1);
        const QString relDir = rel.section(QLatin1Char('/'), 0, -2);
        const QString base = rel.section(QLatin1Char('/'), -1);
        bool hit = false;
        bool exclude = false;
        for (const GitIgnoreRule& r : gf.rules) {
            bool m = false;
            if (r.anchored) {
                m = r.re.match(rel).hasMatch();
            } else {
                m = r.re.match(base).hasMatch();
                if (!m) m = r.re.match(relDir.section(QLatin1Char('/'), -1)).hasMatch();
            }
            if (!m) continue;
            if (r.dirOnly && !isDir) continue;   // 目录规则不影响文件；目录本身已由 BFS 裁剪
            hit = true;
            exclude = !r.negate;                 // 行序内"最后命中生效"
        }
        if (hit) return exclude ? 1 : 0;         // 最近一层既命中即定案
    }
    return -1;
}

struct SearchCandidate {
    QString absPath;   // 规范化 '/' 分隔的绝对路径
    QString relPath;   // 相对搜索根（'/' 分隔）
};

// 通用 fallback 递归遍历：应用 IGNORED_DIR_NAMES + gitignore 目录裁剪 + 深度限制。
// fileFilter 返回 false 的候选文件不入结果；candidates 达到 maxCandidates 后提前停止。
template <typename Filter>
static void walkSearchTree(const QString& rootAbs,
                           int maxDepth /* 最大文件深度，0=仅根层 */,
                           QList<GitIgnoreFile>* ignores,
                           int maxCandidates,
                           Filter fileFilter,
                           QList<SearchCandidate>* out)
{
    QList<QPair<QString, int>> stack;   // 显式栈代替递归，避免深目录栈溢出
    stack.append(qMakePair(rootAbs, 0));
    while (!stack.isEmpty()) {
        const QPair<QString, int> cur = stack.takeLast();
        const QDir dir(cur.first);
        const QFileInfoList entries = dir.entryInfoList(
            QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Readable | QDir::System,
            QDir::DirsFirst);
        // 进入目录时加载该目录自带的 ignore 文件（子目录规则优先）
        const int ignoreBase = ignores->size();
        loadGitIgnoreFile(cur.first + QStringLiteral("/.ignore"), ignores);
        loadGitIgnoreFile(cur.first + QStringLiteral("/.gitignore"), ignores);
        sortGitIgnoreFiles(ignores);

        for (const QFileInfo& info : entries) {
            // 不跟随符号链接（防环 + 性能），与 rg 默认行为一致
            if (info.isSymLink()) continue;
            QString abs = info.absoluteFilePath().replace('\\', '/');
            QString rel = QDir(rootAbs).relativeFilePath(info.absoluteFilePath()).replace('\\', '/');
            int relDepth = cur.second + 1;
            if (info.isDir()) {
                // 硬编码忽略目录名（任意层匹配）
                bool skip = false;
                const QStringList segs = rel.split(QLatin1Char('/'));
                for (const auto& ign : IGNORED_DIR_NAMES)
                    if (segs.contains(ign)) { skip = true; break; }
                if (skip) continue;
                if (gitIgnoreDecide(*ignores, rel, true) == 1) continue;  // 目录被 ignore → 裁剪子树
                if (relDepth >= maxDepth) continue;                       // 深度限制
                stack.append(qMakePair(abs, relDepth));
            } else {
                if (gitIgnoreDecide(*ignores, rel, false) == 1) continue;
                SearchCandidate cand{abs, rel};
                if (!fileFilter(cand)) continue;   // Filter 为模板类型，恒为可调用
                out->append(cand);
                if (out->size() >= maxCandidates) return;
            }
        }
        // 本目录添加上去的 ignore 文件只对本目录子树有效；清掉避免污染兄弟/上级匹配
        ignores->resize(ignoreBase);
    }
}

// 单次 grep 默认返回条数：对齐 ZCode 的 head_limit=250（上限 1000，见 headLimit 解析）。
// 原来是写死 100，模型在稍大的仓库里永远只能看到第一页，只能靠改 pattern 反复试。
static const int DEFAULT_GREP_LIMIT = 250;
static const int MAX_GREP_DEPTH = 10;
static const int MAX_FILE_SIZE_FOR_FAST_READ = 2 * 1024 * 1024; // 2MB — read entire file at once

static QString findBundledExecutable(const QString& exeName, const QString& pathName)
{
    // 1. Check application directory (bundled in installer)
    QString bundled = QCoreApplication::applicationDirPath() + QLatin1Char('/') + exeName;
    if (QFileInfo::exists(bundled))
        return QFileInfo(bundled).absoluteFilePath();
    // 2. Search PATH manually (searchInPath is Qt ≥ 6.10 only)
    QString pathEnv = QProcessEnvironment::systemEnvironment().value(QStringLiteral("PATH"));
    const QStringList dirs = pathEnv.split(QDir::listSeparator(), Qt::SkipEmptyParts);
    auto tryFind = [](const QStringList& searchDirs, const QString& exe) -> QString {
        for (const auto& dir : searchDirs) {
            QString full = dir.trimmed() + QStringLiteral("/") + exe;
            if (QFileInfo::exists(full))
                return QFileInfo(full).absoluteFilePath();
        }
        return {};
    };
    QString found = tryFind(dirs, exeName);
    if (!found.isEmpty()) return found;
    found = tryFind(dirs, pathName);
    if (!found.isEmpty()) return found;
    return {};
}

static QString findRipgrepExecutable()
{
    return findBundledExecutable(QStringLiteral("rg.exe"), QStringLiteral("rg"));
}

static QString findUgrepExecutable()
{
    return findBundledExecutable(QStringLiteral("ugrep.exe"), QStringLiteral("ugrep"));
}

// ── shell 侧搜索接管（对齐 ZCode 的 embedded-search prelude）──
// PowerShell 里没有 grep/find，模型按 Unix 习惯敲 `grep -rn X .` / `find . -name '*.cpp'`
// 只会拿到“无法识别命令”，于是要么退回被禁止的 Select-String，要么白烧一轮。这里定义
// 同名函数：
//   - grep → 随包 ugrep.exe，零翻译（ugrep 本就 grep 兼容），固定前导
//     `-G --ignore-files --hidden -I --exclude-dir=<各VCS>`；bypass 清单里的形态交回
//     系统 grep.exe（不在 PATH 就报清楚），对应 ZCode 的 GREP_BYPASS_CASE_PATTERN。
//   - rg   → 只在系统没有 rg 时转发随包 rg.exe。
//   - find → 继续接管：PowerShell 档没有 GNU find，find.exe 只是行过滤器。文件查找形态
//     （-name/-iname/-maxdepth/-type + 起始目录）翻译成 `rg --files`；管道与 /I /V /C /N
//     形态交回 find.exe（Windows 文本过滤用法）；-exec/-delete/-prune/-regex 等不可译
//     形态明确报错，不用 rg 语义假装支持。评估器对 find 两个档位都放行（见
//     BashPermissionEvaluator::shellFindShimActive）；bypass / 用户授权的调用不经评估器，
//     这段翻译是唯一正确的语义。
//
// 与 grep/glob **工具**不再是同一引擎：工具走内嵌 ripgrep（rg_bridge），shell grep 走
// ugrep，两者只在 .gitignore/exclude 语义上对齐（ZCode 同样是工具=ripgrep WASM、
// shell=ugrep 的组合）。dir / ls 刻意不动：它们在 PowerShell 里本就是 Get-ChildItem
// 的别名，模型也已经习惯，改了反而破坏既有写法。
static QString buildShellSearchPrelude()
{
#ifdef Q_OS_WIN
    static const QString kPrelude = [] {
        const QString rg = findRipgrepExecutable();
        const QString ug = findUgrepExecutable();
        if (rg.isEmpty() && ug.isEmpty())
            return QString();
        // PowerShell 档没有 ZCode 的直接对应物（它的 dialect 只有 cmd/posix/git-bash），
        // 但两档的 prelude 语义必须同构，否则同一个仓库在两种 shell 下结果不同：
        //   grep → ugrep 零翻译 + 同一份 bypass 清单（ZCode GREP_BYPASS_CASE_PATTERN）
        //   rg   → 只在系统没有 rg 时接管
        //   find → 继续接管：PowerShell 档没有 GNU find，find.exe 是行过滤器。
        //          评估器已放行 find（shellFindShimActive：PS 档靠这段翻译成 rg --files）。
        //          保留翻译是因为 bypass / 用户授权的调用不经评估器，那时它是唯一正确的语义。
        auto psQuote = [](QString p) { p.replace(QLatin1Char('\''), QStringLiteral("''")); return p; };
        const QString qRg = psQuote(rg);
        const QString qUg = psQuote(ug);

        QStringList defs;
        if (!ug.isEmpty()) {
            defs << QStringLiteral("$env:MV_UG='%1'").arg(qUg);
            // bypass 判断用 -match（正则）而不是 -like：ZCode 的 `-[!-]*[Zz]*`
            // 依赖否定字符类，PowerShell 的 -like 没有这个语法。
            defs << QStringLiteral(
                "function global:grep { "
                "foreach ($x in $args) { $s=[string]$x; "
                "if ($s -match '^---' -or $s -match '^-@' -or $s -match '^-[^-]*[Zz]' -or "
                "$s -eq '--null' -or $s -eq '--null-data' -or "
                "$s -match '^--?(.*-)?(filter|pager|view|format-open|config|save-config)') "
                // PowerShell 档不一定装 GNU grep（Git 的 grep.exe 不在 Windows PATH 里）。
                // 直接 & grep.exe 会把 CommandNotFoundException 甩给模型，不如说清楚该怎么办。
                "{ if (Get-Command grep.exe -ErrorAction SilentlyContinue) "
                "{ $input | & grep.exe @args } else "
                "{ Write-Error 'grep: this flag has no ugrep equivalent and GNU grep is not on PATH in PowerShell. Run it in Git Bash.' }; "
                "return } }; "
                "if (-not (Get-Command $env:MV_UG -ErrorAction SilentlyContinue)) "
                "{ $input | & grep.exe @args; return }; "
                // $input | 必须保留：管道形态（Get-ChildItem | grep X）下直接执行会让
                // 引擎继承 stdin 并一直等下去（实测把一次调用挂到超时）。
                "$input | & $env:MV_UG -G --ignore-files --hidden -I "
                "--exclude-dir=.git --exclude-dir=.svn --exclude-dir=.hg "
                "--exclude-dir=.bzr --exclude-dir=.jj --exclude-dir=.sl @args }");
        }
        if (!rg.isEmpty()) {
            defs << QStringLiteral("$env:MV_RG='%1'").arg(qRg);
            defs << QStringLiteral(
                "if (-not (Get-Command rg -ErrorAction SilentlyContinue)) { "
                "function global:rg { $input | & $env:MV_RG @args } }");
        }
        if (!rg.isEmpty()) {
            defs << QStringLiteral(
                "function global:find { "
                // 管道形态 = Windows 的文本过滤用法，交回系统 find.exe。
                // find.exe 是老式程序，搜索串**必须**自带双引号：模型写 `find "IPv4"`
                // 时 PowerShell 会把引号剥掉，直接透传得到「参数格式不正确」（实测）。
                // 开关形如 /I /V /C /N 原样保留，其余一律补引号。
                // 先统一组装一份带引号的参数表 $fa：管道形态和 /I 形态都要用，区别只在喂不喂 $input。
                // [char]34 就是双引号，比在 C++ 字符串里写 \\\" 干净。
                "$fa=@(); $fs=$false; foreach ($q in $args) { $s=[string]$q; "
                "if ($s -match '^/[IVCNivcn]$') { $fs=$true }; "
                "if ($s.StartsWith('/')) { $fa += $s } else { $fa += ([string][char]34 + $s + [char]34) } }; "
                "if ($MyInvocation.ExpectingInput) { $input | & find.exe @fa; return } "
                // /I /V /C /N 是 find.exe 自己的开关（文本搜索），不是文件查找形态：
                // 整条命令原样交回，别拿 `-` 的规则去解析它。
                "if ($fs) { & find.exe @fa; return } "
                "$root='.'; $g=@(); $depth=0; $dirs=$false; $ok=$true; $i=0; "
                "while ($i -lt $args.Count) { $a=[string]$args[$i]; "
                "if ($a -eq '-name' -or $a -eq '-iname') { $i++; "
                "if ($i -ge $args.Count) { $ok=$false; break } "
                "$g += @('--glob', [string]$args[$i]); "
                "if ($a -eq '-iname') { $g += '--glob-case-insensitive' } } "
                "elseif ($a -eq '-maxdepth') { $i++; "
                "if ($i -ge $args.Count) { $ok=$false; break } $depth=[int]$args[$i] } "
                "elseif ($a -eq '-type') { $i++; "
                "if ($i -ge $args.Count) { $ok=$false; break } $t=[string]$args[$i]; "
                "if ($t -eq 'd') { $dirs=$true } elseif ($t -ne 'f') { $ok=$false; break } } "
                "elseif ($a.StartsWith('-')) { $ok=$false; break } "
                "else { $root=$a } $i++ }; "
                // 非管道 + 不可译：交给 find.exe 只会得到「找不到文件」（它是文本过滤器，
                // 不认 find 的语法）。直接报清楚，模型才知道该换 glob 工具。
                "if (-not $ok) { Write-Error 'find: this form (-exec / -delete / -prune / -regex / unknown flag) has no PowerShell translation; use the glob tool for file listing, or run it in Git Bash.'; return }; "
                "if ($dirs) { Get-ChildItem -LiteralPath $root -Directory -Recurse "
                "-ErrorAction SilentlyContinue | ForEach-Object { $_.FullName }; return }; "
                "$a2=@('--files'); if ($depth -gt 0) { $a2 += @('--max-depth', \"$depth\") }; "
                "$a2 += $g; $a2 += $root; $input | & $env:MV_RG @a2 }");
        }
        return defs.join(QLatin1Char('\n'));
    }();
    return kPrelude;
#else
    return {};
#endif
}

// ── bash 侧的接管（2026-11-02，执行层切到 Git Bash 后启用）──
// 与 PowerShell 版的差异在语法载体与 find 口径：
//   - grep → 随包 ugrep.exe，零翻译（同 PS 档的前导参数与 bypass 清单）；
//   - rg   → 只在系统没有 rg 时转发随包 rg.exe；
//   - find → **刻意不接管**：Git Bash 自带 GNU find，`find` 直接拿到完整语义
//     （-exec/-delete/-print0/-regex 全都真支持），代价是不读 .gitignore，提示词要求
//     优先用 glob（对齐 ZCode 的 shouldWrapFind："不接管"而不是"禁止"）。
//   - PowerShell 版靠 `$input |` 处理管道，bash 里函数天然继承 stdin / stdout。
// 定义的是 shell function 而不是 alias：alias 不参与管道右侧的参数展开。
static QString buildShellSearchPreludeBash()
{
#ifdef Q_OS_WIN
    static const QString kPrelude = [] {
        const QString rg = findRipgrepExecutable();
        const QString ug = findUgrepExecutable();
        // 两个引擎各自独立：缺哪个就少定义哪个函数，不影响另一个。
        if (rg.isEmpty() && ug.isEmpty())
            return QString();
        // Windows 路径转 MSYS 形式：bash 里 D:/a/b 能执行，但 /d/a/b 不会踩 MSYS
        // 的盘符推断，也能直接放进单引号里。
        auto msysQuote = [](QString p) {
            p = toMsysPath(p);
            p.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
            return p;
        };

        QStringList defs;
        defs << QStringLiteral("unalias grep 2>/dev/null || true");
        if (!ug.isEmpty()) {
            // 逐条对齐 ZCode adapters/exec/embedded-search-prelude.ts:201-208 的
            // GREP_BYPASS_CASE_PATTERN。清单里除了 -z（ugrep 的 -z 是 --decompress，
            // grep 的 -z 是 NUL 分隔记录）还有 ugrep 自己的交互式/配置类开关，
            // 以及 --null / --null-data（输出形态两边不同）。命中就交回系统 grep：
            // 宁可少一个特性，也不能静默换语义。
            //
            // 默认参数排在 "$@" 之前，用户写 -E/-P 时才能覆盖 -G。其中 -G 是基本
            // 正则 —— 这一条同时修掉了 grep BRE 与 rg ERE 的方言差异：
            // `grep 'b\+c'` 在 rg 上是静默不匹配，在 `ugrep -G` 上与 GNU grep 一致。
            const QString q = msysQuote(ug);
            defs << QStringLiteral(R"(grep() {
  local x
  for x in "$@"; do
    case "$x" in
      -*-filter*|-*-pager*|-*-view*|-*-format-open*|-*-config*|---*|-@*|-*-save-config*|-[Zz]*|-[!-]*[Zz]*|--null|--null-data)
        command grep "$@"; return ;;
    esac
  done
  command -v '%1' >/dev/null 2>&1 || { command grep "$@"; return; }
  command '%2' -G --ignore-files --hidden -I --exclude-dir=.git --exclude-dir=.svn \
    --exclude-dir=.hg --exclude-dir=.bzr --exclude-dir=.jj --exclude-dir=.sl "$@"
})").arg(q, q);
        }
        // rg 只在系统没有 rg 时接管（ZCode createRipgrepFallback:151-178）。
        // 系统已有 rg 就不覆盖它：那是用户自己的工具，版本与 ignore 配置由他掌控。
        if (!rg.isEmpty()) {
            const QString q = msysQuote(rg);
            defs << QStringLiteral(R"(if ! (unalias rg 2>/dev/null; command -v rg) >/dev/null 2>&1; then
  unalias rg 2>/dev/null || true
  rg() {
    command -v '%1' >/dev/null 2>&1 || { command rg "$@"; return; }
    command '%2' "$@"
  }
fi)").arg(q, q);
        }
        // find 刻意不接管：Git Bash 自带 GNU find，`find` 直接拿到完整语义
        // （-exec/-delete/-print0/-regex 全都真支持）。接管只留在没有 GNU find
        // 的档位（PowerShell）做，与 ZCode 的 shouldWrapFind 同一条规则。
        return defs.join(QLatin1Char('\n'));
    }();
    return kPrelude;
#else
    return {};
#endif
}

// ── prelude 投递：物化成 0600 脚本，命令只带 `. '<path>'` ──────────────────
// 对齐 ZCode adapters/exec/bash-startup-script.ts：脚本落盘、内容 sha256 命名、
// 内容不变就不重写。相比把 prelude 拼进 `bash -c`：
//   - 命令字符串只剩模型原话，审计/日志/断言里不再混进 130 行 shell 代码；
//   - `-c` 参数长度不再随 prelude 增长（Windows 命令行 32K 上限）；
//   - 内容相同则复用同一文件，多会话并发写的是同一份字节。
// 物化失败时返回空，调用方退回内联拼接——行为不会比改造前更差。
static QString materializeShellPrelude(const QString& content, bool msysPath)
{
    if (content.isEmpty())
        return {};
    const QByteArray hash = QCryptographicHash::hash(content.toUtf8(), QCryptographicHash::Sha256)
                                .toHex().left(16);
    const QString dir = QDir::tempPath() + QStringLiteral("/mvaichat-shell");
    if (!QDir().mkpath(dir))
        return {};
    const QString path = dir + QStringLiteral("/embedded-search-")
                         + QString::fromLatin1(hash) + QStringLiteral(".sh");

    const QByteArray payload = content.toUtf8();
    QFile f(path);
    bool needWrite = true;
    if (f.open(QIODevice::ReadOnly)) {
        needWrite = (f.readAll() != payload);
        f.close();
    }
    if (needWrite) {
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate))
            return {};
        f.write(payload);
        f.close();
        // 只留属主读写：脚本内容含随包 rg.exe 的绝对路径，不该给别人改。
        f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    }

    QString shellPath = msysPath ? toMsysPath(path) : path;
    shellPath.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QStringLiteral(". '%1'").arg(shellPath);
}

// 远端命令拼接用的 POSIX 单引号包裹。pattern 和路径都来自模型，不包单引号就等于把
// 它们直接拼进 sh -c —— 一个 `; rm -rf ~` 就能在远端执行任意命令。
// 内部的单引号按 shell 惯例用 '\'' 接回去。
static QString shQuote(const QString& in)
{
    QByteArray a = in.toUtf8();
    a.replace(QByteArray("'"), QByteArray("'\\''"));
    return QLatin1Char('\'') + QString::fromUtf8(a) + QLatin1Char('\'');
}

QString FileToolEngine::remoteRipgrepPath(const ProjectRoot& root, QString* error)
{
    const QString key = root.remote->endpointId();
    {
        QMutexLocker lock(&_rgPathMutex);
        if (_remoteRgPaths.contains(key))
            return _remoteRgPaths.value(key);
    }
    // sshd 给非交互 exec 的 PATH 通常比登录 shell 短（不跑 .bashrc 的交互式分支），
    // 只信 command -v 会漏掉装在 ~/.cargo/bin 之类的地方，故再补几个常见安装位置。
    static const char* kProbeScript =
        "for p in \"$(command -v rg 2>/dev/null)\" \"$HOME/.cargo/bin/rg\" "
        "/usr/local/bin/rg /usr/bin/rg /opt/homebrew/bin/rg /snap/bin/rg; do "
        "if [ -x \"$p\" ]; then printf '%s\\n' \"$p\"; break; fi; done";
    const RemoteExecOutput r = root.remote->exec(QLatin1String(kProbeScript), root.dir, kRemoteProbeTimeoutMs);
    if (!r.transportOk) {
        // 链路问题不能缓存成"这台机器没有 rg"，否则一次网络抖动就把远端检索永久判死
        if (error)
            *error = r.error;
        return {};
    }
    const QString found = QString::fromUtf8(r.stdOut).trimmed();
    {
        QMutexLocker lock(&_rgPathMutex);
        _remoteRgPaths.insert(key, found);
    }
    return found;
}

FileToolEngine::FileToolEngine(QObject *parent) : QObject(parent)
{
    // 默认无工程目录（不再回退到程序启动路径 QDir::currentPath()——
    // 否则 shadow build 目录会被误当成工作目录，污染 configManager 与提示词 cwd）。
    // 工程目录由 applyProjectServices / ChatSession::loadChat 等按需设置。
    _projectDir.clear();
}

void FileToolEngine::setProjectDir(const QString& dir, const QSharedPointer<IRemoteFileSystem>& remote)
{
    QMutexLocker lock(&_projectDirMutex);  // 修复 BUG-21：worker 线程可能正在读
    // 远端工程保留原样的 POSIX 路径，不做 QDir 绝对化：那会把 /home/dev/app
    // 按本地 cwd 解释，之后每个远端路径都带着一个不存在的本地前缀。
    _projectDir = remote ? QDir::cleanPath(dir).replace('\\', '/')
                         : QDir(dir).absolutePath().replace('\\', '/');
    _remoteFs = remote;
}

void FileToolEngine::setWebSearchConfig(const WebSearchConfig& cfg)
{
    QMutexLocker lock(&_webSearchMutex);
    _webSearchConfig = cfg;
}

QString FileToolEngine::projectDir() const
{
    QMutexLocker lock(&_projectDirMutex);  // 修复 BUG-21
    return _projectDir;
}

QSharedPointer<IRemoteFileSystem> FileToolEngine::remoteFs() const
{
    QMutexLocker lock(&_projectDirMutex);
    return _remoteFs;
}

FileToolEngine::ProjectRoot FileToolEngine::projectRoot() const
{
    QMutexLocker lock(&_projectDirMutex);
    return ProjectRoot{ _projectDir, _remoteFs };
}

QString FileToolEngine::normalizeRemotePath(const QString& path)
{
    // 纯字符串规范化。QFileInfo::canonicalFilePath() 在这里是错的：它会做本地
    // 文件系统解析并把相对结果拼上本地 cwd。'..' 由 QDir::cleanPath 折叠，
    // 与符号链接无关的那部分语义足够工具层使用。
    return QDir::cleanPath(path).replace('\\', '/');
}

QString FileToolEngine::resolvePathIn(const ProjectRoot& root, const QString& rawPath) const
{
    const QString p = rawPath.trimmed();
    if (root.remote) {
        // 远端没有盘符、没有 '~' 展开（~ 由上层在打开工程时换成绝对路径）。
        // 相对路径一律相对工程目录，绝对路径直接清洗。
        if (p.startsWith(QLatin1Char('/')))
            return normalizeRemotePath(p);
        if (root.dir.isEmpty())
            return normalizeRemotePath(p);
        return normalizeRemotePath(root.dir + QLatin1Char('/') + p);
    }
    QString fixed = fixWindowsPosixPath(p);
    if (QDir::isAbsolutePath(fixed))
        return normalizePath(fixed);
    if (!root.dir.isEmpty())
        return normalizePath(QDir(root.dir).absoluteFilePath(fixed));
    return normalizePath(fixed);
}

QString FileToolEngine::fileMutexKey(const ProjectRoot& root, const QString& absPath)
{
    // 两台主机上的 /home/dev/app/a.cpp 是两个不同的文件，锁不能共用。
    return root.remote ? root.remote->endpointId() + QLatin1Char('|') + absPath : absPath;
}

// ── 文件系统统一入口 ──────────────────────────────────────────────────
// 无后端时的本地分支就是原先直接写在工具函数里的那几句 QFile/QDir 调用，
// 逐字搬过来，保证本地工程行为一字不差。

RemoteFileInfo FileToolEngine::fsStat(const QSharedPointer<IRemoteFileSystem>& r, const QString& absPath)
{
    if (r)
        return r->stat(absPath);
    const QFileInfo fi(absPath);
    RemoteFileInfo out;
    out.exists = fi.exists();
    out.isDir = fi.isDir();
    out.isSymLink = fi.isSymLink();
    out.size = fi.size();
    out.mtimeSecs = fi.exists() ? fi.lastModified().toSecsSinceEpoch() : -1;
    return out;
}

bool FileToolEngine::fsReadAll(const QSharedPointer<IRemoteFileSystem>& r, const QString& absPath,
                               QByteArray* data, QString* error)
{
    if (r)
        return r->read(absPath, -1, data, nullptr, error);
    QFile f(absPath);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Cannot read file: %1").arg(absPath);
        return false;
    }
    *data = f.readAll();
    f.close();
    return true;
}

bool FileToolEngine::fsWriteAll(const QSharedPointer<IRemoteFileSystem>& r, const QString& absPath,
                                const QByteArray& data, QString* error)
{
    if (r)
        return r->write(absPath, data, error);
    QFile f(absPath);
    if (!f.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Cannot write file: %1").arg(absPath);
        return false;
    }
    f.write(data);
    f.close();
    return true;
}

bool FileToolEngine::fsMkPath(const QSharedPointer<IRemoteFileSystem>& r, const QString& absDir, QString* error)
{
    if (r)
        return r->mkPath(absDir, error);
    if (QDir().mkpath(absDir))
        return true;
    if (error)
        *error = QStringLiteral("Cannot create directory: %1").arg(absDir);
    return false;
}

bool FileToolEngine::fsRemove(const QSharedPointer<IRemoteFileSystem>& r, const QString& absPath,
                              bool isDir, QString* error)
{
    if (r)
        return r->remove(absPath, isDir, error);
    const bool ok = isDir ? QDir(absPath).removeRecursively() : QFile::remove(absPath);
    if (!ok && error)
        *error = QStringLiteral("Cannot delete %1").arg(absPath);
    return ok;
}

bool FileToolEngine::fsRename(const QSharedPointer<IRemoteFileSystem>& r, const QString& from,
                              const QString& to, QString* error)
{
    if (r)
        return r->rename(from, to, error);
    const bool ok = QFile::rename(from, to);
    if (!ok && error)
        *error = QStringLiteral("Cannot move %1 to %2").arg(from, to);
    return ok;
}

QVector<RemoteDirEntry> FileToolEngine::fsListDir(const QSharedPointer<IRemoteFileSystem>& r,
                                                  const QString& absDir, QString* error)
{
    QVector<RemoteDirEntry> out;
    if (r) {
        if (!r->listDir(absDir, &out, error))
            out.clear();
        return out;
    }
    QDir d(absDir);
    const auto infos = d.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name);
    out.reserve(infos.size());
    for (const auto& e : infos) {
        RemoteDirEntry de;
        de.name = e.fileName();
        de.path = QDir::cleanPath(absDir + QLatin1Char('/') + e.fileName());
        de.isDir = e.isDir();
        de.isSymLink = e.isSymLink();
        de.size = e.size();
        de.mtimeSecs = e.lastModified().toSecsSinceEpoch();
        out.append(de);
    }
    return out;
}

QString FileToolEngine::fixWindowsPosixPath(const QString& path)
{
    if (path.isEmpty() || path.length() < 3) return path;
    if (path.at(0) != '/') return path;
    if (path.length() >= 4 && path.at(2) == ':' && (path.at(3) == '/' || path.at(3) == '\\')) {
        QChar drive = path.at(1).toUpper();
        if (drive >= 'A' && drive <= 'Z')
            return drive + QStringLiteral(":/") + path.mid(4);
    }
    // MSYS / Git Bash 形态：/d/Src/app → D:/Src/app。
    // bash 里 pwd 输出的就是这个形式，模型会原样回传给 read/grep；不转换的话
    // QDir 会把它当成"当前盘符根目录下的 d 目录"，报文件不存在。
    if (path.at(2) == '/') {
        const QChar drive = path.at(1).toUpper();
        if (drive >= 'A' && drive <= 'Z')
            return QString(drive) + QStringLiteral(":") + path.mid(2);
    }
    return path;
}

QString FileToolEngine::resolvePath(const QString& rawPath) const
{
    return resolvePathIn(projectRoot(), rawPath);
}

QSharedPointer<QMutex> FileToolEngine::acquireFileMutex(const QString& normalizedPath)
{
    QMutexLocker guard(&_fileMutexesGuard);
    auto& ref = _fileMutexes[normalizedPath];
    if (ref.isNull())
        ref = QSharedPointer<QMutex>::create();
    return ref;
}

QString FileToolEngine::normalizePath(const QString& path)
{
    QFileInfo fi(path);
    if (!fi.exists())
        return fi.absoluteFilePath().replace('\\', '/');
    return fi.canonicalFilePath().replace('\\', '/');
}

// ---- Binary detection (opencode spec) ----
// 采样读前 SAMPLE_BYTES 字节：远端只做一次 range read，不把整个文件拉过来。
bool FileToolEngine::isBinaryFileIn(const ProjectRoot& root, const QString& path)
{
    QString ext = QFileInfo(path).suffix().toLower();   // 纯字符串运算，不 stat
    if (BINARY_EXTS.contains("." + ext)) return true;

    QByteArray head;
    if (root.remote) {
        QString err;
        if (!root.remote->read(path, SAMPLE_BYTES, &head, nullptr, &err)) return false;
    } else {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return false;
        head = f.read(SAMPLE_BYTES);
        f.close();
    }
    if (head.isEmpty()) return false;

    // UTF-16 BOM check — these are text files with null bytes, not binary
    if (head.size() >= 2) {
        unsigned char b0 = (unsigned char)head[0], b1 = (unsigned char)head[1];
        if ((b0 == 0xFF && b1 == 0xFE) || (b0 == 0xFE && b1 == 0xFF))
            return false;
    }

    int nonPrintable = 0;
    for (int i = 0; i < head.size(); i++) {
        unsigned char c = (unsigned char)head[i];
        if (c == 0) return true;
        if (c < 9 || (c > 13 && c < 32))
            nonPrintable++;
    }
    return (double)nonPrintable / head.size() > 0.3;
}

// ---- Fuzzy match (opencode: miss()) ----
QStringList FileToolEngine::fuzzyMatchPathIn(const ProjectRoot& root, const QString& path, int maxResults)
{
    QFileInfo fi(path);
    const QString dir = fi.absolutePath();
    const QString base = fi.fileName();
    if (base.isEmpty()) return {};

    QStringList candidates;
    QString err;
    const auto entries = fsListDir(root.remote, dir, &err);
    for (const auto& e : entries) {
        const QString& name = e.name;
        if (name.contains(base, Qt::CaseInsensitive) || base.contains(name, Qt::CaseInsensitive)) {
            candidates.append(e.path);
            if (candidates.size() >= maxResults) break;
        }
    }
    return candidates;
}

// Normalize tool argument keys: accept case-insensitive names
static void normalizeArgKeys(const ToolDef& toolDef, QJsonObject& args)
{
    // Normalize arg keys to tool-defined canonical names (case-insensitive).
    // Global param aliases are NOT used here — read/write/edit have explicit
    // path→filePath conversion in execute(), and other tools use "path" directly.
    QMap<QString,QString> lowerToCanon;
    for (const auto& p : toolDef.params) {
        lowerToCanon[p.name.toLower()] = p.name;
    }

    auto keys = args.keys();
    for (const auto& k : keys) {
        auto lower = k.toLower();
        if (lowerToCanon.contains(lower)) {
            auto canonical = lowerToCanon[lower];
            if (k != canonical) {
                args[canonical] = args[k];
                args.remove(k);
            }
        }
    }
}

// ---- Validate tool args (opencode style) ----
static QString validateToolArgs(const QString& toolName, QJsonObject& args)
{
    const auto& defs = FileToolEngine::getToolDefinitions();
    const ToolDef* toolDef = nullptr;
    for (const auto& d : defs) {
        if (d.name == toolName) { toolDef = &d; break; }
    }
    if (!toolDef) return {};

    // Normalize parameter names before validation
    normalizeArgKeys(*toolDef, args);

    QStringList emptyKeyValues;
    {
        QStringList emptyKeys;
        auto keys = args.keys();
        for (const auto& k : keys) {
            if (k.isEmpty()) {
                emptyKeys.append(k);
                auto v = args[k];
                if (v.isString()) emptyKeyValues.append(v.toString());
            }
        }
        for (const auto& k : emptyKeys) args.remove(k);
    }
    if (!emptyKeyValues.isEmpty()) {
        for (const auto& param : toolDef->params) {
            if (param.type == "string" && param.required && !args.contains(param.name)) {
                args[param.name] = emptyKeyValues.first();
                break;
            }
        }
    }

    auto argsStr = QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact));
    for (const auto& param : toolDef->params) {
        if (!args.contains(param.name)) {
            if (param.required)
                return QString("TOOL CALL FAILED: The %1 tool was called with invalid arguments.\n"
                               "Missing required parameter: '%2' (type: %3, description: %4)\n"
                               "Provided args: %5\n\n"
                               "Please retry the call with ALL required parameters properly set. "
                               "Do NOT skip or omit the '%2' parameter.")
                    .arg(toolName, param.name, param.type, param.description, argsStr);
            continue;
        }
        QJsonValue val = args[param.name];
        QString type = param.type;
        // 语义化转换（对齐 ZCode 的 semanticBoolean / semanticNumber）：模型经常把布尔与
        // 数字写成字符串（"true" / "false" / "1" / "250"），也常把 true 写成 1。
        // 严格按 JSON 类型拒绝只会白烧一轮重试 —— 语义无歧义时直接采纳，有歧义才报错。
        if (type == "boolean" && !val.isBool()) {
            if (val.isString()) {
                const QString t = val.toString().trimmed().toLower();
                if (t == QLatin1String("true") || t == QLatin1String("1")
                    || t == QLatin1String("yes")) {
                    args[param.name] = true; val = args[param.name];
                } else if (t == QLatin1String("false") || t == QLatin1String("0")
                           || t == QLatin1String("no")) {
                    args[param.name] = false; val = args[param.name];
                }
            } else if (val.isDouble()
                       && (val.toDouble() == 1.0 || val.toDouble() == 0.0)) {
                args[param.name] = (val.toDouble() == 1.0); val = args[param.name];
            }
        }
        if (type == "integer" && val.isString()) {
            bool ok = false;
            const int n = val.toString().trimmed().toInt(&ok);
            if (ok) { args[param.name] = n; val = args[param.name]; }
        }
        if ((type == "string" && !val.isString()) ||
            (type == "integer" && !val.isDouble()) ||
            (type == "boolean" && !val.isBool()) ||
            (type == "array" && !val.isArray()))
            return QString("TOOL CALL FAILED: The %1 tool was called with invalid arguments.\n"
                           "Type mismatch for '%2': expected <%3> but got <%4>\n"
                           "Provided args: %5\n\n"
                           "Please correct the parameter type and retry. '%2' must be a valid %3 value.")
                .arg(toolName, param.name, type, val.type() == QJsonValue::String ? QStringLiteral("string") :
                     val.type() == QJsonValue::Double ? QStringLiteral("number") :
                     val.type() == QJsonValue::Bool ? QStringLiteral("boolean") :
                     val.type() == QJsonValue::Array ? QStringLiteral("array") : QStringLiteral("unknown"),
                     argsStr);
    }
    return {};
}

// ======================================================================
// TOOL DEFINITIONS (matching opencode tool schemas)
// ======================================================================
const QVector<ToolDef>& FileToolEngine::getToolDefinitions()
{
    // 这里返回**全集**。是否向某个 agent 暴露 grep 工具由 AgentRegistry 决定：
    // 能用 bash 的 agent（shell 里 grep 已被函数接管）不暴露，禁用 bash 的 agent
    // （explore / scout）必须保留 —— 否则它们没有任何内容搜索入口。
    static const QVector<ToolDef> defs = {
        {"read", "Read the contents of a file or list directory entries. Output uses XML tags, file content lines have line number prefixes. Supports offset/limit pagination. Does not support binary files. Prefer this over cat / head / tail / sed -n / awk in bash: the output is line-numbered and you can ask for the next page with offset, a shell dump gives you neither.", {
            {"filePath", "string", true, "Absolute path. Use the path exactly as provided — do NOT modify, omit characters, or guess. If you need to change the path, verify it exists first."},
            {"offset", "integer", false, "The line number to start reading from (1-based), default 1"},
            {"limit", "integer", false, "The maximum number of lines to read, default 2000"},
        }},
        {"write", "Write content to a file (overwrites if file exists). Checks BOM before writing and maintains consistency. IMPORTANT: ALWAYS prefer editing existing files with the edit tool. NEVER use write for fixing scattered errors in existing files - use edit (multiple calls if needed) or apply_patch instead. Writing large content from scratch often introduces new errors.", {
            {"filePath", "string", true, "Absolute path. Use the path exactly as provided — do NOT modify, omit characters, or guess. If you need to change the path, verify it exists first."},
            {"content", "string", true, "The content to write to the file"},
        }},
        {"edit", "Edit a file by searching for a string and replacing it. Supports multiple fuzzy matching strategies (line-trimmed, whitespace-normalized, indentation-flexible, escape-normalized, context-aware). Use replaceAll for renaming strings across the file. ALWAYS prefer edit over write for modifying existing files - make multiple edit calls if needed.", {
            {"filePath", "string", true, "Absolute path. Use the path exactly as provided — do NOT modify, omit characters, or guess. If you need to change the path, verify it exists first."},
            {"oldString", "string", true, "The text to replace (must be different from newString)"},
            {"newString", "string", true, "The text to replace it with (must be different from oldString)"},
            {"replaceAll", "boolean", false, "Replace all occurrences instead of just the first (default false)"},
        }},
        {"glob", "Find files by glob pattern (ripgrep backend, fast). Prefer this over find/ls/dir/Get-ChildItem in bash for file finding and directory listing — this tool honours the exclude parameter and ignore rules, a raw shell enumeration does not. `Get-ChildItem -Recurse`, `dir /s` and `ls -R` are denied; shell `find` works but its Git Bash form does NOT read `.gitignore`, so prefer glob whenever it can express the query. A one-level dir/ls is allowed but returns less per line. Supports * ? ** wildcards, sorted by modification time descending, max 100 results. Output has one line per file: path<TAB>size in bytes<TAB>last modified time — so a single call answers \"what is in this directory, how big, how old\". Supports the exclude parameter to filter out directories like node_modules/build.", {
            {"pattern", "string", true, "Glob pattern to match files against"},
            {"description", "string", true, "A clear and concise description of what you are looking for in 5-10 words"},
            {"path", "string", false, "Directory to search in. Use exact path — do not modify or guess. Defaults to project root. IMPORTANT: Omit this field to use default. DO NOT enter \"undefined\" or \"null\" - simply omit it"},
            {"exclude", "string", false, "Comma-separated patterns to EXCLUDE from results (e.g. \"node_modules/**, build/**, *.min.js\"). A bare name (e.g. \"bin\") excludes that directory tree at any depth; a pattern containing '/' matches the path relative to the search root; trailing /** excludes the whole subtree. Prefer this over falling back to shell commands."},
        }},
        {"bash", "Execute a command in the system terminal. On Windows it runs Git Bash when Git for Windows is installed, otherwise PowerShell 5.1; macOS/Linux run POSIX sh. The active dialect is stated in the shell dialect section — write that dialect, and never wrap the command in another shell (bash -c / powershell -Command) or a script file. It is ONLY for system operations that truly require a shell (build, test, git, process/service control) — prefer the dedicated tools for file finding and file reading: they are faster and safer. Content search is the shell `grep` function described below. cat / type / head / tail / sed -n / awk are for the shell's own plumbing (piping a command's output), never for pulling source into context — use the read tool with offset/limit. grep / rg / find ARE — shell functions over bundled engines: grep = ugrep (GNU grep compatible: BRE by default, -E/-P/--include/--exclude/--exclude-dir native, honours .gitignore so node_modules / build / .git never show up), rg = ripgrep, find = GNU find in Git Bash (full -exec/-delete semantics, but it does NOT read .gitignore) and a ripgrep file listing in PowerShell. Shell grep is the primary content-search path — use it freely; for file listing prefer glob (it returns size and mtime too).\n\nStill DENIED — including inside 'powershell -Command' nesting, -EncodedCommand or a script file (.ps1/.bat/.cmd) written to work around it (all detected):\n- findstr /s, recursive Select-String / sls, git grep, mdfind, Get-ChildItem -Recurse | Select-String → use the shell grep function.\n- Get-ChildItem -Recurse, dir /s, ls -R → use the glob tool (one line per file: path, size in bytes, last modified — it honours exclude) or the read tool with the directory path.\n- find in Git Bash is the real GNU find and does not apply .gitignore; in PowerShell the untranslatable forms (-exec / -delete / -prune / -regex) have no equivalent → prefer the glob tool.\nFor file-type and context filters use the native flags instead of a second tool: -t cpp, -A/-B/-C <n>, -l, -c, --include, --exclude, --exclude-dir. There is no pagination: narrow the pattern or pipe through head.\n\nOutput is automatically budgeted: when it is too long, the FULL text is saved to a file and you get the tail plus that path (read it with offset/limit, or search it with the shell grep function) — nothing is silently discarded. Do not re-run a command just because its output looked truncated; open the saved file instead.\n\nLONG-RUNNING mode: set \"background\": true to run a slow command (builds, long tests, servers) WITHOUT blocking the agent. It is detached, its output is written to a log file bound to this conversation, and the tool returns immediately with a Background ID. When the process exits, the runtime wakes this agent automatically with the finished result — do NOT poll in a loop, and do NOT start the same command again to check on it. Use {\"command\": \"__bg_status <id>\"} only when you need a progress snapshot right now, {\"command\": \"__bg_wait <id> <seconds>\"} to block until it exits (preferred over sleeping: it spawns no shell and returns the moment the process ends), or {\"command\": \"__bg_kill <id>\"} to cancel. Those three are host-side pseudo-commands: the whole command string must be exactly that, never combined with sleep / ; / && / a pipe (there they reach the real shell and fail with exit 127).", {
            {"command", "string", true, "The command to execute. It is already the script — do not wrap it in another shell. Write it in the active shell dialect reported by the shell dialect section: quoting, chaining and environment-variable syntax differ between Git Bash and PowerShell. Escape inner quotes the way that dialect expects, or switch to single quotes `"},
            {"description", "string", true, "A clear and concise description of what this command does in 5-10 words"},
            {"background", "boolean", false, "If true, run the command in the background (long-running, non-blocking). Returns immediately with a Background ID; poll with __bg_status <id> later. Default false. IMPORTANT: the parameter name is exactly \"background\" — \"run_in_background\" is NOT recognized and would silently run in foreground."},
            {"timeout", "integer", false, "Optional timeout in milliseconds for foreground mode, default 600000 (10 minutes). Ignored when background=true."},
            {"workdir", "string", false, "The working directory to run the command in. Defaults to current directory. Use this instead of cd commands"},
        }},
        {"webfetch", "Fetch content from a URL and convert to the specified format. Supports HTML→Markdown conversion, image fetching. Size limit 5MB.", {
            {"url", "string", true, "URL to fetch (must start with http:// or https://)"},
            {"description", "string", true, "A clear and concise description of what you are fetching in 5-10 words"},
            {"format", "string", false, "Return format: text, markdown, html. Default markdown"},
            {"timeout", "integer", false, "Timeout in seconds, max 120, default 30"},
        }},
        {"grep", "Search file contents (ripgrep backend, ~100x faster than PowerShell Select-String). Content-search entry for agents without a shell; where the shell carries the bundled grep function (ugrep), that function is the primary path and this tool is not exposed. Applies the project's exclude rules and permission checks. Three output modes (content / files_with_matches / count), ripgrep type filters, include+exclude globs, ignoreCase, split before/after context, offset+headLimit pagination (default 250 per page — when a result says there are more, call again with offset instead of rephrasing the pattern), and multiline for patterns that span lines (ripgrep -U).", {
            {"pattern", "string", true, "The regex pattern to search for in file contents"},
            {"description", "string", true, "A clear and concise description of what you are searching for in 5-10 words"},
            {"path", "string", false, "The directory to search in. Defaults to project root"},
            {"include", "string", false, "File pattern to include in the search (e.g. *.js, *.{ts,tsx})"},
            {"exclude", "string", false, "Comma-separated patterns to EXCLUDE files/directories (e.g. \"node_modules/**, build/**, *.generated.cpp\"). A bare name (e.g. \"bin\") excludes that directory tree at any depth. Prefer this over shell pipelines."},
            {"type", "string", false, "ripgrep file type filter: cpp, c, cs, ts, tsx, py, rust, go, java, markdown, json ... (cpp also matches .h/.hpp/.cc, which a glob cannot express)"},
            {"ignoreCase", "boolean", false, "Case-insensitive search (default false)"},
            {"output_mode", "string", false, "content (default, matched lines with context) | files_with_matches (paths only) | count (matches per file)"},
            {"context", "integer", false, "Number of context lines on BOTH sides of each match, grep -C style (default 0)"},
            {"contextBefore", "integer", false, "Context lines before each match, grep -B style (overrides context for that side)"},
            {"contextAfter", "integer", false, "Context lines after each match, grep -A style (overrides context for that side)"},
            {"headLimit", "integer", false, "Max results per page (default 250, max 1000). Applies to matches in content mode and to files in the other two modes"},
            {"multiline", "boolean", false, "Allow the pattern to span lines (ripgrep -U --multiline-dotall): `\\n` and `.` match across line breaks. Use for multi-line blocks such as an if/else or a full function signature. Default false"},
            {"offset", "integer", false, "Skip the first N results; use the offset printed in the previous result's footer to fetch the next page (default 0)"},
            {"filesOnly", "boolean", false, "Deprecated alias for output_mode=files_with_matches"},
        }},
        {"apply_patch", "Apply a structured patch to files using the canonical AI patch format (same as OpenAI Codex / OpenCode apply_patch). Sections inside *** Begin Patch / *** End Patch: '*** Add File: <path>' (content lines MUST start with '+'), '*** Update File: <path>' ('@@ <context line>' anchors the hunk location, then lines start with ' ' (context, on both sides), '-' (remove) or '+' (add); '*** End of File' anchors the following hunk at the end of the file), '*** Move to: <newPath>' (rename), '*** Delete File: <path>'. Example: *** Begin Patch\\n*** Update File: src/a.cpp\\n@@ void foo()\\n- old line\\n+ new line\\n*** End Patch", {
            {"patchText", "string", true, "Complete patch text including *** Begin Patch and *** End Patch markers"},
        }},
        {"websearch", "Search the web using the configured provider (DeepSeek Search API, Exa or Parallel). Returns the top results with title, URL, site, date and a summary. Use for current events, documentation lookup, and information beyond your knowledge cutoff; call webfetch for the full text of a specific result.", {
            {"query", "string", true, "Search query string. Include the current year for recent information (e.g. 'Qt 6.8 features 2026')"},
            {"description", "string", true, "A clear and concise description of what you are searching for in 5-10 words"},
            {"numResults", "integer", false, "Number of search results to return (default: 8)"},
            {"type", "string", false, "Search type: 'auto' (balanced, default), 'fast' (quick), 'deep' (comprehensive)"},
        }},
        {"screenshot", "Capture a screenshot of a monitor and return it as an image to the model (multimodal models only). Defaults to the primary screen (screen=0); pass screen=1..n for other monitors (call window_list to discover monitors). The current cursor position is marked on the image with a red crosshair. Optionally specify a region to capture a sub-rectangle.", {
            {"screen", "integer", false, "Monitor index: 0 = primary (default), 1..n = secondary monitors. All ratios are relative to THIS screen; pass the same screen to mouse tools."},
            {"region", "object", false, "Rectangular region to capture: {x, y, width, height} as screen-relative RATIOS in [0.0, 1.0] (e.g. {x:0.25, y:0.25, width:0.5, height:0.5} captures the center quadrant). If omitted, captures the full screen."},
            {"cursor_overlay", "boolean", false, "Draw a marker at the cursor position (default true)"},
            {"annotate", "boolean", false, "Set-of-Mark: outline the controls from the latest uia_tree scan of this screen in red with their element idx (default false). Call uia_tree first. Then act with uia_action(idx) instead of guessing pixels."},
        }},
        {"read_media", "Read an image file and return it as an image to the model (multimodal models only). Supports common formats (PNG, JPEG, BMP, GIF, WebP). Optionally crop to a region.", {
            {"path", "string", true, "Path to the image file. Relative paths resolve against the project directory."},
            {"region", "object", false, "Rectangular crop region: {x, y, width, height} as RATIOS in [0.0, 1.0] relative to the image's original dimensions. If omitted, returns the full image."},
        }},
        // ── 输入模拟工具（跨平台：Windows/Linux/macOS） ──
        // 坐标系统：所有 mouse 工具的 x/y/to_x/to_y 均为「屏幕比例」（0.0~1.0），
        // 与 screenshot 的图像缩放完全解耦。LLM 在截图上看到位置 (px, py) 后，
        // 换算成比例 (px/image_width, py/image_height) 传入即可。工具内部
        // ×屏幕物理尺寸 = 物理像素，再调原生 API（Win32 SendInput / X11 XTest /
        // macOS CGEvent）。这样无论 screenshot 怎么压缩图像，mouse 坐标语义始终统一。
        // 执行模式：动作完成后自动附一张最新全屏截图到工具结果（post_action_state），
        // 模型无需再调 screenshot 即可验证动作效果（对齐 CUA 宿主循环，省一整轮往返）。
        {"mouse_get_position", "Get the current cursor position. Returns {screen, x, y} as RATIOS in [0.0, 1.0] RELATIVE TO THE SCREEN THE CURSOR IS ON — pass that screen index back to mouse tools. Also returns physical_x/physical_y (global physical pixels) and screen_width/screen_height of that screen for debugging.", {
        }},
        {"mouse_set_position", "Move the cursor to (x, y). Coordinates are RATIOS in [0.0, 1.0] relative to the monitor selected by 'screen' (0=primary default). To target a pixel at (px, py) in a screenshot, pass x=px/image_width, y=py/image_height and the same screen=... the screenshot was taken on. Does NOT click. A fresh screenshot of the target screen is attached to the result so you can verify the hover state — do NOT call screenshot again unless you need a zoomed region.", {
            {"x", "number", true, "Target X as screen-relative ratio in [0.0, 1.0] (= pixel_x / image_width from screenshot)"},
            {"y", "number", true, "Target Y as screen-relative ratio in [0.0, 1.0] (= pixel_y / image_height from screenshot)"},
            {"screen", "integer", false, "Monitor index: 0 = primary (default), 1..n = secondary monitors"},
        }},
        {"mouse_click", "Move cursor to (x, y) on the monitor selected by 'screen' (0=primary default) and perform a mouse click. Coordinates are RATIOS in [0.0, 1.0] relative to that monitor. To click a pixel at (px, py) in the screenshot, pass x=px/image_width, y=py/image_height and the same screen=... the screenshot was taken on. Optionally double/triple-click, drag, or hold modifier keys during the click (e.g. shift+click to extend a selection). After the action, waits briefly for the UI to settle, then attaches a fresh screenshot of that monitor to the result — verify the outcome on it; do NOT call screenshot again unless you need a zoomed region. If the result reports screen_changed=false the action had no visible effect. Uses Win32 SendInput / X11 XTest / macOS CGEvent. Must run on main thread. YIELDS TO THE USER: if the user touched the mouse/keyboard in the last moment the action is held back (up to wait_for_idle_ms) and, if they are still active, is NOT performed at all — the result says so; just wait and retry. The cursor is put back where the user left it afterwards (restore_cursor), so this tool does not disrupt their mouse position. To avoid fighting the user for the mouse altogether, run ui_probe first and pass the method= it recommends ('window' delivers the click as a window message without touching the cursor or the focus at all).", {
            {"x", "number", true, "Target X as screen-relative ratio in [0.0, 1.0] (= pixel_x / image_width from screenshot)"},
            {"y", "number", true, "Target Y as screen-relative ratio in [0.0, 1.0] (= pixel_y / image_height from screenshot)"},
            {"screen", "integer", false, "Monitor index: 0 = primary (default), 1..n = secondary monitors"},
            {"button", "string", false, "Mouse button: 'left' (default), 'right', 'middle'"},
            {"clicks", "integer", false, "Number of clicks: 1 (default), 2 = double click, 3 = triple click (e.g. select a whole paragraph). Mutually exclusive with to_x/to_y drag"},
            {"double", "boolean", false, "If true, perform a double click (default false). Equivalent to clicks=2"},
            {"to_x", "number", false, "Drag target X as ratio in [0.0, 1.0] (drag-and-drop). If omitted, simple click"},
            {"to_y", "number", false, "Drag target Y as ratio in [0.0, 1.0] (drag-and-drop). If omitted, simple click"},
            {"hold_keys", "array", false, "Modifier keys held down during the action, released right after: any of 'ctrl', 'shift', 'alt', 'meta'. E.g. ['shift'] + click = extend selection; ['ctrl'] + click = toggle item selection; with to_x/to_y = shift+drag"},
            {"delay_ms", "integer", false, "Optional delay (ms) between press and release, default 50"},
            {"method", "string", false, "'auto' (default) | 'sendinput' | 'window'. 'auto' = sendinput, unless ui_probe already verified this window accepts synthesized window messages (PostMessage) — then the click is posted WITHOUT moving the cursor or stealing focus. 'window' forces that (use only after ui_probe said it works: Chromium/Electron and elevated targets silently drop it). The result reports which one was used."},
            {"restore_cursor", "boolean", false, "Put the cursor back where it was before the action (default true) so the user's mouse is not left displaced. Set false if the cursor position itself is what you are testing."},
            {"wait_for_idle_ms", "integer", false, "How long to wait for the user to stop using the mouse/keyboard before acting, 0~600 (default 600; hard-capped because this wait blocks the assistant UI). 0 = act immediately even if they are active. If they are still active when the budget runs out, the click is skipped and the result says so."},
        }},
        {"mouse_scroll", "Move cursor to (x, y) and scroll the mouse wheel. Coordinates are RATIOS in [0.0, 1.0] relative to the monitor selected by 'screen' (0=primary default). Positive scroll_y scrolls DOWN (content moves up), negative scrolls UP. Positive scroll_x scrolls RIGHT, negative scrolls LEFT. A fresh screenshot of that monitor is attached to the result after a short settle — verify the scrolled content on it; do NOT call screenshot again unless you need a zoomed region. Uses Win32 SendInput(MOUSEEVENTF_WHEEL/HWHEEL) / X11 XTest(button 4/5/6/7) / macOS CGEventCreateScrollWheelEvent2. Must run on main thread. Same YIELDS TO THE USER rule as mouse_click: the scroll is held back while the user is active, and skipped if they are still active after wait_for_idle_ms; the cursor is restored afterwards.", {
            {"x", "number", true, "Target X as screen-relative ratio in [0.0, 1.0] (= pixel_x / image_width from screenshot)"},
            {"y", "number", true, "Target Y as screen-relative ratio in [0.0, 1.0] (= pixel_y / image_height from screenshot)"},
            {"screen", "integer", false, "Monitor index: 0 = primary (default), 1..n = secondary monitors"},
            {"scroll_y", "integer", false, "Vertical scroll amount in notches (positive=down, negative=up, default 0)"},
            {"scroll_x", "integer", false, "Horizontal scroll amount in notches (positive=right, negative=left, default 0)"},
            {"method", "string", false, "'auto' (default) | 'sendinput' | 'window'. Same meaning as mouse_click: 'window' posts WM_MOUSEWHEEL to the target instead of injecting input, so the user is not disturbed (only after ui_probe verified it works)."},
            {"restore_cursor", "boolean", false, "Put the cursor back where it was before the scroll (default true)"},
            {"wait_for_idle_ms", "integer", false, "How long to wait for the user to stop using the mouse/keyboard, 0~600 (default 600; hard-capped because this wait blocks the assistant UI). 0 = act immediately."},
        }},
        {"keyboard_type", "Type a string of text at the current cursor focus. Default method 'unicode' synthesizes per-character keystrokes (Win32 SendInput UNICODE / X11 XTest / macOS CGEvent). For CJK text, terminals, remote desktop or apps that drop synthesized input, use method 'clipboard' (writes text to the clipboard and pastes with Ctrl+V, then restores the clipboard). A fresh screenshot is attached to the result so you can verify the typed text.", {
            {"text", "string", true, "Text to type. Supports Unicode characters."},
            {"method", "string", false, "'unicode' (default: synthesized keystrokes) or 'clipboard' (paste via Ctrl+V — more reliable for CJK/terminals/apps rejecting synthesized input)"},
            {"restore_clipboard", "boolean", false, "With method 'clipboard': restore the previous clipboard content after pasting (default true)"},
            {"delay_ms", "integer", false, "Optional inter-key delay (ms), default 10 (unicode method only)"},
            {"wait_for_idle_ms", "integer", false, "How long to wait for the user to stop typing/moving the mouse before sending keys, 0~600 (default 600; hard-capped because this wait blocks the assistant UI). 0 = act immediately. If they are still active when the budget runs out, nothing is typed and the result says so."},
        }},
        {"key_press", "Press and release keyboard keys. Supports modifier combos ('ctrl+c'), and 'repeat' for successive presses (e.g. tab x5, arrow x10). Modifiers are held down across the whole sequence. Uses Win32 SendInput / X11 XTest / macOS CGEvent. A fresh full-screen screenshot is attached to the result so you can verify the effect. Examples: 'enter', 'tab', 'escape', 'ctrl+c', 'f5', 'ctrl+grave', shift+tab x3.", {
            {"key", "string", true, "Key name (e.g. 'enter', 'tab', 'escape', 'f1'..'f24', 'a'..'z', '0'..'9', 'space', 'backspace', 'delete', 'up', 'down', 'left', 'right', 'home', 'end', 'pageup', 'pagedown', 'grave'(`~), 'minus'(-_), 'equal'(=+), 'lbracket'([{), 'rbracket'(]}), 'backslash'(\\|), 'semicolon'(;:), 'quote'('\"), 'comma'(,<), 'period'(.>), 'slash'(/?)). Supports '+' for combos: 'ctrl+c', 'alt+f4', 'ctrl+grave', 'shift+insert'."},
            {"hold_ms", "integer", false, "Optional hold duration (ms) between press and release, default 50"},
            {"repeat", "integer", false, "Number of successive presses, 1~30 (default 1). Modifiers stay held for the whole sequence — e.g. shift+tab repeat=3 walks fields backwards."},
            {"delay_ms", "integer", false, "Gap (ms) between repeats, default 50"},
            {"wait_for_idle_ms", "integer", false, "How long to wait for the user to stop typing/moving the mouse before sending keys, 0~600 (default 600; hard-capped because this wait blocks the assistant UI). 0 = act immediately. If they are still active when the budget runs out, no key is pressed and the result says so."},
        }},
        {"wait", "Wait for the UI to catch up (page loading, file saving, animation, app startup). Two modes: (1) plain sleep — 'seconds'; (2) condition — 'until': \"screen_change\" returns as soon as the screen pixels change (dialog appeared / page rendered / load finished) or \"window\" returns when a top-level window whose title contains 'title' appears. Prefer the condition modes over guessing a sleep length. When the wait finishes, a fresh full-screen screenshot is attached to the result so you can immediately assess the new state.", {
            {"seconds", "number", false, "Max seconds to wait, 0~30 (default 1). Accepts fractions like 0.5"},
            {"until", "string", false, "'screen_change' | 'window' — return as soon as the condition holds (or the timeout expires). Omit for a plain sleep."},
            {"title", "string", false, "With until=\"window\": case-insensitive title substring of the window to wait for"},
            {"screen", "integer", false, "With until=\"screen_change\": monitor index to watch (default: the screen under the cursor)"},
        }},
        {"clipboard_read", "Read the clipboard text (read-only). Workflow: copy in the target app first (key_press 'ctrl+c', or keyboard_type with method 'clipboard' to write), then read it here — the reliable way to get long text or exact numbers out of another application (logs, error messages, parameters) without OCR-ing a screenshot. Returns {ok, text, chars, truncated}. Only read it when the task needs that text — the clipboard may hold sensitive values (passwords). Must run on main thread.", {
            {"max_chars", "integer", false, "Maximum characters to return (default 20000, max 100000); longer content is truncated"},
        }},
        // ── P2 窗口管理（跨平台：Windows EnumWindows / Linux X11 EWMH / macOS CGWindowList） ──
        {"window_list", "List top-level visible windows (title, process, window id, position) and all monitors. Use this to discover which app windows exist and which monitor each is on before interacting with the desktop. Optionally filter by title substring.", {
            {"filter", "string", false, "Case-insensitive title substring filter (e.g. 'chrome')"},
        }},
        {"window_activate", "Bring a window to the foreground (restores it first if minimized) so it receives keyboard input and is visible for screenshots. Identify it by the window id from window_list, or by a title substring. A fresh screenshot is attached so you can verify what is now in front. This is the most disruptive desktop action (it takes the foreground away from whatever the user was doing), so it waits for the user to stop first and is skipped if they are still active — the result says so; just wait and retry.", {
            {"hwnd", "string", false, "Window id from window_list (Windows: hex '0x1a0b2c'; Linux/macOS: decimal). Preferred — exact"},
            {"title", "string", false, "Case-insensitive title substring (used only when hwnd is omitted)"},
            {"wait_for_idle_ms", "integer", false, "How long to wait for the user to stop using the mouse/keyboard before stealing the foreground (Windows), 0~600 (default 600; hard-capped because this wait blocks the assistant UI). 0 = activate immediately."},
        }},
        // ── P3 语义通道（Windows: UIA 动态 COM / macOS: AX 辅助功能 API / Linux: 运行时报错回退截图） ──
        {"uia_tree", "Read the semantic control tree of a window: control names, types, ids, values plus each element's position (rect in physical pixels; cx/cy = ready-to-use click RATIOS with its screen index). Use when pixel-guessing on dense UI is unreliable (menus, forms, toolbars, small buttons). Defaults to the foreground window; pass hwnd from window_list to target another. Runs off the main thread. Windows uses UI Automation (COM loaded on demand); macOS uses the AX accessibility API; not available on Linux (returns an error — fall back to screenshots).", {
            {"hwnd", "string", false, "Window id from window_list (Windows: hex '0x…'; Linux/macOS: decimal). Omit = foreground window"},
            {"max_depth", "integer", false, "Max tree depth, 1~8 (default 4)"},
            {"max_nodes", "integer", false, "Max elements returned, 1~300 (default 100)"},
        }},
        {"uia_action", "Act on a control through its UI Automation pattern, addressed by the 'idx' from the latest uia_tree scan of the same window (Windows only; no-op error elsewhere). This is the preferred way to press buttons, fill fields, tick checkboxes, expand menus, select list/tree items and move sliders: it is independent of mouse position, DPI scaling and occlusion, so it works for menus, tray icons, off-screen controls and self-drawn UIs where a coordinate click misses. Actions: invoke (press/click), set_value (write text into edit/combobox), get_value (read it back), set_range (numeric slider/spinner), toggle (checkbox/switch), expand/collapse (tree/combo/menu), select (list/tree item), focus, scroll_into_view. Indices are renumbered by every uia_tree call.", {
            {"idx", "integer", true, "Element index from the latest uia_tree result (root is 0)"},
            {"action", "string", true, "invoke | set_value | get_value | set_range | toggle | expand | collapse | select | focus | scroll_into_view"},
            {"value", "string", false, "Value for set_value (text) or set_range (number as string)"},
        }},
        // ── P4 通道探测（Windows: UIA / 其余平台优雅报错） ──
        // 目标程序不固定时没有"通用单点方案"：能不能走语义通道/窗口消息，取决于目标
        // 而不是取决于我们。所以先探一次，再按探测结论动作。
        {"ui_probe", "Probe a window (or a screen point) BEFORE acting on it, and get back which control channel to use and why. Read-only: it injects no input, does not move the cursor or change focus, and does not invalidate a previous uia_tree scan. Reports: the window's process/class kind (chromium | qt | win32 | uwp | unknown), whether the target exposes a UI Automation tree (node + drivable-element counts, with the lazy-a11y rescan already applied), whether synthesized window messages can reach it (blocked for Chromium/Electron and for targets running at higher integrity than us), and whether the target is occluded at the point you intend to click. Then follow its 'recommended' verdict: action='uia' -> use uia_tree + uia_action; mouse_method='sendinput' -> mouse_click is safe; mouse_method='window' -> pass method='window' to mouse_click so the click is delivered as a window message WITHOUT touching the user's cursor or focus. Call this once per target window; its verdict is remembered by mouse_click(method='auto').", {
            {"hwnd", "string", false, "Window id from window_list (hex '0x…'). Omit = foreground window. Ignored when x/y are given"},
            {"x", "number", false, "Optional screen-relative ratio in [0.0, 1.0]; with y, probes the window that is actually AT that point — answers 'what would mouse_click(x,y) hit?' including occlusion"},
            {"y", "number", false, "Optional screen-relative ratio in [0.0, 1.0] (both x and y required together)"},
            {"screen", "integer", false, "Monitor index for x/y: 0 = primary (default), 1..n = secondary monitors"},
            {"max_depth", "integer", false, "Max UIA tree depth to inspect, 1~8 (default 4)"},
            {"max_nodes", "integer", false, "Max UIA elements to inspect, 1~300 (default 120)"},
        }},
    };
    return defs;
}

// ======================================================================
// TOOL DISPATCH
// ======================================================================
// 崩溃取证：每次工具调用 start/end 各落一行（立即 flush）到 AppLocalData/tool_trace.log。
// 进程闪退后最后一行 "start" 而无配对 "end" 即为肇事工具及其入参。
// 开关：MV_TOOL_TRACE=1 才记录（默认关）。常规运行不写：每次工具调用两次
// CreateFileW+flush 会被杀软钩住，且该日志无上限增长（实测单机 10MB+）。
namespace {
inline bool toolTraceEnabled()
{
    static const bool on = qEnvironmentVariableIntValue("MV_TOOL_TRACE") == 1;
    return on;
}

void toolTrace(const QString& line)
{
    if (!toolTraceEnabled()) return;
    static QMutex mutex;
    QMutexLocker lock(&mutex);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dir);   // 首跑目录不存在时 QFile::open 静默失败——取证日志绝不能丢
    QFile f(dir + QStringLiteral("/tool_trace.log"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    f.write(line.toUtf8());
    f.write("\n");
    f.flush();
}

struct ToolTraceGuard
{
    explicit ToolTraceGuard(const QString& name, const QJsonObject& args)
        : name(name)
    {
        if (!_on) return;   // 关掉时连 args 序列化都省了（大入参的 JSON 化不便宜）
        timer.start();
        QString brief = QString::fromUtf8(QJsonDocument(args).toJson(QJsonDocument::Compact));
        brief.replace(QLatin1Char('\n'), QLatin1Char(' '));
        if (brief.size() > 240) brief.truncate(240);
        toolTrace(QStringLiteral("%1 start %2 [%3] %4")
                      .arg(QDateTime::currentDateTime().toString(QStringLiteral("MM-dd HH:mm:ss.zzz")),
                           name,
                           QThread::currentThread() == qApp->thread()
                               ? QStringLiteral("main") : QStringLiteral("worker"),
                           brief));
    }
    ~ToolTraceGuard()
    {
        if (!_on) return;
        toolTrace(QStringLiteral("%1 end   %2 %3ms")
                      .arg(QDateTime::currentDateTime().toString(QStringLiteral("MM-dd HH:mm:ss.zzz")),
                           name)
                      .arg(timer.elapsed()));
    }
    QString name;
    QElapsedTimer timer;
    const bool _on = toolTraceEnabled();
};
} // namespace

QString FileToolEngine::execute(const QString& name, const QJsonObject& args, QString& errorOut, QAtomicInt* cancelFlag, QJsonArray* imagesOut)
{
    static const QStringList validTools = {
        QStringLiteral("read"), QStringLiteral("read_file"),
        QStringLiteral("write"), QStringLiteral("write_file"),
        QStringLiteral("edit"), QStringLiteral("edit_file"),
        QStringLiteral("bash"), QStringLiteral("shell"), QStringLiteral("execute_command"),
        QStringLiteral("grep"), QStringLiteral("glob"), QStringLiteral("webfetch"), QStringLiteral("apply_patch"),
        QStringLiteral("websearch"),
        QStringLiteral("screenshot"), QStringLiteral("read_media"),
        QStringLiteral("mouse_get_position"), QStringLiteral("mouse_set_position"),
        QStringLiteral("mouse_click"), QStringLiteral("mouse_scroll"), QStringLiteral("keyboard_type"), QStringLiteral("key_press"),
        QStringLiteral("clipboard_read"),
        QStringLiteral("wait"),
        // P2/P3 跨平台：window_list/window_activate 三平台实现；
        // uia_tree Windows(UIA)/macOS(AX) 实现，Linux 运行时优雅报错
        QStringLiteral("window_list"), QStringLiteral("window_activate"), QStringLiteral("uia_tree"),
        QStringLiteral("uia_action"),
        // P4 通道探测：只读，Windows(UIA) 实现，其余平台优雅报错
        QStringLiteral("ui_probe")
    };
    QString toolName = name;
    if (!toolName.isEmpty() && !validTools.contains(toolName)) {
        QString lower = toolName.toLower();
        if (validTools.contains(lower)) toolName = lower;
    }
    ToolTraceGuard traceGuard(toolName, args);
    if (toolName.isEmpty()) {
        errorOut = QStringLiteral("Tool name is empty");
        return {};
    }
    // 旧名 → opencode 新名
    if (toolName == "read_file") toolName = "read";
    else if (toolName == "write_file") toolName = "write";
    else if (toolName == "edit_file") toolName = "edit";
    else if (toolName == "shell" || toolName == "execute_command") toolName = "bash";
    auto mutableArgs = args;
    {
        if (toolName == "read" || toolName == "write" || toolName == "edit") {
            static const QVector<QPair<QString,QString>> fileArgMap = {
                {"path","filePath"},{"file_path","filePath"},
                {"old_string","oldString"},{"new_string","newString"},
                {"replace_all","replaceAll"},
            };
            for (const auto& [from, to] : fileArgMap) {
                if (mutableArgs.contains(from) && !mutableArgs.contains(to)) {
                    mutableArgs[to] = mutableArgs[from];
                    mutableArgs.remove(from);
                }
            }
        }
        if (toolName == "apply_patch") {
            if (mutableArgs.contains("patch_text") && !mutableArgs.contains("patchText")) {
                mutableArgs["patchText"] = mutableArgs["patch_text"];
                mutableArgs.remove("patch_text");
            }
        }
    }
    auto validationError = validateToolArgs(toolName, mutableArgs);
    if (!validationError.isEmpty()) {
        errorOut = validationError;
        return {};
    }
    if (toolName == "read") return executeReadFile(mutableArgs, errorOut);
    if (toolName == "write") return executeWriteFile(mutableArgs, errorOut);
    if (toolName == "edit") return executeEditFile(mutableArgs, errorOut);
    if (toolName == "bash") return executeShell(mutableArgs, errorOut, cancelFlag);
    if (toolName == "grep") return executeGrep(mutableArgs, errorOut);
    if (toolName == "glob") return executeGlob(mutableArgs, errorOut);
    if (toolName == "webfetch") return executeWebfetch(mutableArgs, errorOut);
    if (toolName == "apply_patch") return executeApplyPatch(mutableArgs, errorOut);
    if (toolName == "websearch") return executeWebsearch(mutableArgs, errorOut);
    if (toolName == "screenshot") return executeScreenshot(mutableArgs, errorOut, imagesOut);
    if (toolName == "read_media") return executeReadMedia(mutableArgs, errorOut, imagesOut);
    if (toolName == "mouse_get_position") return executeMouseGetPos(mutableArgs, errorOut);
    if (toolName == "mouse_set_position") return executeMouseSetPos(mutableArgs, errorOut);
    if (toolName == "mouse_click") return executeMouseClick(mutableArgs, errorOut);
    if (toolName == "mouse_scroll") return executeMouseScroll(mutableArgs, errorOut);
    if (toolName == "keyboard_type") return executeKeyboardType(mutableArgs, errorOut);
    if (toolName == "key_press") return executeKeyPress(mutableArgs, errorOut);
    if (toolName == "clipboard_read") return executeClipboardRead(mutableArgs, errorOut);
    if (toolName == "wait") return executeWait(mutableArgs, errorOut);
    if (toolName == "window_list") return executeWindowList(mutableArgs, errorOut);
    if (toolName == "window_activate") return executeWindowActivate(mutableArgs, errorOut);
    if (toolName == "uia_tree") return executeUiaTree(mutableArgs, errorOut);
    if (toolName == "uia_action") return executeUiaAction(mutableArgs, errorOut);
    if (toolName == "ui_probe") return executeUiProbe(mutableArgs, errorOut);
    // 未知工具兜底：报错必须能"教育"模型 —— 明说工具不存在、禁止重试，并列出可用清单。
    // 只回一句"未知工具: 'xxx'"时，部分模型意识不到要换工具，会原样反复重试
    // （实测同一幻觉工具名连挂数轮的根源就是这条报错缺纠正信息）。错误统一英文：
    // 指令跟随对英文最稳，中文报错容易被弱模型当噪声忽略。
    QStringList canonical = validTools;
    canonical.removeAll(QStringLiteral("read_file"));
    canonical.removeAll(QStringLiteral("write_file"));
    canonical.removeAll(QStringLiteral("edit_file"));
    canonical.removeAll(QStringLiteral("shell"));
    canonical.removeAll(QStringLiteral("execute_command"));
    errorOut = QStringLiteral(
        "TOOL CALL FAILED: unknown tool \"%1\". It does not exist in this environment — "
        "do NOT call it again. Available tools: %2. Pick one of those instead.")
        .arg(toolName, canonical.join(QStringLiteral(", ")));
    return {};
}

// ======================================================================
// Screenshot / Read-media — return images via imagesOut for multimodal models
// ======================================================================
// 传给大模型的图片统一压缩策略：最长边超过 1568px 按长宽比缩放。
// 对齐 Anthropic Computer Use 最佳实践：Claude API 最长边上限 1568px，
// 超过会被 provider 内部强制缩放，导致模型看到的图与传入尺寸不一致 → 坐标偏差。
// 坐标系统用「屏幕比例」（0.0~1.0），与图像缩放完全解耦，故图像可自由压缩。
//
// 编码阶梯（顺序很重要）：**先换编码，再退分辨率**。
// 现场实测（chat_20261103_113037 的两张 1568×980 UI 截图）：无损 PNG 482KB / 608KB，
// 同分辨率 JPEG q85 只有 170KB / 172KB —— 像素一个没少，体积降到 1/2.8。而缩到
// 1024 宽虽然更小，正文和小字会直接糊掉。所以：
//   PNG ≤ 180KB  → 原样（无损，图标/线框图最合适）
//   否则 JPEG q85 → q75 → q65，仍超标才 0.75/0.5/0.35 逐档缩分辨率。
// 这么做的另一个原因：当前网关把 base64 当文本计 token（实测 ~0.7 token/字符），
// 482KB 的 PNG 一张就是 ~44 万 token，比整个 256K 窗口还大。
static QJsonObject encodeImageForModel(QImage image, int* outW = nullptr, int* outH = nullptr)
{
    // 最长边 1568px（Anthropic Computer Use 推荐上限），超过按长宽比压缩
    const int kMaxLongSide = 1568;
    if (qMax(image.width(), image.height()) > kMaxLongSide) {
        if (image.width() >= image.height())
            image = image.scaledToWidth(kMaxLongSide, Qt::SmoothTransformation);
        else
            image = image.scaledToHeight(kMaxLongSide, Qt::SmoothTransformation);
    }
    if (outW) *outW = image.width();
    if (outH) *outH = image.height();

    constexpr int kTargetBytes = 180 * 1024;   // ~16 万 token（按 0.7 token/base64 字符）

    auto pngBytes = [](const QImage& img) {
        QByteArray ba;
        QBuffer buf(&ba);
        buf.open(QIODevice::WriteOnly);
        img.save(&buf, "PNG");
        buf.close();
        return ba;
    };
    auto jpegBytes = [](const QImage& img, int quality) {
        // JPEG 无 alpha：透明像素直接编码会变黑，先合成到白底再编码。
        // 仅在有 alpha 时才多做一次全图拷贝（普通 RGB 图走零拷贝分支）。
        QImage src = img;
        if (src.hasAlphaChannel()) {
            QImage flattened(src.size(), QImage::Format_RGB32);
            flattened.fill(Qt::white);
            QPainter pp(&flattened);
            pp.drawImage(0, 0, src);
            pp.end();
            src = flattened;
        }
        QByteArray ba;
        QBuffer buf(&ba);
        buf.open(QIODevice::WriteOnly);
        src.save(&buf, "JPEG", quality);
        buf.close();
        // 编码失败时 ba 为空或首字节非 JPEG SOI(0xFF)：交给调用方继续降档。
        if (ba.isEmpty() || static_cast<unsigned char>(ba[0]) != 0xFF)
            return QByteArray();
        return ba;
    };

    QByteArray chosen = pngBytes(image);
    bool useJpeg = false;
    if (chosen.size() > kTargetBytes) {
        struct Tier { double scale; int quality; };
        static const Tier kTiers[] = {
            {1.00, 85}, {1.00, 75}, {1.00, 65},
            {0.75, 80}, {0.75, 65},
            {0.50, 75}, {0.50, 60},
            {0.35, 70},
        };
        QByteArray best;   // 全部档位都超标时的兜底：取最小的那一份
        bool haveJpeg = false;
        for (const Tier& t : kTiers) {
            QImage tierImage = (t.scale >= 1.0)
                ? image
                : image.scaled(qMax(1, int(image.width() * t.scale)),
                               qMax(1, int(image.height() * t.scale)),
                               Qt::KeepAspectRatio, Qt::SmoothTransformation);
            const QByteArray ba = jpegBytes(tierImage, t.quality);
            if (ba.isEmpty()) continue;
            if (!haveJpeg || ba.size() < best.size()) {
                best = ba;
                haveJpeg = true;
            }
            if (ba.size() <= kTargetBytes) break;
        }
        if (haveJpeg) {
            chosen = best;
            useJpeg = true;
        }
        // JPEG 全部失败：保留 PNG（体积大但至少可用），由上游的压缩线兜底。
    }

    QJsonObject img;
    img[QStringLiteral("data")] = QString::fromLatin1(chosen.toBase64());
    img[QStringLiteral("mimeType")] = useJpeg ? QStringLiteral("image/jpeg")
                                              : QStringLiteral("image/png");
    return img;
}

// screenshot 专用编码：最长边超过 1568px 时按长宽比压缩。
// 对齐 Anthropic Computer Use 最佳实践：Claude API 最长边上限 1568px，
// 超过会被 provider 内部强制缩放，模型看到的图与传入尺寸不一致 → 坐标偏差。
// 压缩后 LLM 看到的图像尺寸 = sentW/sentH（即返回给 LLM 的 image_size）。
// 坐标系统用「屏幕比例」（0.0~1.0），与图像缩放完全解耦，
// mouse 工具按比例 ×物理屏幕尺寸还原物理像素。
// 压缩/JPEG 兜底逻辑与 read_media 完全一致，统一委托 encodeImageForModel，
// 避免两条路径再次漂移（此前 read_media 就漏了 >4MB 转 JPEG 的分支）。
static QJsonObject encodeScreenshotForModel(QImage image, int* outW = nullptr, int* outH = nullptr){
    return encodeImageForModel(std::move(image), outW, outH);
}

// settle 等待：动作 → UI 加载/动画 → 截屏 之间的间隔（桌面应用取比浏览器短的值）
static int settleMsForTool(const QString& toolName)
{
    if (toolName == QLatin1String("mouse_click")) return 1000;
    if (toolName == QLatin1String("mouse_scroll")) return 400;
    if (toolName == QLatin1String("window_activate")) return 500;
    return 300;  // mouse_set_position / keyboard_type / key_press
}

// ── 输入动作后的自动状态截图（对齐 OpenAI CUA 宿主循环） ──
// settle：点击/滚动会触发 UI 加载与动画，立即截图会截到加载前的画面，模型会误判
// "点了没反应"（对齐 CUA 参考实现 click 1.5s / 其他 0.5s 的 settle，取桌面更短值）。
// 函数体在下方多显示器 helper 之后定义（需要 screenFromIndex / screenIndexOf /
// 光标标记 helper；须先声明于 FileToolEngine.h）。

// region 参数为归一化比例 {x, y, width, height}，取值 [0.0, 1.0]，
// 相对于基准尺寸（screenshot 用屏幕物理尺寸，read_media 用图像原始尺寸）。
// 内部 ×基准尺寸 = 像素 rect，供 grabWindow / QImage::copy 使用。
// 兼容数字(0.07)与字符串("0.07")两种 JSON 形式（LLM 有时会传字符串）。
static double ratioFromJson(const QJsonValue& v, double defaultVal = 0.0)
{
    if (v.isDouble()) return v.toDouble(defaultVal);
    if (v.isString()) {
        bool ok = false;
        double d = v.toString().toDouble(&ok);
        return ok ? d : defaultVal;
    }
    return defaultVal;
}
static QRect regionFromArgs(const QJsonObject& args, const QSize& basisSize, QString* errorOut = nullptr)
{
    const QJsonObject r = args.value(QStringLiteral("region")).toObject();
    if (r.isEmpty()) return QRect();
    if (basisSize.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("region requires a non-empty basis size");
        return QRect();
    }
    double rx = ratioFromJson(r.value(QStringLiteral("x")), 0.0);
    double ry = ratioFromJson(r.value(QStringLiteral("y")), 0.0);
    double rw = ratioFromJson(r.value(QStringLiteral("width")), 0.0);
    double rh = ratioFromJson(r.value(QStringLiteral("height")), 0.0);
    // 校验比例范围
    auto invalid = [errorOut](const QString& msg) -> QRect {
        if (errorOut) *errorOut = msg;
        return QRect();
    };
    if (rx < 0.0 || ry < 0.0 || rw <= 0.0 || rh <= 0.0 ||
        rx > 1.0 || ry > 1.0 || rw > 1.0 || rh > 1.0 ||
        rx + rw > 1.0 + 1e-6 || ry + rh > 1.0 + 1e-6) {
        // 报错信息面向 LLM：必须包含收到的实际值和换算提示，否则弱模型无法定位问题，
        // 会死循环重试同一畸形调用（见 regionFromArgs 的调用方）。
        return invalid(
            QStringLiteral("region {x,y,width,height} INVALID: received x=%1, y=%2, width=%3, height=%4, basis size = %5x%6. "
                           "All four values MUST be RATIOS (normalized fractions) in [0.0, 1.0] relative to the FULL image/screen size — "
                           "they are NOT pixel coordinates. Rules: 0<=x<1, 0<=y<1, 0<width<=1, 0<height<=1, x+width<=1, y+height<=1 "
                           "(e.g. {x:0.25, y:0.25, width:0.5, height:0.5} crops the center quadrant). "
                           "To convert pixel values into ratios: ratio = pixel_value / basis_size, "
                           "e.g. for basis %5x%6, pixel x=100 -> x=100/%5=%7, pixel y=200 -> y=200/%6=%8, "
                           "100px wide -> width=100/%5=%9, 200px tall -> height=200/%6=%10. Fix the region and retry.")
                .arg(rx, 0, 'g', 6).arg(ry, 0, 'g', 6).arg(rw, 0, 'g', 6).arg(rh, 0, 'g', 6)
                .arg(basisSize.width()).arg(basisSize.height())
                .arg(100.0 / basisSize.width() <= 1.0 ? 100.0 / basisSize.width() : 1.0, 0, 'g', 6)
                .arg(200.0 / basisSize.height() <= 1.0 ? 200.0 / basisSize.height() : 1.0, 0, 'g', 6)
                .arg(100.0 / basisSize.width() <= 1.0 ? 100.0 / basisSize.width() : 1.0, 0, 'g', 6)
                .arg(200.0 / basisSize.height() <= 1.0 ? 200.0 / basisSize.height() : 1.0, 0, 'g', 6));
    }
    int px = qRound(rx * basisSize.width());
    int py = qRound(ry * basisSize.height());
    int pw = qRound(rw * basisSize.width());
    int ph = qRound(rh * basisSize.height());
    if (pw <= 0 || ph <= 0) {
        return invalid(QStringLiteral("region too small after scaling to pixels"));
    }
    return QRect(px, py, pw, ph);
}

// ======================================================================
// 多显示器支持（P2）：screen 索引约定 0 = 主屏，1..n = 副屏（QGuiApplication::screens() 顺序）。
// 比例坐标始终「相对于所选屏幕」。逻辑↔物理换算法则（Qt High-DPI 模型，见 Qt 6.9
// qscreen.cpp QScreenPrivate::updateGeometry / qhighdpiscaling_p.h scaleAndOrigin）：
//   QScreen::geometry() = (原生左上角 O, 原生尺寸/dpr)   ← 原点不缩放，只有尺寸被除
//   逻辑点 L → 原生点 N：N = O + (L - O) * dpr
// 所以**绝不能**写 N = L * dpr：非主屏且 dpr≠1 时会整体偏移 O*(dpr-1) 像素。
// 注：geometry().width()*dpr 与真实物理宽度最多差 1px（公开 API 只有取整后的逻辑尺寸），
//     除 region 基准这种要求像素级精确的地方（已改用抓到的图自身尺寸）外影响可忽略。
// ======================================================================

// 容错整数解析：LLM 偶尔把数字传成字符串（同 ratioFromJson 的兼容策略）
static int intFromJsonTolerant(const QJsonValue& v, int defaultVal)
{
    if (v.isDouble()) return qRound(v.toDouble());
    if (v.isString()) {
        bool ok = false;
        const int i = v.toString().toInt(&ok);
        return ok ? i : defaultVal;
    }
    return defaultVal;
}

static qreal screenDprOr1(QScreen* screen)
{
    const qreal dpr = screen ? screen->devicePixelRatio() : 0.0;
    return dpr > 0.0 ? dpr : 1.0;
}

static QSize screenPhysicalSize(QScreen* screen)
{
    if (!screen) return QSize();
    return ScreenCoordMath::nativeScreenRect(screen->geometry(), screenDprOr1(screen)).size();
}

// screen 索引 → QScreen。越界时报错信息列出全部可用屏幕（索引:宽x高@偏移），
// 模型据此可自行改对索引，不再瞎猜。
static QScreen* screenFromIndex(int index, QString* errorOut = nullptr)
{
    const QList<QScreen*> screens = QGuiApplication::screens();
    QScreen* primary = QGuiApplication::primaryScreen();
    if (!primary && !screens.isEmpty()) primary = screens.first();
    if (!primary) {
        if (errorOut) *errorOut = QStringLiteral("No screen available");
        return nullptr;
    }
    if (index == 0) return primary;
    QList<QScreen*> others;
    for (QScreen* s : screens)
        if (s != primary) others.append(s);
    if (index < 1 || index > others.size()) {
        if (errorOut) {
            QStringList list;
            const QRect pg = primary->geometry();
            list << QStringLiteral("0:%1x%2@(%3,%4)").arg(pg.width()).arg(pg.height()).arg(pg.x()).arg(pg.y());
            for (int i = 0; i < others.size(); ++i) {
                const QRect g = others[i]->geometry();
                list << QStringLiteral("%1:%2x%3@(%4,%5)").arg(i + 1).arg(g.width()).arg(g.height()).arg(g.x()).arg(g.y());
            }
            *errorOut = QStringLiteral("screen index %1 out of range (valid: 0~%2). Available screens (index:WxH@logicalOffset): %3. "
                                       "Call window_list to see which screen each window is on.")
                            .arg(index).arg(others.size()).arg(list.join(QLatin1String("; ")));
        }
        return nullptr;
    }
    return others[index - 1];
}

// QScreen → screen 索引（找不到返回 -1）
static int screenIndexOf(QScreen* screen)
{
    if (!screen) return -1;
    QScreen* primary = QGuiApplication::primaryScreen();
    if (screen == primary) return 0;
    int idx = 1;
    for (QScreen* s : QGuiApplication::screens()) {
        if (s == primary) continue;
        if (s == screen) return idx;
        ++idx;
    }
    return -1;
}

// 屏幕比例 → 全局物理像素（SetCursorPos / XWarpPointer 等原生 API 的口径）。
// 换算法则见 ScreenCoordMath.h：native = O + (logical - O) * dpr，O = 屏原生左上角。
static QPoint ratioToPhysicalOnScreen(QScreen* screen, double rx, double ry)
{
    return ScreenCoordMath::ratioToNative(screen->geometry(), screenDprOr1(screen), rx, ry);
}

// 全局物理点 → 所在 screen 索引（不在任何屏内返回 -1）
static int screenIndexForPhysicalPoint(const QPoint& p)
{
    const QList<QScreen*> screens = QGuiApplication::screens();
    QScreen* primary = QGuiApplication::primaryScreen();
    QList<QScreen*> ordered;
    if (primary) ordered.append(primary);
    for (QScreen* s : screens)
        if (s != primary) ordered.append(s);
    for (int i = 0; i < ordered.size(); ++i) {
        QScreen* s = ordered[i];
        if (ScreenCoordMath::nativeRectContains(s->geometry(), screenDprOr1(s), p)) return i;
    }
    return -1;
}

// 工具 args 里的 screen 参数（缺省 0 = 主屏）→ QScreen
static QScreen* screenFromArgs(const QJsonObject& args, QString* errorOut = nullptr)
{
    const int idx = intFromJsonTolerant(args.value(QStringLiteral("screen")), 0);
    return screenFromIndex(idx, errorOut);
}

// ── 截图光标标记（P3）：在截图上画出当前鼠标位置（红圈白描边+十字线），
// 让模型能直接看到光标实际落点（尤其动作后自动截图：点没点中一目了然）。
// devicePos 为图像设备像素坐标；光标不在本图范围内时不画。
static void drawCursorMarker(QImage& img, const QPointF& devicePos)
{
    if (img.isNull()) return;
    const QRectF bounds(img.rect());
    if (!bounds.adjusted(-1, -1, 1, 1).contains(devicePos)) return;
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal r1 = 15.0, r2 = 5.0;
    const QColor red(255, 64, 32), white(255, 255, 255, 230);
    QPen wPen(white, 3.0), rPen(red, 2.0);
    p.setBrush(Qt::NoBrush);
    p.setPen(wPen); p.drawEllipse(devicePos, r1 + 1.5, r1 + 1.5);
    p.setPen(rPen); p.drawEllipse(devicePos, r1, r1);
    // 十字线（与外圈留 gap，不遮圈）
    p.setPen(wPen);
    p.drawLine(QPointF(devicePos.x() - r1 - 9, devicePos.y()), QPointF(devicePos.x() - r1 - 2, devicePos.y()));
    p.drawLine(QPointF(devicePos.x() + r1 + 2, devicePos.y()), QPointF(devicePos.x() + r1 + 9, devicePos.y()));
    p.drawLine(QPointF(devicePos.x(), devicePos.y() - r1 - 9), QPointF(devicePos.x(), devicePos.y() - r1 - 2));
    p.drawLine(QPointF(devicePos.x(), devicePos.y() + r1 + 2), QPointF(devicePos.x(), devicePos.y() + r1 + 9));
    p.setPen(Qt::NoPen); p.setBrush(red);
    p.drawEllipse(devicePos, r2, r2);
    p.end();
}

// 光标（全局逻辑坐标）相对某屏截图的设备像素位置；光标不在该屏返回无效点
static QPointF cursorDevicePosOnScreen(QScreen* screen, qreal imgDpr)
{
    const QPoint cur = QCursor::pos();
    const QRect geo = screen->geometry();
    if (!geo.contains(cur)) return QPointF();
    const qreal dpr = imgDpr > 0.0 ? imgDpr : screenDprOr1(screen);
    return QPointF((cur.x() - geo.x()) * dpr, (cur.y() - geo.y()) * dpr);
}

// ── 输入动作后的自动状态截图（对齐 OpenAI CUA 宿主循环） ──
// 截屏失败静默返回空串——动作本身可能已生效，不应把截屏失败当成动作失败。
// screenIndex >= 0 时抓指定屏（window_activate 等结果里带 screen 的工具传入），
// 否则抓光标所在屏（鼠标/键盘动作都发生在光标处），兜底主屏。
// 全屏图指纹（动作后画面变化检测用）。逐扫描线 qHashBits，与随后的 PNG 编码相比
// 开销可忽略；只对「逐像素完全一致」判定为未变化——宁可漏报"没变"，不可误报"没变"
// 让模型忽略真实变化。
static quint64 imageHash64(const QImage& img)
{
    const int h = img.height();
    if (h <= 0) return 0;
    quint64 acc = 0x9E3779B97F4A7C15ull;
    for (int y = 0; y < h; ++y) {
        acc ^= qHashBits(img.constScanLine(y), size_t(img.bytesPerLine()), size_t(y) + 1)
               + 0x9E3779B97F4A7C15ull + (acc << 6) + (acc >> 2);
    }
    return acc;
}

// 上一张 post_action_state 的指纹（仅主线程访问：capturePostActionState 强制主线程）
static quint64 s_lastStateHash = 0;
static int s_lastStateScreen = -1;
static bool s_lastStateValid = false;

// AI 最后一次鼠标动作留下的光标位置（Qt 逻辑坐标）。用户中途动鼠标时，下一次
// 动作后的光标就不再落在这里 → capturePostActionState 据此提示"可能有人在同时操作"。
// 光标类工具都强制主线程执行，无需加锁。
static QPoint s_lastAiCursorPos(-1, -1);

// ======================================================================
// 用户让路 / 光标归还 / 合成窗口消息通道
//   三者都是"不和用户抢机器"的实现层，只被主线程的输入工具使用。
// ======================================================================

// ── 让路闸门（P1）──
// L1（SendInput）注定要占用系统输入栈，无法"不抢"，只能礼让。判据是系统级的
// "最后一次输入"时间戳：用户最近动过 → 等；用户停手 → 放行。
//
// 必须处理的陷阱：我们自己注入的输入同样会刷新 GetLastInputInfo。不区分的话，
// 连续动作会被自己上一次注入判成"用户正在操作"而自锁。故留一枚 s_lastAiInputTick：
// 与 li.dwTime 相等 ⇒ 最后一次输入就是 AI 干的，此后用户没动过 ⇒ 不算活跃。
#ifdef Q_OS_WIN
static DWORD s_lastAiInputTick = 0;
static bool s_hasAiInputTick = false;
#endif
// 判定"用户正在操作"的时间窗：小于它认为用户还在这台机器上动手
static const int kUserActiveWindowMs = 800;

static bool userIsActiveOnDesktop(int thresholdMs)
{
#ifdef Q_OS_WIN
    LASTINPUTINFO li = {};
    li.cbSize = sizeof(LASTINPUTINFO);
    if (!GetLastInputInfo(&li)) return false;
    if (s_hasAiInputTick && li.dwTime == s_lastAiInputTick) return false;  // 最后输入 = AI 自己注入的
    // DWORD 相减对 49.7 天回绕是正确的（无符号回绕）
    return (GetTickCount() - li.dwTime) < static_cast<DWORD>(thresholdMs);
#else
    Q_UNUSED(thresholdMs);
    return false;   // 平台无此 API：不让路，保持既有行为
#endif
}

// 记录"刚才这次输入是 AI 注入的"（在真正调用 SendInput/XTest/CGEvent 之后立刻调用）
static void noteAiInjectedInput()
{
#ifdef Q_OS_WIN
    s_lastAiInputTick = GetTickCount();
    s_hasAiInputTick = true;
#endif
}

// 让路：用户正在操作时最多等 budgetMs（硬钳到 kMaxYieldMs），等到用户停手就放行；
// 等不到就放弃并返回错误，让模型过一会儿重试（它有 wait 工具，不必由我们干等）。
// 返回空串 = 可以开始；非空 = 用户仍在操作，作为 errorOut 返回、动作不执行。
//
// 为什么必须硬钳：调用它的工具（mouse_*/keyboard_type/key_press/window_activate）
// 全是 SyncMainThread，等待期间**主线程不处理任何 Qt 事件** —— 界面不重绘、点不动
// "停止"。而这段等待偏偏只在"用户正在操作"时发生，也就是最不该卡的时刻；预算给大
// 等于拿冻结界面去换一个未必会来的停手瞬间。600ms 是"用户能察觉、但不会以为程序
// 死了"的上限（Windows 约 5s 才把窗口标成无响应，之前的卡顿全靠这层钳制兜住）。
// 只做毫秒切片睡眠，不跑 processEvents —— 输入工具本就在主线程同步执行，
// 让 Qt 事件在工具调用中途重入会引入新的竞态（等价于在 SendInput 中间开新回合）。
static const int kMaxYieldMs = 600;
static QString yieldToActiveUser(int budgetMs, const QString& toolName)
{
#ifdef Q_OS_WIN
    if (!userIsActiveOnDesktop(kUserActiveWindowMs)) return {};
    const int budget = qBound(0, budgetMs, kMaxYieldMs);
    const int sliceMs = 60;
    for (int waited = 0; waited < budget; waited += sliceMs) {
        QThread::msleep(static_cast<unsigned long>(qMin(sliceMs, budget - waited)));
        if (!userIsActiveOnDesktop(kUserActiveWindowMs)) return {};
    }
    if (!userIsActiveOnDesktop(kUserActiveWindowMs)) return {};
    LASTINPUTINFO li = {};
    li.cbSize = sizeof(LASTINPUTINFO);
    const int idle = GetLastInputInfo(&li)
        ? static_cast<int>(qMin<DWORD>(GetTickCount() - li.dwTime, 0x7FFFFFFF)) : -1;
    return QStringLiteral("the user is using the mouse/keyboard right now (last real input %1 ms ago), so %2 was "
                          "NOT performed — the AI does not fight the user for the machine. Wait a moment "
                          "(wait(until=\"screen_change\") or wait(seconds=2)) and then retry; pass "
                          "wait_for_idle_ms=0 only if the user explicitly wants the AI to push through.")
        .arg(idle).arg(toolName);
#else
    Q_UNUSED(budgetMs); Q_UNUSED(toolName);
    return {};
#endif
}

// ── 光标归还 ──
// 动作前记下用户把光标放在哪，动作后放回去：消掉"AI 一动光标就乱飞"的观感。
// 用物理像素（与 SetCursorPos 同一坐标系）；非 Windows 走 Qt 逻辑坐标。
struct PreActionCursor
{
    int x = -1;
    int y = -1;
    bool valid() const { return x >= 0 && y >= 0; }
};

static PreActionCursor captureCursorForRestore()
{
#ifdef Q_OS_WIN
    POINT p = {};
    if (GetCursorPos(&p)) return { static_cast<int>(p.x), static_cast<int>(p.y) };
    return {};
#else
    const QPoint p = QCursor::pos();
    return { p.x(), p.y() };
#endif
}

static void restoreCursorIfRequested(const PreActionCursor& c)
{
    if (!c.valid()) return;
#ifdef Q_OS_WIN
    SetCursorPos(c.x, c.y);
#else
    QCursor::setPos(c.x, c.y);
#endif
}

// ── ui_probe 的通道结论（目标窗口 → mouse_click 该走哪条通道）──
// "window"    = 目标接受合成窗口消息（PostMessage）：点击可以不动光标、不抢焦点；
// "sendinput" = 只能用物理注入。
// 存在的意义：mouse_click 的默认 method="auto" 只认"已经探过的窗口"的结论，没探过
// 就维持原来的 SendInput 行为 —— 绝不做没有依据的通道切换（Chromium/Electron 与
// 完整性级别高于我们的目标会把合成消息**静默丢弃**，盲切等于点空还不报错）。
// ui_probe 在工作线程写、mouse_click 在主线程读，故加锁。容量故意留小：结论只对
// "正在操作的那个目标"有意义，过期条目没有价值。
static QHash<quintptr, QString> s_mouseChannelVerdict;
static QMutex s_mouseChannelVerdictMutex;

static void rememberMouseChannelVerdict(quintptr hwnd, const QString& method)
{
    if (!hwnd || method.isEmpty()) return;
    QMutexLocker lk(&s_mouseChannelVerdictMutex);
    if (s_mouseChannelVerdict.size() > 32) s_mouseChannelVerdict.clear();
    s_mouseChannelVerdict.insert(hwnd, method);
}

static QString lookupMouseChannelVerdict(quintptr hwnd)
{
    if (!hwnd) return {};
    QMutexLocker lk(&s_mouseChannelVerdictMutex);
    return s_mouseChannelVerdict.value(hwnd);
}

#ifdef Q_OS_WIN
// 解析 method 参数 → 实际使用的通道。'postmessage'/'wm_message' 是 'window' 的同义写法。
// 关键点：auto 不猜，只跟随 ui_probe 写下的结论。
static QString resolveMouseChannel(const QString& rawMethod, HWND rootWnd, QString* reasonOut)
{
    const QString m = rawMethod.trimmed().toLower();
    if (m == QLatin1String("window") || m == QLatin1String("postmessage") || m == QLatin1String("wm_message")) {
        if (reasonOut) *reasonOut = QStringLiteral("forced by the caller (method='window')");
        return QStringLiteral("window");
    }
    if (m == QLatin1String("sendinput") || m == QLatin1String("input") || m == QLatin1String("physical")) {
        if (reasonOut) *reasonOut = QStringLiteral("forced by the caller (method='sendinput')");
        return QStringLiteral("sendinput");
    }
    const QString verdict = lookupMouseChannelVerdict(reinterpret_cast<quintptr>(rootWnd));
    if (verdict == QLatin1String("window")) {
        if (reasonOut) *reasonOut = QStringLiteral("ui_probe verified this window accepts synthesized messages");
        return QStringLiteral("window");
    }
    if (reasonOut) {
        *reasonOut = verdict.isEmpty()
            ? QStringLiteral("no ui_probe verdict for this window — staying on physical input")
            : QStringLiteral("ui_probe said this window drops synthesized messages");
    }
    return QStringLiteral("sendinput");
}

// 物理点下的"最深子窗口"（真正的消息目标）与它的顶层窗口。
// 控件多半是子窗口：把消息投给顶层不会被转发下去，必须投到真正含该点的那个窗口。
// 顶层窗口句柄用于 stable 的身份标识（ui_probe 的结论按它缓存）。
static HWND winWindowAtPhysicalPoint(int px, int py, HWND* rootOut)
{
    POINT p = { px, py };
    HWND hit = WindowFromPoint(p);
    if (rootOut) *rootOut = hit ? GetAncestor(hit, GA_ROOT) : nullptr;
    return hit;
}

// ── L2：把鼠标动作作为窗口消息投给目标 ──
// 不动光标、不抢焦点、不需要目标在前台。前提由 ui_probe 判定（非 Chromium/Electron
// 且完整性级别不高于我们）。注意 PostMessage 被 UIPI 拦下时**照样返回 TRUE**，
// 所以返回值只代表"消息投出去了"，不代表目标处理了它 —— 这也是默认不启用它的原因。
static bool winPostMouseAction(HWND target, int px, int py,
                               UINT downMsg, UINT upMsg, WPARAM buttonMask, WPARAM modifierMask,
                               int clicks, int delayMs, bool hasDrag, int toPx, int toPy)
{
    if (!target) return false;
    POINT c = { px, py };
    if (!ScreenToClient(target, &c)) return false;
    auto lparamFor = [](int x, int y) -> LPARAM {
        return MAKELPARAM(static_cast<WORD>(x & 0xFFFF), static_cast<WORD>(y & 0xFFFF));
    };
    const unsigned long delay = static_cast<unsigned long>(delayMs > 0 ? delayMs : 50);
    // hover 先行：不少控件要收到 WM_MOUSEMOVE 才进入 hover/armed 状态，直接按下去会没反应
    if (!PostMessageW(target, WM_MOUSEMOVE, modifierMask, lparamFor(c.x, c.y))) return false;
    QThread::msleep(15);
    if (hasDrag) {
        POINT cTo = { toPx, toPy };
        if (!ScreenToClient(target, &cTo)) return false;
        if (!PostMessageW(target, downMsg, modifierMask | buttonMask, lparamFor(c.x, c.y))) return false;
        QThread::msleep(delay);
        // 拖拽插值：单点跳变对多数拖放实现不会触发拖动开始
        constexpr int kSteps = 20;
        for (int i = 1; i <= kSteps; ++i) {
            const int mx = c.x + (cTo.x - c.x) * i / kSteps;
            const int my = c.y + (cTo.y - c.y) * i / kSteps;
            PostMessageW(target, WM_MOUSEMOVE, modifierMask | buttonMask, lparamFor(mx, my));
            QThread::msleep(10);
        }
        QThread::msleep(delay);
        return PostMessageW(target, upMsg, modifierMask, lparamFor(cTo.x, cTo.y)) != FALSE;
    }
    for (int i = 0; i < clicks; ++i) {
        if (i > 0) QThread::msleep(delay);
        if (!PostMessageW(target, downMsg, modifierMask | buttonMask, lparamFor(c.x, c.y))) return false;
        QThread::msleep(delay);
        if (!PostMessageW(target, upMsg, modifierMask, lparamFor(c.x, c.y))) return false;
    }
    return true;
}

// ── L2：滚轮 ──
// WM_MOUSEWHEEL/WM_MOUSEHWHEEL 的 lParam 用 **屏幕** 坐标（与点击消息不同，
// 点击消息用客户区坐标）—— 混用会滚到别的窗口上去。
static bool winPostMouseWheel(HWND target, int px, int py, int scrollX, int scrollY, WPARAM modifierMask)
{
    if (!target) return false;
    auto post = [&](UINT msg, int notches, int direction) -> bool {
        const int n = qAbs(notches);
        for (int i = 0; i < n; ++i) {
            const int delta = direction * WHEEL_DELTA;
            if (!PostMessageW(target, msg,
                              MAKEWPARAM(static_cast<WORD>(modifierMask), static_cast<WORD>(static_cast<SHORT>(delta))),
                              MAKELPARAM(static_cast<WORD>(px & 0xFFFF), static_cast<WORD>(py & 0xFFFF))))
                return false;
            QThread::msleep(20);
        }
        return true;
    };
    if (scrollY != 0 && !post(WM_MOUSEWHEEL, scrollY, scrollY > 0 ? -1 : 1)) return false;
    // scroll_x > 0 = 向右：WM_MOUSEHWHEEL 的正 delta 就是向右（与垂直方向相反）
    if (scrollX != 0 && !post(WM_MOUSEHWHEEL, scrollX, scrollX > 0 ? 1 : -1)) return false;
    return true;
}
#endif  // Q_OS_WIN

// Set-of-Mark：叠加到截图上的 uia_tree 元素编号框（见 uiaMarksForScreen 定义，
// Windows 走 UIA 元素缓存，其他平台为空）
struct UiaMark {
    int idx = 0;
    QRect rect;      // 全局物理像素
    QString name;
};
static QVector<UiaMark> uiaMarksForScreen(int screenIdx);

// Set-of-Mark 叠加：把最近一次 uia_tree 的元素框（全局物理像素）画到本屏截图上，
// 标注它们的 idx。模型于是可以"按编号选目标"——uia_action(idx) 或
// mouse_click(cx, cy)，不必再凭像素猜密集 UI 里的位置。
// 图坐标 = (物理像素 - 屏逻辑原点) - 裁剪偏移（ScreenCoordMath：屏原点不随 dpr 缩放）。
// 返回画出的标记数。
static int drawUiaMarks(QImage& img, QScreen* screen, const QRect& cropRect, int maxMarks = 80)
{
    if (!screen || img.isNull()) return 0;
    const QVector<UiaMark> marks = uiaMarksForScreen(screenIndexOf(screen));
    if (marks.isEmpty()) return 0;
    const QRect geo = screen->geometry();
    QPainter p(&img);
    QFont f = p.font();
    f.setPixelSize(12);
    p.setFont(f);
    int drawn = 0;
    for (const auto& m : marks) {
        if (drawn >= maxMarks) break;
        const QRect r(m.rect.x() - geo.x() - cropRect.x(),
                      m.rect.y() - geo.y() - cropRect.y(),
                      m.rect.width(), m.rect.height());
        const QRect clipped = r.intersected(img.rect());
        if (clipped.width() < 2 || clipped.height() < 2) continue;
        p.setPen(QPen(QColor(255, 64, 64, 210), 1));
        p.drawRect(clipped.adjusted(0, 0, -1, -1));
        const QRect labelRect(clipped.left(), qMax(0, clipped.top() - 14), 30, 14);
        p.fillRect(labelRect, QColor(220, 48, 48, 235));
        p.setPen(Qt::white);
        p.drawText(labelRect, Qt::AlignCenter, QString::number(m.idx));
        ++drawn;
    }
    p.end();
    return drawn;
}

QString FileToolEngine::capturePostActionState(const QString& toolName, QString& errorOut, QJsonArray* imagesOut, int screenIndex)
{
    Q_UNUSED(errorOut);
    if (!imagesOut) return {};
    if (QThread::currentThread() != qApp->thread()) return {};
    QThread::msleep(toolName == QStringLiteral("wait") ? 0 : settleMsForTool(toolName));
    QScreen* screen = (screenIndex >= 0) ? screenFromIndex(screenIndex, nullptr) : nullptr;
    if (!screen) screen = QGuiApplication::screenAt(QCursor::pos());
    if (!screen) screen = QGuiApplication::primaryScreen();
    if (!screen) return {};
    QPixmap pm = screen->grabWindow(0);
    if (pm.isNull()) return {};
    QImage img = pm.toImage();
    const int idx = screenIndexOf(screen);
    // 画面变化检测：与上一张状态图比对（光标移动不算——标记在 hash 之后才画）。
    // 点空/焦点不在目标窗口/UI 未刷新是计算机使用最常见的失败，两张一模一样的图
    // 模型很难自行察觉，回传一个明确的 screen_changed=false 比让它再截一次更省更准。
    const quint64 stateHash = imageHash64(img);
    const bool screenChanged = !(s_lastStateValid && stateHash == s_lastStateHash
                                 && idx == s_lastStateScreen);
    s_lastStateHash = stateHash;
    s_lastStateScreen = idx;
    s_lastStateValid = true;
    // 光标标记：模型直接看到鼠标实际落点/当前焦点位置
    const QPointF curPos = cursorDevicePosOnScreen(screen, screenDprOr1(screen));
    if (!curPos.isNull()) drawCursorMarker(img, curPos);
    int sentW = 0, sentH = 0;
    QJsonObject state = encodeScreenshotForModel(img, &sentW, &sentH);
    // kind 标记：请求构建期据此裁剪历史里的旧状态图（新状态图取代旧图，重发纯属浪费）
    state[QStringLiteral("kind")] = QStringLiteral("post_action_state");
    imagesOut->append(state);
    const qreal dpr = screenDprOr1(screen);
    const QString unchangedNote = screenChanged ? QString()
        : QStringLiteral(" WARNING: screen unchanged — this image is pixel-identical to the previous "
                         "post-action screenshot (except the cursor), so the action had NO visible effect. "
                         "Do not assume it worked: re-check the target window focus/scroll position, "
                         "re-read the element position (uia_tree), or wait if the UI is still loading.");
    // 用户接管提示：光标已离开 AI 最后的落点 → 很可能有人在同一台机器上操作
    QString takeoverNote;
    if (s_lastAiCursorPos.x() >= 0
        && (QCursor::pos() - s_lastAiCursorPos).manhattanLength() > 12)
        takeoverNote = QStringLiteral(" NOTE: the cursor is no longer where the AI left it, so the user is probably "
                                      "using the machine right now — re-read the state before acting and avoid long "
                                      "uninterrupted click/type sequences.");
    return QStringLiteral("{\"screen\":%1,\"full_screen_w\":%2,\"full_screen_h\":%3,\"image_w\":%4,\"image_h\":%5,\"dpr\":%6,"
                          "\"screen_changed\":%7,"
                          "\"note\":\"fresh full-screen screenshot of screen %1 captured AFTER the action; verify the outcome "
                          "on this image; do NOT call screenshot again unless you need a zoomed region; "
                          "coordinates are screen-relative RATIOS (px/image_w, py/image_h) and mouse tools need screen=%1%8\"}")
        .arg(idx).arg(img.width()).arg(img.height()).arg(sentW).arg(sentH).arg(dpr, 0, 'f', 2)
        .arg(screenChanged ? QStringLiteral("true") : QStringLiteral("false"))
        .arg(unchangedNote + takeoverNote);
}

QString FileToolEngine::executeScreenshot(const QJsonObject& args, QString& errorOut, QJsonArray* imagesOut)
{
    // ponytail: QScreen::grabWindow 要求主线程；子代理工作线程调用时拒绝而非崩溃。
    // 升级路径：用 QMetaObject::invokeMethod 投递到主线程执行。
    if (QThread::currentThread() != qApp->thread()) {
        errorOut = QStringLiteral("screenshot must run on the main thread");
        return {};
    }
    // P2 多显示器：screen=0 主屏（默认），1..n 副屏
    int screenIdx = intFromJsonTolerant(args.value(QStringLiteral("screen")), 0);
    QString screenErr;
    QScreen* screen = screenFromIndex(screenIdx, &screenErr);
    if (!screen) { errorOut = screenErr; return {}; }

    // 屏幕 dpr 用于光标标记与结果描述
    qreal dpr = screenDprOr1(screen);
    QRect cropRect;   // 裁剪偏移（Set-of-Mark 画标记时要减掉）

    // grabWindow(0) 整屏抓取 → 物理像素裁剪。grabWindow 的 x/y/w/h 参数在不同平台/
    // 混合 DPI 下逻辑坐标口径不一致（BUG-1 的根源），整屏抓取后用返回图像自身的
    // 像素坐标裁剪则完全与坐标口径无关，主屏/副屏/任意缩放比下行为一致。
    QPixmap pm = screen->grabWindow(0);
    if (pm.isNull()) { errorOut = QStringLiteral("Failed to capture screen"); return {}; }
    QImage img = pm.toImage();

    // region 比例的基准 = 抓到的图本身（= 该屏真实物理尺寸）。不用 geometry()×dpr：
    // 逻辑尺寸已被 Qt 取整过，再乘回 dpr 会差 1px（2560@150% → 1707×1.5 = 2561）。
    const QSize fullPhys = img.size();
    QString regionErr;
    const QRect rect = regionFromArgs(args, fullPhys, &regionErr);
    if (!regionErr.isEmpty()) { errorOut = regionErr; return {}; }

    if (!rect.isNull()) {
        const QRect clipped = rect.intersected(img.rect());
        if (clipped.isEmpty()) {
            errorOut = QStringLiteral("region lies outside the captured image (rect=%1x%2+%3+%4, image=%5x%6)")
                           .arg(rect.width()).arg(rect.height()).arg(rect.x()).arg(rect.y())
                           .arg(img.width()).arg(img.height());
            return {};
        }
        cropRect = clipped;
        img = img.copy(clipped);
    }

    // P3 光标标记：光标在本屏时画出当前位置（模型直接看到鼠标实际在哪）。
    // region 裁剪后 img 已是子图，而 cursorDevicePosOnScreen 返回的是全屏设备坐标，
    // 必须减去裁剪偏移（与 drawUiaMarks 同一口径），否则标记偏移；光标不在裁剪区
    // 内时 drawCursorMarker 的边界检查会自行跳过（此时偏移误差会让它错判在界内）。
    if (args.value(QStringLiteral("cursor_overlay")).toBool(true)) {
        const QPointF curPos = cursorDevicePosOnScreen(screen, dpr);
        if (!curPos.isNull()) drawCursorMarker(img, curPos - QPointF(cropRect.topLeft()));
    }

    // Set-of-Mark：按最近一次 uia_tree 的元素框画编号，模型可按编号选目标
    int markCount = 0;
    if (args.value(QStringLiteral("annotate")).toBool(false))
        markCount = drawUiaMarks(img, screen, cropRect);

    int sentW = 0, sentH = 0;
    if (imagesOut) imagesOut->append(encodeScreenshotForModel(img, &sentW, &sentH));

    // 读取 region 比例（用于 desc 提示 LLM）。必须走 ratioFromJson：实际裁剪就是用
    // 它解析的（兼容字符串 "0.25"），用 QJsonValue::toDouble 会在 LLM 传字符串时
    // 回执里显示 0.0000 —— 与实际裁剪范围对不上，误导模型换算坐标。
    const QJsonObject rObj = args.value(QStringLiteral("region")).toObject();
    double rRx = ratioFromJson(rObj.value(QStringLiteral("x")), 0.0);
    double rRy = ratioFromJson(rObj.value(QStringLiteral("y")), 0.0);
    double rRw = ratioFromJson(rObj.value(QStringLiteral("width")), 1.0);
    double rRh = ratioFromJson(rObj.value(QStringLiteral("height")), 1.0);

    QString desc;
    if (rect.isNull()) {
        desc = QStringLiteral("screen=%1 full_screen physical=%2x%3 image=%4x%5 dpr=%6")
               .arg(screenIdx).arg(img.width()).arg(img.height()).arg(sentW).arg(sentH).arg(dpr, 0, 'f', 2);
        // 告诉 LLM：坐标用屏幕比例 0.0~1.0，且 mouse 工具要传同一个 screen
        desc += QStringLiteral(" COORDINATES: use RATIOS (0.0~1.0) RELATIVE TO THIS SCREEN with "
                               "mouse_click/mouse_set_position and pass screen=%1 as well. "
                               "x=px/image_width, y=px/image_height. "
                               "The tool multiplies ratio by this screen's physical size to get pixels.")
                   .arg(screenIdx);
    } else {
        desc = QStringLiteral("screen=%1 region ratio=\"x=%2 y=%3 w=%4 h=%5\" pixels=\"x=%6 y=%7 w=%8 h=%9\" full_screen=%10x%11 image=%12x%13 dpr=%14")
               .arg(screenIdx)
               .arg(rRx, 0, 'f', 4).arg(rRy, 0, 'f', 4).arg(rRw, 0, 'f', 4).arg(rRh, 0, 'f', 4)
               .arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height())
               .arg(fullPhys.width()).arg(fullPhys.height()).arg(sentW).arg(sentH).arg(dpr, 0, 'f', 2);
        // region 截图：LLM 在 region 图上看到 (px,py)，需换算回全屏比例
        // full_x_ratio = region_x + (px/image_width) * region_w
        // full_y_ratio = region_y + (py/image_height) * region_h
        desc += QStringLiteral(" COORDINATES: use RATIOS (0.0~1.0) RELATIVE TO THIS SCREEN with "
                               "mouse_click/mouse_set_position and pass screen=%1 as well. "
                               "This image is a sub-region of the screen. "
                               "For a pixel at (px,py) in this image, the full-screen ratio is: "
                               "x=%2+(px/%4)*%6, y=%3+(py/%5)*%7 "
                               "(region_offset_ratio + pixel/image_size * region_size_ratio).")
                .arg(screenIdx)
                .arg(rRx, 0, 'f', 4).arg(rRy, 0, 'f', 4)
                .arg(sentW).arg(sentH)
                 .arg(rRw, 0, 'f', 4).arg(rRh, 0, 'f', 4);
    }
    // Set-of-Mark 说明：标注出来后优先用 uia_action(idx)，比点像素稳
    if (markCount > 0)
        desc += QStringLiteral(" SET-OF-MARK: %1 control boxes from the latest uia_tree are outlined in red with "
                               "their element idx at the top-left. Act on them with uia_action(idx, action) — it is "
                               "more reliable than clicking; the box center is also a valid mouse_click target.")
                   .arg(markCount);
    else if (args.value(QStringLiteral("annotate")).toBool(false))
        desc += QStringLiteral(" SET-OF-MARK: no boxes drawn — no uia_tree scan is cached for this screen yet "
                               "(call uia_tree first, then re-shoot with annotate=true).");
    // 关键警告：防止 LLM 混用逻辑/物理坐标算比例（这是之前点击偏移的根本原因）
    int logicalW = qRound(fullPhys.width() / dpr);
    int logicalH = qRound(fullPhys.height() / dpr);
    desc += QStringLiteral(
        " CRITICAL RATIO RULE: x,y must be NORMALIZED RATIOS [0.0,1.0]; numerator and denominator MUST be the same coordinate space. "
        "BEST: x=px/image_width, y=py/image_height (pixel read from THIS image, image_size listed above). "
        "WRONG (mixing spaces): logical_x/physical_width, e.g. 750/%1=0.293 → clicks wrong spot (750 is logical, %1 is physical). "
        "CORRECT: logical_x/%2 or (logical_x*%3)/%1, e.g. 750/%2=0.439. "
        "Reference: physical_screen=%1x%4, logical_screen=%2x%5, dpr=%3. "
        "If using external API coords, divide by the MATCHING screen size (logical÷logical, physical÷physical)."
    ).arg(fullPhys.width()).arg(logicalW).arg(dpr, 0, 'f', 2).arg(fullPhys.height()).arg(logicalH);
    return QStringLiteral("<image type=\"screenshot\" %1>[image content omitted]</image>").arg(desc);
}

QString FileToolEngine::executeReadMedia(const QJsonObject& args, QString& errorOut, QJsonArray* imagesOut)
{
    const ProjectRoot root = projectRoot();
    QString rawPath = args.value(QStringLiteral("path")).toString().trimmed();
    if (rawPath.isEmpty()) rawPath = args.value(QStringLiteral("filePath")).toString().trimmed();
    if (rawPath.isEmpty()) { errorOut = QStringLiteral("path is required"); return {}; }

    const QString filepath = resolvePathIn(root, rawPath);

    // QImage 只能按本地路径构造，远端必须先取字节再 loadFromData。
    // 这里不问 isAvailable()：连接掉了后端会自己重连一次，预检只会把可自愈的情况
    // 报成"连接不可用"。真实原因由 read() 的 errorOut 给出。
    QImage img;
    if (root.remote) {
        QByteArray bytes;
        bool truncated = false;
        QString fsErr;
        if (!root.remote->read(filepath, kRemoteMediaCapBytes, &bytes, &truncated, &fsErr)) {
            errorOut = QStringLiteral("File not found: %1").arg(filepath)
                     + (fsErr.isEmpty() ? QString() : QStringLiteral(" (%1)").arg(fsErr));
            return {};
        }
        if (truncated) {
            errorOut = QStringLiteral("图片过大（超过 %1 MB），已拒绝读取: %2")
                           .arg(kRemoteMediaCapBytes / (1024 * 1024)).arg(filepath);
            return {};
        }
        img = QImage::fromData(bytes);
    } else {
        if (!QFileInfo::exists(filepath)) { errorOut = QStringLiteral("File not found: %1").arg(filepath); return {}; }
        img = QImage(filepath);
    }
    if (img.isNull()) {
        // ponytail: 仅支持 QImageReader 可解码的图片格式；音频/视频暂不支持，多模态 LLM 图片输入最常见。
        errorOut = QStringLiteral("Failed to load image (unsupported format or corrupt): %1").arg(filepath);
        return {};
    }

    // region 比例 → 像素 rect（基准 = 图像原始尺寸）
    QString regionErr;
    const QRect rect = regionFromArgs(args, img.size(), &regionErr);
    if (!regionErr.isEmpty()) { errorOut = regionErr; return {}; }
    if (!rect.isNull()) {
        img = img.copy(rect);
        if (img.isNull()) {
            errorOut = QStringLiteral("Failed to crop image to region x=%1 y=%2 w=%3 h=%4")
                .arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
            return {};
        }
    }

    if (imagesOut) imagesOut->append(encodeImageForModel(img));  // read_media 不涉及点击，无需返回尺寸

    // region 比例（用于 desc）：同 executeScreenshot，必须用 ratioFromJson，
    // 否则 LLM 传字符串比例时回执显示 0.0000（与实际裁剪不符）
    const QJsonObject rObj = args.value(QStringLiteral("region")).toObject();
    double rRx = ratioFromJson(rObj.value(QStringLiteral("x")), 0.0);
    double rRy = ratioFromJson(rObj.value(QStringLiteral("y")), 0.0);
    double rRw = ratioFromJson(rObj.value(QStringLiteral("width")), 1.0);
    double rRh = ratioFromJson(rObj.value(QStringLiteral("height")), 1.0);

    // 远端路径必须保持 POSIX 风格：toNativeSeparators 在 Windows 上会把
    // /home/dev/app.png 变成 \home\dev\app.png，回给模型就是一个错误路径。
    const QString outPath = root.remote ? filepath : QDir::toNativeSeparators(filepath);
    QString regionDesc = rect.isNull() ? QString()
        : QStringLiteral(" region_ratio=\"x=%1 y=%2 w=%3 h=%4\" region_pixels=\"x=%5 y=%6 w=%7 h=%8\"")
            .arg(rRx, 0, 'f', 4).arg(rRy, 0, 'f', 4).arg(rRw, 0, 'f', 4).arg(rRh, 0, 'f', 4)
            .arg(rect.x()).arg(rect.y()).arg(rect.width()).arg(rect.height());
    return QStringLiteral("<image path=\"%1\"%2>[image content omitted]</image>").arg(outPath, regionDesc);
}

// ======================================================================
// READ_FILE - matching opencode `read` tool (XML output, offset/limit, binary detection, fuzzy match)
// ======================================================================
QString FileToolEngine::executeReadFile(const QJsonObject& args, QString& errorOut)
{
    QString rawPath = (args.contains("filePath") ? args["filePath"] : args["path"]).toString().trimmed();
    if (rawPath.isEmpty()) { errorOut = "filePath is required"; return {}; }

    const ProjectRoot root = projectRoot();
    const QString filepath = resolvePathIn(root, rawPath);
    const RemoteFileInfo info = fsStat(root.remote, filepath);
    if (!info.exists) {
        if (info.error.isEmpty()) {
            auto suggestions = fuzzyMatchPathIn(root, filepath);
            if (!suggestions.isEmpty())
                errorOut = QStringLiteral("File not found: %1\n\nDid you mean one of these?\n%2").arg(filepath, suggestions.join("\n"));
            else
                errorOut = QStringLiteral("File not found: %1").arg(filepath);
        } else {
            // 远端把"不存在"和"连不上/没权限"分得开，别统一报成 not found 骗模型去猜文件名
            errorOut = info.error;
        }
        return {};
    }

    // 目录模式
    if (info.isDir) {
        int offset = args.contains("offset") ? qMax(1, args["offset"].toInt()) : 1;
        int limit = args.contains("limit") ? qMax(1, args["limit"].toInt()) : DEFAULT_READ_LIMIT;
        QString listErr;
        auto entries = fsListDir(root.remote, filepath, &listErr);
        if (!listErr.isEmpty()) { errorOut = listErr; return {}; }
        QStringList items;
        for (const auto& e : entries)
            items.append(e.isDir ? e.name + QLatin1Char('/') : e.name);
        int start = offset - 1;
        int end = qMin(start + limit, items.size());
        QStringList sliced = items.mid(start, limit);
        bool truncated = end < items.size();

        QString out = QStringLiteral("<path>%1</path>\n<type>directory</type>\n<entries>\n").arg(filepath);
        out += sliced.join("\n");
        if (truncated)
            out += QStringLiteral("\n(Showing %1 of %2 entries. Use 'offset' parameter to read beyond entry %3)")
                .arg(sliced.size()).arg(items.size()).arg(offset + sliced.size());
        else
            out += QStringLiteral("\n(%1 entries)").arg(items.size());
        out += "\n</entries>";

        QStringList fullPaths;
        const QString dirPath = filepath.endsWith(QLatin1Char('/')) ? filepath : filepath + QLatin1Char('/');
        for (const auto& e : entries)
            fullPaths.append(dirPath + (e.isDir ? e.name + QLatin1Char('/') : e.name));
        int fstart = offset - 1;
        QStringList fsliced = fullPaths.mid(fstart, limit);
        out += QStringLiteral("\n<full_paths>\n") + fsliced.join("\n") + QStringLiteral("\n</full_paths>");
        return out;
    }

    // 文件模式
    int offset = args.contains("offset") ? qMax(1, args["offset"].toInt()) : 1;
    int limit = args.contains("limit") ? qMax(1, args["limit"].toInt()) : DEFAULT_READ_LIMIT;

    // 二进制检测（内部只采样前 4096 字节）
    if (isBinaryFileIn(root, filepath)) {
        errorOut = QStringLiteral("Cannot read binary file: %1").arg(filepath);
        return {};
    }

    QStringList raw;
    int byteCount = 0;
    int totalLines = 0;
    bool cut = false, more = false;

    // 取一行喂给分页逻辑；返回 false 表示输出预算已满，本地分支据此提前停止读文件。
    auto consume = [&](const QString& fullLine) -> bool {
        totalLines++;
        if (totalLines <= offset - 1) return true;
        if (raw.size() >= limit) { more = true; return true; }

        QString line = fullLine;
        if (line.length() > MAX_LINE_LENGTH)
            line = line.left(MAX_LINE_LENGTH) + QStringLiteral("... (line truncated to %1 chars)").arg(MAX_LINE_LENGTH);

        int lineBytes = line.toUtf8().size() + (raw.isEmpty() ? 0 : 1);
        if (byteCount + lineBytes > MAX_BYTES) { cut = true; more = true; return false; }

        raw.append(line);
        byteCount += lineBytes;
        return true;
    };
    // 远端文件已经 whole-read 到内存了，超预算后继续数行只为把总行数报准。
    QString remoteNote;

    if (root.remote) {
        // 一次 SFTP 读回上限内的字节再切行。远端没有"便宜的部分读"：分页偏移
        // 也要先把前面的字节拉过来，所以与其每页一次 round-trip，不如一次取够。
        QByteArray bytes;
        bool overCap = false;
        QString readErr;
        if (!root.remote->read(filepath, kRemoteReadCapBytes, &bytes, &overCap, &readErr)) {
            errorOut = readErr.isEmpty() ? QStringLiteral("Cannot read file: %1").arg(filepath) : readErr;
            return {};
        }
        TextEnc::Detected enc;
        QString encErr;
        if (!TextEnc::detect(encodingSample(bytes), &enc, &encErr)) {
            errorOut = QStringLiteral("%1: %2").arg(encErr, filepath);
            return {};
        }
        QString text = TextEnc::decode(bytes, enc);
        if (overCap) {
            // 截断点可能落在半行上，丢掉最后一段不完整内容
            const int nl = text.lastIndexOf(QLatin1Char('\n'));
            text = nl >= 0 ? text.left(nl) : QString();
            remoteNote = QStringLiteral("\n(Remote file larger than %1 bytes; only the beginning was read.)\n")
                             .arg(kRemoteReadCapBytes);
        }
        text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));   // 对齐本地 Text 模式
        QStringList lines = text.isEmpty() ? QStringList() : text.split(QLatin1Char('\n'));
        if (lines.size() > 1 && lines.last().isEmpty())
            lines.removeLast();   // 末尾换行不额外产生空行（QTextStream::readLine 同语义）
        for (const QString& line : lines)
            consume(line);
    } else {
        // 流式读取（匹配 opencode lines()）。编码由 TextEnc::detect 决定：
        // UTF-8 / UTF-16LE / GB2312 / GBK / GB18030 都在这里统一处理，
        // 模型只看到 Unicode 文本。ReadOnly 不带 Text 模式：换行归一由
        // LineDecoder 自己做，避免 Windows 上 CRLF 被隐式吞掉后与远端分支不一致。
        QFile f(filepath);
        if (!f.open(QIODevice::ReadOnly)) {
            errorOut = QStringLiteral("Cannot read file: %1").arg(filepath);
            return {};
        }
        TextEnc::Detected enc;
        QString encErr;
        if (!TextEnc::detect(peekEncodingSample(f), &enc, &encErr)) {
            errorOut = QStringLiteral("%1: %2").arg(encErr, filepath);
            return {};
        }
        TextEnc::LineDecoder decoder(enc);
        bool stopped = false;
        while (!f.atEnd() && !stopped) {
            const QByteArray chunk = f.read(64 * 1024);
            if (chunk.isEmpty())
                break;
            const QStringList lines = decoder.feed(chunk);
            for (const QString& line : lines) {
                if (!consume(line)) {
                    stopped = true;
                    break;
                }
            }
        }
        if (!stopped) {
            const QStringList tail = decoder.finish();
            for (const QString& line : tail) {
                if (!consume(line))
                    break;
            }
        }
        f.close();
    }

    if (totalLines < offset && !(totalLines == 0 && offset == 1)) {
        errorOut = QStringLiteral("Offset %1 is out of range for this file (%2 lines)").arg(offset).arg(totalLines);
        return {};
    }

    // opencode XML 输出格式 + 代码块防止 HTML 被前端解析
    // 根据文件扩展名选择代码块语言标记，帮助模型理解文件类型
    static const QVector<QPair<QString,QString>> extLangMap = {
        {".cs","csharp"},{".cpp","cpp"},{".c","c"},{".h","cpp"},{".hpp","cpp"},
        {".py","python"},{".js","javascript"},{".ts","typescript"},{".tsx","tsx"},{".jsx","jsx"},
        {".java","java"},{".json","json"},{".xml","xml"},{".html","html"},{".css","css"},
        {".sql","sql"},{".sh","bash"},{".bat","bat"},{".ps1","powershell"},
        {".go","go"},{".rs","rust"},{".rb","ruby"},{".php","php"},{".swift","swift"},
        {".kt","kotlin"},{".scala","scala"},{".r","r"},{".lua","lua"},
        {".md","markdown"},{".yaml","yaml"},{".yml","yaml"},{".toml","toml"},
        {".ini","ini"},{".cfg","ini"},{".csv","csv"},{".qml","qml"},
        {".csproj","xml"},{".sln","text"},{".dockerfile","dockerfile"},
    };
    QString langTag;
    QString lowerPath = filepath.toLower();
    for(const auto& p : extLangMap){
        if(lowerPath.endsWith(p.first)){
            langTag = p.second;
            break;
        }
    }
    if(langTag.isEmpty()) langTag = QStringLiteral("text");
    QString out = QStringLiteral("<path>%1</path>\n<type>file</type>\n<content>\n\n```%2\n").arg(filepath, langTag);
    for (int i = 0; i < raw.size(); i++)
        out += QStringLiteral("%1: %2\n").arg(i + offset).arg(raw[i]);

    out += "```\n";
    int last = offset + raw.size() - 1;
    int nextLine = last + 1;
    if (cut)
        out += QStringLiteral("\n(Output limited to 50KB. Showing lines %1-%2. Use offset=%3 to continue.)\n").arg(offset).arg(last).arg(nextLine);
    else if (more)
        out += QStringLiteral("\n(Showing lines %1-%2 of %3. Use offset=%4 to continue.)\n").arg(offset).arg(last).arg(totalLines).arg(nextLine);
    else if (offset > 1)
        // 读到文件尾也要给出实际区间：工具摘要的 L起-止 徽标由 "lines X-Y" 正则提取
        // （AIChatHelper / SubagentSession），缺了区间时分段读同一文件会以为读重了
        out += QStringLiteral("\n(End of file - lines %1-%2 of %3)\n").arg(offset).arg(last).arg(totalLines);
    else
        out += QStringLiteral("\n(End of file - %1 lines)\n").arg(totalLines);
    out += remoteNote;
    out += "</content>";

    return out;
}

namespace {

/// 一次 diff 的结构化结果：文本负责展示，增删行数由 change 段直接求和。
struct DiffResult {
    QString text;
    int added = 0;
    int removed = 0;
};

/// 一段连续变更（unified diff 的一个 change）：旧文件从 oldStart 起删 oldCount 行、
/// 新文件从 newStart 起加 newCount 行。下标 0 起。
struct DiffChange {
    int oldStart = 0;
    int oldCount = 0;
    int newStart = 0;
    int newCount = 0;
};

/// Myers O(ND) 的编辑距离上限：只有真实编辑距离 D 超过它（真正的大改）才退化成整块替换。
/// trace 快照约 D²/2 个 int，4096 时峰值 ~64MB，仅在改动极大的文件上才会触及。
constexpr int kMaxMyersD = 4096;

}   // namespace

static DiffResult generateDiff(const QString& oldText, const QString& newText, const QString& filepath);

// 行尾工具（定义在文件下方）：write 路径要先用到，这里先声明。
static QString normalizeLineEndings(const QString& text);
static QString detectLineEnding(const QString& text);
static QString convertToLineEnding(const QString& text, const QString& ending);

// ======================================================================
// WRITE_FILE — matching opencode `write` tool (BOM, diff, mkpath)
// ======================================================================
QString FileToolEngine::executeWriteFile(const QJsonObject& args, QString& errorOut)
{
    auto path = (args.contains("filePath") ? args["filePath"] : args["path"]).toString().trimmed();
    if (path.isEmpty()) { errorOut = "filePath is required"; return {}; }
    const ProjectRoot root = projectRoot();
    auto filepath = resolvePathIn(root, path);
    auto content = args["content"].toString();
    if (content.isEmpty()) { errorOut = "content is required"; return {}; }

    auto fileLock = acquireFileMutex(fileMutexKey(root, filepath));
    QMutexLocker locker(fileLock.data());

    const QString parentDir = QFileInfo(filepath).absolutePath();   // 纯字符串运算
    const bool existed = fsStat(root.remote, filepath).exists;

    // 原文件编码（覆盖已有文件时保真：GBK 还是 GBK，BOM 照旧）。
    // 新文件默认 UTF-8 无 BOM，与 ZCode writeTextFile 的 encoding ?? "utf8" 一致。
    TextEnc::Detected dstEnc;
    QString contentOld;
    if (existed) {
        QByteArray raw;
        QString readErr;
        if (!fsReadAll(root.remote, filepath, &raw, &readErr)) {
            // 读不到原文件就无法保证编码不被改掉；宁可失败，也不盲写。
            errorOut = readErr.isEmpty() ? QStringLiteral("Cannot read file: %1").arg(filepath) : readErr;
            return {};
        }
        QString detectErr;
        if (!TextEnc::detect(encodingSample(raw), &dstEnc, &detectErr)) {
            errorOut = QStringLiteral("%1: %2").arg(detectErr, filepath);
            return {};
        }
        contentOld = TextEnc::decode(raw, dstEnc);
    }

    // 内容 BOM 检测（模型有时把 BOM 也写进 content）
    auto contentBytes = content.toUtf8();
    bool contentBom = contentBytes.size() >= 3 && (unsigned char)contentBytes[0] == 0xEF
                      && (unsigned char)contentBytes[1] == 0xBB && (unsigned char)contentBytes[2] == 0xBF;
    QString contentNew = contentBom ? QString::fromUtf8(contentBytes.mid(3)) : content;
    // 行尾沿用原文件（同 Edit 路径，也与 ZCode 的 writeTextFile(lineEndings) 一致）：
    // 模型给的内容通常是 LF，直接落盘会把 CRLF 文件整体改成 LF —— 文件风格被改掉，
    // 而且 contentOld/contentNew 逐行不同，diff 会退化成"整文件重写"。
    if (existed)
        contentNew = convertToLineEnding(normalizeLineEndings(contentNew), detectLineEnding(contentOld));

    TextEnc::Detected outEnc = dstEnc;
    outEnc.hasBom = dstEnc.hasBom || contentBom;
    QString encErr;
    const QByteArray outBytes = TextEnc::encode(contentNew, outEnc, &encErr);
    if (outBytes.isNull()) {
        errorOut = QStringLiteral("%1: %2").arg(encErr, filepath);
        return {};
    }

    QString ioErr;
    if (!fsMkPath(root.remote, parentDir, &ioErr) ||
        !fsWriteAll(root.remote, filepath, outBytes, &ioErr)) {
        errorOut = ioErr.isEmpty() ? QStringLiteral("Cannot write file: %1").arg(filepath) : ioErr;
        return {};
    }

    // Diff 输出：结构化结果直接给统计，文本只用于展示
    DiffResult dr;
    if (existed && contentOld != contentNew)
        dr = generateDiff(contentOld, contentNew, QFileInfo(filepath).fileName());
    maybeNotifyMemoryFile(filepath);
    if (!dr.text.isEmpty())
        return QStringLiteral("Wrote file successfully. <span class=\"aui-diff-add\">+%1</span> <span class=\"aui-diff-del\">-%2</span>\n```diff\n%3\n```").arg(dr.added).arg(dr.removed).arg(dr.text);
    return QStringLiteral("Wrote file successfully.");
}

void FileToolEngine::maybeNotifyMemoryFile(const QString& filePath)
{
    if (filePath.isEmpty()) return;
    const QString norm = QDir::cleanPath(filePath);
    const QString appData = QDir::cleanPath(
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    if (!appData.isEmpty() && norm.toLower().startsWith(appData.toLower())) {
        const QString lower = norm.toLower();
        // 记忆文件按文件名识别；MEMORY.md（per-bot）与 memory.md（global）小写后同名，
        // 用 /bots/ 路径段区分，必须先判 bot 再判 global，否则 bot 记忆会被误报成 global。
        if (QFileInfo(norm).fileName().toLower() == QStringLiteral("memory.md")) {
            // per-bot：<AppData>[/users/<user>]/bots/<botId>/MEMORY.md
            if (lower.contains(QStringLiteral("/bots/")))
                Q_EMIT memoryFileChanged(QStringLiteral("bot"));
            else
                Q_EMIT memoryFileChanged(QStringLiteral("global"));
            return;
        }
    }
    QString projDir;
    QSharedPointer<IRemoteFileSystem> remote;
    { QMutexLocker lk(&_projectDirMutex); projDir = _projectDir; remote = _remoteFs; }
    // 远程工程的 .memory.md 在对端机器上，接收方会拿 _projectDir 按本地路径去读，
    // 读到的是一个不存在的本地文件——项目记忆仍留在本机，不认远端同名文件。
    if (!projDir.isEmpty() && !remote
        && QDir::cleanPath(norm).toLower() == QDir::cleanPath(projDir + QStringLiteral("/.memory.md")).toLower()) {
        Q_EMIT memoryFileChanged(QStringLiteral("project"));
    }
}

// ======================================================================
// Unified diff generation（展示格式沿用 opencode 的 createTwoFilesPatch + trimDiff）
//
// 口径与 git 一致：先裁掉两边公共的头尾（git 的 xdl_trim_ends），再在剩余区间上用
// Myers O(ND)（git 同款算法）求最短编辑脚本，最后按 change 段渲染 hunk。增删行数由
// change 段直接求和，不再回头解析文本。
//
// 注意：此前的 O(n·m) LCS 动态规划有个 4M 格的规模上限，超限就退化成"整块替换"——
// 于是一份 8.4 万行、只改了 4 行的 .ts 会被报成 +48907/-48907。Myers 的代价只跟真实
// 编辑距离 D 相关，与区间长度无关，这类稀疏改动是毫秒级，不会再触发退化。
// ======================================================================

/// 区间内求最短编辑脚本（Myers O(ND)），整理成连续的 change 段。
/// 代价只跟真实编辑距离 D 相关，与区间长度无关：5 万行里改 4 行（D=8）是毫秒级，
/// 不会像旧实现那样因 n·m 超限退化成整块替换。仅当 D > kMaxMyersD 时才整块替换。
static QVector<DiffChange> diffChangesInRange(const QStringList& oldLines, int oldBegin, int oldEnd,
                                              const QStringList& newLines, int newBegin, int newEnd)
{
    const int n = oldEnd - oldBegin;
    const int m = newEnd - newBegin;
    QVector<DiffChange> changes;
    if (n == 0 && m == 0) return changes;   // 区间为空：两边一致，没有变更
    // 纯新增/纯删除：整块替换，此时结果本身就是精确的
    if (n == 0 || m == 0) {
        changes.append(DiffChange{oldBegin, n, newBegin, m});
        return changes;
    }

    // V[k] = 编辑距离 d 时对角线 k = x - y 上能到达的最远 x（下标加 offset 偏移）
    const int dMax = qMin(n + m, kMaxMyersD);
    const int offset = dMax;
    QVector<int> v(2 * dMax + 1, -1);       // -1 = 该对角线尚未到达
    v[offset + 1] = 0;
    QVector<QVector<int>> trace;            // trace[d] 只存 k ∈ [-d, d]，索引 k + d（回溯用）
    trace.reserve(dMax + 1);

    int foundD = -1;
    for (int d = 0; d <= dMax; d++) {
        {
            QVector<int> slice(2 * d + 1);
            for (int k = -d; k <= d; k++) slice[k + d] = v[offset + k];
            trace.append(std::move(slice));
        }
        for (int k = -d; k <= d; k += 2) {
            int x;
            if (k == -d || (k != d && v[offset + k - 1] < v[offset + k + 1]))
                x = v[offset + k + 1];      // 从上方来：插入
            else
                x = v[offset + k - 1] + 1;  // 从左方来：删除
            int y = x - k;
            while (x < n && y < m
                   && oldLines[oldBegin + x] == newLines[newBegin + y]) { x++; y++; }
            v[offset + k] = x;
            if (x >= n && y >= m) { foundD = d; break; }
        }
        if (foundD >= 0) break;
    }
    if (foundD < 0) {                       // 超出 D 预算：整块替换
        changes.append(DiffChange{oldBegin, n, newBegin, m});
        return changes;
    }

    // 回溯：从 (n,m) 沿 trace 反推编辑路径，得到逆序的操作串（0=匹配 1=删 2=增）
    QVector<int> ops;
    ops.reserve(n + m);
    int x = n, y = m;
    for (int d = foundD; d >= 1; d--) {
        const QVector<int>& vp = trace[d];
        const int k = x - y;
        int prevK;
        if (k == -d || (k != d && vp[(k - 1) + d] < vp[(k + 1) + d])) prevK = k + 1;
        else prevK = k - 1;
        const int prevX = vp[prevK + d];
        const int prevY = prevX - prevK;
        while (x > prevX && y > prevY) { x--; y--; ops.append(0); }   // 对角匹配段
        if (x == prevX) { y--; ops.append(2); }                       // 插入
        else            { x--; ops.append(1); }                       // 删除
    }
    while (x > 0 && y > 0) { x--; y--; ops.append(0); }               // 开头匹配段
    std::reverse(ops.begin(), ops.end());

    // 正向扫一遍，把连续的非匹配操作聚成一个 change 段
    int o = 0, w = 0;
    for (int i = 0; i < ops.size(); ) {
        if (ops[i] == 0) { o++; w++; i++; continue; }
        DiffChange c;
        c.oldStart = oldBegin + o;
        c.newStart = newBegin + w;
        for (; i < ops.size() && ops[i] != 0; i++) {
            if (ops[i] == 1) { c.oldCount++; o++; }
            else             { c.newCount++; w++; }
        }
        changes.append(c);
    }
    return changes;
}

static DiffResult generateDiff(const QString& oldText, const QString& newText, const QString& filepath) {
    DiffResult out;
    // 行尾先统一到 LF：CRLF/LF 混用不该制造"整文件重写"的假 diff（ZCode 同样先归一化）
    const QStringList oldLines = normalizeLineEndings(oldText).split('\n');
    const QStringList newLines = normalizeLineEndings(newText).split('\n');
    const int n = oldLines.size();
    const int m = newLines.size();

    // ① 裁公共头尾（git 的 xdl_trim_ends）
    int begin = 0;
    while (begin < n && begin < m && oldLines[begin] == newLines[begin]) begin++;
    int tail = 0;
    while (tail < n - begin && tail < m - begin
           && oldLines[n - 1 - tail] == newLines[m - 1 - tail]) tail++;

    // ② 区间内求最短编辑脚本：未变行不再进入 +/−
    const QVector<DiffChange> changes =
        diffChangesInRange(oldLines, begin, n - tail, newLines, begin, m - tail);
    if (changes.isEmpty()) return out;      // 两边一致：没有 diff，也没有行数

    for (const DiffChange& c : changes) {
        out.removed += c.oldCount;
        out.added += c.newCount;
    }

    QStringList diff;
    diff << QStringLiteral("--- a/%1").arg(filepath);
    diff << QStringLiteral("+++ b/%1").arg(filepath);

    // ③ 渲染 hunk：相邻 change 之间未变行不超过 2*ctx 就并进同一 hunk
    //   （同 git 默认的 interhunkctxlen = 0）
    const int ctxLines = 3;
    for (int idx = 0; idx < changes.size(); ) {
        int last = idx;
        while (last + 1 < changes.size()) {
            const DiffChange& cur = changes[last];
            const DiffChange& nxt = changes[last + 1];
            if (nxt.oldStart - (cur.oldStart + cur.oldCount) > ctxLines * 2) break;
            last++;
        }
        const DiffChange& headChange = changes[idx];
        const DiffChange& tailChange = changes[last];
        const int oldStart = qMax(0, headChange.oldStart - ctxLines);
        const int oldStop = qMin(n, tailChange.oldStart + tailChange.oldCount + ctxLines);
        const int newStart = qMax(0, headChange.newStart - ctxLines);
        const int newStop = qMin(m, tailChange.newStart + tailChange.newCount + ctxLines);
        diff << QStringLiteral("@@ -%1,%2 +%3,%4 @@").arg(oldStart + 1).arg(oldStop - oldStart)
                                                       .arg(newStart + 1).arg(newStop - newStart);

        int o = oldStart, w = newStart;
        for (int k = idx; k <= last; k++) {
            const DiffChange& c = changes[k];
            for (; o < c.oldStart; o++, w++) diff << QStringLiteral(" %1").arg(oldLines[o]);
            for (int x = 0; x < c.oldCount; x++, o++) diff << QStringLiteral("-%1").arg(oldLines[o]);
            for (int y = 0; y < c.newCount; y++, w++) diff << QStringLiteral("+%1").arg(newLines[w]);
        }
        for (; o < oldStop; o++, w++) diff << QStringLiteral(" %1").arg(oldLines[o]);
        idx = last + 1;
    }

    // 去除公共缩进 (trimDiff)
    int minIndent = INT_MAX;
    for (const auto& line : diff) {
        if (line.isEmpty() || (line[0] != '+' && line[0] != '-' && line[0] != ' ')) continue;
        QString content = line.mid(1);
        if (content.trimmed().isEmpty()) continue;
        int sp = 0; while (sp < content.size() && content[sp] == ' ') sp++;
        if (sp < minIndent) minIndent = sp;
    }
    if (minIndent > 0 && minIndent < INT_MAX) {
        for (auto& line : diff) {
            if (line.isEmpty() || (line[0] != '+' && line[0] != '-' && line[0] != ' ')) continue;
            line = line[0] + line.mid(1 + minIndent);
        }
    }

    out.text = diff.join('\n');
    return out;
}

void FileToolEngine::diffLineCounts(const QString& oldText, const QString& newText,
                                    const QString& fileHint, int* added, int* removed)
{
    // 与工具结果同源：同一个 generateDiff，计数直接取结构化结果
    const DiffResult result = generateDiff(oldText, newText, fileHint);
    if (added) *added = result.added;
    if (removed) *removed = result.removed;
}

// ======================================================================
// EDIT_FILE — matching opencode `edit` tool (9 replacers)
// ======================================================================
// Levenshtein distance
static int levenshtein(const QString& a, const QString& b) {
    if (a.isEmpty() || b.isEmpty()) return qMax(a.size(), b.size());
    QVector<QVector<int>> m(a.size() + 1, QVector<int>(b.size() + 1, 0));
    for (int i = 0; i <= a.size(); i++) m[i][0] = i;
    for (int j = 0; j <= b.size(); j++) m[0][j] = j;
    for (int i = 1; i <= a.size(); i++)
        for (int j = 1; j <= b.size(); j++) {
            int cost = (a[i-1] == b[j-1]) ? 0 : 1;
            m[i][j] = qMin(qMin(m[i-1][j] + 1, m[i][j-1] + 1), m[i-1][j-1] + cost);
        }
    return m[a.size()][b.size()];
}
// Line ending helpers (matching opencode)
static QString normalizeLineEndings(const QString& text) {
    QString t = text; t.replace("\r\n", "\n"); return t;
}
static QString detectLineEnding(const QString& text) {
    return text.contains("\r\n") ? "\r\n" : "\n";
}
static QString convertToLineEnding(const QString& text, const QString& ending) {
    if (ending == "\n") return text;
    QString t = text; t.replace("\n", "\r\n"); return t;
}
// Get substring spanning line range from content lines
static QString blockFromLines(const QStringList& lines, int start, int end) {
    QStringList out;
    for (int i = start; i <= end; i++) out.append(lines[i]);
    return out.join('\n');
}
// Replacers yield potential match strings via callback; return true if found
using ReplacerFn = std::function<void(const QString& content, const QString& find, std::function<bool(const QString&)>)>;

static void simpleReplacer(const QString& /*content*/, const QString& find, std::function<bool(const QString&)> yieldFn) {
    yieldFn(find);
}
static void lineTrimmedReplacer(const QString& content, const QString& find, std::function<bool(const QString&)> yieldFn) {
    auto contentLines = content.split('\n');
    auto findLines = find.split('\n');
    if (findLines.last().isEmpty()) findLines.removeLast();
    for (int i = 0; i <= contentLines.size() - findLines.size(); i++) {
        bool match = true;
        for (int j = 0; j < findLines.size(); j++)
            if (contentLines[i+j].trimmed() != findLines[j].trimmed()) { match = false; break; }
        if (match) {
            if (yieldFn(blockFromLines(contentLines, i, i + findLines.size() - 1))) return;
        }
    }
}
static void blockAnchorReplacer(const QString& content, const QString& find, std::function<bool(const QString&)> yieldFn) {
    auto contentLines = content.split('\n');
    auto findLines = find.split('\n');
    if (findLines.size() < 3) return;
    if (findLines.last().isEmpty()) findLines.removeLast();
    QString firstLine = findLines[0].trimmed();
    QString lastLine = findLines.last().trimmed();
    struct Candidate { int startLine, endLine; };
    QVector<Candidate> candidates;
    for (int i = 0; i < contentLines.size(); i++) {
        if (contentLines[i].trimmed() != firstLine) continue;
        for (int j = i + 2; j < contentLines.size(); j++)
            if (contentLines[j].trimmed() == lastLine) { candidates.append({i, j}); break; }
    }
    if (candidates.isEmpty()) return;
    int singleThresh = 0, multiThresh = 30; // 0% and 30% similarity thresholds * 100
    if (candidates.size() == 1) {
        auto c = candidates[0];
        int blockSize = c.endLine - c.startLine + 1;
        // 限制匹配块不能超过 oldString 行数的 3 倍，防止匹配到超大块
        if (blockSize > findLines.size() * 3) return;
        int checkLines = qMin(findLines.size() - 2, blockSize - 2);
        int similarity = 0;
        if (checkLines > 0) {
            for (int j = 1; j < findLines.size() - 1 && j < blockSize - 1; j++) {
                int maxLen = qMax(contentLines[c.startLine+j].trimmed().size(), findLines[j].trimmed().size());
                if (maxLen == 0) continue;
                int dist = levenshtein(contentLines[c.startLine+j].trimmed(), findLines[j].trimmed());
                similarity += 100 * (maxLen - dist) / maxLen;
            }
            similarity /= checkLines;
        } else similarity = 100;
        if (similarity >= singleThresh)
            yieldFn(blockFromLines(contentLines, c.startLine, c.endLine));
        return;
    }
    // Multiple candidates
    int bestSim = -1; int bestIdx = -1;
    for (int ci = 0; ci < candidates.size(); ci++) {
        auto c = candidates[ci];
        int blockSize = c.endLine - c.startLine + 1;
        if (blockSize > findLines.size() * 3) continue; // 跳过远大于 oldString 的块
        int checkLines = qMin(findLines.size() - 2, blockSize - 2);
        int similarity = 0;
        if (checkLines > 0) {
            for (int j = 1; j < findLines.size() - 1 && j < blockSize - 1; j++) {
                int maxLen = qMax(contentLines[c.startLine+j].trimmed().size(), findLines[j].trimmed().size());
                if (maxLen == 0) continue;
                int dist = levenshtein(contentLines[c.startLine+j].trimmed(), findLines[j].trimmed());
                similarity += 100 * (maxLen - dist) / maxLen;
            }
            similarity /= checkLines;
        } else similarity = 100;
        if (similarity > bestSim) { bestSim = similarity; bestIdx = ci; }
    }
    if (bestSim >= multiThresh && bestIdx >= 0) {
        auto c = candidates[bestIdx];
        yieldFn(blockFromLines(contentLines, c.startLine, c.endLine));
    }
}
static void whitespaceNormalizedReplacer(const QString& content, const QString& find, std::function<bool(const QString&)> yieldFn) {
    auto normWs = [](const QString& t) {
        QString r = t.simplified();
        return r;
    };
    QString normFind = normWs(find);
    auto lines = content.split('\n');
    // Single line
    for (int i = 0; i < lines.size(); i++) {
        if (normWs(lines[i]) == normFind) { if (yieldFn(lines[i])) return; }
    }
    // Multi line
    auto findLines = find.split('\n');
    if (findLines.size() > 1) {
        for (int i = 0; i <= lines.size() - findLines.size(); i++) {
            QString block = blockFromLines(lines, i, i + findLines.size() - 1);
            if (normWs(block) == normFind) { if (yieldFn(block)) return; }
        }
    }
}
static void indentationFlexibleReplacer(const QString& content, const QString& find, std::function<bool(const QString&)> yieldFn) {
    auto removeIndent = [](const QString& text) {
        auto lines = text.split('\n');
        int minIndent = INT_MAX;
        for (const auto& l : lines) {
            if (l.trimmed().isEmpty()) continue;
            int sp = 0; while (sp < l.size() && l[sp] == ' ') sp++;
            if (sp < minIndent) minIndent = sp;
        }
        if (minIndent == INT_MAX || minIndent == 0) return text;
        QStringList out;
        for (const auto& l : lines)
            out.append(l.trimmed().isEmpty() ? l : l.mid(minIndent));
        return out.join('\n');
    };
    QString normFind = removeIndent(find);
    auto contentLines = content.split('\n');
    auto findLines = find.split('\n');
    for (int i = 0; i <= contentLines.size() - findLines.size(); i++) {
        QString block = blockFromLines(contentLines, i, i + findLines.size() - 1);
        if (removeIndent(block) == normFind) { if (yieldFn(block)) return; }
    }
}
static void escapeNormalizedReplacer(const QString& content, const QString& find, std::function<bool(const QString&)> yieldFn) {
    auto unescape = [](const QString& s) {
        QString r = s;
        r.replace("\\n", "\n").replace("\\t", "\t").replace("\\r", "\r")
         .replace("\\\"", "\"").replace("\\\\", "\\");
        return r;
    };
    QString unescapedFind = unescape(find);
    if (content.contains(unescapedFind)) { if (yieldFn(unescapedFind)) return; }
    auto lines = content.split('\n');
    auto findLines = unescapedFind.split('\n');
    for (int i = 0; i <= lines.size() - findLines.size(); i++) {
        QString block = blockFromLines(lines, i, i + findLines.size() - 1);
        if (unescape(block) == unescapedFind) { if (yieldFn(block)) return; }
    }
}
static void trimmedBoundaryReplacer(const QString& content, const QString& find, std::function<bool(const QString&)> yieldFn) {
    QString trimmedFind = find.trimmed();
    if (trimmedFind == find) return;
    if (content.contains(trimmedFind)) { if (yieldFn(trimmedFind)) return; }
    auto lines = content.split('\n');
    auto findLines = find.split('\n');
    for (int i = 0; i <= lines.size() - findLines.size(); i++) {
        QString block = blockFromLines(lines, i, i + findLines.size() - 1);
        if (block.trimmed() == trimmedFind) { if (yieldFn(block)) return; }
    }
}
static void contextAwareReplacer(const QString& content, const QString& find, std::function<bool(const QString&)> yieldFn) {
    auto findLines = find.split('\n');
    if (findLines.size() < 3) return;
    if (findLines.last().isEmpty()) findLines.removeLast();
    auto contentLines = content.split('\n');
    QString firstLine = findLines[0].trimmed();
    QString lastLine = findLines.last().trimmed();
    for (int i = 0; i < contentLines.size(); i++) {
        if (contentLines[i].trimmed() != firstLine) continue;
        for (int j = i + 2; j < contentLines.size(); j++) {
            if (contentLines[j].trimmed() != lastLine) continue;
            auto blockLines = contentLines.mid(i, j - i + 1);
            if (blockLines.size() != findLines.size()) { break; }
            int matching = 0, totalNonEmpty = 0;
            for (int k = 1; k < blockLines.size() - 1; k++) {
                bool bNE = !blockLines[k].trimmed().isEmpty();
                bool fNE = !findLines[k].trimmed().isEmpty();
                if (bNE || fNE) { totalNonEmpty++; if (blockLines[k].trimmed() == findLines[k].trimmed()) matching++; }
            }
            if (totalNonEmpty == 0 || (double)matching / totalNonEmpty >= 0.5) {
                if (yieldFn(blockLines.join('\n'))) return;
            }
            break;
        }
    }
}
static void multiOccurrenceReplacer(const QString& content, const QString& find, std::function<bool(const QString&)> yieldFn) {
    int pos = 0;
    while (true) {
        int idx = content.indexOf(find, pos);
        if (idx < 0) break;
        if (yieldFn(find)) return;
        pos = idx + find.size();
    }
}

static QString editReplace(const QString& contentSrc, const QString& oldString, const QString& newString, bool replaceAll, QString& errorOut) {
    if (oldString == newString) { errorOut = "oldString and newString must be different"; return {}; }

    // Try all replacers in order (matching opencode)
    QVector<ReplacerFn> replacers = {
        simpleReplacer, lineTrimmedReplacer, blockAnchorReplacer,
        whitespaceNormalizedReplacer, indentationFlexibleReplacer,
        escapeNormalizedReplacer, trimmedBoundaryReplacer,
        contextAwareReplacer, multiOccurrenceReplacer
    };

    bool notFound = true;
    for (const auto& replacer : replacers) {
        QString found;
        replacer(contentSrc, oldString, [&](const QString& match) -> bool {
            found = match;
            return true; // stop iteration
        });
        if (found.isEmpty()) continue;
        int index = contentSrc.indexOf(found);
        if (index < 0) continue;
        notFound = false;
        if (replaceAll) {
            QString result = contentSrc;
            return result.replace(found, newString);
        }
        int lastIndex = contentSrc.lastIndexOf(found);
        if (index != lastIndex) continue; // multiple, skip
        return contentSrc.left(index) + newString + contentSrc.mid(index + found.size());
    }

    if (notFound)
        errorOut = QStringLiteral("Could not find oldString in the file. It must match exactly, including whitespace, indentation, and line endings.");
    else
        errorOut = QStringLiteral("Found multiple matches for oldString. Provide more surrounding context to make the match unique.");
    return {};
}

QString FileToolEngine::executeEditFile(const QJsonObject& args, QString& errorOut)
{
    const ProjectRoot root = projectRoot();
    auto filepath = resolvePathIn(root, (args.contains("filePath") ? args["filePath"] : args["path"]).toString().trimmed());
    auto oldStr = (args.contains("oldString") ? args["oldString"] : args["old_string"]).toString();
    auto newStr = (args.contains("newString") ? args["newString"] : args["new_string"]).toString();
    if (oldStr.isEmpty()) { errorOut = "oldString is required"; return {}; }

    auto fileLock = acquireFileMutex(fileMutexKey(root, filepath));
    QMutexLocker locker(fileLock.data());

    QByteArray rawBytes;
    QString readErr;
    if (!fsReadAll(root.remote, filepath, &rawBytes, &readErr)) {
        errorOut = readErr.isEmpty() ? QStringLiteral("Cannot read file: %1").arg(filepath) : readErr;
        return {};
    }

    // 编码探测（BOM / UTF-8 / UTF-16LE / GB2312 / GBK / GB18030）。
    // 写回时用同一编码：编辑 GBK 文件不会把整份文件转成 UTF-8。
    TextEnc::Detected enc;
    QString encErr;
    if (!TextEnc::detect(encodingSample(rawBytes), &enc, &encErr)) {
        errorOut = QStringLiteral("%1: %2").arg(encErr, filepath);
        return {};
    }
    QString content = TextEnc::decode(rawBytes, enc);

    // 行尾检测
    QString ending = detectLineEnding(content);
    QString oldNorm = convertToLineEnding(normalizeLineEndings(oldStr), ending);
    QString newNorm = convertToLineEnding(normalizeLineEndings(newStr), ending);

    QString contentOld = content;
    bool replaceAll = args.contains("replaceAll") ? args["replaceAll"].toBool() : args["replace_all"].toBool();
    QString result = editReplace(content, oldNorm, newNorm, replaceAll, errorOut);
    if (result.isEmpty()) return {};

    QByteArray outBytes = TextEnc::encode(result, enc, &encErr);
    if (outBytes.isNull()) {
        errorOut = QStringLiteral("%1: %2").arg(encErr, filepath);
        return {};
    }
    QString writeErr;
    bool written = false;
    if (root.remote) {
        written = fsWriteAll(root.remote, filepath, outBytes, &writeErr);
    } else {
        // 本地重试是给 Windows 上杀软/编辑器瞬时占用文件留的窗口；远端一次写不进
        // 就是真写不进，重试只是多烧几个 round-trip。
        for (int retry = 0; retry < 3 && !written; retry++) {
            writeErr.clear();
            written = fsWriteAll(root.remote, filepath, outBytes, &writeErr);
            if (!written && retry < 2)
                QThread::msleep(200);
        }
    }
    // 写失败必须报错。原先三次重试全失败也照样往下返回 "Edit applied successfully"，
    // 模型就基于一个没落盘的编辑继续往下改。
    if (!written) {
        errorOut = writeErr.isEmpty() ? QStringLiteral("Cannot write file: %1").arg(filepath) : writeErr;
        return {};
    }
    maybeNotifyMemoryFile(filepath);

    // Diff 输出：结构化结果直接给统计，文本只用于展示
    const DiffResult dr = generateDiff(contentOld, result, QFileInfo(filepath).fileName());
    if (dr.text.isEmpty()) return QStringLiteral("Edit applied successfully.");
    return QStringLiteral("Edit applied successfully. <span class=\"aui-diff-add\">+%1</span> <span class=\"aui-diff-del\">-%2</span>\n```diff\n%3\n```").arg(dr.added).arg(dr.removed).arg(dr.text);
}



// ======================================================================
// SHELL — matching opencode `shell` tool
// ======================================================================
// 命令输出统一成形（合并 stderr、标注退出码、截断）。本地与远端共用，避免
// 两边各写一份格式、改一处漏一处。
// allowLocalCodec：仅本地进程需要"UTF-8 解出乱码就退回系统码页"的兜底；
// 远端是 Linux 侧的 UTF-8，退回本地码页只会把正确结果解坏。
// Legacy code page for command output, resolved once per process.
// Order matches ZCode resolveLegacyExecutionOutputEncoding:
//   MV_OUTPUT_ENCODING override -> active console code page (cmd /c chcp)
//   -> system locale -> cp437
// Returns 0 when the active page is already 65001 (UTF-8), meaning "no legacy".
static int legacyOutputCodePage()
{
    static const int cached = [] {
        const QByteArray override = qgetenv("MV_OUTPUT_ENCODING").trimmed();
        if (!override.isEmpty()) {
            bool ok = false;
            const int cp = override.toInt(&ok);
            if (ok && cp > 0)
                return cp;
        }
#ifdef Q_OS_WIN
        QProcess probe;
        probe.setProcessChannelMode(QProcess::MergedChannels);
        probe.start(QStringLiteral("cmd.exe"),
                    { QStringLiteral("/d"), QStringLiteral("/s"), QStringLiteral("/c"),
                      QStringLiteral("chcp") });
        if (probe.waitForFinished(1000)) {
            const QString out = QString::fromLocal8Bit(probe.readAll());
            static const QRegularExpression re(QStringLiteral("(\\d{3,5})"));
            const auto m = re.match(out);
            if (m.hasMatch()) {
                const int cp = m.captured(1).toInt();
                if (cp == 65001)
                    return 0;   // console already emits UTF-8
                if (cp > 0)
                    return cp;
            }
        }
        switch (QLocale::system().language()) {
        case QLocale::Chinese:  return 54936;   // gb18030
        case QLocale::Japanese: return 932;
        case QLocale::Korean:   return 949;
        case QLocale::Russian:  return 866;
        default:                return 437;
        }
#else
        return 0;
#endif
    }();
    return cached;
}

// Decode raw command output. A line that is valid UTF-8 is UTF-8; a line that
// is not falls back to the legacy code page. Splitting on '\n' is safe because
// 0x0A never appears inside a multi-byte UTF-8 or GBK sequence, and it keeps a
// mixed log (UTF-8 tool + GBK tool in one command) from collapsing as a whole —
// which is what ZCode's streaming decoder achieves chunk by chunk.
static QString decodeCommandOutput(const QByteArray& bytes, bool allowLegacy)
{
    if (bytes.isEmpty())
        return {};
    if (!allowLegacy)
        return QString::fromUtf8(bytes);
    const int codePage = legacyOutputCodePage();
    if (codePage <= 0)
        return QString::fromUtf8(bytes);

    QString out;
    int start = 0;
    while (start <= bytes.size()) {
        const int nl = bytes.indexOf('\n', start);
        const int end = nl < 0 ? bytes.size() : nl + 1;
        const QByteArray segment = bytes.mid(start, end - start);
        if (TextEnc::isValidUtf8(segment)) {
            out += QString::fromUtf8(segment);
        } else {
            const QString legacy = TextEnc::decodeCodePage(segment, codePage);
            out += legacy.isNull() ? QString::fromUtf8(segment) : legacy;
        }
        if (nl < 0)
            break;
        start = end;
    }
    return out;
}

static QString formatCommandOutput(const QByteArray& rawOut, const QByteArray& rawErr,
                                   int exitCode, bool allowLocalCodec)
{
    auto decode = [&](const QByteArray& b) {
        return decodeCommandOutput(b, allowLocalCodec);
    };
    QString out = decode(rawOut);
    const QString err = decode(rawErr);
    if (exitCode != 0) {
        if (!rawErr.isEmpty()) out += "\n" + err;
        out += QStringLiteral("\n[exit code: %1]").arg(exitCode);
    } else if (!rawErr.isEmpty()) {
        out += "\n" + err;
    }
    // 这一层**不再**按 5000 字符截断：那等于把长构建日志的 95% 直接丢掉，连"落盘后再读"
    // 的机会都不给（结果预算层只能保存它实际拿到的正文）。真正的回显预算交给
    // AIChatHelper::toolResultBudget（bash 30K 尾部回显 + 全文落盘），这里只留 10MB 防爆上限
    // （ZCode bash.ts 的 maxOutputBytes）。
    static const int kMaxRawCommandChars = 10 * 1000 * 1000;
    if (out.length() > kMaxRawCommandChars)
        out = out.left(kMaxRawCommandChars) + QStringLiteral(
            "\n... [output exceeded %1 characters and was cut; narrow the command or redirect it to a file]")
            .arg(kMaxRawCommandChars);
    if (out.isEmpty()) out = QStringLiteral("(no output)");
    return out;
}

// Secret environment variables pushed down by the caller (MVAIChat resolves them from
// SecretStore for the **originating session's** bot, per call, and injects them into
// args). They exist only in the spawned child process' environment: this module never
// reads the secret store, never logs the values, and never writes them to disk — the
// background script is written as text, so an env-only channel is the whole point.
static QMap<QString, QString> secretEnvFromArgs(const QJsonObject& args)
{
    QMap<QString, QString> out;
    const QJsonObject env = args.value(QStringLiteral("_secretEnv")).toObject();
    for (auto it = env.constBegin(); it != env.constEnd(); ++it) {
        const QString value = it.value().toString();
        if (!it.key().isEmpty() && !value.isEmpty())
            out.insert(it.key(), value);
    }
    return out;
}

// ── 方言体检（执行前）────────────────────────────────────────────────────
#ifdef Q_OS_WIN   // 只有 Windows 有两个档位需要区分；POSIX 平台只有一种 shell
// 模型会把另一种 shell 的语法写进来，最常见的是 PowerShell 写进 bash：
//   $env:X="v"; & "a.exe" 2>&1 | Where-Object { $_ -match "x" }
// 原样交给 `bash -c` 只会得到 `syntax error near unexpected token '&'` —— 这句话既不
// 说明当前是哪个 shell，也指不出是哪一段语法，模型下一轮往往原样重试。
//
// 触发场景不止手误：会话是跨版本延续的。本机执行层从 PowerShell 换成 Git Bash 之后，
// 旧会话的历史里全是可以工作的 PowerShell 命令，模型会照抄自己上一轮成功的那条。提示
// 词里那行 `## Shell dialect` 压不过它，必须在执行点直接拦住。
//
// 只认**异种方言独有**的记号（在 bash 里根本没有对应写法），不做语法解析：正则判
// "出现了什么"可靠，判"整条命令是什么"太脆。也刻意不自动改道到另一种 shell —— 同一串
// 命令在两种语义下含义不同，权限评估的结论会随之失效。
static bool looksLikeScriptAuthoring(const QString& cmd)
{
    // `cat > x.ps1 <<'EOF' …` 这类是**写文件**，正文里出现 PowerShell 语法是正常的，
    // 不能拦。真正的"用脚本绕过"由权限评估器负责（.ps1/.bat/.cmd 一律拒绝）。
    static const QRegularExpression kHeredoc(
        QStringLiteral("<<-?\\s*['\"]?[A-Za-z_][A-Za-z0-9_]*['\"]?"));
    return kHeredoc.match(cmd).hasMatch();
}

static QStringList foreignDialectMarkers(const QString& cmd)
{
    QStringList hits;
    if (looksLikeScriptAuthoring(cmd))
        return hits;

    if (shellIsGitBash()) {
        // bash 里写成这些形态没有意义（要么语法错误，要么得到完全不同的东西）。
        // 两点刻意收窄，避免误判"用 grep 搜 PowerShell 关键字"这类合法命令：
        //   1. cmdlet 必须出现在**命令位**（行首，或 | ; & ( { 之后），不在引号里的字面量；
        //   2. 其余记号前面不能是反斜杠或引号（那是被 grep 的 pattern，不是待执行的代码）。
        static const QRegularExpression kEnvVar(QStringLiteral("(?<![\\w\\\\\"'])\\$env:(?=[A-Za-z_])"));
        static const QRegularExpression kCmdlet(QStringLiteral(
            "(?:^|[|;&({\n]\\s*)((?:Get|Set|New|Remove|Add|Copy|Move|Select|Where|ForEach|Sort|"
            "Measure|Write|Read|Test|Start|Stop|Invoke|Out|Import|Export|Join|Split|Resolve|Clear|"
            "Update|Push|Pop|Rename|Restart|Wait|Register|Unregister|Enable|Disable|Format|Group|"
            "Compare|ConvertTo|ConvertFrom|Show|Receive|Send)-[A-Z][A-Za-z]+)\\b"));
        static const QRegularExpression kTypeLiteral(QStringLiteral(
            "(?<![\\\\\"'])\\[(?:System|Console|Text|IO|Environment|Convert|Math|Diagnostics|"
            "Collections)[A-Za-z.]*\\]::"));
        static const QRegularExpression kAutoVar(QStringLiteral(
            "(?<![\\\\\"'])\\$(?:PSVersionTable|LASTEXITCODE|ErrorActionPreference|PSScriptRoot|"
            "MyInvocation|PSStyle)\\b"));
        static const QRegularExpression kPsParam(QStringLiteral(
            "(?<![\\\\\"'])-(?:ErrorAction|ErrorVariable|NoProfile|NonInteractive|EncodedCommand|"
            "OutVariable)\\b"));

        QRegularExpressionMatch m;
        if ((m = kEnvVar.match(cmd)).hasMatch())      hits << m.captured(0);
        if ((m = kCmdlet.match(cmd)).hasMatch())      hits << m.captured(1);
        if ((m = kTypeLiteral.match(cmd)).hasMatch()) hits << m.captured(0);
        if ((m = kAutoVar.match(cmd)).hasMatch())     hits << m.captured(0);
        if ((m = kPsParam.match(cmd)).hasMatch())     hits << m.captured(0);
    } else if (activeShell().dialect == ShellDialect::PowerShell) {
        static const QRegularExpression kDevNull(QStringLiteral("/dev/null"));
        static const QRegularExpression kExport(
            QStringLiteral("(?:^|[;&|]\\s*)export\\s+[A-Za-z_][A-Za-z0-9_]*="));
        static const QRegularExpression kUnixOnly(
            QStringLiteral("(?:^|[;&|]\\s*)(?:sudo|chmod|chown|chroot)\\s"));

        QRegularExpressionMatch m;
        if ((m = kDevNull.match(cmd)).hasMatch())  hits << m.captured(0);
        if ((m = kExport.match(cmd)).hasMatch())   hits << QStringLiteral("export NAME=...");
        if ((m = kUnixOnly.match(cmd)).hasMatch()) hits << m.captured(0).trimmed();
    }
    hits.removeDuplicates();
    return hits;
}

static QString shellDialectMismatchMessage(const QStringList& hits)
{
    const QString seen = hits.join(QStringLiteral(", "));
    if (shellIsGitBash()) {
        return QStringLiteral(
            "TOOL CALL FAILED: nothing was executed — the command is written in PowerShell "
            "syntax (%1), but this machine's shell is Git Bash (`bash -c`).\n\n"
            "Rewrite it in bash:\n"
            "  $env:NAME=\"v\"                         ->  export NAME=\"v\"\n"
            "  & \"C:/path/app.exe\"                    ->  \"C:/path/app.exe\"    (no call operator)\n"
            "  ... | Where-Object { $_ -match \"re\" }  ->  ... | grep -E \"re\"\n"
            "  ... | Select-Object -First 20           ->  ... | head -20\n"
            "  $null / 2>$null                         ->  /dev/null / 2>/dev/null\n"
            "  Get-ChildItem / Get-Content             ->  ls / cat\n\n"
            "`&&`, pipes, `$( )`, `$VAR`, `2>/dev/null`, `head` / `tail` all work normally — "
            "write plain POSIX sh.").arg(seen);
    }
    return QStringLiteral(
        "TOOL CALL FAILED: nothing was executed — the command is written in POSIX sh syntax "
        "(%1), but this machine's shell is PowerShell 5.1 (Windows without Git for Windows).\n\n"
        "Rewrite it in PowerShell:\n"
        "  export NAME=\"v\"   ->  $env:NAME = \"v\"\n"
        "  /dev/null          ->  $null\n"
        "  cmd1 && cmd2       ->  cmd1; if ($?) { cmd2 }\n"
        "  head -20 / tail -5 ->  Select-Object -First 20 / -Last 5\n"
        "  cat file           ->  Get-Content file").arg(seen);
}
#endif // Q_OS_WIN

QString FileToolEngine::executeShell(const QJsonObject& args, QString& errorOut, QAtomicInt* cancelFlag)
{
    auto cmd = args["command"].toString().trimmed();
    if (cmd.isEmpty()) { errorOut = "command is required"; return {}; }

    const ProjectRoot root = projectRoot();

    // ── 后台命令控制（__bg_* 命令不真正执行，由 dispatcher 跳过权限评估） ──
    if (cmd.startsWith(QStringLiteral("__bg_status ")))
        return _bgManager.report(cmd.mid(12).trimmed());
    if (cmd.startsWith(QStringLiteral("__bg_kill ")))
        return _bgManager.kill(cmd.mid(10).trimmed());
    // 等待原语：宿主侧阻塞到任务退出（或超时），不 spawn shell、不用 sleep 猜时长。
    if (cmd.startsWith(QStringLiteral("__bg_wait "))) {
        const QStringList parts = cmd.mid(10).trimmed().split(
            QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
        if (parts.isEmpty()) {
            errorOut = QStringLiteral("usage: __bg_wait <id> [seconds]");
            return {};
        }
        int secs = 120;
        if (parts.size() > 1) {
            bool ok = false;
            const int v = parts.at(1).toInt(&ok);
            if (ok) secs = v;
        }
        // 上限 10 分钟：这条路径占着工具工作线程，等太久没有意义 —— 需要更长就分多次
        // wait，或者干脆结束回合等自动唤醒。
        const QString r = _bgManager.waitFor(parts.at(0), qBound(1, secs, 600) * 1000, cancelFlag);
        if (r == QLatin1String("CANCELLED")) { errorOut = QStringLiteral("CANCELLED"); return {}; }
        return r;
    }

    int timeout = args.contains("timeout") ? args["timeout"].toInt() : 600000;
    // 0 也必须拒绝：libssh2_session_set_timeout(0) 的语义是"永不超时"，
    // 一条卡死的远端命令会把工作线程永久占住，不是调用方以为的"立即/默认"。
    if (timeout <= 0) { errorOut = "Invalid timeout value"; return {}; }

    auto workdir = args.contains("workdir") ? args["workdir"].toString().trimmed() : QString();
    // bash 里 pwd 给的是 MSYS 形式（/d/Src/...），模型会原样回传到 workdir；
    // 不归一成盘符路径的话 QDir 认不出，workdir 被静默忽略、命令跑在默认目录。
    if (!workdir.isEmpty())
        workdir = fixWindowsPosixPath(workdir);
    if (workdir.isEmpty()) workdir = root.dir.isEmpty() ? QDir::currentPath() : root.dir;

    // 描述参数可选（兼容旧版 execute_command）
    QString description = args["description"].toString().trimmed();
    Q_UNUSED(description);

    // 本次调用的 secret 环境变量（键 `SECRET_*`）：调用方逐次下发，只进子进程环境。
    const QMap<QString, QString> secretEnv = secretEnvFromArgs(args);

    // 后台开关：规范参数名是 background。部分模型家族按 Claude Code 习惯发
    // run_in_background（未知参数被静默忽略 → 退化为前台执行阻塞对话），此处作
    // 别名兜底；字符串 "true" 经 QVariant::toBool 也能正确转换，无需特判。
    const bool wantBackground = args.value(QStringLiteral("background")).toBool(false)
        || args.value(QStringLiteral("run_in_background")).toBool(false);

    // ── 远端工程：一条 exec 通道跑完，不 spawn 本地进程 ──
    if (root.remote) {
        // 远端命令**不注入** secret：本机凭据交给另一台主机的 shell 是信任域越界，
        // 且远端 exec 通道没有传环境的能力。模型在远端会话里读 $SECRET_* 会得到空值。
        // 后台模式的日志落在本地临时目录，远端进程却跑在另一台机器上，
        // 两者对不上；宁可明确拒绝，也不能返回一个查不到状态的"已启动"。
        if (wantBackground) {
            errorOut = QStringLiteral("Background commands are not supported on remote projects");
            return {};
        }
        if (cancelFlag && cancelFlag->loadRelaxed()) { errorOut = "CANCELLED"; return {}; }
        const QString rawWd = args["workdir"].toString().trimmed();
        const QString remoteCwd = rawWd.isEmpty() ? root.dir : resolvePathIn(root, rawWd);
        const RemoteExecOutput r = root.remote->exec(cmd, remoteCwd, timeout);
        if (!r.transportOk) {
            errorOut = r.error.isEmpty() ? QStringLiteral("Remote command failed: %1").arg(cmd) : r.error;
            return {};
        }
        if (r.timedOut) {
            // 与 OpenSSH 一致：我们不再等待，但远端进程仍在跑，必须说清楚
            errorOut = QStringLiteral("Command timed out after %1 ms (the remote process may still be running)").arg(timeout);
            return {};
        }
        return formatCommandOutput(r.stdOut, r.stdErr, r.exitCode, false);
    }

#ifdef Q_OS_WIN
    // 方言体检：命令是另一种 shell 的语法时，别把它交给当前 shell 撞出一句
    // `syntax error near unexpected token` —— 那条信息既不说 shell，也不说改法。
    // 放在后台分支之前，前台/后台两条路都覆盖。
    if (const QStringList foreign = foreignDialectMarkers(cmd); !foreign.isEmpty()) {
        errorOut = shellDialectMismatchMessage(foreign);
        return {};
    }
#endif

    // ── 长程后台模式：分离进程，立即返回，不阻塞 AI ──
    if (wantBackground) {
        QString sessionDir = args.value(QStringLiteral("_bgSessionDir")).toString();
        if (sessionDir.isEmpty())
            sessionDir = QDir::tempPath() + QStringLiteral("/mvaichat-bg/_default");
        QString id = _bgManager.start(sessionDir, cmd, workdir, errorOut, secretEnv);
        if (id.isEmpty()) return {};
        return QStringLiteral(
            "[Background command started]\n"
            "ID: %1\n"
            "Command: %2\n"
            "Output log: %3\n"
            "The command is running DETACHED and does NOT block the agent.\n"
            "You will be woken automatically when it finishes — do NOT poll it in a loop and do "
            "NOT re-run the command to check. Do other work now, or simply end the turn.\n"
            "If you must have the result before continuing: {\"command\": \"__bg_wait %1 120\"} "
            "(blocks host-side and returns the moment the process exits — never `sleep N` first).\n"
            "Progress snapshot only: {\"command\": \"__bg_status %1\"}\n"
            "Cancel it with: {\"command\": \"__bg_kill %1\"}")
            .arg(id, cmd, sessionDir + QLatin1Char('/') + id + QStringLiteral(".log"));
    }

    QProcess proc;
    ProcessJob treeJob;   // 超时/取消时用它回收整棵进程树（Windows job / Unix 进程组）
    QProcessEnvironment childEnv = QProcessEnvironment::systemEnvironment();
    for (auto it = secretEnv.constBegin(); it != secretEnv.constEnd(); ++it)
        childEnv.insert(it.key(), it.value());
    proc.setProcessEnvironment(childEnv);
    if (!workdir.isEmpty() && QDir(workdir).exists())
        proc.setWorkingDirectory(workdir);

#ifndef Q_OS_WIN
    // 让命令自成进程组，超时/取消时 kill(-pid) 才能连带杀掉它 spawn 的子进程。
    // Windows 上由 ProcessJob 的 Job Object 承担同一职责（taskkill /T 对 Git
    // Bash fork 出来的进程无效，故不采用）。
    proc.setChildProcessModifier([] { ::setpgid(0, 0); });
#endif

#ifdef Q_OS_WIN
    auto env = proc.processEnvironment();
    // ZCode applyExecutionTextEnv: force the Python text layer to UTF-8 and only
    // fill in a locale when it is missing or C/POSIX. Overwriting an existing
    // zh_CN.UTF-8 unconditionally would change what the user's tools report.
    env.insert("PYTHONIOENCODING", "utf-8");
    env.insert("PYTHONUTF8", "1");
    const auto ensureUtf8Locale = [&env](const char* key) {
        const QString current = env.value(QString::fromLatin1(key)).trimmed().toUpper();
        if (current.isEmpty() || current == QLatin1String("C") || current == QLatin1String("POSIX"))
            env.insert(QString::fromLatin1(key), QStringLiteral("en_US.UTF-8"));
    };
    ensureUtf8Locale("LANG");
    ensureUtf8Locale("LC_CTYPE");
    const QString lcAll = env.value(QStringLiteral("LC_ALL")).trimmed().toUpper();
    if (!lcAll.isEmpty() && (lcAll == QLatin1String("C") || lcAll == QLatin1String("POSIX")))
        env.insert(QStringLiteral("LC_ALL"), QStringLiteral("en_US.UTF-8"));
    proc.setProcessEnvironment(env);

    // 搜索接管预置段只在命令真的用到 grep/rg/find 时注入：每次调用都是新 shell
    // （没有持久 session），无关命令上重新定义一遍纯属噪声。
    static const QRegularExpression kUsesShellSearch(QStringLiteral("\\b(?:grep|rg|find)\\b"));
    const bool wantsSearchShim = kUsesShellSearch.match(cmd).hasMatch();

    if (shellIsGitBash()) {
        // Git Bash：POSIX 语义，模型不用再写 PowerShell。Git Bash 的管道/引号/退出码
        // 与 macOS/Linux 一致，`&&`、`$(...)`、`2>/dev/null` 都按直觉工作。
        QString script;
        if (wantsSearchShim) {
            const QString prelude = buildShellSearchPreludeBash();
            // 先试 `. '<物化脚本>'`（prelude 不进命令行）；写盘失败退回内联拼接。
            const QString source = materializeShellPrelude(prelude, /*msysPath=*/true);
            script = source.isEmpty() ? prelude : source + QLatin1Char('\n');
        }
        script += cmd;
        proc.start(activeShell().program, QStringList{QStringLiteral("-c"), script});
    } else {
        // 回退档：没装 Git for Windows 时保持切换前的行为，逐字不变。
        // （为什么不是 CMD 见 ShellResolver.h：CMD 没有 shell function，接管会整体失效。）
        QString shellScript = QStringLiteral(
            "[Console]::OutputEncoding=[System.Text.Encoding]::UTF8; $OutputEncoding=[System.Text.Encoding]::UTF8; ");
        if (wantsSearchShim)
            shellScript += buildShellSearchPrelude();
        shellScript += cmd;
        proc.start(QStringLiteral("powershell.exe"), QStringList{
            QStringLiteral("-NoProfile"), QStringLiteral("-NoLogo"),
            QStringLiteral("-Command"), shellScript
        });
    }
#else
    proc.start(QStringLiteral("sh"), QStringList{QStringLiteral("-c"), cmd});
#endif
    // bash -c 会读 stdin：不关写通道时，`cat` / 无路径的 `grep` 会一直等 EOF 到超时。
    proc.closeWriteChannel();

    // 检查进程是否成功启动，防止 powershell/sh 不可用时永久挂起
    if (!proc.waitForStarted(5000)) {
        errorOut = QStringLiteral("Command failed to start: %1").arg(proc.errorString());
        return {};
    }
    treeJob.attach(proc.processId());   // 越早越好：Windows 靠 job 继承，晚一步会漏掉已 fork 的子进程

    // Poll for completion, checking cancel flag every 100ms.
    // 计时用墙钟而不是"轮询次数 × 100ms"：waitForFinished 在子进程大量输出时会被
    // 管道可读提前唤醒，按次数累计把超时判得比真实时间早，长构建会莫名被砍。
    QElapsedTimer wallClock;
    wallClock.start();
    const int pollInterval = 100;
    while (!proc.waitForFinished(pollInterval)) {
        const bool cancelled = cancelFlag && cancelFlag->loadRelaxed();
        const qint64 elapsedMs = wallClock.elapsed();
        if (!cancelled && elapsedMs < timeout)
            continue;

        // 整棵树一起收（job / 进程组），再等句柄落地才读残留输出。拿不到容器时退回
        // taskkill /T —— 那条路对普通 exe 树有效，但漏 Git Bash fork 出来的进程。
        if (!treeJob.terminate() && proc.processId() > 0)
            ProcessJob::legacyKillByPid(proc.processId());
        proc.kill();                  // 组/job 都不成立时的最后兜底
        proc.waitForFinished(3000);   // 等句柄真正落地，再读残留输出
        const QByteArray tailOut = proc.readAllStandardOutput();
        const QByteArray tailErr = proc.readAllStandardError();

        if (cancelled) {
            // "CANCELLED" 是跨层哨兵（ToolExecutionDispatcher / AsyncToolWorker 都按
            // 这个精确串判定），文案不能改，也不回传半截输出。
            errorOut = "CANCELLED";
            return {};
        }

        // AIChatDialog.cpp:6425 在 errorStr 非空时会**整体丢弃** resultStr，
        // 所以超时前那段输出必须挂在 errorOut 里 —— 否则模型只收到一句"超时"，
        // 完全不知道卡在哪一步，只能原样重试（这正是上次从 du -sh MV 重试到更慢的原因）。
        errorOut = QStringLiteral(
            "Command timed out after %1 ms. The whole process tree was killed.\n"
            "If it legitimately needs longer, re-run it with {\"background\": true} "
            "instead of raising the timeout.").arg(elapsedMs);
        const QString partial = formatCommandOutput(tailOut, tailErr, 0, true).trimmed();
        if (!partial.isEmpty() && partial != QLatin1String("(no output)")) {
            static const int kPartialTailChars = 2000;
            const QString tail = partial.length() > kPartialTailChars
                ? partial.right(kPartialTailChars) : partial;
            errorOut += QStringLiteral("\n\n--- partial output before timeout (tail) ---\n") + tail;
        }
        return {};
    }
    auto rawStdOut = proc.readAllStandardOutput();
    auto rawStdErr = proc.readAllStandardError();
    return formatCommandOutput(rawStdOut, rawStdErr, proc.exitCode(), true);
}

// Convert a glob pattern to a path-aware regex: `**/` matches zero or more
// directories (globstar, same as ripgrep globset), `*`/`?` apply within a
// single path component.
static QRegularExpression globToPathRegex(const QString& pattern)
{
    QString rx;
    rx.reserve(pattern.size() * 2);
    int i = 0;
    const int n = pattern.size();
    while (i < n) {
        const QChar c = pattern.at(i);
        if (c == QLatin1Char('*')) {
            if (i + 1 < n && pattern.at(i + 1) == QLatin1Char('*')) {
                if (i + 2 < n && pattern.at(i + 2) == QLatin1Char('/')) {
                    rx += QStringLiteral("(?:[^/]+/)*");  // globstar: zero or more dirs
                    i += 3;
                } else {
                    rx += QStringLiteral("[^/]*");  // lone `**` degrades to `*`
                    i += 2;
                }
            } else {
                rx += QStringLiteral("[^/]*");
                i += 1;
            }
        } else if (c == QLatin1Char('?')) {
            rx += QStringLiteral("[^/]");
            i += 1;
        } else {
            rx += QRegularExpression::escape(QString(c));
            i += 1;
        }
    }
    return QRegularExpression(rx, QRegularExpression::CaseInsensitiveOption);
}

// ── exclude 模式解析（grep/glob 共用）──
// 目的：给模型一个"表达排除"的专用参数，消除它回退 PowerShell 管道的最大理由
// （"glob 不支持排除 → 按规则允许 bash 兜底"）。语法对齐 ripgrep --glob '!pat'：
//   - 多个模式用逗号分隔；'!' 前缀可选（ripgrep 排除习惯写法，直接剥掉）
//   - 裸字面名（如 "build"）= 目录名 → 排除该目录整棵子树（任意层级）
//   - 裸通配（如 "*.min.js"）= 按文件名匹配排除
//   - 含 '/'（如 "build/**"、"MV/bin"）= 按相对路径匹配（自动补 **/ 前缀）
struct ExcludeRule {
    enum Kind { Segment, Basename, Path } kind;
    QString literal;         // Kind::Segment：目录名
    QRegularExpression re;   // Kind::Basename/Path
};

static QList<ExcludeRule> parseExcludeRules(const QString& excludeArg)
{
    QList<ExcludeRule> rules;
    const QStringList pats = excludeArg.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (QString p : pats) {
        p = p.trimmed();
        if (p.startsWith(QLatin1Char('!'))) p.remove(0, 1);
        p = QDir::fromNativeSeparators(p);
        while (p.startsWith(QStringLiteral("./")))
            p.remove(0, 2);
        if (p.isEmpty()) continue;
        const bool hasSlash = p.contains(QLatin1Char('/'));
        const bool hasWild = p.contains(QLatin1Char('*')) || p.contains(QLatin1Char('?'));
        if (!hasSlash && !hasWild) {
            rules.append({ExcludeRule::Segment, p, QRegularExpression()});
            continue;
        }
        ExcludeRule r;
        r.kind = !hasSlash ? ExcludeRule::Basename : ExcludeRule::Path;
        QString rx;
        if (!hasSlash) {
            rx = QRegularExpression::wildcardToRegularExpression(p);
        } else {
            if (!p.startsWith(QStringLiteral("**/")))
                p.prepend(QStringLiteral("**/"));
            if (p.endsWith(QStringLiteral("/**"))) {
                // 整棵子树：前缀 "**/build/" 后跟任意内容（globToPathRegex 的
                // 尾部 "**" 会退化成单层 [^/]*，这里必须显式展开成多级）
                const QString base = p.left(p.size() - 2);   // 去掉尾部 '*'，保留 '/'
                rx = globToPathRegex(base).pattern() + QStringLiteral(".*");
            } else {
                rx = globToPathRegex(p).pattern();
            }
        }
        r.re = QRegularExpression(QRegularExpression::anchoredPattern(rx),
                                  QRegularExpression::CaseInsensitiveOption);
        if (r.re.isValid())
            rules.append(r);
    }
    return rules;
}

static bool pathExcluded(const QList<ExcludeRule>& rules, const QString& relPath)
{
    for (const auto& r : rules) {
        switch (r.kind) {
        case ExcludeRule::Segment:
            if (relPath.split(QLatin1Char('/'), Qt::SkipEmptyParts)
                    .contains(r.literal, Qt::CaseInsensitive))
                return true;
            break;
        case ExcludeRule::Basename:
            if (r.re.match(relPath.section(QLatin1Char('/'), -1)).hasMatch())
                return true;
            break;
        case ExcludeRule::Path:
            if (r.re.match(relPath).hasMatch())
                return true;
            break;
        }
    }
    return false;
}

// exclude 参数 → rg `--glob=!PAT` 形式（本地与远端 rg 分支共用）。
// rg 在绝对路径搜索根下按完整路径匹配 glob，因此统一补 **/ 前缀按路径后缀命中。
static QStringList rgExcludeGlobs(const QString& excludeArg)
{
    QStringList globs;
    const QStringList pats = excludeArg.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (QString p : pats) {
        p = p.trimmed();
        if (p.startsWith(QLatin1Char('!'))) p.remove(0, 1);
        p = QDir::fromNativeSeparators(p);
        while (p.startsWith(QStringLiteral("./")))
            p.remove(0, 2);
        if (p.isEmpty()) continue;
        const bool hasSlash = p.contains(QLatin1Char('/'));
        const bool hasWild = p.contains(QLatin1Char('*')) || p.contains(QLatin1Char('?'));
        if (!hasSlash && !hasWild)
            globs << QStringLiteral("**/%1/**").arg(p);
        else if (!p.startsWith(QStringLiteral("**/")))
            globs << QStringLiteral("**/%1").arg(p);
        else
            globs << p;
    }
    return globs;
}

// ======================================================================
// GREP — matching opencode `grep` tool (optimized with parallel I/O)
// ======================================================================

#ifdef MV_EMBEDDED_RG
// 内嵌引擎的事件 → GrepLineItem。rg_search 在并行遍历结束后由**调用线程**统一
// 触发回调（遍历阶段只收集），因此这里不需要加锁，直接追加即可。
struct EmbeddedRgSink
{
    QList<GrepLineItem>* items = nullptr;
    int*                 matchCount = nullptr;
};

static void embeddedRgEmit(void* user, const RgMatchEvent* ev)
{
    auto* sink = static_cast<EmbeddedRgSink*>(user);
    if (!sink || !ev || !ev->path || !ev->line_text)
        return;
    QString text = QString::fromUtf8(ev->line_text);
    if (text.length() > MAX_LINE_LENGTH)
        text = text.left(MAX_LINE_LENGTH) + QStringLiteral("...");
    const bool isMatch = ev->kind == 0;
    sink->items->append(GrepLineItem{ QString::fromUtf8(ev->path),
                                      static_cast<int>(ev->line_number),
                                      text,
                                      isMatch });
    if (isMatch && sink->matchCount)
        ++(*sink->matchCount);
}
#endif

QString FileToolEngine::executeGrep(const QJsonObject& args, QString& errorOut)
{
    const ProjectRoot root = projectRoot();
    auto pattern = args["pattern"].toString();
    if (pattern.isEmpty()) { errorOut = "pattern is required"; return {}; }
    auto rawPath = args["path"].toString().trimmed();
    if (rawPath.isEmpty()) rawPath = args["directory"].toString().trimmed();
    if (rawPath.isEmpty()) rawPath = args["dir"].toString().trimmed();

    // 增强：当未显式给定 path、且 pattern 是「无正则元字符的绝对路径」时，
    // 自动把 pattern 的目录部分提升为搜索根目录（只保留末尾的字面片段作为正则）。
    // 例：grep "E:/ViMo-Deeplearning/AppError" → 在 E:/ViMo-Deeplearning 下搜 "AppError"。
    // 仅当尾段是纯字面文本时才提升，避免误伤真正的正则表达式。
    if (rawPath.isEmpty()) {
        const QString absPat = QDir::fromNativeSeparators(pattern);
        if (QDir::isAbsolutePath(absPat)) {
            const int sep = qMax(absPat.lastIndexOf(QLatin1Char('/')), absPat.lastIndexOf(QLatin1Char('\\')));
            const QString namePart = sep > 0 ? absPat.mid(sep + 1) : absPat;
            static const QRegularExpression kRegMeta(QStringLiteral(R"([.*+?^${}()|[\]\\])"));
            if (!namePart.contains(kRegMeta)) {
                if (sep > 0) rawPath = absPat.left(sep);
                pattern = namePart;
            }
        }
    }

    QString filepath = rawPath.isEmpty() ? (root.dir.isEmpty() ? QDir::currentPath() : root.dir)
                                         : resolvePathIn(root, rawPath);
    QString includeFilter = args["include"].toString();
    const QString excludeArg = args["exclude"].toString();
    const bool ignoreCase = args["ignoreCase"].toBool();

    // 上下文行：context 是两侧同值（grep -C），contextBefore / contextAfter 单独覆盖
    // 单侧（grep -B / -A）。老参数继续有效，只是被后两者按需覆盖。
    const int contextBoth = qMax(0, args["context"].toInt());
    const int contextBefore = args.contains(QStringLiteral("contextBefore"))
        ? qMax(0, args["contextBefore"].toInt()) : contextBoth;
    const int contextAfter = args.contains(QStringLiteral("contextAfter"))
        ? qMax(0, args["contextAfter"].toInt()) : contextBoth;
    // 三种输出模式共用同一份采集结果：content 出行、files_with_matches 出文件名、
    // count 出每文件命中数。filesOnly 是旧参数名，保留为等价别名。
    QString outputMode = args["output_mode"].toString().trimmed().toLower();
    if (outputMode.isEmpty()) {
        outputMode = args["filesOnly"].toBool() ? QStringLiteral("files_with_matches")
                                                : QStringLiteral("content");
    }
    if (outputMode != QLatin1String("content") && outputMode != QLatin1String("files_with_matches")
        && outputMode != QLatin1String("count")) {
        outputMode = QStringLiteral("content");
    }
    const bool filesOnly = outputMode == QLatin1String("files_with_matches");
    const bool countMode = outputMode == QLatin1String("count");

    // 分页：offset 跳过前 N 条命中，headLimit 限制本页条数（默认 250，对齐 ZCode 的
    // head_limit）。采集上限必须取 offset + headLimit —— 只按 headLimit 采集的话，
    // 翻到第二页永远是空结果。
    const int offset = qBound(0, args["offset"].toInt(), 1000000);
    const int headLimit = qBound(1, args.contains(QStringLiteral("headLimit"))
                                        ? args["headLimit"].toInt() : DEFAULT_GREP_LIMIT, 1000);
    // files/count 模式下上限吃的是“文件数”，命中采集要给足余量，同时留一个安全阀
    // 防止超大仓库把事件全塞进内存。
    const int kFilesModeCollectCap = 20000;
    const int collectLimit = (filesOnly || countMode) ? kFilesModeCollectCap : offset + headLimit;
    // 文件类型过滤走 ripgrep 内置 type 表（cpp/ts/py/...），比手写 **/*.cpp 更准
    const QString typeFilter = args["type"].toString().trimmed();
    // 多行模式（rg -U）：pattern 里的 \n 能跨行匹配。对齐 ZCode 的 grep.multiline。
    // 跨行命中在结果里是一条事件、行号取起始行，正文自带换行 —— 展示层照原样输出。
    const bool multiline = args.value(QStringLiteral("multiline")).toBool(false);
    // C++ 兜底遍历（rg 与内嵌引擎都不可用时）只支持对称上下文，这里取两侧的较大值；
    // 正常路径（内嵌引擎 / rg.exe）走的是精确的 -B/-A。
    const int contextLines = qMax(contextBefore, contextAfter);

    QList<GrepLineItem> items;
    int rgMatchCount = 0;

    // rg --json 的一行 → items/rgMatchCount。本地流式与远端整块返回共用这一份解析。
    auto parseRgLine = [&](const QByteArray& lineData) {
        if (lineData.isEmpty()) return;
        QJsonParseError jerr;
        QJsonDocument doc = QJsonDocument::fromJson(lineData, &jerr);
        if (jerr.error || !doc.isObject()) return;
        QJsonObject obj = doc.object();
        QString type = obj[QStringLiteral("type")].toString();
        if (type != QLatin1String("match") && type != QLatin1String("context")) return;
        QJsonObject data = obj[QStringLiteral("data")].toObject();
        QString p = data[QStringLiteral("path")].toObject()[QStringLiteral("text")].toString();
        int ln = data[QStringLiteral("line_number")].toInt();
        QString txt = data[QStringLiteral("lines")].toObject()[QStringLiteral("text")].toString();
        if (txt.endsWith(QLatin1Char('\n'))) txt.chop(1);
        if (txt.length() > MAX_LINE_LENGTH)
            txt = txt.left(MAX_LINE_LENGTH) + QStringLiteral("...");
        const bool isMatch = type == QLatin1String("match");
        items.append({ p, ln, txt, isMatch });
        if (isMatch) rgMatchCount++;
    };

    // 命中行与上下文行按文档顺序混排；':'=命中，'-'=上下文（grep -C 风格）
    auto formatRgResult = [&](int matchCountArg) -> QString {
        // 先按 (path, line) 排序：翻页与上下文裁剪都依赖这个稳定顺序，三条产出路径
        // （内嵌引擎、rg.exe、C++ 兜底）对此的要求完全一样。
        std::sort(items.begin(), items.end(), [](const GrepLineItem& a, const GrepLineItem& b) {
            if (a.path != b.path) return a.path < b.path;
            return a.line < b.line;
        });

        // ---- files_with_matches：只回文件名，分页作用在**文件**上 ----
        if (filesOnly) {
            QStringList paths;
            for (const auto& it : items)
                if (it.isMatch && !paths.contains(it.path))
                    paths.append(it.path);
            paths.sort();
            const int total = paths.size();
            const QStringList page = paths.mid(offset, headLimit);
            QStringList out;
            out.append(QStringLiteral("找到 %1 个匹配文件%2")
                           .arg(total)
                           .arg(page.isEmpty() ? QString() : QStringLiteral("（显示第 %1-%2 个）")
                                                           .arg(offset + 1).arg(offset + page.size())));
            out += page;
            if (offset + page.size() < total)
                out.append(QStringLiteral("\n（还有 %1 个文件，用 offset=%2 继续）")
                               .arg(total - offset - page.size()).arg(offset + page.size()));
            return out.join('\n');
        }

        // ---- count：按文件汇总命中数，同样按文件分页 ----
        if (countMode) {
            QMap<QString, int> perFile;
            for (const auto& it : items)
                if (it.isMatch) perFile[it.path] += 1;
            const QList<QString> allFiles = perFile.keys();
            const int total = allFiles.size();
            QStringList out;
            out.append(QStringLiteral("找到 %1 个匹配，分布在 %2 个文件%3")
                           .arg(matchCountArg).arg(total)
                           .arg(total > 0 ? QStringLiteral("（显示第 %1-%2 个文件）")
                                                .arg(offset + 1)
                                                .arg(offset + qMin(headLimit, total - offset))
                                          : QString()));
            int emitted = 0;
            for (int i = offset; i < total && emitted < headLimit; ++i, ++emitted)
                out.append(QStringLiteral("%1: %2").arg(allFiles.at(i)).arg(perFile.value(allFiles.at(i))));
            if (offset + emitted < total)
                out.append(QStringLiteral("\n（还有 %1 个文件，用 offset=%2 继续）")
                               .arg(total - offset - emitted).arg(offset + emitted));
            return out.join('\n');
        }

        // ---- content（默认）：命中行 + 上下文行 ----
        // 页码窗口作用在**命中**上；上下文行只在本页命中附近保留，否则翻到第二页
        // 会把上一页的上下文一起带出来，看起来像是重复命中。
        QHash<QString, QList<int>> keptLines;
        int seen = 0;
        for (const auto& it : items) {
            if (!it.isMatch) continue;
            const int idx = seen++;
            if (idx < offset || idx >= offset + headLimit) continue;
            keptLines[it.path].append(it.line);
        }
        const int contextSpan = qMax(contextBefore, contextAfter);
        auto contextKept = [&](const GrepLineItem& it) -> bool {
            const auto k = keptLines.constFind(it.path);
            if (k == keptLines.constEnd()) return false;
            for (int ln : *k) {
                if (ln != it.line && qAbs(ln - it.line) <= contextSpan)
                    return true;
            }
            return false;
        };

        QStringList out;
        QString header = QStringLiteral("找到 %1 个匹配").arg(matchCountArg);
        if (offset > 0 || matchCountArg > offset + headLimit)
            header += QStringLiteral("（显示第 %1-%2 个）")
                          .arg(offset + 1)
                          .arg(offset + qMin(headLimit, qMax(0, matchCountArg - offset)));
        out.append(header);

        QString currentFile;
        for (const auto& it : items) {
            if (it.isMatch) {
                if (!keptLines.contains(it.path) || !keptLines.value(it.path).contains(it.line))
                    continue;
            } else if (!contextKept(it)) {
                continue;
            }
            if (it.path != currentFile) {
                currentFile = it.path;
                out.append(QStringLiteral("\n%1:").arg(it.path));
            }
            out.append(it.isMatch
                ? QStringLiteral("  %1: %2").arg(it.line).arg(it.text)
                : QStringLiteral("  %1- %2").arg(it.line).arg(it.text));
        }
        // 采集是“offset + headLimit”条，采满就说明本页边界到了，但无法判断后面
        // 到底还有没有 —— 提示语按“可能还有”写，模型用 offset 翻一次就能确定。
        if (matchCountArg >= offset + headLimit && offset + headLimit > 0)
            out.append(QStringLiteral("\n（本页已满，可能还有更多结果，用 offset=%1 继续）")
                           .arg(offset + headLimit));
        return out.join('\n');
    };

    // ---- 远端工程：把同一个 rg 查询送到对端执行 ----
    if (root.remote) {
        // 远端不走 C++ 兜底遍历：那要对每个候选文件走一次 SFTP open+read+stat，
        // 跨机房能跑几十分钟。没有 rg 就明确报错，让模型改用 read/list。
        QString rgErr;
        const QString remoteRg = remoteRipgrepPath(root, &rgErr);
        if (remoteRg.isEmpty()) {
            errorOut = rgErr.isEmpty()
                ? QStringLiteral("ripgrep (rg) is not installed on %1; grep is unavailable on remote projects")
                      .arg(root.remote->endpointId())
                : rgErr;
            return {};
        }
        if (!fsStat(root.remote, filepath).exists) {
            errorOut = QStringLiteral("Path not found: %1").arg(filepath);
            return {};
        }

        QStringList rgArgs = {
            QStringLiteral("--no-config"), QStringLiteral("--json"),
            QStringLiteral("--no-messages"), QStringLiteral("--glob=!.git/*"),
            QStringLiteral("--max-depth=%1").arg(MAX_GREP_DEPTH),
            QStringLiteral("--max-count=%1").arg(collectLimit)
        };
        if (ignoreCase) rgArgs << QStringLiteral("-i");
        if (contextBefore > 0 && contextBefore == contextAfter)
            rgArgs << QStringLiteral("-C%1").arg(contextBefore);
        else {
            if (contextBefore > 0) rgArgs << QStringLiteral("-B%1").arg(contextBefore);
            if (contextAfter > 0) rgArgs << QStringLiteral("-A%1").arg(contextAfter);
        }
        if (!includeFilter.isEmpty()) {
            QString inc = includeFilter;
            if (inc.contains(QLatin1Char('/')) && !inc.startsWith(QStringLiteral("**/")))
                inc = QStringLiteral("**/") + inc;
            rgArgs << QStringLiteral("--glob=%1").arg(inc);
        }
        for (const QString& g : rgExcludeGlobs(excludeArg))
            rgArgs << QStringLiteral("--glob=!%1").arg(g);
        if (!typeFilter.isEmpty())
            rgArgs << QStringLiteral("--type=%1").arg(typeFilter);
        if (multiline) {
            // -U 让 pattern 里的 \n 生效；--multiline-dotall 才让 `.` 也跨行。
            // 两个一起给 = 模型说的"多行搜索"的直觉语义，仅给 -U 时 foo.*bar 仍然匹配不到。
            rgArgs << QStringLiteral("-U") << QStringLiteral("--multiline-dotall");
        }
        rgArgs << QStringLiteral("--") << pattern << filepath;

        QString cmdline = shQuote(remoteRg);
        for (const QString& a : rgArgs)
            cmdline += QLatin1Char(' ') + shQuote(a);

        const RemoteExecOutput r = root.remote->exec(cmdline, root.dir, kRemoteSearchTimeoutMs);
        if (!r.transportOk) { errorOut = r.error; return {}; }
        if (r.exitCode == 2) {   // rg 用法/参数错误：把 stderr 原样回给模型
            errorOut = QString::fromUtf8(r.stdErr).trimmed();
            return {};
        }
        const QList<QByteArray> lines = r.stdOut.split('\n');
        for (const QByteArray& l : lines)
            parseRgLine(l);
        return formatRgResult(rgMatchCount);
    }

    // ---- 内嵌引擎优先 ----
    // 不启子进程，逐条命中与 rg.exe 的 --json 输出做过全量 diff（2608 条命中 0 差异）。
    // 返回码 1 = pattern/glob 本身非法，是确定性失败，直接把错误回给模型；
    // 返回码 2 = 引擎内部问题，落回下面的 rg.exe 路径 —— 任何机器上都不会退化。
    // 远端工程不进这条分支：那边只有对端的 rg 可用，走 SFTP 拉文件反而更慢。
#ifdef MV_EMBEDDED_RG
    if (!root.remote && rg_engine_available() == 1) {
        const QFileInfo embeddedFi(filepath);
        if (embeddedFi.exists()) {
            QList<QByteArray> incStore;
            QList<QByteArray> excStore;
            if (!includeFilter.isEmpty()) {
                // 与 rg 路径同一套归一：绝对搜索根下含目录前缀的过滤模式要补 "**/"
                QString inc = QDir::fromNativeSeparators(includeFilter);
                if (inc.contains(QLatin1Char('/')) && !inc.startsWith(QStringLiteral("**/")))
                    inc = QStringLiteral("**/") + inc;
                incStore.append(inc.toUtf8());
            }
            for (const QString& g : rgExcludeGlobs(excludeArg))
                excStore.append(g.toUtf8());

            QList<const char*> incPtrs;
            incPtrs.reserve(incStore.size());
            for (const QByteArray& b : incStore)
                incPtrs.append(b.constData());
            QList<const char*> excPtrs;
            excPtrs.reserve(excStore.size());
            for (const QByteArray& b : excStore)
                excPtrs.append(b.constData());

            const QByteArray rootUtf8 = embeddedFi.absoluteFilePath().toUtf8();
            const QByteArray patternUtf8 = pattern.toUtf8();
            const QByteArray typeUtf8 = typeFilter.toUtf8();

            RgSearchOptions opt{};
            opt.root = rootUtf8.constData();
            opt.pattern = patternUtf8.constData();
            opt.include_globs = incPtrs.isEmpty() ? nullptr : incPtrs.constData();
            opt.include_count = static_cast<size_t>(incPtrs.size());
            opt.exclude_globs = excPtrs.isEmpty() ? nullptr : excPtrs.constData();
            opt.exclude_count = static_cast<size_t>(excPtrs.size());
            opt.ignore_case = ignoreCase ? 1 : 0;
            opt.context_before = contextBefore;
            opt.context_after = contextAfter;
            opt.max_results = collectLimit;
            opt.max_depth = MAX_GREP_DEPTH;
            // files/count 模式按“文件数”截断：只按命中数截断的话，前 250 条命中
            // 全挤在一个文件里时，文件清单会严重偏少
            opt.max_files = (filesOnly || countMode) ? offset + headLimit : 0;
            opt.file_type = typeUtf8.constData();
            opt.multiline = multiline ? 1 : 0;

            EmbeddedRgSink sink{ &items, &rgMatchCount };
            char* embErrRaw = nullptr;
            const int rc = rg_search(&opt, &sink, embeddedRgEmit, nullptr, &embErrRaw);
            const QString embErr = embErrRaw ? QString::fromUtf8(embErrRaw) : QString();
            if (embErrRaw)
                rg_free_string(embErrRaw);

            if (rc == 0)
                return formatRgResult(rgMatchCount);
            if (rc == 1) {
                errorOut = embErr.isEmpty()
                    ? QStringLiteral("Invalid regex pattern: %1").arg(pattern)
                    : embErr;
                return {};
            }
            // rc == 2：引擎自身不可用，清干净再交给 rg.exe
            items.clear();
            rgMatchCount = 0;
        }
    }
#endif

    // ---- try ripgrep first ----
    QString rgPath;
    {
        QMutexLocker lock(&_rgPathMutex);  // 修复 BUG-18：worker 并发 lazy 初始化
        if (_rgPath.isEmpty())
            _rgPath = findRipgrepExecutable();
        rgPath = _rgPath;
    }
    if (!rgPath.isEmpty()) {
        QFileInfo rgFi(filepath);
        if (rgFi.exists()) {
            QString searchTarget = rgFi.isDir() || rgFi.isFile() ? rgFi.absoluteFilePath() : filepath;
            // 注意：切勿添加 --no-ignore —— ripgrep 默认遵循 .gitignore/.ignore/.rgignore
            //（与 opencode/codex 一致），这是避免扫进 train_env/venv/node_modules 等
            // 大目录的关键防线之一。C++ fallback（rg 不可用时）已在 walkSearchTree 复刻同一语义。
            QStringList rgArgs = {
                QStringLiteral("--no-config"), QStringLiteral("--json"),
                QStringLiteral("--no-messages"), QStringLiteral("--glob=!.git/*"),
                QStringLiteral("--max-depth=%1").arg(MAX_GREP_DEPTH),
                QStringLiteral("--max-count=%1").arg(collectLimit)
            };
            if (ignoreCase) rgArgs << QStringLiteral("-i");
            if (contextBefore > 0 && contextBefore == contextAfter)
            rgArgs << QStringLiteral("-C%1").arg(contextBefore);
        else {
            if (contextBefore > 0) rgArgs << QStringLiteral("-B%1").arg(contextBefore);
            if (contextAfter > 0) rgArgs << QStringLiteral("-A%1").arg(contextAfter);
        }
            // 注意：不能加 -l/--files-with-matches——它会覆盖 --json，使输出变成纯路径行，
            // 下面的 JSON 解析器将全部丢弃。filesOnly 靠解析 match 行收集 path 去重实现。
            if (!includeFilter.isEmpty()) {
                // 同 glob：绝对搜索根下含目录前缀的过滤模式需加 "**/" 前缀才能命中
                QString inc = QDir::fromNativeSeparators(includeFilter);
                if (inc.contains(QLatin1Char('/')) && !inc.startsWith(QStringLiteral("**/")))
                    inc = QStringLiteral("**/") + inc;
                rgArgs << QStringLiteral("--glob=%1").arg(inc);
            }
            for (const QString& g : rgExcludeGlobs(excludeArg))
                rgArgs << QStringLiteral("--glob=!%1").arg(g);
            if (!typeFilter.isEmpty())
                rgArgs << QStringLiteral("--type=%1").arg(typeFilter);
            if (multiline) {
                rgArgs << QStringLiteral("-U") << QStringLiteral("--multiline-dotall");
            }
            rgArgs << QStringLiteral("--") << pattern << searchTarget;

            QProcess proc;
            proc.setProcessChannelMode(QProcess::SeparateChannels);
            proc.start(rgPath, rgArgs);
            if (proc.waitForStarted(5000)) {
                QByteArray buf;

                // Read stdout with early termination
                while (rgMatchCount < collectLimit &&
                       (proc.waitForReadyRead(30000) || proc.state() == QProcess::Running)) {
                    buf.append(proc.readAllStandardOutput());
                    int nl;
                    while ((nl = buf.indexOf('\n')) >= 0 && rgMatchCount < collectLimit) {
                        QByteArray lineData = buf.left(nl);
                        buf.remove(0, nl + 1);
                        parseRgLine(lineData);
                    }
                }
                if (rgMatchCount >= collectLimit)
                    proc.kill();
                proc.waitForFinished(5000);

                int exitCode = proc.exitCode();
                if (exitCode == 2) {
                    errorOut = QString::fromUtf8(proc.readAllStandardError());
                    return {};
                }
                return formatRgResult(rgMatchCount);
            }
        }
        { QMutexLocker lock(&_rgPathMutex); _rgPath.clear(); }  // 修复 BUG-18：ripgrep 不可用清缓存
    }
    // ---- ripgrep unavailable, fall back to C++ ----

    QRegularExpression regex(pattern, ignoreCase ? QRegularExpression::CaseInsensitiveOption
                                                 : QRegularExpression::NoPatternOption);
    if (!regex.isValid()) { errorOut = QStringLiteral("Invalid regex pattern: %1").arg(regex.errorString()); return {}; }

    // Pre-compile include filter regex ONCE (was compiling per-file in the old code)
    QRegularExpression includeRe;
    if (!includeFilter.isEmpty()) {
        // Manual brace expansion: Qt 6.9.1 wildcardToRegularExpression does not handle {a,b} correctly
        QString includePattern;
        if (includeFilter.contains('{') && includeFilter.contains('}')) {
            static const QRegularExpression braceRe("\\{([^}]+)\\}");
            QRegularExpressionMatch bm = braceRe.match(includeFilter);
            if (bm.hasMatch()) {
                QStringList alts = bm.captured(1).split(',', Qt::SkipEmptyParts);
                QStringList parts;
                for (const auto& alt : alts) {
                    QString expanded = includeFilter;
                    expanded.replace(braceRe, alt.trimmed());
                    parts.append(QRegularExpression::wildcardToRegularExpression(expanded));
                }
                includePattern = parts.join('|');
            }
        }
        if (includePattern.isEmpty())
            includePattern = QRegularExpression::wildcardToRegularExpression(includeFilter);
        includeRe = QRegularExpression(includePattern, QRegularExpression::CaseInsensitiveOption);
        if (!includeRe.isValid()) {
            errorOut = QStringLiteral("Invalid include filter: %1").arg(includeRe.errorString());
            return {};
        }
    }

    struct Match { QString path; int line; QString text; bool isMatch; };
    QList<Match> matches;
    QMutex matchesMutex;
    QAtomicInt matchCount{0};

    auto displayText = [](const QString& s) {
        return s.length() > MAX_LINE_LENGTH ? s.left(MAX_LINE_LENGTH) + QLatin1String("...") : s;
    };

    // Worker: search a single file and return matches
    auto searchFile = [&](const QString& filePath) -> QList<Match> {
        QList<Match> localMatches;
        QFile f(filePath);
        if (!f.open(QIODevice::ReadOnly)) return localMatches;
        qint64 fileSize = f.size();
        if (fileSize == 0) { f.close(); return localMatches; }

        // Fast path: read entire file at once for files under 2MB
        if (fileSize < MAX_FILE_SIZE_FOR_FAST_READ) {
            QByteArray raw = f.readAll();
            f.close();
            QString content = QString::fromUtf8(raw);
            // Fallback: if UTF-8 decoding produced replacement chars, try Latin-1
            if (content.contains(QChar(0xFFFD))) {
                content = QString::fromLatin1(raw);
            }
            QStringList lines = content.split('\n');
            if (contextLines > 0) {
                // grep -C 风格：命中行 ':'，上下文行 '-'；重叠的上下文只输出一次
                QVector<char> hit(lines.size(), 0);
                for (int i = 0; i < lines.size(); ++i)
                    if (regex.match(lines[i]).hasMatch()) hit[i] = 1;
                int lastPrinted = -1;
                for (int i = 0; i < lines.size(); ++i) {
                    if (!hit[i]) continue;
                    int start = qMax(0, i - contextLines);
                    int end = qMin(lines.size() - 1, i + contextLines);
                    for (int j = qMax(start, lastPrinted + 1); j <= end; ++j)
                        localMatches.append({filePath, j + 1, displayText(lines[j]), hit[j] != 0});
                    lastPrinted = end;
                    if (filesOnly) break;
                }
            } else {
                for (int i = 0; i < lines.size(); ++i) {
                    if (!regex.match(lines[i]).hasMatch()) continue;
                    localMatches.append({filePath, i + 1, filesOnly ? QString() : displayText(lines[i]), true});
                    if (filesOnly) break;
                }
            }
        } else {
            // Large file: stream line-by-line (QTextStream defaults to UTF-8 in Qt 6)
            QTextStream in(&f);
            int lineNum = 0;
            if (contextLines > 0) {
                // 流式 grep -C：窗口保留前 N 行；lastPrintedAfter 避免重叠输出
                QStringList window;
                QVector<int> windowNos;
                int lastPrintedAfter = 0;
                while (!in.atEnd()) {
                    QString line = in.readLine();
                    lineNum++;
                    if (regex.match(line).hasMatch()) {
                        int start = qMax(0, lineNum - contextLines);
                        for (int k = 0; k < window.size(); ++k) {
                            int ln = windowNos[k];
                            if (ln >= start && ln > lastPrintedAfter)
                                localMatches.append({filePath, ln, displayText(window[k]), false});
                        }
                        localMatches.append({filePath, lineNum, displayText(line), true});
                        int after = 0;
                        while (after < contextLines && !in.atEnd()) {
                            after++;
                            QString ctx = in.readLine();
                            const bool ctxHit = regex.match(ctx).hasMatch();
                            // 上下文区间内的命中行仍标记为命中（':'）；已知简化：
                            // 该命中行不再递归展开它自己的后续上下文（回退路径，少见场景）
                            localMatches.append({filePath, lineNum + after, displayText(ctx), ctxHit});
                        }
                        lastPrintedAfter = lineNum + after;
                        if (filesOnly) break;
                    } else {
                        window.append(line);
                        windowNos.append(lineNum);
                        if (window.size() > contextLines) {
                            window.removeFirst();
                            windowNos.removeFirst();
                        }
                    }
                }
            } else {
                while (!in.atEnd()) {
                    QString line = in.readLine();
                    lineNum++;
                    if (!regex.match(line).hasMatch()) continue;
                    localMatches.append({filePath, lineNum, filesOnly ? QString() : displayText(line), true});
                    if (filesOnly) break;
                }
            }
            f.close();
        }
        return localMatches;
    };

    // Phase 1: collect all candidate files (fast, single-threaded walk)
    QStringList candidateFiles;
    const QList<ExcludeRule> excludeRules = parseExcludeRules(excludeArg);
    QFileInfo fi(filepath);
    if (fi.isFile()) {
        candidateFiles.append(filepath);
    } else if (fi.isDir()) {
        // 通用 walker：应用 IGNORED_DIR_NAMES + .gitignore/.ignore 目录裁剪 + 深度限制
        QList<GitIgnoreFile> ignores;
        collectGitIgnoreFiles(filepath, &ignores);
        sortGitIgnoreFiles(&ignores);
        QList<SearchCandidate> cands;
        walkSearchTree(filepath, MAX_GREP_DEPTH, &ignores, 5000,
            [&](const SearchCandidate& c) {
                const QString fileName = c.absPath.section(QLatin1Char('/'), -1);
                // Skip by extension (fast pre-filter)
                if (hasIgnoredExtension(fileName)) return false;
                // Include filter
                if (!includeFilter.isEmpty() && !includeRe.match(fileName).hasMatch()) return false;
                // Exclude filter（目录名整树 / 文件名通配 / 相对路径模式）
                if (!excludeRules.isEmpty() && pathExcluded(excludeRules, c.relPath)) return false;
                // Binary file check (reads first 4KB — more expensive, do last)
                if (fileName.contains('.') && !fileName.endsWith(QLatin1String(".cpp")) &&
                    !fileName.endsWith(QLatin1String(".h")) && !fileName.endsWith(QLatin1String(".hpp")) &&
                    !fileName.endsWith(QLatin1String(".c")) && !fileName.endsWith(QLatin1String(".ts")) &&
                    !fileName.endsWith(QLatin1String(".tsx")) && !fileName.endsWith(QLatin1String(".js")) &&
                    !fileName.endsWith(QLatin1String(".jsx")) && !fileName.endsWith(QLatin1String(".py")) &&
                    !fileName.endsWith(QLatin1String(".txt")) && !fileName.endsWith(QLatin1String(".md")) &&
                    !fileName.endsWith(QLatin1String(".json")) && !fileName.endsWith(QLatin1String(".xml")) &&
                    !fileName.endsWith(QLatin1String(".yaml")) && !fileName.endsWith(QLatin1String(".yml")) &&
                    !fileName.endsWith(QLatin1String(".css")) && !fileName.endsWith(QLatin1String(".html")) &&
                    !fileName.endsWith(QLatin1String(".vue")) && !fileName.endsWith(QLatin1String(".svelte")) &&
                    !fileName.endsWith(QLatin1String(".cmake")) && !fileName.endsWith(QLatin1String(".pro")) &&
                    !fileName.endsWith(QLatin1String(".qml")) && !fileName.endsWith(QLatin1String(".sql")) &&
                    !fileName.endsWith(QLatin1String(".sh")) && !fileName.endsWith(QLatin1String(".bat")) &&
                    !fileName.endsWith(QLatin1String(".ps1")) && !fileName.endsWith(QLatin1String(".rs")) &&
                    !fileName.endsWith(QLatin1String(".go")) && !fileName.endsWith(QLatin1String(".java")) &&
                    !fileName.endsWith(QLatin1String(".kt")) && !fileName.endsWith(QLatin1String(".swift"))) {
                    if (isBinaryFileIn(root, c.absPath)) return false;
                }
                return true;
            },
            &cands);
        for (const auto& c : cands) candidateFiles.append(c.absPath);
    } else {
        errorOut = QStringLiteral("Path not found: %1").arg(filepath);
        return {};
    }

    // Phase 2: search files in parallel using QThreadPool
    if (!candidateFiles.isEmpty()) {
        // Process in batches to avoid excessive thread creation
        int threadCount = qMin(QThread::idealThreadCount(), 16);
        QThreadPool::globalInstance()->setMaxThreadCount(threadCount);

        for (const QString& candidateFile : candidateFiles) {
            if (matchCount.loadRelaxed() >= collectLimit) break;

            QThreadPool::globalInstance()->start([&, candidateFile]() {
                if (matchCount.loadRelaxed() >= collectLimit) {
                    return;
                }

                auto localMatches = searchFile(candidateFile);

                if (!localMatches.isEmpty()) {
                    QMutexLocker locker(&matchesMutex);
                    int remaining = collectLimit - matchCount.loadRelaxed();
                    if (remaining > 0) {
                        // 只截到第 remaining 个命中行（上下文行跟随其命中行保留）
                        int toAdd = 0;
                        int seen = 0;
                        for (const auto& m : localMatches) {
                            if (m.isMatch && ++seen > remaining) break;
                            toAdd++;
                        }
                        for (int i = 0; i < toAdd; i++)
                            matches.append(localMatches[i]);
                        matchCount.fetchAndAddRelaxed(seen);
                    }
                }
            });
        }

        // Wait for all tasks to finish (with timeout)
        QThreadPool::globalInstance()->waitForDone(30000); // 30s timeout
    }

    // Sort results by file path for consistent output
    std::sort(matches.begin(), matches.end(), [](const Match& a, const Match& b) {
        if (a.path != b.path) return a.path < b.path;
        return a.line < b.line;
    });

    // filesOnly: 只列文件路径（去重）
    if (filesOnly) {
        QStringList paths;
        for (const auto& m : matches)
            if (m.isMatch && !paths.contains(m.path))
                paths.append(m.path);
        QStringList out;
        out.append(QStringLiteral("找到 %1 个匹配文件").arg(paths.size()));
        for (const auto& p : paths)
            out.append(p);
        return out.join('\n');
    }

    // Format output (matching opencode grep output format); ':' = match, '-' = context
    int totalMatches = 0;
    for (const auto& m : matches)
        if (m.isMatch) totalMatches++;
    QStringList out;
    out.append(QStringLiteral("找到 %1 个匹配").arg(totalMatches));
    QString currentFile;
    for (const auto& m : matches) {
        if (m.path != currentFile) {
            currentFile = m.path;
            out.append(QStringLiteral("\n%1:").arg(m.path));
        }
        out.append(m.isMatch
            ? QStringLiteral("  %1: %2").arg(m.line).arg(m.text)
            : QStringLiteral("  %1- %2").arg(m.line).arg(m.text));
    }
    if (totalMatches >= collectLimit)
        out.append(QStringLiteral("\n（结果过多，仅显示前 100 个匹配）"));
    return out.join('\n');
}

// ======================================================================
// GLOB — matching opencode `glob` tool (optimized with QDirIterator)
// ======================================================================

QString FileToolEngine::executeGlob(const QJsonObject& args, QString& errorOut)
{
    const ProjectRoot root = projectRoot();
    auto pattern = args["pattern"].toString().trimmed();
    if (pattern.isEmpty()) { errorOut = "pattern is required"; return {}; }
    auto rawPath = args["path"].toString().trimmed();

    // 增强：当未显式给定 path、且 pattern 是「绝对路径 + 目录前缀」时，
    // 自动把 pattern 的目录部分提升为搜索根目录，pattern 只保留末尾的 glob 片段。
    // 这样 "E:/ViMo-Deeplearning/*.exe" 这类直观写法无需再单独传 path。
    if (rawPath.isEmpty()) {
        const QString absPat = QDir::fromNativeSeparators(pattern);
        if (root.remote ? absPat.startsWith(QLatin1Char('/')) : QDir::isAbsolutePath(absPat)) {
            const int sep = qMax(absPat.lastIndexOf(QLatin1Char('/')), absPat.lastIndexOf(QLatin1Char('\\')));
            if (sep > 0) {
                rawPath = absPat.left(sep);
                const QString namePart = absPat.mid(sep + 1);
                // 纯目录（末尾带 / 或仅目录无通配）→ 提升后列整个目录
                pattern = namePart.isEmpty() ? QStringLiteral("**") : namePart;
            }
        }
    }

    QString searchPath = rawPath.isEmpty() ? (root.dir.isEmpty() ? QDir::currentPath() : root.dir)
                                           : resolvePathIn(root, rawPath);
    const QString excludeArg = args["exclude"].toString();

    const RemoteFileInfo sinfo = fsStat(root.remote, searchPath);
    if (!sinfo.exists) {
        errorOut = sinfo.error.isEmpty() ? QStringLiteral("Path not found: %1").arg(searchPath) : sinfo.error;
        return {};
    }
    if (!sinfo.isDir) {
        // 增强：path 误传成文件时，自动改用其父目录作为搜索根。
        // 直接报 "path must be a directory" 会导致弱模型反复重试同一错误调用（死循环）。
        // 远端父目录只能纯字符串取：QFileInfo::absolutePath() 在 Windows 上会把
        // /home/dev/app 当相对路径，拼上本地盘符。
        searchPath = root.remote ? searchPath.section(QLatin1Char('/'), 0, -2)
                                 : QDir::fromNativeSeparators(QFileInfo(searchPath).absolutePath());
    }

    const int limit = 100;

    // Normalize pattern: backslash -> slash; strip the search-root prefix from
    // absolute patterns so the glob stays relative to the search directory.
    QString relPattern = pattern;
    relPattern.replace('\\', '/');
    const bool patternIsAbs = root.remote ? relPattern.startsWith(QLatin1Char('/'))
                                          : QDir::isAbsolutePath(relPattern);
    if (patternIsAbs) {
        const QString sp = QDir::fromNativeSeparators(searchPath);
        if (relPattern.startsWith(sp + QLatin1Char('/'), Qt::CaseInsensitive))
            relPattern = relPattern.mid(sp.size() + 1);
    }

    const bool hasDirComp = relPattern.contains(QLatin1Char('/'));
    // A bare directory pattern (`MV/` or `MV/MVAIChat`) lists everything under it
    if (!hasDirComp) {
        // basename fuzzy-wrap happens later
    } else if (!relPattern.contains('*') && !relPattern.contains('?')) {
        if (!relPattern.endsWith(QLatin1Char('/')))
            relPattern += QLatin1Char('/');
        relPattern += QStringLiteral("**");
    } else if (relPattern.endsWith(QLatin1Char('/'))) {
        relPattern += QStringLiteral("**");
    }

    const QString nameFilter = relPattern.section('/', -1);
    const QString dirPrefix = relPattern.section('/', 0, -2);
    const bool globstar = relPattern.contains(QStringLiteral("**/"));

    // size < 0 means unknown: remote results skip the per-entry stat to avoid one
    // round-trip per hit.
    struct FileInfo { QString path; QDateTime mtime; qint64 size = -1; };

    // 结果统一成形：mtime 倒序 → 截断 → 拼输出。rg 本地/rg 远端/C++ 兜底三条分支共用。
    // 远端不做逐个 stat 取 mtime（每个命中一次 round-trip），排序交给 rg 的
    // --sortr=modified；拿不到 mtime 时保持 rg 自己的输出顺序。
    auto finishGlob = [&](QList<FileInfo> files) -> QString {
        bool anyMtime = false;
        for (const auto& f : files) {
            if (f.mtime.isValid()) { anyMtime = true; break; }
        }
        if (anyMtime) {
            std::sort(files.begin(), files.end(), [](const FileInfo& a, const FileInfo& b) {
                return a.mtime > b.mtime;
            });
        }
        const bool truncated = files.size() > limit;
        if (truncated) files.resize(limit);

        QStringList out;
        if (files.isEmpty())
            out << QStringLiteral("No matching files found");
        else {
            // One line per file: "path<TAB>size<TAB>mtime". This is what makes the
            // shell-listing ban survivable — the model gets size and mtime from a
            // single glob call, so do not revert to a bare path list.
            for (const auto& f : files) {
                QStringList cols;
                cols << f.path;
                cols << (f.size >= 0 ? QString::number(f.size) : QStringLiteral("-"));
                cols << (f.mtime.isValid()
                             ? f.mtime.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))
                             : QStringLiteral("-"));
                out << cols.join(QLatin1Char('\t'));
            }
            if (truncated)
                out << QString() << QStringLiteral("(Showing first %1 results. Use a more specific pattern.)").arg(limit);
        }
        return out.join('\n');
    };

    auto buildGlobRgArgs = [&]() {
        QStringList rgArgs = {
            QStringLiteral("--no-config"), QStringLiteral("--files"),
            QStringLiteral("--glob=!.git/*")
        };
        // Depth budget grows with the pattern's directory prefix; bare basenames
        // without ** stay at the root level (--max-depth=1).
        int maxDepth = MAX_GREP_DEPTH + (hasDirComp ? dirPrefix.count(QLatin1Char('/')) : 0);
        if (!hasDirComp && !globstar)
            maxDepth = 1;
        rgArgs << QStringLiteral("--max-depth=%1").arg(maxDepth);
        // Directory-prefixed patterns filter the full relative path; bare
        // basenames with no wildcard are wrapped for fuzzy match.
        QString globPat = hasDirComp ? relPattern : nameFilter;
        // rg 以绝对路径作为搜索根时，--glob 匹配的是完整路径（含盘符与目录前缀），
        // 相对目录前缀模式（如 "mv_dl_bridge/**/*"）永远匹配不上 → 恒返回空结果。
        // 加 "**/" 前缀改为匹配路径后缀，两种写法都能命中（globset 实测）。
        if (hasDirComp && !globPat.startsWith(QStringLiteral("**/")))
            globPat = QStringLiteral("**/") + globPat;
        if (!globPat.contains('*') && !globPat.contains('?'))
            globPat = QStringLiteral("*") + globPat + QStringLiteral("*");
        rgArgs << QStringLiteral("--glob=%1").arg(globPat);
        for (const QString& g : rgExcludeGlobs(excludeArg))
            rgArgs << QStringLiteral("--glob=!%1").arg(g);
        rgArgs << QStringLiteral("--") << searchPath;
        return rgArgs;
    };

    // ---- 远端工程：同一套 rg 参数在对端跑 ----
    if (root.remote) {
        QString rgErr;
        const QString remoteRg = remoteRipgrepPath(root, &rgErr);
        if (remoteRg.isEmpty()) {
            errorOut = rgErr.isEmpty()
                ? QStringLiteral("ripgrep (rg) is not installed on %1; glob is unavailable on remote projects")
                      .arg(root.remote->endpointId())
                : rgErr;
            return {};
        }
        auto runRemoteRg = [&](bool sorted) {
            QStringList rgArgs = buildGlobRgArgs();
            if (sorted)
                rgArgs.insert(1, QStringLiteral("--sortr=modified"));
            QString cmdline = shQuote(remoteRg);
            for (const QString& a : rgArgs)
                cmdline += QLatin1Char(' ') + shQuote(a);
            return root.remote->exec(cmdline, root.dir, kRemoteSearchTimeoutMs);
        };
        RemoteExecOutput r = runRemoteRg(true);
        // 对端 rg 低于 14.0 不认 --sortr，退回不带排序的那次调用
        if (r.transportOk && r.exitCode == 2)
            r = runRemoteRg(false);
        if (!r.transportOk) { errorOut = r.error; return {}; }
        if (r.exitCode == 2) {
            errorOut = QString::fromUtf8(r.stdErr).trimmed();
            return {};
        }
        QList<FileInfo> files;
        for (const QByteArray& line : r.stdOut.split('\n')) {
            QString p = QString::fromUtf8(line).trimmed();
            if (p.isEmpty()) continue;
            p.replace('\\', '/');
            // size stays -1: stat-ing every remote hit would cost one round-trip each
            files.append({ p, QDateTime(), -1 });
        }
        return finishGlob(files);
    }

    // ---- try ripgrep first ----
    QString rgPath;
    {
        QMutexLocker lock(&_rgPathMutex);  // 修复 BUG-18：worker 并发 lazy 初始化
        if (_rgPath.isEmpty())
            _rgPath = findRipgrepExecutable();
        rgPath = _rgPath;
    }
    if (!rgPath.isEmpty()) {
        QStringList rgArgs = buildGlobRgArgs();

        QProcess proc;
        proc.setProcessChannelMode(QProcess::SeparateChannels);
        proc.start(rgPath, rgArgs);
        if (proc.waitForStarted(5000)) {
            QByteArray allOut;
            while (proc.waitForReadyRead(30000) || proc.state() == QProcess::Running)
                allOut.append(proc.readAllStandardOutput());
            proc.waitForFinished(5000);
            allOut.append(proc.readAllStandardOutput());

            if (proc.exitCode() == 2) {
                errorOut = QString::fromUtf8(proc.readAllStandardError());
                return {};
            }

            QList<FileInfo> files;
            for (const QByteArray& line : allOut.split('\n')) {
                QString p = QString::fromUtf8(line).trimmed();
                if (p.isEmpty()) continue;
                p.replace('\\', '/');
                QFileInfo fi2(p);
                if (fi2.exists())
                    files.append({p, fi2.lastModified(), fi2.size()});
            }
            return finishGlob(files);
        }
        { QMutexLocker lock(&_rgPathMutex); _rgPath.clear(); }  // 修复 BUG-18：ripgrep 不可用清缓存
    }
    // ---- ripgrep unavailable, fall back to C++ ----

    // Directory-prefixed patterns match the full relative path (path-aware
    // regex); bare basenames keep the old filename semantics (with fuzzy wrap).
    QRegularExpression re;
    if (hasDirComp) {
        re = globToPathRegex(relPattern);
    } else {
        QString filt = nameFilter;
        if (!filt.contains('*') && !filt.contains('?'))
            filt = QStringLiteral("*") + filt + QStringLiteral("*");
        re = QRegularExpression(QRegularExpression::wildcardToRegularExpression(filt),
                                QRegularExpression::CaseInsensitiveOption);
    }
    if (!re.isValid()) {
        errorOut = QStringLiteral("Invalid glob pattern: %1").arg(re.errorString());
        return {};
    }

    QList<FileInfo> files;

    // 通用 walker：应用 IGNORED_DIR_NAMES + .gitignore/.ignore 目录裁剪 + 深度限制，
    // 与 rg 分支的 --max-depth 语义保持一致（--max-depth=1 ⇒ 根层=walk 深度 0）。
    QList<GitIgnoreFile> ignores;
    collectGitIgnoreFiles(searchPath, &ignores);
    sortGitIgnoreFiles(&ignores);
    const int wMaxDepth = (!hasDirComp && !globstar)
        ? 0
        : (MAX_GREP_DEPTH + (hasDirComp ? dirPrefix.count(QLatin1Char('/')) : 0));
    QList<SearchCandidate> cands;
    const QList<ExcludeRule> globExcludeRules = parseExcludeRules(excludeArg);
    walkSearchTree(searchPath, wMaxDepth, &ignores, 10000,
        [&](const SearchCandidate& c) {
            // Bare basenames without ** only match files at the root level
            if (!hasDirComp && !globstar) {
                if (c.relPath.contains(QLatin1Char('/'))) return false;
            }
            // Exclude filter（目录名整树 / 文件名通配 / 相对路径模式）
            if (!globExcludeRules.isEmpty() && pathExcluded(globExcludeRules, c.relPath))
                return false;
            const QString matchTarget = hasDirComp ? c.relPath : c.absPath.section(QLatin1Char('/'), -1);
            return re.match(matchTarget).hasMatch();
        },
        &cands);
    for (const auto& c : cands) {
        const QFileInfo gfi(c.absPath);
        files.append({c.absPath, gfi.lastModified(), gfi.size()});
    }
    return finishGlob(files);
}

// ======================================================================
// WEBFETCH — matching opencode `webfetch` tool
// ======================================================================
QString FileToolEngine::executeWebfetch(const QJsonObject& args, QString& errorOut)
{
    auto url = args["url"].toString().trimmed();
    if (url.isEmpty()) { errorOut = "url is required"; return {}; }
    if (!url.startsWith("http://") && !url.startsWith("https://")) {
        errorOut = "URL must start with http:// or https://";
        return {};
    }
    QString format = args["format"].toString().trimmed();
    if (format.isEmpty()) format = "markdown";
    int timeout = args.contains("timeout") ? qMin(args["timeout"].toInt(), 120) : 30;

    QNetworkAccessManager mgr;
    QUrl requestUrl(url);
    QNetworkRequest req(requestUrl);
    req.setRawHeader("User-Agent",
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
        "KHTML, like Gecko) Chrome/143.0.0.0 Safari/537.36");
    QString accept;
    if (format == "html") accept = "text/html,application/xhtml+xml,application/xml;q=0.9,*/*;q=0.8";
    else if (format == "text") accept = "text/plain;q=1.0,text/markdown;q=0.9,text/html;q=0.8,*/*;q=0.1";
    else accept = "text/markdown;q=1.0,text/x-markdown;q=0.9,text/plain;q=0.8,text/html;q=0.7,*/*;q=0.1";
    req.setRawHeader("Accept", accept.toUtf8());

    QNetworkReply* reply = mgr.get(req);
    QEventLoop loop;
    QTimer::singleShot(timeout * 1000, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    if (!reply->isFinished() || reply->error() == QNetworkReply::OperationCanceledError) {
        reply->abort(); reply->deleteLater();
        errorOut = "Request timed out"; return {};
    }
    if (reply->error() != QNetworkReply::NoError) {
        QString err = reply->errorString();
        reply->deleteLater();
        errorOut = QStringLiteral("Request failed: %1").arg(err); return {};
    }

    QByteArray data = reply->readAll();
    QString contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
    reply->deleteLater();

    if (data.size() > 5 * 1024 * 1024) {
        errorOut = "Response too large (exceeds 5MB limit)"; return {};
    }

    // 图片：返回 base64 data URI
    if (contentType.contains("image/")) {
        return QStringLiteral("data:%1;base64,%2").arg(contentType).arg(QString::fromLatin1(data.toBase64()));
    }

    QString content = QString::fromUtf8(data);
    if (format == "html") return content;

    // HTML → Markdown / Plain text 转换
    bool isHtml = contentType.contains("text/html") || content.trimmed().startsWith("<!");
    if (isHtml) {
        if (format == "markdown") {
            // 简易 HTML → Markdown：去除标签
            QString md = content;
            md.remove(QRegularExpression("<script[^>]*>[\\s\\S]*?</script>", QRegularExpression::CaseInsensitiveOption));
            md.remove(QRegularExpression("<style[^>]*>[\\s\\S]*?</style>", QRegularExpression::CaseInsensitiveOption));
            md.remove(QRegularExpression("<[^>]+>"));
            md = md.trimmed().replace(QRegularExpression("\n{3,}"), "\n\n");
            return md;
        } else {
            // text 格式：去除所有标签
            QString text = content;
            text.remove(QRegularExpression("<script[^>]*>[\\s\\S]*?</script>", QRegularExpression::CaseInsensitiveOption));
            text.remove(QRegularExpression("<style[^>]*>[\\s\\S]*?</style>", QRegularExpression::CaseInsensitiveOption));
            text.remove(QRegularExpression("<[^>]+>"));
            return text.trimmed();
        }
    }
    return content;
}

// ======================================================================
// WEBSEARCH — MCP JSON-RPC over HTTP (Exa / Parallel providers)
// ======================================================================
QString FileToolEngine::executeWebsearch(const QJsonObject& args, QString& errorOut)
{
    QString query = args["query"].toString().trimmed();
    if (query.isEmpty()) { errorOut = "query is required"; return {}; }

    int numResults = args.contains("numResults") ? args["numResults"].toInt() : 8;
    if (numResults <= 0) numResults = 8;
    if (numResults > 20) numResults = 20;

    QString type = args.contains("type") ? args["type"].toString() : QStringLiteral("auto");

    // 配置来源：前端下发的 _webSearchConfig 优先，空字段回退到系统环境变量（向后兼容）。
    WebSearchConfig wsc;
    {
        QMutexLocker lock(&_webSearchMutex);
        wsc = _webSearchConfig;
    }
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    QString provider = wsc.provider.trimmed().toLower();
    if (provider.isEmpty()) provider = env.value(QStringLiteral("MV_WEBSEARCH_PROVIDER")).toLower();
    QString exaKey = wsc.exaKey.trimmed();
    if (exaKey.isEmpty()) exaKey = env.value(QStringLiteral("EXA_API_KEY"));
    QString parallelKey = wsc.parallelKey.trimmed();
    if (parallelKey.isEmpty()) parallelKey = env.value(QStringLiteral("PARALLEL_API_KEY"));
    QString deepseekKey = wsc.deepseekKey.trimmed();
    if (deepseekKey.isEmpty()) deepseekKey = env.value(QStringLiteral("DEEPSEEK_API_KEY"));

    // DeepSeek 优先：配置了 DeepSeek key 且未显式指定 exa/parallel 时，走 DeepSeek 原生 web_search
    if (!deepseekKey.isEmpty() && provider != QStringLiteral("exa") && provider != QStringLiteral("parallel"))
        return executeWebsearchDeepseek(args, errorOut);

    QString mcpUrl;
    QString mcpToolName;
    QJsonObject mcpArgs;
    QList<QPair<QByteArray, QByteArray>> extraHeaders;

    if (provider == QStringLiteral("parallel") ||
        (provider.isEmpty() && !parallelKey.isEmpty() && exaKey.isEmpty())) {
        mcpUrl = QStringLiteral("https://search.parallel.ai/mcp");
        mcpToolName = QStringLiteral("web_search");
        mcpArgs = QJsonObject{
            {"objective", query},
            {"search_queries", QJsonArray{query}},
        };
        if (!parallelKey.isEmpty()) {
            extraHeaders.append(qMakePair(QByteArray("Authorization"), QStringLiteral("Bearer %1").arg(parallelKey).toUtf8()));
            extraHeaders.append(qMakePair(QByteArray("User-Agent"), QByteArray("MVisionFlow/1.0")));
        }
    } else {
        if (!exaKey.isEmpty())
            mcpUrl = QStringLiteral("https://mcp.exa.ai/mcp?exaApiKey=%1").arg(exaKey);
        else
            mcpUrl = QStringLiteral("https://mcp.exa.ai/mcp");
        mcpToolName = QStringLiteral("web_search_exa");
        mcpArgs = QJsonObject{
            {"query", query},
            {"type", type},
            {"numResults", numResults},
            {"livecrawl", QStringLiteral("fallback")},
        };
    }

    QJsonObject jsonRpcRequest;
    jsonRpcRequest["jsonrpc"] = QStringLiteral("2.0");
    jsonRpcRequest["id"] = 1;
    jsonRpcRequest["method"] = QStringLiteral("tools/call");
    QJsonObject params;
    params["name"] = mcpToolName;
    params["arguments"] = mcpArgs;
    jsonRpcRequest["params"] = params;

    QByteArray requestBody = QJsonDocument(jsonRpcRequest).toJson(QJsonDocument::Compact);

    QNetworkAccessManager mgr;
    QUrl requestUrl(mcpUrl);
    QNetworkRequest req(requestUrl);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("Accept", "application/json, text/event-stream");
    req.setRawHeader("User-Agent", "MVisionFlow/1.0");
    for (const auto& [key, value] : extraHeaders)
        req.setRawHeader(key, value);

    QNetworkReply* reply = mgr.post(req, requestBody);
    QEventLoop loop;
    QTimer::singleShot(25000, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    if (!reply->isFinished() || reply->error() == QNetworkReply::OperationCanceledError) {
        reply->abort(); reply->deleteLater();
        errorOut = "Web search request timed out (25s)";
        return {};
    }
    if (reply->error() != QNetworkReply::NoError) {
        QString err = reply->errorString();
        reply->deleteLater();
        errorOut = QStringLiteral("Web search request failed: %1").arg(err);
        return {};
    }

    QByteArray data = reply->readAll();
    reply->deleteLater();

    QJsonParseError parseErr;
    QJsonDocument doc = QJsonDocument::fromJson(data, &parseErr);
    if (doc.isNull()) {
        QString textData;
        for (const QByteArray& line : data.split('\n')) {
            // NOTE: the space after the SSE colon is optional ("data:{...}" and
            // "data: {...}" are both valid), so match the field name only.
            if (line.startsWith("data:")) {
                QByteArray jsonPart = line.mid(5).trimmed();
                if (jsonPart.isEmpty() || jsonPart == "[DONE]") continue;
                QJsonDocument sseDoc = QJsonDocument::fromJson(jsonPart);
                if (!sseDoc.isNull()) {
                    QJsonObject obj = sseDoc.object();
                    if (obj.contains("result")) {
                        QJsonArray content = obj["result"].toObject()["content"].toArray();
                        for (const auto& item : content) {
                            if (item.toObject()["type"].toString() == "text") {
                                textData += item.toObject()["text"].toString();
                            }
                        }
                    }
                }
            }
        }
        if (!textData.isEmpty()) return textData;
        errorOut = QStringLiteral("Failed to parse web search response: %1").arg(parseErr.errorString());
        return {};
    }

    QJsonObject root = doc.object();
    if (root.contains("result")) {
        QJsonArray content = root["result"].toObject()["content"].toArray();
        QStringList texts;
        for (const auto& item : content) {
            if (item.toObject()["type"].toString() == "text") {
                texts.append(item.toObject()["text"].toString());
            }
        }
        if (!texts.isEmpty()) return texts.join(QStringLiteral("\n\n"));
    }

    if (root.contains("error")) {
        errorOut = QStringLiteral("Web search API error: %1").arg(
            QJsonDocument(root["error"].toObject()).toJson(QJsonDocument::Compact));
        return {};
    }

    errorOut = "No search results found. Please try a different query.";
    return {};
}

// ======================================================================
// WEBSEARCH (DeepSeek) — DeepSeek Search API (/v1/tools/search)
// https://api-docs.deepseek.com/zh-cn/guides/search/
// ======================================================================

QString FileToolEngine::executeWebsearchDeepseek(const QJsonObject& args, QString& errorOut)
{
    QString query = args["query"].toString().trimmed();
    if (query.isEmpty()) { errorOut = "query is required"; return {}; }

    WebSearchConfig wsc;
    {
        QMutexLocker lock(&_webSearchMutex);
        wsc = _webSearchConfig;
    }
    QString key = wsc.deepseekKey.trimmed();
    if (key.isEmpty()) key = QProcessEnvironment::systemEnvironment().value(QStringLiteral("DEEPSEEK_API_KEY"));
    if (key.isEmpty()) { errorOut = "DeepSeek web search requires DEEPSEEK_API_KEY"; return {}; }

    QString baseUrl = wsc.deepseekBaseUrl.trimmed();
    if (baseUrl.isEmpty()) baseUrl = QStringLiteral("https://api.deepseek.com");
    while (baseUrl.endsWith(QLatin1Char('/'))) baseUrl.chop(1);

    int count = args.contains("numResults") ? args["numResults"].toInt() : 8;
    count = qBound(1, count, 50);

    QJsonObject payload;
    payload[QStringLiteral("query")] = query;
    payload[QStringLiteral("count")] = count;
    // 默认只要 summary（600~800 字，适合模型阅读）；正文交给 webfetch 按需抓取，
    // 避免 8~50 条网页正文把上下文撑爆。
    payload[QStringLiteral("need_content")] = false;

    QNetworkAccessManager mgr;
    QNetworkRequest req{QUrl(baseUrl + QStringLiteral("/v1/tools/search"))};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Accept", "application/json");
    req.setRawHeader("User-Agent", "MVisionFlow/1.0");
    req.setRawHeader("Authorization", "Bearer " + key.toUtf8());

    QNetworkReply* reply = mgr.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    QEventLoop loop;
    QTimer::singleShot(30000, &loop, &QEventLoop::quit);
    QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();

    if (!reply->isFinished() || reply->error() == QNetworkReply::OperationCanceledError) {
        reply->abort(); reply->deleteLater();
        errorOut = "DeepSeek web search timed out (30s)";
        return {};
    }
    // 错误诊断：HTTP 状态码 + 完整响应体（错误为 OpenAI 兼容格式）
    const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray rawBody = reply->readAll();
    if (reply->error() != QNetworkReply::NoError) {
        QString detail = QString::fromUtf8(rawBody).left(800);
        const QString apiMsg = QJsonDocument::fromJson(rawBody).object()
                                   [QStringLiteral("error")].toObject()
                                   [QStringLiteral("message")].toString().trimmed();
        if (!apiMsg.isEmpty()) detail = apiMsg;
        const QString err = reply->errorString();
        reply->deleteLater();
        errorOut = QStringLiteral("DeepSeek web search failed [HTTP %1]: %2 — %3")
                       .arg(statusCode).arg(err, detail);
        return {};
    }
    reply->deleteLater();

    QJsonParseError perr;
    const QJsonDocument doc = QJsonDocument::fromJson(rawBody, &perr);
    if (doc.isNull()) { errorOut = QStringLiteral("DeepSeek web search bad response: %1").arg(perr.errorString()); return {}; }
    const QJsonObject root = doc.object();
    if (root[QStringLiteral("error")].isObject()) {
        QJsonObject errObj = root[QStringLiteral("error")].toObject();
        QString msg = errObj[QStringLiteral("message")].toString().trimmed();
        if (msg.isEmpty()) msg = QString::fromUtf8(QJsonDocument(errObj).toJson(QJsonDocument::Compact));
        errorOut = QStringLiteral("DeepSeek web search error [HTTP %1]: %2").arg(statusCode).arg(msg);
        return {};
    }

    const QJsonArray results = root[QStringLiteral("results")].toArray();
    if (results.isEmpty()) { errorOut = "No search results found. Please try a different query."; return {}; }

    QStringList blocks;
    int index = 0;
    for (const auto& value : results) {
        const QJsonObject r = value.toObject();
        const QString title = r[QStringLiteral("title")].toString().trimmed();
        const QString url = r[QStringLiteral("url")].toString().trimmed();
        QString summary = r[QStringLiteral("summary")].toString().trimmed();
        if (summary.isEmpty()) summary = r[QStringLiteral("snippet")].toString().trimmed();
        const QString site = r[QStringLiteral("site_name")].toString().trimmed();
        const QString date = r[QStringLiteral("date")].toString().trimmed();

        QString block = QStringLiteral("%1. %2").arg(++index).arg(title.isEmpty() ? url : title);
        QStringList meta;
        if (!url.isEmpty()) meta << url;
        if (!site.isEmpty()) meta << site;
        if (!date.isEmpty()) meta << date.left(10);
        if (!meta.isEmpty()) block += QStringLiteral("\n   ") + meta.join(QStringLiteral(" | "));
        if (!summary.isEmpty()) block += QStringLiteral("\n   ") + summary;
        blocks.append(block);
    }
    return blocks.join(QStringLiteral("\n\n"));
}

// ======================================================================
// APPLY_PATCH — matching opencode `apply_patch` tool
// ======================================================================
struct PatchChunk {
    QStringList oldLines;
    QStringList newLines;
    QString changeContext;
    bool isEndOfFile = false;
};

static QVector<PatchChunk> parsePatchChunks(const QStringList& lines, int startIdx) {
    QVector<PatchChunk> chunks;
    int i = startIdx;
    // *** End of File 以 *** 开头但属于 chunk 内容，不能当作 section 分隔符
    while (i < lines.size() && (!lines[i].startsWith("***") || lines[i] == "*** End of File")) {
        if (lines[i].startsWith("@@")) {
            QString contextLine = lines[i].mid(2).trimmed();
            i++;
            QStringList oldLines, newLines;
            bool isEndOfFile = false;
            while (i < lines.size() && !lines[i].startsWith("@@") &&
                   (!lines[i].startsWith("***") || lines[i] == "*** End of File")) {
                const QString& changeLine = lines[i];
                if (changeLine == "*** End of File") {
                    isEndOfFile = true;
                    i++;
                    break;
                }
                if (changeLine.startsWith(" ")) {
                    QString content = changeLine.mid(1);
                    oldLines.append(content);
                    newLines.append(content);
                } else if (changeLine.isEmpty()) {
                    // 裸空行（无前缀）：按 codex 语义视为空上下文行，同时写入 old/new，
                    // 避免空行被静默丢弃导致模式被截短后误配到错误位置
                    oldLines.append(QString());
                    newLines.append(QString());
                } else if (changeLine.startsWith("-")) {
                    oldLines.append(changeLine.mid(1));
                } else if (changeLine.startsWith("+")) {
                    newLines.append(changeLine.mid(1));
                }
                i++;
            }
            PatchChunk chunk;
            chunk.oldLines = oldLines;
            chunk.newLines = newLines;
            chunk.changeContext = contextLine;
            chunk.isEndOfFile = isEndOfFile;
            chunks.append(chunk);
        } else if (lines[i].startsWith(" ") || lines[i].startsWith("+") || lines[i].startsWith("-")) {
            // 隐式 chunk：patch 内容行（+/-/空格）没有 @@ 标记前缀时，
            // 视为单个隐式 chunk，避免内容被静默跳过导致空写
            QStringList oldLines, newLines;
            bool isEndOfFile = false;
            while (i < lines.size() && !lines[i].startsWith("@@") &&
                   (!lines[i].startsWith("***") || lines[i] == "*** End of File")) {
                const QString& changeLine = lines[i];
                if (changeLine == "*** End of File") {
                    isEndOfFile = true;
                    i++;
                    break;
                }
                if (changeLine.startsWith(" ")) {
                    QString content = changeLine.mid(1);
                    oldLines.append(content);
                    newLines.append(content);
                } else if (changeLine.isEmpty()) {
                    // 裸空行（无前缀）：按 codex 语义视为空上下文行，同时写入 old/new，
                    // 避免空行被静默丢弃导致模式被截短后误配到错误位置
                    oldLines.append(QString());
                    newLines.append(QString());
                } else if (changeLine.startsWith("-")) {
                    oldLines.append(changeLine.mid(1));
                } else if (changeLine.startsWith("+")) {
                    newLines.append(changeLine.mid(1));
                }
                i++;
            }
            PatchChunk chunk;
            chunk.oldLines = oldLines;
            chunk.newLines = newLines;
            chunk.changeContext = QString();
            chunk.isEndOfFile = isEndOfFile;
            chunks.append(chunk);
        } else {
            i++;
        }
    }
    return chunks;
}

// Unicode 归并（对齐 codex seek_sequence 的 normalise：弯引号/破折号/各种空格 → ASCII）
static QString normalizeUnicode(const QString& str) {
    QString result = str;
    result.replace(QRegularExpression(QStringLiteral("[\u2018\u2019\u201A\u201B]")), QLatin1String("'"));
    result.replace(QRegularExpression(QStringLiteral("[\u201C\u201D\u201E\u201F]")), QLatin1String("\""));
    result.replace(QRegularExpression(QStringLiteral("[\u2010\u2011\u2012\u2013\u2014\u2015\u2212]")), QLatin1String("-"));
    result.replace(QChar(0x2026), QLatin1String("..."));
    result.replace(QRegularExpression(QStringLiteral("[\u00A0\u2002\u2003\u2004\u2005\u2006\u2007\u2008\u2009\u200A\u202F\u205F\u3000]")), QLatin1String(" "));
    return result;
}

// unified diff 的行号头（如 "@@ -1,3 +1,3 @@"、"@@ -2 +2"）不是文件内容行，
// 不能作为锚点上下文，否则必报 "Failed to find context"（模型常会输出这种头）
static bool isUnifiedHunkHeader(const QString& ctx) {
    static const QRegularExpression re(
        QStringLiteral("^-\\d+(?:,\\d+)?\\s\\+\\d+(?:,\\d+)?(?:\\s@@)?\\s*$"));
    return re.match(ctx).hasMatch();
}

static QString trimEnd(const QString& s) {
    int end = s.length();
    while (end > 0 && s[end - 1].isSpace()) end--;
    return s.left(end);
}

template<typename Comparator>
static int tryMatch(const QStringList& lines, const QStringList& pattern, int startIndex, Comparator compare, bool eof) {
    if (pattern.isEmpty()) return -1;
    if (eof) {
        // EOF 锚定（与 codex seek_sequence 一致）：只尝试文件末尾位置，
        // 匹配失败直接返回 -1，绝不回落全局扫描，防止 hunk 被静默改到文件中间
        int fromEnd = lines.size() - pattern.size();
        if (fromEnd >= startIndex) {
            bool matches = true;
            for (int j = 0; j < pattern.size(); j++) {
                if (!compare(lines[fromEnd + j], pattern[j])) { matches = false; break; }
            }
            if (matches) return fromEnd;
        }
        return -1;
    }
    for (int i = startIndex; i <= lines.size() - pattern.size(); i++) {
        bool matches = true;
        for (int j = 0; j < pattern.size(); j++) {
            if (!compare(lines[i + j], pattern[j])) { matches = false; break; }
        }
        if (matches) return i;
    }
    return -1;
}

static int seekSequence(const QStringList& lines, const QStringList& pattern, int startIndex, bool eof = false) {
    if (pattern.isEmpty()) return -1;
    // Pass 1: exact match
    int found = tryMatch(lines, pattern, startIndex, [](const QString& a, const QString& b) { return a == b; }, eof);
    if (found != -1) return found;
    // Pass 2: rstrip (trailing whitespace only)
    found = tryMatch(lines, pattern, startIndex, [](const QString& a, const QString& b) {
        return trimEnd(a) == trimEnd(b);
    }, eof);
    if (found != -1) return found;
    // Pass 3: trim (both ends)
    found = tryMatch(lines, pattern, startIndex, [](const QString& a, const QString& b) {
        return a.trimmed() == b.trimmed();
    }, eof);
    if (found != -1) return found;
    // Pass 4: normalized unicode + trimmed
    found = tryMatch(lines, pattern, startIndex, [](const QString& a, const QString& b) {
        return normalizeUnicode(a.trimmed()) == normalizeUnicode(b.trimmed());
    }, eof);
    return found;
}

struct Replacement {
    qsizetype startIdx;
    qsizetype oldLen;
    QStringList newLines;
};

static QVector<Replacement> computeReplacements(const QStringList& originalLines, const QString& filePath, const QVector<PatchChunk>& chunks) {
    QVector<Replacement> replacements;
    int lineIndex = 0;
    for (const auto& chunk : chunks) {
        if (!chunk.changeContext.isEmpty() && !isUnifiedHunkHeader(chunk.changeContext)) {
            int contextIdx = seekSequence(originalLines, {chunk.changeContext}, lineIndex);
            if (contextIdx == -1)
                throw std::runtime_error(QStringLiteral("Failed to find context '%1' in %2").arg(chunk.changeContext, filePath).toStdString());
            lineIndex = contextIdx + 1;
        }
        if (chunk.oldLines.isEmpty()) {
            qsizetype insertionIdx = (!originalLines.isEmpty() && originalLines.last().isEmpty())
                ? originalLines.size() - 1 : originalLines.size();
            replacements.append({insertionIdx, 0, chunk.newLines});
            continue;
        }
        QStringList pattern = chunk.oldLines;
        QStringList newSlice = chunk.newLines;
        int found = seekSequence(originalLines, pattern, lineIndex, chunk.isEndOfFile);
        if (found == -1 && !pattern.isEmpty() && pattern.last().isEmpty()) {
            pattern.removeLast();
            if (!newSlice.isEmpty() && newSlice.last().isEmpty())
                newSlice.removeLast();
            found = seekSequence(originalLines, pattern, lineIndex, chunk.isEndOfFile);
        }
        if (found != -1) {
            replacements.append({found, pattern.size(), newSlice});
            lineIndex = found + pattern.size();
        } else {
            throw std::runtime_error(QStringLiteral("Failed to find expected lines in %1:\n%2").arg(filePath, chunk.oldLines.join('\n')).toStdString());
        }
    }
    std::sort(replacements.begin(), replacements.end(), [](const Replacement& a, const Replacement& b) {
        return a.startIdx < b.startIdx;
    });
    return replacements;
}

static QStringList applyReplacements(const QStringList& lines, const QVector<Replacement>& replacements) {
    QStringList result = lines;
    for (int i = replacements.size() - 1; i >= 0; i--) {
        const auto& rep = replacements[i];
        result.remove(rep.startIdx, rep.oldLen);
        for (int j = 0; j < rep.newLines.size(); j++)
            result.insert(rep.startIdx + j, rep.newLines[j]);
    }
    return result;
}

QString FileToolEngine::executeApplyPatch(const QJsonObject& args, QString& errorOut)
{
    const ProjectRoot root = projectRoot();
    auto patchText = (args.contains("patchText") ? args["patchText"] : args["patch_text"]).toString();
    if (patchText.isEmpty()) { errorOut = "patchText is required"; return {}; }

    auto lines = patchText.split('\n');
    int beginIdx = -1, endIdx = -1;
    for (int i = 0; i < lines.size(); i++) {
        auto t = lines[i].trimmed();
        if (t == "*** Begin Patch" || t.startsWith("*** Begin Patch ***")) beginIdx = i;
        if (t == "*** End Patch" || t.startsWith("*** End Patch ***")) endIdx = i;
    }
    if (beginIdx < 0 || endIdx < 0 || beginIdx >= endIdx) {
        errorOut = "Invalid patch format: missing *** Begin Patch and *** End Patch markers";
        return {};
    }

    struct FileChange {
        QString filePath;
        QString movePath;
        QString type; // "add", "update", "delete"
        QString content;
        QVector<PatchChunk> chunks;
    };
    QVector<FileChange> changes;

    int i = beginIdx + 1;
    while (i < endIdx) {
        auto line = lines[i];
        FileChange change;
        if (line.startsWith("*** Add File:")) {
            change.type = "add";
            change.filePath = line.mid(QString("*** Add File:").length()).trimmed();
            i++;
            QStringList contentLines;
            while (i < endIdx && !lines[i].startsWith("***")) {
                const QString& cl = lines[i];
                if (cl.startsWith("+")) {
                    contentLines << cl.mid(1);
                } else if (!cl.trimmed().isEmpty()) {
                    // 与 codex 一致：Add File 内容行必须以 '+' 前缀，
                    // 否则报错而非静默创建空文件
                    errorOut = QStringLiteral("Invalid Add File section for %1: content lines must start with '+'. Found: '%2'")
                        .arg(change.filePath, cl);
                    return {};
                }
                i++;
            }
            change.content = contentLines.join('\n');
            changes.append(change);
        } else if (line.startsWith("*** Delete File:")) {
            change.type = "delete";
            change.filePath = line.mid(QString("*** Delete File:").length()).trimmed();
            i++;
            changes.append(change);
        } else if (line.startsWith("*** Update File:")) {
            change.type = "update";
            change.filePath = line.mid(QString("*** Update File:").length()).trimmed();
            i++;
            if (i < endIdx && lines[i].startsWith("*** Move to:")) {
                change.movePath = lines[i].mid(QString("*** Move to:").length()).trimmed();
                i++;
            }
            auto parsedChunks = parsePatchChunks(lines, i);
            change.chunks = parsedChunks;
            // advance i past chunks
            while (i < endIdx && !lines[i].startsWith("***")) i++;
            changes.append(change);
        } else if (line.startsWith("--- ")) {
            // Support unified diff format: --- a/filepath or --- /path/to/file
            change.type = "update";
            QString rawPath = line.mid(4).trimmed();
            if (rawPath.startsWith("a/")) rawPath = rawPath.mid(2);
            change.filePath = rawPath;
            i++;
            // skip +++ line
            if (i < endIdx && lines[i].startsWith("+++ ")) i++;
            auto parsedChunks = parsePatchChunks(lines, i);
            change.chunks = parsedChunks;
            while (i < endIdx && !lines[i].startsWith("***") && !lines[i].startsWith("--- ")) i++;
            if (!change.chunks.isEmpty()) changes.append(change);
        } else i++;
    }

    if (changes.isEmpty()) {
        errorOut = "No hunks found in patch";
        return {};
    }

    // 应用每个 change
    QStringList summary;
    for (const auto& change : changes) {
        QString filepath = resolvePathIn(root, change.filePath);
        // 同一文件串行化；update+move 需同时锁源和目标，按路径排序加锁避免死锁
        QString destPath = change.movePath.isEmpty() ? filepath : resolvePathIn(root, change.movePath);
        QList<QSharedPointer<QMutex>> locks;
        if (change.type == "update" && !change.movePath.isEmpty() && destPath != filepath) {
            QStringList sorted = (filepath < destPath)
                ? QStringList{filepath, destPath} : QStringList{destPath, filepath};
            for (const auto& p : sorted) locks.append(acquireFileMutex(fileMutexKey(root, p)));
        } else {
            locks.append(acquireFileMutex(fileMutexKey(root,
                change.type == "update" ? filepath : destPath)));
        }
        for (const auto& lk : locks) lk->lock();
        struct MultiLockGuard {
            QList<QSharedPointer<QMutex>> mutexes;
            ~MultiLockGuard() { for (int i = mutexes.size() - 1; i >= 0; --i) mutexes[i]->unlock(); }
        } guard{locks};

        QString fsErr;
        if (change.type == "add") {
            QByteArray bytes = change.content.toUtf8();
            if (!change.content.endsWith('\n')) bytes += '\n';
            if (!fsMkPath(root.remote, QFileInfo(filepath).absolutePath(), &fsErr)) {
                errorOut = fsErr; return {};
            }
            if (!fsWriteAll(root.remote, filepath, bytes, &fsErr)) {
                errorOut = QStringLiteral("Cannot write file: %1").arg(filepath); return {};
            }
            maybeNotifyMemoryFile(filepath);
            summary << QStringLiteral("A %1").arg(filepath);
        } else if (change.type == "delete") {
            const RemoteFileInfo fi = fsStat(root.remote, filepath);
            if (!fi.exists) { errorOut = QStringLiteral("File not found: %1").arg(filepath); return {}; }
            if (!fsRemove(root.remote, filepath, fi.isDir, &fsErr)) {
                errorOut = fsErr; return {};
            }
            summary << QStringLiteral("D %1").arg(filepath);
        } else if (change.type == "update") {
            if (change.chunks.isEmpty()) {
                errorOut = QStringLiteral("No valid chunks found for file: %1").arg(change.filePath);
                return {};
            }
            QByteArray rawBytes;
            if (!fsReadAll(root.remote, filepath, &rawBytes, &fsErr)) {
                errorOut = QStringLiteral("Cannot read file: %1").arg(filepath); return {};
            }

            // Encoding detection: patch must keep the file's original encoding,
            // same boundary as Edit/Write (ZCode 00-tool-change-chain.md requires
            // structured patch to share the same adapter contract).
            TextEnc::Detected enc;
            QString encErr;
            if (!TextEnc::detect(encodingSample(rawBytes), &enc, &encErr)) {
                errorOut = QStringLiteral("%1: %2").arg(encErr, filepath);
                return {};
            }
            QString origContent = TextEnc::decode(rawBytes, enc);

            auto lines = origContent.split('\n');
            if (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();

            // Compute all replacements first, then apply (avoids index shifting)
            QVector<Replacement> replacements;
            try {
                replacements = computeReplacements(lines, filepath, change.chunks);
            } catch (const std::exception& e) {
                errorOut = QString::fromStdString(e.what());
                return {};
            }
            auto newLinesList = applyReplacements(lines, replacements);

            // Ensure trailing newline (matching TS: if last element is not empty, push "")
            if (newLinesList.isEmpty() || !newLinesList.last().isEmpty())
                newLinesList.append(QString());

            QString newContent = newLinesList.join('\n');
            const QByteArray outBytes = TextEnc::encode(newContent, enc, &encErr);
            if (outBytes.isNull()) {
                errorOut = QStringLiteral("%1: %2").arg(encErr, destPath);
                return {};
            }

            if (!change.movePath.isEmpty()
                && !fsMkPath(root.remote, QFileInfo(destPath).absolutePath(), &fsErr)) {
                errorOut = fsErr; return {};
            }
            if (!fsWriteAll(root.remote, destPath, outBytes, &fsErr)) {
                errorOut = QStringLiteral("Cannot write file: %1").arg(destPath); return {};
            }
            maybeNotifyMemoryFile(destPath);
            if (!change.movePath.isEmpty()
                && !fsRemove(root.remote, filepath, false, &fsErr)) {
                errorOut = QStringLiteral("Cannot delete %1 after move: %2")
                               .arg(filepath, fsErr); return {};
            }
            summary << QStringLiteral("M %1").arg(change.movePath.isEmpty() ? filepath : change.movePath);
        }
    }

    return QStringLiteral("Success. Updated the following files:\n%1").arg(summary.join('\n'));
}

// ======================================================================
// Path validation
// ======================================================================
PathValidationResult FileToolEngine::validatePath(const QString& path) const
{
    PathValidationResult result;
    QString resolved = resolvePath(path);
    if (resolved.isEmpty()) {
        result.errorMessage = QStringLiteral("Path resolution failed: %1").arg(path);
        return result;
    }
    result.isValid = true;
    result.normalizedPath = resolved;
    return result;
}

// ======================================================================
// 输入模拟工具 — 跨平台实现 (Win32 / X11 / macOS CGEvent)
// ======================================================================
// ponytail: SendInput/XTest/CGEvent 都建议在主线程调用，避免与 GUI 事件循环竞态。
//
// ── 坐标系统约定（关键！） ──
// 所有 mouse 工具的 x/y 参数统一使用「屏幕比例」[0.0, 1.0]（相对 screen 参数选中的整块屏），
// 与 screenshot 图像的压缩缩放完全解耦：LLM 在截图上读到像素 (px,py) 就传
// px/image_w、py/image_h。工具内部按 Qt High-DPI 模型换算成原生物理像素后调平台 API
// （见 ratioToPhysicalOnScreen：native = 屏原生左上角 + ratio × 原生尺寸）。
//
// 实现方式：绕过 Qt 的 QCursor（它经过 QHighDpi 转换层，返回逻辑坐标，行为不确定），
// 直接使用各平台原生 API 操作物理像素：
//   - Windows: GetCursorPos / SetCursorPos → 物理像素
//   - Linux X11: XQueryPointer / XWarpPointer → 物理像素（root window 坐标）
//   - macOS: CGEventGetLocation / CGWarpMouseCursorPosition → points（需 ÷DPR 转换）
static void ensureMainThreadForInput(const QString& toolName, QString& errorOut)
{
    if (QThread::currentThread() != qApp->thread()) {
        errorOut = QStringLiteral("%1 must run on the main thread").arg(toolName);
    }
}

// 获取主屏物理像素尺寸的旧 helper 已被多显示器版 screenPhysicalSize/screenFromArgs 取代（P2）

// ── 鼠标位置读取（返回光标所在屏的 screen 索引 + 该屏比例 x/y [0.0~1.0] + 全局物理像素） ──
// 比例相对光标所在屏，与 mouse_click/mouse_set_position 的 screen 参数配套，
// LLM 拿到比例后可直接用于这些工具。
QString FileToolEngine::executeMouseGetPos(const QJsonObject& /*args*/, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("mouse_get_position"), errorOut);
    if (!errorOut.isEmpty()) return {};

    int physX = 0, physY = 0;
    bool ok = false;
#ifdef Q_OS_WIN
    // Win32 GetCursorPos 返回物理像素
    POINT pt = {};
    if (GetCursorPos(&pt)) { physX = pt.x; physY = pt.y; ok = true; }
    else { errorOut = QStringLiteral("GetCursorPos failed"); }
#elif defined(Q_OS_LINUX)
    // X11 XQueryPointer 返回 root window 物理像素坐标
    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) { errorOut = QStringLiteral("无法打开 X 显示"); }
    else {
        Window root = DefaultRootWindow(dpy);
        Window root_ret, child_ret;
        int root_x, root_y, win_x, win_y;
        unsigned int mask;
        // 返回值未检查会读到栈上垃圾坐标（指针在其他屏/XWayland 异常时返回 False）
        if (XQueryPointer(dpy, root, &root_ret, &child_ret, &root_x, &root_y, &win_x, &win_y, &mask)) {
            physX = root_x; physY = root_y; ok = true;
        } else {
            errorOut = QStringLiteral("XQueryPointer failed (pointer on another screen?)");
        }
        XCloseDisplay(dpy);
    }
#elif defined(Q_OS_MACOS)
    // macOS: CGEventGetLocation 返回 points，需 ×DPR 转物理像素
    CGEventRef e = CGEventCreate(nullptr);
    if (!e) { errorOut = QStringLiteral("CGEventCreate failed"); }
    else {
        CGPoint loc = CGEventGetLocation(e);
        CFRelease(e);
        qreal dpr = 1.0;
        QScreen* s = QGuiApplication::screenAt(QPointF(loc.x, loc.y).toPoint());
        if (s) dpr = s->devicePixelRatio();
        physX = qRound(loc.x * dpr);
        physY = qRound(loc.y * dpr);
        ok = true;
    }
#else
    errorOut = QStringLiteral("当前平台不支持鼠标位置读取");
#endif
    if (!ok) return {};

    // 光标所在屏：比例相对该屏（多显示器下与 mouse 工具的 screen 参数配套）
    const QPoint curLogical = QCursor::pos();
    QScreen* curScreen = QGuiApplication::screenAt(curLogical);
    if (!curScreen) curScreen = QGuiApplication::primaryScreen();
    QSize screenSize = screenPhysicalSize(curScreen);
    if (screenSize.isEmpty()) { errorOut = QStringLiteral("无法获取屏幕尺寸"); return {}; }
    const QRect geo = curScreen ? curScreen->geometry() : QRect();
    QJsonObject r;
    r[QStringLiteral("screen")] = screenIndexOf(curScreen);
    r[QStringLiteral("x")] = (geo.width()  > 0) ? double(curLogical.x() - geo.x()) / double(geo.width())  : 0.0;
    r[QStringLiteral("y")] = (geo.height() > 0) ? double(curLogical.y() - geo.y()) / double(geo.height()) : 0.0;
    r[QStringLiteral("physical_x")] = physX;
    r[QStringLiteral("physical_y")] = physY;
    r[QStringLiteral("screen_width")]  = screenSize.width();
    r[QStringLiteral("screen_height")] = screenSize.height();
    r[QStringLiteral("note")] = QStringLiteral("x/y are RATIOS relative to the screen the cursor is on; pass that screen index back to mouse tools");
    return QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact));
}

// ── 鼠标位置设置（接受「屏幕比例 0.0~1.0」，×目标屏物理尺寸转全局物理像素后调原生 API） ──
// P2 多显示器：screen 参数选目标屏（0=主屏默认），比例相对该屏
QString FileToolEngine::executeMouseSetPos(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("mouse_set_position"), errorOut);
    if (!errorOut.isEmpty()) return {};

    // x/y 为屏幕比例（0.0~1.0），兼容字符串/数字
    double rx = ratioFromJson(args.value(QStringLiteral("x")), -1.0);
    double ry = ratioFromJson(args.value(QStringLiteral("y")), -1.0);
    if (rx < 0.0 || ry < 0.0 || rx > 1.0 || ry > 1.0) {
        errorOut = QStringLiteral("x and y must be screen-relative ratios in [0.0, 1.0]");
        return {};
    }
    // 目标屏 + 比例 → 全局物理像素
    QString screenErr;
    QScreen* screen = screenFromArgs(args, &screenErr);
    if (!screen) { errorOut = screenErr; return {}; }
    const QPoint phys = ratioToPhysicalOnScreen(screen, rx, ry);
    const int px = phys.x();
    const int py = phys.y();

    // 让路：移动光标同样会打断用户的操作，先等他们停手再动
    const int idleBudget = args.value(QStringLiteral("wait_for_idle_ms")).toInt(1200);
    const QString yielded = yieldToActiveUser(idleBudget, QStringLiteral("mouse_set_position"));
    if (!yielded.isEmpty()) { errorOut = yielded; return {}; }
#ifdef Q_OS_WIN
    // Win32 SetCursorPos 接受物理像素
    if (!SetCursorPos(px, py)) {
        errorOut = QStringLiteral("SetCursorPos failed");
        return {};
    }
#elif defined(Q_OS_LINUX)
    // X11 XWarpPointer 用 root window 物理像素坐标
    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) { errorOut = QStringLiteral("无法打开 X 显示"); return {}; }
    XWarpPointer(dpy, None, DefaultRootWindow(dpy), 0, 0, 0, 0, px, py);
    XFlush(dpy);
    XCloseDisplay(dpy);
#elif defined(Q_OS_MACOS)
    // macOS: CGWarpMouseCursorPosition 用 points，物理像素 ÷DPR 转 points
    qreal dpr = 1.0;
    QScreen* primary = QGuiApplication::primaryScreen();
    if (primary) dpr = primary->devicePixelRatio();
    QScreen* s = QGuiApplication::screenAt(QPointF(px / dpr, py / dpr).toPoint());
    if (s) dpr = s->devicePixelRatio();
    CGWarpMouseCursorPosition(CGPointMake(px / dpr, py / dpr));
#else
    errorOut = QStringLiteral("当前平台不支持鼠标位置设置");
    return {};
#endif
    noteAiInjectedInput();
    s_lastAiCursorPos = QCursor::pos();   // 用户接管检测基准（见 capturePostActionState）
    return QStringLiteral("{\"ok\":true,\"screen\":%1}").arg(screenIndexOf(screen));
}

// ── 鼠标点击/拖拽 ──
// Win32: SetCursorPos 定位 + SendInput 点击
// Linux: XWarpPointer 定位 + XTestFakeButtonEvent 点击
// macOS: CGEventCreateMouseEvent 定位+点击（CGPoint 用 points）
// 坐标约定：x/y/to_x/to_y 均为「屏幕比例」（0.0~1.0），与 screenshot 图像缩放完全解耦。
// 工具内部 ×屏幕物理尺寸 = 物理像素，再调原生 API。LLM 在截图上看到位置 → 换算成
// 比例 (px/image_width, py/image_height) 传入即可。
QString FileToolEngine::executeMouseClick(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("mouse_click"), errorOut);
    if (!errorOut.isEmpty()) return {};

    // x/y/to_x/to_y 为屏幕比例（0.0~1.0），兼容字符串/数字
    double rx = ratioFromJson(args.value(QStringLiteral("x")), -1.0);
    double ry = ratioFromJson(args.value(QStringLiteral("y")), -1.0);
    if (rx < 0.0 || ry < 0.0 || rx > 1.0 || ry > 1.0) {
        errorOut = QStringLiteral("x and y must be screen-relative ratios in [0.0, 1.0]");
        return {};
    }
    QString button = args.value(QStringLiteral("button")).toString(QStringLiteral("left")).toLower();
    bool doubleClick = args.value(QStringLiteral("double")).toBool(false);
    // clicks 连击数（1=单击 2=双击 3=三连击选段落）；double 参数向后兼容等价 clicks=2
    int clicks = args.value(QStringLiteral("clicks")).toInt(0);
    if (clicks <= 0) clicks = doubleClick ? 2 : 1;
    if (clicks > 3) clicks = 3;
    doubleClick = (clicks >= 2);
    bool hasDrag = args.contains(QStringLiteral("to_x")) && args.contains(QStringLiteral("to_y"));
    double rToX = ratioFromJson(args.value(QStringLiteral("to_x")), rx);
    double rToY = ratioFromJson(args.value(QStringLiteral("to_y")), ry);
    if (hasDrag && (rToX < 0.0 || rToY < 0.0 || rToX > 1.0 || rToY > 1.0)) {
        errorOut = QStringLiteral("to_x and to_y must be screen-relative ratios in [0.0, 1.0]");
        return {};
    }
    if (hasDrag && clicks > 1) {
        errorOut = QStringLiteral("to_x/to_y drag and clicks>1 are mutually exclusive");
        return {};
    }
    // hold_keys：动作期间按住的修饰键（["shift"] = shift+点击选区间/连续项，
    // ["ctrl"] = ctrl+点击多选，["shift"] + to_x/to_y = shift+拖拽）。
    // 比暴露 key_down/key_up 更安全：动作结束必定释放，不会把用户的键盘留在按住状态。
    QStringList holdKeys;
    {
        const QJsonValue hv = args.value(QStringLiteral("hold_keys"));
        QJsonArray arr;
        if (hv.isArray()) arr = hv.toArray();
        else if (hv.isString())
            for (const auto& s : hv.toString().split(QRegularExpression(QStringLiteral("[+,]")), Qt::SkipEmptyParts))
                arr.append(s.trimmed());
        for (const auto& v : arr) {
            const QString raw = v.toString().trimmed().toLower();
            QString m;
            if (raw == QStringLiteral("ctrl") || raw == QStringLiteral("control")) m = QStringLiteral("ctrl");
            else if (raw == QStringLiteral("shift")) m = QStringLiteral("shift");
            else if (raw == QStringLiteral("alt") || raw == QStringLiteral("option")) m = QStringLiteral("alt");
            else if (raw == QStringLiteral("meta") || raw == QStringLiteral("cmd")
                     || raw == QStringLiteral("super") || raw == QStringLiteral("win")) m = QStringLiteral("meta");
            else if (!raw.isEmpty()) {
                errorOut = QStringLiteral("unknown hold_keys entry: %1 (expected ctrl/shift/alt/meta)").arg(raw);
                return {};
            }
            if (!m.isEmpty() && !holdKeys.contains(m)) holdKeys.append(m);
        }
    }
    int delayMs = args.value(QStringLiteral("delay_ms")).toInt(50);
    if (delayMs < 0) delayMs = 0;
    // 钳制上限：本工具在主线程同步执行，LLM 传超长值（如 60000）会冻结 UI
    if (delayMs > 2000) delayMs = 2000;

    // 目标屏（0=主屏默认）+ 比例 → 全局物理像素（P2 多显示器）
    QString screenErr;
    QScreen* screen = screenFromArgs(args, &screenErr);
    if (!screen) { errorOut = screenErr; return {}; }
    const QPoint phys = ratioToPhysicalOnScreen(screen, rx, ry);
    const QPoint physTo = ratioToPhysicalOnScreen(screen, rToX, rToY);
    const int px = phys.x();
    const int py = phys.y();
    const int toPx = physTo.x();
    const int toPy = physTo.y();

    // ── 让路：用户正在用鼠标键盘就先等（最多 wait_for_idle_ms），等到就放行 ──
    // 这是"不和用户抢"的唯一对**所有**目标都通用的手段：L1 注定要占用系统输入栈。
    const int idleBudget = args.value(QStringLiteral("wait_for_idle_ms")).toInt(1200);
    const QString yielded = yieldToActiveUser(idleBudget, QStringLiteral("mouse_click"));
    if (!yielded.isEmpty()) { errorOut = yielded; return {}; }

    // 动作前记下用户的光标位置，动作后放回去（restore_cursor，默认开）
    const PreActionCursor preCursor = captureCursorForRestore();
    const bool restoreCursor = args.value(QStringLiteral("restore_cursor")).toBool(true);

#ifdef Q_OS_WIN
    // ── L2 优先：目标接受合成窗口消息时，点击不动光标、不抢焦点 ──
    // 只在 ui_probe 验证过（或调用方显式指定 method）时启用，判定见 resolveMouseChannel。
    // 默认不启用是刻意的：PostMessage 被 UIPI 拦下时照样返回 TRUE（静默丢弃），
    // 没有探测结论就切通道 = 可能点空还不报错。
    {
        HWND rootWnd = nullptr;
        const HWND hitWnd = winWindowAtPhysicalPoint(px, py, &rootWnd);
        QString channelReason;
        const QString channel = resolveMouseChannel(
            args.value(QStringLiteral("method")).toString(), rootWnd, &channelReason);
        if (channel == QLatin1String("window") && hitWnd) {
            UINT downMsg = WM_LBUTTONDOWN, upMsg = WM_LBUTTONUP;
            WPARAM buttonMask = MK_LBUTTON;
            if (button == QStringLiteral("right")) {
                downMsg = WM_RBUTTONDOWN; upMsg = WM_RBUTTONUP; buttonMask = MK_RBUTTON;
            } else if (button == QStringLiteral("middle")) {
                downMsg = WM_MBUTTONDOWN; upMsg = WM_MBUTTONUP; buttonMask = MK_MBUTTON;
            }
            WPARAM modifierMask = 0;
            if (holdKeys.contains(QStringLiteral("ctrl"))) modifierMask |= MK_CONTROL;
            if (holdKeys.contains(QStringLiteral("shift"))) modifierMask |= MK_SHIFT;
            if (winPostMouseAction(hitWnd, px, py, downMsg, upMsg, buttonMask, modifierMask,
                                   clicks, delayMs, hasDrag, toPx, toPy)) {
                noteAiInjectedInput();
                s_lastAiCursorPos = QCursor::pos();   // 光标没动过：接管检测基准就是当前光标
                return QStringLiteral("{\"ok\":true,\"screen\":%1,\"method\":\"window\","
                                      "\"note\":\"the click was delivered to the target as window messages, so the cursor "
                                      "and the keyboard focus were NOT touched (%2). Verify it on the attached "
                                      "screenshot: if screen_changed is false the target ignored the synthesized "
                                      "message — re-run ui_probe and retry with method='sendinput'.\"}")
                    .arg(screenIndexOf(screen)).arg(channelReason);
            }
            // 投递失败（目标已销毁 / 消息队列满）→ 落到下面的 L1
        }
    }
#endif

#ifdef Q_OS_WIN
    // ── Windows: SetCursorPos 用物理像素，SendInput 不带坐标在当前位置点击 ──
    auto moveTo = [](int sx, int sy) -> bool { return SetCursorPos(sx, sy) != 0; };
    auto sendMouseFlag = [](DWORD flag) {
        INPUT in = {}; in.type = INPUT_MOUSE; in.mi.dwFlags = flag;
        SendInput(1, &in, sizeof(INPUT));
    };
    DWORD downFlag, upFlag;
    if (button == QStringLiteral("right")) {
        downFlag = MOUSEEVENTF_RIGHTDOWN; upFlag = MOUSEEVENTF_RIGHTUP;
    } else if (button == QStringLiteral("middle")) {
        downFlag = MOUSEEVENTF_MIDDLEDOWN; upFlag = MOUSEEVENTF_MIDDLEUP;
    } else {
        downFlag = MOUSEEVENTF_LEFTDOWN; upFlag = MOUSEEVENTF_LEFTUP;
    }
    // 移动到起始位置（物理像素）。失败（锁定屏/UAC 安全桌面）时中止——
    // 否则 SendInput 会在原位置点击，落点与目标完全不符
    if (!moveTo(px, py)) {
        errorOut = QStringLiteral("SetCursorPos failed (secure desktop / locked session?)");
        return {};
    }
    QThread::msleep(10);  // 让系统处理移动事件

    // hold_keys：先按下修饰键（shift+点击 = 选区间），动作完成后必定释放
    auto holdVkFor = [](const QString& m) -> WORD {
        if (m == QStringLiteral("ctrl")) return VK_CONTROL;
        if (m == QStringLiteral("shift")) return VK_SHIFT;
        if (m == QStringLiteral("alt")) return VK_MENU;
        if (m == QStringLiteral("meta")) return VK_LWIN;
        return 0;
    };
    auto sendKeyFlag = [](WORD vk, bool down) {
        INPUT in = {};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = vk;
        in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
        SendInput(1, &in, sizeof(INPUT));
    };
    QList<WORD> holdVks;
    for (const auto& m : holdKeys) {
        WORD vk = holdVkFor(m);
        if (vk) { sendKeyFlag(vk, true); holdVks.append(vk); }
    }
    if (!holdVks.isEmpty()) QThread::msleep(20);  // 让目标窗口先处理修饰键按下

    if (hasDrag) {
        // 拖拽：按下 → 插值移动 → 抬起。
        // 插值移动：单点跳变对 HTML5 拖拽/自绘 UI 常不触发 drag/dragover 事件
        // （对齐 CUA drag 的 path 路径语义）
        sendMouseFlag(downFlag);
        QThread::msleep(delayMs > 0 ? delayMs : 50);
        constexpr int kDragSteps = 20;
        for (int i = 1; i <= kDragSteps; ++i) {
            moveTo(px + (toPx - px) * i / kDragSteps, py + (toPy - py) * i / kDragSteps);
            QThread::msleep(10);
        }
        QThread::msleep(delayMs > 0 ? delayMs : 50);
        sendMouseFlag(upFlag);
    } else {
        // 连击（1~3）：按下与抬起之间隔 delayMs（默认 50ms，在系统双击时限内，
        // 三连击可选中段落）——与工具描述的 delay_ms 语义一致
        for (int i = 0; i < clicks; ++i) {
            if (i > 0) QThread::msleep(delayMs > 0 ? delayMs : 50);
            sendMouseFlag(downFlag);
            QThread::msleep(delayMs > 0 ? delayMs : 50);
            sendMouseFlag(upFlag);
        }
    }
    for (int i = holdVks.size() - 1; i >= 0; --i) sendKeyFlag(holdVks[i], false);
#elif defined(Q_OS_LINUX)
    // ── Linux: XWarpPointer 用物理像素，XTestFakeButtonEvent 点击 ──
    auto moveTo = [](int sx, int sy) {
        Display* d = XOpenDisplay(nullptr);
        if (!d) return;
        XWarpPointer(d, None, DefaultRootWindow(d), 0, 0, 0, 0, sx, sy);
        XFlush(d);
        XCloseDisplay(d);
    };
    unsigned int btn;
    if (button == QStringLiteral("right")) btn = 3;
    else if (button == QStringLiteral("middle")) btn = 2;
    else btn = 1;
    auto sendClick = [delayMs, btn]() {
        Display* d = XOpenDisplay(nullptr);
        if (!d) return false;
        XTestFakeButtonEvent(d, btn, True, CurrentTime);
        XFlush(d);
        if (delayMs > 0) QThread::msleep(delayMs);
        XTestFakeButtonEvent(d, btn, False, CurrentTime);
        XFlush(d);
        XCloseDisplay(d);
        return true;
    };
    moveTo(px, py);
    QThread::msleep(10);

    // hold_keys：按下修饰键（shift+点击 = 选区间）；动作结束后必定释放
    auto pressHoldKeys = [&holdKeys](bool down) {
        if (holdKeys.isEmpty()) return;
        Display* d = XOpenDisplay(nullptr);
        if (!d) return;
        QList<KeySym> syms;
        for (const auto& m : holdKeys) {
            if (m == QStringLiteral("ctrl")) syms.append(XK_Control_L);
            else if (m == QStringLiteral("shift")) syms.append(XK_Shift_L);
            else if (m == QStringLiteral("alt")) syms.append(XK_Alt_L);
            else if (m == QStringLiteral("meta")) syms.append(XK_Super_L);
        }
        for (int i = 0; i < syms.size(); ++i) {
            KeySym s = down ? syms[i] : syms[syms.size() - 1 - i];
            KeyCode c = XKeysymToKeycode(d, s);
            if (c) XTestFakeKeyEvent(d, c, down ? True : False, CurrentTime);
        }
        XFlush(d);
        XCloseDisplay(d);
    };

    if (hasDrag) {
        Display* dpy = XOpenDisplay(nullptr);
        if (!dpy) { errorOut = QStringLiteral("无法打开 X 显示"); return {}; }
        pressHoldKeys(true);
        XTestFakeButtonEvent(dpy, btn, True, CurrentTime);
        XFlush(dpy);
        QThread::msleep(delayMs > 0 ? delayMs : 50);
        XWarpPointer(dpy, None, DefaultRootWindow(dpy), 0, 0, 0, 0, toPx, toPy);
        XFlush(dpy);
        QThread::msleep(delayMs > 0 ? delayMs : 50);
        XTestFakeButtonEvent(dpy, btn, False, CurrentTime);
        XFlush(dpy);
        pressHoldKeys(false);
        XCloseDisplay(dpy);
    } else {
        pressHoldKeys(true);
        if (!sendClick()) { pressHoldKeys(false); errorOut = QStringLiteral("无法打开 X 显示"); return {}; }
        if (doubleClick) {
            QThread::msleep(delayMs > 0 ? delayMs : 50);
            if (!sendClick()) { pressHoldKeys(false); errorOut = QStringLiteral("无法打开 X 显示"); return {}; }
        }
        pressHoldKeys(false);
    }
#elif defined(Q_OS_MACOS)
    // ── macOS: CGEvent 用 points，物理像素 ÷DPR 转 points ──
    auto dprAt = [](int sx, int sy) -> qreal {
        qreal dpr = 1.0;
        QScreen* primary = QGuiApplication::primaryScreen();
        if (primary) {
            dpr = primary->devicePixelRatio();
            QScreen* s = QGuiApplication::screenAt(QPointF(sx / dpr, sy / dpr).toPoint());
            if (s) dpr = s->devicePixelRatio();
        }
        return dpr;
    };
    qreal dpr = dprAt(px, py);
    CGPoint pt = CGPointMake(px / dpr, py / dpr);
    CGPoint ptTo = CGPointMake(toPx / dpr, toPy / dpr);

    CGEventType downType, upType;
    CGMouseButton cgBtn;
    if (button == QStringLiteral("right")) {
        downType = kCGEventRightMouseDown; upType = kCGEventRightMouseUp; cgBtn = kCGMouseButtonRight;
    } else if (button == QStringLiteral("middle")) {
        downType = kCGEventOtherMouseDown; upType = kCGEventOtherMouseUp; cgBtn = kCGMouseButtonCenter;
    } else {
        downType = kCGEventLeftMouseDown; upType = kCGEventLeftMouseUp; cgBtn = kCGMouseButtonLeft;
    }
    auto postEvent = [](CGEventType type, CGPoint pos, CGMouseButton b) {
        CGEventRef e = CGEventCreateMouseEvent(nullptr, type, pos, b);
        if (e) { CGEventPost(kCGHIDEventTap, e); CFRelease(e); }
    };
    // 移动到起始位置
    postEvent(kCGEventMouseMoved, pt, 0);
    QThread::msleep(10);

    // hold_keys：按下修饰键（shift+点击 = 选区间）；动作结束后必定释放
    auto pressHoldKeys = [&holdKeys](bool down) {
        if (holdKeys.isEmpty()) return;
        QList<CGKeyCode> codes;
        for (const auto& m : holdKeys) {
            if (m == QStringLiteral("ctrl")) codes.append(kVK_Control);
            else if (m == QStringLiteral("shift")) codes.append(kVK_Shift);
            else if (m == QStringLiteral("alt")) codes.append(kVK_Option);
            else if (m == QStringLiteral("meta")) codes.append(kVK_Command);
        }
        for (int i = 0; i < codes.size(); ++i) {
            CGKeyCode c = down ? codes[i] : codes[codes.size() - 1 - i];
            CGEventRef e = CGEventCreateKeyboardEvent(nullptr, c, down);
            if (e) { CGEventPost(kCGHIDEventTap, e); CFRelease(e); }
        }
    };
    pressHoldKeys(true);
    if (!holdKeys.isEmpty()) QThread::msleep(20);

    if (hasDrag) {
        postEvent(downType, pt, cgBtn);
        QThread::msleep(delayMs > 0 ? delayMs : 50);
        postEvent(kCGEventMouseMoved, ptTo, 0);
        QThread::msleep(delayMs > 0 ? delayMs : 50);
        postEvent(upType, ptTo, cgBtn);
    } else {
        postEvent(downType, pt, cgBtn);
        postEvent(upType, pt, cgBtn);
        if (doubleClick) {
            QThread::msleep(delayMs > 0 ? delayMs : 50);
            postEvent(downType, pt, cgBtn);
            postEvent(upType, pt, cgBtn);
        }
    }
    pressHoldKeys(false);
#else
    Q_UNUSED(button); Q_UNUSED(doubleClick); Q_UNUSED(hasDrag)
    Q_UNUSED(rToX); Q_UNUSED(rToY); Q_UNUSED(delayMs); Q_UNUSED(holdKeys)
    errorOut = QStringLiteral("当前平台不支持鼠标点击模拟");
    return {};
#endif
    noteAiInjectedInput();                              // 让路判定要把这次注入认成"AI 干的"
    if (restoreCursor) restoreCursorIfRequested(preCursor);
    s_lastAiCursorPos = QCursor::pos();   // 用户接管检测基准（见 capturePostActionState）
    return QStringLiteral("{\"ok\":true,\"screen\":%1,\"method\":\"sendinput\",\"cursor_restored\":%2}")
        .arg(screenIndexOf(screen))
        .arg(restoreCursor ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── 键盘文本输入（Unicode 字符串） ──
// Win32: SendInput + KEYEVENTF_UNICODE
// Linux: X11 XStringToKeysym + XTestFakeKeyEvent（仅 ASCII 可靠）
// macOS: CGEventCreateKeyboardEvent + CGEventKeyboardSetUnicodeString
QString FileToolEngine::executeKeyboardType(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("keyboard_type"), errorOut);
    if (!errorOut.isEmpty()) return {};

    QString text = args.value(QStringLiteral("text")).toString();
    if (text.isEmpty()) {
        errorOut = QStringLiteral("text is required and must not be empty");
        return {};
    }
    int delayMs = args.value(QStringLiteral("delay_ms")).toInt(10);
    if (delayMs < 0) delayMs = 0;
    // 钳制上限：delayMs>0 时逐字符 msleep，主线程同步执行防超长值冻结
    if (delayMs > 100) delayMs = 100;
    // 单字符上限不够 —— 实际冻结时长是「字符数 × delayMs」，长文本会把这个乘积放大成
    // 分钟级的主线程停摆（本工具是 SyncMainThread，期间界面不重绘、点不动停止）。
    // 故按总预算反算每字符间隔：长文本自动退化成批量注入（delayMs=0 走的正是下面
    // 那条一次性 SendInput 的快路径），短文本的节奏保持不变。
    constexpr int kMaxTypePacingMs = 1500;
    if (delayMs > 0 && static_cast<qint64>(text.size()) * delayMs > kMaxTypePacingMs)
        delayMs = static_cast<int>(kMaxTypePacingMs / qMax(1, text.size()));

    // 让路：用户正在打字就先等他停手 —— 否则两边会同时往同一个焦点里输入
    const int idleBudget = args.value(QStringLiteral("wait_for_idle_ms")).toInt(1200);
    const QString yielded = yieldToActiveUser(idleBudget, QStringLiteral("keyboard_type"));
    if (!yielded.isEmpty()) { errorOut = yielded; return {}; }

    // ── 剪贴板粘贴法（P2）──
    // Unicode 注入（KEYEVENTF_UNICODE）对多数应用没问题，但部分输入场景会失效：
    // 终端/远程桌面/游戏窗口/有 IME 拦截的输入框，且逐字符注入长中文较慢。
    // method="clipboard" 走「写入剪贴板 → Ctrl+V → 恢复剪贴板」路径。
    const QString method = args.value(QStringLiteral("method")).toString(QStringLiteral("unicode")).toLower();
    if (method == QStringLiteral("clipboard")) {
        QClipboard* cb = QGuiApplication::clipboard();
        const QString oldText = cb->text();
        cb->setText(text);
        QThread::msleep(150);  // 让系统剪贴板链路感知新内容
#ifdef Q_OS_WIN
        INPUT paste[4] = {};
        paste[0].type = INPUT_KEYBOARD; paste[0].ki.wVk = VK_CONTROL;
        paste[1].type = INPUT_KEYBOARD; paste[1].ki.wVk = 'V';
        paste[2].type = INPUT_KEYBOARD; paste[2].ki.wVk = 'V';
        paste[2].ki.dwFlags = KEYEVENTF_KEYUP;
        paste[3].type = INPUT_KEYBOARD; paste[3].ki.wVk = VK_CONTROL;
        paste[3].ki.dwFlags = KEYEVENTF_KEYUP;
        SendInput(4, paste, sizeof(INPUT));
#elif defined(Q_OS_LINUX)
        Display* dpy = XOpenDisplay(nullptr);
        if (dpy) {
            const KeyCode vcode = XKeysymToKeycode(dpy, XK_v);
            const KeyCode ccode = XKeysymToKeycode(dpy, XK_Control_L);
            if (vcode && ccode) {
                XTestFakeKeyEvent(dpy, ccode, True, CurrentTime);
                XTestFakeKeyEvent(dpy, vcode, True, CurrentTime);
                XFlush(dpy);
                XTestFakeKeyEvent(dpy, vcode, False, CurrentTime);
                XTestFakeKeyEvent(dpy, ccode, False, CurrentTime);
                XFlush(dpy);
            }
            XCloseDisplay(dpy);
        }
#elif defined(Q_OS_MACOS)
        // kVK_Command=55, kVK_ANSI_V=9
        const CGKeyCode kCmd = 55, kV = 9;
        CGEventRef evs[4] = {
            CGEventCreateKeyboardEvent(nullptr, kCmd, true),
            CGEventCreateKeyboardEvent(nullptr, kV, true),
            CGEventCreateKeyboardEvent(nullptr, kV, false),
            CGEventCreateKeyboardEvent(nullptr, kCmd, false),
        };
        for (auto* e : evs) {
            if (e) { CGEventPost(kCGHIDEventTap, e); CFRelease(e); }
        }
#endif
        // 目标应用粘贴是异步读剪贴板，立即恢复会粘出旧内容
        const bool restore = args.value(QStringLiteral("restore_clipboard")).toBool(true);
        QThread::msleep(400);
        if (restore) {
            if (oldText.isEmpty()) cb->clear();
            else cb->setText(oldText);
        }
        noteAiInjectedInput();
        QJsonObject r;
        r[QStringLiteral("ok")] = true;
        r[QStringLiteral("method")] = QStringLiteral("clipboard");
        r[QStringLiteral("restored_clipboard")] = restore;
        r[QStringLiteral("length")] = text.size();
        return QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact));
    }

#ifdef Q_OS_WIN
    // 每个 Unicode 字符发一对 down/up。delay_ms>0 时逐字符发送（部分应用对
    // 洪泛输入丢字符，需要节奏）——修复：此前 delay_ms 在 Windows 上被完全
    // 忽略，与工具描述不符；为 0 时一次性批量发送（最快路径）。
    auto sendCharPair = [](const QChar& ch) {
        INPUT pair[2] = {};
        pair[0].type = INPUT_KEYBOARD;
        pair[0].ki.wScan = ch.unicode();
        pair[0].ki.dwFlags = KEYEVENTF_UNICODE;
        pair[1].type = INPUT_KEYBOARD;
        pair[1].ki.wScan = ch.unicode();
        pair[1].ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
        SendInput(2, pair, sizeof(INPUT));
    };
    if (delayMs > 0) {
        for (const QChar& ch : text) {
            sendCharPair(ch);
            QThread::msleep(delayMs);
        }
    } else {
        std::vector<INPUT> inputs;
        inputs.reserve(text.size() * 2);
        for (const QChar& ch : text) {
            INPUT down = {}, up = {};
            down.type = INPUT_KEYBOARD;
            down.ki.wScan = ch.unicode();
            down.ki.dwFlags = KEYEVENTF_UNICODE;
            up.type = INPUT_KEYBOARD;
            up.ki.wScan = ch.unicode();
            up.ki.dwFlags = KEYEVENTF_UNICODE | KEYEVENTF_KEYUP;
            inputs.push_back(down);
            inputs.push_back(up);
        }
        if (!inputs.empty()) SendInput(static_cast<UINT>(inputs.size()), inputs.data(), sizeof(INPUT));
    }
#elif defined(Q_OS_LINUX)
    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) { errorOut = QStringLiteral("无法打开 X 显示"); return {}; }
    for (const QChar& ch : text) {
        // 仅支持 ASCII；非 ASCII 跳过（复杂 IME/多字节字符不在 XTest 单键范围）
        char ascii = ch.toLatin1();
        if (ascii == 0) continue;
        KeySym sym = XStringToKeysym(QByteArray(1, ascii).constData());
        if (sym == NoSymbol) continue;
        KeyCode code = XKeysymToKeycode(dpy, sym);
        if (code == 0) continue;
        XTestFakeKeyEvent(dpy, code, True, CurrentTime);
        XFlush(dpy);
        XTestFakeKeyEvent(dpy, code, False, CurrentTime);
        XFlush(dpy);
        if (delayMs > 0) QThread::msleep(delayMs);
    }
    XCloseDisplay(dpy);
#elif defined(Q_OS_MACOS)
    for (const QChar& ch : text) {
        // macOS: 用 CGEventCreateKeyboardEvent + CGEventKeyboardSetUnicodeString
        CGEventRef e = CGEventCreateKeyboardEvent(nullptr, (CGKeyCode)0, true);
        if (!e) continue;
        UniChar uc = ch.unicode();
        CGEventKeyboardSetUnicodeString(e, 1, &uc);
        CGEventPost(kCGHIDEventTap, e);
        CGEventSetType(e, kCGEventKeyUp);
        CGEventPost(kCGHIDEventTap, e);
        CFRelease(e);
        if (delayMs > 0) QThread::msleep(delayMs);
    }
#else
    Q_UNUSED(delayMs)
    errorOut = QStringLiteral("当前平台不支持键盘输入模拟");
    return {};
#endif
    noteAiInjectedInput();
    return QStringLiteral("{\"ok\":true}");
}

// ── 鼠标滚轮（支持垂直/水平滚动） ──
// Win32: SendInput + MOUSEEVENTF_WHEEL / MOUSEEVENTF_HWHEEL
// Linux: X11 XTestFakeButtonEvent (button 4=up, 5=down, 6=left, 7=right)
// macOS: CGEventCreateScrollWheelEvent2
QString FileToolEngine::executeMouseScroll(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("mouse_scroll"), errorOut);
    if (!errorOut.isEmpty()) return {};

    double rx = ratioFromJson(args.value(QStringLiteral("x")), -1.0);
    double ry = ratioFromJson(args.value(QStringLiteral("y")), -1.0);
    if (rx < 0.0 || ry < 0.0 || rx > 1.0 || ry > 1.0) {
        errorOut = QStringLiteral("x and y must be screen-relative ratios in [0.0, 1.0]");
        return {};
    }
    int scrollY = args.value(QStringLiteral("scroll_y")).toInt(0);
    int scrollX = args.value(QStringLiteral("scroll_x")).toInt(0);
    if (scrollY == 0 && scrollX == 0) {
        errorOut = QStringLiteral("scroll_y and/or scroll_x must be non-zero");
        return {};
    }

    // 目标屏（0=主屏默认）+ 比例 → 全局物理像素（P2 多显示器）
    QString screenErr;
    QScreen* screen = screenFromArgs(args, &screenErr);
    if (!screen) { errorOut = screenErr; return {}; }
    const QPoint phys = ratioToPhysicalOnScreen(screen, rx, ry);
    const int px = phys.x();
    const int py = phys.y();

    // 让路 + 光标归还：与 mouse_click 同一套（滚轮同样要占光标和系统输入栈）
    const int idleBudget = args.value(QStringLiteral("wait_for_idle_ms")).toInt(1200);
    const QString yielded = yieldToActiveUser(idleBudget, QStringLiteral("mouse_scroll"));
    if (!yielded.isEmpty()) { errorOut = yielded; return {}; }
    const PreActionCursor preCursor = captureCursorForRestore();
    const bool restoreCursor = args.value(QStringLiteral("restore_cursor")).toBool(true);

#ifdef Q_OS_WIN
    // ── L2 优先：目标接受合成消息时，滚轮不动光标、不抢焦点 ──
    {
        HWND rootWnd = nullptr;
        const HWND hitWnd = winWindowAtPhysicalPoint(px, py, &rootWnd);
        QString channelReason;
        const QString channel = resolveMouseChannel(
            args.value(QStringLiteral("method")).toString(), rootWnd, &channelReason);
        if (channel == QLatin1String("window") && hitWnd
            && winPostMouseWheel(hitWnd, px, py, scrollX, scrollY, 0)) {
            noteAiInjectedInput();
            s_lastAiCursorPos = QCursor::pos();
            return QStringLiteral("{\"ok\":true,\"screen\":%1,\"method\":\"window\",\"note\":\"the wheel events "
                                  "were posted to the target, so the cursor and the keyboard focus were NOT "
                                  "touched (%2). If screen_changed is false the target ignored them.\"}")
                .arg(screenIndexOf(screen)).arg(channelReason);
        }
    }
#endif

    // 先移动光标到目标位置
#ifdef Q_OS_WIN
    // 失败（锁定屏/UAC 安全桌面）时中止，否则滚轮会滚在原位置
    if (!SetCursorPos(px, py)) {
        errorOut = QStringLiteral("SetCursorPos failed (secure desktop / locked session?)");
        return {};
    }
    QThread::msleep(10);
    // WHEEL_DELTA = 120 per notch
    const DWORD WHEEL_DELTA_VAL = 120;
    auto sendWheel = [](DWORD flag, int delta) {
        INPUT in = {};
        in.type = INPUT_MOUSE;
        in.mi.dwFlags = flag;
        in.mi.mouseData = static_cast<DWORD>(delta * WHEEL_DELTA_VAL);
        SendInput(1, &in, sizeof(INPUT));
        QThread::msleep(10);
    };
    if (scrollY != 0) sendWheel(MOUSEEVENTF_WHEEL, scrollY);
    if (scrollX != 0) sendWheel(MOUSEEVENTF_HWHEEL, scrollX);
#elif defined(Q_OS_LINUX)
    {
        Display* dpy = XOpenDisplay(nullptr);
        if (!dpy) { errorOut = QStringLiteral("无法打开 X 显示"); return {}; }
        XWarpPointer(dpy, None, DefaultRootWindow(dpy), 0, 0, 0, 0, px, py);
        XFlush(dpy);
        XCloseDisplay(dpy);
    }
    QThread::msleep(10);
    // X11 mouse wheel buttons: 4=scroll up, 5=scroll down, 6=scroll left, 7=scroll right
    auto scrollNotches = [](int btn, int count) {
        Display* dpy = XOpenDisplay(nullptr);
        if (!dpy) return;
        for (int i = 0; i < qAbs(count); ++i) {
            XTestFakeButtonEvent(dpy, btn, True, CurrentTime);
            XFlush(dpy);
            XTestFakeButtonEvent(dpy, btn, False, CurrentTime);
            XFlush(dpy);
            QThread::msleep(5);
        }
        XCloseDisplay(dpy);
    };
    if (scrollY > 0) scrollNotches(5, scrollY);   // down
    else if (scrollY < 0) scrollNotches(4, -scrollY);  // up
    if (scrollX > 0) scrollNotches(7, scrollX);   // right
    else if (scrollX < 0) scrollNotches(6, -scrollX);  // left
#elif defined(Q_OS_MACOS)
    {
        qreal dpr = 1.0;
        QScreen* primary = QGuiApplication::primaryScreen();
        if (primary) {
            dpr = primary->devicePixelRatio();
            QScreen* s = QGuiApplication::screenAt(QPointF(px / dpr, py / dpr).toPoint());
            if (s) dpr = s->devicePixelRatio();
        }
        CGPoint pt = CGPointMake(px / dpr, py / dpr);
        CGEventRef move = CGEventCreateMouseEvent(nullptr, kCGEventMouseMoved, pt, 0);
        if (move) { CGEventPost(kCGHIDEventTap, move); CFRelease(move); }
        QThread::msleep(10);
    }
    // macOS: CGScrollPhase. Positive = up/left in CGEvent API, so negate for natural feel.
    if (scrollY != 0) {
        CGEventRef e = CGEventCreateScrollWheelEvent2(nullptr, kCGScrollEventUnitLine, 1, -scrollY, 0);
        if (e) { CGEventPost(kCGHIDEventTap, e); CFRelease(e); }
    }
    if (scrollX != 0) {
        CGEventRef e = CGEventCreateScrollWheelEvent2(nullptr, kCGScrollEventUnitLine, 2, 0, -scrollX);
        if (e) { CGEventPost(kCGHIDEventTap, e); CFRelease(e); }
    }
#else
    Q_UNUSED(scrollX) Q_UNUSED(scrollY)
    errorOut = QStringLiteral("当前平台不支持鼠标滚轮模拟");
    return {};
#endif
    noteAiInjectedInput();
    if (restoreCursor) restoreCursorIfRequested(preCursor);
    s_lastAiCursorPos = QCursor::pos();
    return QStringLiteral("{\"ok\":true,\"screen\":%1,\"method\":\"sendinput\",\"cursor_restored\":%2}")
        .arg(screenIndexOf(screen))
        .arg(restoreCursor ? QStringLiteral("true") : QStringLiteral("false"));
}

// ── 单键按下+抬起（支持修饰键组合，如 ctrl+c） ──
// Win32: SendInput + VK_xxx
// Linux: X11 keysym → keycode + XTestFakeKeyEvent
// macOS: CGEventCreateKeyboardEvent + keycode（macOS keycode 表硬编码）
QString FileToolEngine::executeKeyPress(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("key_press"), errorOut);
    if (!errorOut.isEmpty()) return {};

    QString keySpec = args.value(QStringLiteral("key")).toString().trimmed().toLower();
    if (keySpec.isEmpty()) {
        errorOut = QStringLiteral("key is required");
        return {};
    }
    int holdMs = args.value(QStringLiteral("hold_ms")).toInt(50);
    if (holdMs < 0) holdMs = 0;
    // 钳制上限：主线程同步执行（同 delay_ms），防御超长值冻结 UI
    if (holdMs > 2000) holdMs = 2000;
    // repeat：连按次数（Tab/方向键翻页、步进器等）。上限 30：主线程同步执行，
    // 30 × (hold 50ms + gap 50ms) 已是 3 秒量级，再长应该让模型分多轮调用。
    int repeat = intFromJsonTolerant(args.value(QStringLiteral("repeat")), 1);
    if (repeat < 1) repeat = 1;
    if (repeat > 30) repeat = 30;
    int gapMs = intFromJsonTolerant(args.value(QStringLiteral("delay_ms")), 50);
    if (gapMs < 0) gapMs = 0;
    if (gapMs > 2000) gapMs = 2000;
    // repeat 的 30 次上限单看没问题，但每一次循环是两个睡眠、各自还能到 2s —— 乘积最坏
    // 30 × (2000 + 2000) = 120 秒主线程停摆（本工具 SyncMainThread，期间界面全停）。
    // 所以按总预算反推：先压单次循环时长，再截断次数。次数被截断时结果里回显的就是
    // 实际执行值，模型据此自行分多轮。
    constexpr int kMaxKeyPressBlockingMs = 2000;
    if (gapMs + holdMs > kMaxKeyPressBlockingMs) {
        const int half = kMaxKeyPressBlockingMs / 2;
        holdMs = qMin(holdMs, half);
        gapMs = qMin(gapMs, half);
    }
    const int perRepeatMs = qMax(1, gapMs + holdMs);
    repeat = qBound(1, repeat, qMax(1, kMaxKeyPressBlockingMs / perRepeatMs));

    // 让路：用户正在用键盘/鼠标就先等（同 mouse_click）——避免两边抢同一个焦点
    const int idleBudget = args.value(QStringLiteral("wait_for_idle_ms")).toInt(1200);
    const QString yielded = yieldToActiveUser(idleBudget, QStringLiteral("key_press"));
    if (!yielded.isEmpty()) { errorOut = yielded; return {}; }

    // 解析组合键：'ctrl+c' → ['ctrl', 'c']
    QStringList parts = keySpec.split('+', Qt::SkipEmptyParts);
    if (parts.isEmpty()) {
        errorOut = QStringLiteral("invalid key spec");
        return {};
    }
    QStringList modifiers;
    QString mainKey;
    for (const auto& p : parts) {
        QString s = p.trimmed();
        if (s == QStringLiteral("ctrl") || s == QStringLiteral("control")) modifiers << QStringLiteral("ctrl");
        else if (s == QStringLiteral("shift")) modifiers << QStringLiteral("shift");
        else if (s == QStringLiteral("alt") || s == QStringLiteral("option")) modifiers << QStringLiteral("alt");
        else if (s == QStringLiteral("meta") || s == QStringLiteral("cmd") || s == QStringLiteral("super") || s == QStringLiteral("win")) modifiers << QStringLiteral("meta");
        else mainKey = s;
    }
    if (mainKey.isEmpty()) {
        // 仅修饰键（如 'shift'），按一次
        mainKey = parts.last().trimmed();
    }

#ifdef Q_OS_WIN
    auto vkFromName = [](const QString& name) -> WORD {
        static const QHash<QString, WORD> table = {
            {"enter", VK_RETURN}, {"return", VK_RETURN},
            {"tab", VK_TAB}, {"escape", VK_ESCAPE}, {"esc", VK_ESCAPE},
            {"backspace", VK_BACK}, {"delete", VK_DELETE}, {"del", VK_DELETE},
            {"space", VK_SPACE}, {"home", VK_HOME}, {"end", VK_END},
            {"pageup", VK_PRIOR}, {"pagedown", VK_NEXT},
            {"up", VK_UP}, {"down", VK_DOWN}, {"left", VK_LEFT}, {"right", VK_RIGHT},
            {"insert", VK_INSERT}, {"printscreen", VK_SNAPSHOT},
            {"scrolllock", VK_SCROLL}, {"pause", VK_PAUSE},
            {"capslock", VK_CAPITAL}, {"numlock", VK_NUMLOCK},
            {"lctrl", VK_LCONTROL}, {"rctrl", VK_RCONTROL},
            {"lshift", VK_LSHIFT}, {"rshift", VK_RSHIFT},
            {"lalt", VK_LMENU}, {"ralt", VK_RMENU},
            {"lwin", VK_LWIN}, {"rwin", VK_RWIN},
            // 裸修饰键名：'shift+shift' 之类「仅修饰键按一次」的调用以修饰键作主键
            // （工具描述给过该示例，此前 Windows 键表缺裸名会报 unknown key —— BUG-2）
            {"ctrl", VK_CONTROL}, {"control", VK_CONTROL},
            {"shift", VK_SHIFT},
            {"alt", VK_MENU},
            {"meta", VK_LWIN}, {"cmd", VK_LWIN}, {"win", VK_LWIN},
            {"f1", VK_F1}, {"f2", VK_F2}, {"f3", VK_F3}, {"f4", VK_F4},
            {"f5", VK_F5}, {"f6", VK_F6}, {"f7", VK_F7}, {"f8", VK_F8},
            {"f9", VK_F9}, {"f10", VK_F10}, {"f11", VK_F11}, {"f12", VK_F12},
            {"f13", VK_F13}, {"f14", VK_F14}, {"f15", VK_F15}, {"f16", VK_F16},
            {"f17", VK_F17}, {"f18", VK_F18}, {"f19", VK_F19}, {"f20", VK_F20},
            {"f21", VK_F21}, {"f22", VK_F22}, {"f23", VK_F23}, {"f24", VK_F24},
            {"grave", VK_OEM_3},       // ` ~
            {"minus", VK_OEM_MINUS},   // - _
            {"equal", VK_OEM_PLUS},    // = +
            {"lbracket", VK_OEM_4},    // [ {
            {"rbracket", VK_OEM_6},    // ] }
            {"backslash", VK_OEM_5},   // \ |
            {"semicolon", VK_OEM_1},   // ; :
            {"quote", VK_OEM_7},       // ' "
            {"comma", VK_OEM_COMMA},   // , <
            {"period", VK_OEM_PERIOD}, // . >
            {"slash", VK_OEM_2},       // / ?
        };
        if (table.contains(name)) return table.value(name);
        if (name.length() == 1) {
            QChar c = name[0];
            if (c.isDigit()) return '0' + c.digitValue();
            if (c.isLetter()) return QChar(c).toUpper().toLatin1();
            return static_cast<WORD>(c.toLatin1());
        }
        return 0;
    };
    auto sendVk = [](WORD vk, bool down) {
        INPUT in = {};
        in.type = INPUT_KEYBOARD;
        in.ki.wVk = vk;
        in.ki.wScan = 0;
        in.ki.dwFlags = down ? 0 : KEYEVENTF_KEYUP;
        SendInput(1, &in, sizeof(INPUT));
    };
    // 修饰键映射
    auto modVk = [](const QString& mod) -> WORD {
        if (mod == QStringLiteral("ctrl")) return VK_CONTROL;
        if (mod == QStringLiteral("shift")) return VK_SHIFT;
        if (mod == QStringLiteral("alt")) return VK_MENU;
        if (mod == QStringLiteral("meta")) return VK_LWIN;
        return 0;
    };
    // 按下修饰键
    QList<WORD> modVks;
    for (const auto& m : modifiers) {
        WORD vk = modVk(m);
        if (vk) { sendVk(vk, true); modVks.append(vk); }
    }
    // 按下主键
    WORD mainVk = vkFromName(mainKey);
    if (mainVk == 0) {
        errorOut = QStringLiteral("unknown key: %1").arg(mainKey);
        // 抬起已按下的修饰键
        for (WORD vk : modVks) sendVk(vk, false);
        return {};
    }
    // repeat 次连按：修饰键全程按住（每次重按会触发系统"粘滞键"误判）
    for (int r = 0; r < repeat; ++r) {
        if (r > 0) QThread::msleep(gapMs > 0 ? gapMs : 50);
        sendVk(mainVk, true);
        QThread::msleep(holdMs > 0 ? holdMs : 50);
        sendVk(mainVk, false);
    }
    // 反序抬起修饰键
    for (int i = modVks.size() - 1; i >= 0; --i) sendVk(modVks[i], false);
#elif defined(Q_OS_LINUX)
    auto symFromName = [](const QString& name) -> KeySym {
        static const QHash<QString, KeySym> table = {
            {"enter", XK_Return}, {"return", XK_Return},
            {"tab", XK_Tab}, {"escape", XK_Escape}, {"esc", XK_Escape},
            {"backspace", XK_BackSpace}, {"delete", XK_Delete}, {"del", XK_Delete},
            {"space", XK_space}, {"home", XK_Home}, {"end", XK_End},
            {"pageup", XK_Page_Up}, {"pagedown", XK_Page_Down},
            {"up", XK_Up}, {"down", XK_Down}, {"left", XK_Left}, {"right", XK_Right},
            {"insert", XK_Insert}, {"printscreen", XK_Print},
            {"scrolllock", XK_Scroll_Lock}, {"pause", XK_Pause},
            {"capslock", XK_Caps_Lock}, {"numlock", XK_Num_Lock},
            {"f1", XK_F1}, {"f2", XK_F2}, {"f3", XK_F3}, {"f4", XK_F4},
            {"f5", XK_F5}, {"f6", XK_F6}, {"f7", XK_F7}, {"f8", XK_F8},
            {"f9", XK_F9}, {"f10", XK_F10}, {"f11", XK_F11}, {"f12", XK_F12},
            {"f13", XK_F13}, {"f14", XK_F14}, {"f15", XK_F15}, {"f16", XK_F16},
            {"f17", XK_F17}, {"f18", XK_F18}, {"f19", XK_F19}, {"f20", XK_F20},
            {"f21", XK_F21}, {"f22", XK_F22}, {"f23", XK_F23}, {"f24", XK_F24},
            {"grave", XK_grave}, {"minus", XK_minus}, {"equal", XK_equal},
            {"lbracket", XK_bracketleft}, {"rbracket", XK_bracketright},
            {"backslash", XK_backslash}, {"semicolon", XK_semicolon},
            {"quote", XK_apostrophe}, {"comma", XK_comma},
            {"period", XK_period}, {"slash", XK_slash},
            {"ctrl", XK_Control_L}, {"shift", XK_Shift_L},
            {"alt", XK_Alt_L}, {"meta", XK_Super_L},
        };
        if (table.contains(name)) return table.value(name);
        if (name.length() == 1) {
            char c = name[0].toLatin1();
            if (c) return XStringToKeysym(QByteArray(1, c).constData());
        }
        return NoSymbol;
    };
    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) { errorOut = QStringLiteral("无法打开 X 显示"); return {}; }
    auto sendSym = [dpy](KeySym sym, bool down) {
        KeyCode code = XKeysymToKeycode(dpy, sym);
        if (code == 0) return false;
        XTestFakeKeyEvent(dpy, code, down ? True : False, CurrentTime);
        XFlush(dpy);
        return true;
    };
    // 按下修饰键
    QList<KeySym> modSyms;
    for (const auto& m : modifiers) {
        KeySym s = symFromName(m);
        if (s != NoSymbol) { sendSym(s, true); modSyms.append(s); }
    }
    KeySym mainSym = symFromName(mainKey);
    if (mainSym == NoSymbol) {
        errorOut = QStringLiteral("unknown key: %1").arg(mainKey);
        for (KeySym s : modSyms) sendSym(s, false);
        XCloseDisplay(dpy);
        return {};
    }
    for (int r = 0; r < repeat; ++r) {
        if (r > 0) QThread::msleep(gapMs > 0 ? gapMs : 50);
        sendSym(mainSym, true);
        QThread::msleep(holdMs > 0 ? holdMs : 50);
        sendSym(mainSym, false);
    }
    for (int i = modSyms.size() - 1; i >= 0; --i) sendSym(modSyms[i], false);
    XCloseDisplay(dpy);
#elif defined(Q_OS_MACOS)
    // macOS virtual keycode 表（部分）
    auto cgFromName = [](const QString& name) -> CGKeyCode {
        static const QHash<QString, CGKeyCode> table = {
            {"enter", kVK_Return}, {"return", kVK_Return},
            {"tab", kVK_Tab}, {"escape", kVK_Escape}, {"esc", kVK_Escape},
            {"delete", kVK_Delete}, {"del", kVK_Delete},
            {"backspace", kVK_Delete},
            {"space", kVK_Space},
            {"home", kVK_Home}, {"end", kVK_End},
            {"pageup", kVK_PageUp}, {"pagedown", kVK_PageDown},
            {"up", kVK_UpArrow}, {"down", kVK_DownArrow},
            {"left", kVK_LeftArrow}, {"right", kVK_RightArrow},
            {"f1", kVK_F1}, {"f2", kVK_F2}, {"f3", kVK_F3}, {"f4", kVK_F4},
            {"f5", kVK_F5}, {"f6", kVK_F6}, {"f7", kVK_F7}, {"f8", kVK_F8},
            {"f9", kVK_F9}, {"f10", kVK_F10}, {"f11", kVK_F11}, {"f12", kVK_F12},
            {"f13", kVK_F13}, {"f14", kVK_F14}, {"f15", kVK_F15}, {"f16", kVK_F16},
            {"capslock", kVK_CapsLock},
            {"grave", 50}, {"minus", 27}, {"equal", 24},
            {"lbracket", 33}, {"rbracket", 30}, {"backslash", 42},
            {"semicolon", 41}, {"quote", 39},
            {"comma", 43}, {"period", 47}, {"slash", 44},
            {"ctrl", kVK_Control}, {"control", kVK_Control},
            {"shift", kVK_Shift},
            {"alt", kVK_Option}, {"option", kVK_Option},
            {"meta", kVK_Command}, {"cmd", kVK_Command}, {"super", kVK_Command},
        };
        if (table.contains(name)) return table.value(name);
        if (name.length() == 1) {
            QChar c = name[0];
            if (c.isLetter()) {
                // a=0, b=11, c=8, d=2, ...（macOS virtual keycode 字母表）
                static const QHash<QChar, CGKeyCode> letters = {
                    {'a', kVK_ANSI_A}, {'b', kVK_ANSI_B}, {'c', kVK_ANSI_C}, {'d', kVK_ANSI_D},
                    {'e', kVK_ANSI_E}, {'f', kVK_ANSI_F}, {'g', kVK_ANSI_G}, {'h', kVK_ANSI_H},
                    {'i', kVK_ANSI_I}, {'j', kVK_ANSI_J}, {'k', kVK_ANSI_K}, {'l', kVK_ANSI_L},
                    {'m', kVK_ANSI_M}, {'n', kVK_ANSI_N}, {'o', kVK_ANSI_O}, {'p', kVK_ANSI_P},
                    {'q', kVK_ANSI_Q}, {'r', kVK_ANSI_R}, {'s', kVK_ANSI_S}, {'t', kVK_ANSI_T},
                    {'u', kVK_ANSI_U}, {'v', kVK_ANSI_V}, {'w', kVK_ANSI_W}, {'x', kVK_ANSI_X},
                    {'y', kVK_ANSI_Y}, {'z', kVK_ANSI_Z},
                };
                return letters.value(c.toLower(), 0);
            }
            if (c.isDigit()) {
                static const QHash<QChar, CGKeyCode> digits = {
                    {'0', kVK_ANSI_0}, {'1', kVK_ANSI_1}, {'2', kVK_ANSI_2}, {'3', kVK_ANSI_3},
                    {'4', kVK_ANSI_4}, {'5', kVK_ANSI_5}, {'6', kVK_ANSI_6}, {'7', kVK_ANSI_7},
                    {'8', kVK_ANSI_8}, {'9', kVK_ANSI_9},
                };
                return digits.value(c, 0);
            }
        }
        return 0;
    };
    auto sendCode = [](CGKeyCode code, bool down) {
        CGEventRef e = CGEventCreateKeyboardEvent(nullptr, code, down);
        if (e) {
            CGEventPost(kCGHIDEventTap, e);
            CFRelease(e);
        }
    };
    QList<CGKeyCode> modCodes;
    for (const auto& m : modifiers) {
        CGKeyCode c = cgFromName(m);
        if (c) { sendCode(c, true); modCodes.append(c); }
    }
    CGKeyCode mainCode = cgFromName(mainKey);
    if (mainCode == 0) {
        errorOut = QStringLiteral("unknown key: %1").arg(mainKey);
        for (CGKeyCode c : modCodes) sendCode(c, false);
        return {};
    }
    for (int r = 0; r < repeat; ++r) {
        if (r > 0) QThread::msleep(gapMs > 0 ? gapMs : 50);
        sendCode(mainCode, true);
        QThread::msleep(holdMs > 0 ? holdMs : 50);
        sendCode(mainCode, false);
    }
    for (int i = modCodes.size() - 1; i >= 0; --i) sendCode(modCodes[i], false);
#else
    Q_UNUSED(modifiers); Q_UNUSED(mainKey); Q_UNUSED(holdMs)
    Q_UNUSED(repeat); Q_UNUSED(gapMs)
    errorOut = QStringLiteral("当前平台不支持键盘按键模拟");
    return {};
#endif
    noteAiInjectedInput();
    return QStringLiteral("{\"ok\":true,\"repeat\":%1}").arg(repeat);
}

// ── 剪贴板读取（与 keyboard_type 的 clipboard 模式配对） ──
// 目标应用里先 ctrl+c，再直接取文本：读长文本/精确数值（日志、错误串、参数表）
// 比截图 OCR 可靠。仅文本，超长截断。剪贴板可能含密码等敏感内容，读取纪律见
// prompts/system_computer_use.txt（非任务需要不读）。
QString FileToolEngine::executeClipboardRead(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("clipboard_read"), errorOut);
    if (!errorOut.isEmpty()) return {};

    QClipboard* cb = QGuiApplication::clipboard();
    if (!cb) { errorOut = QStringLiteral("clipboard unavailable"); return {}; }
    QString text = cb->text(QClipboard::Clipboard);
    if (text.isEmpty())
        text = cb->text(QClipboard::Selection);  // X11 中键选区（Windows/macOS 下为空）

    int maxChars = intFromJsonTolerant(args.value(QStringLiteral("max_chars")), 20000);
    if (maxChars < 1) maxChars = 1;
    if (maxChars > 100000) maxChars = 100000;

    QJsonObject r;
    r[QStringLiteral("ok")] = true;
    r[QStringLiteral("chars")] = int(text.size());
    r[QStringLiteral("truncated")] = text.size() > maxChars;
    if (text.isEmpty())
        r[QStringLiteral("note")] = QStringLiteral("clipboard holds no text — copy it in the target app first (key_press 'ctrl+c')");
    r[QStringLiteral("text")] = text.left(maxChars);
    return QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact));
}

// ======================================================================
// P2 窗口管理 + P3 UIA 语义通道（跨平台）
//   Windows : EnumWindows / SetForegroundWindow + UIA（动态 COM，懒初始化，不链导入库）
//   Linux   : X11 EWMH（_NET_CLIENT_LIST / _NET_ACTIVE_WINDOW）；Wayland 会话优雅报错
//   macOS   : CGWindowList + AX 辅助功能 API（需系统辅助功能/屏幕录制权限）
// 共享约定：
//   - window_list 的 rect 一律全局物理像素；"screen" = screenFromIndex 约定的显示器索引
//   - "hwnd" 字段是平台窗口 id（Windows 十六进制 0x…，Linux/macOS 十进制），
//     解析统一走 parseWindowIdArg（0x 前缀按十六进制，否则按十进制）
//   - uia_tree 输出元素 rect（物理像素）+ 预计算 cx/cy（元素中心在所属屏内的比例），
//     模型可直接喂给 mouse_click(x=cx, y=cy, screen=…)
// ======================================================================

static QString uiaTruncate(const QString& s, int maxLen)
{
    const QString t = s.simplified();
    return t.size() > maxLen ? t.left(maxLen) + QStringLiteral("…") : t;
}

// 平台窗口 id 解析：'0x…' 按十六进制，纯数字按十进制（再容错一次无前缀十六进制）
static bool parseWindowIdArg(const QString& raw, quint64* outId, QString* errorOut)
{
    const QString s = raw.trimmed();
    bool ok = false;
    quint64 v = 0;
    if (s.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive)) {
        v = s.mid(2).toULongLong(&ok, 16);
    } else {
        v = s.toULongLong(&ok, 10);
        if (!ok) v = s.toULongLong(&ok, 16);
    }
    if (!ok || v == 0) {
        if (errorOut) *errorOut = QStringLiteral("invalid window id '%1' — call window_list first").arg(raw);
        return false;
    }
    *outId = v;
    return true;
}

// 屏幕清单（window_list 附带）：模型据此知道每个 screen 索引对应哪块显示器
static QJsonArray screensInfoJson()
{
    QJsonArray arr;
    QScreen* primary = QGuiApplication::primaryScreen();
    QList<QScreen*> ordered;
    if (primary) ordered.append(primary);
    for (QScreen* s : QGuiApplication::screens())
        if (s != primary) ordered.append(s);
    for (int i = 0; i < ordered.size(); ++i) {
        QScreen* s = ordered[i];
        const QRect g = s->geometry();
        QJsonObject so;
        so[QStringLiteral("index")] = i;
        so[QStringLiteral("logical_xywh")] = QJsonArray{g.x(), g.y(), g.width(), g.height()};
        const QSize sPhys = screenPhysicalSize(s);   // 与 screenshot/mouse 用同一份换算（±1px 取整一致）
        so[QStringLiteral("physical_w")] = sPhys.width();
        so[QStringLiteral("physical_h")] = sPhys.height();
        so[QStringLiteral("primary")] = (i == 0);
        arr.append(so);
    }
    return arr;
}

// window_list 结果统一尾部（跨平台共用）
static QString windowListResultJson(const QJsonArray& windows)
{
    QJsonObject out;
    out[QStringLiteral("screens")] = screensInfoJson();
    out[QStringLiteral("windows")] = windows;
    out[QStringLiteral("count")] = windows.size();
    out[QStringLiteral("note")] = QStringLiteral(
        "Top-level visible windows; rect is PHYSICAL pixels (global desktop). 'screen' = monitor index (see 'screens'). "
        "'hwnd' is the platform window id (Windows: hex '0x…'; Linux/macOS: decimal). "
        "Workflow: window_activate(hwnd) -> interact with mouse_click/keyboard_type using screen=<that window's screen> "
        "and RATIOS relative to that screen. Pass 'filter' to narrow by title substring.");
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

#ifdef Q_OS_WIN

// ── 动态 COM 加载器（P3 关键设计）──
// ole32/oleaut32 用 LoadLibrary/GetProcAddress 解析，不链任何导入库；
// COM 只在 uia_tree 被调用时 CoInitializeEx（每次调用自平衡 CoUninitialize），
// 不调用 uia_tree 时进程全程不初始化 COM、不加载 UIA 组件。
struct DynamicComApi
{
    using CoInitializeExFn = HRESULT(WINAPI*)(LPVOID, DWORD);
    using CoUninitializeFn = void(WINAPI*)();
    using CoCreateInstanceFn = HRESULT(WINAPI*)(REFCLSID, LPUNKNOWN, DWORD, REFIID, LPVOID*);
    using SysFreeStringFn = void(WINAPI*)(BSTR);
    // uia_action 的 set_value 要构造 BSTR
    using SysAllocStringLenFn = BSTR(WINAPI*)(const OLECHAR*, UINT);
    // Win8.1+：进程级 MTA 常驻锚（见 instance() 内的调用原因）
    using CoIncrementMTAUsageFn = HRESULT(WINAPI*)(DWORD_PTR*);

    CoInitializeExFn coInit = nullptr;
    CoUninitializeFn coUninit = nullptr;
    CoCreateInstanceFn coCreate = nullptr;
    SysFreeStringFn sysFree = nullptr;
    SysAllocStringLenFn sysAllocLen = nullptr;
    CoIncrementMTAUsageFn coIncrementMtaUsage = nullptr;

    static DynamicComApi& instance()
    {
        static DynamicComApi api;
        static bool attempted = false;
        if (!attempted) {
            attempted = true;
            if (HMODULE ole32 = LoadLibraryW(L"ole32.dll")) {
                api.coInit = (CoInitializeExFn)GetProcAddress(ole32, "CoInitializeEx");
                api.coUninit = (CoUninitializeFn)GetProcAddress(ole32, "CoUninitialize");
                api.coCreate = (CoCreateInstanceFn)GetProcAddress(ole32, "CoCreateInstance");
                api.coIncrementMtaUsage = (CoIncrementMTAUsageFn)GetProcAddress(ole32, "CoIncrementMTAUsage");
                // MTA 常驻锚：UiaElementCache 跨调用持有 IUIAutomationElement*（UIA 代理），
                // 公寓一旦完全拆卸（所有 CoInitializeEx 配平、池线程退出），代理内部连接随之
                // 失效，下次 beginScan 的 Release / uia_action 的 Pattern 调用打在死代理上就是
                // c0000374 这类堆损坏。一次 CoIncrementMTAUsage 让 MTA 随进程存活，缓存元素
                // 终身合法。只在首次 UIA 调用时装载/锚定，"不调用就不加载 COM"策略不变。
                if (api.coIncrementMtaUsage) {
                    DWORD_PTR mtaCookie = 0;
                    api.coIncrementMtaUsage(&mtaCookie);
                }
            }
            if (HMODULE oleaut = LoadLibraryW(L"oleaut32.dll")) {
                api.sysFree = (SysFreeStringFn)GetProcAddress(oleaut, "SysFreeString");
                api.sysAllocLen = (SysAllocStringLenFn)GetProcAddress(oleaut, "SysAllocStringLen");
            }
        }
        return api;
    }
};

// 知名 GUID 手工定义（避免依赖 uuid.lib / uiautomationcore.lib 的符号）
static const GUID kCLSID_CUIAutomation =
    { 0xff48dba4, 0x60ef, 0x4201, { 0xaa, 0x87, 0x54, 0x10, 0x3e, 0xef, 0x59, 0x4e } };
static const GUID kIID_IUIAutomation =
    { 0x30cbe57d, 0xd9d0, 0x452a, { 0xab, 0x13, 0x7a, 0xc5, 0xac, 0x48, 0x25, 0xee } };
static const GUID kIID_IUIAutomationValuePattern =
    { 0xa94cd8b1, 0x0844, 0x4cd6, { 0x9d, 0x2d, 0x64, 0x05, 0x37, 0xab, 0x39, 0xec } };
// uia_action 用到的 Pattern IID。数值取自 Windows SDK 10.0.26100 的 UIAutomationClient.h
// （与上面同理：只取 GUID 常量，不链 uiautomationcore.lib）
static const GUID kIID_IUIAutomationInvokePattern =
    { 0xfb377fbe, 0x8ea6, 0x46d5, { 0x9c, 0x73, 0x64, 0x99, 0x64, 0x2d, 0x30, 0x59 } };
static const GUID kIID_IUIAutomationTogglePattern =
    { 0x94cf8058, 0x9b8d, 0x4ab9, { 0x8b, 0xfd, 0x4c, 0xd0, 0xa3, 0x3c, 0x8c, 0x70 } };
static const GUID kIID_IUIAutomationExpandCollapsePattern =
    { 0x619be086, 0x1f4e, 0x4ee4, { 0xba, 0xfa, 0x21, 0x01, 0x28, 0x73, 0x87, 0x30 } };
static const GUID kIID_IUIAutomationSelectionItemPattern =
    { 0xa8efa66a, 0x0fda, 0x421a, { 0x91, 0x94, 0x38, 0x02, 0x1f, 0x35, 0x78, 0xea } };
static const GUID kIID_IUIAutomationScrollItemPattern =
    { 0xb488300f, 0xd015, 0x4f19, { 0x9c, 0x29, 0xbb, 0x59, 0x5e, 0x36, 0x45, 0xef } };
static const GUID kIID_IUIAutomationRangeValuePattern =
    { 0x59213f4f, 0x7346, 0x49e5, { 0xb1, 0x20, 0x80, 0x55, 0x59, 0x87, 0xa1, 0x48 } };

static QString uiaControlTypeName(int typeId)
{
    switch (typeId) {
    case 50000: return QStringLiteral("button");
    case 50001: return QStringLiteral("calendar");
    case 50002: return QStringLiteral("checkbox");
    case 50003: return QStringLiteral("combobox");
    case 50004: return QStringLiteral("edit");
    case 50005: return QStringLiteral("hyperlink");
    case 50006: return QStringLiteral("image");
    case 50007: return QStringLiteral("listitem");
    case 50008: return QStringLiteral("list");
    case 50009: return QStringLiteral("menu");
    case 50010: return QStringLiteral("menubar");
    case 50011: return QStringLiteral("menuitem");
    case 50012: return QStringLiteral("progressbar");
    case 50013: return QStringLiteral("radiobutton");
    case 50014: return QStringLiteral("scrollbar");
    case 50015: return QStringLiteral("slider");
    case 50016: return QStringLiteral("spinner");
    case 50017: return QStringLiteral("statusbar");
    case 50018: return QStringLiteral("tab");
    case 50019: return QStringLiteral("tabitem");
    case 50020: return QStringLiteral("text");
    case 50021: return QStringLiteral("toolbar");
    case 50022: return QStringLiteral("tooltip");
    case 50023: return QStringLiteral("tree");
    case 50024: return QStringLiteral("treeitem");
    case 50025: return QStringLiteral("custom");
    case 50026: return QStringLiteral("group");
    case 50027: return QStringLiteral("pane");
    case 50028: return QStringLiteral("window");
    case 50029: return QStringLiteral("document");
    case 50030: return QStringLiteral("splitbutton");
    default: return QStringLiteral("type%1").arg(typeId);
    }
}

static QString winWindowTitle(HWND hwnd)
{
    WCHAR title[512] = {};
    GetWindowTextW(hwnd, title, 512);
    return QString::fromWCharArray(title);
}

// 窗口所属进程名（OpenProcess + QueryFullProcessImageName，权限友好）
static QString processNameOfWindow(HWND hwnd)
{
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return {};
    QString name;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (h) {
        WCHAR buf[MAX_PATH] = {};
        DWORD sz = MAX_PATH;
        if (QueryFullProcessImageNameW(h, 0, buf, &sz))
            name = QString::fromWCharArray(buf);
        CloseHandle(h);
    }
    const int slash = name.lastIndexOf(QLatin1Char('\\'));
    if (slash >= 0) name = name.mid(slash + 1);
    return name;
}

// UWP 挂起窗口是"隐身"的（IsWindowVisible 为真但被 DWM cloak），动态加载 dwmapi 查询
static bool isWindowCloaked(HWND hwnd)
{
    using DwmGetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, PVOID, DWORD);
    static DwmGetWindowAttributeFn fn = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll"))
            fn = (DwmGetWindowAttributeFn)GetProcAddress(dwm, "DwmGetWindowAttribute");
    }
    if (!fn) return false;
    const DWORD kDWMWA_CLOAKED = 14;  // dwmapi.h 里的常量，避免包含头文件
    DWORD cloaked = 0;
    return SUCCEEDED(fn(hwnd, kDWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0;
}

static QString hwndToString(HWND hwnd)
{
    return QStringLiteral("0x%1").arg(reinterpret_cast<quintptr>(hwnd), 0, 16);
}

// ── window_list：枚举可见顶层窗口 ──
struct WindowEnumPayload
{
    QString filter;
    QJsonArray windows;
};

static BOOL CALLBACK windowListEnumProc(HWND hwnd, LPARAM lParam)
{
    auto* payload = reinterpret_cast<WindowEnumPayload*>(lParam);
    if (!IsWindowVisible(hwnd)) return TRUE;
    if (GetWindowLongPtrW(hwnd, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) return TRUE;
    if (isWindowCloaked(hwnd)) return TRUE;
    const QString title = winWindowTitle(hwnd).trimmed();
    if (title.isEmpty()) return TRUE;
    RECT rc = {};
    if (!GetWindowRect(hwnd, &rc)) return TRUE;
    if (rc.right - rc.left < 60 || rc.bottom - rc.top < 40) return TRUE;  // 过滤残影/极小窗口
    if (!payload->filter.isEmpty() && !title.contains(payload->filter, Qt::CaseInsensitive)) return TRUE;

    QJsonObject w;
    w[QStringLiteral("hwnd")] = hwndToString(hwnd);
    w[QStringLiteral("title")] = uiaTruncate(title, 120);
    w[QStringLiteral("process")] = processNameOfWindow(hwnd);
    WINDOWPLACEMENT wp = {};
    wp.length = sizeof(wp);
    GetWindowPlacement(hwnd, &wp);
    w[QStringLiteral("minimized")] = (wp.showCmd == SW_SHOWMINIMIZED);
    w[QStringLiteral("maximized")] = (wp.showCmd == SW_SHOWMAXIMIZED);
    QJsonObject rect;
    rect[QStringLiteral("x")] = static_cast<int>(rc.left);
    rect[QStringLiteral("y")] = static_cast<int>(rc.top);
    rect[QStringLiteral("w")] = static_cast<int>(rc.right - rc.left);
    rect[QStringLiteral("h")] = static_cast<int>(rc.bottom - rc.top);
    w[QStringLiteral("rect")] = rect;  // 全局物理像素
    w[QStringLiteral("screen")] = screenIndexForPhysicalPoint(
        QPoint(static_cast<int>((rc.left + rc.right) / 2), static_cast<int>((rc.top + rc.bottom) / 2)));
    payload->windows.append(w);
    return TRUE;
}

// ── UIA 元素缓存（uia_tree → uia_action / Set-of-Mark 标记叠加共用） ──
// uia_tree 每次调用重建：JSON 里的 "idx" → 元素指针 + 几何副本。
//  - 元素指针额外 AddRef 一份（遍历循环原有的 Release 语义不变，缓存独立持有）；
//  - 几何/名称/类型存纯数据副本：截图的标记叠加在主线程（STA）只读副本，不跨
//    apartment 调 COM（UIA 元素是在 QtConcurrent 池线程的 MTA 里取的）；
//  - 元素随时可能失效（窗口关闭/列表刷新）：uia_action 拿到 HRESULT 失败即提示重扫。
// 并发：uia_tree / uia_action 都是 AsyncWorkerThread，可能并行；所有方法都要求
// 调用方先持有 mutex()（含整段遍历），避免 idx 半成品与元素被并发 Release。
class UiaElementCache
{
public:
    struct Entry {
        IUIAutomationElement* elem = nullptr;
        QRect rect;          // 全局物理像素（无效矩形表示不可见/无边界）
        int screen = -1;
        QString name;
        QString type;
        bool offscreen = false;
    };

    // 永不析构的堆对象（故意"泄漏"一份）：函数局部 static 会在进程退出的静态析构
    // 阶段被销毁，而那时 QtConcurrent 池线程可能正跑着 ui_probe/uia_tree —— 锁与哈希表
    // 已销毁却仍被访问就是 UB，表现为"关助手/退程序时偶发崩溃"。这块缓存只在进程存活
    // 期内有意义，与其算准销毁时机，不如根本不销毁。
    static UiaElementCache& instance() { static UiaElementCache* c = new UiaElementCache; return *c; }

    QMutex& mutex() { return m_mutex; }   // 所有访问须持锁

    void beginScan(quintptr hwnd)          // 须持锁
    {
        for (auto& e : m_byIdx) if (e.elem) e.elem->Release();
        m_byIdx.clear();
        m_hwnd = hwnd;
        m_nextIdx = 0;
    }

    int add(const Entry& e)                // 须持锁
    {
        Entry copy = e;
        if (copy.elem) copy.elem->AddRef();
        const int idx = m_nextIdx++;
        m_byIdx.insert(idx, copy);
        return idx;
    }

    Entry* find(int idx)                   // 须持锁
    {
        auto it = m_byIdx.find(idx);
        return it == m_byIdx.end() ? nullptr : &it.value();
    }

    QVector<QPair<int, Entry>> marksForScreen(int screenIdx)   // 须持锁
    {
        QVector<QPair<int, Entry>> out;
        for (auto it = m_byIdx.constBegin(); it != m_byIdx.constEnd(); ++it) {
            const Entry& e = it.value();
            if (e.screen != screenIdx || e.offscreen || !e.rect.isValid()) continue;
            out.append({it.key(), e});   // 副本：元素指针随副本带出但不使用，仅取几何/名称
        }
        return out;
    }

private:
    QMutex m_mutex;
    QHash<int, Entry> m_byIdx;
    quintptr m_hwnd = 0;
    int m_nextIdx = 0;
};

// ── 扫描结果：与 UiaElementCache 解耦 ──
// 为什么分开：① ui_probe 要"只看不碰"——扫目标却不能让最近一次 uia_tree 的 idx 失效；
// ② Chromium/Electron 的 a11y 树是懒加载的，uia_tree 首扫偏少时要重扫一遍取更全的那次，
//    而 idx 必须与 JSON 同源——边扫边写缓存就会出现"JSON 是第 1 遍、缓存里的元素是第 2 遍"
//    的错位，uia_action(idx) 会驱动到另一个控件上。所以先整棵扫进这里（元素各持一份引用），
//    选定之后再一次性提交进缓存。
// entries 与 nodes 一一对应（同一次遍历产出），idx = entries 的下标。
struct UiaScanResult
{
    QJsonArray nodes;
    QVector<UiaElementCache::Entry> entries;
    int collected = 0;
    int drivable = 0;        // 暴露了 uia_action 所支持 Pattern 的元素数（detectPatterns 时统计）
    bool hitNodeLimit = false;
    bool hitDepthLimit = false;

    UiaScanResult() = default;
    UiaScanResult(const UiaScanResult&) = delete;
    UiaScanResult& operator=(const UiaScanResult&) = delete;
    UiaScanResult(UiaScanResult&& o) noexcept { take(o); }
    UiaScanResult& operator=(UiaScanResult&& o) noexcept
    {
        if (this != &o) { reset(); take(o); }
        return *this;
    }
    ~UiaScanResult() { reset(); }

    void reset()
    {
        for (auto& e : entries) if (e.elem) { e.elem->Release(); e.elem = nullptr; }
        entries.clear();
        nodes = QJsonArray();
        collected = 0; drivable = 0;
        hitNodeLimit = false; hitDepthLimit = false;
    }

private:
    void take(UiaScanResult& o)
    {
        nodes = std::move(o.nodes);
        entries = std::move(o.entries);
        collected = o.collected; drivable = o.drivable;
        hitNodeLimit = o.hitNodeLimit; hitDepthLimit = o.hitDepthLimit;
        o.entries.clear();      // 所有权已转移：别让 o 的析构再 Release 一遍
        o.nodes = QJsonArray();
        o.collected = 0; o.drivable = 0;
        o.hitNodeLimit = false; o.hitDepthLimit = false;
    }
};

// 元素是否暴露了 uia_action 支持的语义入口（与该工具的动作集合一一对应）。
// 用 GetCurrentPattern（只要 IUnknown）而不是 GetCurrentPatternAs（要 IID）：
// 这里只关心"能不能驱动"，不关心最后拿到哪个接口。
static bool uiaElementDrivable(IUIAutomationElement* elem)
{
    static const PATTERNID kDrivablePatterns[] = {
        UIA_InvokePatternId, UIA_ValuePatternId, UIA_TogglePatternId,
        UIA_ExpandCollapsePatternId, UIA_SelectionItemPatternId,
        UIA_RangeValuePatternId, UIA_ScrollItemPatternId,
    };
    for (PATTERNID pid : kDrivablePatterns) {
        IUnknown* unk = nullptr;
        if (SUCCEEDED(elem->GetCurrentPattern(pid, &unk)) && unk) { unk->Release(); return true; }
    }
    return false;
}

// ── uia_tree / ui_probe 共用的 ControlView 树遍历 ──
struct UiaWalkCtx
{
    IUIAutomationTreeWalker* walker = nullptr;
    UiaScanResult* scan = nullptr;
    int maxNodes = 100;
    int maxDepth = 4;
    bool detectPatterns = false;   // 只有 ui_probe 需要统计"可驱动元素"，其余调用不付这份代价
};

static void uiaWalkElement(IUIAutomationElement* elem, int depth, UiaWalkCtx& ctx)
{
    if (!elem || !ctx.scan || depth > ctx.maxDepth || ctx.scan->collected >= ctx.maxNodes) return;

    BSTR name = nullptr, autoId = nullptr, clsName = nullptr;
    CONTROLTYPEID ctype = UIA_CustomControlTypeId;
    RECT rc = {};
    BOOL offscreen = FALSE;
    elem->get_CurrentName(&name);
    elem->get_CurrentAutomationId(&autoId);
    elem->get_CurrentClassName(&clsName);
    elem->get_CurrentControlType(&ctype);
    elem->get_CurrentBoundingRectangle(&rc);
    elem->get_CurrentIsOffscreen(&offscreen);

    DynamicComApi& com = DynamicComApi::instance();
    QJsonObject n;
    n[QStringLiteral("depth")] = depth;
    n[QStringLiteral("type")] = uiaControlTypeName(static_cast<int>(ctype));
    if (name && *name) n[QStringLiteral("name")] = uiaTruncate(QString::fromWCharArray(name), 100);
    if (autoId && *autoId) n[QStringLiteral("automation_id")] = uiaTruncate(QString::fromWCharArray(autoId), 80);
    if (clsName && *clsName) n[QStringLiteral("class")] = uiaTruncate(QString::fromWCharArray(clsName), 80);

    const int w = static_cast<int>(rc.right - rc.left);
    const int h = static_cast<int>(rc.bottom - rc.top);
    int scr = -1;
    if (w > 0 && h > 0) {
        QJsonObject rect;
        rect[QStringLiteral("x")] = static_cast<int>(rc.left);
        rect[QStringLiteral("y")] = static_cast<int>(rc.top);
        rect[QStringLiteral("w")] = w;
        rect[QStringLiteral("h")] = h;
        n[QStringLiteral("rect")] = rect;  // 全局物理像素
        scr = screenIndexForPhysicalPoint(QPoint(static_cast<int>(rc.left + w / 2), static_cast<int>(rc.top + h / 2)));
        n[QStringLiteral("screen")] = scr;
        if (scr >= 0) {
            // 预计算元素中心在该屏内的比例坐标：(物理像素 - 屏原生原点)/(dpr × 逻辑尺寸)，
            // 即 ratioToPhysicalOnScreen 的逆运算；模型可直接喂给 mouse_click(x=cx, y=cy, screen=scr)
            QScreen* target = screenFromIndex(scr);
            if (target) {
                const qreal dpr = screenDprOr1(target);
                const QRect geo = target->geometry();
                if (geo.width() > 0 && geo.height() > 0) {
                    n[QStringLiteral("cx")] = ScreenCoordMath::nativeToRatioX(geo, dpr, rc.left + w / 2.0);
                    n[QStringLiteral("cy")] = ScreenCoordMath::nativeToRatioY(geo, dpr, rc.top + h / 2.0);
                }
            }
        }
    }
    if (offscreen) n[QStringLiteral("offscreen")] = true;

    // idx + 元素引用：uia_action 按 idx 直接调用控件 Pattern，screenshot(annotate) 按 idx 画标记框。
    // 这里只入扫描结果、不碰缓存——何时提交由调用方决定（见 UiaScanResult 的注释）。
    {
        UiaElementCache::Entry ce;
        ce.elem = elem;
        if (w > 0 && h > 0)
            ce.rect = QRect(static_cast<int>(rc.left), static_cast<int>(rc.top), w, h);
        ce.screen = scr;
        ce.name = (name && *name) ? uiaTruncate(QString::fromWCharArray(name), 100) : QString();
        ce.type = uiaControlTypeName(static_cast<int>(ctype));
        ce.offscreen = (offscreen != FALSE);
        if (ctx.detectPatterns && uiaElementDrivable(elem)) ++ctx.scan->drivable;
        if (ce.elem) ce.elem->AddRef();   // 扫描结果自己持一份引用（提交时缓存会再持一份）
        n[QStringLiteral("idx")] = ctx.scan->entries.size();
        ctx.scan->entries.append(ce);
    }

    // 编辑类控件附带当前值（表单回填场景最常用）
    if (ctype == UIA_EditControlTypeId || ctype == UIA_DocumentControlTypeId || ctype == UIA_ComboBoxControlTypeId) {
        IUIAutomationValuePattern* vp = nullptr;
        if (SUCCEEDED(elem->GetCurrentPatternAs(UIA_ValuePatternId, kIID_IUIAutomationValuePattern,
                                                reinterpret_cast<void**>(&vp))) && vp) {
            BSTR val = nullptr;
            if (SUCCEEDED(vp->get_CurrentValue(&val)) && val) {
                n[QStringLiteral("value")] = uiaTruncate(QString::fromWCharArray(val), 200);
                if (com.sysFree) com.sysFree(val);
            }
            vp->Release();
        }
    }
    if (com.sysFree) {
        if (name) com.sysFree(name);
        if (autoId) com.sysFree(autoId);
        if (clsName) com.sysFree(clsName);
    }
    ctx.scan->nodes.append(n);
    ++ctx.scan->collected;
    if (ctx.scan->collected >= ctx.maxNodes) { ctx.scan->hitNodeLimit = true; return; }
    if (depth >= ctx.maxDepth) { ctx.scan->hitDepthLimit = true; return; }

    // ControlView 遍历（菜单/滚动条等非内容控件被 ControlView 过滤，比 RawView 干净）
    IUIAutomationElement* cur = nullptr;
    HRESULT hr = ctx.walker->GetFirstChildElement(elem, &cur);
    while (SUCCEEDED(hr) && cur && ctx.scan->collected < ctx.maxNodes) {
        uiaWalkElement(cur, depth + 1, ctx);
        IUIAutomationElement* next = nullptr;
        hr = ctx.walker->GetNextSiblingElement(cur, &next);
        cur->Release();
        cur = next;
    }
    if (cur) cur->Release();
}

// ── UIA 防挂死探活 ──
// UIA 连接 provider 时要向目标窗口的属主线程发同步消息（PerformOperationOnHwndThread →
// SendMessageTimeoutW），对方线程不泵消息时 UIA 内部的等待没有有效上界：目标程序一挂，
// 整个工具线程跟着永久挂死（实测现场：uia_tree 挂死在 ElementFromHandle→ConnectUsingHwnd）。
// 先用 WM_NULL 探活把"无响应窗口"挡在 UIA 之外：2 秒不应答即报错，让模型改走 screenshot。
static bool uiaProbeHwndResponsive(HWND hwnd, QString* errorOut)
{
    if (!hwnd || !IsWindow(hwnd)) return true;   // 句柄失效交给 UIA 自己报错
    DWORD_PTR sendResult = 0;
    if (SendMessageTimeoutW(hwnd, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_NORMAL,
                            2000, &sendResult))
        return true;
    *errorOut = QStringLiteral(
        "target window 0x%1 is not responding (UIA must talk to the window's thread; "
        "no reply within 2s) — the app is likely hung. Retry later or fall back to "
        "screenshot / mouse tools without UIA.")
        .arg(reinterpret_cast<quintptr>(hwnd), 0, 16);
    return false;
}

// 扫描一个窗口的 UIA 控制树（不碰 UiaElementCache；COM 由本函数自平衡初始化，
// 维持"不调用就不加载 UIA 组件"的既有策略）。
// 返回 false 时 *errorOut 已写明原因（无 UIA provider / COM 不可用 / 取不到遍历器）。
static bool uiaScanWindow(HWND hwnd, int maxDepth, int maxNodes, bool detectPatterns,
                          UiaScanResult* out, QString* errorOut)
{
    if (!uiaProbeHwndResponsive(hwnd, errorOut)) return false;
    DynamicComApi& com = DynamicComApi::instance();
    if (!com.coInit || !com.coUninit || !com.coCreate) {
        *errorOut = QStringLiteral("failed to resolve COM runtime (ole32) dynamically");
        return false;
    }
    // COM 初始化只覆盖本次调用；池线程可能已被初始化过（S_FALSE/RPC_E_CHANGED_MODE 都要处理）
    const HRESULT hrInit = com.coInit(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hrInit) && hrInit != RPC_E_CHANGED_MODE) {
        *errorOut = QStringLiteral("CoInitializeEx failed (0x%1)")
                        .arg(static_cast<quint32>(hrInit), 8, 16, QChar('0'));
        return false;
    }

    bool ok = false;
    IUIAutomation* uia = nullptr;
    const HRESULT hrCreate = com.coCreate(kCLSID_CUIAutomation, nullptr, CLSCTX_INPROC_SERVER,
                                          kIID_IUIAutomation, reinterpret_cast<void**>(&uia));
    if (SUCCEEDED(hrCreate) && uia) {
        IUIAutomationTreeWalker* walker = nullptr;
        if (SUCCEEDED(uia->get_ControlViewWalker(&walker)) && walker) {
            IUIAutomationElement* root = nullptr;
            if (SUCCEEDED(uia->ElementFromHandle(hwnd, &root)) && root) {
                UiaWalkCtx ctx;
                ctx.walker = walker;
                ctx.scan = out;
                ctx.maxDepth = maxDepth;
                ctx.maxNodes = maxNodes;
                ctx.detectPatterns = detectPatterns;
                uiaWalkElement(root, 0, ctx);
                root->Release();
                ok = true;
            } else {
                *errorOut = QStringLiteral("UIA ElementFromHandle failed — window has no UIA provider "
                                           "(games/self-drawn/legacy apps may be unsupported); fall back to screenshots");
            }
            walker->Release();
        } else {
            *errorOut = QStringLiteral("UIA ControlViewWalker unavailable");
        }
        uia->Release();
    } else {
        *errorOut = QStringLiteral("CoCreateInstance(CLSID_CUIAutomation) failed (0x%1)")
                        .arg(static_cast<quint32>(hrCreate), 8, 16, QChar('0'));
    }

    // 与 CoInitializeEx 配对（RPC_E_CHANGED_MODE 时线程既有的 COM 状态不属于本次调用）
    if (hrInit == S_OK || hrInit == S_FALSE) com.coUninit();
    return ok;
}

// 把选定的一次扫描提交进 UiaElementCache —— 之后 uia_action(idx) 与 screenshot(annotate)
// 才认这些 idx。整段持锁，与 uia_action 的"持锁做完整个动作"配对，避免半成品 idx
// 与元素被并发 Release。
static void uiaCommitScan(quintptr hwnd, const UiaScanResult& scan)
{
    UiaElementCache& cache = UiaElementCache::instance();
    QMutexLocker cacheLk(&cache.mutex());
    cache.beginScan(hwnd);
    for (const auto& e : scan.entries) cache.add(e);
}

#endif  // Q_OS_WIN

// ── Set-of-Mark 数据源：某屏上 uia_tree 元素的编号框 ──
// 只读 UiaElementCache 里的几何副本（不调 COM），故主线程截图路径可安全调用。
#ifdef Q_OS_WIN
static QVector<UiaMark> uiaMarksForScreen(int screenIdx)
{
    QVector<UiaMark> marks;
    UiaElementCache& cache = UiaElementCache::instance();
    // 主线程路径（screenshot 的 annotate）绝不能无限等锁：uia_action 在工作线程里做
    // 跨进程 COM 调用，目标卡死时能占着这把锁几十秒。宁可这次截图少画编号框，也不能
    // 让整个界面停在这儿 —— 编号框只是辅助，下一张截图自然就带上了。
    if (!cache.mutex().tryLock(250)) return marks;
    const auto entries = cache.marksForScreen(screenIdx);
    cache.mutex().unlock();
    marks.reserve(entries.size());
    for (const auto& p : entries)
        marks.append({p.first, p.second.rect, p.second.name});
    return marks;
}
#else
static QVector<UiaMark> uiaMarksForScreen(int /*screenIdx*/)
{
    // macOS(AX)/Linux 的元素缓存未实现：标记叠加暂不可用，坐标走 uia_tree 的 cx/cy
    return {};
}
#endif

#ifdef Q_OS_LINUX

// X11 错误处理器：BadWindow 等 X 错误默认会终止进程，探测/激活陈旧窗口 id 时临时屏蔽
static int x11IgnoreErrors(Display*, XErrorEvent*) { return 0; }

static QString x11WindowTitle(Display* dpy, Window w)
{
    Atom netName = XInternAtom(dpy, "_NET_WM_NAME", True);
    if (netName != None) {
        Atom type = None; int fmt = 0; unsigned long n = 0, after = 0; unsigned char* data = nullptr;
        if (XGetWindowProperty(dpy, w, netName, 0, 512, False, AnyPropertyType,
                               &type, &fmt, &n, &after, &data) == Success && data) {
            QString s = (n > 0) ? QString::fromUtf8(reinterpret_cast<const char*>(data), int(n)) : QString();
            XFree(data);
            if (!s.isEmpty()) return s;
        }
    }
    char* name = nullptr;
    QString s;
    if (XFetchName(dpy, w, &name) && name) s = QString::fromLocal8Bit(name);
    if (name) XFree(name);
    return s;
}

static QString x11ProcessName(Display* dpy, Window w)
{
    Atom netPid = XInternAtom(dpy, "_NET_WM_PID", True);
    if (netPid == None) return {};
    Atom type = None; int fmt = 0; unsigned long n = 0, after = 0; unsigned char* data = nullptr;
    if (XGetWindowProperty(dpy, w, netPid, 0, 1, False, XA_CARDINAL, &type, &fmt, &n, &after, &data) != Success || !data)
        return {};
    // Xlib：fmt=32 的属性数据按 long 数组返回（64 位平台每项 8 字节）
    const long pid = (n > 0) ? reinterpret_cast<const long*>(data)[0] : 0;
    XFree(data);
    if (pid <= 0) return {};
    QFile f(QStringLiteral("/proc/%1/comm").arg(pid));
    if (f.open(QIODevice::ReadOnly)) return QString::fromUtf8(f.readAll().trimmed());
    return {};
}

static bool x11WindowMinimized(Display* dpy, Window w)
{
    Atom wmState = XInternAtom(dpy, "WM_STATE", True);
    if (wmState == None) return false;
    Atom type = None; int fmt = 0; unsigned long n = 0, after = 0; unsigned char* data = nullptr;
    bool iconic = false;
    if (XGetWindowProperty(dpy, w, wmState, 0, 2, False, wmState, &type, &fmt, &n, &after, &data) == Success && data) {
        if (n > 0) iconic = (reinterpret_cast<const long*>(data)[0] == IconicState);
        XFree(data);
    }
    return iconic;
}

// 顶层窗口列表：优先 EWMH _NET_CLIENT_LIST（WM 管理的窗口），无 EWMH 时退化 XQueryTree
static QVector<Window> x11TopLevelWindows(Display* dpy)
{
    QVector<Window> out;
    Atom netClients = XInternAtom(dpy, "_NET_CLIENT_LIST", True);
    if (netClients != None) {
        Atom type = None; int fmt = 0; unsigned long n = 0, after = 0; unsigned char* data = nullptr;
        if (XGetWindowProperty(dpy, DefaultRootWindow(dpy), netClients, 0, 4096, False, XA_WINDOW,
                               &type, &fmt, &n, &after, &data) == Success && type == XA_WINDOW && data) {
            const Window* warr = reinterpret_cast<const Window*>(data);
            out.reserve(int(n));
            for (unsigned long i = 0; i < n; ++i) out.append(warr[i]);
            XFree(data);
            return out;
        }
    }
    Window rootRet = None, parentRet = None;
    Window* children = nullptr;
    unsigned int nChildren = 0;
    if (XQueryTree(dpy, DefaultRootWindow(dpy), &rootRet, &parentRet, &children, &nChildren) && children) {
        out.reserve(int(nChildren));
        for (unsigned int i = 0; i < nChildren; ++i) out.append(children[i]);
        XFree(children);
    }
    return out;
}

#endif  // Q_OS_LINUX

#ifdef Q_OS_MACOS

// ── macOS：CGWindowList 枚举 + AX 辅助功能 API 激活/遍历 ──
// kCGWindowName 需要"屏幕录制"权限（本应用截图功能本就需要，缺失时标题为空则跳过）；
// AX API 需要"辅助功能"权限（CGEvent 输入模拟同样需要）。

static QString cfToQString(CFTypeRef ref)
{
    if (!ref || CFGetTypeID(ref) != CFStringGetTypeID()) return {};
    return QString::fromCFString(static_cast<CFStringRef>(ref));
}

// 枚举全部层 0 窗口（菜单/Dock 等覆盖层在更高层，过滤掉）
static void macForEachWindow(const std::function<void(CFDictionaryRef info)>& fn)
{
    CFArrayRef list = CGWindowListCopyWindowInfo(kCGWindowListOptionAll, kCGNullWindowID);
    if (!list) return;
    for (CFIndex i = 0; i < CFArrayGetCount(list); ++i) {
        CFDictionaryRef info = static_cast<CFDictionaryRef>(CFArrayGetValueAtIndex(list, i));
        if (!info) continue;
        int layer = 0;
        if (CFNumberRef layerRef = static_cast<CFNumberRef>(CFDictionaryGetValue(info, kCGWindowLayer)))
            CFNumberGetValue(layerRef, kCFNumberIntType, &layer);
        if (layer != 0) continue;
        fn(info);
    }
    CFRelease(list);
}

static bool macWindowFromDict(CFDictionaryRef info, quint32* outNumber, qint32* outPid,
                              QString* outTitle, QString* outOwner, CGRect* outBounds, bool* outOnscreen)
{
    if (!info) return false;
    const QString title = cfToQString(CFDictionaryGetValue(info, kCGWindowName)).trimmed();
    if (title.isEmpty()) return false;
    if (outNumber) {
        *outNumber = 0;
        if (CFNumberRef numRef = static_cast<CFNumberRef>(CFDictionaryGetValue(info, kCGWindowNumber)))
            CFNumberGetValue(numRef, kCFNumberSInt32Type, outNumber);
    }
    if (outPid) {
        *outPid = 0;
        if (CFNumberRef pidRef = static_cast<CFNumberRef>(CFDictionaryGetValue(info, kCGWindowOwnerPID)))
            CFNumberGetValue(pidRef, kCFNumberSInt32Type, outPid);
    }
    if (outTitle) *outTitle = title;
    if (outOwner) *outOwner = cfToQString(CFDictionaryGetValue(info, kCGWindowOwnerName));
    if (outBounds) {
        *outBounds = CGRectZero;
        if (CFDictionaryRef bRef = static_cast<CFDictionaryRef>(CFDictionaryGetValue(info, kCGWindowBounds)))
            CGRectMakeWithDictionaryRepresentation(bRef, outBounds);
    }
    if (outOnscreen) {
        *outOnscreen = false;
        if (CFBooleanRef onRef = static_cast<CFBooleanRef>(CFDictionaryGetValue(info, kCGWindowIsOnscreen)))
            *outOnscreen = (onRef == kCFBooleanTrue);
    }
    return true;
}

// 按窗口号/标题子串查找（window_activate / uia_tree 的目标解析）
static bool macFindWindow(const QString& titleSubstr, quint64 windowNumber,
                          qint32* outPid, quint32* outNumber, CGRect* outBounds, QString* outTitle)
{
    bool found = false;
    macForEachWindow([&](CFDictionaryRef info) {
        if (found) return;
        quint32 num = 0; qint32 pid = 0; QString title; CGRect bounds; bool onscreen = false;
        if (!macWindowFromDict(info, &num, &pid, &title, nullptr, &bounds, &onscreen)) return;
        bool match = false;
        if (windowNumber != 0) match = (quint64(num) == windowNumber);
        else match = title.contains(titleSubstr, Qt::CaseInsensitive);
        if (!match) return;
        if (outPid) *outPid = pid;
        if (outNumber) *outNumber = num;
        if (outBounds) *outBounds = bounds;
        if (outTitle) *outTitle = title;
        found = true;
    });
    return found;
}

// 取 AX 应用的主窗口（退化：窗口列表第一个）
static AXUIElementRef macCopyAxMainWindow(AXUIElementRef app)
{
    CFTypeRef win = nullptr;
    if (AXUIElementCopyAttributeValue(app, kAXMainWindowAttribute, &win, nullptr) == kAXErrorSuccess && win)
        return static_cast<AXUIElementRef>(win);
    CFTypeRef wins = nullptr;
    if (AXUIElementCopyAttributeValue(app, kAXWindowsAttribute, &wins, nullptr) == kAXErrorSuccess && wins) {
        CFArrayRef arr = static_cast<CFArrayRef>(wins);
        if (CFArrayGetCount(arr) > 0) {
            win = const_cast<CFTypeRef>(CFArrayGetValueAtIndex(arr, 0));
            if (win) CFRetain(win);
        }
        CFRelease(wins);
    }
    return static_cast<AXUIElementRef>(win);
}

// ── uia_tree 的 macOS 实现：AX 树遍历 ──
struct MacAxWalkCtx
{
    QJsonArray nodes;
    int maxNodes = 100;
    int maxDepth = 4;
    int collected = 0;
};

static void axWalkElement(AXUIElementRef elem, int depth, MacAxWalkCtx& ctx)
{
    if (!elem || depth > ctx.maxDepth || ctx.collected >= ctx.maxNodes) return;

    QJsonObject n;
    n[QStringLiteral("depth")] = depth;

    CFTypeRef role = nullptr;
    if (AXUIElementCopyAttributeValue(elem, kAXRoleAttribute, &role, nullptr) == kAXErrorSuccess && role) {
        QString r = cfToQString(role);
        if (r.startsWith(QStringLiteral("AX"))) r.remove(0, 2);
        if (!r.isEmpty()) n[QStringLiteral("type")] = r.toLower();  // AXButton → button
        CFRelease(role);
    }
    CFTypeRef title = nullptr;
    if (AXUIElementCopyAttributeValue(elem, kAXTitleAttribute, &title, nullptr) == kAXErrorSuccess && title) {
        const QString t = cfToQString(title);
        if (!t.isEmpty()) n[QStringLiteral("name")] = uiaTruncate(t, 100);
        CFRelease(title);
    }
    // 不少控件的文本在 value 属性（静态文本/输入框）
    CFTypeRef val = nullptr;
    if (AXUIElementCopyAttributeValue(elem, kAXValueAttribute, &val, nullptr) == kAXErrorSuccess && val) {
        if (CFGetTypeID(val) == CFStringGetTypeID()) {
            const QString v = QString::fromCFString(static_cast<CFStringRef>(val));
            if (!v.isEmpty()) {
                if (!n.contains(QStringLiteral("name"))) n[QStringLiteral("name")] = uiaTruncate(v, 100);
                n[QStringLiteral("value")] = uiaTruncate(v, 200);
            }
        }
        CFRelease(val);
    }
    // position/size 是全局 point（逻辑坐标）→ ×所在屏 dpr 转物理像素
    CGPoint pt = { 0, 0 };
    CGSize sz = { 0, 0 };
    CFTypeRef posRef = nullptr, sizeRef = nullptr;
    if (AXUIElementCopyAttributeValue(elem, kAXPositionAttribute, &posRef, nullptr) == kAXErrorSuccess && posRef) {
        AXValueGetValue(static_cast<AXValueRef>(posRef), kAXValueCGPointType, &pt);
        CFRelease(posRef);
    }
    if (AXUIElementCopyAttributeValue(elem, kAXSizeAttribute, &sizeRef, nullptr) == kAXErrorSuccess && sizeRef) {
        AXValueGetValue(static_cast<AXValueRef>(sizeRef), kAXValueCGSizeType, &sz);
        CFRelease(sizeRef);
    }
    if (sz.width > 0 && sz.height > 0) {
        const QPoint logicalCenter(int(pt.x + sz.width / 2), int(pt.y + sz.height / 2));
        QScreen* scr = QGuiApplication::screenAt(logicalCenter);
        const qreal dpr = screenDprOr1(scr);
        QJsonObject rect;
        rect[QStringLiteral("x")] = int(pt.x * dpr);
        rect[QStringLiteral("y")] = int(pt.y * dpr);
        rect[QStringLiteral("w")] = int(sz.width * dpr);
        rect[QStringLiteral("h")] = int(sz.height * dpr);
        n[QStringLiteral("rect")] = rect;
        n[QStringLiteral("screen")] = screenIndexOf(scr);
        if (scr) {
            // 比例直接用逻辑坐标算（macOS 全局 point 即 Qt 逻辑坐标）
            const QRect geo = scr->geometry();
            if (geo.width() > 0 && geo.height() > 0) {
                n[QStringLiteral("cx")] = (logicalCenter.x() - geo.x()) / double(geo.width());
                n[QStringLiteral("cy")] = (logicalCenter.y() - geo.y()) / double(geo.height());
            }
        }
    }
    ctx.nodes.append(n);
    ++ctx.collected;
    if (ctx.collected >= ctx.maxNodes || depth >= ctx.maxDepth) return;

    CFTypeRef children = nullptr;
    if (AXUIElementCopyAttributeValue(elem, kAXChildrenAttribute, &children, nullptr) == kAXErrorSuccess && children) {
        CFArrayRef arr = static_cast<CFArrayRef>(children);
        const CFIndex cnt = CFArrayGetCount(arr);
        for (CFIndex i = 0; i < cnt && ctx.collected < ctx.maxNodes; ++i) {
            const AXUIElementRef child = static_cast<AXUIElementRef>(const_cast<void*>(CFArrayGetValueAtIndex(arr, i)));
            axWalkElement(child, depth + 1, ctx);  // 数组持有引用，遍历无需 retain/release
        }
        CFRelease(children);
    }
}

#endif  // Q_OS_MACOS

// ======================================================================
// window_list（三平台）
// ======================================================================
#ifdef Q_OS_WIN
QString FileToolEngine::executeWindowList(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("window_list"), errorOut);
    if (!errorOut.isEmpty()) return {};

    WindowEnumPayload payload;
    payload.filter = args.value(QStringLiteral("filter")).toString().trimmed();
    if (!EnumWindows(windowListEnumProc, reinterpret_cast<LPARAM>(&payload))) {
        errorOut = QStringLiteral("EnumWindows failed");
        return {};
    }
    return windowListResultJson(payload.windows);
}
#elif defined(Q_OS_LINUX)
QString FileToolEngine::executeWindowList(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("window_list"), errorOut);
    if (!errorOut.isEmpty()) return {};

    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) {
        errorOut = QStringLiteral("无法打开 X 显示（Wayland 会话下无法枚举原生 Wayland 窗口）");
        return {};
    }

    const QString filter = args.value(QStringLiteral("filter")).toString().trimmed();
    QJsonArray windows;
    const QVector<Window> tops = x11TopLevelWindows(dpy);
    for (Window w : tops) {
        XWindowAttributes attr = {};
        if (!XGetWindowAttributes(dpy, w, &attr)) continue;
        if (attr.map_state != IsViewable || attr.override_redirect) continue;
        if (attr.width < 60 || attr.height < 40) continue;
        const QString title = x11WindowTitle(dpy, w).trimmed();
        if (title.isEmpty()) continue;
        if (!filter.isEmpty() && !title.contains(filter, Qt::CaseInsensitive)) continue;

        QJsonObject wo;
        wo[QStringLiteral("hwnd")] = QString::number(static_cast<qulonglong>(w));
        wo[QStringLiteral("title")] = uiaTruncate(title, 120);
        wo[QStringLiteral("process")] = x11ProcessName(dpy, w);
        wo[QStringLiteral("minimized")] = x11WindowMinimized(dpy, w);
        wo[QStringLiteral("maximized")] = false;  // EWMH maximized 省略（不影响交互主流程）
        QJsonObject rect;
        rect[QStringLiteral("x")] = attr.x; rect[QStringLiteral("y")] = attr.y;
        rect[QStringLiteral("w")] = attr.width; rect[QStringLiteral("h")] = attr.height;  // X11 像素即物理像素
        wo[QStringLiteral("rect")] = rect;
        wo[QStringLiteral("screen")] = screenIndexForPhysicalPoint(QPoint(attr.x + attr.width / 2, attr.y + attr.height / 2));
        windows.append(wo);
    }
    XCloseDisplay(dpy);
    return windowListResultJson(windows);
}
#elif defined(Q_OS_MACOS)
QString FileToolEngine::executeWindowList(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("window_list"), errorOut);
    if (!errorOut.isEmpty()) return {};

    const QString filter = args.value(QStringLiteral("filter")).toString().trimmed();
    QJsonArray windows;
    macForEachWindow([&](CFDictionaryRef info) {
        quint32 num = 0; qint32 pid = 0; QString title, owner; CGRect bounds; bool onscreen = false;
        if (!macWindowFromDict(info, &num, &pid, &title, &owner, &bounds, &onscreen)) return;
        if (!filter.isEmpty() && !title.contains(filter, Qt::CaseInsensitive)) return;
        if (bounds.size.width < 60 || bounds.size.height < 40) return;

        // bounds 为全局 point（逻辑），×所在屏 dpr 转物理（与其它平台口径一致）
        const QPoint logicalCenter(int(bounds.origin.x + bounds.size.width / 2),
                                   int(bounds.origin.y + bounds.size.height / 2));
        QScreen* scr = QGuiApplication::screenAt(logicalCenter);
        const qreal dpr = screenDprOr1(scr);
        QJsonObject wo;
        wo[QStringLiteral("hwnd")] = QString::number(num);
        wo[QStringLiteral("title")] = uiaTruncate(title, 120);
        wo[QStringLiteral("process")] = owner;
        wo[QStringLiteral("pid")] = pid;
        wo[QStringLiteral("minimized")] = !onscreen;
        wo[QStringLiteral("maximized")] = false;
        QJsonObject rect;
        rect[QStringLiteral("x")] = int(bounds.origin.x * dpr);
        rect[QStringLiteral("y")] = int(bounds.origin.y * dpr);
        rect[QStringLiteral("w")] = int(bounds.size.width * dpr);
        rect[QStringLiteral("h")] = int(bounds.size.height * dpr);
        wo[QStringLiteral("rect")] = rect;
        wo[QStringLiteral("screen")] = screenIndexOf(scr);
        windows.append(wo);
    });
    return windowListResultJson(windows);
}
#else
QString FileToolEngine::executeWindowList(const QJsonObject& /*args*/, QString& errorOut)
{
    errorOut = QStringLiteral("window_list is not supported on this platform");
    return {};
}
#endif

// ======================================================================
// window_activate（三平台）
// ======================================================================
#ifdef Q_OS_WIN
QString FileToolEngine::executeWindowActivate(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("window_activate"), errorOut);
    if (!errorOut.isEmpty()) return {};

    HWND hwnd = nullptr;
    const QString hwndStr = args.value(QStringLiteral("hwnd")).toString().trimmed();
    const QString title = args.value(QStringLiteral("title")).toString().trimmed();
    if (!hwndStr.isEmpty()) {
        quint64 wid = 0;
        if (!parseWindowIdArg(hwndStr, &wid, &errorOut)) return {};
        hwnd = reinterpret_cast<HWND>(static_cast<quintptr>(wid));
        if (!IsWindow(hwnd)) {
            errorOut = QStringLiteral("window no longer exists (stale hwnd) — call window_list again");
            return {};
        }
    } else if (!title.isEmpty()) {
        struct FindCtx { const QString* title; HWND found; };
        FindCtx fc{ &title, nullptr };
        EnumWindows([](HWND h, LPARAM lp) -> BOOL {
            auto* c = reinterpret_cast<FindCtx*>(lp);
            if (!IsWindowVisible(h)) return TRUE;
            if (winWindowTitle(h).contains(*c->title, Qt::CaseInsensitive)) { c->found = h; return FALSE; }
            return TRUE;
        }, reinterpret_cast<LPARAM>(&fc));
        hwnd = fc.found;
        if (!hwnd) {
            errorOut = QStringLiteral("no visible window title contains '%1' — call window_list for exact titles").arg(title);
            return {};
        }
    } else {
        errorOut = QStringLiteral("provide either hwnd (from window_list) or title (substring, case-insensitive)");
        return {};
    }

    // 让路：抢前台是这套工具里对用户打扰最大的一步（会把他正在用的窗口切走），
    // 所以先确认他停手了 —— 判据与 mouse/keyboard 工具同一套
    const int idleBudget = args.value(QStringLiteral("wait_for_idle_ms")).toInt(1200);
    const QString yielded = yieldToActiveUser(idleBudget, QStringLiteral("window_activate"));
    if (!yielded.isEmpty()) { errorOut = yielded; return {}; }

    const bool wasMinimized = IsIconic(hwnd) != 0;
    if (wasMinimized) ShowWindow(hwnd, SW_RESTORE);

    // 前台锁绕过：先敲一下 ALT（系统允许响应键击的进程抢前台），
    // 再附加到当前前台线程的输入队列（AttachThreadInput 经典手法）
    keybd_event(VK_MENU, 0, 0, 0);
    keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
    const DWORD foreThread = GetWindowThreadProcessId(GetForegroundWindow(), nullptr);
    const DWORD curThread = GetCurrentThreadId();
    bool attached = false;
    if (foreThread != 0 && foreThread != curThread)
        attached = AttachThreadInput(curThread, foreThread, TRUE) != 0;
    const BOOL ok = SetForegroundWindow(hwnd);
    if (attached) AttachThreadInput(curThread, foreThread, FALSE);
    BringWindowToTop(hwnd);
    noteAiInjectedInput();   // 上面那对 ALT 是 AI 注入的，别让下一次让路判定把它算成用户操作
    QThread::msleep(150);  // 等 WM_ACTIVATE 路由完成再验证
    const bool foreground = (GetForegroundWindow() == hwnd);

    RECT rc = {};
    GetWindowRect(hwnd, &rc);
    const int scr = screenIndexForPhysicalPoint(
        QPoint(static_cast<int>((rc.left + rc.right) / 2), static_cast<int>((rc.top + rc.bottom) / 2)));

    QJsonObject out;
    out[QStringLiteral("ok")] = (ok != 0) || foreground;
    out[QStringLiteral("foreground")] = foreground;
    out[QStringLiteral("hwnd")] = hwndToString(hwnd);
    out[QStringLiteral("title")] = uiaTruncate(winWindowTitle(hwnd), 120);
    out[QStringLiteral("process")] = processNameOfWindow(hwnd);
    out[QStringLiteral("minimized_restored")] = wasMinimized;
    out[QStringLiteral("screen")] = scr;
    QJsonObject rect;
    rect[QStringLiteral("x")] = static_cast<int>(rc.left);
    rect[QStringLiteral("y")] = static_cast<int>(rc.top);
    rect[QStringLiteral("w")] = static_cast<int>(rc.right - rc.left);
    rect[QStringLiteral("h")] = static_cast<int>(rc.bottom - rc.top);
    out[QStringLiteral("rect")] = rect;  // 全局物理像素
    out[QStringLiteral("note")] = foreground
        ? QStringLiteral("window is foreground on screen %1 — click with screen=%1 and RATIOS relative to that screen "
                         "(a fresh screenshot is attached below)")
              .arg(scr)
        : QStringLiteral("system foreground lock prevented activation; the window may still have been raised — "
                         "verify on the attached screenshot or retry");
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}
#elif defined(Q_OS_LINUX)
QString FileToolEngine::executeWindowActivate(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("window_activate"), errorOut);
    if (!errorOut.isEmpty()) return {};

    Display* dpy = XOpenDisplay(nullptr);
    if (!dpy) {
        errorOut = QStringLiteral("无法打开 X 显示（Wayland 会话不支持跨窗口激活）");
        return {};
    }

    const QString hwndStr = args.value(QStringLiteral("hwnd")).toString().trimmed();
    const QString title = args.value(QStringLiteral("title")).toString().trimmed();
    Window w = None;
    if (!hwndStr.isEmpty()) {
        quint64 wid = 0;
        if (!parseWindowIdArg(hwndStr, &wid, &errorOut)) { XCloseDisplay(dpy); return {}; }
        w = static_cast<Window>(wid);
    } else if (!title.isEmpty()) {
        // 允许匹配最小化窗口（激活即恢复）
        for (Window cand : x11TopLevelWindows(dpy)) {
            if (x11WindowTitle(dpy, cand).contains(title, Qt::CaseInsensitive)) { w = cand; break; }
        }
        if (w == None) {
            errorOut = QStringLiteral("no window title contains '%1' — call window_list for exact titles").arg(title);
            XCloseDisplay(dpy);
            return {};
        }
    } else {
        errorOut = QStringLiteral("provide either hwnd (from window_list) or title (substring, case-insensitive)");
        XCloseDisplay(dpy);
        return {};
    }

    // 陈旧窗口 id 会触发 X BadWindow（默认终止进程），临时屏蔽错误探测
    XSetErrorHandler(x11IgnoreErrors);
    XWindowAttributes attr = {};
    const bool exists = XGetWindowAttributes(dpy, w, &attr) != 0;
    bool requested = false;
    bool foreground = false;
    if (exists) {
        // EWMH 激活（现代 WM 的正道）；MapRaised/XRaiseWindow/XSetInputFocus 兜底
        XEvent ev = {};
        ev.xclient.type = ClientMessage;
        ev.xclient.display = dpy;
        ev.xclient.window = w;
        ev.xclient.message_type = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", False);
        ev.xclient.format = 32;
        ev.xclient.data.l[0] = 1;  // source indication: application
        ev.xclient.data.l[1] = CurrentTime;
        ev.xclient.data.l[2] = 0;
        XSendEvent(dpy, DefaultRootWindow(dpy), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &ev);
        XMapRaised(dpy, w);
        XRaiseWindow(dpy, w);
        XSetInputFocus(dpy, w, RevertToPointerRoot, CurrentTime);
        XFlush(dpy);
        requested = true;
        QThread::msleep(150);
        // 读根窗口的 _NET_ACTIVE_WINDOW 验证
        Atom activeAtom = XInternAtom(dpy, "_NET_ACTIVE_WINDOW", True);
        if (activeAtom != None) {
            Atom type = None; int fmt = 0; unsigned long n = 0, after = 0; unsigned char* data = nullptr;
            if (XGetWindowProperty(dpy, DefaultRootWindow(dpy), activeAtom, 0, 1, False, XA_WINDOW,
                                   &type, &fmt, &n, &after, &data) == Success && data) {
                if (n > 0) foreground = (reinterpret_cast<const Window*>(data)[0] == w);
                XFree(data);
            }
        }
    } else {
        errorOut = QStringLiteral("window no longer exists (stale id) — call window_list again");
    }
    XSetErrorHandler(nullptr);  // 恢复默认 X 错误处理
    XCloseDisplay(dpy);
    if (!requested) return {};

    QJsonObject out;
    out[QStringLiteral("ok")] = requested;
    out[QStringLiteral("foreground")] = foreground;
    out[QStringLiteral("hwnd")] = QString::number(static_cast<qulonglong>(w));
    out[QStringLiteral("screen")] = exists
        ? screenIndexForPhysicalPoint(QPoint(attr.x + attr.width / 2, attr.y + attr.height / 2)) : -1;
    if (exists) {
        QJsonObject rect;
        rect[QStringLiteral("x")] = attr.x; rect[QStringLiteral("y")] = attr.y;
        rect[QStringLiteral("w")] = attr.width; rect[QStringLiteral("h")] = attr.height;
        out[QStringLiteral("rect")] = rect;
    }
    out[QStringLiteral("note")] = foreground
        ? QStringLiteral("window is active on screen %1 — click with screen=%1 and RATIOS relative to that screen "
                         "(a fresh screenshot is attached below)")
              .arg(out[QStringLiteral("screen")].toInt())
        : QStringLiteral("activation requested via EWMH; the WM may have ignored it — verify on the attached screenshot");
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}
#elif defined(Q_OS_MACOS)
QString FileToolEngine::executeWindowActivate(const QJsonObject& args, QString& errorOut)
{
    ensureMainThreadForInput(QStringLiteral("window_activate"), errorOut);
    if (!errorOut.isEmpty()) return {};

    const QString hwndStr = args.value(QStringLiteral("hwnd")).toString().trimmed();
    const QString title = args.value(QStringLiteral("title")).toString().trimmed();
    quint64 number = 0;
    qint32 pid = 0;
    QString matchedTitle;
    CGRect bounds = CGRectZero;
    if (!hwndStr.isEmpty()) {
        if (!parseWindowIdArg(hwndStr, &number, &errorOut)) return {};
        if (!macFindWindow(QString(), number, &pid, nullptr, &bounds, &matchedTitle)) {
            errorOut = QStringLiteral("window not found (stale id?) — call window_list again");
            return {};
        }
    } else if (!title.isEmpty()) {
        if (!macFindWindow(title, 0, &pid, nullptr, &bounds, &matchedTitle)) {
            errorOut = QStringLiteral("no window title contains '%1' — call window_list for exact titles").arg(title);
            return {};
        }
    } else {
        errorOut = QStringLiteral("provide either hwnd (from window_list) or title (substring, case-insensitive)");
        return {};
    }

    // AX 激活：取消最小化 + raise + 置主窗口（需辅助功能权限）
    bool activated = false;
    if (AXUIElementRef app = AXUIElementCreateApplication(pid)) {
        if (AXUIElementRef win = macCopyAxMainWindow(app)) {
            AXUIElementSetAttributeValue(win, kAXMinimizedAttribute, kCFBooleanFalse);
            AXUIElementPerformAction(win, kAXRaiseAction);
            AXUIElementSetAttributeValue(win, kAXMainAttribute, kCFBooleanTrue);
            CFRelease(win);
            activated = true;
        }
        CFRelease(app);
    }
    if (!activated) {
        errorOut = QStringLiteral("AX activation failed (accessibility permission missing? window has no AX window?)");
        return {};
    }

    const QPoint logicalCenter(int(bounds.origin.x + bounds.size.width / 2),
                               int(bounds.origin.y + bounds.size.height / 2));
    QScreen* scr = QGuiApplication::screenAt(logicalCenter);
    const qreal dpr = screenDprOr1(scr);

    QJsonObject out;
    out[QStringLiteral("ok")] = true;
    out[QStringLiteral("foreground")] = activated;
    out[QStringLiteral("hwnd")] = QString::number(number);
    out[QStringLiteral("title")] = uiaTruncate(matchedTitle, 120);
    out[QStringLiteral("pid")] = pid;
    out[QStringLiteral("screen")] = screenIndexOf(scr);
    QJsonObject rect;
    rect[QStringLiteral("x")] = int(bounds.origin.x * dpr);
    rect[QStringLiteral("y")] = int(bounds.origin.y * dpr);
    rect[QStringLiteral("w")] = int(bounds.size.width * dpr);
    rect[QStringLiteral("h")] = int(bounds.size.height * dpr);
    out[QStringLiteral("rect")] = rect;  // 全局物理像素
    out[QStringLiteral("note")] = QStringLiteral(
        "window raised via AX (raise + main); verify on the attached screenshot. Click with screen=%1 and RATIOS "
        "relative to that screen.").arg(screenIndexOf(scr));
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}
#else
QString FileToolEngine::executeWindowActivate(const QJsonObject& /*args*/, QString& errorOut)
{
    errorOut = QStringLiteral("window_activate is not supported on this platform");
    return {};
}
#endif

// ======================================================================
// uia_tree / ui_probe（Windows: UIA / macOS: AX / 其它平台优雅报错）
// 必须在 AsyncWorkerThread 上执行：UIA/AX 都是跨进程调用，目标应用卡顿时会阻塞
// ======================================================================
#ifdef Q_OS_WIN

// a11y 懒加载判据：首扫节点数低于它就先等一会儿再重扫一次。
// 取 12 的依据（2026-09-20 实测）：Chromium/Electron 首扫只有 7 个（1 秒后 27 个），
// 而真正稀疏但完整的原生窗口也有 12 个上下（自家 MVisionAIAgent 实测 12）——
// 门槛放这里既救得回 Electron，又不会让原生窗口每次 uia_tree 都白等一次。
static const int kLazyA11yRetryNodes = 12;
static const int kLazyA11yRetryDelayMs = 900;

QString FileToolEngine::executeUiaTree(const QJsonObject& args, QString& errorOut)
{
    if (QThread::currentThread() == qApp->thread()) {
        errorOut = QStringLiteral("uia_tree must run on a worker thread (UIA calls can block on busy target apps)");
        return {};
    }

    HWND hwnd = nullptr;
    const QString hwndStr = args.value(QStringLiteral("hwnd")).toString().trimmed();
    if (!hwndStr.isEmpty()) {
        quint64 wid = 0;
        if (!parseWindowIdArg(hwndStr, &wid, &errorOut)) return {};
        hwnd = reinterpret_cast<HWND>(static_cast<quintptr>(wid));
        if (!IsWindow(hwnd)) {
            errorOut = QStringLiteral("window no longer exists (stale hwnd) — call window_list again");
            return {};
        }
    } else {
        hwnd = GetForegroundWindow();
        if (!hwnd) { errorOut = QStringLiteral("no foreground window; pass hwnd from window_list"); return {}; }
    }

    const int maxDepth = qBound(1, intFromJsonTolerant(args.value(QStringLiteral("max_depth")), 4), 8);
    const int maxNodes = qBound(1, intFromJsonTolerant(args.value(QStringLiteral("max_nodes")), 100), 300);

    UiaScanResult scan;
    QString scanErr;
    if (!uiaScanWindow(hwnd, maxDepth, maxNodes, /*detectPatterns=*/false, &scan, &scanErr)) {
        errorOut = scanErr;
        return {};
    }

    // Chromium/Electron 的 a11y 树是懒加载的：要等第一个 UIA 客户端连上才开始构建。
    // 实测同一窗口首扫 7 个节点、约 1 秒后 27 个（×3.9）—— 不重扫就会把 Electron 目标
    // 误判成"没有 a11y、只能靠像素点"。首扫明显偏少时等一会儿再扫一遍取更全的那次；
    // 两次的"元素引用 + JSON"是整体一起换的，所以 idx 不会与返回的 JSON 错位。
    bool rescanned = false;
    if (scan.collected < kLazyA11yRetryNodes) {
        QThread::msleep(kLazyA11yRetryDelayMs);
        UiaScanResult second;
        QString secondErr;
        if (uiaScanWindow(hwnd, maxDepth, maxNodes, false, &second, &secondErr)
            && second.collected > scan.collected) {
            scan = std::move(second);
        }
        rescanned = true;
    }
    uiaCommitScan(reinterpret_cast<quintptr>(hwnd), scan);

    QJsonObject out;
    out[QStringLiteral("window")] = uiaTruncate(winWindowTitle(hwnd), 120);
    out[QStringLiteral("hwnd")] = hwndToString(hwnd);
    out[QStringLiteral("count")] = scan.collected;
    out[QStringLiteral("truncated")] = scan.hitNodeLimit;
    out[QStringLiteral("elements")] = scan.nodes;
    if (scan.hitDepthLimit) out[QStringLiteral("depth_limited")] = true;
    if (rescanned) {
        out[QStringLiteral("a11y_lazy_rescan")] = true;
        out[QStringLiteral("rescan_note")] = QStringLiteral(
            "the first scan found very few nodes, so the tree was re-read after a short pause "
            "(Chromium/Electron build their accessibility tree lazily, only once a UIA client connects). "
            "If 'count' is still tiny the target genuinely exposes no usable tree — call ui_probe to confirm "
            "and pick a channel instead of guessing pixels.");
    }
    out[QStringLiteral("note")] = QStringLiteral(
        "Control tree via UI Automation (Windows). rect = PHYSICAL pixels (global); cx/cy = element-center RATIOS "
        "relative to the screen in 'screen' — feed them straight into mouse_click(x=cx, y=cy, screen=screen). "
        "Prefer uia_action(idx) over clicking: it drives the control through its UIA pattern (works for menus, "
        "tray icons, occluded or off-screen controls, and is immune to DPI/coordinate errors). "
        "The 'idx' values are valid until the next uia_tree call on the same window. "
        "Use type/name/automation_id to locate controls; prefer uia_tree over pixel guessing on dense UI "
        "(menus, forms, small buttons). Increase max_depth/max_nodes if the target is missing.");
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

// ── ui_probe：通道探测（只读） ──
// 目标程序不固定时没有"通用单点方案"：L2/L3/L4 能不能用取决于**目标**，不取决于我们的
// 实现水平。所以先探一次、拿到"该走哪条通道 + 为什么"，再动手。
// 只读：不注入输入、不改焦点、不覆盖 uia_tree 的 idx 缓存（扫描走 UiaScanResult）。
//
// 判据：
//   kind         顶层窗口类名 → chromium / qt / uwp / win32 / unknown
//   uia.*        控制树节点数 + 暴露 uia_action 所支持 Pattern 的元素数（含懒加载重扫）
//   elevated     OpenProcess(QUERY_LIMITED_INFORMATION) 被拒 ⇒ 目标完整性级别高于我们
//                ⇒ UIPI 会把 PostMessage 与 SendInput 一起静默丢弃
//   occluded     目标在探测点/中心点是否被别的窗口压住（AI 按截图像素点会点到上层窗口）
static QString winKindForWindowClass(const QString& cls)
{
    const QString c = cls.toLower();
    // Chromium/Electron（含 CEF / WebView2 / Firefox）：走 raw input + 自己的 hit test，
    // 基本不认合成窗口消息；a11y 树也是懒加载的
    if (c.startsWith(QLatin1String("chrome_widgetwin")) || c.contains(QLatin1String("chromerenderwidgethost"))
        || c.contains(QLatin1String("webview2")) || c.startsWith(QLatin1String("cef"))
        || c.contains(QLatin1String("mozillawindowclass")))
        return QStringLiteral("chromium");
    // Qt：QWidget 与 QML 的顶层窗口都是 QWindowIcon 系类名
    if (c.contains(QLatin1String("qwindow")))
        return QStringLiteral("qt");
    // UWP 壳：真正的 UI 在另一个进程里，壳窗口自身常常拿不到树
    if (c == QLatin1String("applicationframewindow") || c.contains(QLatin1String("ui.core.corewindow")))
        return QStringLiteral("uwp");
    if (c == QLatin1String("#32770") || c.startsWith(QLatin1String("afx"))
        || c.startsWith(QLatin1String("windowsforms")))
        return QStringLiteral("win32");
    return QStringLiteral("unknown");
}

QString FileToolEngine::executeUiProbe(const QJsonObject& args, QString& errorOut)
{
    if (QThread::currentThread() == qApp->thread()) {
        errorOut = QStringLiteral("ui_probe must run on a worker thread (UIA calls can block on busy target apps)");
        return {};
    }

    // ── 目标解析：给了 x/y 就探"那个点确实会点到谁"，否则探指定窗口/前台窗口 ──
    HWND hwnd = nullptr;
    HWND probedHit = nullptr;
    QPoint probePoint(-1, -1);
    const bool hasPoint = args.contains(QStringLiteral("x")) && args.contains(QStringLiteral("y"));
    if (hasPoint) {
        QString screenErr;
        QScreen* screen = screenFromArgs(args, &screenErr);
        if (!screen) { errorOut = screenErr; return {}; }
        const double rx = ratioFromJson(args.value(QStringLiteral("x")), -1.0);
        const double ry = ratioFromJson(args.value(QStringLiteral("y")), -1.0);
        if (rx < 0.0 || ry < 0.0 || rx > 1.0 || ry > 1.0) {
            errorOut = QStringLiteral("x and y must be screen-relative ratios in [0.0, 1.0]");
            return {};
        }
        probePoint = ratioToPhysicalOnScreen(screen, rx, ry);
        HWND root = nullptr;
        probedHit = winWindowAtPhysicalPoint(probePoint.x(), probePoint.y(), &root);
        hwnd = root;
        if (!hwnd) { errorOut = QStringLiteral("no window at that point"); return {}; }
    } else {
        const QString hwndStr = args.value(QStringLiteral("hwnd")).toString().trimmed();
        if (!hwndStr.isEmpty()) {
            quint64 wid = 0;
            if (!parseWindowIdArg(hwndStr, &wid, &errorOut)) return {};
            hwnd = reinterpret_cast<HWND>(static_cast<quintptr>(wid));
            if (!IsWindow(hwnd)) {
                errorOut = QStringLiteral("window no longer exists (stale hwnd) — call window_list again");
                return {};
            }
        } else {
            hwnd = GetForegroundWindow();
            if (!hwnd) { errorOut = QStringLiteral("no foreground window; pass hwnd from window_list"); return {}; }
        }
    }

    const int maxDepth = qBound(1, intFromJsonTolerant(args.value(QStringLiteral("max_depth")), 4), 8);
    const int maxNodes = qBound(1, intFromJsonTolerant(args.value(QStringLiteral("max_nodes")), 120), 300);

    // ── UIA 扫描（含懒加载重扫；**不提交缓存**，绝不破坏已有 idx）──
    const qint64 t0 = QDateTime::currentMSecsSinceEpoch();
    UiaScanResult scan;
    QString scanErr;
    const bool scanOk = uiaScanWindow(hwnd, maxDepth, maxNodes, /*detectPatterns=*/true, &scan, &scanErr);
    bool rescanned = false;
    if (scanOk && scan.collected < kLazyA11yRetryNodes) {
        QThread::msleep(kLazyA11yRetryDelayMs);
        UiaScanResult second;
        QString secondErr;
        if (uiaScanWindow(hwnd, maxDepth, maxNodes, true, &second, &secondErr)
            && second.collected > scan.collected)
            scan = std::move(second);
        rescanned = true;
    }
    const int scanMs = static_cast<int>(QDateTime::currentMSecsSinceEpoch() - t0);

    // ── 目标属性 ──
    WCHAR clsBuf[256] = {};
    GetClassNameW(hwnd, clsBuf, 256);
    const QString cls = QString::fromWCharArray(clsBuf);
    const QString kind = winKindForWindowClass(cls);

    // 完整性级别：能拿到 QUERY_LIMITED_INFORMATION 说明对方不高于我们；被拒
    // （ERROR_ACCESS_DENIED）说明对方提权 ⇒ UIPI 会丢掉我们发过去的一切
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    bool elevated = false;
    if (pid) {
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (h) CloseHandle(h);
        else elevated = (GetLastError() == ERROR_ACCESS_DENIED);
    }
    const bool canPost = (kind != QLatin1String("chromium")) && (kind != QLatin1String("uwp")) && !elevated;

    // ── 遮挡：那个点其实属于别人的窗口 ⇒ AI 按截图像素点就会点错 ──
    bool occluded = false;
    QString occluder;
    {
        QPoint testPt = probePoint;
        if (testPt.x() < 0) {
            RECT wr = {};
            if (GetWindowRect(hwnd, &wr))
                testPt = QPoint(static_cast<int>((wr.left + wr.right) / 2), static_cast<int>((wr.top + wr.bottom) / 2));
        }
        if (testPt.x() >= 0) {
            HWND under = nullptr;
            const HWND hit = winWindowAtPhysicalPoint(testPt.x(), testPt.y(), &under);
            if (hit && under != hwnd && !IsChild(hwnd, hit)) {
                occluded = true;
                occluder = QStringLiteral("%1 [%2]")
                               .arg(uiaTruncate(winWindowTitle(under), 60), processNameOfWindow(under));
            }
        }
    }

    // ── 推荐通道 ──
    const int nodes = scan.collected;
    const int drivable = scan.drivable;
    QString action, reason;
    QStringList notes;
    if (!scanOk && !scanErr.isEmpty()) notes << QStringLiteral("no UIA tree: %1").arg(scanErr);
    if (nodes > 0 && drivable >= 5 && drivable * 3 >= nodes) {
        action = QStringLiteral("uia");
        reason = QStringLiteral("%1 of %2 elements expose an automation pattern — uia_tree + uia_action is the "
                                "reliable path and it never touches the mouse").arg(drivable).arg(nodes);
    } else if (drivable >= 2) {
        action = QStringLiteral("uia_partial");
        reason = QStringLiteral("only %1 of %2 elements are drivable — use uia_action where it applies and "
                                "mouse_click for the rest").arg(drivable).arg(nodes);
    } else if (canPost) {
        action = QStringLiteral("postmessage");
        reason = QStringLiteral("no usable automation patterns, but this is a classic %1 window and it does not run "
                                "at a higher integrity level, so synthesized window messages reach it").arg(kind);
    } else {
        action = QStringLiteral("sendinput");
        reason = QStringLiteral("no usable automation patterns here and synthesized window messages are not an "
                                "option, so clicks have to be injected physically");
    }
    // 鼠标通道：只有"不靠 UIA"且目标接受合成消息时才建议 L2，否则维持物理注入
    const QString mouseMethod = (canPost && action != QLatin1String("uia"))
        ? QStringLiteral("window") : QStringLiteral("sendinput");
    if (kind == QLatin1String("chromium"))
        notes << QStringLiteral("Chromium/Electron ignores synthesized window messages — method='window' will not "
                                "work here; use uia_action or physical input");
    if (kind == QLatin1String("uwp"))
        notes << QStringLiteral("UWP shell: the real UI lives in another process, so the HWND-rooted tree can be "
                                "empty even when UIA works. Try the inner window from window_list, or physical input");
    if (elevated)
        notes << QStringLiteral("the target appears to run at a higher integrity level than this process: Windows "
                                "silently drops both PostMessage and SendInput from us (UIPI). Run the assistant "
                                "elevated too, or drive the target through its own UI Automation tree");
    if (occluded)
        notes << QStringLiteral("the point you asked about belongs to %1, not to the target — clicking there would "
                                "hit that window instead. Bring the target forward first, or aim at the real target")
                     .arg(occluder);
    if (rescanned)
        notes << QStringLiteral("the accessibility tree was re-read after a pause because the first scan was sparse "
                                "(Chromium/Electron build theirs lazily)");

    // 记忆结论：mouse_click(method='auto') 据此决定要不要走 L2
    rememberMouseChannelVerdict(reinterpret_cast<quintptr>(hwnd), mouseMethod);

    QJsonObject uia;
    uia[QStringLiteral("has_tree")] = (nodes > 0);
    uia[QStringLiteral("nodes")] = nodes;
    uia[QStringLiteral("drivable")] = drivable;
    uia[QStringLiteral("scan_ms")] = scanMs;
    uia[QStringLiteral("rescanned_for_lazy_a11y")] = rescanned;
    if (!scanOk && !scanErr.isEmpty()) uia[QStringLiteral("error")] = scanErr;

    QJsonObject out;
    out[QStringLiteral("window")] = uiaTruncate(winWindowTitle(hwnd), 120);
    out[QStringLiteral("hwnd")] = hwndToString(hwnd);
    out[QStringLiteral("process")] = processNameOfWindow(hwnd);
    out[QStringLiteral("class")] = uiaTruncate(cls, 80);
    out[QStringLiteral("kind")] = kind;
    out[QStringLiteral("elevated_beyond_us")] = elevated;
    out[QStringLiteral("accepts_synthesized_messages")] = canPost;
    out[QStringLiteral("occluded")] = occluded;
    out[QStringLiteral("uia")] = uia;
    if (occluded) {
        QJsonObject occ;
        occ[QStringLiteral("window")] = occluder;
        out[QStringLiteral("occluded_by")] = occ;
    }
    if (hasPoint) {
        QJsonObject pt;
        pt[QStringLiteral("physical_x")] = probePoint.x();
        pt[QStringLiteral("physical_y")] = probePoint.y();
        pt[QStringLiteral("hit_window")] = probedHit ? hwndToString(probedHit) : QString();
        pt[QStringLiteral("hit_is_target")] = !occluded;
        out[QStringLiteral("point")] = pt;
    }
    QJsonObject rec;
    rec[QStringLiteral("action")] = action;
    rec[QStringLiteral("mouse_method")] = mouseMethod;
    rec[QStringLiteral("reason")] = reason;
    out[QStringLiteral("recommended")] = rec;
    out[QStringLiteral("notes")] = QJsonArray::fromStringList(notes);
    out[QStringLiteral("note")] = QStringLiteral(
        "Read-only probe: nothing was clicked, the cursor and the keyboard focus did not move, and any previous "
        "uia_tree idx is still valid. Follow 'recommended': action='uia' -> uia_tree + uia_action(idx); "
        "mouse_method='window' -> mouse_click(method='window') delivers clicks as window messages without touching "
        "the user's cursor or focus (already remembered for method='auto'); mouse_method='sendinput' -> plain "
        "mouse_click. If occluded is true, bring the target forward first (window_activate) or the click will land "
        "on 'occluded_by'.");
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

// ── uia_action：UIA 语义动作（按 uia_tree 的 idx 直接驱动控件） ──
// 为什么需要：SendInput 是像素+焦点路径，菜单、托盘、自绘控件、混合 DPI、被遮挡/
// 滚动外的控件上天然脆弱；UIA Pattern 是应用自己导出的语义入口，命中率高一个量级，
// 且完全不受鼠标位置与缩放影响。
// 动作集合对齐各 Pattern：invoke/set_value/get_value/set_range/toggle/expand/
// collapse/select/focus/scroll_into_view。
QString FileToolEngine::executeUiaAction(const QJsonObject& args, QString& errorOut)
{
    if (QThread::currentThread() == qApp->thread()) {
        errorOut = QStringLiteral("uia_action must run on a worker thread (UIA calls can block on busy target apps)");
        return {};
    }
    const int idx = intFromJsonTolerant(args.value(QStringLiteral("idx")), -1);
    const QString action = args.value(QStringLiteral("action")).toString().trimmed().toLower();
    if (idx < 0) {
        errorOut = QStringLiteral("idx is required — take it from the latest uia_tree result");
        return {};
    }
    if (action.isEmpty()) {
        errorOut = QStringLiteral("action is required: invoke / set_value / get_value / set_range / toggle / "
                                  "expand / collapse / select / focus / scroll_into_view");
        return {};
    }

    DynamicComApi& com = DynamicComApi::instance();
    const HRESULT hrInit = com.coInit(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hrInit) && hrInit != RPC_E_CHANGED_MODE) {
        errorOut = QStringLiteral("CoInitializeEx failed (0x%1)").arg(static_cast<quint32>(hrInit), 8, 16, QChar('0'));
        return {};
    }
    struct ComScope {
        DynamicComApi& com; HRESULT hr;
        ~ComScope() { if (hr == S_OK || hr == S_FALSE) com.coUninit(); }
    } comScope{com, hrInit};

    // 只在"查表 + 取引用"这一段持锁，真正动作时已经放开：
    //   ① 并发的 uia_tree 会整体换掉 idx→元素，所以查表必须持锁；
    //   ② 但动作本身是跨进程 COM 调用，目标卡顿时 Invoke() 能阻塞几十秒。若一直持锁，
    //      主线程的 screenshot(annotate=true) 会在 uiaMarksForScreen 里等这把锁 ⇒ 界面
    //      跟着一起冻住。uia_action 本来跑在工作线程（见 ExecutionStrategyRegistry），
    //      就不该有任何拖住 GUI 的路径。AddRef 后放手：元素由我们这份引用保活，
    //      语义与"持锁做完"等价。
    IUIAutomationElement* elem = nullptr;
    QString label;
    // 解锁之后还要用 name/type/screen 填结果，所以把整条目拷一份出来；`entry` 仍保持
    // 指针形态，下方 entry->type / entry->screen 的写法就不用跟着改。
    UiaElementCache::Entry entryCopy;
    UiaElementCache::Entry* entry = &entryCopy;
    {
        UiaElementCache& cache = UiaElementCache::instance();
        QMutexLocker cacheLk(&cache.mutex());
        UiaElementCache::Entry* hit = cache.find(idx);
        if (!hit || !hit->elem) {
            errorOut = QStringLiteral("unknown element idx %1 — every uia_tree scan renumbers from 0; run uia_tree again").arg(idx);
            return {};
        }
        entryCopy = *hit;
        elem = entryCopy.elem;
        elem->AddRef();   // 自带一份引用，由下面的 ElemRef 归还（缓存自己那份不受影响）
        label = entryCopy.name.isEmpty() ? entryCopy.type : entryCopy.name;
    }
    // 持有那份 AddRef：所有 return 路径都会走析构，不必逐个补 Release
    struct ElemRef {
        IUIAutomationElement* p = nullptr;
        ~ElemRef() { if (p) p->Release(); }
    } elemRefGuard{elem};

    // 与 uia_tree 同款防挂死探活：Pattern 调用同样要经目标窗口的属主线程，
    // 目标挂死时 Invoke()/SetValue() 也会把本工作线程永久挂住
    {
        UIA_HWND rawHwnd = nullptr;
        if (SUCCEEDED(elem->get_CurrentNativeWindowHandle(&rawHwnd)) && rawHwnd
            && !uiaProbeHwndResponsive(static_cast<HWND>(rawHwnd), &errorOut))
            return {};
    }

    HRESULT hr = E_FAIL;
    QString stateDetail;
    if (action == QStringLiteral("invoke") || action == QStringLiteral("click")) {
        IUIAutomationInvokePattern* p = nullptr;
        hr = elem->GetCurrentPatternAs(UIA_InvokePatternId, kIID_IUIAutomationInvokePattern,
                                       reinterpret_cast<void**>(&p));
        if (SUCCEEDED(hr) && p) { hr = p->Invoke(); p->Release(); }
    } else if (action == QStringLiteral("set_value")) {
        const QString value = args.value(QStringLiteral("value")).toString();
        IUIAutomationValuePattern* p = nullptr;
        hr = elem->GetCurrentPatternAs(UIA_ValuePatternId, kIID_IUIAutomationValuePattern,
                                       reinterpret_cast<void**>(&p));
        if (SUCCEEDED(hr) && p) {
            BOOL readOnly = FALSE;
            p->get_CurrentIsReadOnly(&readOnly);
            if (readOnly) {
                hr = E_ACCESSDENIED;
            } else if (com.sysAllocLen) {
                BSTR b = com.sysAllocLen(reinterpret_cast<const OLECHAR*>(value.utf16()),
                                         static_cast<UINT>(value.size()));
                if (b) {
                    hr = p->SetValue(b);
                    if (com.sysFree) com.sysFree(b);
                } else {
                    hr = E_OUTOFMEMORY;
                }
            }
            if (SUCCEEDED(hr)) stateDetail = uiaTruncate(value, 200);
            p->Release();
        }
    } else if (action == QStringLiteral("get_value")) {
        IUIAutomationValuePattern* p = nullptr;
        hr = elem->GetCurrentPatternAs(UIA_ValuePatternId, kIID_IUIAutomationValuePattern,
                                       reinterpret_cast<void**>(&p));
        if (SUCCEEDED(hr) && p) {
            BSTR v = nullptr;
            hr = p->get_CurrentValue(&v);
            if (SUCCEEDED(hr) && v) {
                stateDetail = uiaTruncate(QString::fromWCharArray(v), 500);
                if (com.sysFree) com.sysFree(v);
            }
            p->Release();
        }
    } else if (action == QStringLiteral("set_range")) {
        double value = 0.0;
        bool ok = false;
        const QJsonValue vv = args.value(QStringLiteral("value"));
        if (vv.isDouble()) { value = vv.toDouble(); ok = true; }
        else if (vv.isString()) value = vv.toString().toDouble(&ok);
        if (!ok) {
            errorOut = QStringLiteral("set_range needs a numeric 'value' (slider/spinner position)");
            return {};
        }
        IUIAutomationRangeValuePattern* p = nullptr;
        hr = elem->GetCurrentPatternAs(UIA_RangeValuePatternId, kIID_IUIAutomationRangeValuePattern,
                                       reinterpret_cast<void**>(&p));
        if (SUCCEEDED(hr) && p) {
            hr = p->SetValue(value);
            if (SUCCEEDED(hr)) {
                double cur = 0.0;
                if (SUCCEEDED(p->get_CurrentValue(&cur))) stateDetail = QString::number(cur);
            }
            p->Release();
        }
    } else if (action == QStringLiteral("toggle")) {
        IUIAutomationTogglePattern* p = nullptr;
        hr = elem->GetCurrentPatternAs(UIA_TogglePatternId, kIID_IUIAutomationTogglePattern,
                                       reinterpret_cast<void**>(&p));
        if (SUCCEEDED(hr) && p) {
            hr = p->Toggle();
            ToggleState st = ToggleState_Off;
            if (SUCCEEDED(p->get_CurrentToggleState(&st)))
                stateDetail = (st == ToggleState_On) ? QStringLiteral("on")
                            : (st == ToggleState_Indeterminate) ? QStringLiteral("indeterminate")
                            : QStringLiteral("off");
            p->Release();
        }
    } else if (action == QStringLiteral("expand") || action == QStringLiteral("collapse")) {
        IUIAutomationExpandCollapsePattern* p = nullptr;
        hr = elem->GetCurrentPatternAs(UIA_ExpandCollapsePatternId, kIID_IUIAutomationExpandCollapsePattern,
                                       reinterpret_cast<void**>(&p));
        if (SUCCEEDED(hr) && p) {
            hr = (action == QStringLiteral("expand")) ? p->Expand() : p->Collapse();
            ExpandCollapseState st = ExpandCollapseState_Collapsed;
            if (SUCCEEDED(p->get_CurrentExpandCollapseState(&st)))
                stateDetail = (st == ExpandCollapseState_Expanded) ? QStringLiteral("expanded")
                            : (st == ExpandCollapseState_PartiallyExpanded) ? QStringLiteral("partially_expanded")
                            : (st == ExpandCollapseState_LeafNode) ? QStringLiteral("leaf")
                            : QStringLiteral("collapsed");
            p->Release();
        }
    } else if (action == QStringLiteral("select")) {
        IUIAutomationSelectionItemPattern* p = nullptr;
        hr = elem->GetCurrentPatternAs(UIA_SelectionItemPatternId, kIID_IUIAutomationSelectionItemPattern,
                                       reinterpret_cast<void**>(&p));
        if (SUCCEEDED(hr) && p) { hr = p->Select(); p->Release(); }
    } else if (action == QStringLiteral("focus")) {
        hr = elem->SetFocus();
    } else if (action == QStringLiteral("scroll_into_view")) {
        IUIAutomationScrollItemPattern* p = nullptr;
        hr = elem->GetCurrentPatternAs(UIA_ScrollItemPatternId, kIID_IUIAutomationScrollItemPattern,
                                       reinterpret_cast<void**>(&p));
        if (SUCCEEDED(hr) && p) { hr = p->ScrollIntoView(); p->Release(); }
    } else {
        errorOut = QStringLiteral("unknown action \"%1\": invoke / set_value / get_value / set_range / toggle / "
                                  "expand / collapse / select / focus / scroll_into_view").arg(action);
        return {};
    }

    if (FAILED(hr)) {
        // 失败的两大原因分开提示：控件不支持该 Pattern / 元素已失效（列表刷新、窗口重建）
        errorOut = QStringLiteral("uia_action %1 failed on \"%2\" (%3, hr=0x%4) — the control most likely does not "
                                  "expose this pattern, or the element is stale: re-run uia_tree and, if it still "
                                  "fails, fall back to mouse_click(cx, cy) or keyboard input.")
            .arg(action, uiaTruncate(label, 60), entry->type)
            .arg(static_cast<quint32>(hr), 8, 16, QChar('0'));
        return {};
    }

    QJsonObject out;
    out[QStringLiteral("ok")] = true;
    out[QStringLiteral("action")] = action;
    out[QStringLiteral("idx")] = idx;
    out[QStringLiteral("name")] = uiaTruncate(label, 80);
    out[QStringLiteral("type")] = entry->type;
    if (entry->screen >= 0) out[QStringLiteral("screen")] = entry->screen;
    if (!stateDetail.isEmpty()) out[QStringLiteral("state")] = stateDetail;
    out[QStringLiteral("note")] = QStringLiteral(
        "Applied through the control's UI Automation pattern (independent of mouse position, DPI and occlusion). "
        "Verify on the attached screenshot; if nothing changed, re-run uia_tree (indices/staleness) or wait for the app.");
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}
#elif defined(Q_OS_MACOS)
QString FileToolEngine::executeUiaTree(const QJsonObject& args, QString& errorOut)
{
    if (QThread::currentThread() == qApp->thread()) {
        errorOut = QStringLiteral("uia_tree must run on a worker thread (AX calls can block on busy target apps)");
        return {};
    }

    // 目标应用：hwnd（CG 窗口号 → pid），缺省取当前前台应用（AX focused application）
    qint32 pid = 0;
    quint32 windowNumber = 0;
    const QString hwndStr = args.value(QStringLiteral("hwnd")).toString().trimmed();
    if (!hwndStr.isEmpty()) {
        quint64 wid = 0;
        if (!parseWindowIdArg(hwndStr, &wid, &errorOut)) return {};
        qint32 foundPid = 0;
        if (!macFindWindow(QString(), wid, &foundPid, &windowNumber, nullptr, nullptr)) {
            errorOut = QStringLiteral("window not found (stale id?) — call window_list again");
            return {};
        }
        pid = foundPid;
    } else {
        AXUIElementRef sysWide = AXUIElementCreateSystemWide();
        if (!sysWide) { errorOut = QStringLiteral("AXUIElementCreateSystemWide failed"); return {}; }
        CFTypeRef focused = nullptr;
        if (AXUIElementCopyAttributeValue(sysWide, kAXFocusedApplicationAttribute, &focused, nullptr) == kAXErrorSuccess && focused) {
            pid_t fpid = 0;
            AXUIElementGetPid(static_cast<AXUIElementRef>(focused), &fpid);
            pid = static_cast<qint32>(fpid);
            CFRelease(focused);
        }
        CFRelease(sysWide);
        if (pid <= 0) { errorOut = QStringLiteral("no focused application; pass hwnd from window_list"); return {}; }
    }

    AXUIElementRef app = AXUIElementCreateApplication(pid);
    if (!app) { errorOut = QStringLiteral("AXUIElementCreateApplication failed (pid=%1)").arg(pid); return {}; }
    AXUIElementRef win = macCopyAxMainWindow(app);
    if (!win) {
        CFRelease(app);
        errorOut = QStringLiteral("target app exposes no AX windows (accessibility permission missing? self-drawn UI?)");
        return {};
    }

    MacAxWalkCtx ctx;
    ctx.maxDepth = qBound(1, intFromJsonTolerant(args.value(QStringLiteral("max_depth")), 4), 8);
    ctx.maxNodes = qBound(1, intFromJsonTolerant(args.value(QStringLiteral("max_nodes")), 100), 300);
    axWalkElement(win, 0, ctx);
    CFRelease(win);
    CFRelease(app);

    QJsonObject out;
    out[QStringLiteral("pid")] = pid;
    if (windowNumber) out[QStringLiteral("hwnd")] = QString::number(windowNumber);
    out[QStringLiteral("count")] = ctx.collected;
    out[QStringLiteral("truncated")] = (ctx.collected >= ctx.maxNodes);
    out[QStringLiteral("elements")] = ctx.nodes;
    out[QStringLiteral("note")] = QStringLiteral(
        "Control tree via the macOS AX accessibility API. 'type' = AX role (AX prefix stripped, e.g. button/text_field). "
        "rect = PHYSICAL pixels; cx/cy = element-center RATIOS relative to the screen in 'screen' — feed them straight "
        "into mouse_click(x=cx, y=cy, screen=screen). Prefer uia_tree over pixel guessing on dense UI "
        "(menus, forms, small buttons). Requires the accessibility permission.");
    return QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
}

QString FileToolEngine::executeUiaAction(const QJsonObject& /*args*/, QString& errorOut)
{
    // macOS 侧 AX 写通道（AXUIElementPerformAction(kAXPressAction) / 设 kAXValueAttribute）
    // 尚未集成；读通道可用，坐标走 uia_tree 的 cx/cy + mouse_click。
    errorOut = QStringLiteral("uia_action is not available on macOS yet (AX actions not integrated) — "
                              "use uia_tree's cx/cy with mouse_click instead");
    return {};
}

QString FileToolEngine::executeUiProbe(const QJsonObject& /*args*/, QString& errorOut)
{
    // 判定逻辑（kind/可驱动元素数/合成消息可用性）只在 Windows 侧实现。这里不做半套推荐：
    // 宁可让模型直接用 uia_tree(AX) 的结果自己判断。
    errorOut = QStringLiteral("ui_probe is not available on macOS yet — run uia_tree (AX) to see whether the "
                              "target exposes a semantic tree, and fall back to mouse_click with its cx/cy");
    return {};
}
#else
QString FileToolEngine::executeUiaTree(const QJsonObject& /*args*/, QString& errorOut)
{
    // Linux 未集成 AT-SPI2（D-Bus + atspi 依赖太重）：优雅报错，退回截图 + window_list 工作流
    errorOut = QStringLiteral("uia_tree is not available on this platform (Windows uses UIA, macOS uses AX; "
                              "Linux AT-SPI2 is not integrated) — use screenshot + window_list instead");
    return {};
}

QString FileToolEngine::executeUiaAction(const QJsonObject& /*args*/, QString& errorOut)
{
    // 语义写通道目前只有 Windows UIA：Linux 侧 AT-SPI2 未集成
    errorOut = QStringLiteral("uia_action is not available on this platform (Windows UIA only) — "
                              "use screenshot + mouse_click/key_press instead");
    return {};
}

QString FileToolEngine::executeUiProbe(const QJsonObject& /*args*/, QString& errorOut)
{
    errorOut = QStringLiteral("ui_probe is not available on this platform (Windows UIA only) — "
                              "work from screenshot + window_list instead");
    return {};
}
#endif

// ── wait：等待若干秒（等页面加载/文件保存/动画结束） ──
// 注册为 AsyncWorkerThread：在工作线程睡眠，不阻塞 GUI 线程（区别于 mouse 工具
// 的主线程同步执行）。等待完成后由 dispatcher 附加最新状态截图，模型无需再
// 调 screenshot 轮询"加载完没有"。
// until 条件等待（可选，避免"盲等 N 秒"要么浪费要么不够）：
//   - "screen_change"：屏幕像素一变就返回（弹窗出现/页面渲染完成/加载结束）
//   - "window"：出现标题含 title 的顶层窗口就返回（等目标应用启动）
// 探针必须在主线程（grabWindow / EnumWindows），而 wait 本体在工作线程睡眠，
// 故每次探针用 BlockingQueuedConnection 投递过去（单次几毫秒，不长时间占主线程）。
QString FileToolEngine::executeWait(const QJsonObject& args, QString& errorOut)
{
    Q_UNUSED(errorOut);
    // seconds 兼容数字/字符串（LLM 偶尔传字符串）；ms 为备选参数
    double seconds = ratioFromJson(args.value(QStringLiteral("seconds")), -1.0);
    if (seconds < 0.0 && args.contains(QStringLiteral("ms")))
        seconds = args.value(QStringLiteral("ms")).toDouble(0.0) / 1000.0;
    if (seconds < 0.0) seconds = 1.0;
    if (seconds > 30.0) seconds = 30.0;  // 防御性上限（子代理看门狗 5 分钟）

    const QString until = args.value(QStringLiteral("until")).toString().trimmed().toLower();
    const bool onMainThread = (QThread::currentThread() == qApp->thread());
    auto runOnMain = [onMainThread](const std::function<void()>& fn) {
        if (onMainThread) fn();
        else QMetaObject::invokeMethod(qApp, fn, Qt::BlockingQueuedConnection);
    };

    if (until == QStringLiteral("screen_change")) {
        int screenIdx = intFromJsonTolerant(args.value(QStringLiteral("screen")), -1);
        quint64 baseline = 0;
        bool haveBaseline = false;
        runOnMain([&] {
            QScreen* screen = (screenIdx >= 0) ? screenFromIndex(screenIdx, nullptr) : nullptr;
            if (!screen) screen = QGuiApplication::screenAt(QCursor::pos());
            if (!screen) screen = QGuiApplication::primaryScreen();
            if (!screen) return;
            QPixmap pm = screen->grabWindow(0);
            if (pm.isNull()) return;
            baseline = imageHash64(pm.toImage());
            screenIdx = screenIndexOf(screen);
            haveBaseline = true;
        });
        if (!haveBaseline) {
            errorOut = QStringLiteral("screen_change probe failed (no screen / capture failed) — use wait(seconds) instead");
            return {};
        }
        QElapsedTimer timer;
        timer.start();
        const qint64 deadlineMs = static_cast<qint64>(seconds * 1000.0);
        bool changed = false;
        while (timer.elapsed() < deadlineMs) {
            QThread::msleep(250);
            quint64 h = 0;
            bool probed = false;
            runOnMain([&] {
                QScreen* screen = screenFromIndex(screenIdx, nullptr);
                if (!screen) return;
                QPixmap pm = screen->grabWindow(0);
                if (pm.isNull()) return;
                h = imageHash64(pm.toImage());
                probed = true;
            });
            if (probed && h != baseline) { changed = true; break; }
        }
        const double waited = timer.elapsed() / 1000.0;
        QJsonObject r;
        r[QStringLiteral("ok")] = true;
        r[QStringLiteral("until")] = QStringLiteral("screen_change");
        r[QStringLiteral("changed")] = changed;
        r[QStringLiteral("waited_seconds")] = waited;
        r[QStringLiteral("screen")] = screenIdx;
        r[QStringLiteral("note")] = changed
            ? QStringLiteral("screen changed — the UI updated; judge the new state from the attached screenshot")
            : QStringLiteral("no pixel change within the timeout: the UI may still be busy, the target may be on "
                             "another screen, or nothing was going to happen — verify before continuing");
        return QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact));
    }

    if (until == QStringLiteral("window")) {
        const QString title = args.value(QStringLiteral("title")).toString().trimmed();
        if (title.isEmpty()) {
            errorOut = QStringLiteral("until=\"window\" requires 'title' (case-insensitive substring)");
            return {};
        }
        QElapsedTimer timer;
        timer.start();
        const qint64 deadlineMs = static_cast<qint64>(seconds * 1000.0);
        bool found = false;
        QString matched;
        while (true) {
            runOnMain([&] {
                QString listErr;
                const QString listJson = executeWindowList(QJsonObject(), listErr);
                const QJsonArray wins = QJsonDocument::fromJson(listJson.toUtf8()).object()
                                            .value(QStringLiteral("windows")).toArray();
                for (const auto& wv : wins) {
                    const QString t = wv.toObject().value(QStringLiteral("title")).toString();
                    if (!t.isEmpty() && t.contains(title, Qt::CaseInsensitive)) {
                        found = true;
                        matched = t;
                        break;
                    }
                }
            });
            if (found || timer.elapsed() >= deadlineMs) break;
            QThread::msleep(300);
        }
        const double waited = timer.elapsed() / 1000.0;
        QJsonObject r;
        r[QStringLiteral("ok")] = true;
        r[QStringLiteral("until")] = QStringLiteral("window");
        r[QStringLiteral("found")] = found;
        if (!matched.isEmpty()) r[QStringLiteral("window")] = matched;
        r[QStringLiteral("waited_seconds")] = waited;
        r[QStringLiteral("note")] = found
            ? QStringLiteral("window found — window_activate(hwnd) then continue")
            : QStringLiteral("window did not appear within the timeout: it may be slow to start, minimized to the "
                             "tray, or titled differently (use window_list to check)");
        return QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact));
    }

    QThread::msleep(static_cast<unsigned long>(seconds * 1000.0));
    QJsonObject r;
    r[QStringLiteral("ok")] = true;
    r[QStringLiteral("waited_seconds")] = seconds;
    return QString::fromUtf8(QJsonDocument(r).toJson(QJsonDocument::Compact));
}
