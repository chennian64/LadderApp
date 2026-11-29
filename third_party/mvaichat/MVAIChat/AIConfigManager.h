#ifndef AICONFIGMANAGER_H
#define AICONFIGMANAGER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QMap>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QFileInfo>
#include "MVAIChat_global.h"

class QNetworkAccessManager;
class QNetworkProxy;
class QNetworkReply;
class QTimer;

/// AI 配置管理：API URL/Key/Model、模型目录加载与限制解析、配置持久化。
/// 所有配置通过 Configuration("textEditor") 持久化，Key 与 AIChatDialog::loadAiConfig 保持一致。
class MVAICHAT_EXPORT AIConfigManager : public QObject
{
    Q_OBJECT
public:
    explicit AIConfigManager(QObject* parent = nullptr);
    ~AIConfigManager() override;

    // ── 基础 API 配置 ──
    QString apiUrl() const { return _aiUrlStr; }
    void setApiUrl(const QString& u) { _aiUrlStr = u; }
    QString apiKey() const { return _aiKeyStr; }
    void setApiKey(const QString& k) { _aiKeyStr = k; }
    QString model() const { return _aiModelStr; }       // model ID
    void setModel(const QString& m) { _aiModelStr = m; }
    QString modelName() const { return _aiModelName; }  // display name
    void setModelName(const QString& n) { _aiModelName = n; }
    QString apiType() const { return _aiApiType; }
    void setApiType(const QString& t) { _aiApiType = t; }
    QString thinkingMode() const { return _aiThinkingMode; }
    void setThinkingMode(const QString& m) { _aiThinkingMode = m; }
    QString currentAgent() const { return _currentAgent; }
    void setCurrentAgent(const QString& a) { _currentAgent = a; }
    // 场景模式（office/programming/design）：决定 buildSystemPrompt 的身份层，与 agent（build/plan）独立
    QString chatMode() const { return _chatMode; }
    void setChatMode(const QString& m) { _chatMode = m; }
    // 设计风格（tdesign/apple/meta/miro/notion/grafana，空 = 不指定）：仅设计模式下
    // 追加 design_style_*.txt 规范；全局偏好（同 customSystemPrompt，不进会话快照）
    QString designStyle() const { return _designStyle; }
    void setDesignStyle(const QString& s) { _designStyle = s; }

    // ── 项目配置 ──
    QString projectDir() const { return _projectDir; }
    /// 远程工程身份 ssh://user@host:22/abs/path；本地工程为空。聊天目录名、
    /// projects.json 的键、工程自定义名都按它取，两台主机上的同名路径才不共用元数据。
    QString projectUri() const { return _projectUri; }
    void setProjectDir(const QString& d, const QString& uri = QString())
    {
        _projectUri = uri;
        _projectDir = d;
        _projectName = d.isEmpty() ? QString() : QFileInfo(d).fileName();
    }
    QString projectName() const { return _projectName; }
    /// 工程元数据的身份键：本地 = 目录，远程 = URI。自定义工程名映射、projects.json
    /// 的键、AppData 下的聊天目录名都走它，光有目录时两台主机上的同名路径会互相覆盖。
    QString projectKey() const { return _projectUri.isEmpty() ? _projectDir : _projectUri; }
    QMap<QString, QString> projectCustomNames() const { return _projectCustomNames; }
    void setProjectCustomNames(const QMap<QString, QString>& m) { _projectCustomNames = m; }
    void setProjectCustomName(const QString& dir, const QString& name) { _projectCustomNames[dir] = name; }

