#ifndef PROMPTCOMPOSER_H
#define PROMPTCOMPOSER_H
#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QHash>
#include <QMutex>
#include "MVAIChat_global.h"
// ProjectInstruction 定义在 TokenOptConfig.h（历史归属），本头文件的
// loadProjectInstructions 返回类型依赖它，故必须保留该包含。
#include "TokenOptConfig.h"

struct MVAICHAT_EXPORT EnvironmentInfo {
    QString m_platform;       // "win32", "linux", "darwin"
    QString m_cwd;            // current working directory
    QString m_homeDir;        // user home directory
    QString m_projectDir;     // project root
    QString m_modelId;        // e.g. "claude-sonnet-4-20250514"
    QStringList m_detectedPaths;  // paths extracted from user message
};

struct MVAICHAT_EXPORT SandboxPromptConfig {
    bool m_hasSandbox{false};
    QString m_sandboxMode;    // "read-only", "workspace-write", "danger-full-access"
    QString m_approvalPolicy; // "untrusted", "on-failure", "on-request", "never"
    QString m_networkAccess;  // "restricted", "enabled"
};

class MVAICHAT_EXPORT PromptComposer : public QObject {
    Q_OBJECT
public:
    explicit PromptComposer(QObject *parent = nullptr);

    // Full compose with standard layer ordering
    QString compose(const QString& userCorePrompt,
                    const QString& modelId,
                    const QString& projectDir,
                    const QString& agentExtraPrompt,
                    const QString& skillExtraPrompt = QString()) const;

    // Compose environment info section (<env>...</env>)
    QString composeEnvironmentSection(const EnvironmentInfo& env) const;

    // Compose current date section
    QString composeDateSection() const;

    // Compose git context section (<gitContext>...</gitContext>); empty when not a git repo
    QString composeGitContextSection(const QString& projectDir) const;

    // Compose compile-environment section (<compileEnvironments>...</compileEnvironments>)
    // from a JSON array string (CompileEnvironment[]). Empty when no enabled env.
    QString composeCompileEnvSection(const QString& compileEnvsJson) const;

    // Compose sandbox/permission instructions
    QString composeSandboxSection(const SandboxPromptConfig& config) const;

    // Compose all layers for a given mode (returns assembled system prompt)
    // @param editorMode  true: load _editor variants of tool/subagent/output sections
    // @param modelVision false: 模型不能接收图片 —— 计算机使用策略里"你能看到屏幕 /
    //        画面上附带了动作后截图"的说法不成立，追加一段否证说明（工具本身也已被
    //        AIChatDialog::removeNonMultimodalTools 剔除）。缺省 true 保持原行为。
    // @param computerUseEnabled false: 设置页「操作电脑」开关被显式关掉 —— 桌面控制工具组已被
    //        AIChatDialog::applyComputerUseSwitch 剔除，整层计算机使用策略（含其中的
    //        截图验证纪律）随之跳过，避免提示词描述模型拿不到的能力。
    //        缺省 true，与设置项默认值一致（默认开启；只有配置里显式 "false" 才是关）。
    // @param gitContextEnabled false: 设置页「Git 上下文」开关被关掉 —— <gitContext> 节
    //        （分支 / 工作树变更 / 最近提交，约 2K 字符且每轮重发）整节跳过。子代理的
    //        共享上下文同样读该开关（见 SubagentSession::buildSharedContextPrompt）。
    //        缺省 false，与设置项默认值一致（2026-11-02 起默认关闭；只有配置里显式
    //        "true" 才是开）。
    // @param bashAvailable  false 表示当前 agent 没有 bash 工具（plan / explore / scout）——
    //        此时内容搜索走 direct 分支：grep 工具保留、提示词不再提 shell 的 grep 函数，
    //        shell 方言段换成明确的否证（见 EmbeddedSearchBranch）。
    //        缺省 true，即主代理 build 的形态；判据只有 EmbeddedSearchBranch::usesShell 一处。
    QString composeLayered(const QString& identityPrompt,
                           const QString& modelId,
                           const EnvironmentInfo& env,
                           const SandboxPromptConfig* sandboxConfig = nullptr,
                           const QString& agentExtraPrompt = QString(),
                           const QString& skillExtraPrompt = QString(),
                           bool editorMode = false,
                           bool globalMemoryEnabled = false,
                           bool projectMemoryEnabled = false,
                           bool memoryAutoMaintainEnabled = true,
                           bool modelVision = true,
                           bool computerUseEnabled = true,
                           bool gitContextEnabled = false,
                           const QString& botId = QString(),
                           bool botMemoryEnabled = false,
                           bool bashAvailable = true) const;

