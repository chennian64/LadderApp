#ifndef GROUPCHATCONTROLLER_H
#define GROUPCHATCONTROLLER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QHash>
#include <QSet>
#include <QJsonArray>
#include <QJsonObject>
#include <QTimer>
#include "BotInbox.h"
#include "MVAIChat_global.h"

/// 一个群的定义（Personal Agent · Phase 2 §4）。成员是 bot id；房间消息单独存盘。
struct MVAICHAT_EXPORT GroupDef {
    QString id;              // "grp_<uuid8>"，稳定主键，同时是消息文件名
    QString name;            // 群名（显示用，不要求唯一）
    QString adminBotId;      // 群管理 bot（admin 模式下本轮的默认发言者）
    /// 群主指令模式（"admin"）| 全员轮流（"everyone"）。开工方式由它决定，不再是独立开关
    /// （见 MVGroupTools::roundParallel）：**群主指令 = 并行**，被 @ 到的成员立刻同时开工，
    /// 群主在轮内可以继续派活；**全员轮流 = 串行**，按名册顺序一次一位（@ 交接、互评靠它）。
    QString mode;
    QString notice;          // 群规，进每个成员隐藏会话的 system prompt
    QString workDir;         // 群统一工作目录；空 = 各成员跟随自己 bot
    /// admin（并行）模式同时开工的 worker 上限；群主/Chief 的监督回合不占这个名额。
    /// 1 = 串行；0/非法由 validateGroup 夹回默认值（见 MVGroupTools::clampMaxParallelBots）。
    int maxParallelBots{4};
    QStringList members;     // bot id 列表（顺序即 everyone 模式的发言顺序，admin 排最前）
    qint64 createdAt{0};

    QJsonObject toJson() const;
    static GroupDef fromJson(const QJsonObject& o);
};

/// 一轮发言里某个成员的槽位。
struct GroupRoundSlot {
    QString botId;
    QString status;    // waiting（排队）| speaking（正在说）| posted | passed | failed |
                       // stopped（被用户/群主停止，见 GroupChatController::stopMemberTurn）
    QString byBotId;   // 谁 @ 的它（初始槽位为空 = 本轮既定顺序；用户中途唤醒也为空）
    qint64 startedAt{0};  // 该槽位开始说话的时刻（看门狗按槽计时：并行时每位各有一口钟）
    qint64 turnStartedAt{0};  // "真开工"时刻（noteTurnStarted 置上）：轮次条进度 chip 的"已处理 xx"从它起算
    int toolCount{0};         // 本轮已发出的工具调用数（noteTurnProgress 累加）：chip 的"已调用 N 次工具"
    bool wrapUp{false};       // 自动收尾槽（advanceAfterSettlement 在成员说完后给群主插的那一槽）
    /// admin 模式下群主/Chief 的监督回合：不占 maxParallelBots，不参与 worker 排序；
    /// 只处理"成员完成/失败/@ 群主/用户新消息"并决定下一步。
    bool supervisor{false};
    /// 由 group inbox 的直达消息（group_assign / 群内 @ 交接）开的回合，而不是名单排定的发言。
    bool direct{false};
    /// 本次唤醒要带进 prompt 的直达/监督消息行（wakeSpeaker 填充，noteTurnStarted 后视为已投喂）。
    QStringList inboxLines;
    /// 从 group inbox 取来、还没真正投进上下文的原始消息：唤醒被"会话还忙"挡下或槽位被停时
    /// 原样退回队列 —— 先取走再唤醒，不退回就是"消息凭空消失"。
    QList<BotInboxItem> inboxItems;
};

/// 一个群当前正在进行的发言轮次（每群同一时刻至多一轮）。
struct GroupRound {
    QString exchangeId;      // "grp_<uuid8>"
    QString groupId;
    QString openerBotId;     // 空 = 由用户发起
    QString openerName;
    QString text;            // 触发本轮的消息正文
    // 不叫 slots：那是 Qt 的关键字宏（qobjectdefs.h 展开为空），成员名用它编译不过。
    QList<GroupRoundSlot> turns;
    QString speaking;        // 当前发言者 botId；空 = 无。并行（群主指令模式）下 = 仍在
                             // 说话的第一位（头部状态文字用；完整名单见 roundJson 的 speakingIds）
    int wrapUps{0};          // 本轮已安排的自动收尾回合数（群主在成员说完后接话，
                             // 上限 kWrapUpMax：收尾里 @ 成员接力还能再收尾一次，但不能无限循环）
    bool finished{false};    // 群主已用 group_finish 标记本轮完成：不再自动收尾（停止口）
    /// 本轮的 worker 并发上限（startRound 时从 GroupDef 捕获；everyone = 1）。
    /// 群主/监督槽不计入。
    int maxParallel{4};
    qint64 startedAt{0};
    qint64 slotStartedAt{0}; // 兼容字段：本轮第一次唤醒的时刻（逐槽计时见 GroupRoundSlot::startedAt）
};

