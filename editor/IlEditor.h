#pragma once
// IL 源码编辑器：QPlainTextEdit + 行号边栏 + 当前行高亮。
// （断点/调试定位仅在 ST 编辑器；IL 编辑器保持轻量。）
#include <QPlainTextEdit>
#include <QTextBlock>
#include <QWidget>

class IlEditorSidebar;

class IlEditor : public QPlainTextEdit
{
    Q_OBJECT
public:
    explicit IlEditor(QWidget* parent = nullptr);

    void GotoLine(int line);  // 1 基跳转（消息面板定位用）
    int SidebarWidth() const;

    // 供边栏绘制访问
    QTextBlock FirstVisibleBlock() const { return firstVisibleBlock(); }
    QRectF BlockBoundingGeometry(const QTextBlock& b) const
    {
        return blockBoundingGeometry(b);
    }
    QPointF ContentOffset() const { return contentOffset(); }
    QRectF BlockBoundingRect(const QTextBlock& b) const { return blockBoundingRect(b); }

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    void updateSidebarViewport();

    IlEditorSidebar* m_sidebar{nullptr};
};

// 行号边栏
class IlEditorSidebar : public QWidget
{
    Q_OBJECT
public:
    explicit IlEditorSidebar(IlEditor* editor);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    IlEditor* editor_;
};
