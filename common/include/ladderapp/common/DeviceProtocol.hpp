#pragma once
// =============================================================================
// LA1 设备通信协议（LadderApp Device Protocol v1）
// IEC 61131-3 runtime <-> 上位机（编辑器"设备管理器"）之间的会话协议。
//
// 一、定位
//   IEC 61131-3 规定语言与运行时语义，不规定线上帧格式；IEC 61131-5 规定了
//   "PLC 与上位系统之间的通信服务"（连接管理 / 程序控制与状态 / 数据访问 /
//   时间 / 诊断）。本协议把这些服务落到一条 TCP 会话上，服务码按 61131-5
//   的分类划分，帧格式自定（小、可流式重组、负载可扩展）。
//
// 二、帧格式（大端；16 字节定长帧头 + 变长 UTF-8 JSON 负载）
//     偏移  长度  字段
//       0    4    magic   = "LA1\0"（C 串 "LA1" 补 NUL 凑满 4 字节）
//       4    2    version u16 = 1（协议版本，不兼容变更时递增）
//       6    2    service u16 服务码（见 Service）
//       8    4    seq     u32 请求序号；应答回填同一 seq
//                         （0 = 单向通知，服务端可主动推送，当前保留未启用）
//      12    4    length  u32 负载字节数（<= kMaxPayload）
//      16    n    payload UTF-8 JSON 文本（空负载按 "{}" 编码）
//
// 三、会话约定
//   1. 客户端连上后先发 Hello 做能力协商，服务端回设备标识 + 能力表 + 当前状态；
//   2. 每个请求恰好一个应答：
//        成功 {"ok":true, ...业务字段}
//        失败 {"ok":false,"code":<Err>,"message":"人类可读原因"}
//   3. 应答 seq 与请求一致；客户端超时后放弃，迟到应答按未知 seq 丢弃；
//   4. 任何帧头/长度/魔数错误 = 协议错误，接收方立即关闭连接（防止错位续传）。
//
// 四、服务码（按 61131-5 分类）
//     会话与连接管理  0x0001 Hello   0x0002 Ping   0x0003 Error
//     程序控制与状态  0x0010 GetState 0x0011 SetState
//     程序下载        0x0017 Download（整包工程文本；full=停机重装，
//                      change=在线修改：周期边界换入，不打断运行）
//     数据访问        0x0012 GetVars  0x0013 SetVars
//     强制访问        0x0014 ForceVars 0x0015 ReleaseForce 0x0016 GetForces
//     时间与时钟      0x0020 GetTime  0x0021 SetTime
//     网络与设备标识  0x0030 GetNet   0x0031 SetNet  0x0032 Identify
//     参数与掉电保存  0x0040 GetSettings 0x0041 SetSettings
//     应用与资源      0x0050 GetApp   0x0051 GetTaskStats
//                     0x0052 GetTrace 0x0053 SetTrace（采样记录）
//     诊断与日志      0x0060 GetLog
//     互操作映射      0x0070 GetMap（Modbus 地址表 + OPC UA 节点表，见下）
// =============================================================================
#include <cstddef>
#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

namespace ladderapp {
namespace proto {

using json = nlohmann::json;

// ---- 帧常量 ----
inline constexpr char kMagic[4] = {'L', 'A', '1', '\0'};  // "LA1" + NUL 补齐 4 字节
inline constexpr std::uint16_t kVersion = 1;
inline constexpr std::size_t kHeaderSize = 16;
inline constexpr std::size_t kMaxPayload = 8u * 1024u * 1024u;  // 8 MB
inline constexpr std::uint16_t kDefaultPort = 12111;  // 默认监听/连接端口

// ---- 服务码（见文件头分类） ----
enum class Service : std::uint16_t {
    Hello       = 0x0001,
    Ping        = 0x0002,
    Error       = 0x0003,  // 仅应答用：服务端无法解析请求时的统一错误帧

