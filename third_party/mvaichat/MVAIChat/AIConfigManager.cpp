#include "AIConfigManager.h"
#include "Config.hpp"
#include <QDebug>
#include <QCoreApplication>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkProxyFactory>
#include <QNetworkProxyQuery>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QThread>
#include <QSharedPointer>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QFileInfo>
#include <QDir>
#include <QStandardPaths>
#include <QTimer>

AIConfigManager::AIConfigManager(QObject* parent) : QObject(parent) {}

AIConfigManager::~AIConfigManager()
{
    if (_catalogReply) {
        // 先断开信号连接，防止 finished 信号触发 lambda 在析构过程中访问 this
        _catalogReply->disconnect();
        // 中止网络请求
        _catalogReply->abort();
        // 不在析构函数中使用 deleteLater()：
        //   - deleteLater() 依赖事件循环异步处理，在嵌套事件循环 + 父链销毁的复杂交互中，
        //     会导致 _catalogReply 成为悬空指针（QObject::deleteLater 中访问已释放内存崩溃）
        //   - mgr (QNetworkAccessManager) 和 reply (QNetworkReply) 都是本对象的子对象，
        //     将在 ~QObject() → deleteChildren() 中被 Qt 父链自然销毁
        _catalogReply = nullptr;
    }
}

// ═══════════════════════════════════════════════════════════
// 持久化：Key 与 AIChatDialog::loadAiConfig / saveAiConfig 一致
// ═══════════════════════════════════════════════════════════

void AIConfigManager::load()
{
    Configuration cfg(QStringLiteral("textEditor"), true);

    // API 基础（全部去空白：URL/Key/模型 ID 从网页粘贴常带隐形空白，见 normalizedModels 注释）
    _aiModelName   = cfg.getString(QStringLiteral("aiModelName"), _aiModelName).trimmed();
    _aiModelStr    = cfg.getString(QStringLiteral("aiModelStr"), _aiModelStr).trimmed();
    _aiUrlStr      = cfg.getString(QStringLiteral("aiUrlStr"), _aiUrlStr).trimmed();
    _aiKeyStr      = cfg.getString(QStringLiteral("aiKeyStr"), _aiKeyStr).trimmed();
    _aiApiType     = cfg.getString(QStringLiteral("aiApiType"), _aiApiType).trimmed();
    _aiThinkingMode = cfg.getString(QStringLiteral("aiThinking"), _aiThinkingMode);
    _currentAgent  = cfg.getString(QStringLiteral("aiAgent"), _currentAgent);
    // 技能集：留空（手改残留 / 前端曾把空值写回）回落默认 build。空名不是合法技能集，
    // 放行会让 AgentRegistry::setCurrentAgent("") 报 unknown agent，且前端技能集选择器
    // 会显示空白 —— 与「非法 chatMode 回退 programming」同一处的脏数据自愈。
    if (_currentAgent.isEmpty())
        _currentAgent = QStringLiteral("build");
    // 场景模式：残留旧值/手改非法值时回退默认编程模式（与前端 CHAT_MODES 白名单一致）
    _chatMode = cfg.getString(QStringLiteral("aiChatMode"), _chatMode);
    if (_chatMode != QStringLiteral("office") && _chatMode != QStringLiteral("programming")
        && _chatMode != QStringLiteral("design"))
        _chatMode = QStringLiteral("programming");
    // 设计风格：空 = 不指定；非法值（手改残留）丢弃，designStylePrompt 白名单同样兜底
    _designStyle = cfg.getString(QStringLiteral("aiDesignStyle"), _designStyle);

    // 项目
    _projectDir    = cfg.getString(QStringLiteral("projectDir"), _projectDir);
    _projectName   = _projectDir.isEmpty() ? QString() : QFileInfo(_projectDir).fileName();

    // 模型列表（归一化后入内存：老版本写下的带空白条目在此自愈）
    auto modelsStr = cfg.getString(QStringLiteral("aiModels"));
    if (!modelsStr.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(modelsStr.toUtf8());
        if (doc.isArray()) { _models = normalizedModels(doc.array()); ++_modelsRevision; }
    }
    auto agentModelsStr = cfg.getString(QStringLiteral("aiAgentModels"));
    if (!agentModelsStr.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(agentModelsStr.toUtf8());
        if (doc.isObject()) _agentModels = normalizedAgentModels(doc.object());
    }
    auto agentThinkingModesStr = cfg.getString(QStringLiteral("aiAgentThinkingModes"));
    if (!agentThinkingModesStr.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(agentThinkingModesStr.toUtf8());
        if (doc.isObject()) _agentThinkingModes = doc.object();
    }
    auto agentContextMaxStr = cfg.getString(QStringLiteral("aiAgentContextMaxes"));
    if (!agentContextMaxStr.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(agentContextMaxStr.toUtf8());
        if (doc.isObject()) _agentContextMaxes = doc.object();
    }
    auto agentPersonasStr = cfg.getString(QStringLiteral("aiAgentPersonas"));
    if (!agentPersonasStr.isEmpty()) {
        QJsonDocument doc = QJsonDocument::fromJson(agentPersonasStr.toUtf8());
        if (doc.isArray()) _agentPersonas = doc.array();
    }
    auto catalogUrl = cfg.getString(QStringLiteral("aiModelsCatalogUrl"));
    if (!catalogUrl.isEmpty()) _modelsCatalogUrl = catalogUrl;

    // 预加载上次成功拉取的目录缓存：启动时（网络请求完成前）syncModelFromList
    // 即可用缓存做目录 limit 回退，避免网络不可达时落盘默认限制。
    loadCatalogCache();
    if (_catalogModels.isEmpty())
        loadBundledCatalog();  // 无缓存时用程序自带的 api.json 快照兜底

    // 模型限制
    _modelContextLimit = cfg.getInt32(QStringLiteral("aiContextLimit"), _modelContextLimit);
    _modelOutputLimit  = cfg.getInt32(QStringLiteral("aiOutputLimit"), _modelOutputLimit);

    // 项目别名
    auto projNamesStr = cfg.getString(QStringLiteral("projectCustomNames"));
    if (!projNamesStr.isEmpty()) {
        QJsonDocument pdoc = QJsonDocument::fromJson(projNamesStr.toUtf8());
        if (pdoc.isObject()) {
            QJsonObject pobj = pdoc.object();
            _projectCustomNames.clear();
            for (auto it = pobj.constBegin(); it != pobj.constEnd(); ++it)
                _projectCustomNames[it.key()] = it.value().toString();
        }
    }

    // 杂项
    _chatLogEnabled = cfg.getString(QStringLiteral("chatLogEnabled"), QStringLiteral("false")) == QStringLiteral("true");
    _wechatAutoStart = cfg.getString(QStringLiteral("wechatAutoStart"), QStringLiteral("false")) == QStringLiteral("true");
    _ponytailEnabled = cfg.getString(QStringLiteral("ponytailEnabled"), QStringLiteral("false")) == QStringLiteral("true");
    _flowToolsEnabled = cfg.getString(QStringLiteral("flowToolsEnabled"), QStringLiteral("false")) == QStringLiteral("true");
    _customSystemPrompt = cfg.getString(QStringLiteral("aiCustomSystemPrompt"), QString());
    _maxConcurrentSessions = qMax(1, cfg.getString(QStringLiteral("maxConcurrentSessions"), QStringLiteral("3")).toInt());
    _maxConcurrentSubagents = qMax(1, cfg.getString(QStringLiteral("maxConcurrentSubagents"), QStringLiteral("10")).toInt());
    _autoBackgroundEnabled = cfg.getString(QStringLiteral("autoBackgroundEnabled"), QStringLiteral("false")) == QStringLiteral("true");

    // websearch 联网搜索配置
    _webSearchProvider   = cfg.getString(QStringLiteral("webSearchProvider"), _webSearchProvider);
    _webExaApiKey        = cfg.getString(QStringLiteral("webExaApiKey"), _webExaApiKey);
    _webParallelApiKey   = cfg.getString(QStringLiteral("webParallelApiKey"), _webParallelApiKey);
    _webDeepseekApiKey   = cfg.getString(QStringLiteral("webDeepseekApiKey"), _webDeepseekApiKey);
    _webDeepseekBaseUrl  = cfg.getString(QStringLiteral("webDeepseekBaseUrl"), _webDeepseekBaseUrl);

    // 语音输入（ASR）配置
    _voiceProvider = cfg.getString(QStringLiteral("voiceProvider"), _voiceProvider);
    _voiceApiUrl   = cfg.getString(QStringLiteral("voiceApiUrl"), _voiceApiUrl);
    _voiceApiKey   = cfg.getString(QStringLiteral("voiceApiKey"), _voiceApiKey);
    _voiceModel    = cfg.getString(QStringLiteral("voiceModel"), _voiceModel);
}

