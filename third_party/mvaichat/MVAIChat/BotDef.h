#ifndef BOTDEF_H
#define BOTDEF_H

#include <QString>
#include <QJsonObject>
#include <QMetaType>
#include "MVAIChat_global.h"

/// Bot 身份层（Personal Agent 改造 · Phase 0）。
///
/// 定位：`BotDef` 描述「谁在跟你说话」（长期身份：名字/角色/长期指令/模型偏好），
/// `AgentDef`（AgentDef.h）继续描述「能用什么工具」（技能层）。两者分离，
/// 不建第二套 agent 注册表：bot 通过 agentName 复用某套 AgentDef 工具集。
struct MVAICHAT_EXPORT BotDef {
    QString id;              // "bot_<uuid8>"，稳定主键
    QString name;            // 唯一名（[A-Za-z0-9_-]，3-32），未来 message_bot/list_bots 用它寻址
    QString displayName;     // 显示名（UI）
    QString personaName;     // 拟人化名称：对话中 AI 自称/被称呼的名字，创建时自动分配且全表唯一
    QString role;            // 一句话角色，如 "写视觉流程的工程师"
    QString instructions;    // 长期指令（多行），进 system prompt 身份层
    QString agentName;       // 复用的 AgentDef 名（技能集来源）。产品口径：bot 固定用
                             // "general"，其他技能集不对 bot 开放（BotRegistry 强制落值，
                             // 前端设置页与 create_bot/update_bot 均无该设置项）
    QString modelName;       // 空 = 跟随会话/全局
    QString thinkingMode;    // 空 = 跟随
    QString contextMax;      // 空 = 跟随（语义同 AgentDef::contextMax）
    QString avatar;          // 头像 key（复用 _agentPersonas 头像池）
    QString color;           // 12 色之一（气泡/侧边栏标识）
    QString workDir;         // 默认工作目录，空 = 跟随工程
    QString autoAllowOutsideDir;  // 默认目录外权限："follow" = 跟随主 Chief 对话的当前值
                                  // （运行时解析，不冻结）；"" = 每次询问；其余值同
                                  // ChatSession 的同名字段
    bool isMain{false};      // 主 bot：可管理其他 bot
    qint64 createdAt{0};     // epoch 秒

    QJsonObject toJson() const;
    static BotDef fromJson(const QJsonObject& o);

    /// 名称合法性：3-32 位 [A-Za-z0-9_-]。
    static bool isValidName(const QString& name);
};

Q_DECLARE_METATYPE(BotDef)

#endif // BOTDEF_H
