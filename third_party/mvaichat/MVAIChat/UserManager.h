#ifndef USERMANAGER_H
#define USERMANAGER_H

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QJsonObject>
#include <QJsonArray>
#include <QVector>
#include "MVAIChat_global.h"

/// 本地多用户账户。进程级单例，账户库存 %APPDATA%/MVision Software Inc./
/// MVision Inspector/users.json（盐+哈希，绝不存密码明文）；每用户的数据目录为
/// 同级的 users/<name>/。密码：随机盐 + 6 万次迭代 SHA-256，恒定时间比较。
/// 本机离线场景、无网络暴露面，不引入额外加密依赖。
struct MVAICHAT_EXPORT UserRecord
{
    QString name;             // 登录名（唯一，[A-Za-z0-9_-]，3-32）
    QString displayName;      // 显示名
    QByteArray salt;          // base64
    QByteArray hash;          // base64
    bool passwordEmpty{true}; // 迁移来的旧账户允许空密码（一键登录）
    bool admin{false};
    qint64 createdAt{0};
};

class MVAICHAT_EXPORT UserManager : public QObject
{
    Q_OBJECT
public:
    static UserManager* instance();
    /// 进程退出前调用；析构时同步落盘
    static void destroy();

    /// users.json 路径
    QString registryPath() const;
    Q_INVOKABLE bool hasUsers() const;
    /// {name, displayName, admin, passwordEmpty} 列表，不含任何哈希信息
    Q_INVOKABLE QJsonArray userList() const;
    Q_INVOKABLE bool userExists(const QString& name) const;
    Q_INVOKABLE bool verifyPassword(const QString& name, const QString& password) const;
    /// 建户；无任何用户时首个自动成为 admin。重名/非法名/密码过短返回 false
    Q_INVOKABLE bool createUser(const QString& name, const QString& password,
                                const QString& displayName = QString(), bool admin = false);
    Q_INVOKABLE bool changePassword(const QString& name, const QString& oldPwd, const QString& newPwd);
    /// 拒绝删除最后一个用户、拒绝删除当前活跃用户
    Q_INVOKABLE bool deleteUser(const QString& name);

    // ── 用户等级：登录天数 + Token 用量 + 连续登录/里程碑加成，全部按用户存档 ──
    /// {loginDays, streak, lastLoginDate, totalTokens,
    ///  level, levelLogin, levelToken, levelStreakBonus, levelTokenBonus}
    /// level = loginDays + totalTokens/1亿 + (streak>=7) + (totalTokens>=10亿)
    /// 未登录过 / 账户不存在时返回空对象。
    Q_INVOKABLE QJsonObject userStats(const QString& name) const;

    // ── 上次登录账户：全局存档（注销/进程重启后仍保留），登录页据此预填用户名 ──
    /// 该账户已被删除时返回空串——否则前端下拉会拿到一个选不中的名字
    Q_INVOKABLE QString lastUser() const;
    /// 记录一次成功登录；与存档值相同则不写盘。登录的账户与已武装的自动登录账户
    /// 不同（用户切了人）时同时解除武装：下次必须手动登录
    void recordLogin(const QString& name);

    // ── 自动登录：登录页勾选「下次自动登录」的账户（同一顶层组，跨注销/重启存活）──
    /// 已武装的账户名；未武装、或该账户已被删除时返回空串
    Q_INVOKABLE QString autoLoginUser() const;
    /// 登录页勾选框落档：enabled=true 武装该账户，false 解除武装
    Q_INVOKABLE void setAutoLogin(const QString& name, bool enabled);
    /// 注销重启前调用：本次启动不要自动登录（一次性标记，启动时由
    /// takeAutoLoginSuppressed 取走）——否则「断开连接」重启后会立刻自动登回去，
    /// 用户永远到不了登录页、也就永远切不了账户
    void suppressNextAutoLogin() const;
    /// 启动时调用：取走一次性抑制标记（读到即清除）
    bool takeAutoLoginSuppressed() const;

    // ── 自动登录 token：32 随机字节写 users/<name>/.session，一次性消费 ──
    /// 成功返回 token 原文（供重启进程 --token 传入），失败返回空串
    Q_INVOKABLE QString issueAutoLoginToken(const QString& name) const;
    /// 扫描 users/*/.session，命中即删除文件并返回用户名；无命中返回空串
    QString consumeAutoLoginToken(const QString& tokenHex) const;

    /// 升级迁移：无 users.json 且注册表存在旧 textEditor 键时，建 admin（空密码），
    /// 把旧配置/聊天记录/用量/全局记忆搬进 users/admin/。只跑一次。
    /// 返回新建的用户名（无迁移返回空串）。
    QString migrateIfNeeded();

    static QByteArray generateSalt();
    static QByteArray hashPassword(const QString& password, const QByteArray& salt);

private:
    explicit UserManager(QObject* parent = nullptr);
    ~UserManager() override;
    void load() const;
    bool save() const;
    int indexOf(const QString& name) const;
    static QString usersRootDir();

    mutable QVector<UserRecord> _users;
    mutable bool _loaded{false};
};

#endif // USERMANAGER_H
