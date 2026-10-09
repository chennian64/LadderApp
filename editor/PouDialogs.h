#pragma once
// POU 相关对话框：新建 POU（名称/类型/语言）与全局变量编辑。
#include <QDialog>

#include "ladderapp/common/ProjectDoc.hpp"

class QLineEdit;
class QComboBox;
class QLabel;
class QCheckBox;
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

// 添加 POU 子对象（CODESYS"添加对象"：动作/方法/属性/转移）。
// 一个对话框按 kind 切换字段：
//   动作/转移：名称 + 语言（五选）；
//   方法：名称 + 语言 + 返回类型（可空）+ ABSTRACT/FINAL/OVERRIDE + 形参表；
//   属性：名称 + 类型 + Get/Set 勾选 + 各自语言。
// 校验：标识符合法、宿主内成员名唯一、展平名不与现有 POU 冲突；不合法时确定置灰。
class NewMemberDialog : public QDialog
{
    Q_OBJECT
public:
    NewMemberDialog(ladderapp::PouMemberKind kind,
                    const ladderapp::ProjectDoc& doc,
                    const QString& ownerName,
                    QWidget* parent = nullptr);

    ladderapp::PouMemberDoc Result() const;

private:
    ladderapp::PouMemberKind m_kind;
    const ladderapp::ProjectDoc& m_doc;
    QString m_owner;
    QLineEdit* m_name{nullptr};
    QComboBox* m_lang{nullptr};
    QLabel* m_warn{nullptr};
    QPushButton* m_okBtn{nullptr};
    // 方法专用
    QComboBox* m_returnType{nullptr};
    QCheckBox* m_abstract{nullptr};
    QCheckBox* m_final{nullptr};
    QCheckBox* m_override{nullptr};
    PouDeclPane* m_params{nullptr};
    // 属性专用
    QComboBox* m_propType{nullptr};
    QCheckBox* m_hasGet{nullptr};
    QCheckBox* m_hasSet{nullptr};
    QComboBox* m_getLang{nullptr};
    QComboBox* m_setLang{nullptr};

    void refreshOk();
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