/// 群聊控制器（Personal Agent · Phase 2 §4）：群定义 + 房间消息 + 轮次状态机。
///
/// 与 BotMessageRouter 同定位：不碰 ChatSession，只发 `botTurnRequested(groupId, exchangeId,
/// botId, prompt)` 让 AIChatDialog 用该成员的**隐藏会话**起流；成员说完由 AIChatDialog 调
/// `advanceRound()` 推进轮次。
///
/// 两种节奏，**由 mode 决定，没有单独的开关**（见 MVGroupTools::roundParallel）：
/// · admin（群主指令）= 并行：被 @ 到的成员同时开工，各自说完把结果贴进群里，群主在轮内
///   可以继续派活、随时 group_finish 收口 —— 这是"群主主持的工作台"；
/// · everyone（全员轮流）= 串行：按名册顺序一次一位，其余排队等 advanceRound
///   （DS Bot 的房间节奏，@ 交接/互评靠它）。
/// 代价照旧：并行时成员看不到彼此的中间结论（prompt 里的"本轮进展"要到对方说完才有）。
///
/// 落盘：`<userDataRoot>/groups.json`（群定义）+ `<userDataRoot>/groups/<id>.json`（房间消息，
/// 上限默认 400 条、可在「设置 → Bot → 群聊上下文」调整，超出从最旧截断；到达上限时房间会
/// 自动留一条提示，见 appendMessage —— 重启后群历史可查）。
class MVAICHAT_EXPORT GroupChatController : public QObject
{
    Q_OBJECT
public:
    static GroupChatController* self();

    /// 等待所有房间消息的后台落盘任务完成（退出前调用，避免丢最后一条）。
    /// 房间写盘已从 GUI 线程挪到专属单线程池，删除/归档/清空前也需要先 flush 保序。
    static void flushPendingMessageSaves(int timeoutMs = 3000);

    QList<GroupDef> groups() const;
    const GroupDef* find(const QString& id) const;

    /// 建群：name 必填；members 至少一个且都会被校验存在；adminBotId 空 → members.first()。
    /// 失败返回空串并把原因写进 *err。
    ///
    /// workDir = 群的**工作目录**，建群时定死（用户在建群表单里填，或主 Bot 在建群工具里给；
    /// 工具没给就取主 Bot 自己的会话目录）。它不再"跟随当前活动工程"：
    ///   · 成员的隐藏会话建在这个目录对应的工程容器里（AIChatDialog::ensureGroupMemberSession），
    ///     所以切工程不会产生同成员的第二份会话，工作台的"它在干什么"也不会查错对象；
    ///   · 成员的 dispatcher/fileTool/fileChange 都落在它上面（applyGroupWorkDirOverride）。
    /// 空值拒绝建群 —— 群里"没有共同工作区"从来没被实际用过，却让会话归属变成"看当时谁在前台"。
    QString createGroup(const QString& name, const QStringList& members,
                        const QString& adminBotId, const QString& mode,
                        const QString& workDir, QString* err);

    /// 局部更新（只覆盖 patch 里出现的键：name / adminBotId / mode / notice / workDir / members）。
    bool updateGroup(const QString& id, const QJsonObject& patch, QString* err);

    /// 删群：房间历史归档到 `<userDataRoot>/archive/groups/<id>.json`（不是直接删——DS Bot
    /// 同口径 "its history is archived"）；进行中的轮次作废（前端转圈即刻停止）。
    bool removeGroup(const QString& id);

