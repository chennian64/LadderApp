#include "SubagentSession.h"
#include "AIChatDialog.h"
#include "AIProvider.h"
#include "AIChatHelper.h"
#include "AIStreamProcessor.h"
#include "TokenUsageTracker.h"
#include "SSEStreamClient.h"
// 上下文压缩（ZCode 对齐）：按轮切分 / 纯投影 microcompact / 摘要输入拼接 / 预算表
#include "CompactionManager.h"
#include "TokenOptimizer.h"
#include "AgentRegistry.h"
#include "FileToolEngine.h"
#include "ProjectPathMath.h"
#include "FileChangeTracker.h"
#include "FileSnapshotManager.h"
#ifndef STANDALONE_AI
#include "INodeToolEngine.h"
#include "FlowSourceTools.h"
#endif
#include "TodoListModel.h"
#include "ExecutionStrategyRegistry.h"
#include "AsyncToolWorker.h"
#include "PromptComposer.h"
#include "ComputerUseIndicator.h"
#include <QUuid>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QSslConfiguration>
#include <QSslSocket>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QTimer>
#include <QUrl>
#include <QFileInfo>
#include <QDir>
#include <QFile>
#include <QDateTime>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QEventLoop>
#include <QAtomicInteger>
#include <QCoreApplication>
#include <QThread>
#include <QThreadPool>

// ── 全局"live 推送活跃会话"计数（并发节流方案 1） ──
// 多个子代理同时流式输出时，每路独立的 100ms live 节流叠加会把前端的刷新
// 频率推到 ~=N*10 次/秒（3 路并发即 ~30 次/秒），配合卡片全量重排造成卡顿。
// 这里用一个文件级静态原子计数器统计"当前处于 live 输出中的子代理会话数"：
// count > 1 时 scheduleLiveHistory() 自动把节流间隔放宽到 250ms，并发结束
// 后自动回落 100ms——单子代理观感不受影响。文件级静态（不进类、不进头文件）
// 是因为 SubagentSession 的 sizeof 是跨 DLL 的 ABI 约定（见 SubagentSession.h
// mv_hostSessionId 注释），加成员等于改布局。
// 计数的增减严格绑定 m_liveActive 的 false→true / true→false 转变（见
// setLiveActive 辅助函数），正常终态在 finalize/resetTurnState 走到，
// abort 析构路径不走 finalize，所以析构函数里再兜底一次。
static QAtomicInteger<int> s_liveSessionCount{0};

// ── 子代理请求构建后台池 ──
// sendRequest 里 normalizeMessages / formatTools / buildRequestBody / toJson 都是
// O(历史) 的纯计算（一次可能要几十~几百 ms）。主对话早已挪进 _streamBuildPool，
// 子代理原先仍在 GUI 线程同步跑，N 路同时换工具轮时就是 N 份整段历史序列化。
// 用专属小池而不是 globalInstance：避免和工具执行/grep 的 waitForDone 互抢线程。
static QThreadPool* subagentBuildPool()
{
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool(QCoreApplication::instance());
        p->setMaxThreadCount(qBound(1, QThread::idealThreadCount() / 2, 4));
        return p;
    }();
    return pool;
}

struct SubagentBodyBuildInput {
    AIProvider* provider = nullptr;
    QJsonArray payload;
    QJsonArray tools;
    QString model;
    QString thinkingMode;
    QString systemPrompt;
    QString apiUrl;
    int outputLimit = 0;
    bool needsMaxTokens = false;
};

struct SubagentBodyBuildResult {
    QByteArray body;
    QString error;
};

// 纯函数：只读输入 + provider 的 const 方法（各 provider 无可变成员），可在 worker 跑。
static SubagentBodyBuildResult buildSubagentBody(SubagentBodyBuildInput in)
{
    SubagentBodyBuildResult out;
    if (!in.provider) {
        out.error = QStringLiteral("provider is null");
        return out;
    }
    const QJsonArray normMsgs = in.provider->normalizeMessages(in.payload, in.model, in.thinkingMode);
    const QJsonArray toolsArr = in.provider->formatTools(in.tools);
    const QJsonObject toolChoice = in.provider->formatToolChoice();
    const QJsonObject reqBody = in.provider->buildRequestBody(
        in.model, normMsgs, in.systemPrompt, toolsArr, toolChoice, in.thinkingMode,
        in.needsMaxTokens ? in.outputLimit : 0, in.apiUrl);
    out.body = QJsonDocument(reqBody).toJson();
    if (out.body.isEmpty())
        out.error = QStringLiteral("empty request body");
    return out;
}

// ── 工具执行 / 文件变更追踪的后台池 ──
// 整文件读取、全文件 diff、MD5、base64 快照写盘原先都在 QFutureWatcher::finished
// （GUI 线程）里做，多个子代理同时写文件时是串行的磁盘 IO + 哈希。这里拆成两步：
// worker 里算完数据，回到 GUI 只做 FileChangeTracker::trackFileChange（要发信号）。
static QThreadPool* subagentIOPool()
{
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool(QCoreApplication::instance());
        p->setMaxThreadCount(2);
        return p;
    }();
    return pool;
}

struct SubagentToolOutcome {
    ToolCallResult result;
    QByteArray origContent;
    bool fileExisted = false;
};

// 在 worker 里先读原始内容（必须在工具执行前），再执行工具。
static SubagentToolOutcome runSubagentTool(const ToolCallRequest& req,
                                           FileToolEngine* engine,
                                           QSharedPointer<QAtomicInt> cancelFlag,
                                           int watchdogMs,
                                           const QString& trackedFilePath)
{
    SubagentToolOutcome out;
    if (!trackedFilePath.isEmpty()) {
        QFileInfo fi(trackedFilePath);
        out.fileExisted = fi.exists();
        if (out.fileExisted) {
            QFile f(trackedFilePath);
            if (f.open(QIODevice::ReadOnly)) {
                out.origContent = f.readAll();
                f.close();
            }
        }
    }
    out.result = AsyncToolWorker::executeInThread(req, engine, cancelFlag, watchdogMs);
    return out;
}

struct SubagentTrackOutcome {
    bool ok = false;
    int added = 0;
    int deleted = 0;
    QByteArray hash;
    QString snapId;
};

// 读修改后的整文件、算 diff/MD5、写增量快照——全部留在 worker。
static SubagentTrackOutcome trackSubagentFileWrite(const QString& filePath,
                                                   const QByteArray& origContent,
                                                   const QString& snapDir)
{
    SubagentTrackOutcome out;
    QFile modF(filePath);
    if (!modF.open(QIODevice::ReadOnly))
        return out;
    const QByteArray modContent = modF.readAll();
    modF.close();

    FileToolEngine::diffLineCounts(QString::fromUtf8(origContent),
                                   QString::fromUtf8(modContent),
                                   QFileInfo(filePath).fileName(),
                                   &out.added, &out.deleted);
    out.hash = QCryptographicHash::hash(modContent, QCryptographicHash::Md5);

    if (!origContent.isEmpty() && !snapDir.isEmpty()) {
        static std::atomic<int64_t> s_snapCounter{0};
        out.snapId = QStringLiteral("fs_sub_%1_%2")
            .arg(QDateTime::currentMSecsSinceEpoch())
            .arg(++s_snapCounter);
        // 与 FileSnapshotManager::saveIncrementalSnapshot 的新建文件格式一致
        // （snapId 唯一，不存在需要合并的旧快照），但写盘发生在 worker。
        QDir().mkpath(snapDir);
        QJsonObject snap;
        snap[filePath] = QString::fromLatin1(origContent.toBase64());
        QFile sf(snapDir + QLatin1Char('/') + out.snapId + QStringLiteral(".json"));
        if (!sf.open(QIODevice::WriteOnly)) {
            qWarning() << "[Subagent] failed to write incremental snapshot" << out.snapId;
        } else {
            sf.write(QJsonDocument(snap).toJson(QJsonDocument::Compact));
            sf.close();
        }
    }
    out.ok = true;
    return out;
}

// m_liveActive 的赋值统一走这里：只在状态真正转变时增减全局计数，
// 保证"每个会话对计数器的贡献"恰好是成对的一次 +1 / 一次 -1。
static void setLiveActive(bool active, bool* flag)
{
    if (*flag == active) return;  // 重复赋值不计数，防重复递减
    if (active) s_liveSessionCount.fetchAndAddRelaxed(1);
    else        s_liveSessionCount.fetchAndAddRelaxed(-1);
    *flag = active;
}

SubagentSession::SubagentSession(const QString& agentName,
                                 const AgentDef& agentDef,
                                 const QString& prompt,
                                 const QJsonArray& filteredTools,
                                 AIProvider* provider,
                                 AIProvider* anthropicProvider,
                                 FileToolEngine* fileToolEngine,
                                 TodoListModel* todoModel,
                                 INodeToolEngine* nodeToolEngine,
                                 const QString& model,
                                 const QString& apiUrl,
                                 const QString& apiKey,
                                 const QString& thinkingMode,
                                 int contextLimit,
                                 int outputLimit,
                                 QObject* parent,
                                 FileChangeTracker* fileChangeTracker,
                                 FileSnapshotManager* fileSnapshots,
                                 int historyIndex,
                                 const SandboxConfig& sandboxConfig,
                                 const PermissionEngine& permissionEngine,
                                 bool autoAllowAll,
                                 const QString& projectDir,
                                 const QSharedPointer<IRemoteFileSystem>& remoteFs,
                                 const QString& personaName,
                                 const QString& personaAvatar)
    : QObject(parent)
    , m_agentName(agentName)
    , m_agentDef(agentDef)
    , m_prompt(prompt)
    , m_personaName(personaName)
    , m_personaAvatar(personaAvatar)
    , m_filteredTools(filteredTools)
    , m_provider(provider)
    , m_anthropicProvider(anthropicProvider)
    , m_fileToolEngine(fileToolEngine)
    , m_todoModel(todoModel)
    , m_nodeToolEngine(nodeToolEngine)
    , m_model(model)
    , m_apiUrl(AIChatHelper::normalizeEndpointUrl(apiUrl, provider ? provider->id() : QString()))
    , m_apiKey(apiKey)
    , m_thinkingMode(thinkingMode)
    , m_contextLimit(contextLimit)
    , m_outputLimit(outputLimit)
    , m_fileChangeTracker(fileChangeTracker)
    , m_fileSnapshots(fileSnapshots)
    , m_historyIndex(historyIndex)
    , m_sandboxConfig(sandboxConfig)
    , m_permissionEngine(permissionEngine)
    , m_bashPermEval(projectDir, QString(), m_permissionEngine, m_sandboxConfig, autoAllowAll, remoteFs)
    , m_autoAllowAll(autoAllowAll)
    , m_projectDir(projectDir)
    , m_remoteFs(remoteFs)
    , m_strategyReg(ExecutionStrategyRegistry::createDefault())
{
    // Tool-call cap and whole-session timeout are per-agent runtime parameters injected by
    // the launch sites (AIChatHelper::subagentMaxToolCalls / subagentTimeoutMinutes, values
    // editable from the settings page). The constructor only holds the fallback defaults
    // declared in the header, so a new launch site must call both setters explicitly.
    // 全局递增计数器，保证 ownerKey 唯一（即使 SubagentSession 指针被复用）
    // ponytail: 一个进程内的子代理总数远不会溢出 qint64
    //
    // ownerKey outlives the process: it is written into the chat history (subagent display
    // cards) and into `<chat>_todo.json` (one key per todo item). A bare in-process counter
    // restarts at 1 on every launch, so the second run of the same chat re-issues sub_1..
    // sub_N and collides with what the previous run already persisted -- the new agent's
    // todo block then gets labelled with the old agent's persona (first message wins in the
    // frontend label map), and replaceForOwner() silently overwrites the previous list.
    // Stamp the run so keys stay unique across restarts too. Base-36 keeps it short.
    static const QString s_runTag = QString::number(QDateTime::currentMSecsSinceEpoch(), 36);
    static QAtomicInteger<qint64> s_ownerCounter{0};
    m_ownerKey = QStringLiteral("sub_%1_%2")
                     .arg(s_runTag, QString::number(s_ownerCounter.fetchAndAddRelaxed(1) + 1));
    m_nam = new QNetworkAccessManager(this);
    m_streamProcessor = new AIStreamProcessor(m_provider, &m_pendingToolCalls, &m_anthropicBlocks, this);
    m_streamProcessor->setAnthropicProvider(m_anthropicProvider);

    m_streamClient = new SSEStreamClient(this);
    m_streamClient->setStreamProcessor(m_streamProcessor);
    m_streamClient->setThinkingEnabled(m_thinkingMode != QStringLiteral("off"));

    connect(m_streamClient, &SSEStreamClient::eventReceived, this, [this](const StreamEvent& evt){
        if (!evt.thinking.isEmpty()) {
            m_accumulatedThinking += evt.thinking;
            Q_EMIT thinkingDelta(evt.thinking);
        }
        switch(evt.type){
        case StreamEventType::TextDelta:
            m_accumulatedContent += evt.text;
            Q_EMIT textDelta(evt.text);
            break;
        case StreamEventType::ReasoningDelta:
            m_accumulatedThinking += evt.text;
            Q_EMIT thinkingDelta(evt.text);
            break;
        case StreamEventType::RequestFinish:
            if (m_provider && !evt.usage.isEmpty()) {
                const TokenUsage usage = m_provider->extractTokenUsage(evt.usage);
                if (m_usageTracker)
                    // 按子代理实际模型归集（可能与主会话模型不同）
                    m_usageTracker->accumulateExternal(usage, m_model);
                // 留作本轮 speed 的 token 口径（同主代理 requestUsage）
                m_lastRequestCompletionTokens = usage.m_completionTokens;
            }
            break;
        case StreamEventType::ToolCall:
            break;
        default:
            break;
        }
        // 子代理拟人化：流式期间实时推送（已提交历史 + 进行中消息），供前端四态
        // 收到首个内容 token：解除首字看门狗并重置超时重试计数（下一轮重新计）
        switch (evt.type) {
        case StreamEventType::TextDelta:
        case StreamEventType::ReasoningDelta:
        case StreamEventType::ToolInputStart:
        case StreamEventType::ToolInputDelta:
        case StreamEventType::ToolCall:
            if (m_firstTokenTimer) m_firstTokenTimer->stop();
            m_firstTokenRetryCount = 0;
            // 单步计时：首个内容事件记 TTFT；带增量的内容事件维护逐 token 窗口右端
            // （同 AIChatStreamController 口径，速度可测性由网络读次数判定）
            if (m_streamTimer.isValid()) {
                if (m_firstTokenMs < 0) m_firstTokenMs = m_streamTimer.elapsed();
                // 窗口右端取末个带增量的内容事件，不是流结束——末块 usage/[DONE]
                // 与连接关闭可能再挂几百毫秒，混进来会把 tok/s 算低
                if (!evt.text.isEmpty() || !evt.thinking.isEmpty()) {
                    m_lastContentMs = m_streamTimer.elapsed();
                    m_readHasContent = true;
                }
            }
            break;
        default:
            break;
        }
        if (evt.type == StreamEventType::TextDelta || evt.type == StreamEventType::ReasoningDelta) {
            setLiveActive(true, &m_liveActive);
            m_liveToolName.clear();   // 进入内容/推理阶段，工具名不再作为当前状态
            scheduleLiveHistory();
        }
    });
    connect(m_streamClient, &SSEStreamClient::streamFinished, this, [this](const SSEStreamClient::ErrorInfo& error){
        // 首字看门狗静默重发：吞掉 abort 产生的错误，不进入上层失败/重试路径
        if (m_firstTokenResending) return;
        // 到限收尾轮打断在途流：同样吞掉 abort 产生的错误，否则这条错误会走
        // HTTP 重试分支，把正在起步的收尾轮顶掉
        if (m_finalRoundAborting) return;
        m_lastStreamError = error;
        onStreamFinished();
    });

    // 带内容的网络读计数（同 AIChatStreamController::onStreamReadyRead）：一次 readyRead
    // 可能裹着几十行 SSE，整包缓冲时逐 token 窗口只剩解析耗时，会除出几千 tok/s 的假数
    // —— 带内容的读不到 2 次就不给速度（见 collectStepTiming）
    connect(m_streamClient, &SSEStreamClient::streamReadyRead, this, [this](){
        if (!m_readHasContent) return;
        ++m_contentReadBursts;
        m_readHasContent = false;
    });

    m_timeoutTimer = new QTimer(this);
    m_timeoutTimer->setSingleShot(true);
    m_timeoutTimer->setInterval(m_timeoutMs);
    connect(m_timeoutTimer, &QTimer::timeout, this, [this](){
        // 整体时限触顶：不直接退出，先走一轮"只输出结论"的收尾轮，让子代理把
        // 已经查到的证据整理成结论交回调用方。收尾轮自己也有上限（见
        // kFinalRoundTimeoutMs），收尾轮也没产出时才用已累积内容兜底收口——
        // 任何路径下都不会空手退出。
        requestFinalConclusion(QStringLiteral("时间上限 %1 秒").arg(m_timeoutMs / 1000));
    });

    // 到限收尾轮看门狗：收尾轮也不能无限等，超时后由 onFinalRoundTimeout 兜底收口
    m_finalRoundTimer = new QTimer(this);
    m_finalRoundTimer->setSingleShot(true);
    connect(m_finalRoundTimer, &QTimer::timeout, this, &SubagentSession::onFinalRoundTimeout);
}

SubagentSession::~SubagentSession()
{
    m_asyncCancelFlag->storeRelaxed(1);
    // 析构走 abort 路径、不经 finalize/resetTurnState：live 计数在这里兜底
    // 归零（setLiveActive 幂等，正常终态已递减时这里是无操作）。
    setLiveActive(false, &m_liveActive);
    // Disconnect all signal connections to prevent dangling callbacks during teardown
    m_streamClient->disconnect();
    if (m_streamProcessor)
        m_streamProcessor->disconnect();
    m_timeoutTimer->disconnect();
    if (m_finalRoundTimer) m_finalRoundTimer->stop();
    m_streamClient->abort();
    delete m_strategyReg;
    delete m_nam;
}

QString SubagentSession::agentName() const { return m_agentName; }
QString SubagentSession::status() const { return m_status; }
QString SubagentSession::result() const { return m_result; }

