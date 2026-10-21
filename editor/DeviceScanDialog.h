#pragma once
// Scan dialog: range + port + timeout on top, results below. It only *reports* what it
// found; turning a result into a connection address or a device in the project is the
// host's job (the dialog closes with one of the two intents set).
#include <QDialog>

#include "DeviceScanner.h"

class QLineEdit;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTableWidget;

class DeviceScanDialog : public QDialog
{
    Q_OBJECT
public:
    explicit DeviceScanDialog(QWidget* parent = nullptr);
    ~DeviceScanDialog() override;

    // Default port for the run (the active device's port, or the protocol default).
    void SetDefaultPort(int port);

    bool WantsUseAddress() const { return m_useAddress; }
    bool WantsAddDevice() const { return m_addDevice; }
    // Valid only when one of the two intents is set.
    const DeviceScanner::Result& Selected() const { return m_selected; }

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    void startScan();
    void stopScan();
    void addResult(const DeviceScanner::Result& r);
    bool selectedResult(DeviceScanner::Result* out) const;
    void updateActions();

    DeviceScanner* m_scanner = nullptr;
    QLineEdit* m_first = nullptr;
    QLineEdit* m_last = nullptr;
    QSpinBox* m_port = nullptr;
    QSpinBox* m_timeout = nullptr;
    QTableWidget* m_table = nullptr;
    QProgressBar* m_progress = nullptr;
    QPushButton* m_start = nullptr;
    QPushButton* m_stop = nullptr;
    QPushButton* m_use = nullptr;
    QPushButton* m_add = nullptr;
    class QLabel* m_status = nullptr;

    bool m_useAddress = false;
    bool m_addDevice = false;
    DeviceScanner::Result m_selected;
};
