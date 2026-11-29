#include "MCPManager.h"
#include "BotRegistry.h"
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QPointer>
#include <QDebug>

MCPManager::MCPManager(QObject* parent)
    : QObject(parent)
{
    m_persistDir = resolvePersistPath();
    m_bridge = new MCPNodeBridge(this);

    connect(m_bridge, &MCPNodeBridge::sidecarReady, this, &MCPManager::onSidecarReady);
    connect(m_bridge, &MCPNodeBridge::serverStatusChanged, this, &MCPManager::onServerStatusChanged);
    connect(m_bridge, &MCPNodeBridge::serverToolsChanged, this, &MCPManager::onServerToolsChanged);
    connect(m_bridge, &MCPNodeBridge::authUrlReceived, this, &MCPManager::onAuthUrlReceived);
    connect(m_bridge, &MCPNodeBridge::sidecarError, this, &MCPManager::onSidecarError);
    connect(m_bridge, &MCPNodeBridge::sidecarStopped, this, &MCPManager::sidecarStopped);
}

MCPManager::~MCPManager()
{
    stopSidecar();
}

QString MCPManager::resolvePersistPath() const
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
    return base + QStringLiteral("/mcps");
}

// ── 侧车生命周期 ─────────────────────────────────────────────────────

bool MCPManager::startSidecar()
{
    if (m_bridge->isRunning()) return true;
    if (!m_bridge->startSidecar()) {
        emit sidecarError(QStringLiteral("Failed to start MCP sidecar"));
        return false;
    }
    return true;
}

void MCPManager::stopSidecar()
{
    m_bridge->stopSidecar();
}

bool MCPManager::isSidecarRunning() const
{
    return m_bridge->isRunning();
}

void MCPManager::onSidecarReady(quint64 pid)
{
    Q_UNUSED(pid)
    emit sidecarReady();
    // 同步所有启用的服务器连接
    syncServerConnections();
}

void MCPManager::onSidecarError(const QString& error)
{
    emit sidecarError(error);
}

// ── 服务器连接同步 ───────────────────────────────────────────────────

void MCPManager::syncServerConnections()
{
    if (!m_bridge->isRunning()) return;
    // 侧车启动时，连接所有已启用的服务器
    for (const auto& def : m_mcps) {
        if (def.enabled) {
            connectServer(def);
        }
    }
}

void MCPManager::connectServer(const MCPDef& def)
{
    if (!m_bridge->isRunning()) return;
    m_bridge->connectServer(def.name, def.toSidecarConfig());
}

void MCPManager::disconnectServer(const QString& name)
{
    if (!m_bridge->isRunning()) return;
    m_bridge->disconnectServer(name);
}

// ── 状态变更处理 ─────────────────────────────────────────────────────

void MCPManager::onServerStatusChanged(const QString& name, const QJsonObject& status)
{
    // 缓存状态
    QJsonObject allStatuses = m_cachedStatuses.value("statuses").toObject();
    allStatuses[name] = status;
    m_cachedStatuses["statuses"] = allStatuses;
    emit serverStatusChanged(name, status);
    // ponytail: 连接成功后主动拉取工具列表；否则仅当 server 主动发 tools/list_changed
    //   通知时才填充缓存，而多数 MCP server 连接后并不主动发，导致 getToolList() 恒为空
    if (status.value("status").toString() == "connected")
        onServerToolsChanged(name);
}

void MCPManager::onServerToolsChanged(const QString& name)
{
    // 工具列表发生变化，通过 bridge 异步获取并缓存
    if (!m_bridge || !m_bridge->isRunning()) return;
    const QString serverName = name;
    m_bridge->sendRequest(QStringLiteral("listTools"), {},
        [this, serverName](bool success, const QJsonValue& result, const QString&) {
            if (success && result.isObject()) {
                // 修复 BUG-7：只合并该 server 的工具条目，避免多 server 的
                // listTools 响应乱序到达时互相整表覆盖（另一个 server 的工具列表丢失）
                const QJsonObject incoming = result.toObject();
                if (incoming.contains(serverName)) {
                    QJsonObject merged = m_cachedTools;
                    merged[serverName] = incoming.value(serverName);
                    m_cachedTools = merged;
                }
            }
        });
    emit serverToolsChanged(name);
}