QString SubagentSession::buildSystemPrompt() const
{
    QString sysMsg;
    if (!m_personaName.isEmpty()) {
        // 拟人化：以 persona 身份行动，但仍保持子代理角色的工具与职责
        sysMsg = QStringLiteral("You are %1, a human-like team member playing the role of the '%2' subagent. %3\n")
            .arg(m_personaName, m_agentName, m_agentDef.description);
    } else {
        sysMsg = QString("You are a subagent named '%1'. %2\n")
            .arg(m_agentName, m_agentDef.description);
    }
    if(!m_agentDef.extraPrompt.isEmpty())
        sysMsg += m_agentDef.extraPrompt;
    sysMsg += "\nComplete the task given to you and report your findings.\n";

    // 追加与主代理一致的共享上下文（环境 / 日期 / git / 项目记忆）。
    // 说明：此处用 PromptComposer 的共享区块而非完整 composeLayered（那会引入完整的
    // 任务管理/工具策略/子代理指引等重量级层，与子代理 persona 冲突且冗余）。
    // 权衡的天花板：子代理仍不带全局记忆与技能清单，如需更完整上下文可在后续放开。
    QString shared = buildSharedContextPrompt();
    if (!shared.isEmpty())
        sysMsg += QStringLiteral("\n\n") + shared;
    return sysMsg;
}

bool SubagentSession::modelCanReceiveImages() const
{
    // 未注入查询（独立构建/单测）时按"可看图"处理，保持与 AIChatDialog::modelIsMultimodal
    // 的缺省语义一致，不改变老行为
    if (!m_modelVisionQuery) return true;
    return m_modelVisionQuery(m_model);
}

QString SubagentSession::buildSharedContextPrompt() const
{
    PromptComposer composer;
    EnvironmentInfo env;
    QString cwd = m_projectDir;
    if (cwd.isEmpty()) cwd = QDir::currentPath();
    env.m_cwd = cwd;
    env.m_homeDir = QDir::homePath();
    env.m_projectDir = m_projectDir;
    env.m_modelId = m_model;
#ifdef Q_OS_WIN
    env.m_platform = QStringLiteral("Windows");
#else
    env.m_platform = QStringLiteral("Linux/Unix");
#endif

    QStringList parts;
    QString envSection = composer.composeEnvironmentSection(env);
    if (!envSection.isEmpty()) parts.append(envSection);
    QString dateSection = composer.composeDateSection();
    if (!dateSection.isEmpty()) parts.append(dateSection);
    // 与主代理同一开关：设置页「Git 上下文」关掉时子代理也不带 git 快照
    if (AIChatHelper::gitContextEnabled()) {
        QString gitSection = composer.composeGitContextSection(m_projectDir);
        if (!gitSection.isEmpty()) parts.append(gitSection);
    }
    // 子代理只注入项目级记忆，不注入全局记忆，避免混淆主代理的用户偏好；
    // 项目记忆是否注入跟随设置页开关（与主代理同一口径）
    QString memory = composer.loadMemory(m_projectDir, false, AIChatHelper::projectMemoryEnabled());
    if (!memory.isEmpty()) parts.append(memory);
    // 工具纪律层：主代理在 composeLayered 里注入的 harness（搜索/枚举优先用工具，递归
    // 全仓搜索与嵌套 payload、脚本内搜索被拒绝）与 tool instructions（dedicated tools
    // first）对子代理同样适用——探索型子代理正是最容易拿起 shell 搜索习惯的角色，缺了
    // 这两层就只剩工具描述里的软约束。
    // bashAvailable 必须传本子代理自己的 allowBashTool：explore / scout 没有 bash，
    // 共享区块要落在 direct 分支（讲 Grep 工具），否则提示词教它用 shell 的 grep 函数。
    const bool bashAvailable = m_agentDef.allowBashTool;
    QString harness = composer.loadSection(QStringLiteral("system_harness.txt"), bashAvailable);
    if (!harness.isEmpty()) parts.append(harness);
    QString toolInstr = composer.loadSection(QStringLiteral("system_tool_instructions.txt"), bashAvailable);
    if (!toolInstr.isEmpty()) parts.append(toolInstr);
    // 计算机使用安全策略：子代理同样持有鼠标/键盘/窗口工具，注入与主代理同一份策略。
    // 但该策略假设"模型能看图、动作后的截图会附在工具结果里" —— 非视觉模型下这会在
    // 提示里承诺它拿不到的东西（工具本身也已被 removeNonMultimodalTools 剔除），故跳过；
    // 设置页「操作电脑」开关关闭时整组桌面控制工具都不下发（同 AIChatDialog），这一层
    // 也一并跳过。
    if (modelCanReceiveImages() && AIChatHelper::computerUseEnabled()) {
        QString cuSection = composer.loadSection(QStringLiteral("system_computer_use.txt"));
        if (!cuSection.isEmpty()) parts.append(cuSection);
    }
    return parts.isEmpty() ? QString() : parts.join(QStringLiteral("\n\n"));
}

void SubagentSession::setTimeoutMs(int ms)
{
    m_timeoutMs = ms;
    // The watchdog is started with a bare start(), so it would otherwise keep the interval
    // captured in the constructor. Keep both in sync here; a value <= 0 is refused by the
    // start sites themselves (they check m_timeoutMs > 0), so setInterval(0) never fires.
    if (m_timeoutTimer) m_timeoutTimer->setInterval(ms);
}

void SubagentSession::setToolResultMaxChars(int v)
{
    // 与主代理同一配置项（tokenOpt.toolResultMaxChars）；启动方下发，未下发时用默认 4000。
    setProperty("mv_toolResultMaxChars",
                v > 0 ? v : AIChatHelper::kToolResultMaxCharsDefault);
}

// ═══════════════════════════════════════════════════════════════════════════
// 上下文压缩（ZCode compact/* 对齐）
//
// ZCode 没有"子代理专用压缩"：子代理是一个完整 AgentRuntime，auto/reactive/microcompact
// 走同一套代码，阈值也用它自己模型的 contextWindow。所以这里同样只实现 auto 一条路
// （子会话没有 /compact 入口），预算表与主代理共用：
//   threshold = min(window × compactionPercent%,
//                   window − min(maxOut, 21_000) − 13_000)
// 用户百分比只能把线往前挪（更早压），越过 ZCode 线的部分由后者封顶。
// ═══════════════════════════════════════════════════════════════════════════
int SubagentSession::compactionAutoLine() const
{
    const QVariant pct = property("mv_compactionPercent");
    const double percent = pct.isValid() ? pct.toDouble() : 80.0;
    const int reserved = property("mv_compactionReserved").toInt();
    return TokenOptimizer::thresholdForWindow(m_contextLimit, m_outputLimit, percent, reserved);
}

QString SubagentSession::compactionSystemPrompt() const
{
    // 与主代理同一个源：<appdir>/prompts/system_compaction_prompt.txt，回退到 qrc。
    // 走 AgentRegistry 的静态加载器而不是复制一段提示词 —— 两份提示词一旦分叉，
    // 主/子两条链产出的摘要格式就会不一致（这正是之前两文件并存踩过的坑）。
    QString prompt;
    AgentRegistry::loadPromptFromFile(QStringLiteral("compaction_prompt"),
                                      QStringLiteral("system_"), prompt);
    return prompt;
}

bool SubagentSession::startHistoryCompaction(const QJsonArray& projected, int autoLine)
{
    if (!m_provider) return false;

    // ── 按轮切分（ZCode groupByAssistantStartedRounds）────────────────────
    // auto 路径保留最近 1 组原文；摘要段至少 2 组才值得压（否则摘要和原文一样长）。
    const QVector<QPair<int, int>> rounds = CompactSelection::groups(projected);
    if (rounds.size() < 3) {
        // 正常状态（历史还短、或刚压完只剩摘要 + 保留组），不是异常 → 降到 debug，
        // 否则每个工具轮都会刷一条 info。
        qDebug() << "[Subagent" << m_agentName << "] auto compact skipped:"
                 << rounds.size() << "rounds, need >= 3";
        return false;
    }
    const int groupsPreserved = 1;
    // 超窗降级（ZCode truncateRuntimeEntriesForCompactRetry）：摘要请求自己超窗时，
    // 从**最老的组**整组丢弃后重试 —— 不切字符，语义上等于"这次压缩只看后半段历史"。
    // 丢几组由报错里的 token 缺口决定（mv_compactGapTokens），缺口未知时至少推进一组、
    // 并按 20% 组兜底。上限保证待摘要段仍有 2 组、并留 1 组给 tail。
    int dropped = property("mv_compactDropGroups").toInt();
    const int maxDroppable = qMax(0, int(rounds.size()) - 3);
    const int gap = property("mv_compactGapTokens").toInt();
    if (dropped > maxDroppable) dropped = maxDroppable;
    if (dropped > 0 || gap > 0) {
        int target = qMax(dropped + 1, int(rounds.size()) * 20 / 100);
        if (gap > 0) {
            int covered = 0;
            int g = dropped;
            while (g < maxDroppable) {
                QJsonArray grp;
                for (int k = rounds.at(g).first; k < rounds.at(g).second; ++k)
                    grp.append(projected.at(k));
                covered += AIStreamProcessor::estimateMessagesTokens(grp);
                ++g;
                if (covered >= gap) break;
            }
            target = qMax(dropped + 1, g);
        }
        dropped = qMin(target, maxDroppable);
        setProperty("mv_compactDropGroups", dropped);
    }
    const int earlyStart = dropped > 0 ? rounds.at(dropped).first : 0;
    int earlyEnd = rounds.at(rounds.size() - groupsPreserved).first;
    if (earlyStart >= earlyEnd) {
        qWarning() << "[Subagent" << m_agentName << "] auto compact skipped: nothing left to summarize";
        return false;
    }
    QJsonArray summarySlice;
    for (int i = earlyStart; i < earlyEnd; ++i)
        summarySlice.append(projected.at(i));
    if (!CompactSelection::hasEnoughRounds(summarySlice, summarySlice.size())) {
        qDebug() << "[Subagent" << m_agentName << "] auto compact skipped: not enough rounds to summarize";
        return false;
    }

    QString convText = CompactConvText::build(projected, earlyStart, earlyEnd, nullptr);
    if (convText.isEmpty()) {
        qWarning() << "[Subagent" << m_agentName << "] auto compact skipped: empty conversation text";
        return false;
    }
    if (earlyStart > 0) {
        // 与 ZCode COMPACT_PROMPT_TOO_LONG_RETRY_MARKER 同一句：告诉摘要模型前面被丢弃了
        convText = QStringLiteral("[earlier conversation truncated for compaction retry]\n\n")
                 + convText;
    }

    QJsonArray recentMsgs;
    for (int i = earlyEnd; i < projected.size(); ++i)
        recentMsgs.append(projected.at(i));

    const QString sysPrompt = compactionSystemPrompt();
    if (sysPrompt.isEmpty()) {
        // 与主代理同判据：提示词缺了就报错退出，绝不退到别的模板（会产出另一套格式）
        qCritical() << "[Subagent" << m_agentName
                    << "] system_compaction_prompt.txt is empty — compaction aborted";
        return false;
    }

    auto body = AIChatHelper::buildInitSummaryBody(
        m_provider->id(), m_model, sysPrompt,
        tr("Please summarize the following conversation:\n\n") + convText);

    // ── 摘要流：独立 SSEStreamClient，避免抢主链路的 onStreamFinished ──────
    auto pendingToolCalls = std::make_shared<QJsonArray>();
    auto anthropicBlocks = std::make_shared<QMap<int, QJsonObject>>();
    auto content = std::make_shared<QString>();
    auto sseErrorType = std::make_shared<QString>();
    auto sseErrorMessage = std::make_shared<QString>();

    auto* client = new SSEStreamClient(this);
    auto* processor = new AIStreamProcessor(m_provider, pendingToolCalls.get(),
                                            anthropicBlocks.get(), client);
    if (m_anthropicProvider)
        processor->setAnthropicProvider(m_anthropicProvider);
    client->setStreamProcessor(processor);
    // ZCode compact-disable-thinking-flag：压缩请求关掉思考，只取正文（省 token 也避免
    // 思考块被当成摘要正文的一部分落盘）
    client->setThinkingEnabled(false);

    connect(client, &SSEStreamClient::eventReceived, this,
            [content, sseErrorType, sseErrorMessage](const StreamEvent& evt){
        switch (evt.type) {
        case StreamEventType::TextDelta:
            *content += evt.text;
            break;
        case StreamEventType::ProviderError:
            *sseErrorType = evt.metadata.value(QStringLiteral("error_type")).toString();
            if (sseErrorType->isEmpty()) *sseErrorType = QStringLiteral("api_error");
            *sseErrorMessage = evt.message;
            break;
        default:
            break;
        }
    });

    connect(client, &SSEStreamClient::streamFinished, this,
            [this, client, content, sseErrorType, sseErrorMessage, recentMsgs]
            (const SSEStreamClient::ErrorInfo& streamError){
        setProperty("mv_compactBusy", false);
        client->deleteLater();   // 每个压缩点一个 client，用完即回收（child of this）

        // 会话已 abort / 超时收口：摘要回来也没用了，别把 finished 之后的会话再推起来
        if (m_status != QStringLiteral("running"))
            return;

        const QString formatted = AIChatHelper::formatCompactSummary(*content);
        if (formatted.isEmpty()) {
            // 摘要请求自己超窗（不是网络/鉴权问题）：先按 ZCode 的整组丢弃重试，
            // 每次丢掉覆盖缺口的最老几组，最多 kMaxPromptTooLongRetries 轮。
            // 这条分支必须排在"记失败"之前，否则一次超窗就把本轮压缩判死。
            if (property("mv_compactTooLongAttempts").toInt() < kMaxPromptTooLongRetries
                && AIChatHelper::isPromptTooLongError(*sseErrorType, *sseErrorMessage)) {
                const int attempt = property("mv_compactTooLongAttempts").toInt() + 1;
                setProperty("mv_compactTooLongAttempts", attempt);
                const int gap = AIChatHelper::promptTooLongTokenGap(*sseErrorMessage);
                setProperty("mv_compactGapTokens", qMax(0, gap));
                setProperty("mv_compactSkipOnce", false);
                // 同一次压缩尝试的原地重试：sendRequest 里据此跳过 rapid-refill 复评，
                // 沿用第一次算出的计数（否则丢几组就多记几次，容易误熔断）。
                setProperty("mv_compactRetryInPlace", true);
                qWarning() << "[Subagent" << m_agentName
                           << "] compact summary too long, dropping oldest rounds and retrying;"
                           << "dropped so far:" << property("mv_compactDropGroups").toInt()
                           << "gap:" << gap;
                sendRequest();   // 重新投影 → startHistoryCompaction 按 gap 再丢几组
                return;
            }
            // 失败语义与 ZCode 一致：记一次连续失败 → 本轮不再压、按原样把请求发出去
            // （下一轮重新判断），连续 3 次后熔断，不会无限重试摘要。
            const int failures = property("mv_compactFailures").toInt() + 1;
            setProperty("mv_compactFailures", failures);
            // 放弃这次压缩：降级状态必须归零。否则下次（哪怕几十轮之后）真需要压缩时，
            // 会继承这次的丢弃量，一上来就少看最老的一截历史 —— 那是静默损失。
            setProperty("mv_compactDropGroups", 0);
            setProperty("mv_compactGapTokens", 0);
            setProperty("mv_compactTooLongAttempts", 0);
            // 这次压缩没成：rapid-refill 跟踪不记账（ZCode 同样只在成功时 recordCompactSuccess），
            // 本次判定也一并丢弃，别留给下一次尝试。
            setProperty("mv_compactFromAuto", false);
            setProperty("mv_pendingRapidRefills", 0);
            qWarning() << "[Subagent" << m_agentName << "] auto compact failed,"
                       << "attempt" << failures << "/" << kMaxAutoCompactFailures
                       << "type:" << (sseErrorType->isEmpty() ? QStringLiteral("-") : *sseErrorType)
                       << "msg:" << sseErrorMessage->left(300)
                       << "streamErr:" << streamError.errorString
                       << "status:" << streamError.statusCode;
            setProperty("mv_compactSkipOnce", true);
            sendRequest();
            return;
        }
        setProperty("mv_compactFailures", 0);
        // 压缩成功：降级状态必须归零，否则下一次压缩会带着上次的丢弃量继续少看历史。
        setProperty("mv_compactDropGroups", 0);
        setProperty("mv_compactGapTokens", 0);
        setProperty("mv_compactTooLongAttempts", 0);
        // ZCode recordCompactSuccess：只有 auto 压缩成功才写回 rapid-refill 跟踪
        // （reactive 不记账，手动 /compact 在子代理里没有入口）。记的是**压缩前**
        // 那次 evaluate 的计数，工具轮计数同时归零。
        if (property("mv_compactFromAuto").toBool()) {
            setProperty("mv_rapidRefills", property("mv_pendingRapidRefills").toInt());
            setProperty("mv_toolTurnsSinceCompact", 0);
        }
        setProperty("mv_compactFromAuto", false);
        setProperty("mv_pendingRapidRefills", 0);
        applyHistoryCompaction(formatted, recentMsgs);
        sendRequest();
    });

    SSEStreamClient::RequestConfig streamCfg;
    streamCfg.url = QUrl(m_apiUrl);
    {
        QNetworkRequest tmpReq(streamCfg.url);
        tmpReq.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        tmpReq.setRawHeader("Accept", "text/event-stream");
        m_provider->setAuthHeaders(tmpReq, m_apiKey);
        AIChatHelper::applyCustomHeaders(tmpReq, m_customHeaders);
        if (m_apiUrl.startsWith("https")) {
            QSslConfiguration ssl;
            ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
            ssl.setProtocol(QSsl::TlsV1_2OrLater);
            tmpReq.setSslConfiguration(ssl);
        }
        QList<QPair<QByteArray, QByteArray>> headers;
        for (const auto& h : tmpReq.rawHeaderList())
            headers.append({h, tmpReq.rawHeader(h)});
        streamCfg.headers = headers;
    }
    streamCfg.body = QJsonDocument(body).toJson();
    // 摘要输出上限 20000（ZCode MAX_OUTPUT_TOKENS_FOR_SUMMARY），传输超时按子代理自己的
    // SSE 超时收紧到 2 分钟：压不出来就失败重来，别让整轮卡在摘要上。
    streamCfg.transferTimeout = qMin(m_sseTransferTimeoutMs, 120000);

    setProperty("mv_compactBusy", true);
    qInfo() << "[Subagent" << m_agentName << "] auto compact started:"
            << projected.size() << "msgs -> summarize" << earlyEnd
            << ", preserve" << recentMsgs.size() << "msgs, threshold" << autoLine;
    // 压缩期间整体时限必须继续跑：sendRequest 提前 return 不会走到它自己的 restart，
    // 而 onStreamFinished 刚把 m_timeoutTimer 停掉了。
    if (!m_finalRoundActive && m_timeoutMs > 0)
        m_timeoutTimer->start();

    client->startRequest(m_nam, streamCfg);
    return true;
}