    // ── 模型列表 ──
    QJsonArray models() const { return _models; }
    void setModels(const QJsonArray& m) { _models = normalizedModels(m); ++_modelsRevision; }
    QJsonArray catalogModels() const { return _catalogModels; }
    void setCatalogModels(const QJsonArray& m) { _catalogModels = m; ++_modelsRevision; }
    /// 模型条目是否支持视觉输入（vision 字段）。用户配置优先、未配置再取模型目录，
    /// 两处都没有该字段时返回 defaultIfUnknown —— 与 AIChatDialog::modelIsMultimodal
    /// 的历史语义一致。
    /// 走惰性构建的 name/model 双路索引：目录有数千条，每条 QJsonValue::toObject()
    /// 在 Qt6 都是一次 CBOR→QJson 全量转换，线性扫一遍实测 400ms+（stall_stack.log
    /// 栈顶 modelIsMultimodal ← filterToolsForSubagent ← launchOne ×4）。
    bool modelVision(const QString& modelName, bool defaultIfUnknown = true) const;
    /// 模型表修订号：setModels/setCatalogModels/load 变更时自增，供下游缓存失效。
    quint64 modelsRevision() const { return _modelsRevision; }
    QString modelsCatalogUrl() const { return _modelsCatalogUrl; }
    void setModelsCatalogUrl(const QString& u) { _modelsCatalogUrl = u; }

    /// 模型条目归一化：name/model/url/key/type/thinkingModes 与自定义请求头（headers）
    /// 全部去首尾空白（headers 里空名/空值的条目直接丢弃）。
    /// 从网页或聊天里复制配置极易带上不可见空白，而 model ID 带空白会被网关当成
    /// 未知模型（"Unsupported model xxx"，服务端回显还会多出空格），key 带空白则
    /// 直接 401。主链路 AIChatHelper::resolveEndpointConfig 会 trim、子代理链路不会
    /// ⇒ 同一模型「主代理能跑、子代理报 400」。收敛到 load()（历史脏数据自愈）与
    /// setModels()（前端写入即时归一），下游子代理/评估器/会话快照一次解决。
    static QJsonArray normalizedModels(const QJsonArray& models);
    /// agent → 显示名 映射的值同样去空白（值即 _models 里的 name，靠字符串相等匹配）
    static QJsonObject normalizedAgentModels(const QJsonObject& agentRefs);

    // agent → model 映射（如 explore → deepseek-v4-flash）
    QJsonObject agentModels() const { return _agentModels; }
    void setAgentModels(const QJsonObject& o) { _agentModels = normalizedAgentModels(o); }

    /// 按显示名查用户模型条目（name 字段，两侧均去空白后比较）；未命中返回空对象。
    /// 调用方必须对空结果告警：静默回退主模型会把「模型条目被改名/删掉」伪装成
    /// 「模型不支持」，报错信息指向错误的模型。多处以模型列表为入口
    /// （AIChatDialog / ConcurrentSubagentGroup / goal-evaluator），故按数组入参。
    static QJsonObject findModelByName(const QJsonArray& models, const QString& name);

    // agent → thinkingMode 映射
    QJsonObject agentThinkingModes() const { return _agentThinkingModes; }
    void setAgentThinkingModes(const QJsonObject& o) { _agentThinkingModes = o; }

    // agent → 上下文 Max 映射（"default" = 固定 262144/48000，空 = 按设置中的限制）
    QJsonObject agentContextMaxes() const { return _agentContextMaxes; }
    void setAgentContextMaxes(const QJsonObject& o) { _agentContextMaxes = o; }

    // 子代理拟人化：persona 池（[{name, agents, avatar}]），调用子代理时按身份随机分配
    QJsonArray agentPersonas() const { return _agentPersonas; }
    void setAgentPersonas(const QJsonArray& a) { _agentPersonas = a; }
    // 首次运行时的默认人设池（用户可在设置中增删改）
    static QJsonArray defaultPersonas();

    // ── 模型限制 ──
    int modelContextLimit() const { return _modelContextLimit; }
    void setModelContextLimit(int v) { _modelContextLimit = v; }
    int modelOutputLimit() const { return _modelOutputLimit; }
    void setModelOutputLimit(int v) { _modelOutputLimit = v; }