    // ---- 身份（用户与组）----
    // 设备上配了用户（DeviceSettings::access）之后，除 Hello/Ping/Identify/Login
    // 外的每个请求都要带会话令牌（请求里的 "token" 字段），服务端按令牌对应的
    // 用户组校验权限位。没配用户时这两个服务也能调，但 Login 会如实回
    // {"enabled":false}（不伪造一个"登录成功"）。
    // Login  请求 {user, password} ->
    //   {ok:true, enabled:true, token:"<32 hex>", user, group, mask, permissions:["view",...]}
    //   失败：kForbidden + 人话原因（"用户不存在或口令错误"不区分两者 —— 区分等于
    //   告诉攻击者哪些用户名存在）。
    Login       = 0x0004,
    // Logout 请求 {token}（或直接复用请求里的 token）-> {ok:true, released:bool}
    //   令牌无效也回 ok（幂等：断开重连时重复登出不该报错）。
    Logout      = 0x0005,

    GetState    = 0x0010,  // 请求 {} -> {state,loaded,fake,cycleUs,...}
    SetState    = 0x0011,  // 请求 {state:"run"|"pause"|"stop"}
    GetVars     = 0x0012,  // 请求 {} 全量 | {names:[...]} 定向 -> {vars:{..}}
    // 请求 {vars:{name:value,...}} 写变量；值可以是数字、布尔、字符串或数组
    // （数组 = 一个 ARRAY/STRUCT 变量的逐元素值，行主序）。
    //   文本按**声明类型**解释：STRING 原样按容量截断；整型/BOOL 收十进制、0x/16#/2#
    //   （BOOL 另外收 TRUE/FALSE）；REAL/LREAL 收小数。整数变量给小数、个数与叶子数
    //   不符、名字不存在，都逐条点名拒绝，不静默截断、不半截写入。
    //   -> {applied:N, skipped:[名字...], rejected:[{name,why}...]}
    //   skipped 与 rejected 同一批名字（前者保持老客户端的读法），原因在后者。
    SetVars     = 0x0013,  // 请求 {vars:{name:value,...}} 写变量（值可为文本/数组）

    // 强制（IEC 61131-5 资源管理服务的 force_variable / release_variable）。
    // 与 SetVars 的区别是本质性的：SetVars 只改这一格一次，下一拍程序的赋值或
    // 周期头的输入注入就把它覆盖掉；ForceVars 进运行期的强制表，此后**任何**写到
    // 那一格的值都被吞掉（程序、注入、上位机写值一视同仁），强制值活到撤除为止。
    // 请求 {vars:{name:value,...}}（值为数字/布尔/字符串）->
    //   {applied:N, skipped:[{name:"..",why:".."}]}
    // 被拒的原因逐条带回（不存在 / 形态不符 / 只读访问名），不悄悄少写。
    ForceVars   = 0x0014,
    // 撤强制：{names:[...]} 逐个撤，或 {all:true} 全撤 -> {released:N, unknown:[...]}
    ReleaseForce = 0x0015,
    // 读强制表（监视表/上位机据此显示"这一格是被强制的"）：
    // 请求 {} -> {forces:[{name, value, text}], count:N}
    //   value 是原始值（数字或字符串），text 是按声明类型排版的显示文本
    GetForces   = 0x0016,

    GetTime     = 0x0020,  // -> {dateTime,epochMs,timeZone,uptimeMs}
    SetTime     = 0x0021,  // {dateTime:"YYYY-MM-DDTHH:MM:SS"}（本地时间）

    GetNet      = 0x0030,  // -> {adapters:[{index,name,ip,mask,gateway,dhcp,...}]}
    SetNet      = 0x0031,  // {index|name, dhcp, ip, mask, gateway}
    Identify    = 0x0032,  // 识别设备：runtime 控制台/日志打出标识条目

    GetSettings = 0x0040,  // 错误运行模式 / 掉电保存 / 时区 等设备设置
    SetSettings = 0x0041,

    // ---- 用户与组（设备侧用户表）----
    // 口令只以 PBKDF2 派生值存在于设备上：GetUsers **不返回** salt/hash，
    // 只给"有没有设口令"；SetUsers 收明文口令（TLS 尚未提供，链路本身是明文，
    // 这一点在文档里明写，不假装安全）。
    // GetUsers 请求 {} -> {enabled:bool, users:[{name,group,enabled,hasPassword}],
    //                      groups:[{id,name,mask,permissions:[...]}]}
    //   enabled=false（没有用户）= 不做身份校验，任何能连上的人都是管理员。
    // SetUsers 请求 {users:[{name,group,enabled,password?}]}（**整体替换**：
    //   不传 password = 保留原口令；传空串 = 该用户口令被清掉 → 整笔拒绝）->
    //   {ok:true, count:N}
    //   校验与 AccessConfig::ValidateAndReplace 同一套（重名/未知组/无口令/
    //   没有启用中的管理员），失败整笔不生效。
    GetUsers    = 0x0042,
    SetUsers    = 0x0043,

