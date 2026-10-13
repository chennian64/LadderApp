#pragma once
// "操作数尺寸"弹窗（CODESYS OperandSizesDialog 的对等物）：
// 调梯形图操作数格的宽/高（字符栅格口径），确定时经库的
// LdSetOperandSizes 一并落 QSettings + 内存态，宿主只负责让各 LD
// 画布作废重算。
//
// CODESYS 那四项里的 OperandCommentHeight / SymbolCommentHeight（操作数
// 注释、符号注释的最大行数）**有意不做**：那两个是"操作数文字单元下方的
// 静态注释层"的行数上限，我方 LD 画布没有操作数注释层（只有梯级注释），
// 造两个没有消费方的旋钮等于死控件 —— 口径记录在
// docs/CODESYS反编译实现度比对-2026-10-09.md 的更新里。
#include "MDialog.h"

class QSpinBox;

class OperandSizesDialog : public MDialog
{
    Q_OBJECT
public:
    explicit OperandSizesDialog(QWidget* parent = nullptr);

    // 用户改过并确定（宿主据此作废各 LD 画布的布局缓存）
    bool changed() const { return m_changed; }

protected:
    void accept() override;

private:
    QSpinBox* m_width{ nullptr };   // 操作数格宽（字符数）
    QSpinBox* m_height{ nullptr };  // 操作数格高（字符行）
    int m_initWidth{ 0 };
    int m_initHeight{ 0 };
    bool m_changed{ false };
};