void AIConfigManager::save()
{
    Configuration cfg(QStringLiteral("textEditor"), true);
    // API 基础
    cfg.set(QStringLiteral("aiModelName"), _aiModelName);
    cfg.set(QStringLiteral("aiModelStr"), _aiModelStr);
    cfg.set(QStringLiteral("aiUrlStr"), _aiUrlStr);
    cfg.set(QStringLiteral("aiKeyStr"), _aiKeyStr);
    cfg.set(QStringLiteral("aiApiType"), _aiApiType);
    cfg.set(QStringLiteral("aiThinking"), _aiThinkingMode);
    cfg.set(QStringLiteral("aiAgent"), _currentAgent);
    cfg.set(QStringLiteral("aiChatMode"), _chatMode);
    cfg.set(QStringLiteral("aiDesignStyle"), _designStyle);

    // 项目
    cfg.set(QStringLiteral("projectDir"), _projectDir);
    if (!_projectCustomNames.isEmpty()) {
        QJsonObject projObj;
        for (auto it = _projectCustomNames.constBegin(); it != _projectCustomNames.constEnd(); ++it)
            projObj[it.key()] = it.value();
        cfg.set(QStringLiteral("projectCustomNames"), QString::fromUtf8(QJsonDocument(projObj).toJson(QJsonDocument::Compact)));
    }

    // 模型列表
    cfg.set(QStringLiteral("aiModels"), QString::fromUtf8(QJsonDocument(_models).toJson(QJsonDocument::Compact)));
    // 空 map 也要写盘：否则把所有子代理设回"使用主模型"时不覆盖旧键，
    // 下次启动 load() 会读回残留的旧配置（"重新打开还是旧的配置"）。
    cfg.set(QStringLiteral("aiAgentModels"), QString::fromUtf8(QJsonDocument(_agentModels).toJson(QJsonDocument::Compact)));
    cfg.set(QStringLiteral("aiAgentThinkingModes"), QString::fromUtf8(QJsonDocument(_agentThinkingModes).toJson(QJsonDocument::Compact)));
    cfg.set(QStringLiteral("aiAgentContextMaxes"), QString::fromUtf8(QJsonDocument(_agentContextMaxes).toJson(QJsonDocument::Compact)));
    cfg.set(QStringLiteral("aiAgentPersonas"), QString::fromUtf8(QJsonDocument(_agentPersonas).toJson(QJsonDocument::Compact)));
    cfg.set(QStringLiteral("aiModelsCatalogUrl"), _modelsCatalogUrl);

    // 模型限制
    cfg.set(QStringLiteral("aiContextLimit"), _modelContextLimit);
    cfg.set(QStringLiteral("aiOutputLimit"), _modelOutputLimit);

    // 杂项
    cfg.set(QStringLiteral("chatLogEnabled"), _chatLogEnabled ? QStringLiteral("true") : QStringLiteral("false"));
    cfg.set(QStringLiteral("wechatAutoStart"), _wechatAutoStart ? QStringLiteral("true") : QStringLiteral("false"));
    cfg.set(QStringLiteral("ponytailEnabled"), _ponytailEnabled ? QStringLiteral("true") : QStringLiteral("false"));
    cfg.set(QStringLiteral("flowToolsEnabled"), _flowToolsEnabled ? QStringLiteral("true") : QStringLiteral("false"));
    cfg.set(QStringLiteral("aiCustomSystemPrompt"), _customSystemPrompt);
    cfg.set(QStringLiteral("maxConcurrentSessions"), _maxConcurrentSessions);
    cfg.set(QStringLiteral("maxConcurrentSubagents"), _maxConcurrentSubagents);
    cfg.set(QStringLiteral("autoBackgroundEnabled"), _autoBackgroundEnabled ? QStringLiteral("true") : QStringLiteral("false"));

    // websearch 联网搜索配置
    cfg.set(QStringLiteral("webSearchProvider"), _webSearchProvider);
    cfg.set(QStringLiteral("webExaApiKey"), _webExaApiKey);
    cfg.set(QStringLiteral("webParallelApiKey"), _webParallelApiKey);
    cfg.set(QStringLiteral("webDeepseekApiKey"), _webDeepseekApiKey);
    cfg.set(QStringLiteral("webDeepseekBaseUrl"), _webDeepseekBaseUrl);

    // 语音输入（ASR）配置
    cfg.set(QStringLiteral("voiceProvider"), _voiceProvider);
    cfg.set(QStringLiteral("voiceApiUrl"), _voiceApiUrl);
    cfg.set(QStringLiteral("voiceApiKey"), _voiceApiKey);
    cfg.set(QStringLiteral("voiceModel"), _voiceModel);
}

