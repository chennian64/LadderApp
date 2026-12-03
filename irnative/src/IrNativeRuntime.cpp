// 原生执行运行期门面的实现。
//
// 这里承担两件容易做错的事：
//   1) 回调层的语义必须**原样穿过**解释器的访问函数（GetVar/SetVar/GetReal/
//      SetReal/ReadVarBit/WriteVarBit），而不能图快直接摸 vars_ —— 强制表、
//      VAR_ACCESS 别名、%I/%Q/%M 映像都挂在这几个入口上。
//   2) 解释执行与原生执行混用时，状态必须无缝：同一次激活里既有原生段又有
//      解释段时，变量表是同一个对象，而 IF 深度要在两套载体之间来回搬。
#include "ladderapp/irnative/IrNativeRuntime.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <system_error>
#include <utility>
#include <vector>

#include "ladderapp/irnative/CToolchain.h"
#include "ladderapp/irnative/DynLib.h"
#include "ladderapp/irnative/LadderAbi.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace ladderapp {
namespace native {

using ladderapp::rt::IrInterpreter;

namespace {

using Clock = std::chrono::steady_clock;
double MsSince(Clock::time_point t0) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
}

// 生成代码回调的上下文。
struct HostState {
    LadderHost host{};
    IrInterpreter* interp = nullptr;
    // 诊断计数。用来回答"时间花在原生段里还是桥回调里"—— 这是两条完全不同
    // 的优化方向，靠猜会走错路。累加本身几条指令，相对回调开销可忽略。
    long long segmentRuns = 0;
    long long bridgeCalls = 0;
    long long bridgeOps = 0;
    double segMs = 0;     // 原生段函数自身的累计耗时
    double bridgeMs = 0;  // 桥回调的累计耗时
    // 桥内各 opcode 的出现次数（下标即 opcode）。
    // 这是"下一个该把哪个 Op 原生化"的唯一可靠依据：桥的总耗时只说明有多少
    // 时间花在进出解释器上，不说明是哪几个 Op 造成的。用定长数组而不是 map
    // —— 每次回调要累加的是区间内的每个 Op，热路径上不能有节点分配。
    long long bridgeHist[256] = {};
    // 诊断计时开关（默认关闭，避免热路径 steady_clock::now() 开销）
    bool profiling = false;
};

inline HostState* St(void* ctx) { return static_cast<HostState*>(ctx); }
// 槽号就是解释器的槽号（编译前由 SlotIndexOf 分配），所以名字直接问它 ——
// 这也是"机器码寻址的数组"与"解释器的变量存储"是同一块内存的原因。
inline const std::string& SlotName(HostState* s, int32_t slot) {
    return s->interp->VarSlotName(static_cast<std::size_t>(slot));
}

// ---- 回调实现 ----
// 每个回调都只做"把槽号还原成变量名，再调解释器的对应入口"，不复制语义。

// 槽数组基址刷新。槽表在运行期**可能扩容**（arr[i] 这类元素名要到运行时才
// 拼得出来），而扩容会搬走整个数组；生成代码按 `基址 + 槽号 × 步长` 直接寻址，
// 不在扩容后刷新基址就会继续访问已经释放的内存。
// 刷新点选在"每一个可能建槽的回调出口"：GetVar/SetVar/GetReal/SetReal/GetStr
// 都会在读到一个没见过的名字时建槽，所以这几个出口一个都不能漏。
// 告警与强制通知不碰变量表，不需要刷新。
inline void RefreshSlots(HostState* s) {
    s->host.slotBase = reinterpret_cast<LadderSlot*>(s->interp->SlotData());
    s->host.slotCount = static_cast<int32_t>(s->interp->VarSlotCount());
}

int64_t CbGetI(void* ctx, int32_t slot) {
    HostState* s = St(ctx);
    const int64_t v = s->interp->GetVar(SlotName(s, slot));
    RefreshSlots(s);
    return v;
}
void CbSetI(void* ctx, int32_t slot, int64_t v) {
    HostState* s = St(ctx);
    s->interp->SetVar(SlotName(s, slot), v);
    RefreshSlots(s);
}
double CbGetR(void* ctx, int32_t slot) {
    HostState* s = St(ctx);
    const double v = s->interp->GetReal(SlotName(s, slot));
    RefreshSlots(s);
    return v;
}
void CbSetR(void* ctx, int32_t slot, double v) {
    HostState* s = St(ctx);
    s->interp->SetReal(SlotName(s, slot), v);
    RefreshSlots(s);
}
int32_t CbGetBit(void* ctx, int32_t slot, int64_t bit) {
    HostState* s = St(ctx);
    const int32_t v = s->interp->GetVarBitValue(SlotName(s, slot), bit) ? 1 : 0;
    RefreshSlots(s);
    return v;
}
void CbSetBit(void* ctx, int32_t slot, int64_t bit, int32_t on) {
    HostState* s = St(ctx);
    s->interp->SetVarBitValue(SlotName(s, slot), bit, on != 0);
    RefreshSlots(s);
}
int32_t CbBridge(void* ctx, int32_t seg, int32_t from, int32_t to) {
    HostState* s = St(ctx);
    // 解释器的 ifDepth_ 是**跨段、跨周期保持**的成员状态；原生代码把同一份
    // 状态放在 host->ifDepth 里自己维护。桥进出解释器语义前后必须双向同步：
    // 少了这一步，"区间里跑过 IF 体"对原生侧的 ELSE/END_IF 裸边界判定不可见，
    // 裸边界会被误判成有配对（反之亦然）。
    // 计数只做加法（几条指令），不在这里取时间戳 —— 桥回调本身是热路径，
    // 每次两次 steady_clock::now() 的代价会实打实地记进被测数字里。
    if (s->profiling) {
        ++s->bridgeCalls;
        s->bridgeOps += (to - from);
        // 按 opcode 分类计数（只读段内 Op 头，不执行）：给出"该原生化谁"的排序依据
        const auto& ops = s->interp->SegmentOps(seg);
        const int n = static_cast<int>(ops.size());
        for (int i = from; i < to && i < n; ++i)
            ++s->bridgeHist[static_cast<unsigned char>(ops[static_cast<std::size_t>(i)].op)];
    }
    s->interp->SetIfDepth(s->host.ifDepth);
    int npc = 0;
    if (s->profiling) {
        const auto tb = std::chrono::steady_clock::now();
        npc = s->interp->RunOpRange(seg, from, to);
        s->bridgeMs += std::chrono::duration<double, std::milli>(
                           std::chrono::steady_clock::now() - tb)
                           .count();
    } else {
        npc = s->interp->RunOpRange(seg, from, to);
    }
    s->host.ifDepth = s->interp->IfDepth();
    RefreshSlots(s);  // 桥里的 OP_ELEM_* / OP_ARY_* 也会建槽
    return npc;
}
void CbAssignVar(void* ctx, int32_t seg, int32_t pc) {
    // OP_SET_VAR_TO_VARIABLE 的整条路径。转调解释器的同一份实现（RunOpRange
    // 只跑这一个 Op），所以"按源槽形态分三条路"的判据只有一处。
    // 生成侧把它写成一次无条件调用，正是为了不让每个赋值都带一个判断分支
    //（分支条数是生成代码编译耗时的主导项，见 LadderAbi.h）。
    HostState* s = St(ctx);
    s->interp->SetIfDepth(s->host.ifDepth);
    const int npc = s->interp->RunOpRange(seg, pc, pc + 1);
    s->host.ifDepth = s->interp->IfDepth();
    RefreshSlots(s);  // 三条分支都可能建槽（读即建 0 / 首次赋值）
    // 核对"这个 Op 不可能终止本段"这条契约（见 LadderAbi.h）。放在这里而不是
    // 调用点：这里只编译一次，调用点带检查就退化成一个条件分支，那正是要避免的。
    // 它是金丝雀而不是控制流 —— 真触发了说明契约被破坏，必须让人看见。
    if (npc != pc + 1)
        s->interp->RaiseWarn(
            5, "内部错误：赋值 Op 的整条路径未停在单 Op 区间末尾（native 生成契约被破坏）");
}
void CbWarn(void* ctx, int32_t opcode, const char* msg) {
    HostState* s = St(ctx);
    s->interp->RaiseWarn(opcode, msg != nullptr ? std::string(msg) : std::string());
    // 告警不碰变量表，无需刷新基址
}
void CbFault(void* ctx, int32_t opcode, const char* msg) {
    HostState* s = St(ctx);
    s->interp->RaiseFault(opcode, msg != nullptr ? std::string(msg) : std::string());
    RefreshSlots(s);  // Fault 会对 enoStack_ 中的槽位写 0，可能建槽
}
int32_t CbEvalIf(void* ctx, int32_t seg, int32_t pc) {
    HostState* s = St(ctx);
    const int32_t v = s->interp->EvalIfCondition(seg, pc) ? 1 : 0;
    RefreshSlots(s);  // 条件求值走 GetStr，首次读到会建槽
    return v;
}
// 写入被强制：生成代码已经**吞掉了这次写**（它测到标志位就没赋值），
// 这里只负责补上"按名字限频告警一次"那一步 —— 与解释器 ForcedBlocks 走的
// 是同一份实现，所以两条路径下的告警文本与频次完全一致。
void CbNoteForced(void* ctx, int32_t slot) {
    HostState* s = St(ctx);
    s->interp->NoteForcedWrite(SlotName(s, slot));
}

std::string UniqueStem() {
    static std::atomic<unsigned long long> counter{0};
    const auto now = static_cast<unsigned long long>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const unsigned long long n = counter.fetch_add(1, std::memory_order_relaxed);
    std::ostringstream os;
    os << "ladderir_" << std::hex << (now & 0xFFFFFFULL) << "_" << n;
    return os.str();
}

// CMake 注入的 irnative/include 目录（生成的 C 要 include LadderAbi.h）。
// 若编译期路径在部署机上不存在，按当前模块/可执行文件相邻的 include 目录回退定位。
std::string DefaultIncludeDir() {
    auto hasHeader = [](const fs::path& dir) {
        std::error_code ec;
        return !dir.empty() && fs::exists(dir / "ladderapp" / "irnative" / "LadderAbi.h", ec);
    };
#ifdef LADDER_IRNATIVE_INCLUDE_DIR
    if (hasHeader(fs::path(LADDER_IRNATIVE_INCLUDE_DIR))) {
        return std::string(LADDER_IRNATIVE_INCLUDE_DIR);
    }
#endif
#ifdef _WIN32
    char modBuf[MAX_PATH] = {};
    HMODULE hm = nullptr;
    if (::GetModuleHandleExA(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCSTR>(&DefaultIncludeDir), &hm)) {
        const DWORD len = ::GetModuleFileNameA(hm, modBuf, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            const fs::path modDir = fs::path(std::string(modBuf, len)).parent_path();
            const fs::path candidates[] = {
                modDir / "include",
                modDir.parent_path() / "include",
                modDir.parent_path() / "sdk" / "include",
            };
            for (const auto& c : candidates) {
                if (hasHeader(c)) return c.string();
            }
        }
    }
#endif
    return std::string();
}

// 生成代码按固定偏移直接读写槽的数值区（i=0、d=8、kind=16、flags=17），
// 所以每次启用原生执行前都要核对一次真实布局。
// 用**对象的地址差**算偏移而不是 offsetof：IrValue 含 std::string 与用户
// 定义的构造函数，不是 standard-layout 类型，对它用 offsetof 属于条件支持/
// 未定义行为（GCC 还会报 -Winvalid-offsetof），地址差没有这个问题。
// 对不上必须拒绝启用 —— 字段错一位，机器码就会把甲的值当成乙的，
// 那种错值没有任何现象能直接指出根因。
bool VerifySlotLayout(std::string& err) {
    const IrValue probe;
    const char* base = reinterpret_cast<const char*>(&probe);
    const std::ptrdiff_t offI = reinterpret_cast<const char*>(&probe.i) - base;
    const std::ptrdiff_t offD = reinterpret_cast<const char*>(&probe.d) - base;
    const std::ptrdiff_t offK = reinterpret_cast<const char*>(&probe.kind) - base;
    const std::ptrdiff_t offF = reinterpret_cast<const char*>(&probe.flags) - base;
    const std::ptrdiff_t wantI = static_cast<std::ptrdiff_t>(offsetof(LadderSlot, i));
    const std::ptrdiff_t wantD = static_cast<std::ptrdiff_t>(offsetof(LadderSlot, d));
    const std::ptrdiff_t wantK = static_cast<std::ptrdiff_t>(offsetof(LadderSlot, kind));
    const std::ptrdiff_t wantF = static_cast<std::ptrdiff_t>(offsetof(LadderSlot, flags));
    if (offI == wantI && offD == wantD && offK == wantK && offF == wantF) return true;
    err = "IrValue 的数值区布局与生成代码依赖的 LadderSlot 不一致：实际偏移 i/d/kind/flags = " +
          std::to_string(offI) + "/" + std::to_string(offD) + "/" + std::to_string(offK) + "/" +
          std::to_string(offF) + "，生成代码期望 " + std::to_string(wantI) + "/" +
          std::to_string(wantD) + "/" + std::to_string(wantK) + "/" + std::to_string(wantF) +
          "。改 IrValue 的字段顺序时必须同步改 LadderSlot，否则拒绝启用原生执行。";
    return false;
}

bool WriteTextFile(const fs::path& p, const std::string& text, std::string& err) {
    std::ofstream f(p, std::ios::binary);
    if (!f) {
        err = "无法写入文件: " + p.string();
        return false;
    }
    f.write(text.data(), static_cast<std::streamsize>(text.size()));
    if (!f) {
        err = "写入文件失败: " + p.string();
        return false;
    }
    return true;
}

} // namespace

