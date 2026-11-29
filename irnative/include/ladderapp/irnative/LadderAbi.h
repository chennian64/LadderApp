/* LadderAbi.h —— 生成代码（机器码）与宿主之间的唯一契约。
 *
 * 本文件必须是**纯 C99**：它会被 IR→C 生成器产出的 .c 文件 include，那份源码
 * 由本机 C 编译器（MSVC/GCC/Clang）独立编译，看不到任何 C++ 类型。因此这里
 * 只允许出现 POD 与 C 函数指针 —— 不得引入 std::string / std::vector / class。
 *
 * 变量访问分两条路，分界线是"编译期能不能确定这块存储的地址"：
 *
 *   快路径（slotBase）：普通变量。宿主把全部变量存成一个连续数组，编译期
 *     就把"变量名 -> 数组下标"解好了，生成代码直接按 `基址 + 槽号 × 步长`
 *     读写数值 —— 没有函数调用、没有哈希查找。这是本后端性能的全部来源。
 *
 *   慢路径（get_i/set_i 等回调）：直接地址（%MW0）、AT 定位变量名、
 *     VAR_ACCESS 访问名。它们的存储不在槽数组里（在 %I/%Q/%M 字节映像上，
 *     或本来就是另一个槽的别名），地址只有宿主知道。这类名字在装载期被
 *     枚举出来，编译期就把它们的访问钉成回调。
 *
 * 为什么不是"全部走数组"：%，AT 与 VAR_ACCESS 的共同点是"同一个存储单元有
 * 多个句柄"（%MW0 与 %MB0 与 %MX0.3；x 与它 AT 的目标；访问名与目标变量）。
 * 数组下标是一对一的，表达不了这种别名关系 —— 硬塞进去就会分裂成两块内存。
 */
#ifndef LADDER_ABI_H
#define LADDER_ABI_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ABI 版本：生成代码与宿主各自携带一份，装载时必须相等，否则拒绝执行。
 * 任何结构体字段增删/顺序调整都要 +1 —— 版本相等是"两边对同一份契约的
 * 理解一致"的唯一凭据，缺了它，错配的字段顺序会变成难以定位的静默错值。
 * v2：变量访问从"全回调"改为"槽数组直连 + 间接变量回调"。
 * v3：新增 assign_var（变量赋值 Op 的整条路径），见其注释。
 * v4：新增 fault（运行期故障回调，确保清空 enoStack_）。 */
#define LADDER_ABI_VERSION 4U

/* 段执行结果（段函数返回值）。 */
enum LadderSegStatus {
    /* 本段正常执行到段尾（END_OF_PROGRAM / 数组末尾 / 裸结构边界）。 */
    LADDER_SEG_OK = 0,
    /* 本段被终止：运行期故障（未知 Op / 空指针 / 子界越界 / 陷阱 Op）。
     * 与解释器同口径 —— 只停本段，调用方继续下一段。 */
    LADDER_SEG_FAULT = 1,
    /* 命中断点。宿主在启用原生执行前会拒绝带断点的会话，所以正常路径不该
     * 出现它；留着是为了让"编译产物被用在调试会话里"这件事可控地停下，
     * 而不是静默跳过断点。 */
    LADDER_SEG_PAUSED = 2
};

/* 关于"要不要把这些访问函数强制内联"——**试过了，不要**。
 *
 * 动机是对的：gcc/clang 在 -O0 下不内联 static inline，而本后端默认档位正是
 * -O0，于是每次变量访问都退化成三跳真实调用（GET → SLOT_AT → 读内存）。
 * 但加上 always_inline 之后实测（全指令集样例，-O0）：
 *     编译   4.4s → 14.2~16.7s（3~4 倍）    装载 0.29s → 0.7~1.0s
 *     执行   58~65ms → 62~63ms（**没有变化**）
 * 两个结论：
 *   1) 访问调用的开销不是原生路径的瓶颈 —— 展开它买不到时间；
 *   2) 展开之所以让编译变慢，是因为这些函数**自带分支**（kind 判定、被强制
 *      位判定），内联等于把分支复制到每个调用点。这与"编译耗时由条件分支
 *      条数主导"完全一致（见 assign_var 处的实测）。
 * 所以保持 static inline，让编译器自己决定。 */
/* 槽标志位。必须与 IrValue::SlotFlags 逐位一致（那边是唯一真相的缓存）。 */
#define LADDER_SLOT_FORCED 0x01u

