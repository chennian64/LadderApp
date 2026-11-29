#include "ProjectContainer.h"
#include "ChatSessionRegistry.h"
#include "FileToolEngine.h"
#include "FileChangeTracker.h"
#include "Config.hpp"
#include <QStandardPaths>

ProjectContainer::ProjectContainer(const QString& id, QObject* parent)
    : QObject(parent), _id(id)
{
    _sessions = new ChatSessionRegistry(this);
    // 每个工程独立 FileToolEngine/FileChangeTracker（修复多工程串扰：
    // 新工程没有 engine 时工具调用返回 "FileToolEngine is null"，
    // 且跨工程切换时 rebind 会把 activeProject 的 null/错误 engine 覆盖到会话 dispatcher）
    _fileToolEngine = new FileToolEngine(this);
    _fileChangeTracker = new FileChangeTracker(_fileToolEngine, this);
}

QString ProjectContainer::projectDir() const
{
    return _projectDir;
}

QString ProjectContainer::chatDir() const
{
    return (Configuration::userDataRoot().isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        : Configuration::userDataRoot()) + QStringLiteral("/chats");
}

void ProjectContainer::setProjectDir(const QString& dir)
{
    if (_projectDir == dir) return;
    _projectDir = dir;
    Q_EMIT projectDirChanged(dir);
}

void ProjectContainer::setRemoteProject(const QString& uri, const QSharedPointer<IRemoteFileSystem>& remote)
{
    _projectUri = uri;
    _remoteFs = remote;
}
