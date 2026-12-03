#pragma once
// IL 源码编辑器：QPlainTextEdit + 行号边栏 + 当前行高亮。
// （断点/调试定位仅在 ST 编辑器；IL 编辑器保持轻量。）
//
// 未声明变量引导与 ST 编辑器同构：敲完标识符/失焦时抛 wordCommitted，
// 由主窗口拿权威符号表判定要不要弹"添加变量"。
#include <QPlainTextEdit>
#include <QTextBlock>
#include <QWidget>

class IlEditorSidebar;
class IlHighlighter;

class IlEditor : public QPlainTextEdit
{
    Q_OBJECT
public:
    explicit IlEditor(QWidget* parent = nullptr);
    ~IlEditor() override;   // 注销 EditorSettings 监听器

    void GotoLine(int line);  // 1 基跳转（消息面板定位用）
    bool GoToLabel(const QString& label);  // 跳转到 IL 标签（不区分大小写，可带或不带冒号）
    void GoToLineOrLabelInteractive();     // 对齐 CODESYS GoToCommand：行号或标签跳转
    void InsertLineAfter();                // 对齐 CODESYS InsertILLine：在下方插入 IL 行
    void InsertLineBefore();               // 在上方插入 IL 行
    void DeleteCurrentLine();              // 删除当前行（或选区覆盖的全部行）
    void ToggleLineComment();              // 切换当前行/选区行 (* ... *) 注释
    bool ToggleNegationOnCurrentLine();    // 对齐 CODESYS NegateCommand：LD<->LDN 等取反修饰切换
    void InsertInstructionTemplate(const QString& op); // 插入常用 IL 指令模板
    int SidebarWidth() const;
    void SetUndeclaredPromptEnabled(bool on);
    bool UndeclaredPromptEnabled() const { return m_promptUndeclared; }
    void CheckUndeclaredAtCursor();
    // 高亮器（主窗口灌"未声明变量"名单，画红色波浪下划线）
    IlHighlighter* Highlighter() const { return m_highlighter; }

    // 供边栏绘制访问
    QTextBlock FirstVisibleBlock() const { return firstVisibleBlock(); }
    QRectF BlockBoundingGeometry(const QTextBlock& b) const
    {
        return blockBoundingGeometry(b);
    }
    QPointF ContentOffset() const { return contentOffset(); }
    QRectF BlockBoundingRect(const QTextBlock& b) const { return blockBoundingRect(b); }

signals:
    // 用户敲完一个标识符（word = 原文，line/col = 0 基文档位置）
    void wordCommitted(const QString& word, int line, int col);
    // 右键「运行到光标」：以右键处的光标行为准（一次性断点 + 继续，逻辑在宿主）
    void runToCursorRequested();

protected:
    void resizeEvent(QResizeEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;

private:
    void updateSidebarViewport();
    void notifyWordCommitted(const QString& separator);

    IlEditorSidebar* m_sidebar{nullptr};
    IlHighlighter* m_highlighter{nullptr};
    bool m_promptUndeclared{true};
    QString m_lastCommittedWord;
    int m_envListenerId{-1};   // EditorSettings 监听器（字体/制表宽跟随）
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
