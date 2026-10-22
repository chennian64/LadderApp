#pragma once
// 报警文本列表编辑器：编辑某个报警组自带的那份文本列表
//（对侧 AlarmGroupObject 引用的 TextList 对象的最小形态）。
//
// 行按报警名索引（主消息 ID = 报警名），第一列是缺省文本，后面每种附加语言一列。
// 缺省语言只是一个标注（例如 zh-CN）：请求的语言等于它、或该语言没有译文时，
// 都回落缺省列的文本。行可以暂时比报警表多（报警改名/删除后的旧行），界线是
// 「删除未使用的行」这个显式动作 —— 改名时按每次都删会误删还没输完的文本。
#include <QDialog>
#include <QStringList>

#include "ladderapp/common/ProjectDoc.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QTableWidget;

class AlarmTextListDialog : public QDialog
{
    Q_OBJECT
public:
    AlarmTextListDialog(const QString& groupName, const ladderapp::AlarmTextList& list,
                        const QStringList& alarmNames, QWidget* parent = nullptr,
                        const QString& objectName = QString());

    // 点「确定」之后的列表（取消时是构造时的原样）。
    ladderapp::AlarmTextList TextList() const { return m_list; }
    // 共享对象名（空 = 只属于这个组的内嵌表）。填名字即"编辑/新建一个项目级文本列表
    // 对象"，由宿主决定是新建还是改已有对象。
    QString ObjectName() const;

    // 给选中的报警加一条附加消息（对侧 ##<报警ID>##_<n> 的下一列）。公开给自检用。
    bool AddAdditionalMessage(QString* why = nullptr);
    // 当前选中的行 ID（没有选中 = 空）。
    QString SelectedId() const;

    // 加一种附加语言；重复（含与缺省语言相同）或为空时返回 false 并给出原因。
    // 公开是为了自检不用经过模态输入框。
    bool AddLanguage(const QString& code, QString* why = nullptr);
    // 按报警表补齐缺失的行、删掉报警表里已经没有的 ID。
    void AddMissingRows();
    void RemoveUnusedRows();

private:
    void readTable();
    void rebuildTable();
    void refreshLanguageBox();
    void addLanguageClicked();
    void removeLanguageClicked();
    void collectAndAccept();
    void setStatus(const QString& text, bool error);

    ladderapp::AlarmTextList m_list;
    QStringList m_alarmNames;
    QLineEdit* m_defaultLang{nullptr};
    QLineEdit* m_objectName{nullptr};
    QComboBox* m_language{nullptr};
    QTableWidget* m_table{nullptr};
    QLabel* m_status{nullptr};
};