// ═══════════════════════════════════════════════════════════
// 默认人设池（首次运行时填充，用户可增删改）
// ═══════════════════════════════════════════════════════════

QJsonArray AIConfigManager::defaultPersonas()
{
    QJsonArray arr;
    auto make = [&arr](const QString& name, const QString& avatar, const QStringList& agents) {
        QJsonObject o;
        o[QStringLiteral("name")] = name;
        o[QStringLiteral("avatar")] = avatar;
        QJsonArray a;
        for (const auto& ag : agents)
            a.append(ag);
        o[QStringLiteral("agents")] = a;
        arr.append(o);
    };
    make(QStringLiteral("王浩"),  QStringLiteral("m1"), {QStringLiteral("general"), QStringLiteral("goal-evaluator"), QStringLiteral("build")});
    make(QStringLiteral("张浩"),  QStringLiteral("m2"), {});
    make(QStringLiteral("陈祥"),  QStringLiteral("m3"), {});
    make(QStringLiteral("阚元哲"), QStringLiteral("m4"), {QStringLiteral("explore")});
    make(QStringLiteral("尤琪"),  QStringLiteral("f1"), {QStringLiteral("explore")});
    make(QStringLiteral("林墨"),  QStringLiteral("f2"), {QStringLiteral("plan")});
    make(QStringLiteral("陈年"),  QStringLiteral("m5"), {QStringLiteral("spec-writer"),
                                                          QStringLiteral("designer"),
                                                          QStringLiteral("task-planner")});
    return arr;
}

// ═══════════════════════════════════════════════════════════
// 模型目录加载（从远端 JSON 解析 provider → models 嵌套结构）
// ═══════════════════════════════════════════════════════════