    /// 用户或 bot 在群里发一条消息。空返回 = 成功（可能已排队）；非空 = 拒绝原因。
    /// 群空闲则立刻开一轮；正在发言则消息先落房间、等本轮结束再开新一轮。
    ///
    /// *wokeOut（可空）= 这条消息排定的发言人（bot id，按发言顺序）。**空表 = 没人需要应答**
    /// （消息只落房间、不起轮）：admin（群主主导）模式下群主自己发一条不含 @ 的话正是这一支
    /// —— group_post 的执行器据此给模型一句实话，而不是"成员会依次回答"。
    /// 排队情况下同样会填（发言顺序此刻就能算出来，startRound 之后用的是一套规则）。
    ///
    /// quoteSeq > 0 = 引用房间里该 seq 的消息：被引正文以**快照**形式随本条落盘，之后随本条
    /// 一起投喂给成员（原消息滑出增量窗口也不丢）—— 引用真正进上下文，不是纯 UI 装饰。
    ///
    /// images = 前端附件数组 `[{filename,mime,dataUrl}]`：落盘到本群的图片目录
    /// （`groups/<id>/images`，锚点就是房间文件路径），房间消息里只存 `[{file,mimeType}]`
    /// **引用**（不存 base64 —— 房间文件每次 loadMessages 全量读，塞 base64 会让它膨胀）。
    /// 这些图片随它们所在的那条消息一起投喂给"还没读过这条消息"的成员（见 wakeSpeaker /
    /// botTurnRequested 的 images 参数），成员侧走 image_url content block，多模态模型直接看图。
    ///
    /// *injectedOut（可空）= 这条消息有没有**在本轮之内就地派活**：群主在并行轮里 @ 到的成员
    /// 若本轮没有活动槽位，会立刻开槽开工（不进 _pendingPosts）。true = 已经开工，false =
    /// 落房间而已（排队等下一轮 / 没人需要应答）。回执据此说真话。
    QString post(const QString& groupId, const QString& fromBotId,
                 const QString& fromName, const QString& text,
                 QStringList* wokeOut = nullptr, qint64 quoteSeq = 0,
                 const QJsonArray& images = QJsonArray(),
                 bool* injectedOut = nullptr);

    /// 删除房间里 seq 这条消息。**真删除**：房间文件里移除它，并把引用过它的消息里的引用
    /// 快照一并抹掉（否则被删正文会随引用继续进上下文）；再发 groupMessageDeleted 让宿主把
    /// 已投喂进成员隐藏会话的那一行也抹掉 —— 删除要影响上下文，不能只从房间视图消失。
    /// 找不到（群不存在 / 无此 seq）返回 false。进行中的轮次不受影响（触发正文是拷贝）。
    bool removeMessage(const QString& groupId, qint64 seq);

    /// 清空房间：消息全删，各成员已读游标推到当前序号（老消息不再投喂），并 reset 成员的
    /// 群上下文（宿主收到 groupMessagesCleared 后清掉隐藏会话里的群历史）。seq 不回退，
    /// 避免与旧消息撞号。群不存在返回 false。
    bool clearMessages(const QString& groupId);

    /// 重置若干成员对本群的上下文（`group_reset_context` 的执行口）。与 clearMessages 的
    /// 差别在**粒度与范围**：默认房间消息一条不动 —— 用户看得见的对话历史不是"过期"的那份，
    /// 成员脑子里记的那份才是，只把这些成员的隐藏会话历史作废（已读游标推到当前序号，
    /// 老消息不会再被增量投喂回来）。成员跑偏、带着上一轮的错误结论继续干时用它，比
    /// "清空聊天记录"精准得多。
    /// botIds 为空 = 全员；includeRoom = true 才连房间消息（含图片目录）一起删，此时**所有**
    /// 成员的游标都推进（房间空了，谁都不该再读到旧消息），但成员历史仍只重置 botIds 这批。
    /// 真正清历史的是宿主（收到 memberContextReset 后清内存 + 落库）：控制器按设计不碰
    /// ChatSession。群不存在 / 给的名字一个都不在群里返回 false（原因写进 *err）。
    bool resetMemberContext(const QString& groupId, const QStringList& botIds,
                            bool includeRoom, QString* err);

