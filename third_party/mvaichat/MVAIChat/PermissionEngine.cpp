#include "PermissionEngine.h"
#include <QRegularExpression>
#include <QDir>
#include <QJsonObject>
#include <QSet>

PermissionEngine::PermissionEngine()
{
    loadDefaults();
}

void PermissionEngine::addRule(const PermissionRule& rule)
{
    m_rules.append(rule);
}

void PermissionEngine::setRules(const QList<PermissionRule>& rules)
{
    m_rules = rules;
}

QList<PermissionRule> PermissionEngine::rules() const
{
    return m_rules;
}

void PermissionEngine::addApprovedRule(const PermissionRule& rule)
{
    m_approved.append(rule);
}

PermissionAction PermissionEngine::evaluate(const QString& permission, const QString& pattern) const
{
    for (int i = m_approved.size() - 1; i >= 0; --i) {
        const auto& rule = m_approved[i];
        if (wildcardMatch(permission, rule.permission) && wildcardMatch(pattern, rule.pattern))
            return rule.action;
    }
    for (int i = m_rules.size() - 1; i >= 0; --i) {
        const auto& rule = m_rules[i];
        if (wildcardMatch(permission, rule.permission) && wildcardMatch(pattern, rule.pattern))
            return rule.action;
    }
    return PermissionAction::Ask;
}

PermissionAction PermissionEngine::evaluateAll(const PermissionRequest& req) const
{
    PermissionAction result = PermissionAction::Allow;
    for (const auto& p : req.patterns) {
        auto action = evaluate(req.permission, p);
        if (action == PermissionAction::Deny)
            return PermissionAction::Deny;
        if (action == PermissionAction::Ask)
            result = PermissionAction::Ask;
    }
    return result;
}

bool PermissionEngine::isDenied(const QString& permission, const QString& pattern) const
{
    return evaluate(permission, pattern) == PermissionAction::Deny;
}

bool PermissionEngine::isAllowed(const QString& permission, const QString& pattern) const
{
    return evaluate(permission, pattern) == PermissionAction::Allow;
}

bool PermissionEngine::wildcardMatch(const QString& str, const QString& pattern)
{
    if (pattern == QStringLiteral("*"))
        return true;

    QString s = str;
    QString p = pattern;

    // Normalize backslashes (OpenCode: replaceAll("\\", "/"))
    s.replace(QLatin1Char('\\'), QLatin1Char('/'));
    p.replace(QLatin1Char('\\'), QLatin1Char('/'));

    QString escaped;
    escaped.reserve(p.size() * 2);
    for (int i = 0; i < p.size(); ++i) {
        QChar c = p[i];
        if (c == QLatin1Char('*')) {
            escaped += QStringLiteral(".*");
        } else if (c == QLatin1Char('?')) {
            escaped += QStringLiteral(".");
        } else if (c == QLatin1Char('.') || c == QLatin1Char('+') ||
                   c == QLatin1Char('^') || c == QLatin1Char('$') ||
                   c == QLatin1Char('(') || c == QLatin1Char(')') ||
                   c == QLatin1Char('[') || c == QLatin1Char(']') ||
                   c == QLatin1Char('{') || c == QLatin1Char('}') ||
                   c == QLatin1Char('|') || c == QLatin1Char('\\')) {
            escaped += QLatin1Char('\\');
            escaped += c;
        } else {
            escaped += c;
        }
    }

    // OpenCode: if pattern ends with " *", make trailing part optional
    // e.g. "ls *" matches both "ls" and "ls -la"
    if (escaped.endsWith(QStringLiteral(" .*"))) {
        escaped.chop(3);
        escaped += QStringLiteral("( .*)?");
    }

    QRegularExpression re(QStringLiteral("^") + escaped + QStringLiteral("$"),
                          QRegularExpression::CaseInsensitiveOption);
    return re.match(s).hasMatch();
}

