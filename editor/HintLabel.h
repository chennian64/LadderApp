// 提示行标签：能缩、会省略，完整说明放 tooltip。
//
// 为什么需要它：不换行的 QLabel，其 minimumSizeHint 就是整段文字的宽度。工具栏或整页
// 里塞一句长提示，这一页的最小宽度就跟着变成"整段文字那么宽"，而 QTabWidget 会把当前
// 页的最小宽度传给主窗口 —— 窗口再也缩不回来，别的停靠面板被压成一条缝、工具栏被切掉。
// 本控件把宽度从最小宽度里摘出去（size policy = Ignored），显示时按可用宽度打省略号，
// 完整文本留在 tooltip 里。
//
// 用法：HintLabel 的文本一律走 setFullText() —— 直接调 QLabel::setText() 只会改显示，
// 省略与 tooltip 都还按旧文本走。
#pragma once

#include <QLabel>
#include <QResizeEvent>
#include <QSizePolicy>
#include <QString>

// 注意：没有 Q_OBJECT —— 这是个 header-only 小控件（无信号槽），加了反而会要求 moc
// 产物，而 AUTOMOC 只扫目标源码清单里的文件。
class HintLabel : public QLabel
{
public:
    explicit HintLabel(QWidget* parent = nullptr) : QLabel(parent) { init(QString()); }

    HintLabel(const QString& full, QWidget* parent = nullptr) : QLabel(parent) { init(full); }

    // 完整文本（未省略的原文）
    QString fullText() const { return m_full; }

    void setFullText(const QString& text)
    {
        m_full = text;
        setToolTip(text);
        refresh();
    }

    // 宽度不参与最小宽度计算，高度照旧（跟随字体与页边距）
    QSize minimumSizeHint() const override
    {
        return QSize(0, QLabel::minimumSizeHint().height());
    }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QLabel::resizeEvent(e);
        refresh();
    }

private:
    void init(const QString& text)
    {
        setObjectName(QStringLiteral("hintLabel"));   // 与其余页签同一套提示行配色
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        setMinimumWidth(0);
        m_full = text;
        setToolTip(text);
        refresh();
    }

    void refresh()
    {
        const QString shown = fontMetrics().elidedText(m_full, Qt::ElideRight, width());
        if (shown != text()) setText(shown);   // 加比较：免 setText -> 重排 -> 再进来的回环
    }

    QString m_full;
};