namespace {
/// 思考档位强度序（低→高）。目录/条目的档位列表不保证按此排列
/// （如 Qwen3.8-27B 为 ["low","xhigh","medium"]），选最高/最低档必须按 rank 比较。
int thinkingModeRank(const QString& m)
{
    if (m == QLatin1String("off")) return 0;
    if (m == QLatin1String("default")) return 1;
    if (m == QLatin1String("low")) return 2;
    if (m == QLatin1String("medium")) return 3;
    if (m == QLatin1String("high")) return 4;
    if (m == QLatin1String("xhigh")) return 5;
    if (m == QLatin1String("max")) return 6;
    return -1;  // 未知档位排最低，避免被当作"最大档"选中
}

/// 把 models.dev 格式的根对象（provider → models）解析为扁平条目数组。
/// 网络目录与本地 api.json 快照共用同一格式，故抽出复用。
QJsonArray parseCatalogRoot(const QJsonObject& root)
{
    QJsonArray catalog;
    for (auto it = root.begin(); it != root.end(); ++it) {
        QJsonObject provider = it.value().toObject();
        QJsonObject models = provider[QStringLiteral("models")].toObject();
        QString providerName = provider[QStringLiteral("name")].toString();
        QString providerApi  = provider[QStringLiteral("api")].toString();
        for (auto mit = models.begin(); mit != models.end(); ++mit) {
            QJsonObject model = mit.value().toObject();
            QJsonObject entry;
            entry[QStringLiteral("name")]     = model[QStringLiteral("name")].toString();
            entry[QStringLiteral("model")]    = model[QStringLiteral("id")].toString();
            entry[QStringLiteral("url")]      = providerApi;
            entry[QStringLiteral("key")]      = QString();
            // 根据 provider key 或名称判断类型（非硬编码 "openai"）
            QString provKey = it.key().toLower();
            if (provKey.contains(QStringLiteral("anthropic")) || provKey.contains(QStringLiteral("claude")))
                entry[QStringLiteral("type")] = QStringLiteral("anthropic");
            else
                entry[QStringLiteral("type")] = QStringLiteral("openai");
            entry[QStringLiteral("provider")] = providerName;
            if (model.contains(QStringLiteral("limit")))
                entry[QStringLiteral("limit")] = model[QStringLiteral("limit")].toObject();

            // 多模态（视觉）能力映射。models.dev 用 modalities.input 声明可接受的输入模态、
            // 用 attachment 声明是否支持文件附件；应用内的统一字段是 vision
            // （AIChatDialog::modelIsMultimodal 读取，缺省 true）。此前完全不映射 ⇒ 目录
            // 模型一律被当作可视觉，removeNonMultimodalTools 永远不会剔除看图工具。
            // 取值优先级：modalities.input 非空时以它为准（含 "image" 才算视觉）；
            // 否则退回 attachment；两者都缺则**不写**该字段，保持"缺省按多模态"的原行为。
            const QJsonArray inputModalities =
                model[QStringLiteral("modalities")].toObject()
                     [QStringLiteral("input")].toArray();
            if (!inputModalities.isEmpty()) {
                bool hasImage = false;
                for (const auto& modality : inputModalities) {
                    if (modality.toString() == QLatin1String("image")) { hasImage = true; break; }
                }
                entry[QStringLiteral("vision")] = hasImage;
            } else if (model.contains(QStringLiteral("attachment"))) {
                entry[QStringLiteral("vision")] = model[QStringLiteral("attachment")].toBool(true);
            }

            // 思考模式：reasoning_options 的 effort.values 即应用内的档位枚举；
            // toggle 型映射为 "default"（AnthropicProvider 支持的档位）。
            QJsonArray thinkModes;
            for (const auto& opt : model[QStringLiteral("reasoning_options")].toArray()) {
                const QJsonObject o = opt.toObject();
                const QString type = o[QStringLiteral("type")].toString();
                if (type == QLatin1String("effort")) {
                    thinkModes = o[QStringLiteral("values")].toArray();
                    break;
                }
                if (type == QLatin1String("toggle"))
                    thinkModes.append(QStringLiteral("default"));
            }
            if (!thinkModes.isEmpty())
                entry[QStringLiteral("thinkingModes")] = thinkModes;

            catalog.append(entry);
        }
    }
    return catalog;
}
} // namespace

namespace {
/// 大 JSON 树（模型目录 = models.dev 全量快照，数千条 / 数十 MB 的 QCbor 树）的**递归析构**
/// 实测 400~600ms。它若落在 GUI 线程上就是一次实打实的 [GUI-stall]（09-28 栈：
/// `QJsonObject::~QJsonObject ← QCborMap::~QCborMap ← AIConfigManager ← ~QThread ←
/// QObject::deleteLater ← sendPostedEvents ← QEventLoop::exec ← showDialog 的嵌套事件循环`）。
///
/// 传进来的那份必须是"最后一份引用"（调用方已把成员/局部改成新树，或本就不采纳解析结果）：
/// 清空动作在 worker 池线程里执行，析构随之发生在那里；GUI 线程只承担随后的引用计数递减。
void releaseCatalogTreeAsync(QJsonArray tree)
{
    if (tree.isEmpty()) return;
    QtConcurrent::run([t = std::move(tree)]() mutable { t = QJsonArray(); });
}

/// 上面那版的 shared_ptr 形态，给"结果经 QFuture 传回来"的加载器用。
///
/// QFuture<QJsonArray> 会把整棵树存进自己的 result store，而 store 只在 QFutureWatcher
/// 析构时才释放 —— watcher 是 GUI 线程 deleteLater 掉的，于是那棵树又在 GUI 线程上被
/// 递归释放（09-28 栈实锤：`QJsonObject::~QJsonObject ← QCborMap::~QCborMap ←
/// ResultStoreBase::clear<QJsonArray> ← ~QFutureInterface<QJsonArray> ←
/// QFutureWatcher<QJsonArray>::scalar deleting destructor`，730ms）。
/// 换成 QFuture<QSharedPointer<QJsonArray>>：future 里存的是**指针**，析构只删一个空壳；
/// 数据由这里的 clear() 在 worker 上释放 —— 同一个 array 对象，不涉及"抢最后引用"，
/// 也就没有"worker 先清完、GUI 线程后拿到最后一份"的竞态。
void releaseCatalogTreeSharedAsync(QSharedPointer<QJsonArray> tree)
{
    if (!tree || tree->isEmpty()) return;
    // QJsonArray 没有 clear()（Qt6），用赋值成空数组达到同样效果：这个 array 对象丢掉
    // 唯一的数据引用 → 整棵 QCbor 树在 worker 上被递归释放。
    QtConcurrent::run([tree]() mutable { *tree = QJsonArray(); });
}
} // namespace

