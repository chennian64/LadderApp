#include "FileTreeFilter.h"

#include <QFileSystemModel>
#include <QTreeView>
#include <QLineEdit>
#include <QToolButton>
#include <QTimer>
#include <QHBoxLayout>
#include <QDirIterator>
#include <QFutureWatcher>
#include <QtConcurrent>
#include <QFileInfo>

// ---------------------------------------------------------------------------
// 构造 / 析构
// ---------------------------------------------------------------------------

FileTreeFilter::FileTreeFilter(QWidget* parent)
    : QWidget(parent)
{
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(2, 0, 2, 0);
    lay->setSpacing(2);

    // 搜索框
    _searchBox = new QLineEdit(this);
    _searchBox->setPlaceholderText(tr("Filter files..."));
    _searchBox->setClearButtonEnabled(true);
    lay->addWidget(_searchBox, 1);

    // 正则 .*  全字匹配 Ab  大小写 Aa
    _regexToggle     = new QToolButton(this);
    _wholeWordToggle = new QToolButton(this);
    _caseToggle      = new QToolButton(this);
    _regexToggle->setText(QStringLiteral(".*"));
    _wholeWordToggle->setText(QStringLiteral("Ab"));
    _caseToggle->setText(QStringLiteral("Aa"));
    _regexToggle->setCheckable(true);
    _wholeWordToggle->setCheckable(true);
    _caseToggle->setCheckable(true);
    _regexToggle->setToolTip(tr("Regex"));
    _wholeWordToggle->setToolTip(tr("Whole word"));
    _caseToggle->setToolTip(tr("Case sensitive (off=ignore case)"));
    lay->addWidget(_regexToggle);
    lay->addWidget(_wholeWordToggle);
    lay->addWidget(_caseToggle);

    // 防抖
    _debounce = new QTimer(this);
    _debounce->setSingleShot(true);
    _debounce->setInterval(200);
    connect(_debounce, &QTimer::timeout, this, &FileTreeFilter::onDebounceTimeout);

    // 异步扫描
    _watcher = new QFutureWatcher<QSet<QString>>(this);
    connect(_watcher, &QFutureWatcher<QSet<QString>>::finished,
            this, &FileTreeFilter::onScanFinished);

    // 输入
    connect(_searchBox, &QLineEdit::textChanged,
            this, &FileTreeFilter::onTextChanged);
    connect(_regexToggle, &QToolButton::toggled,
            this, &FileTreeFilter::onRegexToggled);
    connect(_wholeWordToggle, &QToolButton::toggled, this, [this](bool v){
        _wholeWord = v; _debounce->start();
    });
    connect(_caseToggle, &QToolButton::toggled, this, [this](bool v){
        _caseSensitive = v; _debounce->start();
    });
}

FileTreeFilter::~FileTreeFilter()
{
    if (_watcher && _watcher->isRunning())
        _watcher->waitForFinished();
}

void FileTreeFilter::bind(QFileSystemModel* model, QTreeView* view)
{
    _model = model;
    _view  = view;
    if (model)
        _rootPath = model->rootPath();
}

void FileTreeFilter::setDarkTheme(bool dark)
{
    const QString sb = dark
        ? QStringLiteral("QLineEdit{background:#3c3c3c;border:1px solid #555;border-radius:3px;"
                         "padding:2px 4px;font-size:11px;color:#ccc}"
                         "QLineEdit:focus{border-color:#0078d7}")
        : QStringLiteral("QLineEdit{background:#f5f5f5;border:1px solid #ccc;border-radius:3px;"
                         "padding:2px 4px;font-size:11px;color:#333}"
                         "QLineEdit:focus{border-color:#0078d7}");
    _searchBox->setStyleSheet(sb);
}

void FileTreeFilter::clear()
{
    _searchBox->clear();
}

QString FileTreeFilter::text() const
{
    return _searchBox->text();
}

void FileTreeFilter::retrigger()
{
    _debounce->start();
}

void FileTreeFilter::retranslateUi()
{
    _searchBox->setPlaceholderText(_scanning ? tr("Scanning...") : tr("Filter files..."));
    _regexToggle->setToolTip(tr("Regex"));
    _wholeWordToggle->setToolTip(tr("Whole word"));
    _caseToggle->setToolTip(tr("Case sensitive (off=ignore case)"));
}

// ---------------------------------------------------------------------------
// 槽
// ---------------------------------------------------------------------------

void FileTreeFilter::onTextChanged(const QString& text)
{
    Q_EMIT filterTextChanged(text);
    _debounce->start();
}

void FileTreeFilter::onRegexToggled(bool checked)
{
    _useRegex = checked;
    _debounce->start();
}

// ---------------------------------------------------------------------------
// onDebounceTimeout
// ---------------------------------------------------------------------------

