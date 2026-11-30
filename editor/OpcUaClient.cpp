// OPC UA 客户端实现：open62541 同步 API 在 OpcUaWorker 所属线程内执行，
// 结果经信号回到 GUI 线程再触发回调（Qt 自动连接跨线程即队列）。
#include "OpcUaClient.h"

#include "open62541.h"

namespace {

// open62541 状态码 -> 简短可读文本
QString StatusText(UA_StatusCode rc)
{
    return QObject::tr("OPC UA 错误：%1")
        .arg(QString::fromLatin1(UA_StatusCode_name(rc)));
}

// "ns=<n>;s=<串>" / "ns=<n>;i=<数>" -> UA_NodeId（与 GetMap 下发格式一致）
bool ParseNodeId(const QString& text, UA_NodeId* out)
{
    const QByteArray utf8 = text.toUtf8();
    UA_String s;
    s.length = static_cast<size_t>(utf8.size());
    s.data = reinterpret_cast<UA_Byte*>(const_cast<char*>(utf8.constData()));
    return UA_NodeId_parse(out, s) == UA_STATUSCODE_GOOD;
}

QString NodeIdText(const UA_NodeId& n)
{
    if (n.identifierType == UA_NODEIDTYPE_STRING)
        return QStringLiteral("ns=%1;s=%2")
            .arg(n.namespaceIndex)
            .arg(QString::fromUtf8(reinterpret_cast<const char*>(n.identifier.string.data),
                                   static_cast<int>(n.identifier.string.length)));
    if (n.identifierType == UA_NODEIDTYPE_NUMERIC)
        return QStringLiteral("ns=%1;i=%2").arg(n.namespaceIndex).arg(n.identifier.numeric);
    return QString();
}

// UA_Variant（标量）-> QVariant；不支持的类型返回空 QVariant
QVariant VariantToQ(const UA_Variant& v)
{
    if (v.type == nullptr || v.data == nullptr || UA_Variant_isScalar(&v) == false)
        return QVariant();
    const void* d = v.data;
    const UA_DataType* t = v.type;
    if (t == &UA_TYPES[UA_TYPES_BOOLEAN]) return QVariant(*(const UA_Boolean*)d != 0);
    if (t == &UA_TYPES[UA_TYPES_SBYTE]) return QVariant(qlonglong(*(const UA_SByte*)d));
    if (t == &UA_TYPES[UA_TYPES_BYTE]) return QVariant(qlonglong(*(const UA_Byte*)d));
    if (t == &UA_TYPES[UA_TYPES_INT16]) return QVariant(qlonglong(*(const UA_Int16*)d));
    if (t == &UA_TYPES[UA_TYPES_UINT16]) return QVariant(qlonglong(*(const UA_UInt16*)d));
    if (t == &UA_TYPES[UA_TYPES_INT32]) return QVariant(qlonglong(*(const UA_Int32*)d));
    if (t == &UA_TYPES[UA_TYPES_UINT32]) return QVariant(qlonglong(*(const UA_UInt32*)d));
    if (t == &UA_TYPES[UA_TYPES_INT64]) return QVariant(qlonglong(*(const UA_Int64*)d));
    if (t == &UA_TYPES[UA_TYPES_UINT64]) return QVariant(qulonglong(*(const UA_UInt64*)d));
    if (t == &UA_TYPES[UA_TYPES_FLOAT]) return QVariant(double(*(const UA_Float*)d));
    if (t == &UA_TYPES[UA_TYPES_DOUBLE]) return QVariant(*(const UA_Double*)d);
    if (t == &UA_TYPES[UA_TYPES_STRING]) {
        const UA_String* s = static_cast<const UA_String*>(d);
        return QVariant(QString::fromUtf8(
            reinterpret_cast<const char*>(s->data), static_cast<int>(s->length)));
    }
    return QVariant();
}

} // namespace

// ===========================================================================
// OpcUaWorker（工作线程内）
// ===========================================================================
OpcUaWorker::OpcUaWorker(QObject* parent) : QObject(parent) {}

OpcUaWorker::~OpcUaWorker() { closeClient(); }

void OpcUaWorker::closeClient()
{
    if (m_client == nullptr) return;
    auto* client = static_cast<UA_Client*>(m_client);
    UA_Client_disconnect(client);
    UA_Client_delete(client);
    m_client = nullptr;
}

void OpcUaWorker::fail(quint64 id, const QString& err)
{
    emit requestResult(id, false, QVariant(), err);
}