void SubagentSession::applyHistoryCompaction(const QString& summary, const QJsonArray& recentMsgs)
{
    // ZCode applySummaryResult 等价：新历史 = [摘要 user 消息] + 保留的最近 1 组原文。
    // 不追加合成 assistant 消息（ZCode 同样不加，让模型对着摘要自然继续）。
    QString summaryContent =
        QStringLiteral("[Context Summary] The following is a summary of previous conversations:\n\n")
        + summary;
    if (!recentMsgs.isEmpty()) {
        // ZCode PRESERVED_MESSAGES_NOTE：摘要是在看不到保留段的情况下写的，
        // 不说明的话模型会以为摘要里"还没发生"的事真的没发生。
        summaryContent += QStringLiteral(
            "\n\nThe messages after this summary are the most recent messages from before compaction, "
            "kept verbatim. The summary was written without seeing them, so something it says has not "
            "happened yet may already have happened in them.");
    }
    // 带 CompactionMarker（"[Context Summary]" 命中 ManualEn）→ 下一轮它会被当成"上一份摘要"，
    // 原样进入待摘要段且不做 2000 字符裁剪，实现 ZCode 的增量摘要语义。
    QJsonObject summaryMsg{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), summaryContent},
        {QStringLiteral("injected"), true},
        {QStringLiteral("suppressDisplay"), true},
        {QStringLiteral("compacted"), true}
    };

    QJsonArray rebuilt;
    rebuilt.append(summaryMsg);
    for (const auto& m : recentMsgs)
        rebuilt.append(m);

    const int before = m_chatHistory.size();
    m_chatHistory = rebuilt;

    // 展示侧只留一行压缩标记：子代理卡片能看到"上下文被压过"，父会话仍然只拿最终结果
    // （ZCode 的 child 摘要只在 child session 里可见，不进父上下文）。
    m_displayHistory.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("assistant")},
        {QStringLiteral("content"),
         tr("[Context compacted] Earlier rounds were summarized into a checkpoint; "
            "the most recent round is kept verbatim.")},
        {QStringLiteral("compacted"), true}
    });
    emitDisplayUpdate();

    qInfo() << "[Subagent" << m_agentName << "] history compacted:"
            << before << "->" << m_chatHistory.size() << "msgs, summary"
            << summary.size() << "chars";
}

void SubagentSession::start()
{
    m_chatHistory = QJsonArray();
    m_displayHistory = QJsonArray();
    m_chatHistory.append(QJsonObject{{"role","user"},{"content",m_prompt}});
    m_displayHistory.append(QJsonObject{{"role","user"},{"content",m_prompt}});
    emitDisplayUpdate();
    resetTurnState();
    sendRequest();
}

void SubagentSession::resumeWithPrompt(const QString& prompt)
{
    if (m_status == QLatin1String("running")) return;
    beginTurnWithPrompt(prompt);
}

void SubagentSession::beginTurnWithPrompt(const QString& prompt)
{
    // 续聊（ZCode SendMessage → resumeFromStore）：上一轮历史原样保留，只追加新消息。
    // 子代理的上下文因此完整延续，不必让父代理复述。
    m_chatHistory.append(QJsonObject{{"role","user"},{"content",prompt}});
    m_displayHistory.append(QJsonObject{{"role","user"},{"content",prompt}});
    emitDisplayUpdate();
    resetTurnState();
    sendRequest();
}

void SubagentSession::queuePrompt(const QString& prompt)
{
    if (prompt.trimmed().isEmpty()) return;
    QStringList pending = property("mv_pendingMessages").toStringList();
    pending.append(prompt);
    setProperty("mv_pendingMessages", pending);
}

QString SubagentSession::takePendingPrompt()
{
    QStringList pending = property("mv_pendingMessages").toStringList();
    if (pending.isEmpty()) return QString();
    const QString first = pending.takeFirst();
    setProperty("mv_pendingMessages", pending);
    return first;
}

void SubagentSession::resetTurnState()
{
    // 作废在途的请求构建：新一轮的 payload/状态已变，旧 body 不能再发出去。
    setProperty("_mvBuildGen", property("_mvBuildGen").toInt() + 1);
    m_pendingToolCalls = QJsonArray();
    m_anthropicBlocks.clear();
    m_accumulatedContent.clear();
    m_accumulatedThinking.clear();
    m_toolCallCount = 0;
    m_recentToolCallSigs.clear();
    setLiveActive(false, &m_liveActive);
    m_liveToolName.clear();
    m_streamClient->setHttpRetryCount(0);
    // 压缩跟踪状态归零（动态属性，不进 sizeof）：rapid-refill 计数、工具轮计数、
    // 以及"这次压缩是否 auto / 是否原地降级重试"的暂存标记。mv_rapidRefills 用
    // removeProperty 清掉（不存在 = 尚未跟踪，对应 ZCode tracking undefined）。
    setProperty("mv_rapidRefills", QVariant());
    setProperty("mv_toolTurnsSinceCompact", 0);
    setProperty("mv_pendingRapidRefills", 0);
    setProperty("mv_compactFromAuto", false);
    setProperty("mv_compactRetryInPlace", false);
    // 新一轮启动：重置首字超时与无响应恢复计数
    m_firstTokenRetryCount = 0;
    m_autoRecoveryCount = 0;
    // 续聊必须清掉上一轮的收尾轮标记/兜底正文/流错误，否则会以"到限收尾"模式重跑，
    // 或在新一轮失败时把上一轮的旧结论当兜底输出。
    m_finalRoundActive = false;
    m_finalRoundReason.clear();
    m_lastPartialContent.clear();
    m_lastStreamError = SSEStreamClient::ErrorInfo();
    m_status = "running";
    if (m_timeoutMs > 0)
        m_timeoutTimer->start();
    m_streamProcessor->reset();
}

void SubagentSession::sendRequest()
{
    if(m_status != "running") return;

    // ══ 上下文压缩（ZCode 对齐）══════════════════════════════════════════
    // ZCode 里子代理就是一个完整 AgentRuntime：auto / reactive / microcompact 全跑同一套
    // 代码，只有 manual（/compact）没有入口。这里照同一顺序处理：
    //   ① microcompact 纯投影（只改这一次请求，不写回 m_chatHistory）
    //   ② 清理后仍超自动压缩线 → 先做一次 AI 摘要，重建历史后再发原请求
    // 旧实现是"清 tool 结果 + 砍成首尾两条"的破坏性写回：没有摘要、没有按轮，直接丢历史。
    const int autoLine = compactionAutoLine();

    QJsonArray payload = m_chatHistory;
    // 快算版本：不把整段历史 toJson() 一遍（原实现每次 sendRequest 在 GUI 线程上
    // 做一次 O(历史) 的分配+序列化，N 路子代理同时换工具轮时叠成明显尖峰）。
    int estTokens = AIStreamProcessor::estimateMessagesTokensFast(payload);

    // ① microcompact（ZCode compact/microcompact.ts）：把最老的可清理工具结果替换成
    //    "[Old tool result content cleared]"，最近几组不动。**默认关闭**（ZCode opt-in）；
    //    开启时清完**写回 m_chatHistory** —— 对应 ZCode 的 messageHistory.replaceMessages，
    //    下一轮估算真的下降，不会像纯投影那样每轮从原始历史重算。
    //    只改 content、不删消息，所以 tool_call/result 配对与后续索引切分都不受影响。
    //    触发口径：子代理的 accumulateExternal 不写 lastUsage，没有 API 实测可用，
    //    而它下面的压缩判定（estTokens >= autoLine）同样用估算 —— 两条线本来就同源，
    //    所以 trigger 传同一个 estTokens（不要传 -1，让"同源"这件事留在调用点可见）。
    if (autoLine > 0 && property("mv_microcompact").toBool()) {
        const auto micro = Microcompact::project(payload, autoLine, estTokens, estTokens, 0);
        if (micro.applied) {
            payload = micro.messages;
            m_chatHistory = payload;   // write back: provider-visible history is replaced
            estTokens = AIStreamProcessor::estimateMessagesTokensFast(payload);
            qInfo() << "[Subagent" << m_agentName << "] microcompact cleared"
                    << micro.clearedCount << "tool results (" << micro.clearedChars << "chars)"
                    << "(written back)";
        }
    }

    // ② 自动压缩：清理完仍在线以上才花一次摘要请求（与 ZCode turn loop 同序）。
    //    reactive 路径（provider 说上下文超了）会置 mv_forceCompact 跳过阈值判断。
    //    失败一次就放过当前这轮（mv_compactSkipOnce），连续 3 次失败熔断。
    const bool forceCompact = property("mv_forceCompact").toBool();
    // 摘要请求自己超窗时的"原地降级重试"（丢最老组再来一次）不算新的一次压缩尝试：
    // 必须沿用第一次的 rapid-refill 判定，否则每丢一次组就把计数 +1，几轮下来会误熔断。
    const bool compactRetryInPlace = property("mv_compactRetryInPlace").toBool();
    setProperty("mv_compactRetryInPlace", false);
    if (autoLine > 0
        && !property("mv_compactionOff").toBool()
        && !property("mv_compactBusy").toBool()
        && property("mv_compactFailures").toInt() < kMaxAutoCompactFailures
        && (forceCompact || estTokens >= autoLine))
    {
        if (property("mv_compactSkipOnce").toBool()) {
            setProperty("mv_compactSkipOnce", false);
            qWarning() << "[Subagent" << m_agentName
                       << "] auto compact skipped once after failure, sending as-is";
        } else {
            // ── 连压熔断（ZCode compact rapid-refill breaker）──────────────────
            // ZCode 在 turn loop 里 evaluateRapidRefill(...).shouldBlock 时抛
            // createCompactRapidRefillError 终止回合（runtime/methods/turn-loop.ts），
            // 子代理没有"新会话"可开，这里照同一语义以 failed 收口：父会话拿到的是一条
            // 失败的 task 结果 + 可读原因，而不是继续在超窗边缘反复白烧摘要调用。
            // 只拦 auto：reactive（provider 已报超窗）必须放行，否则真的超窗时无路可走，
            // 与 ZCode 只在 auto 分支判定 rapidRefill 一致。
            int rapidRefills = 0;
            bool fromAuto = false;
            if (forceCompact) {
                // 强制压缩只消费一次：压不动（轮数不够）也必须清标记，否则后面每轮都重试
                setProperty("mv_forceCompact", false);
            } else if (compactRetryInPlace) {
                rapidRefills = property("mv_pendingRapidRefills").toInt();
                fromAuto = property("mv_compactFromAuto").toBool();
            } else {
                const QVariant trackedRefills = property("mv_rapidRefills");
                const auto rf = CompactRapidRefill::evaluate(
                    trackedRefills.isValid() ? trackedRefills.toInt() : -1,
                    property("mv_toolTurnsSinceCompact").toInt());
                if (rf.shouldBlock) {
                    qWarning() << "[Subagent" << m_agentName
                               << "] rapid-refill breaker tripped; consecutive:"
                               << rf.consecutiveRapidRefills
                               << "toolTurnsSinceCompact:" << rf.toolTurnsSinceCompact;
                    abort(tr("Auto-compaction stopped: the context refilled within fewer than %1 "
                             "tool turns after compaction %2 times in a row. A file or tool output "
                             "may be too large — read it in smaller chunks, or start a new subagent task.")
                              .arg(CompactRapidRefill::kToolTurnThreshold)
                              .arg(CompactRapidRefill::kMaxConsecutive));
                    return;   // abort() 已发 finished，会话到此为止
                }
                rapidRefills = rf.consecutiveRapidRefills;
                fromAuto = true;
            }
            if (startHistoryCompaction(payload, autoLine)) {
                // 摘要成功落盘后才把这次判定写回跟踪状态（失败不记账，与 ZCode 一致）
                setProperty("mv_compactFromAuto", fromAuto);
                setProperty("mv_pendingRapidRefills", rapidRefills);
                return;   // 摘要请求在跑；回来由 applyHistoryCompaction 重建历史再重发
            }
        }
    }

    // 待办进度提醒：把本子代理的实时待办清单追加到本轮 payload 末尾的工具结果上
    // （只改 payload 副本，不写回 m_chatHistory），保持"一步一更新"节奏在视野内
    if (m_todoModel) {
        const QString todoReminder = AIChatHelper::buildTodoStateReminder(m_todoModel->items(), m_ownerKey);
        if (!todoReminder.isEmpty()) {
            for (int i = payload.size() - 1; i >= 0; i--) {
                if (!payload[i].isObject()) continue;
                auto obj = payload[i].toObject();
                if (obj["role"].toString() != QStringLiteral("tool")) continue;
                if (obj["content"].isString()) {
                    obj["content"] = obj["content"].toString() + QStringLiteral("\n\n") + todoReminder;
                    payload[i] = obj;
                }
                break;
            }
        }
    }

    // 上下文占用（估算）：与上面自动压缩同一口径（即将发出的这份消息历史），随展示
    // 历史末条下发（见 stampContextUsage）—— 前端子代理卡片画环形进度，运行中不轮询。
    setProperty("mv_ctxUsedTokens", estTokens);

    // 需要读成员/UI 状态的部分留在 GUI：system prompt、鉴权头、计时器。
    // 纯计算部分（normalize / formatTools / buildRequestBody / toJson）丢给后台池，
    // 不再让 GUI 线程为每个子代理每一轮做一次整段历史的序列化。
    const QString sysPrompt = buildSystemPrompt();
    const QString apiUrl = m_apiUrl;
    const QString thinking = m_thinkingMode;
    const QString model = m_model;
    const int outputLimit = m_outputLimit;
    const bool needsMaxTokens = m_provider->needsMaxTokens();
    const int transferTimeout = m_sseTransferTimeoutMs;
    AIProvider* provider = m_provider;

    QList<QPair<QByteArray,QByteArray>> headers;
    {
        QNetworkRequest tmpReq{QUrl(apiUrl)};
        tmpReq.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        tmpReq.setRawHeader("Accept", "text/event-stream");
        m_provider->setAuthHeaders(tmpReq, m_apiKey);
        // 模型条目自定义请求头（同主链路：由构造方按子代理自己的模型条目解析）
        AIChatHelper::applyCustomHeaders(tmpReq, m_customHeaders);
        if (apiUrl.startsWith("https")) {
            QSslConfiguration ssl;
            ssl.setPeerVerifyMode(QSslSocket::VerifyNone);
            ssl.setProtocol(QSsl::TlsV1_2OrLater);
            tmpReq.setSslConfiguration(ssl);
        }
        for (const auto& h : tmpReq.rawHeaderList())
            headers.append(qMakePair(h, tmpReq.rawHeader(h)));
    }

    // 构建代号：回调回来时若已有更新的请求、已被 abort 或状态已不是 running，
    // 直接丢弃这次结果，避免慢构建把过期的 body 发出去。
    const int buildGen = property("_mvBuildGen").toInt() + 1;
    setProperty("_mvBuildGen", buildGen);

    auto* watcher = new QFutureWatcher<SubagentBodyBuildResult>(this);
    connect(watcher, &QFutureWatcher<SubagentBodyBuildResult>::finished, this,
            [this, watcher, buildGen, apiUrl, thinking, transferTimeout, headers]() {
        watcher->deleteLater();
        if (m_status != QStringLiteral("running"))
            return;
        if (property("_mvBuildGen").toInt() != buildGen)
            return;   // 已被更新的一轮或 abort 取代
        const SubagentBodyBuildResult built = watcher->result();
        if (built.body.isEmpty()) {
            abort(tr("Request build failed: %1").arg(built.error));
            return;
        }

        SSEStreamClient::RequestConfig streamCfg;
        streamCfg.url = QUrl(apiUrl);
        streamCfg.headers = headers;
        streamCfg.body = built.body;
        streamCfg.transferTimeout = transferTimeout;

        m_streamClient->setThinkingEnabled(thinking != QStringLiteral("off"));
        // 计时起点＝发出请求（同主代理：clearAll 之后 start，totalMs 才含网络/排队/prefill，
        // TTFT 才不是恒 0）。看门狗静默重发 / 自动恢复重发都经这里重新起表。
        m_firstTokenMs = -1;
        m_lastContentMs = -1;
        m_contentReadBursts = 0;
        m_readHasContent = false;
        m_lastRequestCompletionTokens = 0;
        m_streamTimer.start();
        m_streamClient->startRequest(m_nam, streamCfg);
        // 收尾轮不再重新布防整体时限与首字看门狗：否则会"时限→收尾→时限"无限循环，
        // 且首字看门狗的静默重发会白耗收尾轮的预算。收尾轮由自己的看门狗兜底。
        if (!m_finalRoundActive) {
            if (m_timeoutMs > 0)
                m_timeoutTimer->start();
            armFirstTokenWatchdog();
        }
    });

    SubagentBodyBuildInput build;
    build.provider = provider;
    build.payload = payload;
    build.tools = m_filteredTools;
    build.model = model;
    build.thinkingMode = thinking;
    build.systemPrompt = sysPrompt;
    build.apiUrl = apiUrl;
    build.outputLimit = outputLimit;
    build.needsMaxTokens = needsMaxTokens;
    watcher->setFuture(QtConcurrent::run(subagentBuildPool(),
        [in = std::move(build)]() mutable { return buildSubagentBody(std::move(in)); }));
}

// 首字等待看门狗：超时未收到首个内容 token → 静默中止并重发同一请求（最多 kMaxFirstTokenRetries 次）
void SubagentSession::armFirstTokenWatchdog()
{
    if (m_firstTokenTimeoutMs <= 0) return;
    if (!m_firstTokenTimer) {
        m_firstTokenTimer = new QTimer(this);
        m_firstTokenTimer->setSingleShot(true);
        connect(m_firstTokenTimer, &QTimer::timeout, this, &SubagentSession::onFirstTokenTimeout);
    }
    m_firstTokenTimer->start(m_firstTokenTimeoutMs);
}

