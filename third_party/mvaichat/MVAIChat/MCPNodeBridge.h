#ifndef MCPNODEBRIDGE_H
#define MCPNODEBRIDGE_H

#include <QObject>
#include <QProcess>
#include <QJsonObject>
#include <QJsonArray>
#include <QHash>
#include <QTimer>
#include <functional>
#include "MVAIChat_global.h"

// MCPNodeBridge：管理 Node.js MCP 侧车进程的 IPC 通信。
// 通过 stdin/stdout 以 JSON-RPC 2.0（换行分隔）与侧车进程通信。
class MVAICHAT_EXPORT MCPNodeBridge : public QObject
{
    Q_OBJECT
public:
    explicit MCPNodeBridge(QObject* parent = nullptr);
    ~MCPNodeBridge() override;

    // ── 进程生命周期 ────────────────────────────────────────────────
    bool startSidecar();
    void stopSidecar();
    bool isRunning() const;

    // ── JSON-RPC 请求 ───────────────────────────────────────────────
    // 发送请求，通过回调异步获取结果
    using ResponseCallback = std::function<void(bool success, const QJsonValue& result, const QString& error)>;

    void sendRequest(const QString& method, const QJsonObject& params,
                     ResponseCallback callback = nullptr);

    // ── 便捷方法 ─────────────────────────────────────────────────────
    void connectServer(const QString& name, const QJsonObject& config);
    void disconnectServer(const QString& name);
    void queryStatus();
    void listTools();
    void callTool(const QString& clientName, const QString& toolName, const QJsonObject& args);

    // 同步调用：发送请求并等待响应（使用 QEventLoop）
    QJsonObject callToolSync(const QString& clientName, const QString& toolName, const QJsonObject& args, int timeoutMs = 30000);
    void shutdown();

signals:
    // 侧车进程就绪
    void sidecarReady(quint64 pid);
    void sidecarError(const QString& error);
    void sidecarStopped();

    // 状态变更通知（来自侧车推送）
    void serverStatusChanged(const QString& name, const QJsonObject& status);
    void serverToolsChanged(const QString& name);
    void authUrlReceived(const QString& name, const QString& url, const QString& state);
    void sidecarLog(const QString& message);

private slots:
    void onStdoutReady();
    void onStderrReady();
    void onProcessError(QProcess::ProcessError error);
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);

private:
    void sendRaw(const QByteArray& jsonLine);
    void handleNotification(const QJsonObject& msg);
    void handleResponse(const QJsonObject& msg);
    QString sidecarPath() const;

    QProcess* m_process = nullptr;
    int m_nextId = 1;
    QByteArray m_readBuffer;

    // 待处理的请求回调（ID -> callback）
    struct PendingRequest {
        ResponseCallback callback;
        QTimer* timeoutTimer;
    };
    QHash<int, PendingRequest> m_pendingRequests;
};

#endif // MCPNODEBRIDGE_H