/* 槽的数值视图。
 *
 * 它刻意只覆盖宿主 IrValue 的**数值前缀**：字符串槽（STRING/WSTRING）的
 * 字符序列是 std::string，C 侧碰不得，也不需要碰 —— 字符串 Op 全部走桥，
 * 由解释器在同一块存储上执行。
 *
 * 字段偏移（i=0、d=8、kind=16、flags=17）是生成代码硬依赖的，由宿主在装载期
 * 用真实对象地址核对一次（IrNativeRuntime 的布局校验），对不上就拒绝启用
 * 原生执行 —— 静默错位会变成"读到的值是另一个变量的"，那比编译失败难查得多。
 * kind：0=Int 1=Real 2=Str，与 IrValue::Kind 同值。 */
typedef struct LadderSlot {
    int64_t i;
    double d;
    uint8_t kind;
    uint8_t flags;
} LadderSlot;

/* 槽形态（与 IrValue::Kind 同值） */
#define LADDER_KIND_INT  0u
#define LADDER_KIND_REAL 1u
#define LADDER_KIND_STR  2u

/* 单段最大向后跳转步数上限（与 IrInterpreter::kMaxSegmentSteps 一致），防止死循环挂死扫描线程。 */
#define LADDER_MAX_STEPS 5000000ULL

/* 槽访问函数（LADDER_GET_I / LADDER_SET_I / ...）定义在 LadderHost 之后 ——
 * 它们要读写 host 的槽数组字段，必须先有 LadderHost 的完整定义。 */

/* 宿主回调表。除槽数组三个字段外，所有函数指针都必须非空 —— 生成代码不做
 * 空指针检查，因为这张表由宿主在调用前填好，缺失即编程错误（装载期校验）。 */