void FileTreeFilter::onDebounceTimeout()
{
    if (!_model || !_view) return;

    const QString pattern = _searchBox->text().trimmed();
    _rootPath = _model->rootPath();

    _phase = Idle;
    _workQueue.clear();
    _inShowingAll = false;
    _showAllQueue.clear();

    if (pattern.isEmpty()) {
        if (_watcher->isRunning())
            _watcher->cancel();
        _scanning = false;
        startShowAll();
        _searchBox->setPlaceholderText(tr("Filter files..."));
        return;
    }

    if (_scanning && pattern == _pendingPattern
        && _useRegex == _pendingUseRegex
        && _wholeWord == _pendingWholeWord
        && _caseSensitive == _pendingCaseSensitive)
        return;

    if (_watcher->isRunning())
        _watcher->cancel();

    _scanning = true;
    _pendingPattern = pattern;
    _pendingUseRegex = _useRegex;
    _pendingWholeWord = _wholeWord;
    _pendingCaseSensitive = _caseSensitive;
    _cachedMatches.clear();
    _searchBox->setPlaceholderText(tr("Scanning..."));

    const bool      useRegex       = _useRegex;
    const bool      wholeWord      = _wholeWord;
    const bool      caseSensitive  = _caseSensitive;
    const QString   rootPath       = _rootPath;

    QFuture<QSet<QString>> future = QtConcurrent::run(
        [rootPath, pattern, useRegex, wholeWord, caseSensitive]() -> QSet<QString>
    {
        QSet<QString> matching;

        if (useRegex) {
            QRegularExpression rx(pattern);
            if (!rx.isValid()) return matching;
            if (!caseSensitive)
                rx.setPatternOptions(rx.patternOptions() | QRegularExpression::CaseInsensitiveOption);

            QDirIterator it(rootPath,
                QDir::AllEntries | QDir::NoDotAndDotDot,
                QDirIterator::Subdirectories);
            while (it.hasNext()) {
                it.next();
                if (rx.match(it.fileName()).hasMatch())
                    matching.insert(it.filePath());
            }
        } else if (wholeWord) {
            // 全字匹配：文件名完全等于 pattern
            if (caseSensitive) {
                QDirIterator it(rootPath,
                    QDir::AllEntries | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
                while (it.hasNext()) {
                    it.next();
                    if (it.fileName() == pattern)
                        matching.insert(it.filePath());
                }
            } else {
                const QString lower = pattern.toLower();
                QDirIterator it(rootPath,
                    QDir::AllEntries | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
                while (it.hasNext()) {
                    it.next();
                    if (it.fileName().toLower() == lower)
                        matching.insert(it.filePath());
                }
            }
        } else {
            // 普通子串匹配
            if (caseSensitive) {
                QDirIterator it(rootPath,
                    QDir::AllEntries | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
                while (it.hasNext()) {
                    it.next();
                    if (it.fileName().contains(pattern, Qt::CaseSensitive))
                        matching.insert(it.filePath());
                }
            } else {
                const QString lower = pattern.toLower();
                QDirIterator it(rootPath,
                    QDir::AllEntries | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
                while (it.hasNext()) {
                    it.next();
                    if (it.fileName().toLower().contains(lower))
                        matching.insert(it.filePath());
                }
            }
        }

        return matching;
    });

    _watcher->setFuture(future);
}

// ---------------------------------------------------------------------------
// onScanFinished
// ---------------------------------------------------------------------------

void FileTreeFilter::onScanFinished()
{
    if (!_model || !_view || !_watcher->isFinished())
        return;

    _cachedMatches = _watcher->result();
    _scanning = false;
    _searchBox->setPlaceholderText(tr("Filter files..."));

    if (_pendingUseRegex) {
        QRegularExpression rx(_pendingPattern);
        if (!rx.isValid()) {
            startShowAll();
            return;
        }
    }

    _mustShow = _cachedMatches;
    for (const QString& p : _cachedMatches)
        collectAncestors(p, _mustShow);

    _childMatch.clear();
    beginPhaseFetch();
}

// ---------------------------------------------------------------------------
// Phase: Fetch
// ---------------------------------------------------------------------------

void FileTreeFilter::beginPhaseFetch()
{
    _phase = Fetching;
    _workQueue.clear();
    _workQueue.enqueue(_view->rootIndex());
    QTimer::singleShot(0, this, &FileTreeFilter::onProcessChunk);
}

void FileTreeFilter::walkFetchMore(const QPersistentModelIndex& parent, int& remaining)
{
    if (!parent.isValid()) return;
    const int rows = _model->rowCount(parent);
    if (rows == 0) return;

    for (int r = 0; r < rows && remaining > 0; ++r) {
        QModelIndex idx = _model->index(r, 0, parent);
        if (_model->isDir(idx)) {
            const QString fp = _model->filePath(idx);
            if (_mustShow.contains(fp)) {
                if (_model->canFetchMore(idx))
                    _model->fetchMore(idx);
            }
            if (_model->rowCount(idx) > 0)
                _workQueue.enqueue(QPersistentModelIndex(idx));
            --remaining;
        } else {
            --remaining;
        }
    }
}

// ---------------------------------------------------------------------------
// Phase: Apply
// ---------------------------------------------------------------------------

void FileTreeFilter::beginPhaseApply()
{
    _phase = Applying;
    _workQueue.clear();
    _workQueue.enqueue(_view->rootIndex());
    _childMatch.clear();
    _view->collapseAll();
    QTimer::singleShot(0, this, &FileTreeFilter::onProcessChunk);
}

void FileTreeFilter::walkApply(const QPersistentModelIndex& parent,
                               const QSet<QString>& mustShow,
                               QSet<QString>& childMatch,
                               int& remaining)
{
    if (!parent.isValid()) return;
    const int rows = _model->rowCount(parent);
    if (rows == 0) return;

    for (int r = 0; r < rows && remaining > 0; ++r) {
        QModelIndex idx = _model->index(r, 0, parent);
        const QString filePath = _model->filePath(idx);
        const bool isDir = _model->isDir(idx);

        if (isDir) {
            if (_model->rowCount(idx) > 0)
                _workQueue.enqueue(QPersistentModelIndex(idx));

            const bool selfMatch = mustShow.contains(filePath);
            const bool hasChild  = childMatch.contains(filePath);
            bool visible;
            if (_model->rowCount(idx) == 0 && _model->canFetchMore(idx))
                visible = selfMatch;  // 未加载 → 保留可见
            else
                visible = selfMatch || hasChild;

            _view->setRowHidden(r, parent, !visible);
            if (visible && parent.isValid()) {
                childMatch.insert(_model->filePath(parent));
                _view->expand(parent);
            }
            --remaining;
        } else {
            const bool match = mustShow.contains(filePath);
            _view->setRowHidden(r, parent, !match);
            if (match && parent.isValid()) {
                childMatch.insert(_model->filePath(parent));
                _view->expand(parent);
            }
            --remaining;
        }
    }
}

// ---------------------------------------------------------------------------
// onProcessChunk
// ---------------------------------------------------------------------------

void FileTreeFilter::onProcessChunk()
{
    if (!_model || !_view) return;
    if (_phase == Idle) return;

    int remaining = _chunkSize;

    if (_phase == Fetching) {
        while (!_workQueue.isEmpty() && remaining > 0) {
            QPersistentModelIndex parent = _workQueue.dequeue();
            // 安全性：walkFetchMore 内部已通过 parent.isValid() 检查（行 279），
            // 即使 _model 被重置导致 QPersistentModelIndex 失效，也不会崩溃
            walkFetchMore(parent, remaining);
        }
        if (_workQueue.isEmpty()) {
            QTimer::singleShot(50, this, &FileTreeFilter::beginPhaseApply);
            return;
        }
    } else if (_phase == Applying) {
        while (!_workQueue.isEmpty() && remaining > 0) {
            QPersistentModelIndex parent = _workQueue.dequeue();
            // 安全性：walkApply 内部同样已检查 parent.isValid()，
            // 异步过程中 _model 重置不会导致崩溃
            walkApply(parent, _mustShow, _childMatch, remaining);
        }
        if (_workQueue.isEmpty()) {
            _phase = Idle;
            return;
        }
    }

    QTimer::singleShot(0, this, &FileTreeFilter::onProcessChunk);
}

// ---------------------------------------------------------------------------
// showAll
// ---------------------------------------------------------------------------

void FileTreeFilter::startShowAll()
{
    if (!_model || !_view) return;
    _view->collapseAll();
    _showAllQueue.clear();
    _showAllQueue.enqueue(_view->rootIndex());
    _inShowingAll = true;
    processShowAllChunk();
}

void FileTreeFilter::processShowAllChunk()
{
    if (!_model || !_view || !_inShowingAll) {
        _inShowingAll = false;
        return;
    }

    int remaining = _chunkSize;
    while (!_showAllQueue.isEmpty() && remaining > 0) {
        QPersistentModelIndex parent = _showAllQueue.dequeue();
        if (!parent.isValid()) continue;

        const int rows = _model->rowCount(parent);
        for (int r = 0; r < rows; ++r) {
            QModelIndex idx = _model->index(r, 0, parent);
            _view->setRowHidden(r, parent, false);
            if (_model->isDir(idx) && _model->rowCount(idx) > 0)
                _showAllQueue.enqueue(QPersistentModelIndex(idx));
        }
        --remaining;
    }

    if (_showAllQueue.isEmpty()) {
        _inShowingAll = false;
        return;
    }
    QTimer::singleShot(0, this, &FileTreeFilter::processShowAllChunk);
}

// ---------------------------------------------------------------------------
// collectAncestors
// ---------------------------------------------------------------------------

void FileTreeFilter::collectAncestors(const QString& path, QSet<QString>& ancestors)
{
    QString parent = QFileInfo(path).absolutePath();
    while (!parent.isEmpty() && parent != _rootPath) {
        ancestors.insert(parent);
        const QString next = QFileInfo(parent).absolutePath();
        if (next == parent) break;
        parent = next;
    }
    if (!_rootPath.isEmpty())
        ancestors.insert(_rootPath);
}