void OpcUaWorker::connectTo(const QString& endpoint, const QString& user,
                            const QString& pass)
{
    closeClient();
    auto* client = UA_Client_new();
    UA_ClientConfig* cfg = UA_Client_getConfig(client);
    UA_ClientConfig_setDefault(cfg);
    if (!user.isEmpty()) cfg->allowNonePolicyPassword = UA_TRUE;
    const QByteArray url = endpoint.toUtf8();
    UA_StatusCode rc = UA_STATUSCODE_GOOD;
    if (!user.isEmpty()) {
        const QByteArray u = user.toUtf8();
        const QByteArray p = pass.toUtf8();
        rc = UA_Client_connectUsername(client, url.constData(), u.constData(), p.constData());
    } else {
        rc = UA_Client_connect(client, reinterpret_cast<const char*>(url.constData()));
    }
    if (rc != UA_STATUSCODE_GOOD) {
        UA_Client_delete(client);
        emit connectResult(false,
                           QStringLiteral("%1：%2")
                               .arg(StatusText(rc), endpoint));
        return;
    }
    m_client = client;
    m_endpoint = endpoint;
    emit connectResult(true, endpoint);
}

void OpcUaWorker::disconnectNow()
{
    const bool had = m_client != nullptr;
    closeClient();
    if (had) emit clientClosed();
}

void OpcUaWorker::read(quint64 id, const QString& nodeId)
{
    auto* client = static_cast<UA_Client*>(m_client);
    if (client == nullptr) { fail(id, QObject::tr("未连接")); return; }
    UA_NodeId nid;
    if (!ParseNodeId(nodeId, &nid)) {
        fail(id, QObject::tr("NodeId 格式非法：%1").arg(nodeId));
        return;
    }
    UA_Variant v;
    UA_Variant_init(&v);
    const UA_StatusCode rc = UA_Client_readValueAttribute(client, nid, &v);
    QString err;
    QVariant out;
    if (rc != UA_STATUSCODE_GOOD) {
        err = StatusText(rc);
    } else if (UA_Variant_isScalar(&v)) {
        out = VariantToQ(v);
        if (!out.isValid()) err = QObject::tr("该节点类型暂不支持显示");
    } else {
        err = QObject::tr("暂不支持数组节点");
    }
    UA_Variant_clear(&v);
    UA_NodeId_clear(&nid);
    if (!err.isEmpty()) fail(id, err);
    else emit requestResult(id, true, out, QString());
}

void OpcUaWorker::write(quint64 id, const QString& nodeId, const QVariant& value)
{
    auto* client = static_cast<UA_Client*>(m_client);
    if (client == nullptr) { fail(id, QObject::tr("未连接")); return; }
    UA_NodeId nid;
    if (!ParseNodeId(nodeId, &nid)) {
        fail(id, QObject::tr("NodeId 格式非法：%1").arg(nodeId));
        return;
    }
    // 先读节点数据类型，按节点的 OPC UA 类型构造写入值（避免类型不匹配被拒）
    UA_NodeId dt;
    UA_NodeId_init(&dt);
    UA_StatusCode rc = UA_Client_readDataTypeAttribute(client, nid, &dt);
    QString err;
    UA_Variant v;
    UA_Variant_init(&v);
    if (rc != UA_STATUSCODE_GOOD) {
        err = StatusText(rc);
    } else if (dt.namespaceIndex != 0) {
        err = QObject::tr("非内置数据类型的节点不支持写入");
    } else {
        switch (dt.identifier.numeric) {
        case 1: { // Boolean
            const UA_Boolean b = value.toBool();
            UA_Variant_setScalarCopy(&v, &b, &UA_TYPES[UA_TYPES_BOOLEAN]);
            break;
        }
        case 2: { // SByte
            const UA_SByte x = static_cast<UA_SByte>(value.toLongLong());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_SBYTE]);
            break;
        }
        case 3: { // Byte
            const UA_Byte x = static_cast<UA_Byte>(value.toLongLong());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_BYTE]);
            break;
        }
        case 4: { // Int16
            const UA_Int16 x = static_cast<UA_Int16>(value.toLongLong());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_INT16]);
            break;
        }
        case 5: { // UInt16
            const UA_UInt16 x = static_cast<UA_UInt16>(value.toLongLong());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_UINT16]);
            break;
        }
        case 6: { // Int32
            const UA_Int32 x = static_cast<UA_Int32>(value.toLongLong());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_INT32]);
            break;
        }
        case 7: { // UInt32
            const UA_UInt32 x = static_cast<UA_UInt32>(value.toLongLong());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_UINT32]);
            break;
        }
        case 8: { // Int64
            const UA_Int64 x = static_cast<UA_Int64>(value.toLongLong());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_INT64]);
            break;
        }
        case 9: { // UInt64
            const UA_UInt64 x = static_cast<UA_UInt64>(value.toULongLong());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_UINT64]);
            break;
        }
        case 10: { // Float
            const UA_Float x = static_cast<UA_Float>(value.toDouble());
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_FLOAT]);
            break;
        }
        case 11: { // Double
            const UA_Double x = value.toDouble();
            UA_Variant_setScalarCopy(&v, &x, &UA_TYPES[UA_TYPES_DOUBLE]);
            break;
        }
        case 12: { // String
            const QByteArray utf8 = value.toString().toUtf8();
            UA_String s;
            s.length = static_cast<size_t>(utf8.size());
            s.data = reinterpret_cast<UA_Byte*>(const_cast<char*>(utf8.constData()));
            UA_Variant_setScalarCopy(&v, &s, &UA_TYPES[UA_TYPES_STRING]);
            break;
        }
        default:
            err = QObject::tr("该节点的数据类型不支持写入（ns0;i=%1）")
                      .arg(dt.identifier.numeric);
            break;
        }
        if (err.isEmpty()) {
            rc = UA_Client_writeValueAttribute(client, nid, &v);
            if (rc != UA_STATUSCODE_GOOD) err = StatusText(rc);
        }
    }
    UA_Variant_clear(&v);
    UA_NodeId_clear(&dt);
    UA_NodeId_clear(&nid);
    if (!err.isEmpty()) fail(id, err);
    else emit requestResult(id, true, QVariant(true), QString());
}