// ---- Impl ----
struct IrNativeRuntime::Impl {
    DynLib lib;
    std::vector<LadderSegFn> segFns;   // 下标 = 段号；nullptr = 该段无原生函数
    std::unique_ptr<HostState> host;
    NativePlan plan;
    NativeBuildReport report;
    CToolchain toolchain;              // 探测结果随本对象存活，避免每次 Build 重扫 PATH
    std::vector<fs::path> artifacts;   // 需要在卸载后删除的文件
    bool keepArtifacts = false;
    bool ready = false;

    void DeleteArtifacts() {
        if (keepArtifacts) return;  // 诊断模式：留下 .c 与动态库供人工检查
        for (const fs::path& p : artifacts) {
            std::error_code ec;
            fs::remove(p, ec);  // 删不掉不算错（可能被外部占用），只是留下一个临时文件
        }
        artifacts.clear();
    }

    ~Impl() {
        // 顺序不能反：Windows 上动态库还装载着的时候删不掉文件。
        // 清理必须挂在这里 —— **正常路径是对象析构，不是显式 Unload()**。
        // 漏掉这一步不会报错，只会让每次装载都在临时目录里留下一个 .c 和
        // 一个动态库（实测反复跑一次样例能积上百个文件、近 100MB）。
        lib.Close();
        DeleteArtifacts();
        if (host != nullptr && host->profiling &&
            (host->bridgeCalls > 0 || host->segmentRuns > 0)) {
            std::fprintf(stderr,
                         "[irnative 统计] 段执行 %lld 次（原生代码 %.1f ms）；桥回调 %lld 次、"
                         "桥内 Op %lld 个（%.1f ms）\n",
                         host->segmentRuns, host->segMs, host->bridgeCalls, host->bridgeOps,
                         host->bridgeMs);
            // 桥内 Op 分布（按次数降序，只列非零项）—— 原生化优先级就看这个排序。
            // 注意"次数"不等于"耗时"：次数多但每次都走同一个简单路径的 Op，可能
            // 比次数少却要拼名字/做分配（如 OP_ELEM_*）的 Op 便宜。
            std::vector<std::pair<long long, int>> top;
            for (int op = 0; op < 256; ++op)
                if (host->bridgeHist[op] > 0)
                    top.push_back({host->bridgeHist[op], op});
            std::sort(top.begin(), top.end(), std::greater<std::pair<long long, int>>());
            std::fprintf(stderr, "[irnative 桥内 Op 分布]");
            for (std::size_t i = 0; i < top.size(); ++i)
                std::fprintf(stderr, " %d×%lld", top[i].second, top[i].first);
            std::fprintf(stderr, "\n");
        }
    }
};

