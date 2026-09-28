#pragma once
// ST 源码编辑器组件：QPlainTextEdit + 左侧边栏（断点列 + 行号列）+ 代码补全
// + 调试暂停行高亮。
// - 断点：点击边栏断点列切换（1 基文档行号），breakpointsChanged 通知外部
//   （调试器映射为 (段,Op) 断点）。
// - 补全：词表前缀补全（变量/关键字/类型/POU 名）+ "实例." 成员点补全
//  （FB 实例 -> VAR_INPUT/OUTPUT 成员）。输入字母数字自动弹、Ctrl+Space 强制弹。
// - 暂停行：SetPauseLine 设置当前暂停行（黄色背景 + 边栏箭头），0 清除。
#include <QPlainTextEdit>
#include <QSet>
#include <QCompleter>
#include <QFont>
#include <QStringListModel>
#include <QMap>
#include <QTextBlock>

class StEditorSidebar;

// ST 源码的等宽字体：StEditor 正文和 PouDeclPane 的文本视图共用一份，
// 免得两处各自写死、切换视图时字宽对不上。
QFont StEditorFont();

class StEditor : public QPlainTextEdit
{
    Q_OBJECT
public:
    explicit StEditor(QWidget* parent = nullptr);

    // ---- 断点 ----
    QSet<int> Breakpoints() const { return m_breakpoints; }  // 1 基文档行
    bool HasBreakpoint(int line) const { return m_breakpoints.contains(line); }
    void SetBreakpoint(int line, bool on);
    void ClearBreakpoints();
    void SetBreakpointsEnabled(bool on);  // 调试未激活时可禁用切换

    // ---- 调试暂停行（0=清除）----
    void SetPauseLine(int line);
    int PauseLine() const { return m_pauseLine; }

    // ---- 补全 ----
    // 全量词表（变量/关键字/类型/POU 名；关键字类型已内置，此为工程侧动态词）
    void SetCompletionWords(const QStringList& words);
    // FB 实例名 -> 成员名列表（VAR_INPUT+VAR_OUTPUT），"实例." 触发点补全
    void SetInstanceMembers(const QMap<QString, QStringList>& members);

    // ---- 在线监控运行值（CODESYS 式内联芯片）----
    // values：变量名 -> 已格式化的值文本。格式化在调用侧做（那里才知道值形态与
    // 声明类型）：芯片若只拿整数视图，REAL 会丢小数、STRING/WSTRING 会显示成 0。
    void SetLiveValues(const QMap<QString, QString>& values);

    int SidebarWidth() const;

    // 供边栏绘制访问（QPlainTextEdit protected 成员的公有包装）
    QTextBlock FirstVisibleBlock() const { return firstVisibleBlock(); }
    QRectF BlockBoundingGeometry(const QTextBlock& b) const
    {
        return blockBoundingGeometry(b);
    }
    QPointF ContentOffset() const { return contentOffset(); }
    QRectF BlockBoundingRect(const QTextBlock& b) const
    {
        return blockBoundingRect(b);
    }

signals:
    void breakpointsChanged();
    void pauseLineChanged(int line);

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void paintEvent(QPaintEvent* e) override;

private slots:
    void updateSidebarViewport();
    void onSidebarClicked(int line, bool onBreakpointColumn);
    void insertCompletion(const QString& completion);

private:
    void updatePauseHighlight();
    void updateCompleter(bool dotTriggered);
    void lineBeforeCursor(QString* word, int* dotPos) const;  // 光标前词与点位置
    void drawLiveValues();                                    // 视口内联值芯片

    StEditorSidebar* m_sidebar{nullptr};
    QSet<int> m_breakpoints;      // 1 基文档行
    bool m_breakpointsEnabled{true};
    int m_pauseLine{0};           // 0=无
    QMap<QString, QString> m_liveValues;    // 在线监控快照（名称→已格式化文本；空=不显示）

    QCompleter* m_completer{nullptr};
    QStringListModel* m_model{nullptr};
    QStringList m_words;                            // 工程动态词表
    QMap<QString, QStringList> m_instanceMembers;   // 实例 -> 成员
};

// 左侧边栏：断点列（点击切换）+ 行号列 + 暂停行箭头
class StEditorSidebar : public QWidget
{
    Q_OBJECT
public:
    explicit StEditorSidebar(StEditor* editor);

signals:
    void clicked(int line, bool onBreakpointColumn);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    StEditor* editor_;
};