    // ── 杂项 ──
    bool chatLogEnabled() const { return _chatLogEnabled; }
    void setChatLogEnabled(bool v) { _chatLogEnabled = v; }
    bool wechatAutoStart() const { return _wechatAutoStart; }
    void setWechatAutoStart(bool v) { _wechatAutoStart = v; }
    bool ponytailEnabled() const { return _ponytailEnabled; }
    void setPonytailEnabled(bool v) { _ponytailEnabled = v; }
    // 流程源码(IR)工具 flow_catalog/flow_read/flow_check/flow_build/flow_run 的总开关。
    // 默认关：它们改变的是"AI 怎么搭流程"，属于实验性能力，用户显式打开才进模型工具表。
    bool flowToolsEnabled() const { return _flowToolsEnabled; }
    void setFlowToolsEnabled(bool v) { _flowToolsEnabled = v; }
    // 用户自定义系统提示词：非空时覆盖默认身份层（AIChatDialog::buildSystemPrompt 使用）
    QString customSystemPrompt() const { return _customSystemPrompt; }
    void setCustomSystemPrompt(const QString& v) { _customSystemPrompt = v; }
    // 并发运行会话上限（前端可配置，下限 1）
    int maxConcurrentSessions() const { return _maxConcurrentSessions; }
    void setMaxConcurrentSessions(int v) { _maxConcurrentSessions = qMax(1, v); }
    // 同一批 task 内同时运行子代理上限（前端可配置，下限 1）
    int maxConcurrentSubagents() const { return _maxConcurrentSubagents; }
    void setMaxConcurrentSubagents(int v) { _maxConcurrentSubagents = qMax(1, v); }
    // 前台子代理跑到超时点还没结束：true = 转后台继续跑，false = 按超时杀掉（默认）
    bool autoBackgroundEnabled() const { return _autoBackgroundEnabled; }
    void setAutoBackgroundEnabled(bool v) { _autoBackgroundEnabled = v; }

    // ── websearch 联网搜索配置（DeepSeek 优先 / Exa / Parallel） ──
    QString webSearchProvider() const { return _webSearchProvider; }
    void setWebSearchProvider(const QString& p) { _webSearchProvider = p; }
    QString webExaApiKey() const { return _webExaApiKey; }
    void setWebExaApiKey(const QString& k) { _webExaApiKey = k; }
    QString webParallelApiKey() const { return _webParallelApiKey; }
    void setWebParallelApiKey(const QString& k) { _webParallelApiKey = k; }
    QString webDeepseekApiKey() const { return _webDeepseekApiKey; }
    void setWebDeepseekApiKey(const QString& k) { _webDeepseekApiKey = k; }
    QString webDeepseekBaseUrl() const { return _webDeepseekBaseUrl; }
    void setWebDeepseekBaseUrl(const QString& u) { _webDeepseekBaseUrl = u; }

    // ── 语音输入（ASR）配置：Whisper 兼容端点 / Windows 离线 ──
    QString voiceProvider() const { return _voiceProvider; }
    void setVoiceProvider(const QString& p) { _voiceProvider = p; }
    QString voiceApiUrl() const { return _voiceApiUrl; }
    void setVoiceApiUrl(const QString& u) { _voiceApiUrl = u; }
    QString voiceApiKey() const { return _voiceApiKey; }
    void setVoiceApiKey(const QString& k) { _voiceApiKey = k; }
    QString voiceModel() const { return _voiceModel; }
    void setVoiceModel(const QString& m) { _voiceModel = m; }

    // ── 持久化 ──
    void load();
    void save();

    // ── 模型目录网络加载与限制解析 ──
    void fetchModelsCatalog();
    void applyModelLimits(const QJsonObject& modelObj);
    void syncModelFromList();

    static void resolveModelLimits(const QJsonObject& modelObj, const QJsonArray& catalogModels,
                                   int& outContextLimit, int& outOutputLimit);

    /// 思考模式修正：条目 thinkingModes → 目录按 model ID 回退。
    /// 当前值合法（off 或在支持列表内）返回空串表示不变；
    /// 不被支持时返回目录列表的第一档（api.json 的 reasoning_options.values 顺序）。
    QString resolveThinkingMode(const QJsonObject& modelObj) const;

    /// 内部辅助请求（标题生成/技能提炼等想关闭思考的场景）：该模型不支持 off
    /// （如 reasoning-only 模型返回 [1210] cannot be disabled）时返回其最低支持档
    /// （省 token），否则返回 "off"。按 model ID 匹配：用户条目 → 目录回退。
    QString auxRequestThinkingMode(const QString& modelId) const;