    GetApp      = 0x0050,  // 工程 / POU / 任务 / EtherCAT 组态摘要
    // 任务监视（对齐 CODESYS 在线任务视图的那几列）：每任务的激活次数、耗时上下界、
    // 实际周期与抖动、超时次数、看门狗参数与当前状态。
    // 请求 {} -> {scheduled:bool, basePeriodUs:N, tasks:[{name,type,state,intervalUs,
    //   priority,watchdogUs,watchdogEnable,watchdogSensitivity,lastUs,minUs,maxUs,
    //   lastIntervalUs,avgIntervalUs,maxJitterUs,activations,overruns,segs}]}
    // 无任务表时 scheduled=false、tasks 为空 —— 上位机据此显示"每周期全段执行"。
    GetTaskStats = 0x0051,

    // Trace（采样记录）：对齐 CODESYS Trace 对象的**最小形态** —— 采样变量表 +
    // 采样周期（按本对象的节拍抽点）+ 触发条件（沿 / 电平 / BOOL 表达式）+ 环形缓冲
    // + CSV 导出。一个应用可以有**多个具名对象**（CODESYS: Application 下多个 Trace
    // 节点），名字在协议里就是 `name`；缺省 = 第一个对象，老上位机的请求照旧能读。
    // 曲线视图在设备管理器的「Trace」页上画，协议只给数据点。
    // GetTrace 请求 {name?:string, max?:N}（max 0/缺省 = 全部） ->
    //   {name, names:[...], exists, armed, triggered, triggerCycle, count, capacity,
    //    config:{vars:[], decimation, capacity, triggerVar, triggerEdge, triggerExpr,
    //            triggerLevel, triggerTolerance, triggerHysteresis, postTrigger},
    //    points:[{cycle, uptimeUs, values:[...]}]}
    //   values 与 config.vars 同序；某列读不到（名字不在声明表里）时该位置是 null。
    //   triggerEdge: "none"|"rising"|"falling"|"change"|"above"|"below"|"equal"。
    //   "above"/"below" compare with triggerLevel; "equal" compares with
    //   triggerTolerance (0 = exact). Level kinds are conditions and are judged on the
    //   first sampled cycle too, so arming while the condition holds triggers at once.
    //   triggerExpr（非空）= BOOL 表达式触发，与 triggerVar/triggerEdge 互斥；求值不
    //   出来（未定义名字/除零）按"这一拍无法判断"，不会伪造电平。
    //   triggerHysteresis > 0 = 回差：触发后条件离开回差带才复位、再次进入才重触发
    //   （触发点标记跟着走）；0 = 一次性锁存（改造前的行为）。
    //   请求 {format:"csv"} -> {name, csv:"<整份 CSV 文本>", count:N}（导出走这条，
    //   免得编辑器侧再写一份列序/精度不同的排版）。
    // SetTrace 请求 {action:"config"|"start"|"stop"|"clear"|"remove", name?:string,
    //   config?:{name?,...}} -> {name, names, exists, armed, triggered, count, config}
    //   config 的字段与 GetTrace 回读的同名同义；action=config 只改配置并清空已采点
    //   （改了变量表还留着旧点，列就对不上了）。未知 triggerEdge / 非有限
    //   triggerLevel / 负 tolerance / 负 hysteresis 都是 BadRequest，不静默退回缺省。
    //   action=remove 必须带 name（空名字的含义是"第一个对象"，不能拿来删）。
    GetTrace    = 0x0052,
    SetTrace    = 0x0053,

