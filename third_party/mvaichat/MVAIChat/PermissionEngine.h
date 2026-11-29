#ifndef PERMISSION_ENGINE_H
#define PERMISSION_ENGINE_H

#include <QString>
#include <QStringList>
#include <QList>
#include <QSet>
#include <QMap>
#include <QJsonObject>

enum class PermissionAction {
    Allow,
    Ask,
    Deny
};

struct PermissionRule {
    QString permission;
    QString pattern;
    PermissionAction action;
};

struct PermissionRequest {
    QString permission;
    QStringList patterns;
    QStringList always;
};

struct PermissionError {
    QString type;     // "denied", "rejected", "corrected"
    QString message;
    QString feedback;  // for corrected errors
    QList<PermissionRule> ruleset;  // for denied errors
};

/// 会真实移动光标/模拟键盘输入/改变前台窗口或控件状态的计算机使用工具。
/// 这些工具统一走 "computer_use" 权限组（pattern = 工具名），一次"始终允许"覆盖整组，
/// 避免为 5~6 个工具各确认一次造成确认疲劳。主代理（ToolExecutionDispatcher）
/// 与子代理（SubagentSession）共用本判定，防止两处清单漂移。
inline bool isComputerUseInputTool(const QString& toolName)
{
    static const QSet<QString> s = {
        QStringLiteral("mouse_set_position"), QStringLiteral("mouse_click"),
        QStringLiteral("mouse_scroll"), QStringLiteral("keyboard_type"),
        QStringLiteral("key_press"), QStringLiteral("window_activate"),
        // uia_action 不改光标但会真实改变目标应用状态（点按钮/写字段），同样需要确认
        QStringLiteral("uia_action")};
    return s.contains(toolName);
}

class PermissionEngine
{
public:
    PermissionEngine();

    void addRule(const PermissionRule& rule);
    void setRules(const QList<PermissionRule>& rules);
    QList<PermissionRule> rules() const;

    void addApprovedRule(const PermissionRule& rule);

    PermissionAction evaluate(const QString& permission, const QString& pattern) const;
    PermissionAction evaluateAll(const PermissionRequest& req) const;

    bool isDenied(const QString& permission, const QString& pattern) const;
    bool isAllowed(const QString& permission, const QString& pattern) const;

    static bool wildcardMatch(const QString& str, const QString& pattern);

    // --- Load defaults (matching OpenCode's default behavior) ---
    void loadDefaults();

private:
    QList<PermissionRule> m_rules;
    QList<PermissionRule> m_approved;
};

#endif
