#pragma once
// POU 相关对话框：新建 POU（名称/类型/语言）与全局变量编辑。
#include <QDialog>

#include "ladderapp/common/ProjectDoc.hpp"
#include "VarTableWidget.h"

class QLineEdit;
class QComboBox;

// 新建 POU。约束：FUNCTION_BLOCK/FUNCTION 仅支持 ST（v1），语言选择自动锁定。
class NewPouDialog : public QDialog
{
    Q_OBJECT
public:
    explicit NewPouDialog(QWidget* parent = nullptr);

    ladderapp::PouDoc Result() const;

private:
    QLineEdit* m_name{nullptr};
    QComboBox* m_kind{nullptr};
    QComboBox* m_lang{nullptr};
};

// 全局变量表（编辑 ProjectDoc::globals）。两种用法：
//   1) 弹窗（默认）：确定/取消；
//   2) 中央页签（embedded=true）：无按钮框，表格编辑即时生效（changed 信号）。
class GlobalsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit GlobalsDialog(const std::vector<ladderapp::VarDecl>& initial,
                           QWidget* parent = nullptr, bool embedded = false);
    std::vector<ladderapp::VarDecl> Result() const;
    // 换工程时整体替换表格内容（不触发 changed）
    void Reload(const std::vector<ladderapp::VarDecl>& vars);

signals:
    void changed();

private:
    VarTableWidget* m_table{nullptr};
    bool m_embedded{false};
};
