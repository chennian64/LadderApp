#include "ProjectContext.h"
#include <QFileInfo>

ProjectContext::ProjectContext(QObject* parent) : QObject(parent) {}

QString ProjectContext::defaultNameForDir(const QString& dir) {
    return QFileInfo(dir).fileName();
}

void ProjectContext::setProject(const QString& dir) {
    _projectDir = dir;
    QString name = customName(dir);
    _projectName = name.isEmpty() ? defaultNameForDir(dir) : name;
    Q_EMIT projectChanged(_projectDir, _projectName);
}

void ProjectContext::switchProject(const QString& dir) {
    _projectSwitching = true;
    setProject(dir);
    _projectSwitching = false;
}

void ProjectContext::setCustomName(const QString& dir, const QString& name) {
    if (name.isEmpty()) _projectCustomNames.remove(dir);
    else _projectCustomNames[dir] = name;
    if (dir == _projectDir) _projectName = name.isEmpty() ? defaultNameForDir(dir) : name;
}

QString ProjectContext::customName(const QString& dir) const {
    return _projectCustomNames.value(dir);
}