    GetLog      = 0x0060,  // {max:N, levelMask?:N, category?:N, source?:string,
                           //  beforeSeq?:N} ->
                           //   {count, counts:[5], sources:[string], firstSeq, lastSeq,
                           //    entries:[{seq,uptimeMs,wallClock,level,category,
                           //              source,text}]}
                           // 等级/类别/成分过滤在服务端做（缓冲区不过滤，只在不显示时筛）；
                           // 不传 levelMask = 全档，不传 source = 所有成分，与"只给 max"的
                           // 旧调用等价。level 是**日志五档**（LogLevel：调试/信息/警告/
                           // 错误/例外），不是诊断缓冲区的 DiagSeverity —— 对侧这两条
                           // 通路本来就是两套严重性词表（见 E2/E8）。
                           // beforeSeq 非 0 = 只要更旧的一页（日志页"较旧"按钮）；
                           // firstSeq/lastSeq 是环形缓冲的首尾序号，用来判"还有没有更旧的"；
                           // counts 是每档条数（下标 = LogLevel），不受 levelMask 影响。

    // 互操作映射：runtime 同时开着 Modbus TCP 与 OPC UA 两个标准服务端，
    // 上位机需要一张"标准地址/节点 <-> runtime 变量"的对照表才知道往哪读写。
    // 请求 {} -> {modbus:{coils,inputs,holding,inputRegs}, opcua:{endpoint,nodes}}
    GetMap      = 0x0070,

    // 记忆区划分：各区总容量/已用/可用/使用率 + 逐条分配清单
    // （对齐 CODESYS 的"编译 → 记忆区"视图）。请求 {} ->
    // {areas:[{area,name,total,used,free,percent}], allocations:[...], overflow}
    GetMemory   = 0x0071,

    // ---- 诊断缓冲区（IEC 61131-5 的 diagnostic / acknowledge）----
    // GetLog 给的是纯文本日志（人读一行话）；诊断服务给的是**结构化条目**，
    // 上位机据此按码分类、按级别过滤、确认与清除。
    // GetDiag  请求 {max:N, unackedOnly:bool, severityMask?:N, category?:N} ->
    //   {count, unackedErrors, entries:[{seq,uptimeMs,wallClock,code,severity,
    //    category,text,source,line,col,count,acknowledged}]}
    //   severityMask 与 GetLog 的 levelMask 同一套位掩码（bit i = DiagSeverity i）；
    //   过滤在引擎里做，筛完再取最近 maxN 条（被筛掉的不占名额）。
    //   unackedErrors 是**全缓冲区**的未确认错误数，不随过滤变 —— 它是"该不该停机"
    //   的运维判据，跟着筛选条件漂就没意义了。
    // AckDiag  请求 {} -> {acked:N}（只做标记，不删除：历史要能追溯）
    // ClearDiag 请求 {} -> {cleared:N}
    // ResetWarn 请求 {} -> {ok:true}（清解释器侧 WarnOnce 去重表，
    //   之后同类故障会重新告警 —— 那条表以前是永久去重的，跑久了会漏报）
    GetDiag     = 0x0080,
    AckDiag     = 0x0081,
    ClearDiag   = 0x0082,
    ResetWarn   = 0x0083,

    // 删除 PERSISTENT 保持数据（IEC 61131-3 第 3 版的 persistent 变量只认这个
    // 显式入口：冷复位/下载都不清它）。请求 {} ->
    //   {cleared:N}（归声明初值的内存槽个数；落盘文件一并删除）
    ClearPersistent = 0x0084,

    // ---- Alarms ----
    // Definitions live in the project (ProjectDoc::alarms); the state is evaluated by the
    // runtime every cycle. These two services are "the alarm table on the shop floor": who
    // is active now, who has not been acknowledged, when it fired.
    // GetAlarms request {maxEvents?:N, lang?:String} (0/default = 200, max = storage cap) ->
    //   {configured, active, unacked, languages:[...], defaultLanguage,
    //    alarms:[{name,message,var,kind,class,group,enabled,active,acked,readable,
    //             value,activeSinceMs,clearedSinceMs,raises}],
    //    events:[{seq,uptimeMs,wallClock,name,message,messageId,group,class,event,value}]}
    //   acked = that alarm has **no unacknowledged record right now** (still false when it
    //   raised and cleared without an acknowledgement);
    //   readable=false means the watched variable does not exist; value is meaningless then
    //   (it is not reported as 0).
    //   lang selects the group text-list column; empty/absent = the default column, an
    //   unknown language falls back to the default column (never to another language).
    //   messageId is the primary message ID (our alarms use the alarm name) and group is
    //   the owning group; both are omitted on history rows written before text lists.
    //   messages:[...] carries the primary + additional messages (CODESYS stores the 2nd
    //   and later texts under the derived ID ##<alarmID>##_<n>); it is sent only when the
    //   alarm has more than one, so older clients see the same shape as before.
    //   events.event = "raised" / "cleared" / "ack", oldest -> newest.
    // AckAlarms request {names:[...]} or {all:true} -> {acked:N, unknown:[...]}
    //   Re-acknowledging an acknowledged alarm is idempotent (not counted, not unknown).
    GetAlarms       = 0x00A0,
    AckAlarms       = 0x00A1,
    RaiseAlarmEvent = 0x00A2,