    /// 宿主在**轮次结束时**回填"本轮改了哪些文件"，落一条房间提示（text 与 changes 都空则什么都不做）。
    /// 落成 kind="changes" 的消息：前端把它渲染成"本轮改动"卡片（文件名 + +m -n，可点开），
    /// text 是给不支持结构化渲染的场景（导出 Markdown / 纯文本视图）的兜底文案。
    ///
    /// 为什么由宿主调：文件改动记在各成员隐藏会话自己的 FileChangeTracker 上，而控制器按设计
    /// 不碰 ChatSession。宿主算好摘要后交给这里落房间 —— 用户在群里就能看见"这轮动了哪些文件、
    /// 各 +m -n"，不必逐个点开成员工作台。主聊天的对应物是聊天区顶部的 FileChangeBar，
    /// 群视图没有那根栏，落在房间流里是最贴近"通知"的位置。
    void appendRoundChangeNote(const QString& groupId, const QString& text,
                               const QJsonArray& changes = QJsonArray());

    /// 用户主动中止该群正在进行的这一轮（前端轮次条上的"停止"）：
    /// 本轮作废（所有槽位不再结算）、**排队中的消息一并丢弃**、房间留一条系统提示，
    /// 并发 groupRoundCancelled 让宿主把成员隐藏会话里还在跑的流 abort 掉 —— 否则
    /// 用户按了停止，成员却还在后台把话说下去、轮末又开新一轮。
    /// 不向任何 1:1 回投（中止是用户的意图，回投会把发起它的 bot 又唤醒起来）。
    /// 没有进行中的轮次返回 false（原因写进 *err）。
    bool cancelRound(const QString& groupId, QString* err = nullptr);

    /// 停止某位成员本轮的发言（前端轮次条槽位上的"停止"/群主的 group_stop_member 工具）：
    /// 该成员本轮**活动的槽位**（speaking，或还在 waiting 的）记为 stopped，房间留一条系统
    /// 提示，发 groupMemberTurnStopped 让宿主 abort 它的隐藏会话流，随后按共用推进口继续
    /// 本轮 —— 其余发言者/排队者不受影响；它是本轮最后一个待办时本轮随之结束（排队消息照常
    /// 开新一轮）。已经结算的槽位不受影响（晚到的回调被 advanceRound 幂等忽略）。
    /// 该群没有进行中的轮次、或该成员本轮没有活动槽位（不在本轮/已结算）时返回 false
    /// （原因写进 *err）。
    bool stopMemberTurn(const QString& groupId, const QString& botId, QString* err = nullptr);

    /// 停止本轮**所有**成员的发言（群主的 group_stop_all 工具）：speaking 与 waiting 的槽位
    /// 一律记为 stopped，本轮标记完成（不再给群主插自动收尾回合 —— 要的是"都停下"，不是
    /// "换个人接着说"），排队中的消息一并丢弃（停下之后再自动开一轮等于没停），房间留一条
    /// 系统提示，并逐位发 groupMemberTurnStopped 让宿主 abort 成员隐藏会话里还在跑的流。
    /// 所有槽位结算完毕后走共用推进口：本轮随之结束，结果只留在房间（与 cancelRound 的
    /// 差别是它并非"用户中止"——轮次正常收尾，只是没人再发言）。
    /// 该群没有进行中的轮次、或本轮没有任何活动槽位时返回 false（原因写进 *err）。
    bool stopAllMemberTurns(const QString& groupId, QString* err = nullptr);

    /// 群作用域的**直达消息**（group_assign）：投给该成员的群隐藏会话，而不是 1:1 信箱。
    /// 群空闲 → 立刻给它开一个直达回合；它正忙 → 消息留在群里那条队列，它下一次工具轮
    /// 边界先读，或本回合结束后由一个直达槽接上。空返回 = 已投递；非空 = 拒绝原因。
    /// 房间不重复张贴这条消息：它只属于收件人的工作台（结果由它照常发言贴回房间）。
    QString deliverMemberMessage(const QString& groupId, const QString& fromBotId,
                                 const QString& fromName, const QString& toBotId,
                                 const QString& text);

    /// 群隐藏会话收件箱有新消息（BotMessageRouter::groupBotWakeRequested 的落点）：
    /// 成员空闲就唤醒，忙就让消息留在队列里。可安全重复调用（幂等）。
    void onMemberInboxWake(const QString& groupId, const QString& botId);

