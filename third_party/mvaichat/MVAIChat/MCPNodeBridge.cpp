#include "MCPNodeBridge.h"
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QStandardPaths>
#include <QEventLoop>
#include <QTimer>
#include <QDeadlineTimer>
#include <memory>

MCPNodeBridge::MCPNodeBridge(QObject* parent)
    : QObject(parent)
{
}

MCPNodeBridge::~MCPNodeBridge()
{
    stopSidecar();
}

QString MCPNodeBridge::sidecarPath() const
{
    // 侧车位于 exe 同级的 mcp-sidecar/ 目录下
    // 搜索顺序：mcp-sidecar.exe > bundle.cjs
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString sidecarDir = appDir + QStringLiteral("/mcp-sidecar");
    QStringList searchPaths = {
        sidecarDir + QStringLiteral("/mcp-sidecar.exe"),
        appDir + QStringLiteral("/mcp-sidecar.exe"),
        sidecarDir + QStringLiteral("/bundle.cjs"),
        appDir + QStringLiteral("/bundle.cjs"),
    };

    for (const auto& p : searchPaths) {
        if (QFileInfo::exists(p))
            return QFileInfo(p).absoluteFilePath();
    }
    return {};
}

bool MCPNodeBridge::startSidecar()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        return true; // 已运行
    }

    const QString sPath = sidecarPath();
    if (sPath.isEmpty()) {
        emit sidecarError(QStringLiteral("MCP sidecar not found"));
        return false;
    }

    const bool isExe = sPath.endsWith(QStringLiteral(".exe"), Qt::CaseInsensitive);

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::SeparateChannels);
    m_process->setWorkingDirectory(QFileInfo(sPath).absolutePath());

    connect(m_process, &QProcess::readyReadStandardOutput, this, &MCPNodeBridge::onStdoutReady);
    connect(m_process, &QProcess::readyReadStandardError, this, &MCPNodeBridge::onStderrReady);
    connect(m_process, &QProcess::errorOccurred, this, &MCPNodeBridge::onProcessError);
    connect(m_process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
            this, &MCPNodeBridge::onProcessFinished);

    if (isExe) {
        m_process->start(sPath, {});
    } else {
        // JS 文件：需要 node 来运行
        QString nodePath = QStringLiteral("node");
#ifdef Q_OS_WIN
        const QString nodeCandidates[] = {
            QStringLiteral("node"),
            QStringLiteral("node.exe"),
            QCoreApplication::applicationDirPath() + QStringLiteral("/node/node.exe"),
        };
        for (const auto& n : nodeCandidates) {
            const QString found = QStandardPaths::findExecutable(n);
            if (!found.isEmpty()) { nodePath = found; break; }
        }
#endif
        m_process->start(nodePath, { sPath });
    }

    if (!m_process->waitForStarted(5000)) {
        QString err = QStringLiteral("Failed to start MCP sidecar: ") + m_process->errorString();
        emit sidecarError(err);
        delete m_process;
        m_process = nullptr;
        return false;
    }

    return true;
}

void MCPNodeBridge::stopSidecar()
{
    if (!m_process) return;

    // 清理等待中的请求
    for (auto it = m_pendingRequests.begin(); it != m_pendingRequests.end(); ++it) {
        it->timeoutTimer->stop();
        delete it->timeoutTimer;
    }
    m_pendingRequests.clear();

    shutdown();
    if (m_process->state() != QProcess::NotRunning) {
        if (!m_process->waitForFinished(3000)) {
            m_process->kill();
            m_process->waitForFinished(2000);
        }
    }
    delete m_process;
    m_process = nullptr;
}

bool MCPNodeBridge::isRunning() const
{
    return m_process && m_process->state() == QProcess::Running;
}

void MCPNodeBridge::sendRaw(const QByteArray& jsonLine)
{
    if (!isRunning()) return;
    m_process->write(jsonLine + "\n");
    m_process->waitForBytesWritten(100);
}

