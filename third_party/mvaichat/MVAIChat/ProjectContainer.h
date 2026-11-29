#ifndef PROJECTCONTAINER_H
#define PROJECTCONTAINER_H
#include <QObject>
#include <QString>
#include <QSharedPointer>
#include "MVAIChat_global.h"
#include "IRemoteFileSystem.h"

class FileToolEngine;
class GitManager;
class FileChangeTracker;
class WechatController;
class ChatSessionRegistry;

/// 工程容器：持有该工程的共享服务（FileToolEngine/GitManager/FileChangeTracker/WechatController）
/// 与其下所有会话。Phase 2 骨架：先持有字段与访问器，服务实例化仍由 AIChatDialog 负责，
/// 后续迭代逐步把实例化逻辑迁入。
class MVAICHAT_EXPORT ProjectContainer : public QObject
{
    Q_OBJECT
public:
    explicit ProjectContainer(const QString& id, QObject* parent = nullptr);

    QString id() const { return _id; }
    QString projectDir() const;
    void setProjectDir(const QString& dir);
    /// 远程工程身份 ssh://user@host:22/abs/path；本地工程为空。工程的**键**是它，
    /// projectDir 只是对端的一个路径 —— 两台主机上的 /home/dev/app 必须分属两个容器。
    QString projectUri() const { return _projectUri; }
    /// 活的远程后端；null = 本地工程。SSH 连接由 SshProjectManager 持有，容器共享引用。
    QSharedPointer<IRemoteFileSystem> remoteFs() const { return _remoteFs; }
    /// 目录、身份、后端必须一起设：分开设会出现"键是 A 主机、后端连的是 B 主机"，
    /// 工具就把文件写到了另一台机器上，而且不会有任何报错。
    void setRemoteProject(const QString& uri, const QSharedPointer<IRemoteFileSystem>& remote);
    /// 工程身份键（远程 = URI，本地 = 目录）。注册表匹配、projects.json 都用它。
    QString key() const { return _projectUri.isEmpty() ? _projectDir : _projectUri; }
    // 聊天历史根目录：用户域 users/<activeUser>/chats，无活跃用户回落全局 AppData/chats。
    // 按调用时的活跃用户现算——账户在容器创建后才登录/切换时，任何容器都拿到正确目录
    QString chatDir() const;

    FileToolEngine* fileToolEngine() const { return _fileToolEngine; }
    void setFileToolEngine(FileToolEngine* e) { _fileToolEngine = e; }
    GitManager* gitManager() const { return _gitManager; }
    void setGitManager(GitManager* g) { _gitManager = g; }
    FileChangeTracker* fileChangeTracker() const { return _fileChangeTracker; }
    void setFileChangeTracker(FileChangeTracker* t) { _fileChangeTracker = t; }
    WechatController* wechatController() const { return _wechatController; }
    void setWechatController(WechatController* w) { _wechatController = w; }

    ChatSessionRegistry* sessions() const { return _sessions; }

Q_SIGNALS:
    void projectDirChanged(const QString& dir);

private:
    QString _id;
    QString _projectDir;
    QString _projectUri;
    QSharedPointer<IRemoteFileSystem> _remoteFs;
    FileToolEngine* _fileToolEngine{nullptr};
    GitManager* _gitManager{nullptr};
    FileChangeTracker* _fileChangeTracker{nullptr};
    WechatController* _wechatController{nullptr};
    ChatSessionRegistry* _sessions{nullptr};
};
#endif // PROJECTCONTAINER_H
