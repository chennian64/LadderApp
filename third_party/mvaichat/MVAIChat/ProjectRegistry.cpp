#include "ProjectRegistry.h"
#include "ProjectContainer.h"
#include "ChatSessionRegistry.h"
#include "ChatSession.h"
#include "Remote/SshProfile.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QDebug>
#include <QStandardPaths>

ProjectRegistry::ProjectRegistry(QObject* parent)
    : QObject(parent)
{
}

ProjectContainer* ProjectRegistry::openProject(const QString& projectDir)
{
    // 已打开同一工程的则直接激活。按身份键匹配而不是按目录：远程容器的目录同样是
    // "/home/dev/app" 这种串，按目录匹配会把本地工程认成远端那台（反之亦然）。
    if (auto* p = projectByKey(projectDir)) {
        setActiveProject(p->id());
        return p;
    }
    QString id = QStringLiteral("proj_%1").arg(++_seq);
    auto* p = new ProjectContainer(id, this);
    p->setProjectDir(projectDir);
    _projects.insert(id, p);
    if (_activeId.isEmpty()) setActiveProject(id);
    Q_EMIT projectOpened(id);
    if (!_restoring) saveState();
    return p;
}

ProjectContainer* ProjectRegistry::openRemoteProject(const QString& uri, const QString& projectDir,
                                                     const QSharedPointer<IRemoteFileSystem>& remote)
{
    if (uri.isEmpty() || remote.isNull()) {
        // 没有后端句柄的"远程工程"必须拒开：容器只剩一个 POSIX 风格目录串，
        // FileToolEngine 会走本地分支把它当 D:\home\dev\app 去读写本机磁盘。
        qWarning() << "[ProjectRegistry] openRemoteProject refused: empty uri or null remote" << uri;
        return nullptr;
    }
    // 同一 uri 已打开（含断开后重连）→ 复用容器，只把后端换成新连接。
    // 重连必须换句柄：旧 SshClient 已随连接销毁，继续用它每个工具调用都失败。
    // 这里**不设活动工程**（与 openProject 的重开分支不同）：远程工程常常是"后台
    // 重连"进来的，静默把用户正在看的工程切走比什么都糟。激活由调用方走
    // onSwitchProject 那条完整路径（保存旧会话 + 应用服务 + 推前端）。
    if (auto* p = projectByKey(uri)) {
        p->setProjectDir(projectDir);
        p->setRemoteProject(uri, remote);
        if (!_restoring) saveState();
        return p;
    }
    QString id = QStringLiteral("proj_%1").arg(++_seq);
    auto* p = new ProjectContainer(id, this);
    p->setProjectDir(projectDir);
    p->setRemoteProject(uri, remote);
    _projects.insert(id, p);
    if (_activeId.isEmpty()) setActiveProject(id);
    Q_EMIT projectOpened(id);
    if (!_restoring) saveState();
    return p;
}

ProjectContainer* ProjectRegistry::project(const QString& id) const
{
    return _projects.value(id, nullptr);
}

ProjectContainer* ProjectRegistry::projectByKey(const QString& key) const
{
    if (key.isEmpty()) return nullptr;
    for (auto* p : _projects)
        if (p->key() == key) return p;
    return nullptr;
}

ProjectContainer* ProjectRegistry::projectByDir(const QString& dir) const
{
    // 只匹配本地工程（见 openProject 的同款说明）
    for (auto* p : _projects)
        if (p->projectUri().isEmpty() && p->projectDir() == dir) return p;
    return nullptr;
}

ProjectContainer* ProjectRegistry::obtainProject(const QString& dir)
{
    if (auto* p = projectByDir(dir)) return p;
    QString id = QStringLiteral("proj_%1").arg(++_seq);
    auto* p = new ProjectContainer(id, this);
    p->setProjectDir(dir);
    _projects.insert(id, p);
    Q_EMIT projectOpened(id);
    if (!_restoring) saveState();
    return p;
}

QList<ProjectContainer*> ProjectRegistry::projects() const
{
    return _projects.values();
}

void ProjectRegistry::closeProject(const QString& id)
{
    auto* p = _projects.take(id);
    if (!p) return;
    if (_activeId == id) {
        _activeId.clear();
        if (!_projects.isEmpty())
            setActiveProject(_projects.firstKey());
    }
    p->deleteLater();
    Q_EMIT projectClosed(id);
    if (!_restoring) saveState();
}

void ProjectRegistry::closeAll()
{
    for (auto* p : _projects.values())
        p->deleteLater();
    _projects.clear();
    _activeId.clear();
}

ProjectContainer* ProjectRegistry::activeProject() const
{
    return _projects.value(_activeId, nullptr);
}

void ProjectRegistry::setActiveProject(const QString& id)
{
    if (_activeId == id) return;
    _activeId = id;
    Q_EMIT activeProjectChanged(id);
    if (!_restoring) saveState();
}

QString ProjectRegistry::settingsFilePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/projects.json");
}

void ProjectRegistry::saveState()
{
    QJsonObject root;
    QJsonArray order;
    QJsonObject projectsObj;
    for (auto* p : _projects.values()) {  // QMap 按 key（proj_N）排序 ≈ 打开顺序
        const auto key = p->key();
        if (key.isEmpty()) continue;
        order.append(key);
        QJsonObject pinfo;
        // 目录与身份分别存：远程工程的 dir 只是对端路径，重新打开时要靠它
        // 定位到 profile 下的项目，而"这是哪台机器的工程"只有 uri 说得清。
        pinfo[QStringLiteral("projectDir")] = p->projectDir();
        if (!p->projectUri().isEmpty())
            pinfo[QStringLiteral("projectUri")] = p->projectUri();
        projectsObj[key] = pinfo;
    }
    root[QStringLiteral("order")] = order;
    if (auto* ap = activeProject()) root[QStringLiteral("activeProjectKey")] = ap->key();
    root[QStringLiteral("projects")] = projectsObj;
    QFile f(settingsFilePath());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
}

QJsonObject ProjectRegistry::restoreState()
{
    QFile f(settingsFilePath());
    if (!f.open(QIODevice::ReadOnly)) return {};
    const auto obj = QJsonDocument::fromJson(f.readAll()).object();
    const auto order = obj[QStringLiteral("order")].toArray();
    // 老存档只有 activeProjectDir；本地工程 dir 就是身份键，两种字段都能直接当 key 用
    auto activeKey = obj[QStringLiteral("activeProjectKey")].toString();
    if (activeKey.isEmpty()) activeKey = obj[QStringLiteral("activeProjectDir")].toString();
    _restoring = true;
    for (auto v : order) {
        const auto key = v.toString();
        if (key.isEmpty()) continue;
        if (SshProfile::isProjectUri(key)) {
            // 远程工程启动时不恢复：此刻还没有任何已认证的 SSH 连接（连接是异步的，
            // 且主机指纹要用户确认），空有目录串去建容器就等于允许工具往本机
            // <盘符>\home\... 写文件。由连接管理器在握手成功后调 openRemoteProject 重开。
            qInfo() << "[ProjectRegistry] remote project deferred until reconnect:" << key;
            continue;
        }
        auto* p = openProject(key);
        if (p && key == activeKey) setActiveProject(p->id());
    }
    _restoring = false;
    return obj;
}
