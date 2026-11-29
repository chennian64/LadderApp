#ifndef MCPMANAGER_H
#define MCPMANAGER_H

#include <QObject>
#include <QList>
#include <QString>
#include <QJsonArray>
#include <QJsonObject>
#include "MCPDef.h"
#include "MCPNodeBridge.h"
#include "MVAIChat_global.h"

// MCPManager：管理已配置的 MCP（Model Context Protocol）服务器列表。
// 通过 MCPNodeBridge 与 Node.js 侧车进程通信，实现完整的 MCP 客户端。
// 负责：
//   - 配置的增删改查、启用/禁用、JSON 持久化
//   - 通过侧车进程启动/停止 MCP 客户端连接
//   - 转发服务器状态变更给前端
//   - OAuth 授权流程管理
class MVAICHAT_EXPORT MCPManager : public QObject {
    Q_OBJECT
public:
    explicit MCPManager(QObject* parent = nullptr);
    ~MCPManager() override;

    // ── 配置管理 ─────────────────────────────────────────────────────
    bool addOrUpdate(const MCPDef& def, QString& errorOut);
    Q_INVOKABLE bool addOrUpdateSimple(const QJsonObject& defJson);
    Q_INVOKABLE bool remove(const QString& name);
    Q_INVOKABLE bool setEnabled(const QString& name, bool enabled);

    QList<MCPDef> installedMCPs() const;
    Q_INVOKABLE QJsonArray installedMCPsJson() const;
    QList<MCPDef> enabledMCPs() const;
    QStringList enabledMCPNames() const;
    MCPDef findMCP(const QString& name) const;
    bool isNameConflict(const QString& name) const;

    void loadPersisted();
    void persist();
    void setReservedNames(const QStringList& names);

    // ── 侧车生命周期 ─────────────────────────────────────────────────
    bool startSidecar();
    void stopSidecar();
    bool isSidecarRunning() const;

    // ── OAuth 授权 ───────────────────────────────────────────────────
    Q_INVOKABLE void startOAuth(const QString& name);
    Q_INVOKABLE void finishOAuth(const QString& name, const QString& code, const QString& state);
    Q_INVOKABLE void removeOAuth(const QString& name);

    // ── 工具列表 ─────────────────────────────────────────────────────
    QJsonArray getToolList() const;
    /// Per-bot 过滤版（Phase 3 §5）：有覆盖表（<userDataRoot>/bots/<id>/mcps.json，
    /// 按 server 名）时只出表里 server 的工具，无覆盖表回落全局。空 botId = 不过滤。
    QJsonArray getToolList(const QString& botId) const;
    /// 读覆盖表：configured=false → 该 bot 未配置（跟随全局）。返回 server 名列表。
    QStringList botMCPOverride(const QString& botId, bool* configured = nullptr) const;
    /// 写覆盖表（只接受已安装的 server 名）。空列表 = 显式全关。
    bool setBotMCPOverride(const QString& botId, const QStringList& servers);
    /// 删除覆盖表 → 回到跟随全局。
    bool clearBotMCPOverride(const QString& botId);
    /// QWebChannel 桥接形式：{"configured":bool, "enabled":["server1",...]}。
    Q_INVOKABLE QJsonObject botMCPOverrideJson(const QString& botId) const;
    Q_INVOKABLE bool setBotMCPOverrideJson(const QString& botId, const QStringList& servers);
    Q_INVOKABLE bool clearBotMCPOverrideJson(const QString& botId);
    Q_INVOKABLE QJsonObject getMCPServerStatus(const QString& name) const;
    /// True when this server runs a child process on **this** machine (type=local / transport=stdio
    /// with a command). Drives the first-run approval for local MCP execution (Phase 3 §5):
    /// remote http/sse servers only send requests, so they are not gated.
    Q_INVOKABLE bool isLocalStdioServer(const QString& name) const;
    Q_INVOKABLE QJsonObject callMCPTool(const QString& clientName, const QString& toolName, const QJsonObject& args);
    /// callMCPTool 的异步版：请求发出即返回，结果以 mcpToolCallFinished 回传。
    ///
    /// callMCPTool 底层是 MCPNodeBridge::callToolSync —— 它在**调用线程**上开嵌套事件
    /// 循环等侧车响应。工具执行器是在 GUI 线程派发的，于是"侧车跑多久，界面就多久收不到
    /// 输入"（实测一次 MCP 工具调用可占住主线程数百 ms 起，超时上限 30s）。工具执行器
    /// 改走本接口后，等待发生在桥线程的事件循环里，GUI 线程只收一次完成回调。
    Q_INVOKABLE void callMCPToolAsync(const QString& requestId, const QString& clientName,
                                      const QString& toolName, const QJsonObject& args);

signals:
    void mcpAdded(const QString& name);
    void mcpRemoved(const QString& name);
    void mcpEnabledChanged(const QString& name, bool enabled);
    void mcpListChanged();
    void mcpOperationFailed(const QString& error);

    // 侧车相关信号
    void sidecarReady();
    void sidecarError(const QString& error);
    void sidecarStopped();
    void serverStatusChanged(const QString& name, const QJsonObject& status);
    void serverToolsChanged(const QString& name);
    void authUrlReceived(const QString& name, const QString& url, const QString& state);

    /// callMCPToolAsync 的结果，字段与 callMCPTool 的返回值一致：
    /// {success:bool, result:any} 或 {success:false, error:string}
    void mcpToolCallFinished(const QString& requestId, const QJsonObject& result);

private slots:
    void onSidecarReady(quint64 pid);
    void onServerStatusChanged(const QString& name, const QJsonObject& status);
    void onServerToolsChanged(const QString& name);
    void onAuthUrlReceived(const QString& name, const QString& url, const QString& state);
    void onSidecarError(const QString& error);

private:
    void syncServerConnections();
    void connectServer(const MCPDef& def);
    void disconnectServer(const QString& name);

    QList<MCPDef> m_mcps;
    QString m_persistDir;
    QStringList m_reservedNames;
    MCPNodeBridge* m_bridge = nullptr;

    // 缓存从侧车获取的工具列表和服务器状态
    QJsonObject m_cachedTools;
    QJsonObject m_cachedStatuses;

    QString resolvePersistPath() const;
    bool validateMCPDef(const MCPDef& def, QString& errorOut, bool isUpdate) const;
    void atomicWrite(const QString& path, const QJsonDocument& doc);
};

#endif // MCPMANAGER_H