    // 程序下载：把**整包工程文本**（ProjectDoc::SaveToString 的产物，format 3）
    // 下发给 runtime 装载。对应 CODESYS 的 Download / Online Change 两个入口：
    //   full   = 完整下载：先停机再装载，装载失败保持停机并带回逐条诊断。
    //            清强制表（CODESYS 同口径：下载即清强制）。
    //   change = 在线修改：编译与组态校验在**锁外**完成，只在周期边界换入
    //            （换段 + 换调度表 + 删增变量初始化）。扫描线程最多被冻结一个
    //            基周期，程序不重启：同名变量保留现值（计数器/状态机接着跑），
    //            强制表保留，输出/轴状态不中断。组态校验失败或 IO/记忆区/网络/
    //            EtherCAT/任务表与当前装载不一致时**拒绝**（要改这些只能 full：
    //            它们是装载期定容、起驱动、绑通道的，运行中重连与扫描线程竞争）。
    //            full 之外的"停机重装"语义由运行时侧决定，这里只传 mode。
    // 请求 {mode:"full"|"change", text:"<工程文本>"} ->
    //   {ok:true, mode, name(工程名), state(装载/换入后状态),
    //    compileMs, switchMs(仅 change), diags:[...], notes:[...]}
    // 失败 {ok:false, code, message, diags:[...]}：诊断逐条带回（编译错的行列、
    // 组态拒绝的原因），**不换入** —— 旧程序原样继续运行，不会下成半包。
    // text 上限同 kMaxPayload（8MB）：.ldproj 的 JSON 体量远小于此，
    // 不专门做分块传输（要传更大的东西时再加，YAGNI）。
    Download    = 0x0017,

    // 源代码上传/下载的反向通道：把**设备当前装载的工程源码**取回上位机
    // （CODESYS 的 "Load source from device" / 工程归档）。运行时侧只有编译产物
    // 与 ProjectDoc，工程原文按需重序列化（ProjectDoc::SaveToString，format 3），
    // 所以取回的文本与 Download 上发的文本同格式 —— 拿到就能另存 .ldproj、
    // 改完再用 Download 全量或在线发回去。
    // 请求 {} -> {ok:true, name(文件名), path(设备侧路径), format:3,
    //             bytes, pouCount, text:"<工程源码>"}
    GetSrc      = 0x0018,

    // 可运行程序文件的上载（CODESYS 的 "Upload program" / 保存 PLC 程序）：
    // 设备侧只存编译产物（执行段 + 组态 + 变量表），这里合成一份**不带源码**的
    // 工程文本 —— 每个执行段写成 LD PROGRAM + 保存期 ir.ops，装载期 LD 分支直接
    // 吃 ir.ops，一个编译器都不调；原生开关打开时再由 IR 后端编机器码。
    // 与 GetSrc 的分界：GetSrc 给"整个工程的代码"，这个给"能跑的文件"。
    // 下载（PC -> 设备）复用 Download(0x0017)：两边是同一种工程文本，装载路径
    // 完全相同，只是文件里没有源码、编译阶段空转，起得更快。
    // 请求 {} -> {ok:true, name, path, bytes, text:"<程序文件>"}
    GetProg     = 0x0019,

