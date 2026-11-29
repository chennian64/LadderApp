#ifndef FILETREEFILTER_H
#define FILETREEFILTER_H

#include <QWidget>
#include <QRegularExpression>
#include <QSet>
#include <QQueue>
#include <QPersistentModelIndex>
#include "MVAIChat_global.h"

class QFileSystemModel;
class QTreeView;
class QLineEdit;
class QToolButton;
class QTimer;
template <typename T> class QFutureWatcher;

/**
 * @brief 文件树搜索过滤控件
 *
 * 三阶段异步：
 * ① 后台线程 QDirIterator 扫描文件系统
 * ② 增量 fetchMore 拉取需要的目录
 * ③ 增量 setRowHidden 应用过滤
 * 全程不阻塞 UI。
 */
class MVAICHAT_EXPORT FileTreeFilter : public QWidget
{
    Q_OBJECT
public:
    explicit FileTreeFilter(QWidget* parent = nullptr);
    ~FileTreeFilter() override;

    void bind(QFileSystemModel* model, QTreeView* view);
    void setDarkTheme(bool dark);
    QString text() const;
    void retrigger();
    // 语言切换时刷新搜索框 placeholder 与三个 toggle 按钮 tooltip
    void retranslateUi();

Q_SIGNALS:
    void filterTextChanged(const QString& text);

public slots:
    void clear();

private slots:
    void onTextChanged(const QString& text);
    void onRegexToggled(bool checked);
    void onDebounceTimeout();
    void onScanFinished();
    void onProcessChunk();

private:
    // ---- 阶段实现 ----
    void beginPhaseFetch();
    void beginPhaseApply();
    void walkFetchMore(const QPersistentModelIndex& parent, int& remaining);
    void walkApply(const QPersistentModelIndex& parent,
                   const QSet<QString>& mustShow,
                   QSet<QString>& childMatch,
                   int& remaining);

    void startShowAll();
    void processShowAllChunk();
    void collectAncestors(const QString& path, QSet<QString>& ancestors);

    // ---- 控件 ----
    QLineEdit*   _searchBox{nullptr};
    QToolButton* _regexToggle{nullptr};
    QToolButton* _wholeWordToggle{nullptr};
    QToolButton* _caseToggle{nullptr};
    QTimer*      _debounce{nullptr};

    // ---- 异步扫描 ----
    QFutureWatcher<QSet<QString>>* _watcher{nullptr};
    QSet<QString> _cachedMatches;
    QString   _pendingPattern;
    bool      _pendingUseRegex{false};
    bool      _pendingWholeWord{false};
    bool      _pendingCaseSensitive{false};
    QString   _rootPath;

    // ---- 目标 ----
    QFileSystemModel* _model{nullptr};
    QTreeView*        _view{nullptr};

    // ---- 状态 ----
    bool _useRegex{false};
    bool _wholeWord{false};
    bool _caseSensitive{false};
    bool _scanning{false};

    // ---- 增量处理 ----
    enum Phase { Idle, Fetching, Applying };
    Phase _phase{Idle};

    QQueue<QPersistentModelIndex> _workQueue;

    // 共享给 apply 阶段
    QSet<QString> _mustShow;
    QSet<QString> _childMatch;

    // showAll
    bool      _inShowingAll{false};
    QQueue<QPersistentModelIndex> _showAllQueue;

    static constexpr int _chunkSize = 300;
};

#endif // FILETREEFILTER_H