void OpcUaWorker::browse(quint64 id, const QString& nodeId)
{
    auto* client = static_cast<UA_Client*>(m_client);
    if (client == nullptr) { fail(id, QObject::tr("未连接")); return; }
    UA_NodeId nid;
    if (!ParseNodeId(nodeId, &nid)) {
        fail(id, QObject::tr("NodeId 格式非法：%1").arg(nodeId));
        return;
    }
    UA_BrowseDescription bd;
    UA_BrowseDescription_init(&bd);
    bd.nodeId = nid;
    bd.browseDirection = UA_BROWSEDIRECTION_FORWARD;
    bd.referenceTypeId = UA_NODEID_NUMERIC(0, UA_NS0ID_REFERENCES);
    bd.includeSubtypes = UA_TRUE;
    bd.nodeClassMask = 0;
    bd.resultMask = UA_BROWSERESULTMASK_ALL;
    UA_ViewDescription view;
    UA_ViewDescription_init(&view);
    UA_BrowseResult br = UA_Client_browse(client, &view, 100, &bd);
    QVariantList out;
    if (br.statusCode == UA_STATUSCODE_GOOD) {
        for (size_t i = 0; i < br.referencesSize; ++i) {
            const UA_ReferenceDescription& r = br.references[i];
            QVariantMap m;
            m[QStringLiteral("nodeId")] = NodeIdText(r.nodeId.nodeId);
            m[QStringLiteral("namespace")] = r.nodeId.nodeId.namespaceIndex;
            m[QStringLiteral("browseName")] =
                QString::fromUtf8(reinterpret_cast<const char*>(r.browseName.name.data),
                                  static_cast<int>(r.browseName.name.length));
            m[QStringLiteral("displayName")] =
                QString::fromUtf8(reinterpret_cast<const char*>(r.displayName.text.data),
                                  static_cast<int>(r.displayName.text.length));
            m[QStringLiteral("nodeClass")] = int(r.nodeClass);
            out.append(m);
        }
    }
    const UA_StatusCode brc = br.statusCode;
    UA_BrowseResult_clear(&br);
    UA_NodeId_clear(&nid);
    if (brc != UA_STATUSCODE_GOOD) {
        fail(id, StatusText(brc));
        return;
    }
    emit requestResult(id, true, out, QString());
}

// ===========================================================================
// OpcUaClient（GUI 线程）
// ===========================================================================
OpcUaClient::OpcUaClient(QObject* parent) : QObject(parent)
{
    m_worker = new OpcUaWorker();
    m_worker->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
    connect(m_worker, &OpcUaWorker::connectResult, this,
            &OpcUaClient::onConnectResult);
    connect(m_worker, &OpcUaWorker::requestResult, this,
            &OpcUaClient::onRequestResult);
    connect(m_worker, &OpcUaWorker::clientClosed, this, &OpcUaClient::onClientClosed);
    m_thread.start();
}

