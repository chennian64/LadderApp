#include "ExecutionStrategyRegistry.h"

void ExecutionStrategyRegistry::registerStrategy(const QString& toolName, ExecutionStrategy strategy)
{
    _strategyMap[toolName] = strategy;
}

ExecutionStrategy ExecutionStrategyRegistry::lookup(const QString& toolName) const
{
    return _strategyMap.value(toolName, ExecutionStrategy::SyncMainThread);
}

ExecutionStrategyRegistry* ExecutionStrategyRegistry::createDefault()
{
    auto* reg = new ExecutionStrategyRegistry;

    reg->registerStrategy(QStringLiteral("bash"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("shell"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("execute_command"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("webfetch"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("websearch"), ExecutionStrategy::AsyncWorkerThread);

    reg->registerStrategy(QStringLiteral("write_file"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("write"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("edit_file"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("edit"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("edit_lines"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("apply_patch"), ExecutionStrategy::AsyncWorkerThread);

    reg->registerStrategy(QStringLiteral("question"), ExecutionStrategy::InteractiveBlocking);

    reg->registerStrategy(QStringLiteral("task"), ExecutionStrategy::ConcurrentSubagent);

    // Search/scan tools — these can block the main thread on large projects
    reg->registerStrategy(QStringLiteral("grep"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("search"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("search_files"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("find"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("glob"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("list_directory"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("list_files"), ExecutionStrategy::AsyncWorkerThread);

    // Read tools — safe to run off main thread
    reg->registerStrategy(QStringLiteral("read"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("read_file"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("todo_read"), ExecutionStrategy::AsyncWorkerThread);

    // 引用会话上下文拉取：读单个本工程会话 JSON（可能几 MB，解析+析构都会卡 GUI，
    // 与 buildChatList 挪线程同一个理由）⇒ 工作线程，走自定义执行器（不经
    // FileToolEngine）。目录字符串在派发时主线程快照，worker 不碰 QObject。
    reg->registerStrategy(QStringLiteral("read_session_context"), ExecutionStrategy::AsyncWorkerThread);
    // read_own_chat (Personal Agent): same shape as read_session_context but scans the
    // project chat dir for the caller bot's own conversations — can touch many MB of
    // JSON, so it must stay off the GUI thread. Dir + botId snapshotted on dispatch.
    reg->registerStrategy(QStringLiteral("read_own_chat"), ExecutionStrategy::AsyncWorkerThread);
    // recall / remember / forget (Personal Agent · Phase 1): read/write a few <=50KB
    // memory files (line match, append, exact-line delete) — negligible cost, but the
    // paths come from the originating session's botId/projectDir (QObject parent may
    // only be read on the main thread), so they stay on SyncMainThread.
    reg->registerStrategy(QStringLiteral("recall"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("remember"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("forget"), ExecutionStrategy::SyncMainThread);

    // message_bot / list_bots (Personal Agent · Phase 2): delivery is an O(1) enqueue
    // plus a wake signal — main thread, same reason as the memory tools (session lookup).
    reg->registerStrategy(QStringLiteral("message_bot"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("list_bots"), ExecutionStrategy::SyncMainThread);

    // create_bot (Personal Agent · Phase 4): writes bots.json through the BotRegistry
    // singleton and emits botListChanged — main thread, same reason as message_bot.
    reg->registerStrategy(QStringLiteral("create_bot"), ExecutionStrategy::SyncMainThread);

    // list_groups / group_post (Personal Agent · Phase 2 §4): starting a group round is an
    // O(1) state-machine transition plus a wake signal and a room-message append — main
    // thread, same reason as message_bot (the controller is a main-thread singleton).
    reg->registerStrategy(QStringLiteral("list_groups"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("group_post"), ExecutionStrategy::SyncMainThread);

    // create_group / update_group / delete_group / read_group_chat (Personal Agent · Phase 2
    // §4): O(1) groups.json writes / in-memory reads through the main-thread singleton, and
    // they resolve the caller's botId from the session (QObject parent) ⇒ SyncMainThread.
    reg->registerStrategy(QStringLiteral("create_group"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("update_group"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("delete_group"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("read_group_chat"), ExecutionStrategy::SyncMainThread);

    // group_read_member_output / group_stop_member / group_reset_context (Personal Agent ·
    // Phase 2 §4): the admin inspects / aborts one member's live turn or wipes the member's
    // group context — the target's stream state, the stop flag and the member sessions live
    // on main-thread QObjects (ChatSession/stream controller/GroupChatController) reached
    // through the caller's session ⇒ SyncMainThread (never touch them from a worker thread).
    reg->registerStrategy(QStringLiteral("group_read_member_output"),
                          ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("group_stop_member"), ExecutionStrategy::SyncMainThread);
    // group_stop_all: same shape — aborts every live member stream through the controller
    // and the host sessions it reaches, all on the main thread.
    reg->registerStrategy(QStringLiteral("group_stop_all"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("group_reset_context"), ExecutionStrategy::SyncMainThread);

    // group_finish (Personal Agent · Phase 2 §4): stamps the CURRENT round finished through the
    // main-thread controller — O(1), nothing persisted; the caller's group identity comes from
    // the session ⇒ SyncMainThread.
    reg->registerStrategy(QStringLiteral("group_finish"), ExecutionStrategy::SyncMainThread);

    // group_assign (Personal Agent · 双通道 P0): hands a task to a member's group inbox through
    // the main-thread controller (queue + wake checks the live round state) ⇒ SyncMainThread.
    reg->registerStrategy(QStringLiteral("group_assign"), ExecutionStrategy::SyncMainThread);

    // update_bot / stop_bot (Personal Agent): update_bot is an O(1) bot lookup + atomic
    // bots.json write through the single writer (BotRegistry::updateBot); stop_bot only
    // raises the target session's cancel flag. Both need the originating session's botId
    // (QObject parent, main thread only) ⇒ SyncMainThread. Neither blocks the GUI.
    reg->registerStrategy(QStringLiteral("update_bot"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("stop_bot"), ExecutionStrategy::SyncMainThread);
    // delete_bot: BotRegistry::removeBot is an O(1) bots.json write that emits botRemoved /
    // botListChanged — GroupChatController prunes the rooms and AIChatDialog deletes the
    // bound chats synchronously on those signals (main thread only) ⇒ SyncMainThread.
    reg->registerStrategy(QStringLiteral("delete_bot"), ExecutionStrategy::SyncMainThread);

    // list_ai_models / list_secrets: read the in-memory model list / a small secrets.json;
    // both resolve the caller's botId from the session ⇒ SyncMainThread.
    reg->registerStrategy(QStringLiteral("list_ai_models"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("list_secrets"), ExecutionStrategy::SyncMainThread);

    // request_secret (Personal Agent · Phase 3): suspends the turn until the user fills
    // the card. InteractiveBlocking is the whole point — no executor body runs, the
    // answer path in onInteractionResolved stores the value and returns a receipt.
    reg->registerStrategy(QStringLiteral("request_secret"), ExecutionStrategy::InteractiveBlocking);

    // ask_user (Personal Agent · Phase 2): the NON-blocking question card — validating and
    // formatting the card is O(1) and the answer arrives as the user's next message, so
    // nothing is suspended. Explicit (not just the default) to mark the intent.
    reg->registerStrategy(QStringLiteral("ask_user"), ExecutionStrategy::SyncMainThread);

    // tool_search (对齐 ZCode): 只读 MCP 工具缓存 + 写本会话激活表，O(N) 内存遍历，
    // 不碰磁盘/网络，主线程执行。
    reg->registerStrategy(QStringLiteral("tool_search"), ExecutionStrategy::SyncMainThread);

    // Capability tools (Personal Agent): skill/MCP library reads and config writes — O(1)
    // file/JSON work, no model call, no subprocess (an MCP *server* still starts lazily and
    // is gated by mcp_local_exec when its tools are actually invoked).
    reg->registerStrategy(QStringLiteral("list_capabilities"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("save_capability"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("delete_capability"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("attach_capability"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("detach_capability"), ExecutionStrategy::SyncMainThread);

    // screenshot 必须主线程（QScreen::grabWindow）；read_media 可异步
    reg->registerStrategy(QStringLiteral("screenshot"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("read_media"), ExecutionStrategy::AsyncWorkerThread);

    // ── 输入模拟工具必须主线程：SendInput/XTest/CGEvent 都不应在工作线程调用 ──
    reg->registerStrategy(QStringLiteral("mouse_get_position"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("mouse_set_position"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("mouse_click"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("mouse_scroll"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("keyboard_type"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("key_press"), ExecutionStrategy::SyncMainThread);

    // wait 在工作线程睡眠：长等待不阻塞 GUI 线程（mouse 工具的短 msleep 例外，须主线程）
    reg->registerStrategy(QStringLiteral("wait"), ExecutionStrategy::AsyncWorkerThread);

    // ── P2 窗口管理：枚举/激活是轻量调用，主线程执行 ──
    reg->registerStrategy(QStringLiteral("window_list"), ExecutionStrategy::SyncMainThread);
    reg->registerStrategy(QStringLiteral("window_activate"), ExecutionStrategy::SyncMainThread);
    // ── P3 语义通道：UIA/AX 都是跨进程调用可能长时间阻塞目标应用，必须工作线程 ──
    reg->registerStrategy(QStringLiteral("uia_tree"), ExecutionStrategy::AsyncWorkerThread);
    reg->registerStrategy(QStringLiteral("uia_action"), ExecutionStrategy::AsyncWorkerThread);
    // ui_probe 也要读目标的 UIA 树（跨进程调用，目标卡顿时会阻塞）⇒ 同样工作线程。
    // 它只是探测，不改目标状态，故不进 isComputerUseInputTool 的确认清单。
    reg->registerStrategy(QStringLiteral("ui_probe"), ExecutionStrategy::AsyncWorkerThread);

    return reg;
}
