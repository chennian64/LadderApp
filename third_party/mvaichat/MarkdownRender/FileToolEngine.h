#ifndef FILETOOLENGINE_H
#define FILETOOLENGINE_H
#include <QObject>
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QStringList>
#include <QAtomicInt>
#include <QHash>
#include <QSharedPointer>
#include <QMutex>
#include "mddefines.h"
#include "BackgroundCommandManager.h"
#include "IRemoteFileSystem.h"

struct ParamDef {
    QString name;
    QString type;
    bool required;
    QString description;
};

struct ToolDef {
    QString name;
    QString description;
    QVector<ParamDef> params;
};

struct PathValidationResult {
    bool isValid{false};
    QString normalizedPath;
    QString errorMessage;
};

/// websearch 工具的 provider 配置（由前端设置下发，替代/合并系统环境变量）。
/// 优先级：显式 provider 选择 > DeepSeek 优先 > Parallel/Exa 回退。
struct WebSearchConfig {
    QString provider;        // "" | "deepseek" | "exa" | "parallel"（空=自动）
    QString exaKey;          // EXA_API_KEY
    QString parallelKey;     // PARALLEL_API_KEY
    QString deepseekKey;     // DEEPSEEK_API_KEY（DeepSeek Search API）
    QString deepseekBaseUrl; // 默认 https://api.deepseek.com
};

class MDLIB_EXPORT FileToolEngine : public QObject {
    Q_OBJECT
public:
    explicit FileToolEngine(QObject *parent = nullptr);
    QString execute(const QString& name, const QJsonObject& args, QString& errorOut, QAtomicInt* cancelFlag = nullptr, QJsonArray* imagesOut = nullptr);
    /// remote 非空表示这是一个 SSH 远端工程：dir 是**远端**绝对路径，文件的读写、
    /// 列目录和命令执行都走 remote，不再碰本地磁盘。默认参数保持原有本地调用不变。
    void setProjectDir(const QString& dir, const QSharedPointer<IRemoteFileSystem>& remote = nullptr);
    QString projectDir() const;
    /// null = 本地工程。取值请用 projectRoot()，见下面 ProjectRoot 的注释。
    QSharedPointer<IRemoteFileSystem> remoteFs() const;
    /// 下发 websearch provider 配置（空字段将回退到系统环境变量）
    void setWebSearchConfig(const WebSearchConfig& cfg);
    BackgroundCommandManager* backgroundManager() { return &_bgManager; }
    PathValidationResult validatePath(const QString& path) const;
    static QString normalizePath(const QString& path);
    static QString fixWindowsPosixPath(const QString& path);
    /// 文件级 diff 的行数统计：与工具结果里的 +n/-m 是**同一实现**（同一个 generateDiff，
    /// 同一份结构化计数），FileChangeTracker 的变更记录走这里。
    /// 曾经两边各数各的（记变更时数 oldString/newString 的行数），于是同一张编辑卡片会
    /// 同时出现"变更 +4 -2"和"工具结果 +3 -1"两个数字 —— 两段里相同的行被前者算了两遍。
    /// 现在是一个口径：裁掉两边公共的头尾，在剩余区间上求最短编辑脚本，未变行不计入增删。
    static void diffLineCounts(const QString& oldText, const QString& newText,
                               const QString& fileHint, int* added, int* removed);
    QString resolvePath(const QString& rawPath) const;
    static const QVector<ToolDef>& getToolDefinitions();

private:
    QString executeReadFile(const QJsonObject& args, QString& errorOut);
    QString executeEditFile(const QJsonObject& args, QString& errorOut);
    QString executeWriteFile(const QJsonObject& args, QString& errorOut);
    QString executeShell(const QJsonObject& args, QString& errorOut, QAtomicInt* cancelFlag = nullptr);
    QString executeGrep(const QJsonObject& args, QString& errorOut);
    QString executeGlob(const QJsonObject& args, QString& errorOut);
    QString executeWebfetch(const QJsonObject& args, QString& errorOut);
    QString executeWebsearch(const QJsonObject& args, QString& errorOut);
    QString executeWebsearchDeepseek(const QJsonObject& args, QString& errorOut);
    QString executeApplyPatch(const QJsonObject& args, QString& errorOut);
    QString executeScreenshot(const QJsonObject& args, QString& errorOut, QJsonArray* imagesOut);
    QString executeReadMedia(const QJsonObject& args, QString& errorOut, QJsonArray* imagesOut);

