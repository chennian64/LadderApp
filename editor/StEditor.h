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
#include <QVector>
#include <QPair>
#include <functional>

class StEditorSidebar;

class StEditor : public QPlainTextEdit
{
    Q_OBJECT
public:
    explicit StEditor(QWidget* parent = nullptr);
    ~StEditor() override;   // 注销 EditorSettings 监听器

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

    // ---- 未声明变量引导 ----
    // 开关打开后，用户"敲完"一个标识符（敲了分隔符/回车，或离开本编辑器）
    // 就把那个词连同文档位置抛给主窗口，由主窗口拿权威的 VarScope 判断它是不是
    // 未声明变量、要不要弹"添加变量"。判定放在窗口侧是刻意的：编辑器里的那份
    // 名单是 debounce 出来的，敲得快的用户会在名单刷新前就敲完分隔符，
    // 放在这边判会漏报。
    void SetUndeclaredPromptEnabled(bool on);
    bool UndeclaredPromptEnabled() const { return m_promptUndeclared; }
    // 主动抛一次检测（失焦/切页签时用，避免用户敲完直接切走就不管了）
    void CheckUndeclaredAtCursor();

    // ---- 在线监控运行值（CODESYS 式内联芯片）----
    // values：变量名 -> 已格式化的值文本。格式化在调用侧做（那里才知道值形态与
    // 声明类型）：芯片若只拿整数视图，REAL 会丢小数、STRING/WSTRING 会显示成 0。
    void SetLiveValues(const QMap<QString, QString>& values);
    // 监视帧的共用入口：表已按小写名建好（宿主一帧只建一次）。QMap 隐式共享，
    // 各页签拿到的是同一份数据，比较与赋值都不再按变量数摊钱。
    void SetLiveValuesLowered(const QMap<QString, QString>& values);

    // 悬停符号提示提供者（宿主按当前 POU 作用域返回变量/POU/成员声明摘要；
    // 在线监控态叠加当前实时值）
    using SymbolHoverProvider = std::function<QString(const QString& ident)>;
    void SetSymbolHoverProvider(SymbolHoverProvider provider);
    QString SymbolTooltipFor(const QString& ident) const;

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
    // 右键「运行到光标」：以右键处的光标行为准（一次性断点 + 继续，逻辑在宿主）
    void runToCursorRequested();
    // 转到定义（F12 / 右键）：以光标下标识符为准，交由宿主定位声明/POU/TYPE
    void goToDefinitionRequested(const QString& ident);
    // 查找交叉引用（右键）：以光标下标识符为准，交给宿主打开交叉引用表
    void findReferencesRequested(const QString& ident);
    // 用户敲完一个标识符（word = 原文，line/col = 0 基文档位置）
    void wordCommitted(const QString& word, int line, int col);

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void paintEvent(QPaintEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;
    bool viewportEvent(QEvent* e) override;

private slots:
    void updateSidebarViewport();
    void onSidebarClicked(int line, bool onBreakpointColumn);
    void insertCompletion(const QString& completion);

private:
    void ApplyEnvironment();   // 套用 EditorSettings 的字体/缩进/换行（含行号栏刷新）
    void updatePauseHighlight();
    void updateCompleter(bool dotTriggered, bool autoTriggered = false);
    void lineBeforeCursor(QString* word, int* dotPos) const;  // 光标前词与点位置
    QString identAtCursor(const QTextCursor& cursor) const;
    QString qualifiedIdentAtCursor(const QTextCursor& cursor) const;
    bool isInsideCommentOrString(int pos) const;
    void appendBracketHighlights(QList<QTextEdit::ExtraSelection>& sels, bool dark) const;
    void appendSameWordHighlights(QList<QTextEdit::ExtraSelection>& sels, bool dark) const;
    void toggleLineComment();
    // 光标左侧的词是否"已敲完"（刚敲了分隔符/回车，或焦点将失），是则抛出
    void notifyWordCommitted(const QString& separator);

    void rebuildIdentCache() const;

    StEditorSidebar* m_sidebar{nullptr};
    QSet<int> m_breakpoints;      // 1 基文档行
    bool m_breakpointsEnabled{true};
    int m_pauseLine{0};           // 0=无
    QMap<QString, QString> m_liveValues;    // 在线监控快照（小写名→已格式化文本；空=不显示）
    SymbolHoverProvider m_hoverProvider;

    // 文本标识符缓存（textChanged 置脏）：避免在线监控每帧按全工程变量无差别重绘，
    // 以及 paintEvent 对每个可见行反复跑正则。
    mutable bool m_identCacheDirty{true};
    mutable QVector<QVector<QPair<QString, QString>>> m_blockIdents;  // 行号 -> [(原文, 小写)]
    mutable QSet<QString> m_docIdentsLower;                           // 文档内所有小写标识符

    QCompleter* m_completer{nullptr};
    QStringListModel* m_model{nullptr};
    QStringList m_words;                            // 工程动态词表
    QMap<QString, QStringList> m_instanceMembers;   // 实例 -> 成员

    // 未声明变量引导
    bool m_promptUndeclared{true};
    QString m_lastCommittedWord;        // 上次抛出的词（去抖：同一词不连抛）

    int m_envListenerId{-1};   // EditorSettings 监听器（析构时注销）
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