typedef struct LadderHost {
    /* 宿主上下文（桥运行时），原样透传。 */
    void* ctx;

    /* ---- 槽数组（快路径）----
     * 生成代码按 `slotBase + 槽号 × slotStride` 直接寻址 LadderSlot。
     *
     * **基址刷新协议**：槽表在运行期可能扩容（arr[i] 这类元素名要到运行时
     * 才拼出来），而扩容会搬动整个数组。所以宿主必须在**每次回调返回前**
     * 把最新基址写回 slotBase，生成代码每次访问都重新读它、从不缓存到局部
     * 变量。少了这条，一次扩容之后所有原生代码就会继续读写已经释放的内存。
     *
     * 槽号在编译期就已定下（宿主在编译前把变量名逐个交给
     * IrInterpreter::SlotIndexOf 换出编号），所以这里不需要任何映射表。 */
    LadderSlot* slotBase;
    int32_t slotStride; /* 相邻槽的字节距离（= 宿主 sizeof(IrValue)） */
    int32_t slotCount;

    /* ---- 间接变量的访问（慢路径）----
     * 语义与 IrInterpreter 的 GetVar/SetVar/GetReal/SetReal 逐条一致，
     * 包括"读不存在的槽即建 0"、别名跳转、强制表吞写、%I/%Q/%M 映像。 */
    int64_t (*get_i)(void* ctx, int32_t slot);
    void (*set_i)(void* ctx, int32_t slot, int64_t v);
    double (*get_r)(void* ctx, int32_t slot);
    void (*set_r)(void* ctx, int32_t slot, double v);

    /* ---- 变量位访问 ----
     * 对应 IrInterpreter::ReadVarBit/WriteVarBit：直接寻址单元的位落在字节
     * 映像里（%QX0.3），普通变量的位落在槽里。这条区别只有宿主知道。 */
    int32_t (*get_bit)(void* ctx, int32_t slot, int64_t bit);
    void (*set_bit)(void* ctx, int32_t slot, int64_t bit, int32_t on);

    /* ---- 写入被强制：通知宿主一次 ----
     * 生成代码在写槽前会测 LADDER_SLOT_FORCED 位；命中就不写值，改为调这里。
     * 宿主按名字去重后告警一次 —— 与解释器 ForcedBlocks 的行为逐条一致
     *（它做的是同一件事：吞掉写入 + 按名限频告警）。 */
    void (*note_forced)(void* ctx, int32_t slot);

    /* ---- 慢路径桥 ----
     * 执行段 seg 的 Op 区间 [from, to)，返回停止位置的 pc：
     *   == to   区间被完整执行（正常）
     *   <  0    段号非法
     *   其它    本段提前终止（故障 / END_OF_PROGRAM / 裸 ELSE·END_IF /
     *           控制流跳出区间 / 命中断点），调用方应停止本段原生执行
     *           并把控制权交回宿主。
     * 桥内部复用 IrInterpreter::RunOpRange —— 与解释器是同一份语义实现，
     * 不存在"第二份字符串/数组/文件语义"要同步维护。 */
    int32_t (*bridge)(void* ctx, int32_t seg, int32_t from, int32_t to);

    /* ---- 诊断 ----
     * 与 IrInterpreter::WarnOnce 同口径（按 opcode 去重）。
     * msg 的生存期仅限本次调用，宿主需要留存时必须自己拷贝。 */
    void (*warn)(void* ctx, int32_t opcode, const char* msg);

    /* ---- 运行期故障 ----
     * 与 IrInterpreter::Fault 同口径（告警一次并把调用链上的 ENO 全部置 0、清空 enoStack_）。
     * msg 的生存期仅限本次调用，宿主需要留存时必须自己拷贝。 */
    void (*fault)(void* ctx, int32_t opcode, const char* msg);

    /* ---- 条件求值（无法内联表达的条件 Op）----
     * 服务 OP_IF_STR_EQUALS(172) / OP_IF_STR_LESS(173)：它们属于 IF 组，
     * 参与 ifDepth_ 计数与 ELSE/END_IF 配对，因此**必须**留在原生控制流里
     * 而不能并进桥区间 —— 但条件是字符串比较，没法用数值回调表达。
     * 返回非 0 表示条件成立。宿主实现直接读 segments_[seg][pc] 的 name1/name2
     * 交给 IrInterpreter::GetStr 比较，与解释器同一份实现。 */
    int32_t (*eval_if)(void* ctx, int32_t seg, int32_t pc);

    /* ---- 变量赋值 Op（OP_SET_VAR_TO_VARIABLE）----
     * 语义 = 解释器里那个 case：按**源槽形态**分三条路（字符串整串拷且按容量
     * 截断 / 浮点整槽拷 / 整数读+整数写）。宿主实现转调解释器的同一份实现，
     * 生成侧不做任何复制。
     *
     * 为什么整条 Op 都走回调，而不是"内联整数快路径 + 分支回落"：
     * 那样每个赋值都要带一个 if/else，而**条件分支的条数**正是生成代码编译
     * 耗时的主导项 —— 实测（gcc -O0，同一份 C）16000 条普通语句 0.59s，
     * 16000 个 if/else 6.29s，差 10.6 倍；标签几乎免费（16000 个标签 0.54s）。
     * 全指令集样例里有近 7000 条赋值，内联版把装载期编译从 2.3s 推到 9.8s，
     * 而执行只从 33ms 降到 22ms。走回调则是"一次调用"换"一个分支"：编译
     * 回到秒级以下，执行只多付一次直接调用。 */
    void (*assign_var)(void* ctx, int32_t seg, int32_t pc);

    /* ---- IF 嵌套深度（对应 IrInterpreter::ifDepth_）----
     * 解释器的这个计数器是**跨段、跨周期保持**的成员状态，而不是每段局部
     * 变量：段因故障提前返回时它可能停在非零值，并影响后续段里 ELSE/END_IF
     * 的"裸边界"判定（ifDepth_ <= 0 即停段）。要生成等价的机器码，这个状态
     * 必须同样跨段存活，所以放进宿主表：调用前由宿主填入，调用后读回。
     * 让 ifDepth_ 跨段存活不是"设计"而是"忠实" —— 它是既有语义的一部分。 */
    int32_t ifDepth;
} LadderHost;

/* ---- 生成代码用的槽访问 ----
 * 写成函数而不是宏，是为了让"算槽地址"只发生一次：宏版本里 `LADDER_GET_I`
 * 会在三个分支各展开一次 `slotBase + k*stride`，而本后端的默认编译档位偏低
 *（为了让装载期的编译耗时可控），那一档下这三次地址计算不会被合并 ——
 * 每次变量读取平白多出两遍乘加与两遍内存读。函数版本地址只算一遍。
 *
 * 每次访问都重新读 h->slotBase 是**协议**而非疏忽：槽表在运行期会扩容，
 * 宿主在每次回调返回前刷新基址（见上面 slotBase 的说明）。
 * 四个函数的语义分别对齐 IrValue 的同名视图，逐条照抄不做简化：
 *   AsInt():  Int 取 i；Real 向零取整；Str 给 0（字符串没有数值语义）
 *   AsReal(): Real 取 d；Int/Str 按 i 折算成 double
 *   SetVar(): 值进 i、形态置 Int（d 不动 —— 没有路径会按 d 读 Int 槽）
 *   SetReal(): 值进 d、i 归零、形态置 Real（与 IrValue::FromReal 一致）
 * 写入一律先测被强制位：命中就**不写值**，改为通知宿主（由它按名字去重告警），
 * 与解释器 ForcedBlocks 的动作完全相同。 */
