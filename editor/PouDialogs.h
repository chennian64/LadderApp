#pragma once
// POU 相关对话框：新建 POU（名称/类型/语言）与全局变量编辑。
#include <QDialog>

#include "ladderapp/common/ProjectDoc.hpp"

class QLineEdit;
class QComboBox;
class QLabel;
class PouDeclPane;

// 新建 POU。五种语言都能写 PROGRAM / FUNCTION_BLOCK / FUNCTION（装载期对内联展开）；
// 非 ST 的接口从变量表的「类别」列派生，对话框下方按选择给出声明约定提示。
class NewPouDialog : public QDialog
{
    Q_OBJECT
public:
    explicit NewPouDialog(QWidget* parent = nullptr);

    // 目标分组（POU 文件夹）：非空时在对话框里显示"将建在 xxx 下"，
    // 让"在这个文件夹里新建"这件事在点确定前就可见（结果由调用方写进 PouDoc::group）
    void SetFolderHint(const QString& folder);

    ladderapp::PouDoc Result() const;

private:
    QLineEdit* m_name{nullptr};
    QComboBox* m_kind{nullptr};
    QComboBox* m_lang{nullptr};
    QLabel* m_folderHint{nullptr};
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
