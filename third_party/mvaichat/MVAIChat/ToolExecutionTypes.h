#ifndef TOOL_EXECUTION_TYPES_H
#define TOOL_EXECUTION_TYPES_H

#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QJsonArray>
#include <QMetaType>
#include <QAtomicInt>
#include <QPointer>
#include <QMap>

class SubagentSession;

enum class SandboxMode {
    ReadOnly,
    WorkspaceWrite,
    DangerFullAccess
};

enum class ApprovalPolicy {
    Untrusted,
    OnFailure,
    OnRequest,
    Never
};

struct SandboxConfig {
    SandboxMode m_fsMode{ SandboxMode::WorkspaceWrite };
    ApprovalPolicy m_approval{ ApprovalPolicy::OnFailure };
    bool m_networkRestricted{ false };
    bool m_autoAllowNonSystemPaths{ false };
    QStringList m_denyReadPaths;
    QStringList m_allowNetworkDomains;
};

enum class ExecutionStrategy {
    SyncMainThread,
    AsyncWorkerThread,
    InteractiveBlocking,
    ConcurrentSubagent
};

enum class InteractionType {
    BashConfirm,
    Question,
    OutsideDirConfirm,
    /// 用户填写密钥的卡片（Phase 3 §3）：值只落 SecretStore + 注入 bash env，
    /// 工具回执里只有名字，永不回传值。
    SecretCard
};

struct ToolCallRequest {
    QString toolName;
    QString toolCallId;
    QJsonObject args;
    int originalIndex{-1};
    ExecutionStrategy strategy{ExecutionStrategy::SyncMainThread};
    QJsonObject originalToolCallJson;
};

struct ToolCallResult {
    QString toolCallId;
    QString toolName;
    QString result;
    QString error;
    int originalIndex{-1};
    QString subagentName;
    QJsonArray subagentDisplayHistory;
    quintptr subagentSessionKey{0};
    QJsonArray images;  // MCP 工具返回的 image content({data,mimeType})，随结果回传给 LLM