void SubagentSession::onFirstTokenTimeout()
{
    if (m_status != "running") return;
    if (!m_streamClient->isActive()) return;

    const bool exhausted = m_firstTokenRetryCount >= kMaxFirstTokenRetries;
    ++m_firstTokenRetryCount;
    qWarning() << "[Subagent" << m_agentName << "] first-token watchdog: no content within"
               << m_firstTokenTimeoutMs << "ms, attempt" << m_firstTokenRetryCount
               << "/" << kMaxFirstTokenRetries;

    // 静默中止：streamFinished 信号由 m_firstTokenResending 守卫吞掉
    m_firstTokenResending = true;
    m_streamClient->abort();
    m_firstTokenResending = false;

    if (exhausted) {
        m_status = "failed";
        m_result = QStringLiteral("No first token within %1 min after %2 retries")
                       .arg(m_firstTokenTimeoutMs / 60000).arg(kMaxFirstTokenRetries);
        m_displayHistory.append(QJsonObject{{"role","assistant"},{"content",m_result}});
        emitDisplayUpdate();
        Q_EMIT finished(m_result, m_status);
        return;
    }

    // 重发同一请求（sendRequest 会重新布防看门狗）
    m_accumulatedContent.clear();
    m_accumulatedThinking.clear();
    m_pendingToolCalls = QJsonArray();
    m_anthropicBlocks.clear();
    m_streamProcessor->reset();
    sendRequest();
}

void SubagentSession::onStreamFinished()
{
    if (m_status != "running") return;
    m_timeoutTimer->stop();
    if (m_firstTokenTimer) m_firstTokenTimer->stop();

    if(m_lastStreamError.hasError && m_status == "running"){
        const QString errBody = QString::fromUtf8(m_lastStreamError.responseBody).trimmed();

        // ── reactive compact（ZCode reactiveCompactAfterContextExceeded）──────────
        // provider 明确说"这次请求本身太长"时，不看阈值直接压一轮历史再重发同一请求。
        // auto 压缩发生在发请求之前，压不到"首轮 prompt 就超窗"这种情况；没有 reactive
        // 时这里只会把同一个超窗请求重试到失败。重试上限与主代理同口径（2 次）。
        if (!m_finalRoundActive
            && (m_lastStreamError.statusCode == 400 || m_lastStreamError.statusCode == 413)
            && property("mv_promptTooLongRetry").toInt() < kMaxReactiveCompactRetries
            && AIChatHelper::isPromptTooLongError(QString(), errBody))
        {
            const int n = property("mv_promptTooLongRetry").toInt() + 1;
            setProperty("mv_promptTooLongRetry", n);
            setProperty("mv_forceCompact", true);
            qWarning() << "[Subagent" << m_agentName
                       << "] context exceeded, reactive compact" << n << "/"
                       << kMaxReactiveCompactRetries << "body:" << errBody.left(300);
            m_accumulatedContent.clear();
            m_accumulatedThinking.clear();
            m_pendingToolCalls = QJsonArray();
            m_anthropicBlocks.clear();
            m_streamProcessor->reset();
            sendRequest();
            return;
        }

        m_streamClient->setHttpRetryCount(m_streamClient->httpRetryCount() + 1);
        const int retryCount = m_streamClient->httpRetryCount();
        // Qt 的 errorString 在 HTTP/2 下 reason phrase 恒为空（"...server replied: "），
        // 光看文案无法区分 429 / 400 / 413；真实状态码只存在于 statusCode，故每次重试都落日志。
        qWarning() << "[Subagent" << m_agentName << "] HTTP error, status:"
                   << m_lastStreamError.statusCode << "retry" << retryCount
                   << "/" << SSEStreamClient::maxHttpRetries()
                   << "url:" << m_apiUrl << "model:" << m_model
                   << "err:" << m_lastStreamError.errorString
                   << "body:" << errBody.left(500);
        if(retryCount <= SSEStreamClient::maxHttpRetries()){
            // 与首字看门狗重发路径保持一致：整段重传前必须清空已累积内容，
            // 否则重传的回复会拼在半截内容后面，子代理结果显示重复多份
            m_accumulatedContent.clear();
            m_accumulatedThinking.clear();
            m_pendingToolCalls = QJsonArray();
            m_anthropicBlocks.clear();
            m_streamProcessor->reset();
            sendRequest();
            return;
        }
        m_status = "failed";
        m_result = QString("HTTP error after %1 retries: %2")
                       .arg(SSEStreamClient::maxHttpRetries()).arg(m_lastStreamError.errorString);
        if(m_lastStreamError.statusCode > 0)
            m_result += QString(" [HTTP %1]").arg(m_lastStreamError.statusCode);
        if(!errBody.isEmpty())
            m_result += QStringLiteral("\n\nServer returned:\n%1").arg(errBody.left(2000));
        else if(!m_lastStreamError.responseBody.isEmpty())
            m_result += QStringLiteral("\n\nServer returned: [raw %1 bytes]")
                            .arg(m_lastStreamError.responseBody.size());
        // 收尾轮里连请求都发不出去：别把已经查到的证据丢掉，用收尾前的内容兜底
        if (m_finalRoundActive) {
            const QString fallback = !m_accumulatedContent.trimmed().isEmpty()
                                     ? m_accumulatedContent : m_lastPartialContent;
            if (!fallback.trimmed().isEmpty()) {
                m_result = QStringLiteral("[%1 · 请求失败，以下为到限前的最后内容]\n%2")
                               .arg(m_finalRoundReason, fallback);
            }
        }
        qWarning() << "[Subagent" << m_agentName << "] giving up, status:"
                   << m_lastStreamError.statusCode << "after" << SSEStreamClient::maxHttpRetries()
                   << "retries, body:" << errBody.left(2000);
        m_displayHistory.append(QJsonObject{{"role","assistant"},{"content",m_result}});
        emitDisplayUpdate();
        if (m_finalRoundTimer) m_finalRoundTimer->stop();
        Q_EMIT finished(m_result, m_status);
        return;
    }
    // 记住最近一次有实质内容的正文（跨轮保留）：带工具的轮次往往只有 tool_calls
    // 没有文字，到限收尾时这段正文才是兜底结论的唯一来源
    if (!m_accumulatedContent.trimmed().isEmpty())
        m_lastPartialContent = m_accumulatedContent;
    // 健康轮（产出内容或工具调用）：重置无响应恢复计数，长任务中偶发失败不累积
    if (!m_pendingToolCalls.isEmpty() || !m_accumulatedContent.trimmed().isEmpty())
        m_autoRecoveryCount = 0;
    if(!m_pendingToolCalls.isEmpty() && !m_filteredTools.isEmpty()){
        // 按实际工具调用数累计（一轮流式可能包含多个 tool_calls），
        // 避免每轮调用多工具时计数器增长过慢导致限制失效。
        int validCalls = 0;
        for (const auto& tc : std::as_const(m_pendingToolCalls)) {
            if (tc.isObject()) ++validCalls;
        }
        if (validCalls == 0) validCalls = 1;
        m_toolCallCount += validCalls;
        // 工具次数上限：到限不再直接 fail，改为走收尾轮——剥离工具做一次无工具请求，
        // 让子代理基于已有证据输出结论（评估器要 JSON 裁决，其余要自然语言总结）。
        // 用 >= 而非 > 触发，使收尾轮落在上限值上：如 maxToolCalls=49 时，
        // 第 49 次工具调用后即剥离，下一轮为无工具的最终结论请求。
        // m_maxToolCalls <= 0 means "uncapped" (the default for general / goal-evaluator):
        // neither strip the tools nor fail the session — only doom-loop detection and the
        // timeout watchdog can end such a run, and both now end with a conclusion.
        if (m_maxToolCalls > 0 && m_toolCallCount >= m_maxToolCalls) {
            requestFinalConclusion(QStringLiteral("工具调用上限 %1 次").arg(m_maxToolCalls));
            return;
        }
        // Doom loop 检测：记录本轮工具签名，若连续多轮完全相同则判定为死循环
        for (const auto& tc : std::as_const(m_pendingToolCalls)) {
            if (!tc.isObject()) continue;
            auto obj = tc.toObject();
            QString tName = obj["name"].toString();
            if (tName.isEmpty() && obj["function"].isObject())
                tName = obj["function"].toObject()["name"].toString();
            QString tArgs = obj["arguments"].toString();
            if (tArgs.isEmpty() && obj["function"].isObject())
                tArgs = obj["function"].toObject()["arguments"].toString();
            if (!tName.isEmpty()) {
                m_recentToolCallSigs.append({tName, tArgs});
                if (m_recentToolCallSigs.size() > kDoomLoopThreshold)
                    m_recentToolCallSigs.removeFirst();
            }
        }
        if (isDoomLoopDetected()) {
            // 死循环同样不空手退出：走收尾轮把已经查到的证据整理成结论交回调用方
            requestFinalConclusion(tr("重复调用同一工具 %1 次").arg(kDoomLoopThreshold));
            return;
        }
        executeSubagentTools();
        return;
    }
    // ── 流程验证修复：无工具调用时检查流程图是否有误 ──
    // 收尾轮不走修复循环：修复会再耗一轮工具预算，正好把"输出结论"的窗口用光
    if (!m_finalRoundActive && handleFlowRepair())
        return; // 修复已注入，继续流式循环

    // ── 模型无响应自动恢复（与主代理 autoRecoverTurn 同策略）：
    // 空响应/纯思考时写入可见占位说明 + 注入纠正性 user 消息（只进 API 历史，
    // 不进 displayHistory → 前端不可见），重发续跑；每会话限 kMaxAutoRecovery 次 ──
    if (m_accumulatedContent.trimmed().isEmpty()) {
        if (m_finalRoundActive) {
            // 收尾轮不再重试（重试只是白耗收尾预算）：直接走下方 finalize 的兜底，
            // 用收尾前累积的最后一段正文顶上，保证子代理不空手退出。
            qWarning() << "[Subagent" << m_agentName << "] final round produced no content";
        } else if (m_autoRecoveryCount < kMaxAutoRecovery) {
            ++m_autoRecoveryCount;
            const bool thinkingOnly = !m_accumulatedThinking.trimmed().isEmpty();
            const QString reason = thinkingOnly
                ? QStringLiteral("(Model only output thinking process, no actual response. Retrying to continue...)")
                : QStringLiteral("(Model returned an empty response. Retrying to continue...)");
            const QString corrective = thinkingOnly
                ? QStringLiteral("The previous response contained only thinking with no actual output. Please continue the task and provide a concrete response.")
                : QStringLiteral("The model returned an empty response. Please continue the task and provide a concrete response.");
            qWarning() << "[Subagent" << m_agentName << "] empty response, auto-recover"
                       << m_autoRecoveryCount << "/" << kMaxAutoRecovery;
            m_displayHistory.append(QJsonObject{{"role","assistant"},{"content",reason}});
            m_chatHistory.append(QJsonObject{{"role","user"},{"content",corrective}});
            emitDisplayUpdate();
            m_pendingToolCalls = QJsonArray();
            m_anthropicBlocks.clear();
            m_accumulatedContent.clear();
            m_accumulatedThinking.clear();
            m_streamProcessor->reset();
            sendRequest();
            return;
        }
        // 超限：按原样落盘空内容并正常结束（走下方 finalize）
        qWarning() << "[Subagent" << m_agentName << "] empty response persists after"
                   << kMaxAutoRecovery << "retries, finishing with empty result";
    }
    // 收尾轮兜底：模型没给出结论 → 用收尾前累积的最后一段正文顶上；再没有就
    // 明确说明到限未产出。子代理在任何路径下都不空手退出。
    QString finalText = m_accumulatedContent;
    if (m_finalRoundActive) {
        if (finalText.trimmed().isEmpty())
            finalText = m_lastPartialContent;
        if (finalText.trimmed().isEmpty())
            finalText = tr("[已到执行上限，未能产出结论]");
        // 前缀点明本次是被上限截断的，调用方才知道结论并不完整
        finalText = QStringLiteral("[%1 · 以下为到限前的最终结论]\n%2")
                        .arg(m_finalRoundReason, finalText);
    }
    {
        QJsonObject finalAsst;
        finalAsst["role"] = "assistant";
        finalAsst["content"] = finalText;
        if(!m_accumulatedThinking.isEmpty())
            finalAsst["reasoning_content"] = m_accumulatedThinking;
        // 终态消息同样带单步 timing（同主代理最终回复落盘口径）
        const QJsonObject finalTiming = collectStepTiming();
        if (!finalTiming.isEmpty()) finalAsst["timing"] = finalTiming;
        m_displayHistory.append(finalAsst);
    }
    setLiveActive(false, &m_liveActive);
    m_liveToolName.clear();
    if (m_liveHistoryThrottle) m_liveHistoryThrottle->stop();  // 终态已直发，撤掉挂起的补发
    emitDisplayUpdate();
    // 运行中通过 send_message 排进来的消息：正常情况下在工具轮边界
    // （finalizeAsyncToolExecution）就被取走注入了；走到这里说明本轮再没有工具轮
    // （模型直接给了最终回复），作为兜底开下一轮，不结束运行。
    if (const QString next = takePendingPrompt(); !next.isEmpty()) {
        if (m_finalRoundTimer) m_finalRoundTimer->stop();
        beginTurnWithPrompt(next);
        return;
    }
    m_status = "completed";
    m_result = finalText;
    if (m_finalRoundTimer) m_finalRoundTimer->stop();
    Q_EMIT finished(m_result, m_status);
}

// ── 到限收尾（结论轮）────────────────────────────────────────────────
// 工具次数上限 / 整体时限 / 死循环触顶时，剥离工具再发一轮「只输出结论」的请求，
// 让子代理把已经查到的证据整理成结论交回调用方，而不是直接 fail 退出只剩一句
// 错误文案。收尾轮自带看门狗（kFinalRoundTimeoutMs），它自己也没产出时才用
// 已累积内容兜底收口——任何路径下子代理都不会空手退出。
void SubagentSession::requestFinalConclusion(const QString& limitReason)
{
    if (m_finalRoundActive) return;   // 已在收尾轮，避免二次触发
    m_finalRoundActive = true;
    m_finalRoundReason = limitReason;
    qWarning() << "[Subagent" << m_agentName << "] final conclusion round:" << limitReason;

    // 收尾轮之前把已累积的正文留一份：收尾轮空回时用它兜底（卡片不至于空白）
    if (!m_accumulatedContent.trimmed().isEmpty())
        m_lastPartialContent = m_accumulatedContent;

    m_timeoutTimer->stop();            // 整体时限交棒给收尾轮看门狗，避免"时限→收尾→时限"死循环
    if (m_firstTokenTimer) m_firstTokenTimer->stop();
    // 打断在途流（超时路径尤其需要）：abort 会发 streamFinished，守卫吞掉，
    // 否则这条错误会走 HTTP 重试分支把收尾轮顶掉
    if (m_streamClient->isActive()) {
        m_finalRoundAborting = true;
        m_streamClient->abort();
        m_finalRoundAborting = false;
    }

    // 收尾轮只能出文本：剥离工具与待执行调用
    m_filteredTools = QJsonArray();
    m_pendingToolCalls = QJsonArray();
    m_anthropicBlocks.clear();
    m_accumulatedContent.clear();
    m_accumulatedThinking.clear();
    m_streamProcessor->reset();

    m_chatHistory.append(QJsonObject{{"role","user"},{"content",buildFinalConclusionPrompt()}});
    m_displayHistory.append(QJsonObject{
        {"role","user"},
        {"content", QStringLiteral("[%1 · 输出最终结论]").arg(limitReason)}});
    emitDisplayUpdate();

    m_finalRoundTimer->start(kFinalRoundTimeoutMs);
    sendRequest();
}

// 收尾轮注入的用户提示：评估器要 JSON 裁决（GoalEvaluator 按 JSON 解析），
// 其余子代理要一段能直接交回主代理的自然语言结论。
QString SubagentSession::buildFinalConclusionPrompt() const
{
    if (m_forceFinalWithoutTools) {
        return QStringLiteral(
            "You have reached the tool verification limit. Stop calling tools "
            "and output your final conclusion NOW based on all evidence gathered "
            "so far. You MUST output the verdict in the required JSON format:\n"
            "{\"verdict\":\"done|blocked|continue\",\"reason\":\"<one short sentence>\"}");
    }
    return QStringLiteral(
        "You have reached the execution limit. No more tools are available — do not "
        "try to call any. Based ONLY on what you have already found, output your "
        "final conclusion NOW. This is the only output the caller will see, so make "
        "it self-contained:\n"
        "1) What the task was and how far you got\n"
        "2) The concrete findings so far (file paths, key values, error messages)\n"
        "3) What is still unfinished, and why\n"
        "4) The recommended next step for the caller\n"
        "Be concise but complete. Do not ask questions and do not call tools.");
}

// 收尾轮自身的看门狗：收尾轮也不能无限等，超时用已累积内容兜底收口
void SubagentSession::onFinalRoundTimeout()
{
    if (m_status != "running") return;
    m_finalRoundTimer->stop();
    m_timeoutTimer->stop();
    if (m_firstTokenTimer) m_firstTokenTimer->stop();
    m_streamClient->abort();

    QString content = m_accumulatedContent.trimmed().isEmpty()
                    ? m_lastPartialContent : m_accumulatedContent;
    if (content.trimmed().isEmpty())
        content = tr("[已到执行上限，未能产出结论]");

    m_status = "timeout";
    m_result = QStringLiteral("[%1 · 收尾轮超时，以下为到限前的最后内容]\n%2")
                   .arg(m_finalRoundReason, content);
    m_displayHistory.append(QJsonObject{{"role","assistant"},{"content",m_result}});
    emitDisplayUpdate();
    qWarning() << "[Subagent" << m_agentName << "] final round timed out after"
               << kFinalRoundTimeoutMs << "ms";
    Q_EMIT finished(m_result, m_status);
}

