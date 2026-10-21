#include "DeviceScanner.h"

#include <QEventLoop>
#include <QHostAddress>
#include <QJsonObject>
#include <QList>
#include <QNetworkInterface>
#include <QTimer>

#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "DeviceClient.h"
#include "ladderapp/common/DeviceProtocol.hpp"

namespace {
constexpr int kProbesInFlight = 24;
}

// ---------------------------------------------------------------------------
// Worker: one thread, one event loop, up to kProbesInFlight DeviceClient probes.
// Each probe is a normal client connection: connect -> Hello -> read the identity ->
// close. Reusing DeviceClient (instead of hand-rolling frames) keeps the scan on the
// same codec as every other request.
// ---------------------------------------------------------------------------
class DeviceScanner::Worker : public QThread
{
    Q_OBJECT
public:
    explicit Worker(QObject* parent = nullptr) : QThread(parent) {}

    quint32 firstHost = 0;
    quint32 lastHost = 0;
    quint16 port = ladderapp::proto::kDefaultPort;
    int timeoutMs = 300;
    std::atomic<bool> cancel{false};

signals:
    void probeFound(const DeviceScanner::Result& result);
    void probeProgress(int done, int total);
    void scanFinished(int found, int total, bool cancelled);

protected:
    void run() override
    {
        const quint32 total = lastHost >= firstHost ? lastHost - firstHost + 1 : 0;
        int next = 0;
        int done = 0;
        int found = 0;
        QEventLoop loop;
        QList<DeviceClient*> live;
        // Finished clients are kept until the loop exits and then deleted here: a
        // deleteLater() would need an event loop this thread no longer runs, and
        // deleting inside a client's own callback would delete a sender mid-signal.
        QList<DeviceClient*> retired;

        // Starts probes until the window is full; quits the loop when nothing is left.
        std::function<void()> pump = [&]() {
            while (!cancel.load() && live.size() < kProbesInFlight &&
                   next < int(total)) {
                const quint32 ip = firstHost + quint32(next++);
                auto* client = new DeviceClient;
                live.append(client);
                auto once = std::make_shared<bool>(false);
                const QString host = DeviceScanner::AddressText(ip);

                auto finish = [this, client, once, &live, &retired, &done, &found,
                               &total, &pump](bool ok, const DeviceScanner::Result& r) {
                    if (*once) return;
                    *once = true;
                    live.removeAll(client);
                    retired.append(client);
                    ++done;
                    if (ok) {
                        ++found;
                        emit probeFound(r);
                    }
                    emit probeProgress(done, int(total));
                    pump();
                };

                connect(client, &DeviceClient::connected, client, [this, client, host,
                                                                    finish]() {
                    QJsonObject body;
                    body[QStringLiteral("client")] =
                        QStringLiteral("LadderApp scan");
                    client->Request(
                        static_cast<quint16>(ladderapp::proto::Service::Hello), body,
                        [this, host, finish](const QJsonObject& reply) {
                            if (!reply.value(QStringLiteral("ok")).toBool(true)) {
                                finish(false, DeviceScanner::Result{});
                                return;
                            }
                            DeviceScanner::Result r;
                            r.host = host;
                            r.port = port;
                            const QJsonObject dev =
                                reply.value(QStringLiteral("device")).toObject();
                            r.vendor = dev.value(QStringLiteral("vendor")).toString();
                            r.product = dev.value(QStringLiteral("product")).toString();
                            r.model = dev.value(QStringLiteral("model")).toString();
                            r.firmware = dev.value(QStringLiteral("firmware")).toString();
                            r.serial = dev.value(QStringLiteral("serial")).toString();
                            finish(true, r);
                        },
                        timeoutMs);
                });
                connect(client, &DeviceClient::transportError, client,
                        [finish](const QString&) {
                            finish(false, DeviceScanner::Result{});
                        });
                // A peer that answers and hangs up still has to retire its probe; the
                // shared flag makes the extra call harmless.
                connect(client, &DeviceClient::disconnected, client, [finish]() {
                    finish(false, DeviceScanner::Result{});
                });
                // A silent address never emits anything: the timer is what ends it.
                QTimer::singleShot(timeoutMs + 200, client, [finish]() {
                    finish(false, DeviceScanner::Result{});
                });
                client->ConnectTo(host, port);
            }
            if (live.isEmpty()) loop.quit();
        };

        pump();
        if (!live.isEmpty()) loop.exec();
        for (DeviceClient* client : retired) delete client;
        emit scanFinished(found, done, cancel.load());
    }
};