    // ── 输入模拟工具（跨平台：Win32 SendInput / X11 XTest / macOS CGEvent） ──
    QString executeMouseGetPos(const QJsonObject& args, QString& errorOut);
    QString executeMouseSetPos(const QJsonObject& args, QString& errorOut);
    QString executeMouseClick(const QJsonObject& args, QString& errorOut);
    QString executeMouseScroll(const QJsonObject& args, QString& errorOut);
    QString executeKeyboardType(const QJsonObject& args, QString& errorOut);
    QString executeKeyPress(const QJsonObject& args, QString& errorOut);
    QString executeClipboardRead(const QJsonObject& args, QString& errorOut);
    QString executeWait(const QJsonObject& args, QString& errorOut);

    // ── P2 窗口管理（跨平台：Windows / Linux X11 / macOS；主线程执行） ──
    QString executeWindowList(const QJsonObject& args, QString& errorOut);
    QString executeWindowActivate(const QJsonObject& args, QString& errorOut);
    // ── P3 语义通道（Windows: UIA 动态 COM / macOS: AX / Linux: 优雅报错；
    //    须 AsyncWorkerThread 执行，UIA/AX 都是跨进程调用会阻塞） ──
    QString executeUiaTree(const QJsonObject& args, QString& errorOut);
    // ── 语义写通道（uia_tree 的 idx → UIA Pattern；Windows 实现，其余平台明确报错） ──
    QString executeUiaAction(const QJsonObject& args, QString& errorOut);
    // ── 通道探测（ui_probe）：给窗口或坐标 → 输出"该走哪条通道 + 为什么" ──
    // 目标程序不固定时的"先探后动"入口。只读：不注入输入、不改焦点、不覆盖
    // uia_tree 的 idx 缓存。Windows(UIA) 实现，其余平台优雅报错。
    QString executeUiProbe(const QJsonObject& args, QString& errorOut);

public:
    // ── 输入动作后的自动状态截图（对齐 CUA 宿主循环） ──
    // settle 等待 UI 加载/动画完成后抓取全屏，编码（含 kind=post_action_state 标记）
    // 追加进 imagesOut，返回并入工具结果 JSON 的说明对象；调用方（dispatcher）负责
    // 在截屏前后隐藏/恢复"正在操作"提示条。截屏失败静默返回空串（动作本身可能已生效）。
    // 必须主线程调用（grabWindow）；非主线程静默返回空串。
    // screenIndex >= 0 抓指定屏（结果 JSON 带 screen 字段的工具传入），-1 抓光标所在屏。
    QString capturePostActionState(const QString& toolName, QString& errorOut, QJsonArray* imagesOut, int screenIndex = -1);

private:
    /// 工程目录 + 后端是一对，必须一起取：切工程发生在 GUI 线程，工具在 worker 线程
    /// 跑，分开读会拿到"A 工程的路径 + B 工程的后端"，后果是往另一台机器写文件。
    struct ProjectRoot {
        QString dir;
        QSharedPointer<IRemoteFileSystem> remote;   // null = 本地
    };

    ProjectRoot projectRoot() const;
    /// 与 resolvePath() 同一套拼接规则，但用调用方已经取好的 root（保证同一次工具
    /// 调用里路径与后端来自同一个工程）。
    QString resolvePathIn(const ProjectRoot& root, const QString& rawPath) const;
    /// 远端路径只能做纯字符串规范化：QFileInfo::canonicalFilePath() 会把
    /// /home/dev/app 当相对路径拼上本地 cwd。
    static QString normalizeRemotePath(const QString& path);
    static QString fileMutexKey(const ProjectRoot& root, const QString& absPath);

public:
    // ── 文件系统访问的统一入口：有后端走远端，没有后端就是今天这套本地调用 ──
    // 公开给 MVAIChat 侧的改动撤销/冲突检测（FileChangeTracker）复用：本地/远端的
    // 读写分支只留这一份。多一处各写一遍，就多一处把远端路径当本地路径写的机会。
    // 调用方约定（与 ProjectRoot 同一条）：absPath 与 r 必须来自同一个工程；且 r 非空
    // 时只能在**工作线程**上调用 —— RemoteFileSystem 对 GUI 线程的调用直接拒绝。
    static RemoteFileInfo fsStat(const QSharedPointer<IRemoteFileSystem>& r, const QString& absPath);
    static bool fsReadAll(const QSharedPointer<IRemoteFileSystem>& r, const QString& absPath,
                          QByteArray* data, QString* error);
    static bool fsWriteAll(const QSharedPointer<IRemoteFileSystem>& r, const QString& absPath,
                           const QByteArray& data, QString* error);
    static bool fsMkPath(const QSharedPointer<IRemoteFileSystem>& r, const QString& absDir, QString* error);
    static bool fsRemove(const QSharedPointer<IRemoteFileSystem>& r, const QString& absPath,
                         bool isDir, QString* error);
    static bool fsRename(const QSharedPointer<IRemoteFileSystem>& r, const QString& from,
                         const QString& to, QString* error);
    static QVector<RemoteDirEntry> fsListDir(const QSharedPointer<IRemoteFileSystem>& r,
                                             const QString& absDir, QString* error);

