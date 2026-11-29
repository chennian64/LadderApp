#ifndef SECRETSTORE_H
#define SECRETSTORE_H

#include <QObject>
#include <QMap>
#include <QMutex>
#include <QString>
#include <QStringList>
#include <QJsonArray>
#include <QJsonObject>
#include "MVAIChat_global.h"

/// Secret 存储（Personal Agent · Phase 3 §3）。
///
/// 玩家（用户）交给助手用的凭据：模型只能通过 `request_secret` 请求，用户在前端卡片里
/// 输入，值只落盘 + 注入 bash 子进程环境变量，**永不进入**工具回执 / 历史 / 记忆 / 请求体。
///
/// 落 `<userDataRoot>/secrets.json`：`{"version":1,"secrets":[{name,value,scope,botId,createdAt}]}`，
/// value 是 UTF-8 的 base64。首版裸存（本机离线、无网络暴露面，口径同 UserManager）；
/// 升级路径预留 Windows DPAPI（CryptProtectData），届时以 `enc: dpapi:` 前缀识别，首版不做。
///
/// 线程：读路径（envForBot）会被 bash 执行线程调用 → 全路径加锁；写路径在 GUI 线程。
class MVAICHAT_EXPORT SecretStore : public QObject
{
    Q_OBJECT
public:
    static SecretStore* self();

    /// 环境变量名：`SECRET_<NAME>`，NAME 中非 [A-Za-z0-9] 的字符折成 '_' 并转大写。
    /// 例：`request_secret("github_token")` → `$SECRET_GITHUB_TOKEN`。
    static QString envNameFor(const QString& name);
    /// 名字合法性：1-64 位 [A-Za-z0-9_-]（存盘时统一转大写，大小写不敏感）。
    static bool isValidName(const QString& name);

    /// 保存（同名同 scope 覆盖旧值）。scope: "bot"（默认，仅该 bot 可见）| "all_bots"。
    /// 返回 false 时 errorOut 带原因（名字非法 / 值为空 / 落盘失败）。
    bool save(const QString& name, const QString& value, const QString& botId,
              const QString& scope = QString(),
              QString* errorOut = nullptr);
    /// 删除该 bot 可见的同名 secret（bot scope 优先，其次 all_bots）。
    bool forget(const QString& name, const QString& botId);
    /// 该 bot 可见的名字列表（all_bots ∪ 自己的 bot scope），升序。
    QStringList namesForBot(const QString& botId) const;
    /// 按名字直接取值（bot scope 优先，其次 all_bots；不看 botId）。
    /// 只给**本机功能**用（目前仅 UpdateChecker 取私有仓库的 PAT）：这类路径没有
    /// 会话/bot 上下文，走不了 envForBot。模型侧一律用 envForBot —— 值只进 bash 环境，
    /// 不进任何可回显的位置。
    QString valueForName(const QString& name) const;
    /// 环境变量名 → 值，供 bash 子进程 env 注入。值绝不会出现在工具回执里。
    QMap<QString, QString> envForBot(const QString& botId) const;
    /// 同 envForBot 的 JSON 形态（工具执行链上 args 就是 JSON，逐次下发时省一次转换）。
    /// 仅用于**逐次**下发到 `_secretEnv`：args 是 `ToolCallRequest` 的本地副本，
    /// 历史/回执/hooks 里的参数取自助手消息（注入发生在副本成形之后），故值不入档。
    QJsonObject envJsonForBot(const QString& botId) const;
    /// 掩码（Personal Agent · Phase 3 §3）：把该 bot 可见 secret 的**值**替换成
    /// `[secret:NAME]`。值可能被 bash echo 出来、或被用户粘进对话，工具结果与出站请求
    /// 在下游统一走它擦一遍。纯函数式（只读一次 secrets.json，不落盘）：
    /// 无命中直接原样返回；长度 <4 的值不替换（太短会误伤普通词）；4..7 的值仅在两侧
    /// 都不是字母/数字时替换（"独立成词"）。botId 为空 = 只认 all_bots 的 secret —— 与
    /// envJsonForBot 的口径一致（未绑定 bot 的会话只拿到 all_bots）。
    QString redactForBot(const QString& botId, const QString& text) const;
    /// 前端列表（**不含值**）：[{name, scope, botId, createdAt}]
    QJsonArray listJson() const;

Q_SIGNALS:
    void secretSaved(const QString& name);
    void secretRemoved(const QString& name);

private:
    explicit SecretStore(QObject* parent = nullptr);
    Q_DISABLE_COPY(SecretStore)

    static QString storePath();
    /// 读文件并解出 secrets 数组（调用方需已持 _mutex）。
    QJsonArray loadLocked() const;
    /// 原子写回 secrets 数组（调用方需已持 _mutex）。
    bool writeLocked(const QJsonArray& entries) const;

    mutable QMutex _mutex;
};

#endif // SECRETSTORE_H
