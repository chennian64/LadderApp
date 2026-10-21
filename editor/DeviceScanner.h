#pragma once
// LAN scan for reachable controllers. There is no discovery service in the LA1
// protocol, and this does not add one: a scan is "TCP-connect every address in a range
// and ask who you are" through the **existing** Hello service -- the same request the
// device manager sends when it connects. A controller that answers is listed with the
// identity it reports; one that does not is simply absent.
//
// Runs on its own thread with a bounded number of probes in flight, so a /24 with a
// 300 ms timeout takes a few seconds instead of four minutes. The GUI only sees
// signals; Cancel() stops handing out new probes and lets the live ones time out.
#include <QObject>
#include <QString>
#include <QThread>

#include <atomic>

class DeviceScanner : public QObject
{
    Q_OBJECT
public:
    struct Result {
        QString host;
        quint16 port = 0;
        QString vendor;
        QString product;
        QString model;
        QString firmware;
        QString serial;
    };

    explicit DeviceScanner(QObject* parent = nullptr);
    ~DeviceScanner() override;

    // First/last address as "a.b.c.d" (inclusive). Returns false and lets the dialog
    // explain when either is not an IPv4 address or the range is too large.
    bool Start(const QString& first, const QString& last, quint16 port, int timeoutMs);
    void Cancel();
    bool IsRunning() const { return m_worker != nullptr; }

    // ---- Pure helpers (unit-tested without a network) ----
    static bool ParseAddress(const QString& text, quint32& out);
    static QString AddressText(quint32 value);
    // Accepts "a.b.c.1-a.b.c.254", "a.b.c.0/24" or a single address.
    static bool ParseRange(const QString& text, quint32& first, quint32& last,
                           QString* err);
    // First address of a local /24 (falls back to 192.168.1.1): the dialog opens with a
    // range that is at least plausible on the machine it runs on.
    static QString SuggestedRangeStart();
    static constexpr int kMaxHosts = 4096;

signals:
    void Found(const DeviceScanner::Result& result);
    void Progress(int done, int total);
    void Finished(int found, int total, bool cancelled);

private:
    class Worker;
    Worker* m_worker = nullptr;
};

Q_DECLARE_METATYPE(DeviceScanner::Result)