void MCPManager::onAuthUrlReceived(const QString& name, const QString& url, const QString& state)
{
    emit authUrlReceived(name, url, state);
}

// ── OAuth ────────────────────────────────────────────────────────────

void MCPManager::startOAuth(const QString& name)
{
    if (!m_bridge->isRunning()) return;
    // 重新触发 OAuth 流程：先断开再连接
    MCPDef def = findMCP(name);
    if (def.name.isEmpty()) return;
    disconnectServer(name);
    connectServer(def);
}

void MCPManager::finishOAuth(const QString& name, const QString& code, const QString& state)
{
    if (!m_bridge->isRunning()) return;
    QJsonObject params;
    params["name"] = name;
    params["code"] = code;
    params["state"] = state;
    m_bridge->sendRequest(QStringLiteral("finishAuth"), params);
}

void MCPManager::removeOAuth(const QString& name)
{
    if (!m_bridge->isRunning()) return;
    QJsonObject params;
    params["name"] = name;
    m_bridge->sendRequest(QStringLiteral("removeAuth"), params);
}

// ── 工具列表 ─────────────────────────────────────────────────────────

QJsonArray MCPManager::getToolList() const
{
    // m_cachedTools 结构: { "<serverName>": [ {client, name, description, inputSchema}, ... ] }
    // 转为 LLM tools 数组兼容格式 {name, description, parameters}
    QJsonArray out;
    for (auto it = m_cachedTools.constBegin(); it != m_cachedTools.constEnd(); ++it) {
        const QString server = it.key();
        const QJsonArray tools = it.value().toArray();
        for (const auto& t : tools) {
            const QJsonObject obj = t.toObject();
            QJsonObject llm;
            // ponytail: 名字按 "<server>_<tool>" 拼接以匹配 executeMCPTool 的首个下划线分割；
            //   故 server 名不应含下划线，否则 clientName 会被切错
            llm["name"] = server + "_" + obj.value("name").toString();
            llm["description"] = obj.value("description").toString();
            llm["parameters"] = obj.value("inputSchema").toObject();
            out.append(llm);
        }
    }
    return out;
}

QStringList MCPManager::botMCPOverride(const QString& botId, bool* configured) const
{
    return BotRegistry::readBotCapabilityOverride(botId, QStringLiteral("mcps.json"), configured);
}

bool MCPManager::setBotMCPOverride(const QString& botId, const QStringList& servers)
{
    QStringList filtered;
    filtered.reserve(servers.size());
    for (const QString& name : servers) {
        if (name.isEmpty() || filtered.contains(name)) continue;
        if (!findMCP(name).isValid()) continue;   // 只接受已安装的 server 名
        filtered.append(name);
    }
    const bool ok = BotRegistry::writeBotCapabilityOverride(botId, QStringLiteral("mcps.json"), filtered);
    if (ok) Q_EMIT mcpListChanged();
    return ok;
}

bool MCPManager::clearBotMCPOverride(const QString& botId)
{
    const bool ok = BotRegistry::clearBotCapabilityOverride(botId, QStringLiteral("mcps.json"));
    if (ok) Q_EMIT mcpListChanged();
    return ok;
}

QJsonObject MCPManager::botMCPOverrideJson(const QString& botId) const
{
    bool configured = false;
    const QStringList enabled = botMCPOverride(botId, &configured);
    QJsonObject o;
    o[QStringLiteral("configured")] = configured;
    o[QStringLiteral("enabled")] = QJsonArray::fromStringList(enabled);
    return o;
}

bool MCPManager::setBotMCPOverrideJson(const QString& botId, const QStringList& servers)
{
    return setBotMCPOverride(botId, servers);
}

bool MCPManager::clearBotMCPOverrideJson(const QString& botId)
{
    return clearBotMCPOverride(botId);
}

QJsonArray MCPManager::getToolList(const QString& botId) const
{
    bool configured = false;
    const QStringList allow = botMCPOverride(botId, &configured);
    if (!configured) return getToolList();

    QJsonArray out;
    for (auto it = m_cachedTools.constBegin(); it != m_cachedTools.constEnd(); ++it) {
        const QString server = it.key();
        if (!allow.contains(server)) continue;
        const QJsonArray tools = it.value().toArray();
        for (const auto& t : tools) {
            const QJsonObject obj = t.toObject();
            QJsonObject llm;
            llm["name"] = server + "_" + obj.value("name").toString();
            llm["description"] = obj.value("description").toString();
            llm["parameters"] = obj.value("inputSchema").toObject();
            out.append(llm);
        }
    }
    return out;
}