void AIConfigManager::fetchModelsCatalog()
{
    if (_modelsCatalogUrl.isEmpty() || _catalogReply || _catalogFetchPending) return;

    // 系统代理探测在 Windows 上走 LSA/RPC（LookupAccountNameW，冷启动实测 937ms），
    // 它原本在 showDialog → syncModelFromList 的 GUI 线程上同步跑，整窗冻住。
    // 探测不碰 QObject，丢到线程池；结果回来再在 GUI 线程发请求。
    const QString url = _modelsCatalogUrl;
    _catalogFetchPending = true;
    auto* watcher = new QFutureWatcher<QNetworkProxy>(this);
    connect(watcher, &QFutureWatcher<QNetworkProxy>::finished, this, [this, watcher]() {
        _catalogFetchPending = false;
        const QNetworkProxy proxy = watcher->result();
        watcher->deleteLater();
        startCatalogRequest(proxy);
    });
    watcher->setFuture(QtConcurrent::run([url]() {
        const auto proxies = QNetworkProxyFactory::systemProxyForQuery(
            QNetworkProxyQuery{QUrl(url)});
        return proxies.isEmpty() ? QNetworkProxy(QNetworkProxy::NoProxy)
                                 : proxies.constFirst();
    }));
}

void AIConfigManager::startCatalogRequest(const QNetworkProxy& proxy)
{
    if (_modelsCatalogUrl.isEmpty() || _catalogReply) return;

    auto* mgr = new QNetworkAccessManager(this);
    // QNetworkAccessManager 默认不使用系统代理（Qt 需显式启用）。models.dev 等
    // 目录站点常需代理访问，此处仅对本目录请求探测并应用系统代理；
    // AI 主链路（API 请求）保持直连行为不变。
    if (proxy.type() != QNetworkProxy::NoProxy)
        mgr->setProxy(proxy);

    QNetworkRequest req{QUrl(_modelsCatalogUrl)};
    req.setTransferTimeout(kCatalogTimeoutMs);
    req.setRawHeader("User-Agent", "MVTool/1.0");
    _catalogReply = mgr->get(req);

    connect(_catalogReply, &QNetworkReply::finished, this, [this, mgr]() {
        auto* reply = _catalogReply;
        _catalogReply = nullptr;

        if (reply->error() != QNetworkReply::NoError) {
            // 失败不再静默：记日志并自动重试；重试耗尽后回退本地缓存。
            // （旧实现直接 return，目录永远为空 → 目录 limit 回退失效，
            //   用户配置的上下文/输出限制被默认值覆盖且无从排查）
            qWarning().noquote() << QStringLiteral("[AIConfig] 模型目录拉取失败(%1/%2): %3")
                                        .arg(_catalogRetryCount + 1).arg(kCatalogMaxRetries)
                                        .arg(reply->errorString());
            reply->deleteLater();
            mgr->deleteLater();
            scheduleCatalogRetry();
            return;
        }

        // models.dev 快照数十 MB：fromJson + parseCatalogRoot(7245 条深转换) + saveCatalogCache
        // 主线程实测 3s+ 停顿（[GUI-stall] 栈实锤：启动后网络返回即卡死 UI 数秒）——
        // 与 loadCatalogCache/loadBundledCatalog 同法搬后台线程；GUI 线程只 readAll
        //（数据已在内存）+ 回调里 COW 赋值 + emit。
        //
        // 用 QtConcurrent + QFutureWatcher 而不是 QThread::create：后者的 runnable 挂在
        // QThread 对象上，而线程对象是 GUI 线程 deleteLater 析构的 —— 解析产物（数十 MB
        // 的 QCbor 树）会跟着在那时被释放（见 releaseCatalogTreeAsync 的说明）。
        // QtConcurrent 的 functor 与捕获都在 pool 线程里析构，结果经 QFuture 以 COW 搬回来。
        const QByteArray payload = reply->readAll();
        reply->deleteLater();
        mgr->deleteLater();
        auto* watcher = new QFutureWatcher<QJsonArray>(this);
        connect(watcher, &QFutureWatcher<QJsonArray>::finished, this, [this, watcher]() {
            watcher->deleteLater();
            const QJsonArray parsed = watcher->result();
            if (parsed.isEmpty()) {
                qWarning().noquote() << QStringLiteral("[AIConfig] 模型目录解析失败");
                scheduleCatalogRetry();
                return;
            }
            _catalogRetryCount = 0;
            QJsonArray previous = _catalogModels;
            _catalogModels = parsed;
            releaseCatalogTreeAsync(std::move(previous));  // 旧目录：别在 GUI 线程析构
            Q_EMIT modelsCatalogUpdated(_catalogModels);
        });
        watcher->setFuture(QtConcurrent::run([payload]() -> QJsonArray {
            QJsonParseError err;
            const auto doc = QJsonDocument::fromJson(payload, &err);
            if (err.error != QJsonParseError::NoError || !doc.isObject()) return QJsonArray();
            QJsonArray catalog = parseCatalogRoot(doc.object());
            // 落盘也放后台：数十 MB toJson+写文件同样是秒级
            if (!catalog.isEmpty()) {
                QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
                QFile f(catalogCachePath());
                if (f.open(QIODevice::WriteOnly))
                    f.write(QJsonDocument(catalog).toJson(QJsonDocument::Compact));
            }
            return catalog;
        }));
    });
}

// ═══════════════════════════════════════════════════════════
// 模型目录：本地缓存与失败重试
// ═══════════════════════════════════════════════════════════

QString AIConfigManager::catalogCachePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/models_catalog_cache.json");
}

