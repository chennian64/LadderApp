#ifndef PROJECTCONTEXT_H
#define PROJECTCONTEXT_H

#include <QObject>
#include <QString>
#include <QMap>
#include "MVAIChat_global.h"

class QComboBox;

/// 当前项目上下文：项目目录、显示名、用户自定义名。
class MVAICHAT_EXPORT ProjectContext : public QObject
{
    Q_OBJECT
public:
    explicit ProjectContext(QObject* parent = nullptr);

    QString projectDir() const { return _projectDir; }
    QString projectName() const { return _projectName; }
    void setProject(const QString& dir);
    void switchProject(const QString& dir);

    // 自定义名
    void setCustomName(const QString& dir, const QString& name);
    QString customName(const QString& dir) const;
    QMap<QString,QString> customNames() const { return _projectCustomNames; }
    void setCustomNames(const QMap<QString,QString>& m) { _projectCustomNames = m; }

    bool isSwitching() const { return _projectSwitching; }
    void setSwitching(bool v) { _projectSwitching = v; }

    // 推断默认显示名
    static QString defaultNameForDir(const QString& dir);

Q_SIGNALS:
    void projectChanged(const QString& dir, const QString& name);

private:
    QString _projectDir;
    QString _projectName;
    QMap<QString,QString> _projectCustomNames;
    bool _projectSwitching{false};
};

#endif // PROJECTCONTEXT_H
