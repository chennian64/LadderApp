#pragma once
// 库管理器（CODESYS Library Manager 的极简版）：列出工程引用的库，支持
// 添加库（导入 .ldlib）/ 删除库 / 更新库，以及从当前工程导出创建新库。
// 语义见 LibraryDoc.hpp：导入 = 拷贝进工程（POU/TYPE），台账仅用于展示与反删。
#include <QDialog>
#include <QTableWidgetItem>
#include <QString>
#include <string>
#include <vector>

#include "MDialog.h"
#include "ladderapp/common/LibraryDoc.hpp"

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTableWidget;

// ---- 库管理器主对话框（工程菜单"库管理器…" / 设备树节点双击）----
class LibraryManagerDialog : public MDialog
{
    Q_OBJECT
public:
    explicit LibraryManagerDialog(ladderapp::ProjectDoc& doc, QWidget* parent = nullptr);

    // 对话框关闭后工程是否有改动（导入/删除/更新过库）
    bool Changed() const { return m_changed; }

private:
    void addLibrary();
    void removeLibrary();
    void updateLibrary();
    void createLibrary();
    void reloadTable();
    QString selectedName() const;
    void notifyChanged() { m_changed = true; reloadTable(); }

    ladderapp::ProjectDoc& m_doc;
    QTableWidget* m_table{nullptr};
    bool m_changed = false;
};

// ---- 从工程导出库对话框：填报库信息 + 勾选要打包的 FB/FUNCTION 与 TYPE ----
class LibraryExportDialog : public MDialog
{
    Q_OBJECT
public:
    explicit LibraryExportDialog(const ladderapp::ProjectDoc& doc,
                                 QWidget* parent = nullptr);
    // Accepted 后给出库对象（未勾选任何条目时为空）
    ladderapp::LibraryDoc Result() const;

private:
    void browseSavePath();

    QLineEdit* m_name{nullptr};
    QLineEdit* m_version{nullptr};
    QLineEdit* m_vendor{nullptr};
    QLineEdit* m_desc{nullptr};
    QLineEdit* m_path{nullptr};
    QListWidget* m_pous{nullptr};    // 勾选态 = 打包
    QListWidget* m_types{nullptr};
    const ladderapp::ProjectDoc& m_doc;
};
