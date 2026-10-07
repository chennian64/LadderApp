#pragma once
// 变量表/交叉引用表的"拖到梯形图"支持：拖一行 = 把那个变量名拖到画布上，落成
// 常开触点（落点在梯级末端则落线圈）。载荷类型 kLdOperandMime（定义在 ladder 的
// maincontrols.h 里，接收端 DrawWidget::dropEvent 解码同一份约定）。
//
// 为什么要一个子类：Qt6 的 QAbstractItemView 已经没有 mimeData() 虚函数了，
// 自定义载荷的正经入口是 startDrag（工具箱的 ToolboxTree 就是这么干的）——
// 它同时给了我们"拖的是什么"（一行文字）和"拖的样子"（带变量的小牌子）。
#include <QDrag>
#include <QFontMetrics>
#include <QMimeData>
#include <QPainter>
#include <QPixmap>
#include <QString>
#include <QTableWidget>

#include <functional>

#include "maincontrols.h"   // kLdOperandMime（与画布侧的约定同源）

class VarDragTable : public QTableWidget
{
public:
    explicit VarDragTable(QWidget* parent = nullptr) : QTableWidget(parent)
    {
        setDragEnabled(true);
        // 只拖不放：落点在梯形图画布上，表内不做行重排（那会把声明顺序搅乱）
        setDragDropMode(QAbstractItemView::DragOnly);
        setDefaultDropAction(Qt::CopyAction);
    }

    // "这一行是哪个变量"由宿主给：各表的列布局不同（声明表在四列模式与 ST 模式下
    // 连名称列的下标都不一样），把列号固化进来会在换模式后悄悄指错列。
    std::function<QString(int row)> nameOfRow;

protected:
    void startDrag(Qt::DropActions) override
    {
        if (!nameOfRow || selectionModel() == nullptr) return;
        const QModelIndexList sel = selectionModel()->selectedIndexes();
        const int row = sel.isEmpty() ? currentRow() : sel.first().row();
        if (row < 0) return;
        const QString name = nameOfRow(row).trimmed();
        if (name.isEmpty()) return;   // 空名行拖不动（拖出去也没有意义）

        auto* mime = new QMimeData;
        mime->setData(QLatin1String(kLdOperandMime), name.toUtf8());
        mime->setText(name);   // 拖进别的程序（编辑器/记事本）时有个可读的兜底

        auto* drag = new QDrag(this);
        drag->setMimeData(mime);
        // 拖动时随身带一枚写着变量名的小牌子：落点还没到，先让人看清拖的是哪个
        const QFontMetrics fm(font());
        QPixmap pm(fm.horizontalAdvance(name) + 14, fm.height() + 8);
        pm.fill(Qt::transparent);
        {
            QPainter p(&pm);
            p.setPen(palette().color(QPalette::WindowText));
            p.drawText(pm.rect(), Qt::AlignCenter, name);
        }
        drag->setPixmap(pm);
        drag->setHotSpot(QPoint(pm.width() / 2, pm.height() / 2));
        drag->exec(Qt::CopyAction);
    }
};