    /// group_read_member_output 的控制器侧快照（宿主侧的实时输出见
    /// AIChatDialog::groupMemberLiveJson）：该成员本轮槽位里**最活跃**的一个 ——
    /// inRound / status（speaking > waiting > stopped > 已结算）/ toolCount / startedAtMs
    /// （真开工时刻，ms；0 = 还没开工）/ sinceSecs（开工至今的秒数，仅开工后有）。
    /// 群空闲或该成员本轮没有槽位时 inRound=false，其余字段缺省。
    QJsonObject memberTurnSnapshot(const QString& groupId, const QString& botId) const;

    /// 某成员说完（AIChatDialog 在整轮结束时调用）。failed=true 记为失败并继续推进，
    /// 防止一个成员的错误把整个群卡死。该成员不在本轮说话/已结算时静默忽略（幂等）。
    void advanceRound(const QString& groupId, const QString& speakerBotId,
                      const QString& replyText, bool failed);

    /// 带轮次身份的结算（**推荐入口**，AIChatDialog 走这个）：exchangeId 非空且与本轮不符
    /// 时静默忽略。迟到的完成回调（看门狗已判失败、上一条流超时后才回来，或成员被停止后
    /// 才收尾）绝不能把发言结算到**下一轮**的同名槽位上 —— 那会把上一轮的文字贴进新轮次，
    /// 同时把新轮次的槽位提前标成 posted。
    /// 保留 advanceRound 的旧签名（导出符号 ABI）给不需要身份的调用方。
    void advanceRoundForExchange(const QString& groupId, const QString& exchangeId,
                                 const QString& speakerBotId, const QString& replyText,
                                 bool failed);

    /// 该群**排队等下一轮**的消息条数（`post()` 在轮次进行中收到的新指令都进这个队列）。
    /// group_post 的回执用它说真话：「已排队，本轮结束后自动开一轮」，而不是让模型以为
    /// 成员马上就会回应。
    int pendingPostCount(const QString& groupId) const;

    /// 群主标记本轮完成（group_finish 工具的执行口）：此后不再自动安排收尾回合 ——
    /// 这是"群聊停下来"的显式口（成员说完、群主也没话说时，只有它能让本轮干净收尾）。
    /// 房间留一条系统提示（note 非空时附在完成提示后面，作为一句收尾说明）。
    /// 仅当 botId 本轮正在发言、且没有其他成员在排队/发言时成立（别人的成果还在路上时
    /// 标完成，会让它们说完无处收尾）；否则返回 false 并写 *err。
    bool finishRound(const QString& groupId, const QString& botId, const QString& note,
                     QString* err);

    /// 成员的后台任务完成（BackgroundTaskWatcher 调）：房间留一条提示；群空闲时给该成员
    /// 安排一个"接着说"的回合（发言顺序强制为该成员），让它把结果接下去 —— 子 Bot 也是
    /// 代理，跑完后台命令要有人叫醒它。群忙时不插队，只留提示（该成员下一轮的增量里会读到）。
    /// 返回是否真的起了一轮。
    bool memberBackgroundDone(const QString& groupId, const QString& botId, const QString& text);

    /// 该成员的回合**真正开工**（AIChatDialog 已把 prompt 落进它的隐藏会话）：
    /// 把槽位计时刷新到此刻 —— 看门狗按"真开工时刻"计时，而不是唤醒时刻。
    /// exchangeId 对不上（本轮已被替换）/槽位已结算时不动作。
    void noteTurnStarted(const QString& groupId, const QString& exchangeId,
                         const QString& botId);

    /// 唤醒被"会话还忙"挡下（AIChatDialog::onGroupBotTurnRequested 早退分支）：
    /// 清掉槽位的开工计时，看门狗下一拍就补发一次唤醒。丢一次唤醒不该让整个群
    /// 静默到 10 分钟超时 —— 补发仍被挡就下一拍再来，超时上限仍由看门狗兜底。
    void noteTurnDeferred(const QString& groupId, const QString& exchangeId,
                          const QString& botId);

    /// 成员的回合**有实质进展**（宿主在工具轮起止/结果回写时调用）：把槽位计时刷新到
    /// 此刻 —— 看门狗从"最后一次进展"起算，长任务不因**总时长**超 10 分钟被误判失败；
    /// 真正连续 10 分钟无任何动静才按失败推进。槽位已结算/不属于该 bot 时不动作。
    /// addTools = 本次工具轮新发出的调用数（>0 时累计进槽位并 emit，供轮次条进度 chip）。
    void noteTurnProgress(const QString& groupId, const QString& botId, int addTools = 0);