    /// 采样判断是否二进制 / 猜用户想写的文件名。两者都要读目录或文件头，
    /// 故必须拿到 root 才能决定走本地还是远端（原来的 static 版本只能走本地）。
    static bool isBinaryFileIn(const ProjectRoot& root, const QString& path);
    static QStringList fuzzyMatchPathIn(const ProjectRoot& root, const QString& path, int maxResults = 3);

    /// 探测并缓存对端 rg 的绝对路径（grep/glob 在远端都靠它）。返回空且 error 为空
    /// 表示"确实没装"；error 非空表示链路问题，这种结果不进缓存。
    QString remoteRipgrepPath(const ProjectRoot& root, QString* error);

    QString _projectDir;
    QSharedPointer<IRemoteFileSystem> _remoteFs;    // null = 本地工程，与 _projectDir 同锁保护
    mutable QMutex _projectDirMutex;  // 修复 BUG-21：主线程 setProjectDir vs worker 读的竞争
    WebSearchConfig _webSearchConfig; // 前端下发的 websearch 配置（空字段回退系统环境变量）
    QMutex _webSearchMutex;
    QString _rgPath; // cached path to ripgrep executable
    QHash<QString, QString> _remoteRgPaths;  // endpointId → 对端 rg 绝对路径（值为空=确认没装）
    QMutex _rgPathMutex;  // 修复 BUG-18：worker 线程并发 grep/glob 的 lazy 初始化/清空竞争

    /// 长程 bash 后台命令管理（background=true 时使用）。值成员，随 engine 一起析构。
    BackgroundCommandManager _bgManager;

    // ── per-file 互斥锁：同一文件的 read-modify-write 串行化，不同文件并行 ──
    // 并行工具调用（QtConcurrent::run）编辑同一文件时防止 lost update。
    QHash<QString, QSharedPointer<QMutex>> _fileMutexes;
    QMutex _fileMutexesGuard;
    QSharedPointer<QMutex> acquireFileMutex(const QString& normalizedPath);

    // ── screenshot ↔ mouse 坐标桥接 ──
    // 坐标系统：所有 mouse 工具的 x/y/to_x/to_y 均为「屏幕比例」（0.0~1.0），
    // 与 screenshot 的图像缩放完全解耦。LLM 在截图上看到的位置 → 换算成 0~1 比例
    // 传给 mouse 工具，工具内部 ×物理屏幕尺寸 = 物理像素，再调原生 API。
    // 这样无论 screenshot 怎么压缩图像，mouse 坐标语义始终统一。
    // （s_lastPhysicalSize/s_lastScreenshotMs 死缓存已删除：全库只写不读，且是 worker 并发写竞争源）

    /// 写文件成功后检测目标是否为记忆文件（global: AppData/memory.md；project: <projectDir>/.memory.md；
    /// bot: AppData[/users/<user>]/bots/<botId>/MEMORY.md），
    /// 是则发 memoryFileChanged(scope)（worker 线程 emit，跨线程排队到主线程接收者）
    void maybeNotifyMemoryFile(const QString& filePath);

Q_SIGNALS:
    /// AI 工具写入记忆文件后发出，scope 为 "global" / "project" / "bot"
    /// （用户 UI 保存走 AIChatRender::saveMemoryFile，不经此路径）
    void memoryFileChanged(const QString& scope);
};
#endif