QJsonObject MCPManager::getMCPServerStatus(const QString& name) const
{
    const QJsonObject allStatuses = m_cachedStatuses.value("statuses").toObject();
    return allStatuses.value(name).toObject();
}

bool MCPManager::isLocalStdioServer(const QString& name) const
{
    // local/stdio 的 server 会在**本机**拉起一个子进程（等价于执行本地代码），
    // 与 remote(http/sse) 只发包不同 —— 两者在权限上必须分开对待（Phase 3 §5）。
    const MCPDef def = findMCP(name);
    if (def.name.isEmpty())
        return false;
    const bool localTransport =
        def.type.compare(QStringLiteral("local"), Qt::CaseInsensitive) == 0
        || def.transport.compare(QStringLiteral("stdio"), Qt::CaseInsensitive) == 0;
    return localTransport && !def.command.trimmed().isEmpty();
}

QJsonObject MCPManager::callMCPTool(const QString& clientName, const QString& toolName,
                                      const QJsonObject& args)
{
    if (!m_bridge || !m_bridge->isRunning()) {
        QJsonObject err;
        err["success"] = false;
        err["error"] = QStringLiteral("MCP sidecar not running");
        return err;
    }
    return m_bridge->callToolSync(clientName, toolName, args);
}

void MCPManager::callMCPToolAsync(const QString& requestId, const QString& clientName,
                                  const QString& toolName, const QJsonObject& args)
{
    // 结果统一经信号回传：调用方（工具执行器）不再在调用线程上等
    QPointer<MCPManager> guard(this);
    auto finish = [guard, requestId](const QJsonObject& result) {
        if (!guard) return;
        Q_EMIT guard->mcpToolCallFinished(requestId, result);
    };

    if (!m_bridge || !m_bridge->isRunning()) {
        QJsonObject err;
        err["success"] = false;
        err["error"] = QStringLiteral("MCP sidecar not running");
        finish(err);
        return;
    }

    QJsonObject params;
    params["clientName"] = clientName;
    params["toolName"] = toolName;
    params["args"] = args;

    // sendRequest 的回调在桥线程（= 本对象所在线程）触发：请求发出后立刻返回，
    // 由侧车响应或 sendRequest 内部的 30s 超时定时器收尾（超时会带 error 回调）。
    m_bridge->sendRequest(QStringLiteral("callTool"), params,
        [guard, requestId](bool success, const QJsonValue& res, const QString& error) {
            if (!guard) return;
            QJsonObject out;
            out["success"] = success;
            if (success) out["result"] = res;
            else out["error"] = error;
            Q_EMIT guard->mcpToolCallFinished(requestId, out);
        });
}

// ── 配置管理 ─────────────────────────────────────────────────────────

bool MCPManager::addOrUpdate(const MCPDef& def, QString& errorOut)
{
    int existIdx = -1;
    for (int i = 0; i < m_mcps.size(); ++i) {
        if (m_mcps[i].name == def.name) { existIdx = i; break; }
    }
    const bool isUpdate = (existIdx >= 0);
    if (!validateMCPDef(def, errorOut, isUpdate)) {
        emit mcpOperationFailed(errorOut);
        return false;
    }
    if (isUpdate) {
        // 如果配置变化，先断开旧连接
        if (m_mcps[existIdx].enabled)
            disconnectServer(def.name);
        m_mcps[existIdx] = def;
    } else {
        m_mcps.append(def);
    }
    persist();
    emit mcpAdded(def.name);
    emit mcpListChanged();

    // 如果启用，启动侧车并连接
    if (def.enabled) {
        if (startSidecar()) {
            connectServer(def);
        } else {
            errorOut = QStringLiteral("Failed to start MCP sidecar");
            return false;
        }
    }

    return true;
}

bool MCPManager::addOrUpdateSimple(const QJsonObject& defJson)
{
    bool ok = false;
    MCPDef def = MCPDef::fromJson(defJson, ok);
    if (!ok) {
        QString err = QStringLiteral("Invalid MCP definition: name/description/transport invalid");
        emit mcpOperationFailed(err);
        return false;
    }
    QString error;
    return addOrUpdate(def, error);
}

