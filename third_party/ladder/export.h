#ifndef EXPORT_H
#define EXPORT_H
#include <QtCore/qglobal.h>
#if defined(LD_LIBRARY)
#  define LD_EXPORT Q_DECL_EXPORT
#else
#  define LD_EXPORT Q_DECL_IMPORT
#endif
using LD_HANDLE = void*;
typedef int (*ShowCallback)(void* ptr,void* menu);
typedef void (*SaveCallback)(const char* json);
typedef void (*MenuBackgroudCallback)(void* menu);
typedef int (*MessageBoxCallback)(char* message, char* title, unsigned int mFlags, unsigned int iFlags);
// 对话框外观钩子：参数为 QDialog*。编辑器注册后，库内所有经 Dialogs::Exec 弹出
// 的模态对话框在 exec 前统一装上与主窗口一致的自绘标题栏（MDialog 同款外观）。
typedef void (*DialogChromeCallback)(void* dlg);
// 操作数符号校验钩子（编辑器侧注册）。跨 DLL 形态照 SetMessageboxCallback /
// SetDialogChromeCallback：库侧只认 char* 加一个宿主指针，不去 include 编辑器头。
// 用途：属性对话框（触点/线圈/定时器/计数器/数学框…）在"确定"落库**之前**，把
// 即将写回元件的操作数名交回编辑器查符号表。判据必须与编译期同一张表
// （POU 变量 + VisibleVarDecls + 全局），否则又会造出"编辑器能过、装载期报错"。
//   LD_NAME_ASK ：name=待校验名、typeHint=槽的类型提示（见 LD_OPER_HINT_*）。
//                 返回 0=拦住（对话框保持打开，让用户改名），
//                 1=放行（已声明 / 按 §27.9 口径放过 / 就地补了声明 / 用户坚持照用）。
//   LD_NAME_DONE：对话框已收工、值已写回（name 传空串）。宿主据此**同步**重算一次
//                 该 POU 的未声明红线，不再等 IR 防抖。返回值忽略。
typedef int (*OperandCheckCallback)(int stage, const char* name, int typeHint, void* ctx);
enum { LD_NAME_ASK = 0, LD_NAME_DONE = 1 };
// 操作数槽的类型提示（B-2）：宿主"自动声明未声明变量"时用它决定声明类型，
// 是 CODESYS TypeAnalyzer 的廉价近似 —— 布尔元件槽给 BOOL，数值/时间等字槽给
// NUM（声明成 INT），给不出时 ANY（按 CODESYS 的兜底声明成 BOOL）。
// 槽语义只有对话框自己知道（触点/线圈=位；运算/比较/定时值/查表=字），所以由
// 调用点的包装函数点名，不靠猜。
enum { LD_OPER_HINT_ANY = 0, LD_OPER_HINT_BOOL = 1, LD_OPER_HINT_NUM = 2 };
// 操作数候选词（自动补全用）：对话框构造时同步问一次编辑器拿到了哪些变量名。
// 返回 new[] 分配的 UTF-8 文本、'\n' 分隔，空串 = 无候选；库用 FreeString 释放。
// 为什么走钩子而不是让库自己算：候选词的权威来源是工程的声明表 + 类型表 +
// 符号表，全在编辑器侧（ST 的补全用的就是同一份词表，见 refreshStSupport）。
typedef char* (*OperandWordsCallback)(void* ctx);
// 结构化操作数候选表（输入助手的"地址列/局部全局分离"用）：OperandWordsCallback
// 只给名字，助手要画类型/地址、按作用域分组就得要字段。形状与 C ABI 入口
// 照 LdVarTypeTable 的先例：{数组指针, 长度}，entry 的 const char* 指向宿主
// 容器里的字符串，生命期由调用方保证（同步调用，栈上局部 vector 即可）。
// local：1 = 当前 POU 局部、0 = 全局、2 = 关键字/非变量候选（CODESYS
// InputAssistantUseKeywordsInVariables 的对应物，由宿主按开关决定是否并入）。
// 没注册本钩子时助手退回 OperandWords 的纯名形态（地址列空、不分组）——
// 老宿主（独立跑 ldmicro）行为逐字节不变。
struct LdOperandEntry {
    const char* name;
    const char* type;   // IEC 类型名（"INT"/"BOOL"…），空 = 未知
    const char* addr;   // 直接地址（"%MW100"），空 = 无
    int local;
};
struct LdOperandTable {
    const LdOperandEntry* entries;  // nullptr 或 count<=0 = 空表
    int count;
};
typedef const LdOperandTable* (*OperandTableCallback)(void* ctx);
// 编译期可选的"变量声明类型表"：LD 元件只把操作数文本存进 ElemLeaf（char
// MAX_NAME_LEN），编译链里没有任何类型信息，所以纯名字（speed）看不出是 INT 还是
// REAL。宿主（编辑器）把工程的声明表传进来，编译器才敢发浮点变体 Op；表里查不到
// 的名字一律按整数路径处理（判定规则与"为什么不敢猜"见 intcode.cpp 的
// IntCodeBuilder::ClassifyOperand）。
// 形状用 {数组指针, 长度} 而不是容器：这是 C ABI 导出的入口，宿主侧的
// std::vector<std::pair<std::string,std::string>> 要在这里摊平；entry 的两个
// const char* 指向宿主容器里的字符串，生命期由调用方保证（同步调用，栈上局部
// vector 即可，别在调用期间改动它）。
struct LdVarTypeEntry {
    const char* name;
    const char* type;   // IEC 声明文本原样（"REAL"/"LREAL"/"INT"/"BOOL"…），大小写不敏感
    // 声明位宽（1/2/4/8/16/32/64），0 = 不参与（实型/字符串/时间族/查不到）。
    // 为什么由宿主算而不是本库解析 type：位宽的唯一事实源是 stengine 的基本类型表
    // （StClassifyBasic + StFindBasic），而 ladder.dll 不链 stengine；在库里再写一份
    // 名字→位宽就是一张会漂移的第二表。产码期把它填进移位/旋转/按位 NOT 的 literal，
    // 于是编辑器仿真与运行期读到的回绕宽度是同一个值（IEC：结果类型 = 操作数类型）。
    int bits;
};
struct LdVarTypeTable {
    const LdVarTypeEntry* entries;  // nullptr 或 count<=0 = 空表（老行为）
    int count;
};
extern "C"{
    LD_EXPORT LD_HANDLE InitRunLadder(const char* ladder);
    LD_EXPORT void ExitRunLadder(LD_HANDLE handle);
    LD_EXPORT void RunLadder(LD_HANDLE handle);
    LD_EXPORT void DetachShow(LD_HANDLE handle);
    LD_EXPORT void AttachShow(LD_HANDLE handle,ShowCallback callback);
    LD_EXPORT char* ShowEditor(const char* ladder,int& size,ShowCallback callback);
    LD_EXPORT char* SaveToBuffer(LD_HANDLE handle,int& size);
    LD_EXPORT long long GetVariable(LD_HANDLE handle,const char* name);
    LD_EXPORT bool GetBit(LD_HANDLE handle,const char* name);
    LD_EXPORT void SetVariable(LD_HANDLE handle,const char* name,long long v);
    LD_EXPORT void SetBit(LD_HANDLE handle,const char* name,bool v);
    LD_EXPORT void SetDisplay(LD_HANDLE handle,const char* name,const char* display);
    LD_EXPORT void SetMessageboxCallback(MessageBoxCallback mb);
    LD_EXPORT void SetDialogChromeCallback(DialogChromeCallback cb);
    // 注册操作数符号校验钩子（见上面 OperandCheckCallback 的说明）。
    // 实现体在 simpledialog.cpp —— 与同批钩子不同处是 export.cpp 正被并行会话改
    // （REAL 操作数打通），而这条钩子的调用点全在属性对话框那一侧，就近放在一起
    // 反而更好读；导出符号定义在哪个 TU 不影响链接。
    LD_EXPORT void SetOperandCheckCallback(OperandCheckCallback cb, void* ctx);
    LD_EXPORT void SetMenuBackgroundCallback(MenuBackgroudCallback callback);
    LD_EXPORT void SetSaveCallback(SaveCallback saveCallback);
    // 把在线快照灌进仿真存储（喂 PushMonitorValues 那条链的对外入口）。
    // numeric/text 分别是"名字 -> 数值"与"名字 -> 显示文本"，同 Simulate 的同名参数。
    // 首次调用会顺带补出中间码并收齐位名清单（只为显示服务的页面从没跑过本地仿真）。
    // 返回 false = handle 无效或 simulate 未初始化。
    LD_EXPORT bool PushMonitorSnapshot(LD_HANDLE handle,
                                       const char* const* names,const long long* values,
                                       const char* const* texts,int count);
    // 查某个元件在画布上的**得电外观**（leaf->poweredAfter，即触点/线圈涂蓝的那份）。
    // rung 为 0 基梯级号，leafIndex 为该梯级 contents[] 里的 0 基序号（与
    // SelectElementByPath 的"x.y"路径同源）。找不到返回 -1；子电路（串联/并联
    // 节点）本身不着色，也返回 -1。
    // 注意 leafIndex 是**contents[] 序号**，不是"第几个元件"：并联节点也占一个
    // 序号，按元件数去数会数错（真实工程常是并联起步）。画布行为对不上时先用
    // DumpLeafKinds 看结构，别按图猜下标。
    // 单独导出这一条是因为它是"声明表/调试面板显示的值"与"画布涂蓝"之间唯一的
    // 一致性判据：同一条梯级上串联的元件，涂色必须一致（前面通电、后面就该通电）。
    // 位值取自现场快照，得电外观是编辑器按真实输入重放出的能量线通断 —— 两者
    // 在组合逻辑上必须同相，不一致即说明重放没跑或跑在了悬空的中间码上
    //（见 Simulate::PushMonitorValues 里的 IsCodeStale 分支）。
    LD_EXPORT int GetLeafPoweredAfter(LD_HANDLE handle,int rung,int leafIndex);
    // 诊断用：转储某梯级 contents[] 的结构（序号/类型码/叶子或子电路/操作数名），
    // 形如 "[0:0x10:leaf:X1][1:0x03:parallel:-][2:0x11:leaf:Y1]"。
    // 画布行为对不上时先看这份结构，省得按图猜元件下标。返回的字符串在下次调用
    // 时被复用，不要长期持有。
    LD_EXPORT const char* DumpLeafKinds(LD_HANDLE handle,int rung);
    // 批BO（设备侧断点闭环）：断点身份不另建一套 id，复用梯形图既有的"元件地址"
    // 约定（容器下标链，读侧 = Circuit::SelectElementByPath，交叉引用跳转与编译
    // 诊断共用）。拼法的唯一来源是 circuit.cpp 的 LdCollectBreakpointKeys，产码侧
    // 用它给每条 Op 标归属（CompileLadderToIR 多返回一个与 ops 同下标的
    // ir["opOwners"]），画布侧用它列已启用断点清单（MainControl::BreakpointKeys，
    // 宿主直接调方法，不走这条 C ABI）。
    // 把梯形图源程序 JSON 编译为 IR JSON（ops + 符号表），供 Runtime（无 Qt）解释执行。
    // cycleUs 为扫描周期（微秒），<=0 时使用 JSON 内的 Cycle 值，仍无效则取 1000。
    // varTypes：见文件头的 LdVarTypeTable（REAL 操作数的类型来源），nullptr = 老行为。
    // 返回 new[] 分配的 UTF-8 JSON 文本，用 FreeString 释放；失败返回 nullptr。
    LD_EXPORT char* CompileLadderToIR(const char* ladderJson,int cycleUs,
                                      const char* symPrefix=nullptr,
                                      const LdVarTypeTable* varTypes=nullptr);
    // 取上一次 CompileLadderToIR 采集到的诊断文本（每项一行，致命行带"致命: "前缀；
    // 无诊断返回空串而不是 nullptr）。new[] 分配，用 FreeString 释放。
    // 判据：编译失败当且仅当有致命诊断；空梯级/注释梯级只是提示。
    LD_EXPORT char* TakeLadderDiagnostics();
    // 带坐标的诊断（每行 "rung\t致命\t文本"，rung 1 基、0 = 与该级无关）。
    // 上位机据此把诊断跳到具体某一级；老接口保持原样。
    LD_EXPORT char* TakeLadderDiagnosticsEx();
    LD_EXPORT void FreeString(char* p);
    // 操作数候选词提供者：属性对话框给操作数输入框挂自动补全时来问它一次
    // （对话框构造期，同步）。返回 new[] 分配的 UTF-8 文本，'\n' 分隔多个候选，
    // 空串 = 没有候选；库用完即调 FreeString 释放。实现体在 simpledialog.cpp，
    // 与同批"属性框那一侧"的钩子放在一起。
    LD_EXPORT void SetOperandWordsCallback(OperandWordsCallback cb, void* ctx);
    // 结构化操作数候选表提供者（见文件头 LdOperandTable）：输入助手据此画
    // 类型/地址列、按作用域分组。实现体在 simpledialog.cpp（与
    // SetOperandWordsCallback 同址）。同步调用，宿主栈上现算即可。
    LD_EXPORT void SetOperandTableCallback(OperandTableCallback cb, void* ctx);
    // ---- LdMetrics（P1 度量集中）----
    // 把画布当前生效的度量摊平拷进 out[0..cap-1]，字段序：
    //   [fontWidth, fontHeight, posWidth, posHeight, xPadding, yPadding,
    //    insnPinPitch, feedLegCol]；返回写入个数（恒 8），cap < 8 或 out 为空返回 -1。
    // --shot 探针 metrics_match_consts 用它核对"默认态（无 ld/operandWidth、
    // ld/operandHeight 键）下库内生效值 == 编辑器编译期常量"，
    // 度量族从此只有一个出处（见 third_party/ladder/ldmetrics.h）。
    LD_EXPORT int LdMetricsGetActive(int* out, int cap);
    // 操作数格尺寸（CODESYS Options.Singleton.OperandWidth/OperandHeight 的
    // 对等物）：宿主"工具→选项→编辑器→操作数尺寸…"确定时调用。内存态与
    // QSettings（组 ld）在本函数内一并落，宿主不要另写盘；取值范围在库内
    // 钳位（posWidth 8..40 字符、posHeight 2..8 行）。调用后宿主必须让各
    // LD 画布 MarkContentDirty（布局缓存与显示矩阵不含度量值，只作废指纹
    // 不够——要整幅重算）。
    LD_EXPORT void LdSetOperandSizes(int w, int h);
    // 回读当前生效的操作数格尺寸（对话框打开时回显；w/h 可为空）。
    LD_EXPORT void LdGetOperandSizes(int* w, int* h);
    // ---- LdLayout（P2/P3 布局/落笔分离，见 third_party/ladder/ldcell.h）----
    // 布局引擎诊断快照，字段序：[LD_LAYOUT 档位, 布局重建次数, cell 产出数,
    // 推进对拍失配次数, 能量对拍失配次数, 包围盒双算失配次数,
    // F1 EN=FALSE 灰显引脚文本行数]；返回写入个数（恒 7），cap<7 或 out 为空
    // 返回 -1。--shot 探针 ld_layout_active 用它核对"新路径确实在跑、且推进/
    // 能量/包围盒对拍零失配"（失配 > 0 = 布局半程与绘制函数漂移，必须查）。
    LD_EXPORT int LdLayoutGetStats(int* out, int cap);
}
#endif // EXPORT_H
