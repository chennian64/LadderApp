// Modbus TCP 主站客户端实现：MBAP 组帧/重组 + 事务号配对 + 超时收敛。
// 只做传输与 PDU 解包，不解释地址含义（地址表与语义在 Modbus 页）。
#include "ModbusClient.h"

#include <QAbstractSocket>
#include <QTcpSocket>

namespace {

quint8 ByteAt(const QByteArray& a, int i)
{
    return static_cast<quint8>(static_cast<unsigned char>(a.at(i)));
}

quint16 WordAt(const QByteArray& a, int i)
{
    return static_cast<quint16>((ByteAt(a, i) << 8) | ByteAt(a, i + 1));
}

void PutWord(QByteArray& a, quint16 v)
{
    a.append(static_cast<char>((v >> 8) & 0xFF));
    a.append(static_cast<char>(v & 0xFF));
}

} // namespace

ModbusClient::ModbusClient(QObject* parent) : QObject(parent)
{
    m_sock = new QTcpSocket(this);
    connect(m_sock, &QTcpSocket::readyRead, this, &ModbusClient::onReadyRead);
    connect(m_sock, &QTcpSocket::connected, this, &ModbusClient::onSocketConnected);
    connect(m_sock, &QTcpSocket::disconnected, this,
            &ModbusClient::onSocketDisconnected);
    connect(m_sock, &QAbstractSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                onSocketError(m_sock->errorString());
            });
}

// ---- 连接 ----------------------------------------------------------------
void ModbusClient::ConnectTo(const QString& host, quint16 port)
{
    Disconnect();
    m_host = host;
    m_port = port;
    m_buf.clear();
    m_sock->connectToHost(host, port);
}

void ModbusClient::Disconnect()
{
    if (m_sock->state() != QAbstractSocket::UnconnectedState) {
        m_sock->abort();
        onSocketDisconnected();
    } else {
        FailAllPending(QStringLiteral("连接已断开"));
        if (m_connected) {
            m_connected = false;
            emit disconnected();
        }
    }
}

void ModbusClient::onSocketConnected()
{
    m_connected = true;
    emit connected();
}

void ModbusClient::onSocketDisconnected()
{
    FailAllPending(QStringLiteral("连接已断开"));
    if (m_connected) {
        m_connected = false;
        emit disconnected();
    }
}

void ModbusClient::onSocketError(const QString& msg)
{
    // 主动 abort 也会触发 errorOccurred，此时 pending 已收敛、无信号需求
    if (m_sock->state() == QAbstractSocket::UnconnectedState &&
        !m_connected && m_pending.empty())
        return;
    FailAllPending(QStringLiteral("传输错误：%1").arg(msg));
    emit transportError(msg);
}

// ---- 请求 ----------------------------------------------------------------
void ModbusClient::Send(quint8 func, const QByteArray& payload, Pending pending)
{
    if (!m_connected || m_sock->state() != QAbstractSocket::ConnectedState) {
        if (pending.kind == Pending::Kind::Bits && pending.bits)
            pending.bits(false, {}, QStringLiteral("未连接到 Modbus 服务"));
        else if (pending.kind == Pending::Kind::Regs && pending.regs)
            pending.regs(false, {}, QStringLiteral("未连接到 Modbus 服务"));
        else if (pending.kind == Pending::Kind::Write && pending.write)
            pending.write(false, QStringLiteral("未连接到 Modbus 服务"));
        return;
    }

    const quint16 tid = m_tid++;
    if (m_tid == 0) m_tid = 1; // 0 保留不用

    QByteArray frame;
    PutWord(frame, tid);
    PutWord(frame, 0); // 协议标识必须为 0
    const int len = 1 + 1 + payload.size(); // 单元号 + 功能码 + 数据
    PutWord(frame, static_cast<quint16>(len));
    frame.append(static_cast<char>(m_unit));
    frame.append(static_cast<char>(func));
    frame.append(payload);

    pending.func = func;
    pending.timer = new QTimer(this);
    pending.timer->setSingleShot(true);
    const std::function<void()> fail = [this, tid] {
        FailOne(tid, QStringLiteral("Modbus 请求超时"));
    };
    QObject::connect(pending.timer, &QTimer::timeout, this, fail);
    pending.timer->start(4000);

    m_pending[tid] = pending;
    if (m_sock->write(frame) != frame.size())
        FailOne(tid, QStringLiteral("发送失败"));
}