void AIConfigManager::loadCatalogCache()
{
    // 缓存是 models.dev 全量快照，可达数十 MB，主线程同步 read+fromJson 实测 3.2s 停顿。
    // 读+解析放后台线程（QtConcurrent：functor 与解析产物都在 pool 线程析构，见
    // releaseCatalogTreeAsync 的说明）；回调里 isEmpty 判断防覆盖：解析期间网络刷新
    // 链路可能已填充更新的目录数据，缓存只是兜底。
    const QString path = catalogCachePath();
    auto* watcher = new QFutureWatcher<QSharedPointer<QJsonArray>>(this);
    connect(watcher, &QFutureWatcher<QSharedPointer<QJsonArray>>::finished, this, [this, watcher]() {
        watcher->deleteLater();
        const QSharedPointer<QJsonArray> cached = watcher->result();
        if (!cached || cached->isEmpty()) return;
        if (_catalogModels.isEmpty()) {
            _catalogModels = *cached;     // 采纳：与缓存共享数据（COW）
            return;
        }
        // 已经有更新的目录（网络/自带快照先到）：这份不要了，worker 上释放（见
        // releaseCatalogTreeSharedAsync：future 里只存指针，GUI 线程不再递归析构大数组）
        releaseCatalogTreeSharedAsync(cached);
    });
    watcher->setFuture(QtConcurrent::run([path]() -> QSharedPointer<QJsonArray> {
        auto out = QSharedPointer<QJsonArray>::create();
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return out;
        const auto doc = QJsonDocument::fromJson(f.readAll());
        if (doc.isArray()) *out = doc.array();
        return out;
    }));
}