void PermissionEngine::loadDefaults()
{
    // OpenCode default behavior:
    // - bash: ask (dangerous commands can be denied via user config)
    // - read/edit/glob/grep: allow (within project)
    // - external_directory: ask
    // - doom_loop: ask
    // - webfetch/websearch: ask

    // --- bash: ask by default ---
    m_rules.append({QStringLiteral("bash"), QStringLiteral("*"), PermissionAction::Ask});

    // --- file tools: allow by default ---
    m_rules.append({QStringLiteral("read"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("edit"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("write"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("glob"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("grep"), QStringLiteral("*"), PermissionAction::Allow});

    // --- external directory: ask ---
    m_rules.append({QStringLiteral("external_directory"), QStringLiteral("*"), PermissionAction::Ask});

    // --- doom loop: ask ---
    m_rules.append({QStringLiteral("doom_loop"), QStringLiteral("*"), PermissionAction::Ask});

    // --- network ---
    m_rules.append({QStringLiteral("webfetch"), QStringLiteral("*"), PermissionAction::Ask});
    m_rules.append({QStringLiteral("websearch"), QStringLiteral("*"), PermissionAction::Ask});

    // --- todo tools (纯内存操作，无需权限) ---
    m_rules.append({QStringLiteral("todowrite"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("todo_read"), QStringLiteral("*"), PermissionAction::Allow});

    // --- bot messaging (Personal Agent · Phase 2) ---
    // Default Ask: the model must not cold-call other bots behind the user's back.
    // Pattern = target bot name, so one "always allow" covers only the bot the user
    // actually approved (finer-grained than computer_use's group-wide approval).
    m_rules.append({QStringLiteral("bot_message"), QStringLiteral("*"), PermissionAction::Ask});

    // --- bot creation (Personal Agent · Phase 4) ---
    // Default Ask: a new bot is a permanent, user-visible identity on this machine
    // (sidebar, memory, message_bot target). Pattern = the new bot's name, so
    // "always allow" for one name never opens the door for arbitrary identities.
    m_rules.append({QStringLiteral("bot_create"), QStringLiteral("*"), PermissionAction::Ask});

    // --- group posting (Personal Agent · Phase 2 §4) ---
    // Default Ask: one group_post opens a whole speaking round (several LLM turns in the
    // members' hidden sessions). Pattern = group name, so "always allow" covers one room.
    m_rules.append({QStringLiteral("bot_group"), QStringLiteral("*"), PermissionAction::Ask});

    // --- group administration (Personal Agent · Phase 2 §4) ---
    // Default Ask: create/update/delete_group change a persistent, user-visible room (and
    // update_group's work_dir decides where its members' tools run). Pattern = group name,
    // so "always allow" covers exactly one room.
    m_rules.append({QStringLiteral("bot_group_admin"), QStringLiteral("*"), PermissionAction::Ask});

    // --- bot management (Personal Agent) ---
    // update_bot: editing an existing bot's identity is a persistent change, so the model
    // asks first. Pattern = the target bot's name, so "always allow" is per-bot.
    m_rules.append({QStringLiteral("bot_update"), QStringLiteral("*"), PermissionAction::Ask});
    // stop_bot: halting another bot's turn is disruptive but reversible; same Ask tier,
    // pattern = the target bot's name.
    m_rules.append({QStringLiteral("bot_stop"), QStringLiteral("*"), PermissionAction::Ask});
    // delete_bot: irreversible (identity + its chats + group membership). Same Ask tier,
    // pattern = the target bot's name; deliberately a SEPARATE group so "always allow
    // stop_bot" never silently grants deletion.
    m_rules.append({QStringLiteral("bot_delete"), QStringLiteral("*"), PermissionAction::Ask});


    // --- MCP local stdio（Personal Agent · Phase 3 §5）---
    // local/stdio 的 server 会在本机拉起子进程（等价于执行本地代码）：光"装了 MCP"
    // 不等于"授权它在本机随时跑代码"，第一次真被调用时先问一次。pattern = server 名，
    // 于是"始终允许"只覆盖用户真批准的那一个 server。remote(http/sse) 不在本组。
    m_rules.append({QStringLiteral("mcp_local_exec"), QStringLiteral("*"), PermissionAction::Ask});

    // --- 输入模拟工具：硬件级操作，统一挂在 computer_use 权限组下，默认询问 ---
    // 一个权限名覆盖 mouse_set_position/mouse_click/mouse_scroll/keyboard_type/
    // key_press/window_activate 六个有副作用的工具（判定见 isComputerUseInputTool）：
    //  - pattern = 具体工具名（弹窗里用户看得到到底要动鼠标还是敲键盘）
    //  - "始终允许"写入的是 computer_use/*，一次点击覆盖整组，不必逐个工具确认
    //    （逐个确认 → 确认疲劳 → 用户干脆全放行，防线归零）
    // 需要更细粒度时仍可按 pattern 收紧，如 computer_use/key_press → deny。
    m_rules.append({QStringLiteral("computer_use"), QStringLiteral("*"), PermissionAction::Ask});

    // wait：纯延时无副作用，等待加载期间的重复调用是正常节奏，不需确认
    // （evaluate 对未列出的权限默认 Ask，必须显式放行）
    m_rules.append({QStringLiteral("wait"), QStringLiteral("*"), PermissionAction::Allow});

    // --- P2/P3 计算机使用扩展（跨平台） ---
    // 只读枚举/语义查询/剪贴板读取：Allow（无副作用）
    m_rules.append({QStringLiteral("mouse_get_position"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("window_list"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("uia_tree"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("clipboard_read"), QStringLiteral("*"), PermissionAction::Allow});
    // 截图 / 读图：纯读取，无副作用。主代理 dispatcher 从不评估这两个权限名（既不查
    // 路径也不弹窗），子代理 SubagentSession 却对每个工具名都 evaluate 一次 —— 少了
    // 这两条规则就落到默认 Ask，导致同一个截图动作"主代理静默、子代理每次弹确认"。
    // pattern 用 "*"：read_media 的 pattern 传的是文件路径，要覆盖任意路径。
    m_rules.append({QStringLiteral("screenshot"), QStringLiteral("*"), PermissionAction::Allow});
    m_rules.append({QStringLiteral("read_media"), QStringLiteral("*"), PermissionAction::Allow});
    // window_activate 会改变前台窗口（有副作用）：归入 computer_use 组（见上），默认 Ask
}