OpcUaClient::~OpcUaClient()
{
    if (m_thread.isRunning()) {
        // 排队让 worker 先关客户端再退线程。不用 BlockingQueuedConnection：
        // worker 可能正卡在一次长 UA 同步调用里，阻塞等待会把 GUI 线程一起
        // 拖到调用返回为止。QueuedConnection + 有界等待，最多让 GUI 卡 5 秒。
        QMetaObject::invokeMethod(
            m_worker, [w = m_worker] { w->disconnectNow(); },
            Qt::QueuedConnection);
        m_thread.quit();
        if (!m_thread.wait(5000)) {
            // 兜底：worker 卡死在同步调用里，宁可在退出时强杀也不拖死界面。
            m_thread.terminate();
            m_thread.wait(1000);
        }
    }
    // 正常停线程时 finished->deleteLater 已回收 worker（QPointer 变空）；
    // 线程从未启动或被 terminate 时 deleteLater 没人执行，这里直接删
    //（线程已停，无并发触碰；此时 closeClient 只兜底清残留客户端）。
    if (m_worker != nullptr) {
        delete m_worker;
        m_worker = nullptr;
    }
}

void OpcUaClient::ConnectTo(const QString& endpoint, const QString& user,
                            const QString& pass)
{
    m_endpoint = endpoint;
    m_connecting = true;
    QMetaObject::invokeMethod(
        m_worker,
        [w = m_worker, endpoint, user, pass] { w->connectTo(endpoint, user, pass); },
        Qt::QueuedConnection);
}

void OpcUaClient::Disconnect()
{
    QMetaObject::invokeMethod(
        m_worker, [w = m_worker] { w->disconnectNow(); }, Qt::QueuedConnection);
}

void OpcUaClient::Submit(quint64 id, Reply reply)
{
    m_pending[id] = std::move(reply);
}

void OpcUaClient::Read(const QString& nodeId, Reply reply)
{
    if (!m_connected || m_worker == nullptr) {
        if (reply) reply(false, QVariant(), QObject::tr("OPC UA 未连接"));
        return;
    }
    const quint64 id = m_nextId++;
    Submit(id, std::move(reply));
    QMetaObject::invokeMethod(
        m_worker, [w = m_worker, id, nodeId] { w->read(id, nodeId); },
        Qt::QueuedConnection);
}

void OpcUaClient::Write(const QString& nodeId, const QVariant& value, Reply reply)
{
    if (!m_connected || m_worker == nullptr) {
        if (reply) reply(false, QVariant(), QObject::tr("OPC UA 未连接"));
        return;
    }
    const quint64 id = m_nextId++;
    Submit(id, std::move(reply));
    QMetaObject::invokeMethod(
        m_worker, [w = m_worker, id, nodeId, value] { w->write(id, nodeId, value); },
        Qt::QueuedConnection);
}

void OpcUaClient::Browse(const QString& nodeId, Reply reply)
{
    if (!m_connected || m_worker == nullptr) {
        if (reply) reply(false, QVariant(), QObject::tr("OPC UA 未连接"));
        return;
    }
    const quint64 id = m_nextId++;
    Submit(id, std::move(reply));
    QMetaObject::invokeMethod(
        m_worker, [w = m_worker, id, nodeId] { w->browse(id, nodeId); },
        Qt::QueuedConnection);
}

void OpcUaClient::onConnectResult(bool ok, const QString& err)
{
    m_connecting = false;
    m_connected = ok;
    if (!ok) m_endpoint.clear();
    emit connectionResult(ok, err);
}

void OpcUaClient::onRequestResult(quint64 id, bool ok, const QVariant& value,
                                  const QString& err)
{
    const auto it = m_pending.find(id);
    if (it == m_pending.end()) return;
    Reply r = it->second;
    m_pending.erase(it);
    if (r) r(ok, value, err);
}

void OpcUaClient::onClientClosed()
{
    FailAllPending(QObject::tr("OPC UA 连接已断开"));
    if (m_connected || m_connecting) {
        m_connected = false;
        m_connecting = false;
        emit connectionResult(false, QObject::tr("连接已关闭"));
    }
    emit disconnected();
}

void OpcUaClient::FailAllPending(const QString& err)
{
    while (!m_pending.empty()) {
        const auto it = m_pending.begin();
        Reply r = it->second;
        m_pending.erase(it);
        if (r) r(false, QVariant(), err);
    }
}