static const LadderSlot* LADDER_SLOT_AT_C(const LadderHost* h, int32_t k) {
    return (const LadderSlot*)((const char*)h->slotBase + (size_t)k * (size_t)h->slotStride);
}
static LadderSlot* LADDER_SLOT_AT(LadderHost* h, int32_t k) {
    return (LadderSlot*)((char*)h->slotBase + (size_t)k * (size_t)h->slotStride);
}

/* 安全的 double -> int64 转换：NaN 归 0，Inf 或超 int64 范围钳位，消除未定义行为。 */
static int64_t LADDER_SAFE_D2I64(double v) {
    if (v != v) return 0;
    if (v >= 9223372036854775808.0) return INT64_MAX;
    if (v <= -9223372036854775808.0) return INT64_MIN;
    return (int64_t)v;
}

static int64_t LADDER_GET_I(const LadderHost* h, int32_t k) {
    const LadderSlot* s = LADDER_SLOT_AT_C(h, k);
    if (s->kind == LADDER_KIND_REAL) return LADDER_SAFE_D2I64(s->d);
    if (s->kind == LADDER_KIND_INT) return s->i;
    return 0; /* Str：字符串没有数值语义 */
}

static double LADDER_GET_R(const LadderHost* h, int32_t k) {
    const LadderSlot* s = LADDER_SLOT_AT_C(h, k);
    return s->kind == LADDER_KIND_REAL ? s->d : (double)s->i;
}

static void LADDER_SET_I(LadderHost* h, int32_t k, int64_t v) {
    LadderSlot* s = LADDER_SLOT_AT(h, k);
    if (s->flags & LADDER_SLOT_FORCED) {
        h->note_forced(h->ctx, k);
        return;
    }
    s->i = v;
    s->kind = LADDER_KIND_INT;
}

static void LADDER_SET_R(LadderHost* h, int32_t k, double v) {
    LadderSlot* s = LADDER_SLOT_AT(h, k);
    if (s->flags & LADDER_SLOT_FORCED) {
        h->note_forced(h->ctx, k);
        return;
    }
    s->d = v;
    s->i = 0;
    s->kind = LADDER_KIND_REAL;
}

/* 变量赋值 Op。**刻意没有返回值，调用点也不判空**：
 *   · 语义上它不可能终止本段 —— 这个 Op 的三条分支（字符串整串拷、浮点整槽
 *     拷、整数读写）都不产生运行期故障，也不含控制流。把它写成"返回状态 +
 *     调用点判空"会让每个赋值多出一个条件分支，而分支正是编译耗时的主导项
 *     （见 assign_var 字段处的实测）。
 *   · 前提不是"假设"，而是宿主在回调内部核对：对不上就报一次警。检查放在
 *     只编译一次的地方，而不是在每个调用点各带一份。
 * 两侧是间接变量（直接地址 / AT 定位名 / VAR_ACCESS 访问名）时同样走这里 ——
 * 它们的真实形态只有宿主知道，回调内部自然会落到解释器的那三条分支上。 */
#define LADDER_ASSIGN_VAR(h, seg, pc) ((h)->assign_var((h)->ctx, (seg), (pc)))

/* 段函数原型：host 可写（生成代码会更新 host->ifDepth）。 */
typedef int32_t (*LadderSegFn)(LadderHost* host);

/* 生成模块固定导出的符号：
 *   const uint32_t ladder_abi_version(void);
 *   const int32_t  ladder_seg_count(void);
 *   int32_t        ladder_seg_<N>(LadderHost* host);   // 仅可编译的段才有
 *   const char*    ladder_slot_<N>(void);              // 编译期槽号 -> 变量名
 *   const int32_t  ladder_slot_count(void);
 * 槽名表让宿主校验"生成期槽表与装载期的槽表一致"，错配在装载期就报出来。 */
#define LADDER_SYM_ABI_VERSION "ladder_abi_version"
#define LADDER_SYM_SEG_COUNT   "ladder_seg_count"
#define LADDER_SYM_SLOT_COUNT  "ladder_slot_count"
#define LADDER_SYM_SEG_PREFIX  "ladder_seg_"
#define LADDER_SYM_SLOT_PREFIX "ladder_slot_"
#define LADDER_SYM_SLOT_NAME   "ladder_slot_name"

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* LADDER_ABI_H */