    bool isSuccess() const { return error.isEmpty(); }
    bool hasSubagentData() const { return subagentSessionKey != 0; }
    QString displayName() const {
        static const QMap<QString, QString> names = {
            {QStringLiteral("read"), QStringLiteral("READ")},
            {QStringLiteral("read_file"), QStringLiteral("READ")},
            {QStringLiteral("write"), QStringLiteral("WRITE")},
            {QStringLiteral("write_file"), QStringLiteral("WRITE")},
            {QStringLiteral("edit"), QStringLiteral("EDIT")},
            {QStringLiteral("edit_file"), QStringLiteral("EDIT")},
            {QStringLiteral("edit_lines"), QStringLiteral("EDIT")},
            {QStringLiteral("bash"), QStringLiteral("BASH")},
            {QStringLiteral("shell"), QStringLiteral("BASH")},
            {QStringLiteral("execute_command"), QStringLiteral("BASH")},
            {QStringLiteral("grep"), QStringLiteral("GREP")},
            {QStringLiteral("search"), QStringLiteral("SEARCH")},
            {QStringLiteral("search_files"), QStringLiteral("SEARCH")},
            {QStringLiteral("find"), QStringLiteral("FIND")},
            {QStringLiteral("glob"), QStringLiteral("GLOB")},
            {QStringLiteral("list_directory"), QStringLiteral("LIST")},
            {QStringLiteral("list_files"), QStringLiteral("LIST")},
            {QStringLiteral("webfetch"), QStringLiteral("FETCH")},
            {QStringLiteral("fetch"), QStringLiteral("FETCH")},
            {QStringLiteral("websearch"), QStringLiteral("SEARCH")},
            {QStringLiteral("apply_patch"), QStringLiteral("PATCH")},
            {QStringLiteral("patch"), QStringLiteral("PATCH")},
            {QStringLiteral("question"), QStringLiteral("ASK")},
            {QStringLiteral("ask_user"), QStringLiteral("ASK")},
            {QStringLiteral("list_capabilities"), QStringLiteral("CAPS")},
            {QStringLiteral("save_capability"), QStringLiteral("CAP+")},
            {QStringLiteral("delete_capability"), QStringLiteral("CAP-")},
            {QStringLiteral("attach_capability"), QStringLiteral("CAP~")},
            {QStringLiteral("detach_capability"), QStringLiteral("CAP.")},
            {QStringLiteral("ask"), QStringLiteral("ASK")},
            {QStringLiteral("todowrite"), QStringLiteral("TODO")},
            {QStringLiteral("visualize"), QStringLiteral("UI")},
            {QStringLiteral("tool_search"), QStringLiteral("TOOLS")},
            {QStringLiteral("todo_read"), QStringLiteral("TODO")},
            {QStringLiteral("recall"), QStringLiteral("MEMORY")},
            {QStringLiteral("remember"), QStringLiteral("MEMORY")},
            {QStringLiteral("forget"), QStringLiteral("MEMORY")},
            {QStringLiteral("message_bot"), QStringLiteral("BOT")},
            {QStringLiteral("list_bots"), QStringLiteral("BOTS")},
            // group chats (Personal Agent · Phase 2 §4)
            {QStringLiteral("list_groups"), QStringLiteral("GROUPS")},
            {QStringLiteral("group_post"), QStringLiteral("GRP!")},
            {QStringLiteral("group_assign"), QStringLiteral("GRPA")},
            {QStringLiteral("group_round_parallel"), QStringLiteral("GRP=")},
            {QStringLiteral("create_group"), QStringLiteral("GRP+")},
            {QStringLiteral("update_group"), QStringLiteral("GRP~")},
            {QStringLiteral("delete_group"), QStringLiteral("GRP-")},
            {QStringLiteral("read_group_chat"), QStringLiteral("GRP?")},
            {QStringLiteral("group_read_member_output"), QStringLiteral("GRP>")},
            {QStringLiteral("group_stop_member"), QStringLiteral("GRP#")},
            {QStringLiteral("group_stop_all"), QStringLiteral("GRPS")},
            {QStringLiteral("group_finish"), QStringLiteral("GRP.")},
            {QStringLiteral("create_bot"), QStringLiteral("BOT+")},
            {QStringLiteral("update_bot"), QStringLiteral("BOT~")},
            {QStringLiteral("stop_bot"), QStringLiteral("BOT-")},
            {QStringLiteral("delete_bot"), QStringLiteral("BOTX")},
            {QStringLiteral("list_ai_models"), QStringLiteral("MODELS")},
            {QStringLiteral("list_secrets"), QStringLiteral("SECRETS")},
            {QStringLiteral("read_own_chat"), QStringLiteral("CHAT")},
            {QStringLiteral("request_secret"), QStringLiteral("SECRET")},
            {QStringLiteral("mouse_get_position"), QStringLiteral("MOUSE")},
            {QStringLiteral("mouse_set_position"), QStringLiteral("MOUSE")},
            {QStringLiteral("mouse_click"), QStringLiteral("CLICK")},
            {QStringLiteral("mouse_scroll"), QStringLiteral("SCROLL")},
            {QStringLiteral("keyboard_type"), QStringLiteral("TYPE")},
            {QStringLiteral("key_press"), QStringLiteral("KEY")},
            {QStringLiteral("clipboard_read"), QStringLiteral("CLIPBOARD")},
            {QStringLiteral("uia_action"), QStringLiteral("UIA")},
        };
        auto it = names.constFind(toolName);
        if (it != names.constEnd()) return it.value();
        QString n = toolName.toUpper();
        n.replace(QStringLiteral("_FILE"), QString());
        n.replace(QStringLiteral("_FILES"), QString());
        return n;
    }
};

struct PendingInteractionContext {
    InteractionType interactionType{InteractionType::BashConfirm};
    ToolCallRequest suspendedToolCall;
    qint64 timeoutTimestamp{0};
    QString interactionId;

    QString bashCommand;
    QString questionId;
    QString questionText;
    QJsonArray questionChoices;
    bool questionAllowEmpty{false};
    QString outsideDirPath;
    QString outsideDirOperation;
    // SecretCard: 卡片文案用（值不在 C++ 侧停留，用户输入直接进 SecretStore）。
    // 作用域由用户在卡片上勾选，随 answer 的 JSON 信封回传（见 onInteractionResolved）。
    QString secretName;
    QString secretReason;
};

Q_DECLARE_METATYPE(ExecutionStrategy)
Q_DECLARE_METATYPE(InteractionType)
Q_DECLARE_METATYPE(ToolCallRequest)
Q_DECLARE_METATYPE(ToolCallResult)
Q_DECLARE_METATYPE(PendingInteractionContext)

struct ConcurrentSubagentContext {
    QList<QPointer<SubagentSession>> subagentSessions;
    int pendingSubagentCount{0};
    int maxConcurrentSubagents{10};
    qint64 subagentTimeoutMs{120000};
    QMap<int, qint64> launchTimestamps;
};

Q_DECLARE_METATYPE(ConcurrentSubagentContext)

#endif
