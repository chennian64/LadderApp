#ifndef SLASHCOMMANDHANDLER_H
#define SLASHCOMMANDHANDLER_H

#include <QObject>
#include <QString>
#include <QJsonArray>
#include <QVector>
#include <functional>
#include "MVAIChat_global.h"

/// 斜杠命令定义：名称、描述、图标、可用性检查
struct MVAICHAT_EXPORT SlashCommandDef {
    QString commandName;
    QString description;
    std::function<bool()> isAvailable;     // 动态可用性检查；nullptr 表示始终可用
};

/// 斜杠命令注册中心：统一管理所有 /xxx 命令的定义、元数据、分发。
///
/// 职责：
///   1. 注册命令（名称/描述/图标/可用性检查）
///   2. 生成命令列表 JSON（供前端菜单渲染）
///   3. 解析用户输入并发射对应信号
class MVAICHAT_EXPORT SlashCommandHandler : public QObject
{
    Q_OBJECT
public:
    explicit SlashCommandHandler(QObject *parent = nullptr);

    /// 注册一条命令。同名命令会覆盖。
    void registerCommand(const SlashCommandDef& def);

    /// 返回所有注册命令的 JSON 数组（实时计算可用性）
    QJsonArray commandsJson() const;

    /// 解析并分发斜杠命令
    bool handleCommand(const QString& command, const QString& args);

    /// 判断文本是否为斜杠命令
    static bool isSlashCommand(const QString& text);

    /// 从文本中提取命令名（如 "/init"）
    static QString parseCommand(const QString& text);

    /// 从文本中提取参数
    static QString parseArgs(const QString& text);

Q_SIGNALS:
    void compactRequested();
    void initRequested();
    void specRequested(const QString& args);
    void reviewRequested();
    void newRequested();

    /// Goal 模式：用户输入一个目标文本（/goal <目标>）
    void goalRequested(const QString& args);
    /// Goal 模式：生命周期子命令（pause / resume / clear / status）
    void goalLifecycleRequested(const QString& sub);

private:
    QVector<SlashCommandDef> _commands;
};

#endif // SLASHCOMMANDHANDLER_H
