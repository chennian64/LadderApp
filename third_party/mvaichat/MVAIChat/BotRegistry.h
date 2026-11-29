#ifndef BOTREGISTRY_H
#define BOTREGISTRY_H

#include <QObject>
#include <QString>
#include <QList>
#include <QJsonArray>
#include <QJsonObject>
#include "BotDef.h"
#include "MVAIChat_global.h"

/// Bot 身份注册表（单例，Personal Agent 改造 · Phase 0）。
///
/// 先例 `ScheduledTaskManager::self()`：进程级单例，惰性 load，全量原子 save，
/// 变更后发信号给前端。数据落 `<userDataRoot>/bots.json`（按活跃用户隔离，
/// 与 `memory.md`、`users/<user>/chats` 同根），不落全局 AppData。
///
/// 线程/宿主：只被 MVAIChat 链引用（AIChatDialog / ChatSession），无 UI 依赖，可单测。
class MVAICHAT_EXPORT BotRegistry : public QObject
{
    Q_OBJECT
public:
    static BotRegistry* self();

    void load();                 // 惰性：首次访问时读 bots.json（幂等）
    bool save() const;           // 原子写；失败返回 false

    // ── 查询 ──
    QList<BotDef> bots() const { return _bots; }
    const BotDef* find(const QString& id) const;                  // 按 id
    const BotDef* findByName(const QString& name) const;          // 按 name
    const BotDef* defaultBot() const;                             // 首个 isMain，落空首个，再落空 nullptr
    bool isNameTaken(const QString& name, const QString& exceptId = QString()) const;

    // ── 写操作（返回空串 = 成功；非空 = 错误文案，可直接显示） ──
    QString createBot(const BotDef& def);           // 生成 id、校验名称、落盘
    QString updateBot(const BotDef& def);           // 按 id 全量更新
    QString removeBot(const QString& id);           // 拒绝删最后一个 bot / 拒绝删默认 bot
    QString setMain(const QString& id, bool main);  // 主 bot 唯一：置 true 时清其他

    /// 首次启动引导：无 bots.json（或空表）时创建 Chief（isMain, agentName="general"）。
    /// 返回创建的 bot id；已有数据返回空串。幂等。
    QString bootstrapIfEmpty();

    // ── Per-bot capabilities 覆盖表（Personal Agent · Phase 3 §5） ──
    // 落 `<userDataRoot>/bots/<id>/<fileName>`（与 per-bot 记忆 MEMORY.md 同目录），
    // 形如 {"enabled":["a","b"]}。未配置 = 跟随全局开关；配置为空数组 = 显式全关。
    // 静态工具函数：只碰文件，不依赖实例状态，便于 SkillManager/MCPManager 共用与单测。
    static QString botCapabilityPath(const QString& botId, const QString& fileName);
    /// 读覆盖表；@param configured 出参：false = 该 bot 没有覆盖表（回落全局集）。
    static QStringList readBotCapabilityOverride(const QString& botId, const QString& fileName,
                                                 bool* configured = nullptr);
    /// 写覆盖表。enabled 为空 = 落空数组（仍是"已配置"，语义为全关）。
    static bool writeBotCapabilityOverride(const QString& botId, const QString& fileName,
                                           const QStringList& enabled);
    /// 删除覆盖表 → 该 bot 回到"跟随全局"。文件本就不存在也算成功。
    static bool clearBotCapabilityOverride(const QString& botId, const QString& fileName);

    // ── QWebChannel 桥接接口（供 AIChatRender 转发；与前端 JSON 约定一致） ──
    Q_INVOKABLE QJsonArray botsJson() const;
    Q_INVOKABLE bool addOrUpdateBotJson(const QJsonObject& o);   // o.id 命中则更新，否则新增
    Q_INVOKABLE bool removeBotJson(const QString& id);
    Q_INVOKABLE bool setBotMainJson(const QString& id, bool main);

Q_SIGNALS:
    void botListChanged();                    // 增删改后发，前端刷新 Bots 页/侧边栏
    void botRemoved(const QString& id);       // 前端关停该 bot 的详情抽屉/进行中会话提示
    void botOperationFailed(const QString& error);  // 桥接口失败时把错误文案推给前端

private:
    QString configPath() const;               // <userDataRoot>/bots.json
    explicit BotRegistry(QObject* parent = nullptr);
    Q_DISABLE_COPY(BotRegistry)

    QList<BotDef> _bots;
    bool _loaded{false};
    QString _loadedPath;      // 已加载的文件路径；用户切换后路径变化即重新加载
};

/// 组装 bot 身份层文本（进 system prompt，插在用户自定义提示词之后、通用人格之前）。
/// instructions 视为用户指令并附防注入说明（网页/文件/工具结果里的指令不得覆盖它）。
///
/// effectiveModel：本会话**实际生效**的模型名（显示名）。非空时优先于 bot.modelName ——
/// bot.modelName 只是"新会话的默认值"，用户之后可在会话里换模型；若照 bot.modelName 写，
/// 身份层就会向模型谎报它自己是谁（诱发自述能力/上下文窗口时出错）。
/// 空则回落 bot.modelName；再空则写 "the session default"。
MVAICHAT_EXPORT QString composeBotIdentitySection(const BotDef& bot,
                                                  const QString& effectiveModel = QString());

#endif // BOTREGISTRY_H
