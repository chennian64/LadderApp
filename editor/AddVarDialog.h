#pragma once
// "添加变量"弹窗：源码里出现未声明变量时（用户敲完标识符即弹）引导把它
// 补进**当前 POU** 的变量声明表（输入输出表）。
//
// 形态对齐 CODESYS 声明表的列：类别 / 名称 / 地址 / 数据类型 / 初值 / 注释。
// 默认值：类别 VAR_INPUT、类型 BOOL（触点/线圈这类最常见的位变量）；
// 类型可由调用点按槽语义预选（B-2，见构造函数 defaultType）。
// 落库走 common::VarDecl，与声明表、StDecl 生成/解析共用同一份结构。
#include <QDialog>

#include "ladderapp/common/ProjectDoc.hpp"

class QComboBox;
class QLineEdit;

class AddVarDialog : public QDialog
{
    Q_OBJECT
public:
    // name  : 触发弹窗的那个未声明标识符（预填，可改）
    // pouName: 目标 POU 名（写进标题，让用户知道加到哪张表）
    // defaultType: 数据类型下拉的预选项（B-2）：调用点按槽语义给
    //        （触点/线圈/RS=BOOL、数学/比较/定时值=INT）；缺省 BOOL 与
    //        历史默认一致
    AddVarDialog(const QString& name, const QString& pouName,
                 QWidget* parent = nullptr,
                 const QString& defaultType = QStringLiteral("BOOL"));

    // 确认后要追加的那条声明
    ladderapp::VarDecl Result() const;

protected:
    void accept() override;

private:
    QLineEdit* m_name{nullptr};
    QComboBox* m_cls{nullptr};
    QLineEdit* m_addr{nullptr};
    QComboBox* m_type{nullptr};
    QLineEdit* m_init{nullptr};
    QLineEdit* m_comment{nullptr};
    // 与 VarTableWidget 的类别下拉同序（那边按名字往返，不按下标）
    QString m_clsName;
};