    // ── 常量 ──
    static constexpr int kOutputTokenMax = 384000;
    static constexpr int kCompactionBuffer = 20000;
    /// 模型条目 limit 与目录均未提供限制时的兜底值（200k 上下文 + 32k 输出）
    static constexpr int kDefaultContextLimit = 200000;
    static constexpr int kDefaultOutputLimit = 32000;
    /// 「上下文 Max = 默认」档固定值（前端 CONTEXT_MAX_DEFAULT 保持一致）
    static constexpr int kContextMaxContext = 262144;
    static constexpr int kContextMaxOutput = 48000;
    /// 目录拉取重试：最多 3 次，间隔 5s/10s/20s 递增；单次请求 15s 超时
    static constexpr int kCatalogMaxRetries = 3;
    static constexpr int kCatalogRetryBaseMs = 5000;
    static constexpr int kCatalogTimeoutMs = 15000;

Q_SIGNALS:
    void modelsCatalogUpdated(const QJsonArray& catalog);
    void modelsListChanged(const QJsonArray& models);
    void modelChanged(const QString& model);

private:
    // API 配置
    QString _aiUrlStr{QStringLiteral("https://api.deepseek.com/chat/completions")};
    QString _aiKeyStr;
    QString _aiModelStr{QStringLiteral("deepseek-v4-flash")};
    QString _aiModelName;
    QString _aiApiType{QStringLiteral("openai")};
    QString _aiThinkingMode{QStringLiteral("max")};
    QString _currentAgent{QStringLiteral("build")};
    QString _chatMode{QStringLiteral("programming")};
    QString _designStyle;

    // 项目
    QString _projectDir;
    QString _projectUri;    // 远程工程身份；本地工程为空
    QString _projectName;
    QMap<QString, QString> _projectCustomNames;

    // 模型列表 / 目录
    QJsonArray _models;
    QJsonArray _catalogModels;
    quint64 _modelsRevision{1};
    /// modelVision() 的惰性索引：键是条目的 name 与 model 两路，值是 vision。
    /// 初值 0 保证首次调用必建（修订号从 1 起步）。
    mutable quint64 _visionIndexRevision{0};
    mutable QHash<QString, bool> _visionIndex;
    QJsonObject _agentModels;
    QJsonObject _agentThinkingModes;
    QJsonObject _agentContextMaxes;
    QJsonArray _agentPersonas;
    QString _modelsCatalogUrl{QStringLiteral("https://models.dev/api.json")};
    QNetworkReply* _catalogReply{nullptr};
    bool _catalogFetchPending{false};   ///< 代理探测在 worker，防止重复发起

    // 限制
    int _modelContextLimit{kDefaultContextLimit};
    int _modelOutputLimit{kDefaultOutputLimit};

    // 杂项
    bool _chatLogEnabled{false};
    bool _wechatAutoStart{false};
    bool _ponytailEnabled{false};
    bool _flowToolsEnabled{false};
    QString _customSystemPrompt;
    int _maxConcurrentSessions{3};
    int _maxConcurrentSubagents{10};
    bool _autoBackgroundEnabled{false};

    // websearch 联网搜索配置
    QString _webSearchProvider;          // "" | "deepseek" | "exa" | "parallel"
    QString _webExaApiKey;
    QString _webParallelApiKey;
    QString _webDeepseekApiKey;
    QString _webDeepseekBaseUrl{QStringLiteral("https://api.deepseek.com")};

    // 语音输入（ASR）配置
    QString _voiceProvider;          // "" | "whisper" | "windows"
    QString _voiceApiUrl;
    QString _voiceApiKey;
    QString _voiceModel{QStringLiteral("whisper-1")};

    // ── 模型目录缓存与重试 ──
    // 网络不可达（如 models.dev 需代理直连被重置）时，用上次成功拉取的本地
    // 缓存兜底，保证目录 limit 回退依然可用；失败自动重试并写日志。
    static QString catalogCachePath();
    /// 代理探测完成后的真正请求发起（GUI 线程）
    void startCatalogRequest(const QNetworkProxy& proxy);
    void loadCatalogCache();
    void saveCatalogCache(const QJsonArray& catalog);
    /// 最终兜底：读取 exe 同目录下随程序分发的 api.json（models.dev 快照）
    void loadBundledCatalog();
    void scheduleCatalogRetry();
    int _catalogRetryCount{0};
};

#endif // AICONFIGMANAGER_H