void ModbusClient::ReadBits(quint8 func, quint16 addr, quint16 qty,
                            BitsReply reply)
{
    Pending p;
    p.kind = Pending::Kind::Bits;
    p.bits = std::move(reply);
    p.qty = qty;
    QByteArray payload;
    PutWord(payload, addr);
    PutWord(payload, qty);
    Send(func, payload, p);
}

void ModbusClient::ReadRegs(quint8 func, quint16 addr, quint16 qty,
                            RegsReply reply)
{
    Pending p;
    p.kind = Pending::Kind::Regs;
    p.regs = std::move(reply);
    p.qty = qty;
    QByteArray payload;
    PutWord(payload, addr);
    PutWord(payload, qty);
    Send(func, payload, p);
}

void ModbusClient::WriteCoil(quint16 addr, bool on, WriteReply reply)
{
    Pending p;
    p.kind = Pending::Kind::Write;
    p.write = std::move(reply);
    QByteArray payload;
    PutWord(payload, addr);
    PutWord(payload, on ? 0xFF00 : 0x0000); // 标准只允许这两个值
    Send(0x05, payload, p);
}

void ModbusClient::WriteCoils(quint16 addr, const QVector<bool>& values,
                              WriteReply reply)
{
    Pending p;
    p.kind = Pending::Kind::Write;
    p.write = std::move(reply);
    if (values.isEmpty()) {
        if (p.write) p.write(false, QStringLiteral("线圈数量为 0"));
        return;
    }
    QByteArray payload;
    PutWord(payload, addr);
    PutWord(payload, static_cast<quint16>(values.size()));
    const int byteCount = (values.size() + 7) / 8;
    QByteArray data(byteCount, '\0');
    for (int i = 0; i < values.size(); ++i)
        if (values[i])
            data[i / 8] = static_cast<char>(ByteAt(data, i / 8) | (1u << (i % 8)));
    payload.append(static_cast<char>(byteCount));
    payload.append(data);
    Send(0x0F, payload, p);
}

void ModbusClient::WriteReg(quint16 addr, quint16 value, WriteReply reply)
{
    Pending p;
    p.kind = Pending::Kind::Write;
    p.write = std::move(reply);
    QByteArray payload;
    PutWord(payload, addr);
    PutWord(payload, value);
    Send(0x06, payload, p);
}

void ModbusClient::WriteRegs(quint16 addr, const QVector<quint16>& values,
                             WriteReply reply)
{
    Pending p;
    p.kind = Pending::Kind::Write;
    p.write = std::move(reply);
    if (values.isEmpty()) {
        if (p.write) p.write(false, QStringLiteral("寄存器数量为 0"));
        return;
    }
    QByteArray payload;
    PutWord(payload, addr);
    PutWord(payload, static_cast<quint16>(values.size()));
    payload.append(static_cast<char>(values.size() * 2));
    for (quint16 v : values) PutWord(payload, v);
    Send(0x10, payload, p);
}

// ---- 应答 ----------------------------------------------------------------
QString ModbusClient::ExceptionText(quint8 code)
{
    switch (code) {
    case 0x01: return QStringLiteral("非法功能码");
    case 0x02: return QStringLiteral("非法地址（越界或写只读区）");
    case 0x03: return QStringLiteral("非法值/非法数量");
    case 0x04: return QStringLiteral("从站故障");
    default:   return QStringLiteral("异常码 %1").arg(code);
    }
}

void ModbusClient::onReadyRead()
{
    m_buf.append(m_sock->readAll());
    for (;;) {
        if (m_buf.size() < 7) break;
        const quint16 pid = WordAt(m_buf, 2);
        const int len = WordAt(m_buf, 4);
        if (pid != 0 || len < 2 || len > 254) {
            emit transportError(QStringLiteral("Modbus 帧格式非法"));
            Disconnect();
            return;
        }
        if (m_buf.size() < 6 + len) break; // 等后续分片
        const quint16 tid = WordAt(m_buf, 0);
        const quint8 unit = ByteAt(m_buf, 6);
        const QByteArray pdu = m_buf.mid(7, len - 1);
        m_buf.remove(0, 6 + len);
        HandleResponse(tid, unit, pdu);
    }
}