IrNativeRuntime::IrNativeRuntime() : impl_(std::make_unique<Impl>()) {}
IrNativeRuntime::~IrNativeRuntime() = default;
IrNativeRuntime::IrNativeRuntime(IrNativeRuntime&&) noexcept = default;
IrNativeRuntime& IrNativeRuntime::operator=(IrNativeRuntime&&) noexcept = default;

std::string NativeBuildReport::Summary() const {
    std::ostringstream os;
    if (ok) {
        os << "原生编译成功：段 " << nativeSegments << "/" << totalSegments
           << " 可原生，原生 Op " << nativeOps << "，桥接 Op " << bridgeOps;
        os << "；编译器 " << toolchainDesc;
    } else {
        os << "原生编译不可用（阶段 " << stage << "）：" << error;
    }
    for (const std::string& n : notes) os << "\n  · " << n;
    return os.str();
}

void IrNativeRuntime::Unload() {
    if (!impl_) return;
    impl_->lib.Close();  // Windows 上必须先卸载才能删文件
    impl_->segFns.clear();
    impl_->host.reset();
    impl_->DeleteArtifacts();
    impl_->ready = false;
    impl_->plan = NativePlan();
}

bool IrNativeRuntime::Ready() const { return impl_ && impl_->ready; }
int IrNativeRuntime::SegmentCount() const {
    return impl_ ? static_cast<int>(impl_->segFns.size()) : 0;
}
int IrNativeRuntime::NativeSegmentCount() const {
    if (!impl_) return 0;
    int c = 0;
    for (LadderSegFn f : impl_->segFns)
        if (f != nullptr) ++c;
    return c;
}
bool IrNativeRuntime::IsSegmentNative(int seg) const {
    if (!impl_ || seg < 0 || seg >= static_cast<int>(impl_->segFns.size())) return false;
    return impl_->segFns[static_cast<size_t>(seg)] != nullptr;
}
const NativeBuildReport& IrNativeRuntime::Report() const {
    static const NativeBuildReport kEmpty;
    return impl_ ? impl_->report : kEmpty;
}

