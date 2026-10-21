#pragma once
// Alarm configuration: the project-side alarm definition table
// (Application -> Alarm Configuration).
//
// Split: **definitions live here, state lives on the device**. This page edits
// ProjectDoc::alarms only - which variable to watch, what counts as an alarm, the
// delay/deadband/class/message. Who is active now, who has not been acknowledged
// and the event history all come from the device (device manager "Alarms" page,
// LA1 GetAlarms/AckAlarms).
//
// Two tables, because the opposite side has two objects: the **class table** (name,
// priority, archiving, acknowledge method - what a class does is defined there) and the
// **alarm table** (which watches a variable and references a class by name). A class is
// not a severity label: the acknowledge method says which events an alarm still has to
// see before it settles, and archiving says whether its events go to the device's alarm
// history. An alarm pointing at a deleted class is refused, not silently defaulted.
//
// Groups are the third object and they are **containers** ([AO]AlarmGroupObject.cs: a
// group owns its alarm rows and carries a text-list / storage reference / deactivation
// expression). The alarm table here stays one flat list, but the "报警组" column only
// picks where a row lives: writing back routes each row into its group (rows naming a
// group that is no longer in the table are refused, not silently ungrouped), and
// deleting a group deletes its rows after saying how many go with it. Containing the
// rows per group also needs the alarm text list designed at the same time (docs §38.4).
//
// Why this page does not show live states either: offline there is no real value to
// show, online it would be a second source of the same state. The honest way to check
// "did my edit take effect" is to download and look at the device manager.
//
// Validation is the same rule set as load time (ValidateAlarms): unique names,
// non-empty variable, deadband >= 0, delay 0..3600000, class and group names
// identifier-shaped and unique, priority 0..255, every alarm's class exists and every
// non-empty group exists. **An invalid intermediate state is never written to the
// project** (the status line names the offending row), so "add a half-filled alarm row
// and save" cannot produce a file that fails to open next time.
#include <QDialog>
#include <QStringList>

#include "ladderapp/common/ProjectDoc.hpp"

class QComboBox;
class QLabel;
class QSpinBox;
class QTableWidget;

class AlarmConfigDialog : public QDialog
{
    Q_OBJECT
public:
    explicit AlarmConfigDialog(const ladderapp::ProjectDoc& doc, QWidget* parent = nullptr,
                               bool embedded = false);

    // Repaint from the given document (the declaration table may have changed, so the
    // variable candidates change with it).
    void Reload(const ladderapp::ProjectDoc& doc);
    int AlarmCount() const;
    int ClassCount() const;
    int GroupCount() const;

    // 写回某个组（按组表行号）的文本列表。界面「文本列表…」和自检都走这里：
    // 非法列表被拒绝，不写进工程。
    bool ApplyGroupTextList(int groupRow, const ladderapp::AlarmTextList& list);

signals:
    // The table passed validation: hand the whole config to the host, which writes it
    // back into the project (and owns MarkDirty).
    void alarmsChanged(const ladderapp::AlarmConfig& cfg);

private:
    void rebuild(const ladderapp::ProjectDoc& doc);
    void rebuildClassTable(const ladderapp::AlarmConfig& cfg);
    void rebuildGroupTable(const ladderapp::AlarmConfig& cfg);
    void syncStorageWidgets();
    QString ackText(ladderapp::AlarmAckMethod m) const;
    QString ackHint(ladderapp::AlarmAckMethod m) const;
    void fillClassComboBox(QComboBox* box, const QString& selected) const;
    void fillGroupComboBox(QComboBox* box, const QString& selected) const;
    void fillParentComboBox(QComboBox* box, int row, const QString& selected) const;
    void refreshParentComboBoxes();
    void addClass();
    void removeClasses();
    void addGroup();
    void removeGroups();
    void editGroupTextList();
    void refreshGroupTextListSummary();
    void collectAndEmit();
    void addAlarm();
    void removeSelected();
    void setStatus(const QString& text, bool error);

    QTableWidget* m_table{nullptr};
    QTableWidget* m_classTable{nullptr};
    QTableWidget* m_groupTable{nullptr};
    // 报警存储容量（对侧 FileLimit 三档：无限制 / 按条数 / 按大小）
    QComboBox* m_storageLimit{nullptr};
    QSpinBox* m_storageCount{nullptr};
    QSpinBox* m_storageSize{nullptr};
    QLabel* m_storageHint{nullptr};
    QLabel* m_status{nullptr};
    QLabel* m_hint{nullptr};
    QStringList m_candidates;   // bindable variable names (for input completion)
    // 与组表逐行对齐：组是容器，文本列表跟着组走（删组=连文本列表一起删）
    std::vector<ladderapp::AlarmTextList> m_groupTextLists;
    bool m_loading{false};
};
