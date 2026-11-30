#pragma once
// 上位机侧 OPC UA 客户端：open62541 同步 API 跑在专用工作线程，
// 对外只暴露异步接口 —— 回调一律回到 GUI 线程，连接/读/写不阻塞界面。
//
// NodeId 文本形式与 LA1 GetMap 下发的一致："ns=<n>;s=<标识符>" / "ns=<n>;i=<数字>"。
// 值用 QVariant 承载：bool / qlonglong / qulonglong / double / QString；
// 浏览结果是 QVariantList，元素为 QVariantMap（nodeId/browseName/namespace...）。
#include <QObject>
#include <QPointer>
#include <QThread>
#include <QVariant>

#include <functional>
#include <map>

// 工作线程内的 OPC UA 载体（内部类，页面不要直接使用）
class OpcUaWorker : public QObject
{
    Q_OBJECT
public:
    explicit OpcUaWorker(QObject* parent = nullptr);
    ~OpcUaWorker() override;

public slots:
    void connectTo(const QString& endpoint, const QString& user = QString(),
                   const QString& pass = QString());
    void disconnectNow();
    void read(quint64 id, const QString& nodeId);
    void write(quint64 id, const QString& nodeId, const QVariant& value);
    void browse(quint64 id, const QString& nodeId);

signals:
    void connectResult(bool ok, const QString& err);
    void requestResult(quint64 id, bool ok, const QVariant& value,
                       const QString& err);
    void clientClosed();

private:
    void closeClient();
    void fail(quint64 id, const QString& err);

    void* m_client{nullptr}; // UA_Client*（头文件不引入 open62541）
    QString m_endpoint;
};

class OpcUaClient : public QObject
{
    Q_OBJECT
public:
    // 应答回调：成功/失败都会调用且只调一次（始终在 GUI 线程）
    using Reply = std::function<void(bool ok, const QVariant& value,
                                     const QString& err)>;

    explicit OpcUaClient(QObject* parent = nullptr);
    ~OpcUaClient() override;

    bool IsConnected() const { return m_connected; }
    const QString& Endpoint() const { return m_endpoint; }

    // 异步连接（结果走 connectionResult，失败时 err 为状态码名）；
    // user 非空时以 OPC UA UserNameIdentityToken 登录，空则匿名连接。
    void ConnectTo(const QString& endpoint, const QString& user = QString(),
                   const QString& pass = QString());
    void Disconnect();  // 主动断开：未决请求全部以失败收敛

    void Read(const QString& nodeId, Reply reply);
    void Write(const QString& nodeId, const QVariant& value, Reply reply);
    // 正向浏览：value 为 QVariantList<QVariantMap>；未连接时立即失败回调
    void Browse(const QString& nodeId, Reply reply);

signals:
    void connectionResult(bool ok, const QString& err);
    void disconnected();

private slots:
    void onConnectResult(bool ok, const QString& err);
    void onRequestResult(quint64 id, bool ok, const QVariant& value,
                         const QString& err);
    void onClientClosed();

private:
    void Submit(quint64 id, Reply reply);
    void FailAllPending(const QString& err);

    QPointer<OpcUaWorker> m_worker;   // QPointer：线程 finished->deleteLater 后自动置空
    QThread m_thread;
    std::map<quint64, Reply> m_pending;
    quint64 m_nextId{1};
    bool m_connected{false};
    bool m_connecting{false};
    QString m_endpoint;
};