    QJsonArray messagesJson(const QString& groupId) const;   // 房间消息（时间正序）
    QJsonArray groupsJson() const;                           // 群列表 + lastMessage + activeRound
    QJsonObject roundJson(const GroupRound& r) const;
    /// 该群是否有进行中的轮次（delete_group 保护：DS Bot 拒绝"round 还没结束"就删群）。
    bool groupBusy(const QString& groupId) const;

    /// 成员隐藏会话的落盘文件：`<UserDataRoot>/group_sessions/<groupId>_<botId>.json`。
    /// 独立子目录 —— 不进聊天列表的 chat_*.json 扫描（不会"凭空多对话"），也不与
    /// 房间消息 groups/<groupId>.json 同名同目录。群删除/清空时连带清理（见 removeGroup /
    /// clearMessages）。groupId 或 botId 为空返回空串（调用方按"不落盘"处理）。
    static QString memberSessionFile(const QString& groupId, const QString& botId);

    // ── QWebChannel 桥接接口（直接 registerObject("groupChat")，不走 AIChatRender 转发） ──
    Q_INVOKABLE QJsonArray getGroups() const { return groupsJson(); }
    Q_INVOKABLE QJsonArray getGroupMessages(const QString& groupId) const { return messagesJson(groupId); }
    Q_INVOKABLE bool addOrUpdateGroupJson(const QJsonObject& def);
    Q_INVOKABLE bool removeGroupJson(const QString& id) { return removeGroup(id); }
    Q_INVOKABLE bool postMessageJson(const QString& groupId, const QString& text,
                                     qint64 quoteSeq = 0, const QString& imagesJson = QString());
    /// 删除单条房间消息（前端 hover 出的"删除"）；真删除，见 removeMessage。
    Q_INVOKABLE bool deleteMessageJson(const QString& groupId, qint64 seq)
    { return removeMessage(groupId, seq); }
    /// 清空房间（前端群设置里的"清空聊天记录"）；见 clearMessages。
    Q_INVOKABLE bool clearMessagesJson(const QString& groupId) { return clearMessages(groupId); }
    /// 用户中止本轮（前端轮次条的"停止"）；见 cancelRound。没有进行中的轮次回 false。
    Q_INVOKABLE bool cancelRoundJson(const QString& groupId)
    {
        QString err;
        return cancelRound(groupId, &err);
    }
    /// 用户停止单个成员的本轮发言（前端轮次条槽位上的"停止"小按钮）；见 stopMemberTurn。
    /// 该成员本轮没有活动槽位回 false。
    Q_INVOKABLE bool stopMemberJson(const QString& groupId, const QString& botId)
    {
        QString err;
        return stopMemberTurn(groupId, botId, &err);
    }

Q_SIGNALS:
    void groupListChanged();                                            // 群增删改
    void groupMessageAppended(const QString& groupId, const QJsonObject& msg);
    void roundStateChanged(const QString& groupId, const QJsonObject& round);  // 空对象 = 本轮结束
    void groupRemoved(const QString& groupId);                          // 宿主关掉该群的隐藏会话
    /// 单条消息被删（真删除）：宿主据此把已投喂进成员隐藏会话的 [#seq] 行抹掉。
    void groupMessageDeleted(const QString& groupId, qint64 seq);
    /// 房间被清空：宿主据此 reset 成员隐藏会话里的群上下文。
    void groupMessagesCleared(const QString& groupId);
    /// 某位成员的群上下文被重置（resetMemberContext / 群主的 group_reset_context）：
    /// 宿主据此清掉它隐藏会话里的群历史并落库；正在说话的成员挂 _groupClearPending，
    /// 停下后再清（与 groupMessagesCleared 同一条落地路径）。
    void memberContextReset(const QString& groupId, const QString& botId);
    /// 本轮被用户中止（cancelRound）：宿主据此 abort 该群成员隐藏会话里还在跑的流。
    void groupRoundCancelled(const QString& groupId);
    /// 单个成员的发言被停止（stopMemberTurn：前端槽位停止按钮 / 群主的 group_stop_member）：
    /// 宿主据此 abort 该成员隐藏会话里还在跑的流（范围收窄到一位成员，与 groupRoundCancelled
    /// 同款；没在跑的会话忽略）。
    void groupMemberTurnStopped(const QString& groupId, const QString& botId);
    /// 某位成员的槽位被状态机**判为失败**（看门狗超时、成员被删）。宿主必须据此真正结束
    /// 它隐藏会话里还在跑的回合（不是抬一下停止位了事，见 AIChatDialog::forceEndSessionTurn）：
    /// 只记一笔「没能发言」而让会话继续跑，用户看到的是工作台一直"处理中"却再也不出字，
    /// 而且它晚到的回复还可能串进后面的轮次。
    void memberTurnAbandoned(const QString& groupId, const QString& exchangeId,
                             const QString& botId);
    void botTurnRequested(const QString& groupId, const QString& exchangeId,
                          const QString& botId, const QString& prompt,
                          const QJsonArray& images);

private:
    explicit GroupChatController(QObject* parent = nullptr);
    Q_DISABLE_COPY(GroupChatController)