void IrNativeRuntime::SetProfiling(bool enable) {
    if (impl_ && impl_->host) impl_->host->profiling = enable;
}

bool IrNativeRuntime::Profiling() const {
    return impl_ && impl_->host && impl_->host->profiling;
}

bool IrNativeRuntime::PrepareInterpreter(IrInterpreter& interp, std::string& err) const {
    if (!impl_ || impl_->plan.slotNames.empty()) return true;
    // 按编译期顺序逐个注册。名字已经在表里时 SlotIndexOf 直接返回既有编号，
    // 所以对"就是 Build 那个实例"调用它是幂等的；对新实例则等于按同样的
    // 顺序把它预热点亮，编号自然一致。
    for (std::size_t i = 0; i < impl_->plan.slotNames.size(); ++i) {
        const int enc = impl_->plan.slotIds[i];
        const int host = enc < 0 ? -enc - 1 : enc;  // 间接变量在生成代码里是负数
        const int got = interp.SlotIndexOf(impl_->plan.slotNames[i]);
        if (got != host) {
            err = "解释器槽表与本模块不一致：变量 '" + impl_->plan.slotNames[i] + "' 在本模块是槽 " +
                  std::to_string(host) + "，在该实例是槽 " + std::to_string(got) +
                  "（该实例已被别的 IR 用过，不能拿它跑本模块的原生代码）";
            return false;
        }
    }
    return true;
}

