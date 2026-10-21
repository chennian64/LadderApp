// DeviceClient 实现：QTcpSocket 字节流 <-> LA1 帧 <-> QJsonObject 应答配对。
#include "DeviceClient.h"

#include <QJsonDocument>
#include <QTcpSocket>

namespace {

using ladderapp::proto::Err;
using ladderapp::proto::Frame;
using ladderapp::proto::FrameReader;
using ladderapp::proto::Service;

QJsonObject ErrReply(int code, const QString& message)
{
    QJsonObject o;
    o[QStringLiteral("ok")] = false;
    o[QStringLiteral("code")] = code;
    o[QStringLiteral("message")] = message;
    return o;
}

QJsonObject ParseObject(const char* data, int size)
{
    const QJsonDocument d = QJsonDocument::fromJson(QByteArray(data, size));
    return d.isObject() ? d.object() : QJsonObject();
}

} // namespace

DeviceClient::DeviceClient(QObject* parent) : QObject(parent) {}

bool DeviceClient::IsConnected() const
{
    return m_connected && m_sock != nullptr;
}

bool DeviceClient::IsConnecting() const
{
    if (m_sock == nullptr) return false;
    const QAbstractSocket::SocketState st = m_sock->state();
    return st == QAbstractSocket::ConnectingState ||
           st == QAbstractSocket::HostLookupState;
}

QString DeviceClient::PeerAddress() const
{
    if (!IsConnected()) return {};
    return QStringLiteral("%1:%2").arg(m_host).arg(m_port);
}

void DeviceClient::ConnectTo(const QString& host, quint16 port)
{
    Disconnect();  // 清掉上一条连接与其未决请求

    m_host = host;
    m_port = port;
    m_reader.Reset();

    m_sock = new QTcpSocket(this);
    connect(m_sock, &QTcpSocket::connected, this, &DeviceClient::onSocketConnected);
    connect(m_sock, &QTcpSocket::disconnected, this,
            &DeviceClient::onSocketDisconnected);
    connect(m_sock, &QTcpSocket::readyRead, this, &DeviceClient::onReadyRead);
    connect(m_sock, &QAbstractSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                onSocketError(m_sock != nullptr ? m_sock->errorString()
                                                : tr("连接失败"));
            });
    m_sock->connectToHost(host, port);
}

void DeviceClient::Disconnect()
{
    QTcpSocket* s = m_sock;
    m_sock = nullptr;
    const bool was = m_connected;
    m_connected = false;
    m_reader.Reset();

    if (s != nullptr) {
        s->disconnect(this);   // 先断信号：本方法自己负责收敛，不再走槽
        s->abort();
        s->deleteLater();
    }
    FailAllPending(static_cast<int>(Err::kTransport), tr("连接已断开"));
    if (was) emit disconnected();
}

void DeviceClient::Request(quint16 service, const QJsonObject& body,
                           Reply reply, int timeoutMs)
{
    if (!IsConnected()) {
        if (reply) reply(ErrReply(static_cast<int>(Err::kTransport),
                                  tr("尚未连接设备")));
        return;
    }
    // 会话令牌统一在这里附：调用点不必各自记得带，也不会出现"某页漏带"的假故障。
    // 显式给了 token 的请求以调用点为准（Login 自己就带 user/password，不带 token）。
    QJsonObject payloadObj = body;
    if (!m_sessionToken.isEmpty() && !payloadObj.contains(QStringLiteral("token")))
        payloadObj.insert(QStringLiteral("token"), m_sessionToken);
    const QByteArray payload =
        QJsonDocument(payloadObj).toJson(QJsonDocument::Compact);

    Frame f;
    f.service = service;
    f.seq = m_seq++;
    if (m_seq == 0) m_seq = 1;  // 0 留给服务端通知帧
    f.payload.assign(payload.constData(),
                     static_cast<std::size_t>(payload.size()));
    const std::string bytes = f.Encode();

    if (m_sock->write(bytes.data(), static_cast<qint64>(bytes.size())) !=
        static_cast<qint64>(bytes.size())) {
        if (reply)
            reply(ErrReply(static_cast<int>(Err::kTransport),
                           tr("发送请求失败：%1").arg(m_sock->errorString())));
        return;
    }

    Pending p;
    p.reply = std::move(reply);
    if (timeoutMs > 0) {
        auto* timer = new QTimer(this);
        timer->setSingleShot(true);
        timer->setInterval(timeoutMs);
        const quint32 seq = f.seq;
        connect(timer, &QTimer::timeout, this, [this, seq] {
            FailOne(seq, static_cast<int>(Err::kTimeout),
                    tr("等待设备应答超时"));
        });
        timer->start();
        p.timer = timer;
    }
    m_pending[f.seq] = std::move(p);
}

void DeviceClient::onSocketConnected()
{
    m_connected = true;
    emit connected();
}

void DeviceClient::onSocketDisconnected()
{
    const bool was = m_connected;
    m_connected = false;
    m_reader.Reset();
    FailAllPending(static_cast<int>(Err::kTransport), tr("设备连接已断开"));
    if (was) emit disconnected();
    if (m_sock != nullptr) {
        m_sock->deleteLater();
        m_sock = nullptr;
    }
}

void DeviceClient::onSocketError(const QString& msg)
{
    FailAllPending(static_cast<int>(Err::kTransport), msg);
    emit transportError(msg);
}

void DeviceClient::onReadyRead()
{
    if (m_sock == nullptr) return;
    const QByteArray data = m_sock->readAll();
    m_reader.Feed(data.constData(), static_cast<std::size_t>(data.size()));

    for (;;) {
        if (m_sock == nullptr) return;  // 应答回调里断开了连接
        Frame f;
        const auto r = m_reader.Next(f);
        if (r == FrameReader::Result::NeedMore) return;
        if (r == FrameReader::Result::Error) {
            const QString msg = QString::fromStdString(m_reader.Error());
            FailAllPending(static_cast<int>(Err::kProtocol), msg);
            emit transportError(tr("协议错误：%1").arg(msg));
            Disconnect();  // 帧已错位，继续收字节没有意义
            return;
        }
        const QJsonObject reply =
            ParseObject(f.payload.data(),
                        static_cast<int>(f.payload.size()));
        const auto it = m_pending.find(f.seq);
        if (it == m_pending.end()) continue;  // 超时后的迟到应答：丢弃

        Pending pending = std::move(it->second);
        m_pending.erase(it);
        RetireTimer(pending.timer);
        if (pending.reply) pending.reply(reply);
    }
}

void DeviceClient::FailAllPending(int code, const QString& message)
{
    if (m_pending.empty()) return;
    std::map<quint32, Pending> pending;
    pending.swap(m_pending);
    for (auto& kv : pending) {
        RetireTimer(kv.second.timer);
        if (kv.second.reply)
            kv.second.reply(ErrReply(code, message));
    }
}

void DeviceClient::FailOne(quint32 seq, int code, const QString& message)
{
    const auto it = m_pending.find(seq);
    if (it == m_pending.end()) return;
    Pending pending = std::move(it->second);
    m_pending.erase(it);
    RetireTimer(pending.timer);
    if (pending.reply) pending.reply(ErrReply(code, message));
}

void DeviceClient::RetireTimer(QTimer*& timer)
{
    if (timer == nullptr) return;
    timer->stop();
    timer->deleteLater();   // 挂在 this 上，事件循环里回收
    timer = nullptr;
}