    // ---- 在线调试：断点 / 单步（CODESYS 的 Debug 菜单）----
    // 断点位置用 (seg, pc) —— 段下标 + 段内 Op 下标（均 0 基）。**不传源码行号**：
    // 运行期的 IrOp 没有行字段（见 IrModel.hpp），"行号 ↔ Op"的映射只存在于上位机
    // 的编译期产物里（editor 的 opDocLines），设备侧无处可查。设备执行的就是上位机
    // 下发的这份 IR，段划分天然一致，所以由上位机把编辑器里选中的行换算成
    // (seg,pc) 后下发 —— 这也顺带避开了"两端编译产物必须逐字节一致"的脆弱前提。
    // 请求 {bps:[{seg:N,pc:M},...]}（空数组 = 清断点）-> {ok:true, count}
    SetBreakpoints = 0x0090,
    // 调试控制：
    //   continue = 继续跑到下一个断点（断点保留；解释器的 resumeSkip 会豁免上次
    //              命中的那一条，不会原地立刻再停一次）
    //   step     = 从当前执行位置再跑到下一个断点或本周期末（单步）
    //   cycle    = 跑完一整个扫描周期（与 SetState 的 "single" 同义，区别是允许
    //              在调试暂停态调用，且会推进调试位置）
    // 请求 {cmd:"continue"|"step"|"cycle"} ->
    //   {ok:true, state, paused, seg, pc, breakCount}
    // 原生代码后端（nativeReady_）不经过解释器，断点无处可挂：前两个服务返回
    // kUnsupported，GetDebugStatus 仍可答但带 native:true，上位机据此禁用调试 UI。
    DebugControl = 0x0091,
    // 调试状态查询（上位机轮询用：协议的主动推送通道尚未启用，见 seq 预留说明）
    // 请求 {} -> {state, paused, seg, pc, breakCount, native}
    GetDebugStatus = 0x0092,
};

// 服务码 <-> 名称（日志与测试用；未知码返回 "Unknown"）
const char* ServiceName(Service s);
std::string ServiceName(std::uint16_t code);

// ---- 应答错误码（response.code，0 = 成功） ----
enum Err : int {
    kOk = 0,
    kBadRequest = 1,    // 请求 JSON 缺字段/类型错误
    kUnsupported = 2,   // 该 runtime 未提供此服务（能力协商失败）
    kNotLoaded = 3,     // 工程未装载（LoadAndCompile 未成功）
    kPermission = 4,    // 操作系统权限不足（改系统时间/网络需管理员）
    kBusy = 5,          // 资源忙（连接数/执行态冲突）
    kInternal = 6,      // 服务端内部错误
    kTimeout = 7,       // 客户端等待超时（本地生成，不经网络）
    kProtocol = 8,      // 帧格式错误（魔数/长度/版本）
    kTransport = 9,     // 传输层失败：连不上/中途断开（本地生成）
    // 身份/权限不足（**不是** kPermission —— 那个是"操作系统不让你改系统时间"）。
    // 两者混用会让上位机把"请先登录"显示成"请以管理员身份运行本程序"。
    kForbidden = 10,
};
const char* ErrName(int code);

// ---- 单帧 ----
struct Frame {
    std::uint16_t service = 0;
    std::uint32_t seq = 0;
    std::string payload;  // UTF-8 JSON

    // 编码为完整字节流（帧头 + 负载）
    std::string Encode() const;
    static Frame Make(Service svc, std::uint32_t seq, const json& body);
};

// 流式解码器：字节可能分片到达/多帧粘连，喂字节后循环取帧。
// 协议错误（魔数不符、版本不符、超长）置 Error 状态并清空缓冲，
// 调用方应关闭连接 —— 帧已错位，继续解析没有意义。
class FrameReader {
public:
    enum class Result { Frame, NeedMore, Error };

    void Feed(const char* data, std::size_t n);
    void Feed(const std::string& bytes) { Feed(bytes.data(), bytes.size()); }
    // 取下一完整帧；未凑够返回 NeedMore；协议错误返回 Error（Error() 给原因）
    Result Next(Frame& out);
    void Reset() { buf_.clear(); error_.clear(); }
    const std::string& Error() const { return error_; }
    std::size_t Buffered() const { return buf_.size(); }

private:
    std::string buf_;
    std::string error_;
};

// ---- 应答构造 / 解析 ----
json MakeOk();                       // {"ok":true}
json MakeOk(json body);              // {"ok":true, ...body}
json MakeErr(int code, const std::string& msg);

inline bool IsOk(const json& r) {
    return r.is_object() && r.value("ok", false);
}
// 失败时返回错误码（成功返回 kOk；非对象/缺字段视为 kProtocol）
int ReplyCode(const json& r);
// 失败时的人类可读消息（成功返回空串）
std::string ReplyMessage(const json& r);

}  // namespace proto
}  // namespace ladderapp
