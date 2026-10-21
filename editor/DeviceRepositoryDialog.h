#pragma once
// Device repository dialog: what this install can offer when a device is inserted.
//
// Two sources are listed together: the built-in controller (compiled in, cannot be
// removed) and the `*.lddev` descriptions installed by the user. Installing copies the
// file into the repository directory (see DeviceRepository.hpp) so it keeps working
// after the original file is moved or deleted.
//
// The dialog edits the repository only -- never the project. Whether a project that
// refers to a description can be opened is decided at load time by naming the missing
// id; after installing it here the user reopens the project (or switches the device
// type in the property page).
#include <QDialog>

class QLabel;
class QPushButton;
class QTableWidget;

class DeviceRepositoryDialog : public QDialog
{
    Q_OBJECT
public:
    explicit DeviceRepositoryDialog(QWidget* parent = nullptr);

    // True when a description was installed or uninstalled (the caller rebuilds the
    // tree so an "unknown type" label can turn into a real one).
    bool Changed() const { return m_changed; }

private:
    void reload();
    void install();
    void uninstall();
    void setStatus(const QString& text, bool error);

    QTableWidget* m_table{nullptr};
    QLabel* m_dir{nullptr};
    QLabel* m_status{nullptr};
    QPushButton* m_uninstall{nullptr};
    bool m_changed{false};
};