NativeBuildReport IrNativeRuntime::Build(IrInterpreter& interp,
                                         const std::vector<std::vector<IrOp>>& segments,
                                         const NativeBuildOptions& options) {
    Unload();
    NativeBuildReport rep;
    rep.totalSegments = static_cast<int>(segments.size());

    // ---- 0) 槽布局校验 ----
    // 排在最前面：生成代码的每一次变量访问都按固定偏移寻址，布局对不上时
    // 后面全是白做，而且错的是"读到别的变量的值"这种没有现象可循的错。
    {
        std::string lerr;
        if (!VerifySlotLayout(lerr)) {
            rep.stage = "layout";
            rep.error = lerr;
            impl_->report = rep;
            return rep;
        }
    }

    // ---- 1) 生成 C 源码 ----
    const Clock::time_point tCodegen = Clock::now();
    NativePlan plan;
    std::string err;
    // 槽号交给解释器分配：机器码里写死的槽号必须与运行期存储的下标一致，
    // 否则它寻址的就是另一块内存。不能直连的名字（地址形态/AT 定位名/
    // VAR_ACCESS 访问名）由解释器枚举出来，编译期就钉成回调。
    IrCWriter::Options wopt;
    wopt.indirectVars = interp.IndirectVarNames();
    wopt.slotId = [&interp](const std::string& name) { return interp.SlotIndexOf(name); };
    if (!IrCWriter::Write(segments, wopt, plan, err)) {
        rep.stage = "codegen";
        rep.error = err;
        impl_->report = rep;
        return rep;
    }
    rep.codegenMs = MsSince(tCodegen);
    rep.notes = plan.notes;
    rep.nativeOps = plan.totalNativeOps;
    rep.bridgeOps = plan.totalBridgeOps;
    for (int r : plan.segBridgeRanges) rep.bridgeRanges += r;
    for (bool b : plan.segCompiled)
        if (b) ++rep.nativeSegments;
    if (options.includeSourceInReport) rep.cCode = plan.source;

    // ---- 2) 探测本机 C 编译器 ----
    CToolchain& cc = impl_->toolchain;
    if (!options.compilerOverride.empty()) {
        // 运行期显式指定优先于环境变量/自动探测：部署环境里编译器位置
        // 千奇百怪，给一个不依赖环境变量的入口比让用户去改 PATH 靠谱。
        cc.UseCompiler(options.compilerOverride, CcFamily::GccLike);
    } else if (!cc.Available()) {
        std::string derr;
        if (!cc.Detect(derr)) {
            rep.stage = "toolchain";
            rep.error = derr;
            impl_->report = rep;
            return rep;
        }
    }
    rep.toolchainDesc = cc.Describe();

    // ---- 3) 落盘 .c ----
    fs::path dir = options.workDir.empty() ? fs::temp_directory_path() : fs::path(options.workDir);
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec) {
        rep.stage = "write";
        rep.error = "无法创建生成物目录: " + dir.string() + " —— " + ec.message();
        impl_->report = rep;
        return rep;
    }
    const std::string stem = UniqueStem();
    const fs::path srcPath = dir / (stem + ".c");
    // 后缀按平台给（.dll / .so / .dylib）：Windows 的 LoadLibrary 靠后缀
    // 判断是不是可加载映像，后缀不对会直接失败。
    const fs::path libPath = dir / (stem + CToolchain::SharedLibSuffix());
    if (!WriteTextFile(srcPath, plan.source, err)) {
        rep.stage = "write";
        rep.error = err;
        impl_->report = rep;
        return rep;
    }
    rep.sourcePath = srcPath.string();
    rep.libPath = libPath.string();
    impl_->artifacts.push_back(srcPath);
    impl_->artifacts.push_back(libPath);

    // ---- 4) 编译 ----
    std::vector<std::string> incs = options.includeDirs;
    if (incs.empty()) {
        const std::string d = DefaultIncludeDir();
        if (!d.empty()) incs.push_back(d);
    }
    CcRequest req;
    req.sourcePath = srcPath.string();
    req.outputPath = libPath.string();
    req.optLevel = options.optLevel;
    req.includeDirs = incs;
    const Clock::time_point tCompile = Clock::now();
    const CcResult cr = cc.Compile(req);
    rep.compileMs = MsSince(tCompile);
    if (!cr.ok) {
        rep.stage = "compile";
        // 编译失败时**保留**生成的 .c 并把路径写进错误里：编译器报的是它自己的
        // 行列号，没有源码原文就没法定位到底是哪条 Op 生成的代码有问题。
        // 这是"失败时多留证据"，与成功时的产物清理不冲突。
        impl_->keepArtifacts = true;
        rep.error = "编译失败（退出码 " + std::to_string(cr.exitCode) + "）\n生成的源码: " +
                    srcPath.string() + "\n命令: " + cr.command + "\n" + cr.output;
        impl_->report = rep;
        return rep;
    }

    // ---- 5) 加载 ----
    const Clock::time_point tLoad = Clock::now();
    if (!impl_->lib.Open(libPath.string(), err)) {
        rep.stage = "load";
        rep.error = err;
        impl_->report = rep;
        return rep;
    }
    rep.loadMs = MsSince(tLoad);

    // ---- 6) 校验 ABI 与元数据 ----
    auto versionFn = reinterpret_cast<uint32_t (*)()>(impl_->lib.Symbol(LADDER_SYM_ABI_VERSION));
    auto segCountFn = reinterpret_cast<int32_t (*)()>(impl_->lib.Symbol(LADDER_SYM_SEG_COUNT));
    auto slotCountFn = reinterpret_cast<int32_t (*)()>(impl_->lib.Symbol(LADDER_SYM_SLOT_COUNT));
    if (versionFn == nullptr || segCountFn == nullptr || slotCountFn == nullptr) {
        rep.stage = "verify";
        rep.error = "动态库缺少导出符号（ladder_abi_version / ladder_seg_count / "
                    "ladder_slot_count），产物不完整";
        impl_->lib.Close();
        impl_->report = rep;
        return rep;
    }
    const uint32_t abi = versionFn();
    if (abi != LADDER_ABI_VERSION) {
        rep.stage = "verify";
        rep.error = "ABI 版本不匹配：生成代码为 " + std::to_string(abi) + "，宿主为 " +
                    std::to_string(LADDER_ABI_VERSION) + "（生成物与运行期不是同一次构建的产物）";
        impl_->lib.Close();
        impl_->report = rep;
        return rep;
    }
    if (segCountFn() != static_cast<int32_t>(segments.size())) {
        rep.stage = "verify";
        rep.error = "段数不匹配：生成代码 " + std::to_string(segCountFn()) + "，IR " +
                    std::to_string(segments.size());
        impl_->lib.Close();
        impl_->report = rep;
        return rep;
    }
    if (slotCountFn() != static_cast<int32_t>(plan.slotNames.size())) {
        rep.stage = "verify";
        rep.error = "槽表长度不匹配：生成代码 " + std::to_string(slotCountFn()) + "，生成期 " +
                    std::to_string(plan.slotNames.size());
        impl_->lib.Close();
        impl_->report = rep;
        return rep;
    }
    // 槽名逐个核对：长度一致但内容错位（例如槽表收集顺序变了）也会导致
    // 每个变量都读到别人的值，那种错值从现象上极难定位，必须在装载期拦下。
    auto slotNameFn =
        reinterpret_cast<const char* (*)(int32_t)>(impl_->lib.Symbol(LADDER_SYM_SLOT_NAME));
    if (slotNameFn == nullptr) {
        rep.stage = "verify";
        rep.error = "动态库缺少导出符号 ladder_slot_name，产物不完整";
        impl_->lib.Close();
        impl_->report = rep;
        return rep;
    }
    for (size_t i = 0; i < plan.slotNames.size(); ++i) {
        const char* got = slotNameFn(static_cast<int32_t>(i));
        if (got == nullptr || plan.slotNames[i] != got) {
            rep.stage = "verify";
            rep.error = "槽 " + std::to_string(i) + " 名字不匹配：生成代码 '" +
                        (got != nullptr ? got : "<空>") + "'，生成期 '" + plan.slotNames[i] +
                        "'";
            impl_->lib.Close();
            impl_->report = rep;
            return rep;
        }
    }

    // 段函数表：符号缺失 = 该段没有原生函数（正常，走解释器）
    impl_->segFns.assign(segments.size(), nullptr);
    for (size_t i = 0; i < segments.size(); ++i) {
        const std::string sym = std::string(LADDER_SYM_SEG_PREFIX) + std::to_string(i);
        auto fn = reinterpret_cast<LadderSegFn>(impl_->lib.Symbol(sym));
        impl_->segFns[i] = fn;
    }

    // ---- 7) 回调表 ----
    impl_->host = std::make_unique<HostState>();
    impl_->plan = std::move(plan);
    impl_->host->interp = &interp;
    impl_->host->profiling = options.enableProfiling;
    LadderHost& h = impl_->host->host;
    h.ctx = impl_->host.get();
    h.get_i = &CbGetI;
    h.set_i = &CbSetI;
    h.get_r = &CbGetR;
    h.set_r = &CbSetR;
    h.get_bit = &CbGetBit;
    h.set_bit = &CbSetBit;
    h.note_forced = &CbNoteForced;
    h.bridge = &CbBridge;
    h.assign_var = &CbAssignVar;
    h.warn = &CbWarn;
    h.fault = &CbFault;
    h.eval_if = &CbEvalIf;
    h.ifDepth = 0;  // 真实值在每次段执行前从解释器同步进来
    h.slotStride = static_cast<int32_t>(IrInterpreter::SlotStride());
    RefreshSlots(impl_->host.get());  // 首次访问前基址必须有效

    impl_->keepArtifacts = options.keepArtifacts;
    impl_->ready = true;
    rep.ok = true;
    impl_->report = rep;
    return rep;
}

