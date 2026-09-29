#pragma once
// POU 相关对话框：新建 POU（名称/类型/语言）与全局变量编辑。
#include <QDialog>

#include "ladderapp/common/ProjectDoc.hpp"

class QLineEdit;
class QComboBox;
class PouDeclPane;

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

// 全局变量页（编辑 ProjectDoc::globals）：表格（十列声明表，类别列恒为 GLOBAL）
// 与代码（VAR_GLOBAL .. END_VAR）两种形态，右上图标按钮互切，双向同步
// （解析/生成走 common::StDecl）。两种用法：
//   1) 弹窗（默认）：确定/取消；
//   2) 中央页签（embedded=true）：无按钮框，编辑即时生效（changed 信号）。
class GlobalsDialog : public QDialog
{
    Q_OBJECT
public:
    explicit GlobalsDialog(const std::vector<ladderapp::VarDecl>& initial,
                           QWidget* parent = nullptr, bool embedded = false);
    // 当前形态下的全部全局变量（表格按表格读，代码按源码解析）
    std::vector<ladderapp::VarDecl> Result() const;
    // 换工程时整体替换内容（不触发 changed）
    void Reload(const std::vector<ladderapp::VarDecl>& vars);

signals:
    void changed();

private:
    PouDeclPane* m_decl{nullptr};
    bool m_embedded{false};
};
