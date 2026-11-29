#ifndef FILESELECTPOPUP_H
#define FILESELECTPOPUP_H
#include <QWidget>
#include <QTreeWidget>
#include <QLineEdit>
#include <QString>
#include "MVAIChat_global.h"

class MVAICHAT_EXPORT FileSelectPopup : public QWidget {
    Q_OBJECT
public:
    explicit FileSelectPopup(QWidget* parent = nullptr);

    void setProjectDir(const QString& dir);
    void showAt(const QPoint& globalPos);
    void setFilterPrefix(const QString& prefix);
    void setDarkTheme(bool dark);

Q_SIGNALS:
    void fileSelected(const QString& relativePath);

private:
    QTreeWidget* m_tree;
    QLineEdit* m_filterEdit;
    QString m_projectDir;
    bool m_dark{true};

    void buildFileTree();
    void filterTree(const QString& prefix);
    void onItemClicked(QTreeWidgetItem* item, int column);
    void applyTheme();
    bool eventFilter(QObject* obj, QEvent* event) override;
};
#endif
