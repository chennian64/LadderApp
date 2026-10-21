#pragma once
// 上位机侧 LA1 协议客户端：QTcpSocket + 帧编解码 + 请求/应答配对。
//
// 职责边界：本类只管"字节 <-> 帧 <-> QJsonObject"与超时/断线的失败收敛，
// 不含任何业务语义（业务在 DeviceManager 页里）。协议常量见
// ladderapp/common/DeviceProtocol.hpp（runtime 侧与本类共用同一份定义）。
#include <QJsonObject>
#include <QObject>
#include <QTimer>

#include <functional>
#include <map>

#include "ladderapp/common/DeviceProtocol.hpp"

class QTcpSocket;

class DeviceClient : public QObject
{
    Q_OBJECT
public:
    // 应答回调：成功/失败都会调用且只调一次。
    // 失败（超时、断线、协议错）时 reply = {"ok":false,"code":..,"message":..}
    using Reply = std::function<void(const QJsonObject& reply)>;

    explicit DeviceClient(QObject* parent = nullptr);

    bool IsConnected() const;
    // 是否有一次连接尝试正在进行（socket 处于 Connecting 状态）。
    // 重连轮询必须据此让路：ConnectTo 会先 abort 掉上一条 socket，若轮询周期
    // 短于握手耗时，就会在每次握手完成前把它掐断，永远连不上。
    bool IsConnecting() const;
    QString PeerAddress() const;   // "ip:port"，未连接为空
    QString Host() const { return m_host; }
    quint16 Port() const { return m_port; }

    // 异步连接（结果走 connected()/transportError()/disconnected()）
    void ConnectTo(const QString& host, quint16 port);
    void Disconnect();             // 主动断开：未决请求全部以失败收敛

    // 发请求并挂回调；未连接时立即以错误应答回调（不等待）
    void Request(quint16 service, const QJsonObject& body, Reply reply,
                 int timeoutMs = 4000);

    // 会话令牌（登录后拿到）：非空时自动附到每个请求的 "token" 字段。
    // 放在客户端而不是每个调用点手拼 —— 有二十多个调用点，漏一个就是"某个页
    // 忽然报需要登录"，而那种漏在界面上表现为"这一页坏了"。
    void SetSessionToken(const QString& token) { m_sessionToken = token; }
    QString SessionToken() const { return m_sessionToken; }

signals:
    void connected();                       // TCP 已连上
    void disconnected();                    // 连接已结束（含主动断开）
    void transportError(const QString& msg);// 连接/传输失败

private slots:
    void onReadyRead();
    void onSocketConnected();
    void onSocketDisconnected();
    void onSocketError(const QString& msg);

private:
    struct Pending {
        Reply reply;
        QTimer* timer = nullptr;
    };

    void FailAllPending(int code, const QString& message);
    void FailOne(quint32 seq, int code, const QString& message);
    // 请求收敛后释放其超时定时器（轮询场景下不释放会按请求累积泄漏）。
    void RetireTimer(QTimer*& timer);

    QTcpSocket* m_sock{nullptr};
    ladderapp::proto::FrameReader m_reader;
    quint32 m_seq{1};                     // 请求序号（0 留给服务端通知）
    std::map<quint32, Pending> m_pending;
    QString m_host;
    quint16 m_port{0};
    bool m_connected{false};
    QString m_sessionToken;               // 登录后的会话令牌（空 = 未登录/免登录）
};