bool IrNativeRuntime::RunActivation(IrInterpreter& interp, const std::vector<int>& segIds) {
    if (!impl_ || !impl_->ready || impl_->host == nullptr) {
        // 没编译成功：完整回退解释器（而不是什么都不做）
        return interp.RunActivation(segIds);
    }
    HostState& st = *impl_->host;
    st.interp = &interp;
    interp.BeginActivation();
    // 槽表可能自上次执行以来又长了（桥区间里的 arr[i] 元素名要到运行期才拼
    // 得出来），基址必须在段开始前刷新一次 —— 生成代码不缓存它。
    RefreshSlots(&st);

    const int nseg = static_cast<int>(impl_->segFns.size());
    for (int seg : segIds) {
        if (seg < 0 || seg >= nseg) continue;
        LadderSegFn fn = impl_->segFns[static_cast<size_t>(seg)];
        if (fn == nullptr) {
            // 该段没有原生函数：交给解释器。解释段与原生段共用同一个
            // IrInterpreter，所以变量表/强制表/映像天然一致。
            interp.RunSegmentOnce(seg);
            // 解释段可能扩容 slotVals_，必须立即刷新基址，防止后续原生段 UAF。
            RefreshSlots(&st);
            if (interp.Paused()) return true;
            continue;
        }
        // 进出原生段时把 IF 深度在两套载体之间搬运：它只有一份真相，
        // 只是原生侧放在 host->ifDepth、解释器侧放在 ifDepth_。
        st.host.ifDepth = interp.IfDepth();
        int status = LADDER_SEG_OK;
        if (st.profiling) {
            ++st.segmentRuns;
            const auto ts = std::chrono::steady_clock::now();
            status = fn(&st.host);
            st.segMs += std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - ts)
                            .count();
        } else {
            status = fn(&st.host);
        }
        interp.SetIfDepth(st.host.ifDepth);
        if (status == LADDER_SEG_PAUSED) return true;
    }
    return false;
}

void IrNativeRuntime::RunOneCycle(IrInterpreter& interp) {
    interp.CycleStart();
    std::vector<int> all;
    if (impl_ && impl_->ready) {
        all.reserve(impl_->segFns.size());
        for (size_t i = 0; i < impl_->segFns.size(); ++i) all.push_back(static_cast<int>(i));
    } else {
        for (size_t i = 0; i < interp.SegmentCount(); ++i) all.push_back(static_cast<int>(i));
    }
    const bool paused = RunActivation(interp, all);
    // 与 IrInterpreter::RunUntilPause 同口径：周期跑完才推输出；
    // 断点暂停在周期中间时不往外推，免得把"半截计算"送到现场。
    if (!paused) interp.FlushOutputs();
}

} // namespace native
} // namespace ladderapp
