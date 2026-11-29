#ifndef PROJECTREGISTRY_H
#define PROJECTREGISTRY_H
#include <QObject>
#include <QMap>
#include <QList>
#include <QJsonObject>
#include <QSharedPointer>
#include "MVAIChat_global.h"
#include "IRemoteFileSystem.h"

class ProjectContainer;

/// 工程注册表：管理所有 ProjectContainer，跟踪 active 工程。
/// 持久化（plan.md §5）：AppDataLocation/projects.json 记录打开顺序 + active 工程，
/// 启动恢复。会话不持久化 —— 启动即"新建对话"模式，历史会话从会话列表打开。
/// 工程以 ProjectContainer::key()（远程 = ssh:// URI，本地 = 目录）为身份，
/// 不以目录为身份 —— 两台主机上的 /home/dev/app 是两个工程。
class MVAICHAT_EXPORT ProjectRegistry : public QObject
{
    Q_OBJECT
public:
    explicit ProjectRegistry(QObject* parent = nullptr);

    /// 打开/激活本地工程（projectDir 即身份键）
    ProjectContainer* openProject(const QString& projectDir);
    /// 打开/激活远程工程。uri 是身份，dir 只是对端路径，remote 是活的后端句柄。
    /// remote 为 null 时**不要**调用本方法（工程会退化成本地路径去读写本机文件），
    /// 应等 SshProjectManager 连接成功后再来。
    ProjectContainer* openRemoteProject(const QString& uri, const QString& projectDir,
                                        const QSharedPointer<IRemoteFileSystem>& remote);
    ProjectContainer* project(const QString& id) const;
    /// 按身份键查工程（远程 = uri，本地 = 目录）
    ProjectContainer* projectByKey(const QString& key) const;
    /// 按目录查**本地**工程。远端工程的目录同样是 POSIX 串，按目录匹配会把
    /// 不同主机的同名路径认成同一个工程，所以这里排除远程容器。
    ProjectContainer* projectByDir(const QString& dir) const;
    /// 静默获取/新建指定目录的工程容器（已打开则直接返回，未打开则新建），不切换活动工程。
    /// 供后台定时任务为非活动工程创建独立容器用，避免打扰用户当前工程。仅本地工程。
    ProjectContainer* obtainProject(const QString& dir);
    QList<ProjectContainer*> projects() const;
    void closeProject(const QString& id);
    void closeAll();

    ProjectContainer* activeProject() const;
    void setActiveProject(const QString& id);

    static QString settingsFilePath();
    void saveState();                        // 退出/变更时写 projects.json
    QJsonObject restoreState();              // 恢复工程容器，返回 state 供宿主恢复会话

Q_SIGNALS:
    void projectOpened(const QString& id);
    void projectClosed(const QString& id);
    void activeProjectChanged(const QString& id);

private:
    QMap<QString, ProjectContainer*> _projects;
    QString _activeId;
    int _seq{0};
    // restoreState 恢复期间抑制自持久化：逐条 openProject 落盘会把尚未恢复的条目
    // 从存档里截掉（saveState 只写当前内存里有的工程）
    bool _restoring{false};
};
#endif // PROJECTREGISTRY_H