void MCPNodeBridge::sendRequest(const QString& method, const QJsonObject& params,
                                ResponseCallback callback)
{
    if (!isRunning()) {
        if (callback) callback(false, QJsonValue(), QStringLiteral("Sidecar not running"));
        return;
    }

    int id = m_nextId++;
    QJsonObject req;
    req["id"] = id;
    req["method"] = method;
    req["params"] = params;

    if (callback) {
        auto* timer = new QTimer(this);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, this, [this, id]() {
            auto it = m_pendingRequests.find(id);
            if (it != m_pendingRequests.end()) {
                if (it->callback)
                    it->callback(false, QJsonValue(), QStringLiteral("Request timeout"));
                it->timeoutTimer->deleteLater();
                m_pendingRequests.erase(it);
            }
        });
        timer->start(30000);
        m_pendingRequests.insert(id, { callback, timer });
    }

    sendRaw(QJsonDocument(req).toJson(QJsonDocument::Compact));
}

void MCPNodeBridge::connectServer(const QString& name, const QJsonObject& config)
{
    QJsonObject params;
    params["name"] = name;
    params["config"] = config;
    sendRequest(QStringLiteral("connect"), params);
}

void MCPNodeBridge::disconnectServer(const QString& name)
{
    QJsonObject params;
    params["name"] = name;
    sendRequest(QStringLiteral("disconnect"), params);
}

void MCPNodeBridge::queryStatus()
{
    sendRequest(QStringLiteral("status"), {});
}

void MCPNodeBridge::listTools()
{
    sendRequest(QStringLiteral("listTools"), {});
}

void MCPNodeBridge::callTool(const QString& clientName, const QString& toolName,
                             const QJsonObject& args)
{
    QJsonObject params;
    params["clientName"] = clientName;
    params["toolName"] = toolName;
    params["args"] = args;
    sendRequest(QStringLiteral("callTool"), params);
}

QJsonObject MCPNodeBridge::callToolSync(const QString& clientName, const QString& toolName,
                                         const QJsonObject& args, int timeoutMs)
{
    if (!isRunning()) {
        QJsonObject err;
        err["success"] = false;
        err["error"] = QStringLiteral("Sidecar not running");
        return err;
    }

    // 使用堆分配的共享状态，避免栈变量在回调中悬挂
    struct SyncState {
        QJsonObject result;
        bool responded = false;
    };
    auto state = std::make_shared<SyncState>();

    QJsonObject params;
    params["clientName"] = clientName;
    params["toolName"] = toolName;
    params["args"] = args;

    const int reqId = m_nextId++;

    QJsonObject req;
    req["id"] = reqId;
    req["method"] = QStringLiteral("callTool");
    req["params"] = params;

    QEventLoop loop;
    auto* timer = new QTimer(this);
    timer->setSingleShot(true);

    // 超时处理（只标记，不清理；外层统一清理）
    connect(timer, &QTimer::timeout, &loop, [this, reqId, state]() {
        if (state->responded) return;
        state->responded = true;
        state->result["success"] = false;
        state->result["error"] = QStringLiteral("MCP tool call timed out");
        state->result["timedOut"] = true;
    });
    timer->start(timeoutMs);

    // 响应回调
    auto callback = [this, reqId, state, timer](bool success, const QJsonValue& res, const QString& error) {
        if (state->responded) return;
        state->responded = true;
        timer->stop();
        // 不在此处删除自身（防止 std::function 自销毁导致 UB），
        // 由外层的超时/完成路径清理
        if (success) {
            state->result["success"] = true;
            state->result["result"] = res;
        } else {
            state->result["success"] = false;
            state->result["error"] = error;
        }
    };

    m_pendingRequests.insert(reqId, { callback, timer });

    sendRaw(QJsonDocument(req).toJson(QJsonDocument::Compact));

    // 等待侧车响应，最多 timeoutMs 毫秒。
    // ExcludeUserInputEvents：工具执行期 GUI 线程在此自旋，用户点击/键盘若被处理
    // 会重入会话状态（工具结果回来后状态错乱）；paint/网络照常处理，界面不僵死
    QDeadlineTimer deadline(timeoutMs, Qt::PreciseTimer);
    while (!state->responded && !deadline.hasExpired()) {
        loop.processEvents(QEventLoop::ExcludeUserInputEvents | QEventLoop::WaitForMoreEvents, 100);
    }

    // 清理 pending 条目（无论超时还是成功，都要清理）
    state->responded = true;
    auto it = m_pendingRequests.find(reqId);
    if (it != m_pendingRequests.end()) {
        it->timeoutTimer->stop();
        delete it->timeoutTimer;
        m_pendingRequests.erase(it);
    }
    // 确保超时时有错误信息
    if (!state->result.contains("success")) {
        state->result["success"] = false;
        state->result["error"] = QStringLiteral("MCP tool call timed out");
    }

    return state->result;
}