    void load() const;
    bool save() const;
    QString messagesPath(const QString& groupId) const;
    void loadMessages(const QString& groupId) const;
    /// 房间快照（version/seq/seen/messages）。COW：messages 隐式共享，构建成本只有几个键。
    QJsonObject roomSnapshotJson(const QString& groupId) const;
    /// 同步写盘（清空/删除等破坏性操作内部用；正常追加走 scheduleMessagesSave）。
    void saveMessages(const QString& groupId) const;
    /// 后台合并写：同一个群的未完成写盘会被最新快照原位替换；不阻塞 GUI。
    void scheduleMessagesSave(const QString& groupId) const;
    /// 房间消息序号：appendMessage 分配，随房间文件落盘（老文件按索引补号）。
    qint64 latestSeq(const QString& groupId) const;
    /// 按 seq 找房间消息在 _messages 里的下标；找不到返回 -1（引用解析/删除定位用）。
    int indexOfSeq(const QString& groupId, qint64 seq) const;
    /// 把该成员的阅读游标推到最新（交出发言权时调用，DS 的 room.seen[member] = room.seq）。
    void markSeen(const QString& groupId, const QString& botId);
    /// 该成员还没看过的房间行（排除它自己说过的话）——每轮 prompt 只带这个增量。
    QJsonArray unseenLines(const QString& groupId, const QString& botId) const;
    /// 该成员还没看过的行里带的图片（`[{file,mimeType}]`，上限 kPromptImageMax）：
    /// 图片随它所在的那条消息投喂，读过了就不再喂（与增量投喂同口径 —— 不然每轮都要
    /// 重发一遍 base64，token 会随轮数线性膨胀）。wakeSpeaker 在推游标**之前**取。
    QJsonArray unseenImages(const QString& groupId, const QString& botId) const;
    /// 拼增量 prompt → 推游标 → 唤醒该成员（顺序与 DS 一致：先读游标再推）。
    /// botId 必须显式传入：并行模式下同一次 startRound 会连着唤醒多位成员。
    void wakeSpeaker(const GroupDef& g, GroupRound& r, const QString& botId);
    /// 本轮里某成员已占的发言槽位数（@mention 二次插入的上限判定用）。
    int slotsOfMember(const GroupRound& r, const QString& botId) const;

    /// 起一轮：按 MVGroupTools::roundOrder 排定发言顺序并唤醒第一位发言者。返回本轮排定的
    /// 发言人（空 = 没人需要应答：已提前返回、未起轮，消息只落房间）。
    /// forcedOrder 非空 = 用给定的发言顺序（成员后台任务完成后的"接着说"回合：只叫那一位），
    /// 不做 @ 解析、也不把 fromBotId 从顺序里摘掉。
    QStringList startRound(const QString& groupId, const QString& fromBotId,
                           const QString& fromName, const QString& text,
                           const QStringList& forcedOrder = QStringList());
    /// 一次槽位结算（advanceRound 把某槽记成 posted/passed/failed、stopMemberTurn 把某槽记成
    /// stopped）之后的共用推进口：本轮结束（排队消息开新一轮）/ 还有人说话（只刷头部
    /// 状态）/ 唤醒下一个排队者。三个出口都从"当前槽位状态"重新计算，停止与正常交稿共用同一
    /// 套推进规则。_rounds 里已无本轮时静默返回（陈旧回调）。
    void advanceAfterSettlement(const QString& groupId);
    /// advanceRound / advanceRoundForExchange 的共用实现（exchangeId 空 = 不校验身份）。
    void settleSpeakerTurn(const QString& groupId, const QString& exchangeId,
                           const QString& speakerBotId, const QString& replyText, bool failed);
    void appendMessage(const QString& groupId, QJsonObject msg, bool persist);
    /// 系统提示落房间（kind=note，前端渲染为一行灰字）：用于"没人需要接话"、
    /// "本轮无人发言"、"房间达到条数上限"这类**本会静默**或有后果的状态，让房间不装作
    /// 什么都没发生。
    void appendRoomNote(const QString& groupId, const QString& text);
    void emitRound(const QString& groupId);
    QString buildTurnPrompt(const GroupDef& g, const GroupRound& r, const QString& botId) const;

