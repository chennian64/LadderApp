#include "FileSelectPopup.h"
#include "SvgLoader.hpp"
#include <QDirIterator>
#include <QFileInfo>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QEvent>
#include <QKeyEvent>
#include <QApplication>
#include <QScreen>
#include <functional>

FileSelectPopup::FileSelectPopup(QWidget* parent)
    : QWidget(parent, Qt::Popup | Qt::FramelessWindowHint)
{
    m_dark = SVGLoader::getSystemColor().value() > 100;

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_filterEdit = new QLineEdit(this);
    m_filterEdit->setPlaceholderText(QStringLiteral("Filter files..."));
    layout->addWidget(m_filterEdit);

    m_tree = new QTreeWidget(this);
    m_tree->setHeaderHidden(true);
    m_tree->setMaximumHeight(300);
    layout->addWidget(m_tree);

    setFixedWidth(400);
    setAttribute(Qt::WA_DeleteOnClose, false);

    applyTheme();

    connect(m_tree, &QTreeWidget::itemClicked, this, &FileSelectPopup::onItemClicked);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &FileSelectPopup::filterTree);

    m_filterEdit->installEventFilter(this);
    m_tree->installEventFilter(this);
}

void FileSelectPopup::setDarkTheme(bool dark)
{
    m_dark = dark;
    applyTheme();
}

void FileSelectPopup::applyTheme()
{
    if (m_dark) {
        m_filterEdit->setStyleSheet(
            QStringLiteral("QLineEdit{padding:4px 8px;border:1px solid #555;background:#2d2d2d;color:#eee;}"));
        m_tree->setStyleSheet(
            QStringLiteral("QTreeWidget{border:1px solid #555;background:#2d2d2d;color:#eee;}"
                           "QTreeWidget::item:selected{background:#0078d4;color:#fff;}"
                           "QTreeWidget::item:hover{background:#3d3d3d;}"));
    } else {
        m_filterEdit->setStyleSheet(
            QStringLiteral("QLineEdit{padding:4px 8px;border:1px solid #c0c0c0;background:#ffffff;color:#333;}"));
        m_tree->setStyleSheet(
            QStringLiteral("QTreeWidget{border:1px solid #c0c0c0;background:#ffffff;color:#333;}"
                           "QTreeWidget::item:selected{background:#0078d7;color:#fff;}"
                           "QTreeWidget::item:hover{background:#e8e8e8;}"));
    }
}

void FileSelectPopup::setProjectDir(const QString& dir)
{
    if (m_projectDir != dir) {
        m_projectDir = dir;
        buildFileTree();
    }
}

void FileSelectPopup::showAt(const QPoint& globalPos)
{
    if (m_projectDir.isEmpty()) return;
    m_dark = SVGLoader::getSystemColor().value() > 100;
    applyTheme();
    move(globalPos);
    show();
    m_filterEdit->setFocus();
}

void FileSelectPopup::setFilterPrefix(const QString& prefix)
{
    m_filterEdit->setText(prefix);
}