    QString loadModelTemplate(const QString& modelId) const;
    QList<ProjectInstruction> loadProjectInstructions(const QString& projectDir) const;

    // TRAE-style long-term memory files: <AppData>/memory.md (global) + <projectDir>/.memory.md (project).
    // Each file is injected only when its switch is on; returns empty if neither is enabled or neither file exists.
    // @param botId          会话绑定的 bot（Personal Agent · Phase 0）；非空且 botEnabled 时追加
    //                       per-bot 记忆 <userDataRoot>/bots/<botId>/MEMORY.md（放最后，优先级最低）。
    // @param botEnabled     false 时完全不读 bot 记忆（未绑 bot 的会话路径与改造前逐字一致）。
    QString loadMemory(const QString& projectDir, bool globalEnabled, bool projectEnabled,
                       const QString& botId = QString(), bool botEnabled = false) const;

    void setTemplateDir(const QString& dir);

    /// Kick off the git-context snapshot for this project in the background, unless it is
    /// already cached or already being built. Returns immediately.
    ///
    /// Call it as soon as the project directory is known (session bind), not when a prompt
    /// is being built: the snapshot costs 4~5 git subprocesses (~520ms serial on Windows),
    /// and paying that on the send path is what made "click send" stall for half a second.
    void warmGitContext(const QString& projectDir) const;

    // Load individual prompt section by filename (e.g. "system_task_management.txt")
    // @param bashAvailable 决定 {{SHELL_DIALECT}} / {{SHELL_NOTE}} / {{SEARCH_GUIDE}}
    //        展开成哪一支。调用方必须传当前 agent 的 bash 可用性，否则会出现
    //        "提示词教用 shell grep、工具面却没有 bash"的矛盾。
    QString loadSection(const QString& filename, bool bashAvailable = true) const;

    // 场景模式身份层（办公/编程/设计）：加载 mode_<mode>.txt（外部 prompts/ 目录优先于 qrc）。
    // mode 非法或文件缺失返回空串，调用方回退到内置身份。
    QString modeSystemPrompt(const QString& mode) const;

    // 设计风格规范（TDesign/Apple/Meta/Miro/Notion/Grafana）：加载 design_style_<style>.txt，
    // 仅设计模式且用户显式选择了风格时由 AIChatDialog 追加。style 为空/非法返回空串。
    QString designStylePrompt(const QString& style) const;

private:
    // Read + preprocess one memory file into its labeled section; empty when
    // missing/unreadable/binary. @param scopeName 非空时作为 <memory scope="..."> 的域标签
    // （"global"/"project"/"bot"）；为空时回落到路径（旧行为）。
    QString loadMemoryFileSection(const QString& path, const QString& scopeName = QString()) const;

    // Cross-call caches. Subagents rebuild their system prompt on every
    // request round (initial + after each tool round); without the git cache
    // the GUI thread pays up to 5 synchronous git processes (~400ms each on
    // Windows) per subagent per round. The git snapshot is built once per
    // project dir per process (the first prompt build, e.g. when a subagent
    // batch starts) and intentionally NEVER refreshed — user decision:
    // later rounds must reuse the cache, no periodic re-runs.
    // Memory sections are cached per-file, invalidated by mtime+size (stat
    // only, no file I/O on the hot path).
    struct GitContextCacheEntry {
        QString text;
        /// 后台构建中（text 仍为空）。挡住重复提交，也让"构建中"和"已构建、非仓库"
        /// 两种情况区分开 —— 后者是终态（原设计：每工程一次、永不刷新）。
        bool building{false};
    };
    struct MemoryFileCacheEntry {
        QString section;
        qint64 mtimeMs = 0;
        qint64 size = 0;
    };
    static QHash<QString, GitContextCacheEntry> s_gitContextCache;
    static QHash<QString, MemoryFileCacheEntry> s_memoryCache;
    static QMutex s_cacheMutex;

    QString m_templateDir;
};

#endif