    // ── 群主监督回合 / 直达消息（Personal Agent · 双通道 P0） ──
    /// 把一条成员进展（完成 / 失败 / @ 群主 / 用户新指令）并入群主的**下一口监督回合**。
    /// 不直接开流：群主正在说时事件先攒着，它一结算就由 advanceAfterSettlement 唤醒。
    void enqueueSupervisorEvent(const QString& groupId, const QString& line);
    /// 群主当前没有活动槽、且有挂起事件（或 forInbox = 群主收件箱里有直达消息）→
    /// 插一个监督槽并唤醒。返回是否真的叫起来了。
    bool wakeSupervisorSlot(const GroupDef& g, GroupRound& r, bool forInbox = false);
    bool supervisorActive(const GroupRound& r) const;
    bool memberActive(const GroupRound& r, const QString& botId) const;
    int workerSpeakingCount(const GroupRound& r) const;
    /// 在轮内给这批成员开直达槽（群主 → 监督槽；worker 受 maxParallel 约束，多余排队）。
    /// 返回本轮就地开工的成员 id（其余全是排队）。
    QStringList appendDirectSlots(const GroupDef& g, GroupRound& r, const QStringList& ids,
                                  const QString& byBotId, qint64 now);
    /// 本轮还有"没人在处理"的直达消息（决定本轮不能结束）。
    bool hasOrphanGroupInbox(const GroupDef& g, const GroupRound& r) const;
    /// 槽位结算/被停时，把它取走却没投喂的直达消息退回队列。
    void requeueSlotInbox(const QString& groupId, GroupRoundSlot& s);
    /// onMemberInboxWake 的实际动作（延后一拍执行，避免在状态机结算中途重入）。
    void pumpMemberInbox(const QString& groupId, const QString& botId);
    void scheduleMemberPump(const QString& groupId, const QString& botId);

    QStringList mentionedMembers(const GroupDef& g, const QString& text) const;
    bool validateGroup(GroupDef& def, QString* err) const;
    void pruneMissingBots();
    void armWatchdog();
    void onWatchdog();

    // mutable：const 查询接口（messagesJson）也要按需懒加载
    mutable bool _loaded{false};
    mutable QString _loadedPath;
    mutable QList<GroupDef> _groups;
    mutable QHash<QString, QJsonArray> _messages;
    mutable QHash<QString, bool> _messagesLoaded;
    mutable QHash<QString, qint64> _seq;                   // groupId -> 最新房间消息序号
    mutable QHash<QString, QHash<QString, qint64>> _seen;  // groupId -> 成员 botId -> 已读序号

    QHash<QString, GroupRound> _rounds;                    // groupId -> 进行中的轮次
    QHash<QString, QList<QJsonObject>> _pendingPosts;      // groupId -> 本轮结束后要开的消息
    QHash<QString, QStringList> _pendingBgWakes;           // groupId -> 本轮结束后要唤醒接着干后台任务的成员
    /// groupId -> 下一口监督回合要处理的事件行（成员完成/失败/@群主/轮内用户消息）。
    /// admin 模式专用：这些事件不再走 1:1 回执，统一由群主的监督回合在群隐藏会话里处理。
    QHash<QString, QStringList> _pendingSupervisorLines;
    QSet<QString> _memberPumps;        // "groupId\nbotId" -> 直达唤醒已排一拍（去重）
    QHash<QString, bool> _capWarned;   // groupId -> "已达房间上限"提示已发（低于上限自动重新武装）
    QTimer _watchdog;
};

#endif // GROUPCHATCONTROLLER_H