void SubagentSession::executeSubagentTools()
{
    m_asyncPendingCount = 0;
    m_asyncResults.clear();
    m_asyncResultArgs.clear();
    m_asyncSavedAssistantToolCalls = QJsonArray();

    // 子代理拟人化：进入工具执行阶段，标记"正在调用工具"并实时推送
    setLiveActive(true, &m_liveActive);
    {
        QString tName;
        for (const auto& tc : std::as_const(m_pendingToolCalls)) {
            if (!tc.isObject()) continue;
            auto obj = tc.toObject();
            tName = obj["name"].toString();
            if (tName.isEmpty() && obj["function"].isObject())
                tName = obj["function"].toObject()["name"].toString();
            if (!tName.isEmpty()) break;
        }
        m_liveToolName = tName;
    }
    emitLiveHistory();

    // Phase 1: 不阻塞预检查所有工具的权限
    beginPhase1PreCheck();

    // 如果没有需要用户确认的权限，直接执行
    if (!m_asyncPermPending) {
        runPhase3MainLoop(0, QJsonArray());
    }
    // 否则 executeSubagentTools 返回（不阻塞），等待用户回复后由 continueExecuteSubagentTools 续行
}

// 子代理拟人化：把"已提交历史 + 进行中消息"合并到一起推送，
// 供前端实时推导四态（说内容/调用工具/思考/摸鱼）。
void SubagentSession::emitLiveHistory()
{
    QJsonArray combined = m_displayHistory;
    if (m_liveActive) {
        QJsonObject live;
        live["role"] = "assistant";
        if (!m_accumulatedContent.isEmpty())
            live["content"] = m_accumulatedContent;
        if (!m_accumulatedThinking.isEmpty())
            live["reasoning_content"] = m_accumulatedThinking;
        if (!m_pendingToolCalls.isEmpty())
            live["tool_calls"] = m_pendingToolCalls;
        if (!m_liveToolName.isEmpty())
            live["liveTool"] = m_liveToolName;
        live["ts"] = double(QDateTime::currentMSecsSinceEpoch());
        live["live"] = true;
        stampContextUsage(live);
        combined.append(live);
    }
    Q_EMIT historyUpdated(combined);
}

void SubagentSession::stampContextUsage(QJsonObject& msg) const
{
    // 上下文占用（估算）随展示历史末条下发：前端子代理卡片据此画「上下文已用 x%」。
    // 与 ts 同一条路 —— 只带当前这一拍的值；完成后不再有请求，数值冻结在最后一次估算上。
    const int used = property("mv_ctxUsedTokens").toInt();
    if (used <= 0 || m_contextLimit <= 0) return;
    msg[QStringLiteral("ctxUsed")] = used;
    msg[QStringLiteral("ctxLimit")] = m_contextLimit;
}

// 进度推送：给刚落进展示历史的末条补一个到达时间戳再发。所有提交路径统一走
// 这里，保证首末时间戳覆盖到每条消息，前端据此推导「已用工具次数 / 已处理时长」。
void SubagentSession::emitDisplayUpdate()
{
    if (!m_displayHistory.isEmpty()) {
        QJsonObject last = m_displayHistory.at(m_displayHistory.size() - 1).toObject();
        if (!last.contains(QStringLiteral("ts")))
            last[QStringLiteral("ts")] = double(QDateTime::currentMSecsSinceEpoch());
        stampContextUsage(last);
        m_displayHistory[m_displayHistory.size() - 1] = last;
    }
    Q_EMIT historyUpdated(m_displayHistory);
}

// 单步 timing：与主代理 AIChatDialog::collectStreamTiming 同一构建口径
// （AIChatHelper::buildTimingObject）。totalMs 自发出请求起算、含本步工具执行——
// 主代理同样在工具轮完成后才把 roundTiming 内联进 assistant 消息；firstTokenMs <0
// （没等到内容 token）时不写；带内容的网络读 <2（整包缓冲）时 genMs 传 -1，不出速度。
QJsonObject SubagentSession::collectStepTiming() const
{
    if (!m_streamTimer.isValid()) return QJsonObject();
    const qint64 genMs = (m_contentReadBursts >= 2 && m_firstTokenMs >= 0
                          && m_lastContentMs >= m_firstTokenMs)
        ? m_lastContentMs - m_firstTokenMs : -1;
    const int charCount = m_accumulatedContent.size() + m_accumulatedThinking.size();
    return AIChatHelper::buildTimingObject(m_streamTimer.elapsed(), m_firstTokenMs, genMs,
                                           charCount, m_lastRequestCompletionTokens);
}

void SubagentSession::scheduleLiveHistory()
{
    if (!m_liveHistoryThrottle) {
        m_liveHistoryThrottle = new QTimer(this);
        m_liveHistoryThrottle->setSingleShot(true);
        m_liveHistoryThrottle->setInterval(100);
        connect(m_liveHistoryThrottle, &QTimer::timeout, this, &SubagentSession::emitLiveHistory);
    }
    // 并发自适应：多个子代理同时 live 输出时放宽到 250ms，并发结束自动回落 100ms。
    //
    // 注意 QTimer::setInterval() 对**运行中**的定时器是 stop()+start() 语义（Qt 文档：
    // "Setting the interval of a running timer will change the interval, stop() and then
    // start() the timer"）。本函数每个 TextDelta/ReasoningDelta 都会调用，如果无条件
    // setInterval，持续流式输出会把窗口不断重置，单发定时器永远等不到超时 —— live
    // 推送被饿死到流暂停才发一帧，多子代理时窗口被放宽到 250ms，触发概率更高。
    // 因此只在未运行时改写间隔并启动：已排上的那一拍照常发，下一拍再采用新间隔。
    if (!m_liveHistoryThrottle->isActive()) {
        m_liveHistoryThrottle->setInterval(s_liveSessionCount.loadRelaxed() > 1 ? 250 : 100);
        m_liveHistoryThrottle->start();
    }
}

void SubagentSession::beginPhase1PreCheck()
{
    m_asyncPermPending = false;
    m_asyncPermTotal = 0;
    m_asyncPermRequestIds.clear();
    m_asyncPermResults.clear();
    m_asyncPermAskIndices.clear();
    m_asyncPermErrorMap.clear();
    m_asyncPermKeyMap.clear();
    m_asyncPermPathMap.clear();

    // ════════════════════════════════════════════════════════════
    // Phase 1: 预检查所有工具的权限（不阻塞），收集需要 Ask 的工具
    // ════════════════════════════════════════════════════════════
    int phaseIdx = 0;  // 模拟主循环的 resultIndex
    for (int ti = 0; ti < m_pendingToolCalls.size(); ++ti) {
        const auto& tc = m_pendingToolCalls[ti];
        if (!tc.isObject()) continue;  // 非对象条目，主循环会跳过，不占 resultIndex
        auto obj = tc.toObject();
        QString tName = obj["name"].toString();
        if (tName.isEmpty() && obj["function"].isObject())
            tName = obj["function"].toObject()["name"].toString();
        if (tName.isEmpty()) { phaseIdx++; continue; }

        // 检查工具是否可用
        bool toolAllowed = false;
        for (const auto& ft : m_filteredTools) {
            if (ft.isObject() && ft.toObject()["name"].toString() == tName)
                { toolAllowed = true; break; }
        }
        if (!toolAllowed) {
            m_asyncPermErrorMap[phaseIdx] =
                QStringLiteral("TOOL CALL REJECTED: Tool '%1' is not available in the current agent mode.").arg(tName);
            phaseIdx++;
            continue;
        }

        // 解析参数
        auto rawArgs = obj["arguments"].toString();
        if (rawArgs.isEmpty() && obj["function"].isObject())
            rawArgs = obj["function"].toObject()["arguments"].toString();
        auto jsonDoc = QJsonDocument::fromJson(rawArgs.toUtf8());
        if (jsonDoc.isNull()) {
            QString fixed = rawArgs.trimmed();
            if (!fixed.isEmpty() && !fixed.endsWith('}'))
                fixed += '}';
            fixed.remove('\r'); fixed.remove('\n');
            jsonDoc = QJsonDocument::fromJson(fixed.toUtf8());
        }
        QJsonObject argsObj = jsonDoc.object();

        // 非阻塞权限检查
        auto perm = checkToolPermissionNoBlock(tName, argsObj);
        if (perm.result == PermCheck::Deny) {
            m_asyncPermErrorMap[phaseIdx] = perm.error;
        } else if (perm.result == PermCheck::Ask) {
            QString reqId = QUuid::createUuid().toString(QUuid::Id128);
            QString op = perm.permissionKey;
            if (op.isEmpty())
                op = tName;
            // 发射信号加入队列（不阻塞）
            Q_EMIT permissionRequired(reqId, tName, perm.displayPath, op, reinterpret_cast<quintptr>(this));
            m_asyncPermRequestIds.append(reqId);
            m_asyncPermResults[reqId] = false; // 默认拒绝，等用户回复后更新
            m_asyncPermKeyMap[reqId] = perm.permissionKey;
            m_asyncPermPathMap[reqId] = perm.displayPath;
            m_asyncPermAlwaysMap[reqId] = perm.alwaysPattern;
            m_asyncPermAskIndices.append(phaseIdx);
            m_asyncPermTotal++;
        }
        // PermCheck::Allow → 不做任何记录（在 Phase 3 中视为允许）
        phaseIdx++;
    }

    if (m_asyncPermTotal > 0) {
        m_asyncPermPending = true;
        // general 子代理不设超时(永远等待);其他子代理 60 秒自动拒绝
        if (m_agentName != QLatin1String("general")) {
            QTimer::singleShot(60000, this, [this]() {
                if (m_asyncPermPending) {
                    for (const auto& rid : m_asyncPermRequestIds)
                        m_asyncPermResults[rid] = false;
                    m_asyncPermTotal = 0;
                    continueExecuteSubagentTools();
                }
            });
        }
    }
}

void SubagentSession::continueExecuteSubagentTools()
{
    if (!m_asyncPermPending) return;
    m_asyncPermPending = false;

    // 应用批量权限结果：将被拒绝的 Ask 工具记入错误映射
    for (int i = 0; i < m_asyncPermAskIndices.size(); ++i) {
        int idx = m_asyncPermAskIndices[i];
        QString reqId = m_asyncPermRequestIds[i];
        bool granted = m_asyncPermResults.value(reqId, false);
        if (!granted) {
            m_asyncPermErrorMap[idx] = QStringLiteral("TOOL CALL REJECTED: Permission denied by user.");
        }
    }

    runPhase3MainLoop(0, QJsonArray());
}

