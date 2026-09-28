#pragma once
// 上位机侧 Modbus TCP 主站客户端：QTcpSocket + MBAP 组帧 + 事务号配对。
//
// 职责边界：本类只管"字节 <-> PDU <-> 回调"与超时/断线的失败收敛，地址语义
// （四区映射）在 DeviceManager 的 Modbus 页里；地址表来自 LA1 GetMap 应答。
// 与 DeviceClient 同一风格：请求挂回调，成功/失败都只调一次。
#include <QObject>
#include <QTimer>
#include <QVector>

#include <functional>
#include <map>

class QTcpSocket;

class ModbusClient : public QObject
{
    Q_OBJECT
public:
    // 应答回调：成功/失败都会调用且只调一次。
    // ok=false 时 err 为可读原因（含异常码说明）；ok=true 时解包后的数据在位/字里。
    using BitsReply =
        std::function<void(bool ok, const QVector<bool>& bits, const QString& err)>;
    using RegsReply =
        std::function<void(bool ok, const QVector<quint16>& regs, const QString& err)>;
    using WriteReply = std::function<void(bool ok, const QString& err)>;

    explicit ModbusClient(QObject* parent = nullptr);

    bool IsConnected() const { return m_connected; }
    QString Host() const { return m_host; }
    quint16 Port() const { return m_port; }
    quint8 UnitId() const { return m_unit; }
    // 从站单元号（runtime 对任意单元号都响应并回显，默认 1）
    void SetUnitId(quint8 unit) { m_unit = unit; }

    // 异步连接（结果走 connected()/transportError()/disconnected()）
    void ConnectTo(const QString& host, quint16 port);
    void Disconnect();  // 主动断开：未决请求全部以失败收敛

    // 读位区：func 取 0x01（线圈）/0x02（离散输入）
    void ReadBits(quint8 func, quint16 addr, quint16 qty, BitsReply reply);
    // 读寄存器区：func 取 0x03（保持）/0x04（输入）
    void ReadRegs(quint8 func, quint16 addr, quint16 qty, RegsReply reply);
    // 写（0x05 单线圈 / 0x0F 多线圈 / 0x06 单寄存器 / 0x10 多寄存器）
    void WriteCoil(quint16 addr, bool on, WriteReply reply);
    void WriteCoils(quint16 addr, const QVector<bool>& values, WriteReply reply);
    void WriteReg(quint16 addr, quint16 value, WriteReply reply);
    void WriteRegs(quint16 addr, const QVector<quint16>& values, WriteReply reply);

signals:
    void connected();                        // TCP 已连上
    void disconnected();                     // 连接已结束（含主动断开）
    void transportError(const QString& msg); // 连接/传输失败

private slots:
    void onReadyRead();
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError(const QString& msg);

private:
    struct Pending {
        enum class Kind { Bits, Regs, Write } kind = Kind::Write;
        quint8 func = 0;   // 请求功能码（应答按 func / func|0x80 判定）
        quint16 qty{0};    // 请求的数量（按位/字裁剪回包，去掉末字节填充位）
        BitsReply bits;
        RegsReply regs;
        WriteReply write;
        QTimer* timer = nullptr;
    };

    // 发一帧请求（payload 不含功能码）；未连接立即失败回调
    void Send(quint8 func, const QByteArray& payload, Pending pending);
    void FailAllPending(const QString& message);
    void FailOne(quint16 tid, const QString& message);
    void HandleResponse(quint16 tid, quint8 unit, const QByteArray& pdu);

    static QString ExceptionText(quint8 code);  // 异常码 -> 中文说明

    QTcpSocket* m_sock{nullptr};
    QByteArray m_buf;     // 接收重组缓冲（MBAP 可能分片）
    quint16 m_tid{1};     // 事务号（请求/应答配对）
    quint8 m_unit{1};     // 从站单元号
    std::map<quint16, Pending> m_pending;
    QString m_host;
    quint16 m_port{0};
    bool m_connected{false};
};