void FileSelectPopup::buildFileTree()
{
    m_tree->clear();
    if (m_projectDir.isEmpty()) return;

    static const QStringList excludeDirs = {
        QStringLiteral(".git"), QStringLiteral("node_modules"),
        QStringLiteral("build"), QStringLiteral("__pycache__"),
        QStringLiteral(".vs"), QStringLiteral("CMakeFiles")
    };

    QColor dirColor = m_dark ? QColor(180, 180, 180) : QColor(80, 80, 80);
    QColor fileColor = m_dark ? QColor(200, 200, 200) : QColor(40, 40, 40);

    QDirIterator it(m_projectDir, QDir::Files | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    QTreeWidgetItem* lastDirItem = nullptr;
    QString lastDirPath;

    while (it.hasNext()) {
        QString absPath = it.next();
        QString relPath = QDir(m_projectDir).relativeFilePath(absPath);

        bool skip = false;
        for (const auto& excl : excludeDirs) {
            if (relPath.startsWith(excl + QStringLiteral("/")) || relPath.startsWith(excl + QStringLiteral("\\"))) {
                skip = true;
                break;
            }
        }
        if (skip) continue;

        QFileInfo fi(absPath);
        QString dirPart = fi.path() == QStringLiteral(".") ? QString() : QDir(m_projectDir).relativeFilePath(fi.path());

        QTreeWidgetItem* parentItem = nullptr;
        if (!dirPart.isEmpty() && dirPart != lastDirPath) {
            QStringList parts = dirPart.split(QStringLiteral("/"), Qt::SkipEmptyParts);
            QTreeWidgetItem* cur = nullptr;
            QString accumulated;
            for (const auto& part : parts) {
                accumulated = accumulated.isEmpty() ? part : accumulated + QStringLiteral("/") + part;
                bool found = false;
                int childCount = cur ? cur->childCount() : m_tree->topLevelItemCount();
                for (int i = 0; i < childCount; ++i) {
                    QTreeWidgetItem* child = cur ? cur->child(i) : m_tree->topLevelItem(i);
                    if (child->text(0) == part && child->data(0, Qt::UserRole).toString() == QStringLiteral("dir")) {
                        cur = child;
                        found = true;
                        break;
                    }
                }
                if (!found) {
                    QTreeWidgetItem* dirItem = new QTreeWidgetItem({part});
                    dirItem->setData(0, Qt::UserRole, QStringLiteral("dir"));
                    dirItem->setForeground(0, dirColor);
                    if (cur) cur->addChild(dirItem);
                    else m_tree->addTopLevelItem(dirItem);
                    cur = dirItem;
                }
            }
            parentItem = cur;
            lastDirItem = cur;
            lastDirPath = dirPart;
        } else if (dirPart == lastDirPath) {
            parentItem = lastDirItem;
        }

        QTreeWidgetItem* fileItem = new QTreeWidgetItem({fi.fileName()});
        fileItem->setData(0, Qt::UserRole, QStringLiteral("file"));
        fileItem->setData(0, Qt::UserRole + 1, relPath);
        fileItem->setForeground(0, fileColor);
        fileItem->setToolTip(0, relPath);

        if (parentItem) parentItem->addChild(fileItem);
        else m_tree->addTopLevelItem(fileItem);
    }

    m_tree->expandAll();
}

void FileSelectPopup::filterTree(const QString& prefix)
{
    if (prefix.isEmpty()) {
        m_tree->collapseAll();
        std::function<void(QTreeWidgetItem*)> showAll = [&](QTreeWidgetItem* item) {
            item->setHidden(false);
            for (int j = 0; j < item->childCount(); ++j)
                showAll(item->child(j));
        };
        for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
            showAll(m_tree->topLevelItem(i));
        return;
    }

    // Recursive helper to apply filter; returns whether any descendant (or self) is visible
    std::function<bool(QTreeWidgetItem*)> applyFilter = [&](QTreeWidgetItem* item) -> bool {
        bool isFile = item->data(0, Qt::UserRole).toString() == QStringLiteral("file");
        bool isDir  = item->data(0, Qt::UserRole).toString() == QStringLiteral("dir");
        if (isFile) {
            bool match = item->toolTip(0).contains(prefix, Qt::CaseInsensitive);
            item->setHidden(!match);
            return match;
        } else if (isDir) {
            bool anyVisible = false;
            for (int j = 0; j < item->childCount(); ++j) {
                if (applyFilter(item->child(j)))
                    anyVisible = true;
            }
            item->setHidden(!anyVisible);
            if (anyVisible)
                item->setExpanded(true);
            return anyVisible;
        } else {
            // Other types — keep visible if any child is visible
            bool anyVisible = false;
            for (int j = 0; j < item->childCount(); ++j) {
                if (applyFilter(item->child(j)))
                    anyVisible = true;
            }
            item->setHidden(!anyVisible);
            return anyVisible;
        }
    };

    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        applyFilter(m_tree->topLevelItem(i));
    }
}

void FileSelectPopup::onItemClicked(QTreeWidgetItem* item, int /*column*/)
{
    if (item->data(0, Qt::UserRole).toString() != QStringLiteral("file")) return;
    QString relPath = item->data(0, Qt::UserRole + 1).toString();
    // 已知风险：emit fileSelected 可能触发上层再次操作 UI 控件（如切换焦点、展开列表），
    // 间接导致 FileSelectPopup 再次收到事件，形成递归。当前通过 hide() 及时隐藏弹窗
    // 并阻断事件链以规避风险；上层应避免在 fileSelected 槽中同步操作本弹窗。
    emit fileSelected(relPath);
    hide();
}

bool FileSelectPopup::eventFilter(QObject* obj, QEvent* event)
{
    if (event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            hide();
            return true;
        }
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            QTreeWidgetItem* cur = m_tree->currentItem();
            if (cur) onItemClicked(cur, 0);
            return true;
        }
        if (ke->key() == Qt::Key_Up || ke->key() == Qt::Key_Down) {
            QApplication::sendEvent(m_tree, ke);
            return true;
        }
    }
    if (event->type() == QEvent::FocusOut && !hasFocus()) {
        hide();
        return true;
    }
    return QWidget::eventFilter(obj, event);
}