DeviceScanner::DeviceScanner(QObject* parent) : QObject(parent)
{
    qRegisterMetaType<DeviceScanner::Result>("DeviceScanner::Result");
}

DeviceScanner::~DeviceScanner()
{
    if (m_worker == nullptr) return;
    Worker* w = m_worker;
    m_worker = nullptr;
    w->cancel.store(true);
    w->wait(5000);
    delete w;
}

bool DeviceScanner::Start(const QString& first, const QString& last, quint16 port,
                          int timeoutMs)
{
    if (m_worker != nullptr) return false;
    quint32 a = 0;
    quint32 b = 0;
    if (!ParseAddress(first, a) || !ParseAddress(last, b)) return false;
    if (a > b) std::swap(a, b);
    if (b - a + 1 > quint32(kMaxHosts)) return false;

    auto* w = new Worker(this);
    w->firstHost = a;
    w->lastHost = b;
    w->port = port;
    w->timeoutMs = timeoutMs < 50 ? 50 : timeoutMs;
    connect(w, &Worker::probeFound, this, &DeviceScanner::Found);
    connect(w, &Worker::probeProgress, this, &DeviceScanner::Progress);
    connect(w, &Worker::scanFinished, this,
            [this, w](int found, int total, bool cancelled) {
                m_worker = nullptr;
                emit Finished(found, total, cancelled);
                w->deleteLater();
            });
    m_worker = w;
    w->start();
    return true;
}

void DeviceScanner::Cancel()
{
    if (m_worker != nullptr) m_worker->cancel.store(true);
}

bool DeviceScanner::ParseAddress(const QString& text, quint32& out)
{
    const QStringList parts = text.trimmed().split(QLatin1Char('.'));
    if (parts.size() != 4) return false;
    quint32 v = 0;
    for (const QString& p : parts) {
        if (p.isEmpty() || p.size() > 3) return false;
        bool ok = false;
        const int n = p.toInt(&ok);
        if (!ok || n < 0 || n > 255) return false;
        v = (v << 8) | quint32(n);
    }
    out = v;
    return true;
}

QString DeviceScanner::AddressText(quint32 value)
{
    return QStringLiteral("%1.%2.%3.%4")
        .arg((value >> 24) & 0xFFu)
        .arg((value >> 16) & 0xFFu)
        .arg((value >> 8) & 0xFFu)
        .arg(value & 0xFFu);
}

bool DeviceScanner::ParseRange(const QString& text, quint32& first, quint32& last,
                               QString* err)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) {
        if (err != nullptr) *err = QObject::tr("地址范围不能为空");
        return false;
    }
    if (t.contains(QLatin1Char('/'))) {
        const QStringList parts = t.split(QLatin1Char('/'));
        quint32 base = 0;
        bool ok = false;
        const int bits = parts.size() == 2 ? parts[1].toInt(&ok) : 0;
        if (parts.size() != 2 || !ParseAddress(parts[0], base) || !ok || bits < 8 ||
            bits > 32) {
            if (err != nullptr) *err = QObject::tr("网段要写成 192.168.1.0/24");
            return false;
        }
        const quint32 mask = bits == 32 ? 0xFFFFFFFFu : ~((1u << (32 - bits)) - 1u);
        first = (base & mask) + (bits == 32 ? 0u : 1u);
        last = (base | ~mask) - (bits >= 31 ? 0u : 1u);
        return true;
    }
    const int dash = t.indexOf(QLatin1Char('-'));
    if (dash < 0) {
        if (!ParseAddress(t, first)) {
            if (err != nullptr) *err = QObject::tr("「%1」不是 IPv4 地址").arg(t);
            return false;
        }
        last = first;
        return true;
    }
    if (!ParseAddress(t.left(dash), first) || !ParseAddress(t.mid(dash + 1), last)) {
        if (err != nullptr)
            *err = QObject::tr("地址范围要写成 192.168.1.1-192.168.1.254");
        return false;
    }
    if (first > last) std::swap(first, last);
    return true;
}

QString DeviceScanner::SuggestedRangeStart()
{
    const QList<QHostAddress> all = QNetworkInterface::allAddresses();
    for (const QHostAddress& a : all) {
        if (a.protocol() != QAbstractSocket::IPv4Protocol || a.isLoopback()) continue;
        const quint32 v = a.toIPv4Address();
        if (v == 0) continue;
        // Keep the first three octets and start at .1.
        return AddressText((v & 0xFFFFFF00u) | 1u);
    }
    return QStringLiteral("192.168.1.1");
}

#include "DeviceScanner.moc"
