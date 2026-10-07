#pragma once
// CODESYS 式"准备值"对话框（在线监视态双击一个值时弹出）。
// 版式照 CODESYS：表达式 / 类型(T) / 当前值 三行只读信息，下面"希望做什么？"
// 三选一，最后一行是准备值输入（BOOL 在 TRUE/FALSE 间切换）。
//   1. 为下一次写入值或强制值的操作准备新值     -> Action::Prepare（带 F 标记）
//   2. 删除准备值                              -> Action::DeletePrepared（p 标记消失）
//   3. 解除强制，并把变量恢复为强制前的值        -> Action::ReleaseForce（撤除 F）
// 本类只负责收集用户意图与文本，真正把值下发到运行时（写值/强制/释放）由宿主
// （EditorWindow）按当前运行态分流 —— 与声明表「值」列那条链同一口径。
#include "MDialog.h"

#include <QString>

class QComboBox;
class QLineEdit;
class QRadioButton;

class PrepareValueDialog : public MDialog
{
    Q_OBJECT
public:
    enum Action {
        Prepare,         // 设/改准备值
        DeletePrepared,  // 删除准备值
        ReleaseForce,    // 解除强制
    };

    // expr    表达式（变量名，原样展示）
    // type    类型名（未知时空串，界面显示"—"）
    // current 当前值（已在屏幕上看到的运行值）
    // prepared 已有准备值（没有时为空串；有则预填进输入框）
    // isBool  BOOL 槽：输入控件换成 TRUE/FALSE 切换
    // forced  该变量当前是否被强制（决定"解除强制"是否可用）
    PrepareValueDialog(QWidget* parent, const QString& expr, const QString& type,
                       const QString& current, const QString& prepared, bool isBool,
                       bool forced);

    Action Chosen() const { return m_action; }
    // 用户填/选的值（BOOL 是 "TRUE"/"FALSE"，其余是原文）
    QString ValueText() const;

private:
    Action m_action{Prepare};
    QRadioButton* m_radPrepare{nullptr};
    QRadioButton* m_radDelete{nullptr};
    QRadioButton* m_radRelease{nullptr};
    QLineEdit* m_edit{nullptr};
    QComboBox* m_boolBox{nullptr};
    bool m_isBool{false};
};