void AIConfigManager::saveCatalogCache(const QJsonArray& catalog)
{
    QDir().mkpath(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
    QFile f(catalogCachePath());
    if (f.open(QIODevice::WriteOnly))
        f.write(QJsonDocument(catalog).toJson(QJsonDocument::Compact));
}

void AIConfigManager::loadBundledCatalog()
{
    // exe 同目录下随程序分发的 models.dev 快照（离线/无缓存时的最终兜底）。
    // 7245 条目录主线程逐条 QJsonValue 深转换实测 ~2s（parseCatalogRoot），搬后台线程；
    // 同理用 QtConcurrent，避免数十 MB 目录树在 GUI 线程（QThread 对象析构时）被释放。
    const QString path = QCoreApplication::applicationDirPath()
        + QStringLiteral("/api.json");
    auto* watcher = new QFutureWatcher<QSharedPointer<QJsonArray>>(this);
    connect(watcher, &QFutureWatcher<QSharedPointer<QJsonArray>>::finished, this, [this, watcher, path]() {
        watcher->deleteLater();
        const QSharedPointer<QJsonArray> bundled = watcher->result();
        if (!bundled || bundled->isEmpty()) return;
        if (_catalogModels.isEmpty()) {
            _catalogModels = *bundled;    // 采纳：COW 共享
            qInfo().noquote() << QStringLiteral("[AIConfig] 已加载程序自带模型目录(%1 条): %2").arg(bundled->size()).arg(path);
            return;
        }
        releaseCatalogTreeSharedAsync(bundled);   // 已有更鲜数据：worker 里释放
    });
    watcher->setFuture(QtConcurrent::run([path]() -> QSharedPointer<QJsonArray> {
        auto out = QSharedPointer<QJsonArray>::create();
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return out;
        const auto doc = QJsonDocument::fromJson(f.readAll());
        if (!doc.isObject()) return out;
        *out = parseCatalogRoot(doc.object());
        return out;
    }));
}

void AIConfigManager::scheduleCatalogRetry()
{
    if (_catalogRetryCount < kCatalogMaxRetries) {
        const int delayMs = kCatalogRetryBaseMs * (1 << _catalogRetryCount++);
        QTimer::singleShot(delayMs, this, [this] { fetchModelsCatalog(); });
        return;
    }
    // 重试耗尽：回退上次成功的本地缓存，仍无则用程序自带 api.json 快照，
    // 并通知上层用兜底目录重新计算当前模型 limits。
    _catalogRetryCount = 0;
    if (_catalogModels.isEmpty())
        loadCatalogCache();
    if (_catalogModels.isEmpty())
        loadBundledCatalog();
    if (!_catalogModels.isEmpty()) {
        qWarning().noquote() << QStringLiteral("[AIConfig] 网络不可达，使用本地模型目录(%1 条)").arg(_catalogModels.size());
        Q_EMIT modelsCatalogUpdated(_catalogModels);
    }
}

// ═══════════════════════════════════════════════════════════
// 模型限制解析（来自 model 条目中的 limit 字段，或目录回退）
// ═══════════════════════════════════════════════════════════

void AIConfigManager::applyModelLimits(const QJsonObject& modelObj)
{
    int ctx = _modelContextLimit, out = _modelOutputLimit;
    resolveModelLimits(modelObj, _catalogModels, ctx, out);
    _modelContextLimit = ctx;
    _modelOutputLimit  = out;
}

void AIConfigManager::resolveModelLimits(const QJsonObject& modelObj,
                                          const QJsonArray& catalogModels,
                                          int& outContextLimit, int& outOutputLimit)
{
    // 「上下文 Max = 默认」：模型条目显式选了默认档就直接定值，不再走 limit/目录回退
    if (modelObj[QStringLiteral("contextMax")].toString() == QStringLiteral("default")) {
        outContextLimit = kContextMaxContext;
        outOutputLimit = kContextMaxOutput;
        return;
    }

    // 先落兜底默认（200k 上下文 + 32k 输出）：模型条目与目录都未提供限制时
    // 使用默认值，而不是沿用上一个模型的旧值——否则新增模型会"继承"切换前
    // 模型的限制，表现为配置不生效。
    outContextLimit = kDefaultContextLimit;
    outOutputLimit = kDefaultOutputLimit;

    // context/output 两项独立解析：模型条目 limit → 目录回退（按 model ID）。
    // 条目 limit 只写了其中一项时，另一项仍走目录回退（旧实现此处直接 return，
    // 缺失项永远拿不到目录值）；非法值（<=0）视为未提供。
    bool haveCtx = false, haveOut = false;
    auto applyLimit = [&haveCtx, &haveOut, &outContextLimit, &outOutputLimit](const QJsonObject& limit) {
        if (!haveCtx) {
            const int v = limit[QStringLiteral("context")].toInt(0);
            if (v > 0) { outContextLimit = v; haveCtx = true; }
        }
        if (!haveOut) {
            const int v = limit[QStringLiteral("output")].toInt(0);
            if (v > 0) { outOutputLimit = v; haveOut = true; }
        }
    };

    // 1. Per-model limit from the model entry's "limit" object
    applyLimit(modelObj[QStringLiteral("limit")].toObject());

    // 2. Fallback: 在目录中查找相同 model ID 的 limit（只填补仍缺的项）
    if (!haveCtx || !haveOut) {
        QString modelId = modelObj[QStringLiteral("model")].toString();
        if (!modelId.isEmpty()) {
            for (const auto& cv : catalogModels) {
                QJsonObject co = cv.toObject();
                if (co[QStringLiteral("model")].toString() == modelId) {
                    applyLimit(co[QStringLiteral("limit")].toObject());
                    break;
                }
            }
        }
    }
}

QString AIConfigManager::resolveThinkingMode(const QJsonObject& modelObj) const
{
    // 支持列表：模型条目自带 thinkingModes → 目录按 model ID 回退（与 limit 回退同模式）
    QJsonArray modes = modelObj[QStringLiteral("thinkingModes")].toArray();
    if (modes.isEmpty()) {
        const QString modelId = modelObj[QStringLiteral("model")].toString();
        for (const auto& cv : _catalogModels) {
            const QJsonObject co = cv.toObject();
            if (co[QStringLiteral("model")].toString() == modelId) {
                modes = co[QStringLiteral("thinkingModes")].toArray();
                break;
            }
        }
    }
    if (modes.isEmpty())
        return QString();  // 目录无信息：保持原默认，不强行改写

    QStringList supported;
    for (const auto& m : modes)
        supported << m.toString();
    // 当前值仍被支持则不动（用户可选）；不被支持（包括 off 不在列表内的
    // reasoning-only 模型）→ 落到支持列表中强度最高的档，防止非法值导致请求 400。
    if (supported.contains(_aiThinkingMode))
        return QString();
    QString best;
    int bestRank = -2;
    for (const QString& s : supported) {
        const int r = thinkingModeRank(s);
        if (r > bestRank) { bestRank = r; best = s; }
    }
    return best;
}

QString AIConfigManager::auxRequestThinkingMode(const QString& modelId) const
{
    // 支持列表：用户条目自带 thinkingModes → 目录按 model ID 回退
    QJsonArray modes;
    for (const auto& mv : _models) {
        const QJsonObject mo = mv.toObject();
        if (mo[QStringLiteral("model")].toString() == modelId) {
            modes = mo[QStringLiteral("thinkingModes")].toArray();
            break;
        }
    }
    if (modes.isEmpty()) {
        for (const auto& cv : _catalogModels) {
            const QJsonObject co = cv.toObject();
            if (co[QStringLiteral("model")].toString() == modelId) {
                modes = co[QStringLiteral("thinkingModes")].toArray();
                break;
            }
        }
    }
    if (!modes.isEmpty()) {
        QStringList supported;
        for (const auto& m : modes)
            supported << m.toString();
        if (!supported.contains(QLatin1String("off"))) {
            // 强制思考模型（off 不在支持列表）：用强度最低的合法档，省 token 且防截断
            QString best;
            int bestRank = 1 << 30;
            for (const QString& s : supported) {
                const int r = thinkingModeRank(s);
                if (r >= 0 && r < bestRank) { bestRank = r; best = s; }
            }
            if (!best.isEmpty())
                return best;
        }
    }
    return QStringLiteral("off");
}

// ═══════════════════════════════════════════════════════════
// syncModelFromList：从 _models 列表中选择匹配当前 name/URL 的条目
// 只更新配置字段，不涉及 provider 选择（由调用方处理）
// ═══════════════════════════════════════════════════════════

// ═══════════════════════════════════════════════════════════
// 模型条目归一化 + 按显示名查找
// ═══════════════════════════════════════════════════════════

bool AIConfigManager::modelVision(const QString& modelName, bool defaultIfUnknown) const
{
    if (modelName.isEmpty()) return defaultIfUnknown;
    if (_visionIndexRevision != _modelsRevision) {
        // 目录铺底、用户配置覆盖：与旧「先扫 models()，未命中再扫 catalogModels()」
        // 的优先级一致；同名条目一律先到者优先（旧逻辑取的也是第一条命中）。
        QHash<QString, bool> idx;
        auto fill = [&idx](const QJsonArray& list, bool overwrite) {
            for (const auto& mv : list) {
                const QJsonObject mo = mv.toObject();
                const QJsonValue v = mo.value(QStringLiteral("vision"));
                if (!v.isBool()) continue;
                const bool vis = v.toBool();
                const QString names[2] = {mo.value(QStringLiteral("name")).toString(),
                                          mo.value(QStringLiteral("model")).toString()};
                for (const QString& key : names) {
                    if (key.isEmpty()) continue;
                    if (overwrite || !idx.contains(key)) idx.insert(key, vis);
                }
            }
        };
        fill(_catalogModels, false);
        fill(_models, true);
        _visionIndex = idx;
        _visionIndexRevision = _modelsRevision;
    }
    const auto it = _visionIndex.constFind(modelName);
    return it == _visionIndex.constEnd() ? defaultIfUnknown : it.value();
}

QJsonArray AIConfigManager::normalizedModels(const QJsonArray& models)
{
    // 需要去空白的字符串字段：model ID 与 key 最致命（400 未知模型 / 401 鉴权失败），
    // name 与 url 影响按名匹配与 URL 规范化，type 影响 provider 选择。
    static const char* const kStrKeys[] = {"name", "model", "url", "key", "type"};

    QJsonArray out;
    for (const auto& mv : models) {
        if (!mv.isObject()) {   // 非对象条目原样保留，不改变既有数据形状
            out.append(mv);
            continue;
        }
        QJsonObject mo = mv.toObject();
        for (const char* k : kStrKeys) {
            const QString key = QString::fromLatin1(k);
            const QJsonValue v = mo.value(key);
            if (!v.isString()) continue;
            const QString raw = v.toString();
            const QString trimmed = raw.trimmed();
            if (trimmed != raw)
                mo.insert(key, trimmed);
        }
        // 思考档位名会原样发往网关，同样不能带空白
        const QJsonArray modes = mo.value(QStringLiteral("thinkingModes")).toArray();
        if (!modes.isEmpty()) {
            QJsonArray cleanModes;
            bool dirty = false;
            for (const auto& m : modes) {
                const QString raw = m.toString();
                const QString trimmed = raw.trimmed();
                if (trimmed != raw) dirty = true;
                cleanModes.append(trimmed);
            }
            if (dirty)
                mo.insert(QStringLiteral("thinkingModes"), cleanModes);
        }
        // 自定义请求头（OpenCode Go 等网关要求）：头名/值同样去空白，空名/空值的
        // 条目直接丢弃——空头名会让 setRawHeader 写出非法请求行，空值等于告诉服务器
        // "这个头存在但没有值"，两者都会把可用的配置变成 400。
        const QJsonObject headers = mo.value(QStringLiteral("headers")).toObject();
        if (!headers.isEmpty()) {
            QJsonObject cleanHeaders;
            bool dirty = false;
            for (auto it = headers.constBegin(); it != headers.constEnd(); ++it) {
                const QString name = it.key().trimmed();
                QString value = it.value().toString();
                const QString trimmedValue = value.trimmed();
                if (name.isEmpty() || trimmedValue.isEmpty()) { dirty = true; continue; }
                if (name != it.key() || trimmedValue != value) dirty = true;
                cleanHeaders.insert(name, trimmedValue);
            }
            if (dirty)
                mo.insert(QStringLiteral("headers"), cleanHeaders);
        }
        out.append(mo);
    }
    return out;
}

QJsonObject AIConfigManager::normalizedAgentModels(const QJsonObject& agentRefs)
{
    QJsonObject out;
    for (auto it = agentRefs.constBegin(); it != agentRefs.constEnd(); ++it) {
        const QJsonValue v = it.value();
        if (!v.isString()) {    // 非字符串值原样保留
            out.insert(it.key(), v);
            continue;
        }
        const QString raw = v.toString();
        out.insert(it.key(), raw.trimmed());
    }
    return out;
}

QJsonObject AIConfigManager::findModelByName(const QJsonArray& models, const QString& name)
{
    const QString key = name.trimmed();
    if (key.isEmpty()) return QJsonObject();
    for (const auto& mv : models) {
        const QJsonObject mo = mv.toObject();
        if (mo.value(QStringLiteral("name")).toString().trimmed() == key)
            return mo;
    }
    return QJsonObject();
}

void AIConfigManager::syncModelFromList()
{
    if (_models.isEmpty()) return;

    QString nameKey = _aiModelName;
    if (nameKey.isEmpty()) nameKey = _aiModelStr;

    QString normCurrentUrl = _aiUrlStr.trimmed();
    if (normCurrentUrl.endsWith(QLatin1Char('/'))) normCurrentUrl.chop(1);

    for (const auto& mv : _models) {
        auto mo = mv.toObject();
        if (mo[QStringLiteral("name")].toString() != nameKey) continue;

        QString mUrl = mo[QStringLiteral("url")].toString().trimmed();
        if (mUrl.endsWith(QLatin1Char('/'))) mUrl.chop(1);

        if (mUrl == normCurrentUrl) {
            // 精确匹配（name + URL 都一致）
            _aiModelName = mo[QStringLiteral("name")].toString();
            _aiModelStr  = mo[QStringLiteral("model")].toString();
            _aiUrlStr    = mo[QStringLiteral("url")].toString();
            _aiKeyStr    = mo[QStringLiteral("key")].toString();
            _aiApiType   = mo[QStringLiteral("type")].toString();
            applyModelLimits(mo);
            const QString tm = resolveThinkingMode(mo);
            if (!tm.isEmpty()) _aiThinkingMode = tm;
            Q_EMIT modelChanged(_aiModelStr);
            Q_EMIT modelsListChanged(_models);
            return;
        }
    }

    // 没有 URL 匹配时回退：只按 name 匹配
    for (const auto& mv : _models) {
        auto mo = mv.toObject();
        if (mo[QStringLiteral("name")].toString() != nameKey) continue;

        _aiModelName = mo[QStringLiteral("name")].toString();
        _aiModelStr  = mo[QStringLiteral("model")].toString();
        _aiUrlStr    = mo[QStringLiteral("url")].toString();
        _aiKeyStr    = mo[QStringLiteral("key")].toString();
        _aiApiType   = mo[QStringLiteral("type")].toString();
        applyModelLimits(mo);
        const QString tm = resolveThinkingMode(mo);
        if (!tm.isEmpty()) _aiThinkingMode = tm;
        Q_EMIT modelChanged(_aiModelStr);
        Q_EMIT modelsListChanged(_models);
        return;
    }
}