void SubagentSession::runPhase3MainLoop(int startResultIndex, const QJsonArray& startSavedCalls)
{
    QJsonArray savedAssistantCalls = startSavedCalls;
    int resultIndex = startResultIndex;

    for(const auto& tc : std::as_const(m_pendingToolCalls)){
        if (!tc.isObject()) continue;
        auto obj = tc.toObject();
        auto info = m_provider->extractToolCall(obj);
        if(info.id.isEmpty()){
            info.id = QStringLiteral("sub_call_%1").arg(resultIndex);
            obj["id"] = info.id;
        }
        if(info.name.isEmpty()) info.name = obj["name"].toString();
        if(info.name.isEmpty() && obj["function"].isObject()){
            auto func = obj["function"].toObject();
            if(!func["name"].toString().isEmpty()) info.name = func["name"].toString();
        }
        if(info.name.isEmpty()){
            ToolCallResult tr;
            tr.toolName = info.name;
            tr.toolCallId = info.id;
            tr.error = "TOOL CALL FAILED: Tool name is empty.";
            tr.originalIndex = resultIndex;
            m_asyncResults[resultIndex] = tr;
            m_asyncResultArgs[resultIndex] = QJsonObject();
            savedAssistantCalls.append(obj);
            resultIndex++;
            continue;
        }
        Q_EMIT toolRunning(info.name);
        QString error, result;
        QJsonArray syncImages;   // screenshot/read_media 的出图，随工具结果消息回传给子代理
        {
            bool toolAllowed = false;
            for(const auto& ft : m_filteredTools){
                if(ft.isObject() && ft.toObject()["name"].toString() == info.name){
                    toolAllowed = true; break;
                }
            }
            if(!toolAllowed){
                error = QStringLiteral("TOOL CALL REJECTED: Tool '%1' is not available in the current agent mode.").arg(info.name);
            }
        }
        auto rawArgs = info.argsStr.trimmed();
        auto jsonDoc = QJsonDocument::fromJson(rawArgs.toUtf8());
        if(jsonDoc.isNull() && !rawArgs.isEmpty() && !rawArgs.endsWith('}'))
            jsonDoc = QJsonDocument::fromJson((rawArgs + '}').toUtf8());
        if(jsonDoc.isNull()){
            QString fixed = rawArgs;
            fixed.remove('\r'); fixed.remove('\n');
            jsonDoc = QJsonDocument::fromJson(fixed.toUtf8());
        }
        // ── 后台任务归属：执行 `bash background` 时把宿主的会话级后台目录带进去 ──
        // 子代理不是 ChatSession，不注入的话日志会落到 _default，BackgroundTaskWatcher 按目录名
        // 反查会话时谁也认不回来 ⇒ 后台任务跑完没人被唤醒。只在**执行口**注入，不回写 jsonDoc：
        // 那份对象还会存进 m_asyncResultArgs（工具卡片/历史会看到这个内部键），与主代理
        // ToolExecutionDispatcher 的口径一致（它也只改 req.args 的局部副本）。
        auto withBgDir = [this](const QString& toolName, const QJsonObject& args) -> QJsonObject {
            static const QSet<QString> bgCapable = {
                QStringLiteral("bash"), QStringLiteral("shell"),
                QStringLiteral("execute_command")};
            if (!bgCapable.contains(toolName)) return args;
            if (args.contains(QStringLiteral("_bgSessionDir"))) return args;
            const QString hostId = hostSessionId();
            if (hostId.isEmpty()) return args;
            QJsonObject out = args;
            out[QStringLiteral("_bgSessionDir")] = AIChatHelper::bgSessionDir(hostId);
            return out;
        };
        // ── 沙盒权限检查（使用 Phase 1 预检查结果，不阻塞） ──
        if (error.isEmpty()) {
            auto errIt = m_asyncPermErrorMap.find(resultIndex);
            if (errIt != m_asyncPermErrorMap.end()) {
                error = errIt.value();
            }
        }
        Q_EMIT toolCallStarted(info.name, rawArgs);

        auto strategy = m_strategyReg ? m_strategyReg->lookup(info.name) : ExecutionStrategy::SyncMainThread;

        // ── question 工具(InteractiveBlocking):转发给主代理弹窗,阻塞等待用户回答 ──
        if (error.isEmpty() && strategy == ExecutionStrategy::InteractiveBlocking
            && info.name == QLatin1String("question")) {
            QString qAnswer = requestInteractiveQuestion(info.id, jsonDoc.object());
            ToolCallResult tr;
            tr.toolName = info.name;
            tr.toolCallId = info.id;
            tr.result = qAnswer;
            bool allowEmpty = jsonDoc.object().value(QStringLiteral("allow_empty")).toBool(false);
            tr.error = (qAnswer.isEmpty() && !allowEmpty)
                       ? QStringLiteral("TOOL CALL FAILED: User did not provide an answer.")
                       : QString();
            tr.originalIndex = resultIndex;
            m_asyncResults[resultIndex] = tr;
            m_asyncResultArgs[resultIndex] = jsonDoc.object();
            savedAssistantCalls.append(obj);
            resultIndex++;
        }
        else if (error.isEmpty() && strategy == ExecutionStrategy::AsyncWorkerThread) {
            m_asyncPendingCount++;
            int thisIndex = resultIndex;
            ToolCallRequest req;
            req.toolName = info.name;
            req.toolCallId = info.id;
            req.args = withBgDir(info.name, jsonDoc.object());
            req.originalIndex = thisIndex;

            // ── 文件变更追踪：这里只确定目标路径（正则/JSON 读，O(1)）。
            //    原始内容的读取挪到 worker，且必须发生在工具执行之前。
            QString asyncTrackedFilePath;
            static const QSet<QString> asyncFileWriteTools = {
                QStringLiteral("write_file"), QStringLiteral("write"),
                QStringLiteral("edit_file"), QStringLiteral("edit"),
                QStringLiteral("edit_lines"), QStringLiteral("apply_patch")
            };
            const bool trackFileWrite = m_fileChangeTracker && asyncFileWriteTools.contains(info.name);
            if (trackFileWrite) {
                if (info.name == QStringLiteral("apply_patch")) {
                    QString patchText = jsonDoc.object().value(QStringLiteral("patchText")).toString();
                    if (patchText.isEmpty()) patchText = jsonDoc.object().value(QStringLiteral("patch_text")).toString();
                    static const QRegularExpression fileRe(
                        QStringLiteral("\\*\\*\\* (?:Update|Add|Delete) File:\\s*(\\S+)"));
                    auto it = fileRe.globalMatch(patchText);
                    if (it.hasNext())
                        asyncTrackedFilePath = it.next().captured(1).trimmed();
                } else {
                    asyncTrackedFilePath = jsonDoc.object().value(QStringLiteral("filePath")).toString();
                    if (asyncTrackedFilePath.isEmpty())
                        asyncTrackedFilePath = jsonDoc.object().value(QStringLiteral("path")).toString();
                }
            }
            const QString snapDir = (trackFileWrite && m_fileSnapshots)
                ? m_fileSnapshots->snapDir() : QString();
            const QString trackPath = asyncTrackedFilePath;

            auto* watcher = new QFutureWatcher<SubagentToolOutcome>(this);
            connect(watcher, &QFutureWatcher<SubagentToolOutcome>::finished, this,
                    [this, watcher, thisIndex, trackPath, snapDir,
                     toolName = info.name]() {
                SubagentToolOutcome outcome = watcher->result();
                ToolCallResult futureResult = outcome.result;
                watcher->deleteLater();
                // BUG-27 修复：原代码在取消标志为 true 时直接 return，导致 m_asyncPendingCount
                // 永不归零 -> finalizeAsyncToolExecution() 永不触发 -> 子代理确定性挂起。
                // 看门狗超时会置共享 m_asyncCancelFlag=1，同批其他工具的完成回调也被拦截。
                // 修复：取消时仍存储 CANCELLED 结果并减计数，仅跳过文件变更追踪。
                const bool wasCancelled = m_asyncCancelFlag->loadRelaxed();
                if (wasCancelled) {
                    futureResult.error = QStringLiteral("CANCELLED");
                    futureResult.result.clear();
                }

                // 动作后自动附状态截图（uia_action / wait 走异步路径，完成回调已在主线程）。
                // 与主代理 onAsyncToolFinished 的 asyncInputTool 分支同法；取消时不补截。
                if (!wasCancelled && futureResult.error.isEmpty() && modelCanReceiveImages()
                    && (isComputerUseInputTool(toolName) || toolName == QLatin1String("wait"))) {
                    futureResult.result = ComputerUseIndicator::captureAndMergePostActionState(
                        m_fileToolEngine, toolName, futureResult.result, -1, &futureResult.images);
                }

                // 不满足追踪条件（或已取消/失败）时直接收口；否则把整文件读取、
                // diff、MD5、快照写盘丢给 IO 池，完成后再回 GUI 注册变更并收口。
                const bool trackEligible = !wasCancelled && m_fileChangeTracker
                    && !trackPath.isEmpty() && futureResult.error.isEmpty();
                auto finishOne = [this, thisIndex,
                                  futureResult = std::move(futureResult)]() mutable {
                    m_asyncResults[thisIndex] = std::move(futureResult);
                    m_asyncPendingCount--;
                    if (m_asyncPendingCount == 0)
                        finalizeAsyncToolExecution();
                };
                if (trackEligible) {
                    const QByteArray origContent = outcome.origContent;
                    const bool fileExisted = outcome.fileExisted;
                    auto* trackWatcher = new QFutureWatcher<SubagentTrackOutcome>(this);
                    connect(trackWatcher, &QFutureWatcher<SubagentTrackOutcome>::finished, this,
                            [this, trackWatcher, trackPath, origContent, fileExisted,
                             finishOne = std::move(finishOne)]() mutable {
                        trackWatcher->deleteLater();
                        const SubagentTrackOutcome tracked = trackWatcher->result();
                        if (tracked.ok && m_fileChangeTracker) {
                            m_fileChangeTracker->trackFileChange(
                                trackPath, origContent, tracked.added, tracked.deleted,
                                tracked.hash, m_historyIndex, tracked.snapId, !fileExisted);
                        }
                        finishOne();
                    });
                    trackWatcher->setFuture(QtConcurrent::run(subagentIOPool(),
                        [trackPath, origContent, snapDir]() {
                            return trackSubagentFileWrite(trackPath, origContent, snapDir);
                        }));
                } else {
                    finishOne();
                }
            });
            // general 子代理工具看门狗不限制;其他子代理 5 分钟
            int wdMs = (m_agentName == QLatin1String("general"))
                       ? AsyncToolWorker::kInfiniteWatchdogMs
                       : AsyncToolWorker::kDefaultWatchdogMs;
            FileToolEngine* toolEngine = m_fileToolEngine;
            QSharedPointer<QAtomicInt> cancelFlag = m_asyncCancelFlag;
            watcher->setFuture(QtConcurrent::run(
                [req, toolEngine, cancelFlag, wdMs, trackPath]() {
                    return runSubagentTool(req, toolEngine, cancelFlag, wdMs, trackPath);
                }));

            m_asyncResultArgs[thisIndex] = jsonDoc.object();
            savedAssistantCalls.append(obj);
            resultIndex++;
        } else {
            if(error.isEmpty()){
#ifndef STANDALONE_AI
                if(info.name.startsWith("list_models") || info.name.startsWith("get_model_params") ||
                   info.name.startsWith("get_node_params") || info.name.startsWith("get_viewport") ||
                   info.name.startsWith("list_nodes") || info.name.startsWith("create_node") ||
                   info.name.startsWith("connect_nodes") || info.name.startsWith("set_node_param") ||
                   info.name.startsWith("move_node") ||
                   info.name.startsWith("search_models") || info.name.startsWith("validate_flow") ||
                   info.name.startsWith("get_flow_template") || info.name.startsWith("auto_layout") ||
                   info.name.startsWith("get_connection_rules") || info.name.startsWith("list_nodes_with_routes") ||
                   info.name.startsWith("get_node_doc") || info.name.startsWith("delete_node") ||
                   info.name.startsWith("get_flow_schema") || info.name.startsWith("save_flow") ||
                   info.name.startsWith("new_flow") || info.name.startsWith("list_scripts") ||
                   info.name.startsWith("get_script_detail") || info.name.startsWith("create_function") ||
                   info.name.startsWith("load_image") || info.name.startsWith("test_flow") ||
                   info.name.startsWith("flow_catalog") || info.name.startsWith("flow_read") ||
                   info.name.startsWith("flow_check") || info.name.startsWith("flow_build") ||
                   info.name.startsWith("flow_run")){
                    if(info.name == "list_models")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->getAvailableModels()).toJson(QJsonDocument::Compact));
                    else if(info.name == "get_model_params")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->getModelParams(
                            jsonDoc.object().value("model_name").toString())).toJson(QJsonDocument::Compact));
                    else if(info.name == "get_node_params")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->getNodeParams(
                            jsonDoc.object().value("node_id").toString())).toJson(QJsonDocument::Compact));
                    else if(info.name == "get_viewport")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->getViewport()).toJson(QJsonDocument::Compact));
                    else if(info.name == "list_nodes")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->listNodes()).toJson(QJsonDocument::Compact));
                    else if(info.name == "create_node")
                        result = m_nodeToolEngine->executeCreateNode(jsonDoc.object(), error);
                    else if(info.name == "connect_nodes")
                        result = m_nodeToolEngine->executeConnectNodes(jsonDoc.object(), error);
                    else if(info.name == "set_node_param")
                        result = m_nodeToolEngine->executeSetNodeParam(jsonDoc.object(), error);
                    else if(info.name == "move_node")
                        result = m_nodeToolEngine->executeMoveNode(jsonDoc.object(), error);
                    else if(info.name == "search_models")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->searchModels(
                            jsonDoc.object().value("keyword").toString())).toJson(QJsonDocument::Compact));
                    else if(info.name == "validate_flow")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->validateFlow()).toJson(QJsonDocument::Compact));
                    else if(info.name == "get_flow_template")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->getFlowTemplate(
                            jsonDoc.object().value("template_name").toString())).toJson(QJsonDocument::Compact));
                    else if(info.name == "auto_layout")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->autoLayout()).toJson(QJsonDocument::Compact));
                    else if(info.name == "get_connection_rules")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->getConnectionRules(
                            jsonDoc.object().value("port_type").toString())).toJson(QJsonDocument::Compact));
                    else if(info.name == "list_nodes_with_routes")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->listNodesWithRoutes()).toJson(QJsonDocument::Compact));
                    else if(info.name == "get_node_doc")
                        result = m_nodeToolEngine->getNodeDoc(jsonDoc.object().value("save_name").toString());
                    else if(info.name == "delete_node")
                        result = m_nodeToolEngine->executeDeleteNode(jsonDoc.object(), error);
                    else if(info.name == "get_flow_schema")
                        result = QString::fromUtf8(QJsonDocument(m_nodeToolEngine->getFlowSchema(
                            jsonDoc.object().value("flow_file_path").toString())).toJson(QJsonDocument::Compact));
                    else if(info.name == "save_flow")
                        result = m_nodeToolEngine->executeSaveFlow(jsonDoc.object(), error);
                    else if(info.name == "new_flow")
                        result = m_nodeToolEngine->executeNewFlow(jsonDoc.object(), error);
                    else if(info.name == "list_scripts")
                        result = m_nodeToolEngine->executeListScripts(jsonDoc.object(), error);
                    else if(info.name == "get_script_detail")
                        result = m_nodeToolEngine->executeGetScriptDetail(jsonDoc.object(), error);
                    else if(info.name == "create_function")
                        result = m_nodeToolEngine->executeCreateFunction(jsonDoc.object(), error);
                    else if(info.name == "create_function_block")
                        result = m_nodeToolEngine->executeCreateFunctionBlock(jsonDoc.object(), error);
                    else if(info.name == "load_image")
                        result = m_nodeToolEngine->executeLoadImage(jsonDoc.object(), error);
                    else if(info.name == "test_flow")
                        result = m_nodeToolEngine->executeTestFlow(jsonDoc.object(), error);
                    else if(info.name == "flow_catalog")
                        result = QString::fromUtf8(QJsonDocument(FlowSourceTools::catalog(jsonDoc.object())).toJson(QJsonDocument::Compact));
                    else if(info.name == "flow_read")
                        result = QString::fromUtf8(QJsonDocument(FlowSourceTools::read(jsonDoc.object())).toJson(QJsonDocument::Compact));
                    else if(info.name == "flow_check")
                        result = QString::fromUtf8(QJsonDocument(FlowSourceTools::check(jsonDoc.object())).toJson(QJsonDocument::Compact));
                    else if(info.name == "flow_build")
                        result = QString::fromUtf8(QJsonDocument(FlowSourceTools::build(jsonDoc.object())).toJson(QJsonDocument::Compact));
                    else if(info.name == "flow_run")
                        result = m_nodeToolEngine->executeFlowRun(jsonDoc.object(), error);
                    else
                        result = "{}";
                } else
#endif
                if(info.name == QLatin1String("todowrite")) {
                    if(!m_todoModel){
                        error = QStringLiteral("Todo list model is not available");
                    } else {
                        auto argsObj = jsonDoc.object();
                        QJsonArray todosArr = argsObj["todos"].isArray() ? argsObj["todos"].toArray() : QJsonArray();
                        QList<TodoItem> items;
                        static const QStringList validStatus = {"pending","in_progress","completed","cancelled"};
                        static const QStringList validPrio = {"high","medium","low"};

                        // 子代理 ownerKey = 全局唯一 m_ownerKey，与主代理（空）和其他子代理隔离。
                        const QString ownerKey = m_ownerKey;

                        // Preserve status of existing items by title, so completed items don't
                        // revert to pending when the AI rebuilds the list without explicit statuses.
                        // Also prevent the AI from downgrading a completed/cancelled item to pending.
                        // 仅检查本子代理自己 ownerKey 的旧 todos，避免被其他代理的同名 todo 干扰。
                        QHash<QString, QString> oldStatusByTitle;
                        const auto oldItems = m_todoModel->items();
                        for (const auto& old : oldItems) {
                            if (old.ownerKey != ownerKey) continue;
                            if (!old.title.isEmpty() && validStatus.contains(old.status))
                                oldStatusByTitle[old.title] = old.status;
                        }

                        for(const auto& t : todosArr){
                            if (!t.isObject()) continue;
                            auto obj = t.toObject();
                            TodoItem item;
                            item.title = obj["content"].toString();
                            item.status = obj["status"].toString();
                            item.priority = obj["priority"].toString();
                            item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
                            if(item.title.isEmpty()) continue;
                            // If the AI provides an invalid/empty status, preserve the old status
                            if(!validStatus.contains(item.status)) {
                                if (oldStatusByTitle.contains(item.title))
                                    item.status = oldStatusByTitle[item.title];
                                else
                                    item.status = "pending";
                            }
                            // Prevent the AI from downgrading completed/cancelled back to pending.
                            if(item.status == "pending" && oldStatusByTitle.contains(item.title)) {
                                const QString oldStatus = oldStatusByTitle[item.title];
                                if(oldStatus == "completed" || oldStatus == "cancelled") {
                                    QString aiStatus = obj["status"].toString();
                                    if(!validStatus.contains(aiStatus) || aiStatus == "pending")
                                        item.status = oldStatus;
                                }
                            }
                            if(!validPrio.contains(item.priority)) item.priority = "medium";
                            item.position = items.size();
                            item.createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
                            item.updatedAt = item.createdAt;
                            items.append(item);
                        }
                        m_todoModel->replaceForOwner(ownerKey, items);
                        result = AIChatHelper::buildTodoWriteResultText(items);
                        error.clear();
                    }
                } else {
                    // ── 文件变更追踪：执行前捕获原始内容 ──
                    QByteArray origContent;
                    bool fileExisted = false;
                    QString trackedFilePath;
                    static const QSet<QString> fileWriteTools = {
                        QStringLiteral("write_file"), QStringLiteral("write"),
                        QStringLiteral("edit_file"), QStringLiteral("edit"),
                        QStringLiteral("edit_lines"), QStringLiteral("apply_patch")
                    };

                    if (m_fileChangeTracker && fileWriteTools.contains(info.name)) {
                        if (info.name == QStringLiteral("apply_patch")) {
                            QString patchText = jsonDoc.object().value(QStringLiteral("patchText")).toString();
                            if (patchText.isEmpty()) patchText = jsonDoc.object().value(QStringLiteral("patch_text")).toString();
                            static const QRegularExpression fileRe(
                                QStringLiteral("\\*\\*\\* (?:Update|Add|Delete) File:\\s*(\\S+)"));
                            auto it = fileRe.globalMatch(patchText);
                            if (it.hasNext())
                                trackedFilePath = it.next().captured(1).trimmed();
                        } else {
                            trackedFilePath = jsonDoc.object().value(QStringLiteral("filePath")).toString();
                            if (trackedFilePath.isEmpty())
                                trackedFilePath = jsonDoc.object().value(QStringLiteral("path")).toString();
                        }
                        if (!trackedFilePath.isEmpty()) {
                            QFileInfo fi(trackedFilePath);
                            fileExisted = fi.exists();
                            if (fileExisted) {
                                QFile f(trackedFilePath);
                                if (f.open(QIODevice::ReadOnly)) {
                                    origContent = f.readAll();
                                    f.close();
                                }
                            }
                        }
                    }

                    result = m_fileToolEngine->execute(info.name, withBgDir(info.name, jsonDoc.object()),
                                                       error, nullptr, &syncImages);

                    // ── 文件变更追踪：注册变更到 FileChangeTracker ──
                    if (m_fileChangeTracker && !trackedFilePath.isEmpty() && error.isEmpty()) {
                        QFile modF(trackedFilePath);
                        QByteArray modContent;
                        if (modF.open(QIODevice::ReadOnly)) {
                            modContent = modF.readAll();
                            modF.close();

                            // 与工具结果同源：整文件 diff 的真实增删行（FileToolEngine::
                            // diffLineCounts）；原先按参数数行数，两个数字会对不上。
                            int added = 0, deleted = 0;
                            FileToolEngine::diffLineCounts(QString::fromUtf8(origContent),
                                                           QString::fromUtf8(modContent),
                                                           QFileInfo(trackedFilePath).fileName(),
                                                           &added, &deleted);

                            QByteArray modHash = QCryptographicHash::hash(modContent, QCryptographicHash::Md5);

                            // 保存增量快照到 rewind_snapshots 目录
                            QString snapId;
                            if (!origContent.isEmpty() && m_fileSnapshots && !m_fileSnapshots->snapDir().isEmpty()) {
                                static std::atomic<int64_t> s_snapCounter{0};
                                snapId = QStringLiteral("fs_sub_%1_%2")
                                    .arg(QDateTime::currentMSecsSinceEpoch())
                                    .arg(++s_snapCounter);
                                m_fileSnapshots->saveIncrementalSnapshot(snapId, trackedFilePath, origContent);
                            }

                            m_fileChangeTracker->trackFileChange(
                                trackedFilePath, origContent, added, deleted,
                                modHash, m_historyIndex, snapId, !fileExisted);
                        }
                    }
                }
            }
            if(error.isEmpty() && result.isEmpty()) result = "(no output)";

            // 动作后自动附最新状态截图 —— 与主代理 ToolExecutionDispatcher::attachPostActionState
            // 走同一实现。system_computer_use.txt 要求模型"在工具结果附带的截图上验证，不要再截图"，
            // 此前只有主代理会附图，子代理照着提示做却永远拿不到图（只能自己再调 screenshot）。
            // 与主代理一致：只对视觉模型 + 输入类工具/wait 补截，文本模型跳过（看不到图，白耗 token）。
            if (error.isEmpty() && modelCanReceiveImages()
                && (isComputerUseInputTool(info.name) || info.name == QLatin1String("wait"))) {
                result = ComputerUseIndicator::captureAndMergePostActionState(
                    m_fileToolEngine, info.name, result, -1, &syncImages);
            }

            ToolCallResult tr;
            tr.toolName = info.name;
            tr.toolCallId = info.id;
            tr.result = result;
            tr.error = error;
            tr.images = syncImages;
            tr.originalIndex = resultIndex;
            m_asyncResults[resultIndex] = tr;
            m_asyncResultArgs[resultIndex] = jsonDoc.object();
            savedAssistantCalls.append(obj);
            resultIndex++;
        }
    }

    m_pendingToolCalls = QJsonArray();
    m_asyncSavedAssistantToolCalls = savedAssistantCalls;

    if (m_asyncPendingCount == 0) {
        finalizeAsyncToolExecution();
    }
}