void MCPNodeBridge::shutdown()
{
    sendRequest(QStringLiteral("shutdown"), {}, nullptr);
}

// ─── Stdin/Stdout 处理 ────────────────────────────────────────────────

void MCPNodeBridge::onStdoutReady()
{
    m_readBuffer += m_process->readAllStandardOutput();
    while (true) {
        int idx = m_readBuffer.indexOf('\n');
        if (idx < 0) break;

        QByteArray line = m_readBuffer.left(idx).trimmed();
        m_readBuffer.remove(0, idx + 1);
        if (line.isEmpty()) continue;

        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(line, &err);
        if (err.error != QJsonParseError::NoError) {
            emit sidecarLog(QStringLiteral("Sidecar JSON parse error: ") + err.errorString());
            continue;
        }

        const QJsonObject msg = doc.object();
        if (msg.contains("method")) {
            // Notification（不含 id）或 Response（含 id）
            if (!msg.contains("id"))
                handleNotification(msg);
            else
                handleResponse(msg);
        } else if (msg.contains("id")) {
            handleResponse(msg);
        }
    }
}

void MCPNodeBridge::onStderrReady()
{
    QByteArray err = m_process->readAllStandardError();
    if (!err.isEmpty())
        emit sidecarLog(QStringLiteral("[sidecar] ") + QString::fromUtf8(err.trimmed()));
}

void MCPNodeBridge::onProcessError(QProcess::ProcessError error)
{
    Q_UNUSED(error)
    emit sidecarError(m_process ? m_process->errorString() : QStringLiteral("Unknown process error"));
}

void MCPNodeBridge::onProcessFinished(int exitCode, QProcess::ExitStatus status)
{
    Q_UNUSED(exitCode)
    Q_UNUSED(status)
    emit sidecarStopped();
}

void MCPNodeBridge::handleNotification(const QJsonObject& msg)
{
    const QString method = msg["method"].toString();
    const QJsonObject params = msg["params"].toObject();

    if (method == "ready") {
        emit sidecarReady(static_cast<quint64>(params["pid"].toInt()));
    } else if (method == "statusChanged") {
        const QString name = params["name"].toString();
        emit serverStatusChanged(name, params["status"].toObject());
    } else if (method == "toolsChanged") {
        emit serverToolsChanged(params["name"].toString());
    } else if (method == "authUrl") {
        const QString name = params["name"].toString();
        const QString url = params["url"].toString();
        const QString state = params["state"].toString();
        emit authUrlReceived(name, url, state);
    } else if (method == "error") {
        emit sidecarLog(QStringLiteral("[sidecar error] ") + params["message"].toString());
    }
}

void MCPNodeBridge::handleResponse(const QJsonObject& msg)
{
    int id = msg["id"].toInt();
    auto it = m_pendingRequests.find(id);
    if (it == m_pendingRequests.end()) return;

    it->timeoutTimer->stop();
    delete it->timeoutTimer;

    if (it->callback) {
        if (msg.contains("error")) {
            const QJsonObject err = msg["error"].toObject();
            it->callback(false, QJsonValue(), err["message"].toString());
        } else {
            it->callback(true, msg["result"], QString());
        }
    }
    m_pendingRequests.erase(it);
}