bool MCPManager::validateMCPDef(const MCPDef& def, QString& errorOut, bool isUpdate) const
{
    if (!def.isValid()) {
        errorOut = QStringLiteral("MCP validation failed: name/description/transport/command/url invalid");
        return false;
    }
    if (!isUpdate && m_reservedNames.contains(def.name)) {
        errorOut = QStringLiteral("Name conflict with reserved name (agent/skill): '") + def.name + QStringLiteral("'");
        return false;
    }
    return true;
}

bool MCPManager::remove(const QString& name)
{
    for (int i = 0; i < m_mcps.size(); ++i) {
        if (m_mcps[i].name == name) {
            disconnectServer(name);
            m_mcps.removeAt(i);
            persist();
            emit mcpRemoved(name);
            emit mcpListChanged();
            return true;
        }
    }
    return false;
}

bool MCPManager::setEnabled(const QString& name, bool enabled)
{
    for (auto& m : m_mcps) {
        if (m.name == name) {
            m.enabled = enabled;
            persist();
            if (enabled) {
                if (!startSidecar()) {
                    emit mcpOperationFailed(QStringLiteral("Failed to start MCP sidecar"));
                    return false;
                }
                connectServer(m);
            } else {
                disconnectServer(name);
            }
            emit mcpEnabledChanged(name, enabled);
            emit mcpListChanged();
            return true;
        }
    }
    return false;
}

QList<MCPDef> MCPManager::installedMCPs() const
{
    return m_mcps;
}

QJsonArray MCPManager::installedMCPsJson() const
{
    QJsonArray arr;
    for (const auto& m : m_mcps) arr.append(m.toJson());
    return arr;
}

QList<MCPDef> MCPManager::enabledMCPs() const
{
    QList<MCPDef> result;
    for (const auto& m : m_mcps) if (m.enabled) result.append(m);
    return result;
}

QStringList MCPManager::enabledMCPNames() const
{
    QStringList names;
    for (const auto& m : m_mcps) if (m.enabled) names.append(m.name);
    return names;
}

MCPDef MCPManager::findMCP(const QString& name) const
{
    for (const auto& m : m_mcps) if (m.name == name) return m;
    return MCPDef();
}

bool MCPManager::isNameConflict(const QString& name) const
{
    for (const auto& m : m_mcps) if (m.name == name) return true;
    if (m_reservedNames.contains(name)) return true;
    return false;
}

void MCPManager::setReservedNames(const QStringList& names)
{
    m_reservedNames = names;
}

void MCPManager::loadPersisted()
{
    m_mcps.clear();
    bool hasEnabled = false;
    QString path = m_persistDir + QStringLiteral("/mcps.json");
    QFile f(path);
    if (!f.exists()) return;
    if (!f.open(QIODevice::ReadOnly)) return;

    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError) return;

    const QJsonArray arr = doc.array();
    for (const auto& v : arr) {
        bool ok = false;
        MCPDef def = MCPDef::fromJson(v.toObject(), ok);
        if (ok) {
            m_mcps.append(def);
            if (def.enabled) {
                hasEnabled = true;
            }
        }
    }

    // 有已启用的服务器时启动侧车并连接
    // 此处不能依赖 onSidecarReady 信号（事件循环可能尚未运行）
    if (hasEnabled && startSidecar()) {
        for (const auto& def : m_mcps) {
            if (def.enabled) {
                connectServer(def);
            }
        }
    }
}

void MCPManager::persist()
{
    QJsonArray arr;
    for (const auto& m : m_mcps) arr.append(m.toJson());
    QDir().mkpath(m_persistDir);
    QString path = m_persistDir + QStringLiteral("/mcps.json");
    atomicWrite(path, QJsonDocument(arr));
}

void MCPManager::atomicWrite(const QString& path, const QJsonDocument& doc)
{
    QString tmp = path + QStringLiteral(".tmp");
    QFile f(tmp);
    if (!f.open(QIODevice::WriteOnly)) return;
    f.write(doc.toJson(QJsonDocument::Indented));
    f.close();
    QFile::remove(path);
    if (!QFile::rename(tmp, path)) QFile::remove(tmp);  // rename 失败时清掉 .tmp 残留
}