QJsonObject SubagentSession::buildToolResultMessage(const QString& toolName, const QString& toolCallId,                                                      const QString& result, const QString& error,
                                                      const QJsonObject& args,
                                                      const QJsonArray& images) const
{
    QString content = error.isEmpty() ? result : error;
    auto trInfo = m_provider->buildToolResult(toolCallId, content);
    QJsonObject msg = trInfo.message;
    // 图片（screenshot/read_media）：与主代理同一套 _mcp_images 通道 —— provider 的
    // normalizeMessages 会把它转成对应的图片块。此前子代理路径直接从 execute() 丢掉了
    // imagesOut，导致子代理"能调 screenshot 却看不到图"。
    if (!images.isEmpty())
        msg[QStringLiteral("_mcp_images")] = images;

    // 与主路径一致截断超长工具结果：子代理 read/grep 大输出若全文进 displayHistory，
    // 会经宿主的 _subagentDisplayHistories → 主历史 subagentHistory → 前端子代理显示 多份拷贝，
    // 且永不释放（压缩不删历史）。displaySummary 已覆盖 UI 展示。
    QString toolContentRaw = msg[QStringLiteral("content")].toString();
    // 与主路径同规则：设置面板「工具输出回显上限」（tokenOpt.toolResultMaxChars，默认 4000）
    // 之上，再按工具种类取下限（bash 30K 尾部回显 / grep 20K），见
    // AIChatHelper::toolResultBudget —— 子代理跑的构建与搜索比主代理更重，用同一个 4000
    // 会把 error 段直接切掉。子代理历史在宿主要多存一份，所以尾部回显同时兼顾"看得见结论"。
    const QVariant cfgMax = property("mv_toolResultMaxChars");
    const AIChatHelper::ToolResultBudget budget = AIChatHelper::toolResultBudget(
        toolName,
        cfgMax.isValid() ? cfgMax.toInt() : AIChatHelper::kToolResultMaxCharsDefault);
    if (toolContentRaw.length() > budget.maxChars)
        msg[QStringLiteral("content")] = AIChatHelper::truncateToolOutput(
            toolContentRaw, budget.maxChars, budget.tail);

    static const QSet<QString> writeTools = {
        QStringLiteral("write_file"), QStringLiteral("write"),
        QStringLiteral("edit_file"), QStringLiteral("edit"),
        QStringLiteral("edit_lines"), QStringLiteral("apply_patch")
    };
    static const QSet<QString> readTools = {
        QStringLiteral("read_file"), QStringLiteral("read"),
        QStringLiteral("grep"), QStringLiteral("glob"),
        QStringLiteral("search")
    };

    QString toolContent = msg[QStringLiteral("content")].toString();
    QString filePath;
    // apply_patch 的文件路径埋在 patchText 中，不是独立参数
    if (toolName == QLatin1String("apply_patch") || toolName == QLatin1String("patch")) {
        QString patchText = args.value(QStringLiteral("patchText")).toString();
        if (patchText.isEmpty()) patchText = args.value(QStringLiteral("patch_text")).toString();
        static const QRegularExpression fileRe(
            QStringLiteral("\\*\\*\\* (?:Update|Add|Delete) File:\\s*(\\S+)"));
        auto it = fileRe.globalMatch(patchText);
        if (it.hasNext())
            filePath = it.next().captured(1).trimmed();
    } else {
        filePath = args.value(QStringLiteral("filePath")).toString();
        if(filePath.isEmpty()) filePath = args.value(QStringLiteral("path")).toString();
    }
    QString fileName = filePath.isEmpty() ? QString() : QFileInfo(filePath).fileName();

    if (writeTools.contains(toolName) && !toolContent.isEmpty()) {
        // 工具结果里的 +n/-m 就是 FileToolEngine 按整文件真实 diff 算出来的（与展开的
        // DIFF 同源）。与主代理的消息摘要共用同一份解析，避免两边各写一份后数字漂移。
        int added = 0, removed = 0;
        AIChatHelper::DiffStats parsed;
        if (AIChatHelper::parseDiffStatsFromToolResult(toolContent, &parsed)) {
            added = parsed.added;
            removed = parsed.removed;
        } else {
            // 结果里没有统计（写入失败、老格式）：按参数估算
            QString writeContent = args.value(QStringLiteral("content")).toString();
            if (writeContent.isEmpty()) writeContent = args.value(QStringLiteral("newString")).toString();
            if (!writeContent.isEmpty()) {
                added = writeContent.count('\n') + 1;
            }
        }
        QJsonObject summaryObj;
        summaryObj[QStringLiteral("toolType")] = QStringLiteral("write");
        summaryObj[QStringLiteral("fileName")] = fileName;
        summaryObj[QStringLiteral("filePath")] = filePath;
        summaryObj[QStringLiteral("added")] = added;
        summaryObj[QStringLiteral("removed")] = removed;
        msg[QStringLiteral("displaySummary")] = summaryObj;
        msg[QStringLiteral("toolType")] = QStringLiteral("write");
    } else if (toolName == QStringLiteral("glob")) {
        QJsonObject summaryObj;
        summaryObj[QStringLiteral("toolType")] = QStringLiteral("glob");
        summaryObj[QStringLiteral("fileName")] = fileName;
        summaryObj[QStringLiteral("filePath")] = filePath;
        summaryObj[QStringLiteral("matchCount")] = toolContent.isEmpty() ? 0 : toolContent.count('\n') + 1;
        msg[QStringLiteral("displaySummary")] = summaryObj;
        msg[QStringLiteral("toolType")] = QStringLiteral("glob");
    } else if (readTools.contains(toolName)) {
        int startLine = 0, endLine = 0;
        AIChatHelper::readContentLineRange(toolContent, &startLine, &endLine);
        QJsonObject summaryObj;
        if (toolName == QStringLiteral("grep") || toolName == QStringLiteral("search")) {
            summaryObj[QStringLiteral("toolType")] = toolName;
            summaryObj[QStringLiteral("matchCount")] = toolContent.isEmpty() ? 0 : toolContent.count('\n') + 1;
        } else {
            summaryObj[QStringLiteral("toolType")] = QStringLiteral("read");
        }
        summaryObj[QStringLiteral("fileName")] = fileName;
        summaryObj[QStringLiteral("filePath")] = filePath;
        summaryObj[QStringLiteral("startLine")] = startLine;
        summaryObj[QStringLiteral("endLine")] = endLine;
        msg[QStringLiteral("displaySummary")] = summaryObj;
        msg[QStringLiteral("toolType")] = summaryObj[QStringLiteral("toolType")];
    } else if (toolName == QStringLiteral("webfetch") || toolName == QStringLiteral("websearch")) {
        QJsonObject summaryObj;
        summaryObj[QStringLiteral("toolType")] = toolName;
        summaryObj[QStringLiteral("fileName")] = fileName;
        summaryObj[QStringLiteral("filePath")] = filePath;
        msg[QStringLiteral("displaySummary")] = summaryObj;
        msg[QStringLiteral("toolType")] = toolName;
    }

    return msg;
}

void SubagentSession::finalizeAsyncToolExecution()
{
    // question 等待期间不 finalize(避免异步工具提前触发,question 结果未就绪)
    if (m_questionLoop)
        return;
    // ZCode recordCompletedToolBatch：一个工具批次收口 → toolTurnsSinceCompact++。
    // 只在已开始跟踪（至少成功压过一次）后累计；满 kToolTurnThreshold 轮后
    // evaluateRapidRefill 自然把连压计数归零（解封）。
    if (property("mv_rapidRefills").isValid())
        setProperty("mv_toolTurnsSinceCompact",
                    property("mv_toolTurnsSinceCompact").toInt() + 1);
    QJsonArray toolResults;
    QJsonArray assistantToolCalls = m_asyncSavedAssistantToolCalls;

    for (auto it = m_asyncResults.begin(); it != m_asyncResults.end(); ++it) {
        const auto& tr = it.value();
        QJsonObject args = m_asyncResultArgs.value(it.key());
        auto msg = buildToolResultMessage(tr.toolName, tr.toolCallId, tr.result, tr.error, args, tr.images);
        toolResults.append(msg);
        Q_EMIT toolCallFinished(tr.toolName, tr.error.isEmpty() ? tr.result : tr.error);
    }

    QJsonObject displayAsst;
    displayAsst["role"] = "assistant";
    displayAsst["content"] = m_accumulatedContent;
    if(!m_accumulatedThinking.isEmpty())
        displayAsst["reasoning_content"] = m_accumulatedThinking;
    if(!assistantToolCalls.isEmpty())
        displayAsst["tool_calls"] = assistantToolCalls;
    // 单步 timing（同主代理 roundTiming）：落库前内联进消息，前端思考行/工具摘要行
    // 据此显示「⏱ x.xs」。append 后补写会破坏前端增量拉取，必须一次成型
    const QJsonObject stepTiming = collectStepTiming();
    if (!stepTiming.isEmpty()) displayAsst["timing"] = stepTiming;
    m_displayHistory.append(displayAsst);
    Q_EMIT assistantMessage(m_accumulatedContent, m_accumulatedThinking, assistantToolCalls);
    emitDisplayUpdate();

    auto asstInfo = m_provider->buildAssistantMessage(m_accumulatedContent, m_accumulatedThinking, assistantToolCalls);
    m_chatHistory.append(asstInfo.message);
    if(m_provider->toolResultsInUserMessage()){
        QJsonArray contentArr;
        for(const auto& tr : std::as_const(toolResults))
            contentArr.append(tr);
        m_chatHistory.append(QJsonObject{{"role","user"},{"content",contentArr}});
    } else {
        for(const auto& tr : std::as_const(toolResults))
            m_chatHistory.append(tr);
    }
    for(const auto& tr : std::as_const(toolResults)){
        // 展示历史去掉图片：只给模型看，避免 base64 图随 subagentHistory 复制到前端/主历史
        QJsonObject disp = tr.toObject();
        disp.remove(QStringLiteral("_mcp_images"));
        m_displayHistory.append(disp);
    }
    emitDisplayUpdate();
    m_asyncResults.clear();
    m_asyncResultArgs.clear();
    m_asyncSavedAssistantToolCalls = QJsonArray();
    m_anthropicBlocks.clear();
    m_accumulatedContent.clear();
    m_accumulatedThinking.clear();
    m_streamProcessor->reset();
    // send_message queued while running: deliver right here instead of waiting for
    // end-of-turn. Tool results are already in history (role=tool, never role=user --
    // every provider returns toolResultsInUserMessage()==false), so appending one user
    // message cannot trip the consecutive-user validation; the very next model request
    // sees it and responds (same timing as the host's BackgroundTaskWatcher flush).
    // Multiple queued messages merge into one to keep the same guarantee.
    QStringList queuedNow;
    while (true) {
        const QString queued = takePendingPrompt();
        if (queued.isEmpty()) break;
        queuedNow.append(queued);
    }
    if (!queuedNow.isEmpty()) {
        const QString merged = queuedNow.join(QStringLiteral("\n\n"));
        m_chatHistory.append(QJsonObject{{"role","user"},{"content",merged}});
        m_displayHistory.append(QJsonObject{{"role","user"},{"content",merged}});
        emitDisplayUpdate();
        qInfo() << "[Subagent" << m_agentName << "] delivered" << queuedNow.size()
                << "queued message(s) at tool-round boundary";
    }
    sendRequest();
}

void SubagentSession::abort(const QString& reason)
{
    // 作废在途的请求构建（worker 仍会算完，但回调拿到代号不匹配直接丢弃）。
    setProperty("_mvBuildGen", property("_mvBuildGen").toInt() + 1);
    // 释放异步批量权限等待
    if (m_asyncPermPending) {
        for (const auto& rid : m_asyncPermRequestIds)
            m_asyncPermResults[rid] = false;
        m_asyncPermTotal = 0;
        m_asyncPermPending = false;
    }
    // 释放旧单次权限等待
    if (m_permissionLoop && m_permissionLoop->isRunning()) {
        m_permissionResult = false;
        m_permissionLoop->quit();
    }
    // 释放 question 等待
    if (m_questionLoop && m_questionLoop->isRunning()) {
        m_questionAnswer.clear();
        m_questionLoop->quit();
    }
    m_asyncCancelFlag->storeRelaxed(1);
    // 排队中的 send_message 随中止一起丢弃：会话已经不会再开新一轮了。
    setProperty("mv_pendingMessages", QVariant());
    // 已终态的会话不再被二次中止：ConcurrentSubagentGroup::cancelAll 会遍历 _agents 里
    // 保留（供 send_message 续聊）的**已完成**会话，把 [Aborted by user] 追加进显示历史并
    // 重发 finished —— 聊天末尾于是多出一张"被用户中止"的假卡（时长还被拉长到中止时刻），
    // 而它其实早就正常跑完了。上面的清理照旧执行（尤其是收掉可能还在后台跑的压缩摘要流），
    // 只是不再改写终态、不再重发 finished。
    if (m_status != QStringLiteral("running"))
        return;
    m_status = "failed";
    m_result = reason;
    m_displayHistory.append(QJsonObject{{"role","assistant"},{"content", reason}});
    emitDisplayUpdate();
    m_timeoutTimer->stop();
    if (m_firstTokenTimer) m_firstTokenTimer->stop();
    if (m_finalRoundTimer) m_finalRoundTimer->stop();
    m_streamClient->abort();
    // 压缩摘要流也一起掐掉：它跑在独立的 SSEStreamClient 上（不是 m_streamClient），
    // 不中止的话会话已经 finished 了摘要还在后台烧 token。
    const auto summaryClients = findChildren<SSEStreamClient*>();
    for (auto* c : summaryClients) {
        if (c && c != m_streamClient && c->isActive())
            c->abort();
    }
    Q_EMIT finished(m_result, m_status);
}

QJsonArray SubagentSession::fullHistory() const
{
    return m_displayHistory;
}

bool SubagentSession::isDoomLoopDetected() const
{
    if (m_recentToolCallSigs.size() < kDoomLoopThreshold)
        return false;
    const auto& first = m_recentToolCallSigs.first();
    for (int i = 1; i < m_recentToolCallSigs.size(); ++i) {
        if (m_recentToolCallSigs[i].name != first.name ||
            m_recentToolCallSigs[i].args != first.args)
            return false;
    }
    return true;
}

// ── 沙盒权限检查 ──────────────────────────────────────────────

bool SubagentSession::isPathOutsideProject(const QString& filePath) const
{
    if (m_projectDir.isEmpty()) return false;
    if (!m_remoteFs.isNull()) {
        // 远端只能是纯字符串比对：canonicalFilePath() 会在**本机**磁盘上找一个
        // /home/dev/app 路径，Windows 上更会把盘符拼进去（C:/home/dev/app），
        // 于是永远匹配不上工程目录 —— 每条远程工具调用都被判成外部目录。
        // startsWithDir 带分隔符边界：工程 /home/dev/app 不该匹配 /home/dev/apptest/x。
        const QString absPath = ProjectPath::absolute(m_projectDir, filePath, true);
        return !ProjectPath::startsWithDir(m_projectDir, absPath, true);
    }
    QDir proj(m_projectDir);
    QString canonical = QFileInfo(filePath).canonicalFilePath();
    if (canonical.isEmpty()) canonical = QFileInfo(filePath).absoluteFilePath();
    // 如果规范化后的路径以项目目录开头，则在项目内
    return !canonical.startsWith(proj.canonicalPath(), Qt::CaseInsensitive);
}

bool SubagentSession::checkToolPermission(const QString& toolName,
                                           const QJsonObject& args,
                                           QString& errorOut)
{
    // 0) 设置页「操作电脑」开关关闭 → 整组桌面控制工具一律拒绝（与主代理
    //    ToolExecutionDispatcher 同判据）。必须排在 DangerFullAccess / autoAllowAll
    //    放行之前，否则"全权放行"会把开关架空。先判工具名再读配置，普通工具调用不付代价。
    if (AIChatHelper::ToolCategory::ComputerUse.contains(toolName)
        && !AIChatHelper::computerUseEnabled()) {
        errorOut = QStringLiteral("TOOL CALL REJECTED: computer control is disabled in settings, "
                                  "so '%1' cannot run.").arg(toolName);
        return false;
    }

    // 1) DangerFullAccess → 放行所有操作
    if (m_sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess)
        return true;
    // 动态查询主代理的 autoAllowAll 状态，避免静态拷贝不更新的问题（修复 BUG-19）
    const bool autoAllowAll = m_autoAllowAllQuery ? m_autoAllowAllQuery() : m_autoAllowAll;
    if (autoAllowAll)
        return true;

    // 2) ReadOnly 模式 → 拒绝写入/编辑/删除/bash
    if (m_sandboxConfig.m_fsMode == SandboxMode::ReadOnly) {
        static const QSet<QString> writeTools = {
            QStringLiteral("write"), QStringLiteral("write_file"),
            QStringLiteral("edit"), QStringLiteral("edit_file"),
            QStringLiteral("edit_lines"), QStringLiteral("apply_patch"),
            QStringLiteral("patch"), QStringLiteral("bash"),
            QStringLiteral("shell"), QStringLiteral("execute_command"),
            QStringLiteral("delete"), QStringLiteral("delete_file"),
            QStringLiteral("rename"), QStringLiteral("create_directory"),
            QStringLiteral("mkdir"), QStringLiteral("move")
        };
        if (writeTools.contains(toolName)) {
            errorOut = QStringLiteral("TOOL CALL REJECTED: Read-only mode — '%1' is not allowed.").arg(toolName);
            return false;
        }
    }

    // 3) 提取文件路径并检查是否在项目外
    QString filePath;
    if (args.contains(QStringLiteral("filePath")))
        filePath = args[QStringLiteral("filePath")].toString();
    else if (args.contains(QStringLiteral("path")))
        filePath = args[QStringLiteral("path")].toString();

    // 4) bash/shell/execute_command: 复用主代理的 BashPermissionEvaluator
    if (toolName == QStringLiteral("bash") || toolName == QStringLiteral("shell")
        || toolName == QStringLiteral("execute_command")) {
        QString cmd = args.value(QStringLiteral("command")).toString();
        if (!cmd.isEmpty()) {
            QString cwd = args.value(QStringLiteral("workdir")).toString();
            BashPermissionEvalResult perm = m_bashPermEval.evaluate(cmd, cwd);
            if (perm.denied) {
                errorOut = perm.error;
                return false;
            }
            if (perm.needAsk) {
                if (!requestInteractivePermission(perm.permissionName, toolName, perm.displayPattern)) {
                    errorOut = QStringLiteral("TOOL CALL REJECTED: User denied shell execution.");
                    return false;
                }
            }
        }
    }

    // 5) 如果涉及外部目录，检查 PermissionEngine
    if (!filePath.isEmpty() && isPathOutsideProject(filePath)) {
        const bool remoteMode = !m_remoteFs.isNull();
        // 程序数据目录/临时目录（全局记忆等程序自身数据）视为可信，免外部目录确认
        if (AIChatHelper::isInAppDataOrTempDir(filePath, remoteMode))
            return true;
        // 自动允许非系统路径
        // 判据与主代理 ToolExecutionDispatcher 一致：原来这里只看开关、根本没查是否
        // 系统目录，"非系统"名不副实；远程工程下更等于放行对端 /etc、/root。
        if (m_sandboxConfig.m_autoAllowNonSystemPaths
            && !AIChatHelper::isSystemDirectory(filePath, remoteMode))
            return true;

        // 通过 PermissionEngine 评估 — 外部目录统一使用 external_directory 权限
        QString permKey = QStringLiteral("external_directory");

        auto action = m_permissionEngine.evaluate(permKey, filePath);
        if (action == PermissionAction::Deny) {
            errorOut = QStringLiteral("TOOL CALL REJECTED: Access to path outside project directory requires approval. "
                                      "Path: %1").arg(filePath);
            return false;
        }
        if (action == PermissionAction::Ask)
            return requestInteractivePermission(permKey, toolName, filePath);
        return true;
    }

    // 6) webfetch/websearch 检查网络权限
    if ((toolName == QStringLiteral("webfetch") || toolName == QStringLiteral("websearch")
         || toolName == QStringLiteral("fetch") || toolName == QStringLiteral("search"))
        && m_sandboxConfig.m_networkRestricted) {
        errorOut = QStringLiteral("TOOL CALL REJECTED: Network access is restricted.");
        return false;
    }

    // 7) 路径黑名单检查
    if (!filePath.isEmpty() && !m_sandboxConfig.m_denyReadPaths.isEmpty()) {
        for (const auto& denied : m_sandboxConfig.m_denyReadPaths) {
            if (filePath.startsWith(denied, Qt::CaseInsensitive)) {
                errorOut = QStringLiteral("TOOL CALL REJECTED: Access to denied path '%1'.").arg(filePath);
                return false;
            }
        }
    }

    // 8) PermissionEngine 对工具本身的评估（不涉及外部路径）
    // 计算机使用工具（mouse/keyboard/window_activate）统一走 computer_use 权限组，
    // pattern = 工具名（与主代理 ToolExecutionDispatcher 同一套判定，避免漏改）
    // ── bash 家族直接放行到此处为止 ──
    // 第 4 步的 BashPermissionEvaluator 内部已经用**同一份** PermissionEngine
    // （evaluateAll）评估过 bash / external_directory 并决定了 deny/ask；此处若再按
    // 权限名 "bash" 评估一次，默认规则 bash/* = Ask 会把已被放行的命令重新变成确认，
    // 结果就是子代理每执行一条 shell 都弹一次权限窗（主代理只走第 3 步，不受影响）。
    static const QSet<QString> bashFamily = {
        QStringLiteral("bash"), QStringLiteral("shell"), QStringLiteral("execute_command")
    };
    if (bashFamily.contains(toolName))
        return true;
    const bool inputTool = isComputerUseInputTool(toolName);
    const QString permKey = inputTool ? QStringLiteral("computer_use") : toolName;
    const QString permPattern = inputTool ? toolName : filePath;
    auto action = m_permissionEngine.evaluate(permKey, permPattern);
    if (action == PermissionAction::Deny) {
        errorOut = QStringLiteral("TOOL CALL REJECTED: '%1' is not permitted by current policy.").arg(toolName);
        return false;
    }
    if (action == PermissionAction::Ask) {
        if (!requestInteractivePermission(permKey, toolName, permPattern)) {
            errorOut = QStringLiteral("TOOL CALL REJECTED: User denied '%1'.").arg(toolName);
            return false;
        }
    }

    return true;
}