void ModbusClient::HandleResponse(quint16 tid, quint8 /*unit*/,
                                  const QByteArray& pdu)
{
    const auto it = m_pending.find(tid);
    if (it == m_pending.end()) return; // 迟到/重复应答：丢弃
    Pending p = it->second;
    m_pending.erase(it);
    if (p.timer) {
        p.timer->stop();
        p.timer->deleteLater();
    }
    if (pdu.isEmpty()) {
        if (p.kind == Pending::Kind::Bits && p.bits)
            p.bits(false, {}, QStringLiteral("空应答"));
        else if (p.kind == Pending::Kind::Regs && p.regs)
            p.regs(false, {}, QStringLiteral("空应答"));
        else if (p.write)
            p.write(false, QStringLiteral("空应答"));
        return;
    }

    const quint8 func = ByteAt(pdu, 0);
    if (func == (p.func | 0x80)) { // 异常应答
        const quint8 code = pdu.size() >= 2 ? ByteAt(pdu, 1) : 0;
        const QString err =
            QStringLiteral("%1（%2）").arg(ExceptionText(code)).arg(code);
        if (p.kind == Pending::Kind::Bits && p.bits)
            p.bits(false, {}, err);
        else if (p.kind == Pending::Kind::Regs && p.regs)
            p.regs(false, {}, err);
        else if (p.write)
            p.write(false, err);
        return;
    }
    if (func != p.func) { // 功能码不配对：当传输错处理
        const QString err = QStringLiteral("应答功能码不匹配");
        if (p.kind == Pending::Kind::Bits && p.bits)
            p.bits(false, {}, err);
        else if (p.kind == Pending::Kind::Regs && p.regs)
            p.regs(false, {}, err);
        else if (p.write)
            p.write(false, err);
        return;
    }

    if (p.kind == Pending::Kind::Bits) {
        if (pdu.size() < 2) {
            if (p.bits) p.bits(false, {}, QStringLiteral("应答过短"));
            return;
        }
        const int byteCount = ByteAt(pdu, 1);
        QVector<bool> bits;
        const int want = p.qty > 0 ? p.qty : byteCount * 8;
        for (int i = 0; i < byteCount * 8 && bits.size() < want; ++i) {
            const int b = ByteAt(pdu, 2 + i / 8);
            bits.append(((b >> (i % 8)) & 1) != 0);
        }
        if (p.bits) p.bits(true, bits, QString());
        return;
    }

    if (p.kind == Pending::Kind::Regs) {
        if (pdu.size() < 2) {
            if (p.regs) p.regs(false, {}, QStringLiteral("应答过短"));
            return;
        }
        const int byteCount = ByteAt(pdu, 1);
        QVector<quint16> regs;
        for (int i = 0; i + 1 < byteCount && 2 + i + 1 < pdu.size(); i += 2)
            regs.append(WordAt(pdu, 2 + i));
        if (p.qty > 0 && regs.size() > p.qty) regs.resize(p.qty);
        if (p.regs) p.regs(true, regs, QString());
        return;
    }

    // 写应答：回显地址 + 数值/数量
    if (p.write)
        p.write(pdu.size() >= 5, pdu.size() >= 5
                                     ? QString()
                                     : QStringLiteral("写应答过短"));
}

// ---- 失败收敛 ------------------------------------------------------------
void ModbusClient::FailOne(quint16 tid, const QString& message)
{
    const auto it = m_pending.find(tid);
    if (it == m_pending.end()) return;
    Pending p = it->second;
    m_pending.erase(it);
    if (p.timer) {
        p.timer->stop();
        p.timer->deleteLater();
    }
    if (p.kind == Pending::Kind::Bits && p.bits)
        p.bits(false, {}, message);
    else if (p.kind == Pending::Kind::Regs && p.regs)
        p.regs(false, {}, message);
    else if (p.write)
        p.write(false, message);
}

void ModbusClient::FailAllPending(const QString& message)
{
    while (!m_pending.empty()) {
        const quint16 tid = m_pending.begin()->first;
        FailOne(tid, message);
    }
}
