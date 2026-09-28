#pragma once
// 变量声明表编辑器：IEC 61131-3 风格的变量表。
// 供 POU 变量表页与全局变量表复用；数据与 common::VarDecl 直读直写。
// ST 模式（stMode）按 CODESYS 声明表的十列排布：
//   类别 | 名称 | 地址 | 数据类型 | 初值 | 保持 | 常量 | 网络公开 | 注释 | 特性
// 通用模式沿用四列：名称 | 类别 | 类型 | 初始值。
#include <QWidget>
#include <vector>
#include "ladderapp/common/ProjectDoc.hpp"

class QTableWidget;

class VarTableWidget : public QWidget
{
    Q_OBJECT
public:
    // kind=Global 时类别列隐藏（恒为 GLOBAL）；stMode 开启 ST 声明表模式
    explicit VarTableWidget(bool global, QWidget* parent = nullptr,
                            bool stMode = false);

    void SetVars(const std::vector<ladderapp::VarDecl>& vars);
    std::vector<ladderapp::VarDecl> Vars() const;

    // 变量名列表（按行序），供补全/引用
    QStringList Names() const;

signals:
    void changed();

private:
    void addRow(const ladderapp::VarDecl& v);
    void onCellChanged(int row, int col);
    void moveSelected(int delta);

    QTableWidget* m_table{nullptr};
    bool m_global{false};
    bool m_stMode{false};
    bool m_updating{false};
    // 列索引（未启用的列为 -1，读写处都先判）
    int m_colName{0};
    int m_colCls{1};
    int m_colAddr{-1};
    int m_colType{2};
    int m_colInit{3};
    int m_colRetain{-1};
    int m_colConst{-1};
    int m_colAccess{-1};
    int m_colComment{-1};
    int m_colAttrs{-1};
};