// ── 非阻塞权限检查（批量模式用） ──────────────────────────────

SubagentSession::PermCheckResult SubagentSession::checkToolPermissionNoBlock(
    const QString& toolName, const QJsonObject& args)
{
    PermCheckResult r;

    // 0) 设置页「操作电脑」开关关闭 → 桌面控制工具组直接拒绝（与阻塞版同判据，
    //    同样排在放行分支之前）
    if (AIChatHelper::ToolCategory::ComputerUse.contains(toolName)
        && !AIChatHelper::computerUseEnabled()) {
        r.result = PermCheck::Deny;
        r.error = QStringLiteral("TOOL CALL REJECTED: computer control is disabled in settings, "
                                 "so '%1' cannot run.").arg(toolName);
        return r;
    }

    // 1) DangerFullAccess → 放行
    if (m_sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess)
        return r;
    if (m_autoAllowAllQuery ? m_autoAllowAllQuery() : m_autoAllowAll)  // 修复 BUG-19：动态查询主代理
        return r;

    // 2) ReadOnly 模式
    if (m_sandboxConfig.m_fsMode == SandboxMode::ReadOnly) {
        static const QSet<QString> writeTools = {
            QStringLiteral("write"), QStringLiteral("write_file"),
            QStringLiteral("edit"), QStringLiteral("edit_file"),
            QStringLiteral("edit_lines"), QStringLiteral("apply_patch"),
            QStringLiteral("patch"), QStringLiteral("bash"),
            QStringLiteral("shell"), QStringLiteral("execute_command"),
            QStringLiteral("delete"), QStringLiteral("delete_file"),
            QStringLiteral("rename"), QStringLiteral("create_directory"),
            QStringLiteral("mkdir"), QStringLiteral("move")
        };
        if (writeTools.contains(toolName)) {
            r.result = PermCheck::Deny;
            r.error = QStringLiteral("TOOL CALL REJECTED: Read-only mode — '%1' is not allowed.").arg(toolName);
            return r;
        }
    }

    // 3) bash/shell/execute_command: 复用主代理的 BashPermissionEvaluator
    if (toolName == QStringLiteral("bash") || toolName == QStringLiteral("shell")
        || toolName == QStringLiteral("execute_command")) {
        QString cmd = args.value(QStringLiteral("command")).toString();
        if (!cmd.isEmpty()) {
            QString cwd = args.value(QStringLiteral("workdir")).toString();
            BashPermissionEvalResult perm = m_bashPermEval.evaluate(cmd, cwd);
            if (perm.denied) {
                r.result = PermCheck::Deny;
                r.error = perm.error;
                return r;
            }
            if (perm.needAsk) {
                r.result = PermCheck::Ask;
                r.permissionKey = perm.permissionName;
                r.displayPath = perm.displayPattern;
                r.alwaysPattern = perm.alwaysPattern;
                return r;
            }
        }
    }

    // 4) 提取文件路径
    QString filePath;
    if (args.contains(QStringLiteral("filePath")))
        filePath = args[QStringLiteral("filePath")].toString();
    else if (args.contains(QStringLiteral("path")))
        filePath = args[QStringLiteral("path")].toString();

    // 5) 外部目录检查
    if (!filePath.isEmpty() && isPathOutsideProject(filePath)) {
        const bool remoteMode = !m_remoteFs.isNull();
        // 程序数据目录/临时目录（全局记忆等程序自身数据）视为可信，免外部目录确认
        if (AIChatHelper::isInAppDataOrTempDir(filePath, remoteMode))
            return r;
        // 自动允许非系统路径（判据同 checkToolPermission：必须真的不是系统目录）
        if (m_sandboxConfig.m_autoAllowNonSystemPaths
            && !AIChatHelper::isSystemDirectory(filePath, remoteMode))
            return r;
        auto action = m_permissionEngine.evaluate(QStringLiteral("external_directory"), filePath);
        if (action == PermissionAction::Deny) {
            r.result = PermCheck::Deny;
            r.error = QStringLiteral("TOOL CALL REJECTED: Access to path outside project directory requires approval. Path: %1").arg(filePath);
            return r;
        }
        if (action == PermissionAction::Ask) {
            r.result = PermCheck::Ask;
            r.permissionKey = QStringLiteral("external_directory");
            r.displayPath = filePath;
            r.alwaysPattern = filePath + QStringLiteral("\n") + filePath + QStringLiteral("/*");
            return r;
        }
        return r;
    }

    // 6) 网络权限
    if ((toolName == QStringLiteral("webfetch") || toolName == QStringLiteral("websearch")
         || toolName == QStringLiteral("fetch") || toolName == QStringLiteral("search"))
        && m_sandboxConfig.m_networkRestricted) {
        r.result = PermCheck::Deny;
        r.error = QStringLiteral("TOOL CALL REJECTED: Network access is restricted.");
        return r;
    }

    // 7) 路径黑名单
    if (!filePath.isEmpty() && !m_sandboxConfig.m_denyReadPaths.isEmpty()) {
        for (const auto& denied : m_sandboxConfig.m_denyReadPaths) {
            if (filePath.startsWith(denied, Qt::CaseInsensitive)) {
                r.result = PermCheck::Deny;
                r.error = QStringLiteral("TOOL CALL REJECTED: Access to denied path '%1'.").arg(filePath);
                return r;
            }
        }
    }

    // 8) PermissionEngine 一般评估（计算机使用工具同上走 computer_use 组）
    const bool inputTool = isComputerUseInputTool(toolName);
    const QString permKey = inputTool ? QStringLiteral("computer_use") : toolName;
    auto action = m_permissionEngine.evaluate(permKey, inputTool ? toolName : filePath);
    if (action == PermissionAction::Deny) {
        r.result = PermCheck::Deny;
        r.error = QStringLiteral("TOOL CALL REJECTED: '%1' is not permitted by current policy.").arg(toolName);
        return r;
    }
    if (action == PermissionAction::Ask) {
        r.result = PermCheck::Ask;
        r.permissionKey = permKey;
        r.displayPath = inputTool ? toolName : filePath;
        // 计算机使用：一次"始终允许"覆盖整组（与主代理 dispatcher 的 alwaysPattern="*" 一致）
        r.alwaysPattern = inputTool ? QStringLiteral("*")
                                    : (filePath.isEmpty() ? QStringLiteral("*") : filePath);
        return r;
    }

    return r;
}

// ── 交互式权限等待 ────────────────────────────────────────────

bool SubagentSession::requestInteractivePermission(const QString& permKey,
                                                    const QString& toolName,
                                                    const QString& filePath)
{
    // 如果已经在等待权限（递归调用），直接拒绝防止死锁
    if (m_permissionLoop)
        return false;

    QString reqId = QUuid::createUuid().toString(QUuid::Id128);
    // 显示用的操作名：分组权限（外部目录 / 计算机使用）显示组名，其余显示工具名
    QString op = (permKey == QStringLiteral("external_directory")
                  || permKey == QStringLiteral("computer_use"))
        ? permKey : toolName;

    Q_EMIT permissionRequired(reqId, toolName, filePath, op,
                              reinterpret_cast<quintptr>(this));

    QEventLoop loop;
    m_permissionLoop = &loop;
    m_permissionRequestId = reqId;
    m_permissionResult = false;
    m_permissionAlwaysAllow = false;
    // 60秒超时自动拒绝，防止 UI 层未显示弹窗时子代理永久卡死
    QTimer permTimeout;
    permTimeout.setSingleShot(true);
    permTimeout.setInterval(60000);
    connect(&permTimeout, &QTimer::timeout, &loop, &QEventLoop::quit);
    permTimeout.start();
    loop.exec();
    permTimeout.stop();
    m_permissionLoop = nullptr;

    if (m_permissionAlwaysAllow) {
        // 计算机使用组：一次"始终允许"覆盖整组（与主代理 dispatcher 的 alwaysPattern="*" 一致）；
        // 文件类权限：按路径前缀放行。此前无条件用 filePath+"/*"，对无路径权限
        // （鼠标/键盘）永远匹配不上，等于"始终允许"点了没用。
        const QString alwaysPattern = (permKey == QStringLiteral("computer_use"))
            ? QStringLiteral("*")
            : filePath + QStringLiteral("/*");
        m_permissionEngine.addApprovedRule({permKey, alwaysPattern, PermissionAction::Allow});
    }

    return m_permissionResult;
}

// ── 交互式 question 等待(question 工具,转发给主代理弹窗) ──

QString SubagentSession::requestInteractiveQuestion(const QString& toolCallId,
                                                     const QJsonObject& args)
{
    QString questionText;
    {
        const QJsonValue qv = args.value(QStringLiteral("question"));
        if (qv.isString()) questionText = qv.toString();
        else if (qv.isObject())
            questionText = qv.toObject().value(QStringLiteral("question")).toString(
                QStringLiteral("(invalid question payload)"));
    }
    QJsonArray choices;
    {
        const QJsonValue qv = args.value(QStringLiteral("choices"));
        QJsonArray arr = qv.isArray() ? qv.toArray() : QJsonArray();
        for (const QJsonValue& v : arr) {
            if (v.isString()) choices.append(v.toString());
            else if (v.isObject()) {
                const QJsonObject o = v.toObject();
                QString s = o.value(QStringLiteral("label")).toString();
                if (s.isEmpty()) s = o.value(QStringLiteral("description")).toString();
                if (s.isEmpty()) s = o.value(QStringLiteral("value")).toString();
                if (!s.isEmpty()) choices.append(s);
            }
        }
    }
    bool allowEmpty = args.value(QStringLiteral("allow_empty")).toBool(false);
    QString description = args.value(QStringLiteral("description")).toString();

    QString reqId = toolCallId;
    Q_EMIT questionRequired(reqId, questionText, choices, allowEmpty, description,
                            reinterpret_cast<quintptr>(this));

    QEventLoop loop;
    m_questionLoop = &loop;
    m_questionRequestId = reqId;
    m_questionAnswer.clear();
    // general 子代理不设超时(无限等待);其他子代理 5 分钟超时
    QTimer qTimeout;
    if (m_agentName != QLatin1String("general")) {
        qTimeout.setSingleShot(true);
        qTimeout.setInterval(300000);
        connect(&qTimeout, &QTimer::timeout, &loop, &QEventLoop::quit);
        qTimeout.start();
    }
    loop.exec();
    qTimeout.stop();
    m_questionLoop = nullptr;
    return m_questionAnswer;
}

// ── 主代理回复子代理的 question 请求 ──

void SubagentSession::answerSubagentQuestion(const QString& requestId, const QString& answer)
{
    if (requestId.isEmpty()) {
        if (m_questionLoop && m_questionLoop->isRunning()) {
            m_questionAnswer.clear();
            m_questionLoop->quit();
        }
        return;
    }
    if (m_questionLoop && m_questionRequestId == requestId) {
        m_questionAnswer = answer;
        m_questionLoop->quit();
    }
}

// ── 主代理回复子代理的权限请求 ────────────────────────────────

void SubagentSession::answerPermission(const QString& requestId, bool allow, bool alwaysAllow)
{
    // 空 requestId 表示取消所有正在等待的权限请求
    if (requestId.isEmpty()) {
        if (m_asyncPermPending) {
            for (const auto& rid : m_asyncPermRequestIds)
                m_asyncPermResults[rid] = false;
            m_asyncPermTotal = 0;
            continueExecuteSubagentTools();
        }
        // 取消单次等待（旧模式）
        if (m_permissionLoop && m_permissionLoop->isRunning()) {
            m_permissionResult = false;
            m_permissionLoop->quit();
        }
        return;
    }

    // 用户允许权限 = 本轮循环豁免：重置 doom loop 10 次窗口，避免"允许后仍被硬杀"
    if (allow)
        m_recentToolCallSigs.clear();

    // 检查是否是异步批量权限的回复
    if (m_asyncPermResults.contains(requestId)) {
        m_asyncPermResults[requestId] = allow;
        // 始终允许：将许可规则写入 PermissionEngine
        if (allow && alwaysAllow) {
            QString pKey = m_asyncPermKeyMap.value(requestId);
            QString alwaysPattern = m_asyncPermAlwaysMap.value(requestId);
            if (!pKey.isEmpty() && !alwaysPattern.isEmpty()) {
                const auto lines = alwaysPattern.split(QLatin1Char('\n'));
                for (const auto& line : lines) {
                    QString trimmed = line.trimmed();
                    if (!trimmed.isEmpty())
                        m_permissionEngine.addApprovedRule({pKey, trimmed, PermissionAction::Allow});
                }
            } else if (!pKey.isEmpty()) {
                // fallback: use display path if no evaluator-provided always pattern
                QString fp = m_asyncPermPathMap.value(requestId);
                if (!fp.isEmpty()) {
                    m_permissionEngine.addApprovedRule({pKey, fp, PermissionAction::Allow});
                    m_permissionEngine.addApprovedRule({pKey, fp + QStringLiteral("/*"), PermissionAction::Allow});
                }
            }
        }
        m_asyncPermTotal--;
        if (m_asyncPermTotal <= 0) {
            // 批量权限全部回复，通知外部并续行执行
            Q_EMIT batchPermissionsCompleted(reinterpret_cast<quintptr>(this));
            continueExecuteSubagentTools();
        }
        return;
    }

    // 单次权限回复（旧模式，兼容保留）
    if (requestId != m_permissionRequestId)
        return;
    if (!m_permissionLoop || !m_permissionLoop->isRunning())
        return;

    m_permissionResult = allow;
    m_permissionAlwaysAllow = alwaysAllow;
    m_permissionLoop->quit();
}

// ── 流程验证修复循环 ──
// 在无工具调用的轮次检测流程图错误，自动注入修复提示给 AI 继续修正。
// 返回 true 表示修复已注入，调用方应继续流式循环而非结束会话。
bool SubagentSession::handleFlowRepair()
{
#ifndef STANDALONE_AI
    if (!_isFlowBuildingMode || !m_nodeToolEngine)
        return false;

    if (_consecutiveNoToolCallRounds < 1) {
        _consecutiveNoToolCallRounds++;
        return false;
    }

    if (_repairIteration >= _maxRepairIterations) {
        // Budget exhausted: stop repairing but keep the flow-building flag, which also gates
        // node tool availability for follow-up turns.
        _consecutiveNoToolCallRounds = 0;
        return false;
    }

    _consecutiveNoToolCallRounds = 0;
    _repairIteration++;

    auto result = m_nodeToolEngine->validateFlow();
    bool isValid = result[QStringLiteral("is_valid")].toBool();

    if (isValid) {
        _isFlowBuildingMode = false;
        return false;
    }

    auto errors = result[QStringLiteral("errors")].toArray();
    auto warnings = result[QStringLiteral("warnings")].toArray();

    // Same guard as FlowValidationLoop::validateAndFormatErrors(): is_valid=false with no error
    // list means there is no scene to validate, not a broken flow. Injecting a repair request
    // there would only make the subagent re-answer in prose.
    if (errors.isEmpty() && warnings.isEmpty())
        return false;

    // 构建错误报告
    QString report = QStringLiteral("Flow validation found errors:\n");
    for (int i = 0; i < errors.size(); ++i) {
        auto e = errors[i].toObject();
        report += QStringLiteral("  - [%1] %2\n")
            .arg(e[QStringLiteral("error_type")].toString(),
                 e[QStringLiteral("detail")].toString());
    }
    for (int i = 0; i < warnings.size(); ++i) {
        auto w = warnings[i].toObject();
        report += QStringLiteral("  - [WARNING] %1\n")
            .arg(w[QStringLiteral("detail")].toString());
    }
    report += QStringLiteral("\nPlease fix these errors using set_node_param, connect_nodes, or create_node.");

    // 注入修复提示到对话历史，继续流式循环
    QJsonObject repairMsg;
    repairMsg[QStringLiteral("role")] = QStringLiteral("user");
    repairMsg[QStringLiteral("content")] = report;
    m_chatHistory.append(repairMsg);
    m_displayHistory.append(repairMsg);
    emitDisplayUpdate();

    m_streamClient->setHttpRetryCount(0);
    m_pendingToolCalls = QJsonArray();
    m_anthropicBlocks.clear();
    m_streamProcessor->reset();
    m_accumulatedContent.clear();
    m_accumulatedThinking.clear();
    if (m_timeoutMs > 0)
        m_timeoutTimer->start();
    sendRequest();
    return true;
#else
    return false;
#endif
}

