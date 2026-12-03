// RuntimeEngine 实现：加载/编译、EtherCAT 生命周期、扫描线程、状态机、selftest。
// 并发约定：变量表/动作队列仅扫描线程访问（selftest 为单线程直调）；
// 控制状态用原子量；EtherCAT 管理器调用集中在扫描线程（Quit 先 join 再收尾）。
#include "RuntimeEngine.h"
#ifdef LoadImage
#undef LoadImage
#endif

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <utility>

#include <nlohmann/json.hpp>

#include "ladderapp/common/DirectAddr.hpp"
#include "ladderapp/common/ExprEval.hpp"
#include "ladderapp/common/IecLib.hpp"
#include "ladderapp/common/IecExtLib.hpp"
#include "ladderapp/common/StInclude.hpp"
#include "ladderapp/common/StLink.hpp"
#include "ladderapp/iec/FbdCompiler.hpp"
#include "ladderapp/iec/CfcCompiler.hpp"   // CFC -> ST 文本 -> stengine
#include "ladderapp/iec/CfcModel.hpp"
#include "ladderapp/iec/IlEngine.hpp"
#include "ladderapp/iec/SfcCompiler.hpp"
#include "ladderapp/st/StEngine.hpp"
#include "ladderapp/st/StTypeLeaves.hpp"

#include "DeferredMotionBackend.h"
#include "EtherCatMotionBackend.h"
#include "FakeMotionBackend.h"

namespace ladderapp {
namespace rt {

namespace {

const char* ServoKindName(ServoKind k) {
    switch (k) {
    case ServoKind::Move:   return "MOVE";
    case ServoKind::Home:   return "HOME";
    case ServoKind::Enable: return "ENABLE";
    case ServoKind::Jog:    return "JOG";
    case ServoKind::Stop:   return "STOP";
    }
    return "?";
}

nlohmann::json ActionToJson(const ServoAction& a) {
    nlohmann::json j;
    j["kind"] = ServoKindName(a.kind);
    j["axis"] = a.axis;
    j["position"] = a.position;
    j["speed"] = a.speed;
    j["acc"] = a.acc;
    j["dec"] = a.dec;
    j["abs"] = a.absMove;
    j["enable"] = a.enable;
    return j;
}

std::string ReadWholeFile(const std::string& path, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) { err = "cannot open file: " + path; return {}; }
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// IEC 类型名归一：LD 符号历史形态是小写 "bool"/"int"，声明表是规范大写名；
// StClassifyBasic 大小写不敏感，识别为基本类型就返回规范名，否则整体大写透传
//（TYPE 声明的结构体/枚举/别名名）。空串原样返回。
std::string NormIecType(const std::string& t) {
    if (t.empty()) return {};
    const StBasicType bt = StClassifyBasic(t);
    if (bt != StBasicType::Unknown) {
        const StBasicTypeInfo* info = StFindBasic(bt);
        std::string norm = info != nullptr ? info->name : t;
        // A string's capacity is part of the declaration ("STRING[8]"). Collapsing it to
        // the basic name would make every external write use the IEC default 80 instead
        // of the declared capacity (StrAuxForType reads the bracket), and the truncation
        // would silently be wrong. Keep the bracket text.
        const std::size_t lb = t.find('[');
        const std::size_t rb = lb == std::string::npos ? lb : t.find(']', lb + 1);
        if (rb != std::string::npos &&
            (norm == "STRING" || norm == "WSTRING" || norm == "CHAR" ||
             norm == "WCHAR")) {
            for (std::size_t i = lb; i <= rb; ++i)
                if (t[i] != ' ' && t[i] != '\t') norm += t[i];
        }
        return norm;
    }
    std::string up = t;
    for (char& c : up)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return up;
}

// 声明类型文本 -> 字符串槽的 aux（低 52 位容量 + bit62 宽窄标记），供上位机写
// 字符串时按**声明容量**截断：CHAR/WCHAR 是单码点，未写 [n] 用 IEC 默认 80，
// 宽窄跟着类型名（"WSTRING"/"WCHAR" 打头）。文本认不出来就返回 0 = 不截断，
// 与中间临时量的同一条规则。
long long StrAuxForTypeImpl(const std::string& t) {
    std::string up;
    for (char c : t)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (up.empty()) return 0;
    const bool wide = up.rfind("WSTRING", 0) == 0 || up.rfind("WCHAR", 0) == 0;
    const bool isChar = up.rfind("CHAR", 0) == 0 || up.rfind("WCHAR", 0) == 0;
    if (!wide && !isChar && up.rfind("STRING", 0) != 0) return 0;
    long long cap = isChar ? 1 : 80;
    const size_t lb = up.find('[');
    if (lb != std::string::npos) {
        const size_t rb = up.find(']', lb + 1);
        long long v = 0;
        bool any = false;
        for (size_t k = lb + 1; k != (rb == std::string::npos ? lb + 1 : rb); ++k) {
            if (up[k] < '0' || up[k] > '9') { any = false; break; }
            v = v * 10 + (up[k] - '0');
            any = true;
        }
        if (any && v > 0) cap = v;
    }
    return ir::PackStrAux(cap, wide);
}

// EtherCAT 从站的数字量通道：把 bridge 的 GetIO/SetIO(slave, idx) 套成 IoChannelSource
// 的形状（idx = 字节*8 + 位，LSB 在前；位数取 GetInputCount/GetOutputCount，即桥内
// 已扣掉状态字那 2 字节后的可用位数）。与虚拟通道对映射板同形，所以同一张通道表
// 在 --fake / 无硬件下也能原样跑，不必等真板。
class EtherCatChannels final : public ladderapp::IoChannelSource {

public:
    EtherCatChannels(EtherCatBridge& bridge, int slave)
        : bridge_(bridge), slave_(slave) {}

    bool ReadInputBit(size_t idx) const override {
        return bridge_.GetIO(slave_, static_cast<int>(idx));
    }
    void WriteOutputBit(size_t idx, bool value) override {
        bridge_.SetIO(slave_, static_cast<int>(idx), value);
    }
    size_t InputBits() const override {
        return static_cast<size_t>(bridge_.IoInputBits(slave_));
    }
    size_t OutputBits() const override {
        return static_cast<size_t>(bridge_.IoOutputBits(slave_));
    }

private:
    // 引用成员不传播 const：const 方法里 bridge_ 仍是可写的 EtherCatBridge&，
    // 正好对上 GetIO/SetIO 的非 const 签名（桥内部自带 fake 锁）
    EtherCatBridge& bridge_;
    int slave_ = 0;
};

// 实例化一个 PROGRAM：把段内引用到的**局部**变量换成 "实例名.变量" 的槽名。
// 三个名字字段都要过 —— 条件、拷贝的源与目标可能分别落在不同字段上；跳转目标是
// literal（数字）不是名字，不会被误改。VAR_GLOBAL/VAR_EXTERNAL 不在 locals 里，
// 保持原名 —— 那是共享作用域，跟着改名等于给每个实例发一份"自己的全局"。
void QualifyOps(std::vector<IrOp>& ops, const std::set<std::string>& locals,
                const std::string& prefix) {
    if (locals.empty() || prefix.empty()) return;
    auto q = [&](std::string& n) {
        if (!n.empty() && locals.count(n)) n = prefix + "." + n;
    };
    for (auto& op : ops) {
        q(op.name1);
        q(op.name2);
        q(op.name3);
    }
}

IrOp CopyOp(const std::string& dst, const std::string& src) {
    IrOp o;
    o.op = ir::OP_SET_VAR_TO_VARIABLE;
    o.name1 = dst;
    o.name2 = src;
    return o;
}

// 段首插入若干 Op：跳转的 literal 是**段内绝对下标**，不平移就会跳错地方。
// 只有 JMP 一族（111-113）把 literal 当目标，其余 Op 的 literal 是数值，不能动。
void PrependOps(std::vector<IrOp>& ops, const std::vector<IrOp>& head) {
    if (head.empty()) return;
    const long long n = static_cast<long long>(head.size());
    for (auto& op : ops)
        if (op.op == ir::OP_JMP || op.op == ir::OP_JMP_IF_BIT_CLEAR ||
            op.op == ir::OP_JMP_IF_BIT_SET)
            op.literal = IrValue(op.literal.AsInt() + n);
    ops.insert(ops.begin(), head.begin(), head.end());
}

bool IsNumericText(const std::string& s) {
    if (s.empty()) return false;
    size_t i = (s[0] == '-' || s[0] == '+') ? 1 : 0;
    if (i >= s.size()) return false;
    for (; i < s.size(); ++i)
        if (!std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    return true;
}

bool HasDot(const std::string& s) { return s.find('.') != std::string::npos; }

// 连接的另一端写的是"实例路径"（如 B.out1）而不是单个名字/直接变量：路径要等
// 访问路径解析（VAR_ACCESS）才认得，这里点名拒绝。%IX0.0 也带点，它是直接变量。
bool IsInstancePath(const std::string& s) {
    return !ladderapp::IsDirectAddrText(s) && HasDot(s);
}

std::string ToLowerAscii(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (char c : s) r += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

// 把单条 ST FB/FUNCTION/INTERFACE 编译结果吸收到链接目录与辅助元数据中。
// 进程级内置库缓存与工程 FB 编译共用这一个函数，避免快慢路径在任意字段上漂移。
void IngestStFbResult(const std::string& pouName, const StCompileResult& r,
                      std::map<std::string, StLinkedPou>& linkedPous,
                      std::map<std::string, std::map<std::string, std::string>>& fbVarTypes,
                      std::vector<std::string>& retainNames,
                      std::vector<std::string>& persistentNames,
                      std::vector<std::pair<std::string, std::string>>& addrBindings,
                      std::vector<std::string>& incompleteLocs,
                      const std::function<void(const std::string&)>& logFn) {
    // INTERFACE 只提供契约：它的方法签名已在 CompileInDependencyOrder 里随
    // catalog 登记（IMPLEMENTS 的核对就靠那份签名）。它没有体、不能被调用，
    // 所以不进 linkedPous —— 留一个空体条目会让"接口被调用"在装载期静默变成
    // "什么都不做"，编译期那条点名报错就形同虚设。
    if (r.kind == StPouKind::Interface) {
        if (logFn)
            logFn("POU '" + pouName + "' 是 INTERFACE（只有方法签名、没有实现），"
                  "不产生代码、不参与装载；IMPLEMENTS 它的 FUNCTION_BLOCK 按契约核对签名");
        return;
    }
    if (r.declarationOnly && logFn) {
        // {disable code generation} 段里的 POU：签名进目录供调用侧校验，但没有
        // 实现。必须说出来 —— 调用点会明确报错（StLink），这里给一条装载线索。
        logFn("POU '" + pouName + "' 只有声明（源码位于 {disable code generation} 段内），不产生代码");
    }
    // 能编过但不该静默放过的提醒（目前只有 OOP 的"方法局部名遮住同名成员"）：
    // 装载日志里留一行，免得用户对着"明明写了成员名却读到局部量"猜半天。
    if (logFn) {
        for (const auto& w : r.warnings)
            logFn("POU '" + pouName + "' 第 " + std::to_string(w.line) + " 行：" +
                  w.message);
    }
    for (const auto& n : r.retains) retainNames.push_back(n);
    for (const auto& n : r.persistents) persistentNames.push_back(n);
    for (const auto& [nm, addr] : r.addrOf) addrBindings.emplace_back(nm, addr);
    for (const auto& [nm, loc] : r.incompleteLocs)
        incompleteLocs.push_back(nm + " AT " + loc);
    // FB/FUNCTION 的声明类型按基名暂存：实例前缀名（实例_基名）要到
    // ST_CALL 调用点才确定，届时按此表派生（Modbus/OPC UA 判 BOOL 用）
    for (const auto& d : r.varDecls)
        fbVarTypes[pouName][d.name] = NormIecType(d.type);
    StLinkedPou lp;
    lp.ops = r.ops;
    lp.declarationOnly = r.declarationOnly;
    // 形参域从带类型的 varDecls 派生（编译器已把 TEMP/GLOBAL/EXTERNAL 排除在外），
    // 不能让 StLink 拿 declaredVars 当形参域——那会把 VAR_TEMP 也当成可绑定的形参
    for (const auto& p : r.varDecls) lp.formals.push_back(p.name);
    lp.declaredVars = r.declaredVars;
    lp.inputs = r.inputs;
    lp.outputs = r.outputs;
    lp.inOuts = r.inOuts;
    // 聚合形参元数据：StLink 据此做按引用改址（IN_OUT 结构体/数组）与
    // 逐槽拷入（INPUT 结构体/数组）
    for (const auto& p : r.inOutDecls)
        if (p.agg != 0) lp.inOutAgg.push_back(p.name);
    for (const auto& pl : r.inputAggPlans) {
        StLinkedAggPlan cp;
        cp.formal = pl.formal;
        for (const auto& s : pl.leaves)
            cp.leaves.push_back({s.suffix, s.kind, s.cap});
        lp.inputAgg.push_back(std::move(cp));
    }
    // 聚合 VAR_OUTPUT 的逐槽拷回计划（IEC 61131-3 允许聚合输出）
    for (const auto& pl : r.outputAggPlans) {
        StLinkedAggPlan cp;
        cp.formal = pl.formal;
        for (const auto& s : pl.leaves)
            cp.leaves.push_back({s.suffix, s.kind, s.cap});
        lp.outputAgg.push_back(std::move(cp));
    }
    lp.retVar = r.retVar;
    lp.isFunction = r.kind == StPouKind::Function;
    lp.sharedVars = r.sharedVars;
    // OOP：实例自我前缀 —— 装载期 StLink 按它把 __self_<成员> 折回 <实例>_<成员>、
    // 把 THIS.M()/SUPER.M() 的 name2="__self" 折成实例前缀本身。
    lp.selfVar = r.selfVar;
    linkedPous[pouName] = std::move(lp);

    // OOP：方法按普通 FUNCTION 登记进链接目录（展平名 <类型>_<方法>）。方法是
    // 独立的 POU 体，装载期与 FB/FUNCTION 走同一个 StLink 展开器 —— 不登记就是
    // "编译期说能调、装载期报未定义的 POU"。
    for (const StMethodResult& m : r.methods) {
        if (!m.ok) continue;
        StLinkedPou mlp;
        mlp.ops = m.ops;
        mlp.opLines = m.opLines;
        mlp.declaredVars = m.declaredVars;
        for (const auto& p : m.sig.varDecls) mlp.formals.push_back(p.name);
        for (const auto& p : m.sig.inputs) mlp.inputs.push_back(p.name);
        for (const auto& p : m.sig.outputs) mlp.outputs.push_back(p.name);
        for (const auto& p : m.sig.inOuts) mlp.inOuts.push_back(p.name);
        mlp.retVar = m.sig.retVar;
        mlp.isFunction = true;
        mlp.sharedVars = m.sharedVars;
        mlp.declarationOnly = m.declarationOnly;
        mlp.selfVar = m.selfVar;
        linkedPous[m.sig.name] = std::move(mlp);
    }
}

// 内置 IEC 三库（IecStandardLibrary / McMotionLibrary / IecExtensionLibrary）的
// 进程级只读编译缓存。三库均为编译期恒定的纯 ST 源码，且只依赖基本类型与
// IecBuiltinTypeSource()；正常工程（未同名覆盖库 POU、未定义与库 POU/基本类型重名的
// TYPE）直接复用缓存，省去每次 LoadAndCompile / OnlineChange 重编约 255 个内置 POU。
struct BuiltinLibCache {
    bool ok = false;
    StPouCatalog catalog;
    std::map<std::string, StLinkedPou> linkedPous;
    std::map<std::string, std::map<std::string, std::string>> fbVarTypes;
    std::vector<std::string> retainNames;
    std::vector<std::string> persistentNames;
    std::vector<std::pair<std::string, std::string>> addrBindings;
    std::vector<std::string> incompleteLocs;
    std::vector<std::string> logs;
    std::set<std::string> lowerNames;  // 三库全部 POU 及签名的小写名集合
};

const BuiltinLibCache& GetBuiltinLibCache() {
    static const BuiltinLibCache kCache = [] {
        BuiltinLibCache c;
        std::vector<const PouDoc*> libPous;
        for (const auto& p : IecStandardLibrary()) libPous.push_back(&p);
        for (const auto& p : McMotionLibrary()) libPous.push_back(&p);
        for (const auto& p : IecExtensionLibrary()) libPous.push_back(&p);
        for (const PouDoc* pp : libPous)
            c.lowerNames.insert(ToLowerAscii(pp->name));

        StTypeTable builtinTypes;
        std::vector<StError> terrs;
        if (!StEngine::ParseTypes(IecBuiltinTypeSource(), builtinTypes, &terrs))
            return c;

        std::vector<StPouSource> libSrcs;
        std::vector<const PouDoc*> stLibPous;
        libSrcs.reserve(libPous.size());
        stLibPous.reserve(libPous.size());
        for (const PouDoc* pp : libPous) {
            if (pp->language != PouLanguage::St) return c;  // 意外出现非 ST 内置库时回退
            libSrcs.push_back(StPouSource{pp->name, pp->text, {}});
            stLibPous.push_back(pp);
        }

        std::vector<StCompileResult> libResults;
        std::vector<StError> libErrs;
        if (!StEngine::CompileInDependencyOrder(libSrcs, &builtinTypes, &libResults,
                                                &c.catalog, &libErrs))
            return c;

        auto pushLog = [&c](const std::string& msg) { c.logs.push_back(msg); };
        for (size_t i = 0; i < stLibPous.size() && i < libResults.size(); ++i) {
            IngestStFbResult(stLibPous[i]->name, libResults[i], c.linkedPous,
                             c.fbVarTypes, c.retainNames, c.persistentNames,
                             c.addrBindings, c.incompleteLocs, pushLog);
        }
        for (const auto& sig : c.catalog)
            c.lowerNames.insert(ToLowerAscii(sig.name));
        c.ok = true;
        return c;
    }();
    return kCache;
}

}  // namespace

const char* StateName(RunState s) {
    switch (s) {
    case RunState::Stopped: return "Stopped";
    case RunState::Running: return "Running";
    case RunState::Paused:  return "Paused";
    }
    return "?";
}

RuntimeEngine::RuntimeEngine() { virtCh_[0] = ladderapp::VirtualChannels(); }

RuntimeEngine::~RuntimeEngine() {
    Quit();
    StopPersistThread();
    StopLogThread();
}

// ---- I/O 绑定：工程 io 段 → 映射板 ----

ladderapp::VirtualChannels& RuntimeEngine::Io()
{
    // ioPanelSlave_ 必然是 virtCh_ 的键：构造函数先兜住 0，ApplyIoConfig 按
    // "0 + 通道表引用的从站"重建并把面板指向其中之一。所以这里不判存在性。
    return virtCh_[ioPanelSlave_];
}

bool RuntimeEngine::SetVirtualInputBit(int slave, std::size_t idx, bool value)
{
    std::lock_guard<std::mutex> lk(varsMtx_);
    const int target = slave < 0 ? ioPanelSlave_ : slave;
    auto it = virtCh_.find(target);
    if (it == virtCh_.end()) return false;
    if (idx >= it->second.InputBits()) return false;
    it->second.SetInputBit(idx, value);
    return true;
}

bool RuntimeEngine::GetVirtualOutputBit(int slave, std::size_t idx, bool& value) const
{
    std::lock_guard<std::mutex> lk(varsMtx_);
    const int target = slave < 0 ? ioPanelSlave_ : slave;
    auto it = virtCh_.find(target);
    if (it == virtCh_.end()) return false;
    value = it->second.OutputBit(idx);
    return true;
}

bool RuntimeEngine::WriteVirtualInputBytes(int slave, std::size_t startBit,
                                           const unsigned char* data, std::size_t byteCount)
{
    if (data == nullptr && byteCount > 0) return false;
    std::lock_guard<std::mutex> lk(varsMtx_);
    const int target = slave < 0 ? ioPanelSlave_ : slave;
    auto it = virtCh_.find(target);
    if (it == virtCh_.end()) return false;
    const std::size_t capBits = it->second.InputBits();
    // 防止整数溢出或无界扩容（与输出侧「不能写出板外」口径一致）
    if (byteCount > (std::numeric_limits<std::size_t>::max() / 8)) return false;
    const std::size_t bitCount = byteCount * 8;
    if (startBit > capBits || bitCount > capBits - startBit) return false;
    for (std::size_t b = 0; b < byteCount; ++b) {
        const unsigned char byteVal = data[b];
        for (std::size_t bit = 0; bit < 8; ++bit) {
            it->second.SetInputBit(startBit + b * 8 + bit, ((byteVal >> bit) & 1u) != 0u);
        }
    }
    return true;
}

bool RuntimeEngine::ReadVirtualOutputBytes(int slave, std::size_t startBit,
                                           unsigned char* outData, std::size_t byteCount) const
{
    if (outData == nullptr && byteCount > 0) return false;
    std::lock_guard<std::mutex> lk(varsMtx_);
    const int target = slave < 0 ? ioPanelSlave_ : slave;
    auto it = virtCh_.find(target);
    if (it == virtCh_.end()) return false;
    for (std::size_t b = 0; b < byteCount; ++b) {
        unsigned char byteVal = 0;
        for (std::size_t bit = 0; bit < 8; ++bit) {
            if (it->second.OutputBit(startBit + b * 8 + bit)) {
                byteVal |= static_cast<unsigned char>(1u << bit);
            }
        }
        outData[b] = byteVal;
    }
    return true;
}

std::string RuntimeEngine::IoSummary() const
{
    std::ostringstream ss;
    // 映像规模报**生效值**：命名 ioBits 并入映像后可能把映像顶大，报工程配置值会让人
    // 拿着 3 字节去看 4 字节的板（"表上明明只有 3 字节"—— 就是统一通路前那种两处
    // 各说各话的误导）。
    const int inImg = std::max(project_.io.inputBytes, ioImageInBytes_);
    const int outImg = std::max(project_.io.outputBytes, ioImageOutBytes_);
    ss << "mode=" << ioMode_
       << " 输入映像 " << inImg << " 字节"
       << " 输出映像 " << outImg << " 字节";
    if (ioBitDerivedBytes_ > 0)
        ss << "（其中 ioBits 顶入 " << ioBitDerivedBytes_ << " 字节）";
    ss << " 通道表 " << project_.io.map.size()
       << (project_.io.Linear() ? " 条（直线 1:1）" : " 条");
    if (!ioModeOverride_.empty()) ss << "（--io 覆盖）";
    ss << " 板=" << (ioBoard_ != nullptr ? ioBoard_->Name() : "无（映像不与外部交换）")
       << " 面板从站=" << ioPanelSlave_;
    const std::size_t netBinds = net_.Bindings().size();
    if (netBinds != 0)
        ss << " 网络数据链接 " << net_.Bindings().size() << " 条/驱动 "
           << net_.ActiveDriverCount() << " 个";
    return ss.str();
}

// ---- 记忆区划分 ----
// IEC 类型 -> 占字节数。BOOL=1、字节族=1、字族=2、双字族=4、LREAL/LDT=8；
// STRING/未知按解释器的实际存法（IrValue 走 aux 描述的字符串槽）计 8。
// 注意这是"计量口径"，不是存储实现：解释器内部一律 int64，划区表里的数字
// 要能让人对"这区能放多少变量"有直觉判断，所以按 IEC 宽度算而不是按 8 算。
static long long IecTypeBytes(const std::string& t) {
    std::string s;
    for (char c : t) s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (s == "BOOL" || s == "BIT" || s == "BYTE" || s == "SINT" || s == "USINT") return 1;
    if (s == "WORD" || s == "INT" || s == "UINT" || s == "TIME") return 2;
    if (s == "DWORD" || s == "DINT" || s == "UDINT" || s == "REAL" || s == "DATE") return 4;
    if (s == "LWORD" || s == "LINT" || s == "ULINT" || s == "LREAL" || s == "LDT") return 8;
    return 8;   // STRING / WSTRING / 自定义结构：按槽计
}

void RuntimeEngine::NoteMemoryAllocation(const std::string& pou, const std::string& var,
                                         const std::string& type, const std::string& addrText)
{
    MemAllocation a;
    a.pou = pou;
    a.var = var;
    a.type = type;
    a.address = addrText;
    const DirectAddr d = ParseDirectAddr(addrText);
    if (!d.ok) { a.status = "未定位"; memAllocs_.push_back(std::move(a)); return; }
    a.firstByte = d.firstByte();
    a.lastByte = d.lastByte();
    a.address = d.text.empty() ? addrText : d.text;

    // 区映射：%I→Input、%Q→Output、%M→Mem
    int area = MemoryConfig::Program;
    switch (d.area) {
        case DirectArea::Input:  area = MemoryConfig::Input; break;
        case DirectArea::Output: area = MemoryConfig::Output; break;
        case DirectArea::Mem:    area = MemoryConfig::Mem; break;
        default: break;
    }
    const long long cap = project_.memory.Bytes(static_cast<MemoryConfig::Area>(area));
    if (d.lastByte() >= cap) {
        // 越界：装载期拒绝运行（ApplyMemoryConfig 汇总成错误码 6）
        a.status = "越界";
        memAllocs_.push_back(a);
        std::string where = pou.empty() ? std::string("全局") : pou;
        memOverflows_.push_back(where + ": " + var + " @ " + a.address + " 占字节 " +
                                std::to_string(a.firstByte) + ".." + std::to_string(a.lastByte) +
                                "，超出 " + MemoryConfig::AreaName(
                                    static_cast<MemoryConfig::Area>(area)) +
                                " 容量 " + std::to_string(cap) + " 字节");
        return;
    }
    a.status = "已用";
    memAllocs_.push_back(a);
}

bool RuntimeEngine::ApplyMemoryConfig()
{
    const MemoryConfig& mc = project_.memory;
    memAllocs_.clear();
    memOverflows_.clear();
    for (int a = 0; a < MemoryConfig::kAreaCount; ++a) memUsed_[a] = 0;

    // 1) 给 %M/%I/%Q 定容（0 = 不限，保持旧的自动扩容语义）
    // %I/%Q 要按**映像的实际规模**定容：命名 ioBits 并入映像后可能把映像顶大
    //（ioImageInBytes_/ioImageOutBytes_），定容比它小会让它读 0 / 写丢弃 ——
    // 那正是"统一通路"之前最难查的一类问题，不能在这里又造一遍。
    interp_.SetAreaLimit(DirectArea::Mem, static_cast<size_t>(mc.memBytes));
    interp_.SetAreaLimit(DirectArea::Input, static_cast<size_t>(
                             std::max<long long>(mc.inputBytes, ioImageInBytes_)));
    interp_.SetAreaLimit(DirectArea::Output, static_cast<size_t>(
                             std::max<long long>(mc.outputBytes, ioImageOutBytes_)));

    // 2) 扫全部声明，登记直接寻址变量（带 POU 归属，供表里的 POU 列）
    for (const auto& g : project_.globals) {
        if (!g.address.empty())
            NoteMemoryAllocation(std::string(), g.name, g.type, g.address);
        else if (g.retain)
            memUsed_[MemoryConfig::Retain] += IecTypeBytes(g.type);
        else
            memUsed_[MemoryConfig::Data] += IecTypeBytes(g.type);
    }
    for (const auto& p : project_.pous) {
        for (const auto& v : p.vars) {
            if (!v.address.empty()) {
                NoteMemoryAllocation(p.name, v.name, v.type, v.address);
            } else if (v.retain) {
                memUsed_[MemoryConfig::Retain] += IecTypeBytes(v.type);
            } else {
                memUsed_[MemoryConfig::Data] += IecTypeBytes(v.type);
            }
        }
    }

    // 3) 程序块：编译产物按指令数折算（每条 IR 指令按 8 字节的计量口径）
    long long codeBytes = 0;
    for (const auto& p : project_.pous)
        codeBytes += static_cast<long long>(p.ir.ops.size()) * 8;
    memUsed_[MemoryConfig::Program] = codeBytes;

    // 4) %M/%I/%Q 的已用改用**最大触及地址 +1**：重叠视图（%MW0 与 %MB0 指同一格）
    //    不该把用量算两遍，而在定容区里"占了多少格"就是最后一个地址 +1。
    for (int a : {MemoryConfig::Mem, MemoryConfig::Input, MemoryConfig::Output}) {
        long long hi = 0;
        for (const auto& m : memAllocs_) {
            const DirectAddr d = ParseDirectAddr(m.address);
            if (!d.ok) continue;
            const int ar = d.area == DirectArea::Input ? MemoryConfig::Input
                        : d.area == DirectArea::Output ? MemoryConfig::Output : MemoryConfig::Mem;
            if (ar != a) continue;
            // 越界项 already 被 LoadAndCompile 拒绝，这里仍按容量算满，
            // 让"面板上看到的使用率"和"装载失败原因"指向同一个数。
            hi = std::max(hi, m.status == "越界" ? mc.Bytes(static_cast<MemoryConfig::Area>(a))
                                                  : m.lastByte + 1);
        }
        memUsed_[a] = hi;
    }

    // 5) 越界即拒绝装载：划了区却让程序写出界，跑起来就是静默的错值
    if (!memOverflows_.empty()) {
        for (const auto& m : memOverflows_)
            std::fprintf(stderr, "记忆区: %s\n", m.c_str());
        Log("记忆区: 越界 " + std::to_string(memOverflows_.size()) +
            " 条，已拒绝装载（调大对应区容量或改小地址）");
        return false;
    }
    std::ostringstream ss;
    for (int a = 0; a < MemoryConfig::kAreaCount; ++a) {
        const long long cap = mc.Bytes(static_cast<MemoryConfig::Area>(a));
        if (cap <= 0) continue;
        ss << MemoryConfig::AreaName(static_cast<MemoryConfig::Area>(a)) << " "
           << memUsed_[a] << "/" << cap << "B  ";
    }
    Log("记忆区: " + ss.str());
    return true;
}

long long RuntimeEngine::StrAuxForType(const std::string& typeName)
{
    return StrAuxForTypeImpl(typeName);
}

MemUsageReport RuntimeEngine::MemoryReport() const
{
    std::lock_guard<std::mutex> lk(varsMtx_);
    MemUsageReport r;
    for (int a = 0; a < MemoryConfig::kAreaCount; ++a) {
        MemAreaUsage u;
        u.area = a;
        u.totalBytes = project_.memory.Bytes(static_cast<MemoryConfig::Area>(a));
        u.usedBytes = std::min(memUsed_[a], u.totalBytes);
        if (u.usedBytes < 0) u.usedBytes = 0;
        u.freeBytes = u.totalBytes > u.usedBytes ? u.totalBytes - u.usedBytes : 0;
        u.percent = u.totalBytes > 0
                        ? static_cast<int>((u.usedBytes * 100) / u.totalBytes)
                        : 0;
        r.areas.push_back(u);
    }
    r.allocations = memAllocs_;
    // 排序口径：先按区（与左侧卡片顺序一致），区内按起始地址、再按变量名 ——
    // 这样"地址范围"列看起来连续，排查重叠视图时才看得出谁盖住谁。
    std::stable_sort(r.allocations.begin(), r.allocations.end(),
                     [](const MemAllocation& a, const MemAllocation& b) {
                         auto areaOf = [](const std::string& addr) -> int {
                             const DirectAddr d = ParseDirectAddr(addr);
                             if (!d.ok) return 99;
                             if (d.area == DirectArea::Input) return static_cast<int>(MemoryConfig::Input);
                             if (d.area == DirectArea::Output) return static_cast<int>(MemoryConfig::Output);
                             return static_cast<int>(MemoryConfig::Mem);
                         };
                         const int aa = areaOf(a.address), ba = areaOf(b.address);
                         if (aa != ba) return aa < ba;
                         if (a.firstByte != b.firstByte) return a.firstByte < b.firstByte;
                         return a.var < b.var;
                     });
    r.overflow = !memOverflows_.empty() || interp_.OverflowCount() > 0;
    return r;
}

// ---- 网络数据链接 -> I/O 映射表合成 ----
// 端口协议勾了但没写设备时，链路只跑"服务/监听"（不占映像）；写了设备的（进程
// 数据绑定）才在这里落成映射表条目。空缺的字节段补"catch-all"条目，保持历史上
// "空表 = 直线 1:1 落在 0 号通道"的行为 —— 只给网络绑几条字节就把整块映像的
// 面板/虚拟通路收走，老工程会莫名不干活。
// 网络条目排在前面（同一字节双向占用时网络优先），overlap 收集到 overlapOut。
std::vector<IoMapEntry> EffectiveIoMap(const IoConfig& io,
                                       const std::vector<NetworkManager::Binding>& nets,
                                       std::string* overlapOut) {
    std::vector<IoMapEntry> map;
    if (nets.empty()) return io.map;

    for (int dir = 0; dir < 2; ++dir) {
        const bool input = dir == 0;
        const int total = input ? io.inputBytes : io.outputBytes;
        // 1) 网络绑定条目
        for (const auto& b : nets) {
            const int byte = input ? b.inByte : b.outByte;
            const int cnt = input ? b.inCount : b.outCount;
            if (cnt <= 0) continue;
            IoMapEntry e;
            e.input = input;
            e.slave = b.slaveKey;
            e.slaveByte = 0;      // 设备通道按段内 0 起（通道本身就是该设备的段）
            e.imageByte = byte;
            e.count = cnt;
            map.push_back(e);
            if (overlapOut != nullptr) {
                for (const auto& m : io.map) {
                    if (m.input != input || m.count <= 0) continue;
                    const long long a0 = m.imageByte, a1 = m.imageByte + m.count;
                    const long long b0 = byte, b1 = byte + cnt;
                    if (a0 < b1 && b0 < a1) {
                        const std::string msg =
                            "network bind " + std::to_string(b0) + ".." +
                            std::to_string(b1) + " 与工程 io.map 条目 " +
                            std::to_string(a0) + ".." + std::to_string(a1) +
                            " 重叠（网络优先，io.map 该段不生效）";
                        *overlapOut += (overlapOut->empty() ? "" : "\n") + msg;
                    }
                }
            }
        }
        // 2) 缺口 catch-all（含 io.map 的显式条目之外的字节）：按直线 1:1 落 0 号
        //    通道，历史行为不变；若用户自己写了 io.map，则只补 map 未覆盖的字节。
        auto covered = [&io, &map](int imageByte) {
            for (const auto& e : map)
                if (e.imageByte <= imageByte && imageByte < e.imageByte + e.count)
                    return true;
            for (const auto& e : io.map)
                if (e.imageByte <= imageByte && imageByte < e.imageByte + e.count)
                    return true;
            return false;
        };
        int start = -1;
        for (int b = 0; b <= total; ++b) {
            if (b < total && !covered(b)) {
                if (start < 0) start = b;
                continue;
            }
            if (start >= 0) {
                IoMapEntry e;
                e.input = input;
                e.slave = 0;
                e.slaveByte = start;
                e.imageByte = start;
                e.count = b - start;
                map.push_back(e);
                start = -1;
            }
        }
    }
    return map;
}

void RuntimeEngine::ApplyIoConfig()
{
    const IoConfig& cfg = project_.io;
    ioMode_ = ioModeOverride_.empty() ? cfg.mode : ioModeOverride_;
    if (!IoConfig::IsMode(ioMode_)) {
        Log("I/O: 模式 '" + ioMode_ + "' 不在可用取值（" + IoConfig::ModesText() +
            "）里，按 virtual 处理");
        ioMode_ = "virtual";
    }
    size_t inB = static_cast<size_t>(cfg.inputBytes);
    size_t outB = static_cast<size_t>(cfg.outputBytes);

    // ---- 有效通道表：工程 io.map ∪ 网络数据链接 ----
    const std::vector<NetworkManager::Binding>& nets = net_.Bindings();
    std::string overlaps;
    std::vector<IoMapEntry> effMap = EffectiveIoMap(cfg, nets, &overlaps);
    if (!overlaps.empty()) Log("I/O: 映射重叠：" + overlaps);
    const bool netBound = !nets.empty() &&
        std::any_of(nets.begin(), nets.end(), [](const NetworkManager::Binding& b) {
            return b.inCount > 0 || b.outCount > 0;
        });

    // ---- ioBits → 过程映像地址（**统一通路**的关键一步）----
    // 以前 ioBits 是一条旁路：周期头用 bridge_.GetIO 直接写变量、周期尾用
    // bridge_.SetIO 直接读变量，与 %I/%Q 映像各走各的。后果是"输出没出去"要分两条
    // 路排查，而且 ioBits 享受不到通道表、映射板与越界检查（面板键、上位机、selftest
    // 预置输入对它和对 %I 是两套机制）。
    //
    // 现在给每个 ioBit 定一个映像地址（字节+位），把名字 BindDirectAddress 绑上去：
    // 读写就都落到映像上，由周期头的 RefreshInputs / 周期尾的 FlushOutputs 统一搬运。
    // 定址顺序（尽量不挪动既有地址）：
    //   1) 已有通道表能路由到 (slave, chanByte) 的，用表里的映像字节；
    //   2) 从站 0 且表是空表语义的，按直线 1:1（映像字节 = 通道字节）；
    //   3) 都不行就在该方向尾部新开一格，并补一条通道表条目。
    ioBitSlots_.clear();
    std::vector<IoMapEntry> derived;
    int derivedForBits = 0;   // 为 ioBits 新开的映像字节数（不含补直线的 catch-all）
    const bool linearFallback = effMap.empty();   // 空表 = 直线 1:1（历史语义）
    auto routedImageByte = [](const std::vector<IoMapEntry>& map, bool input, int slave,
                              int chanByte) -> int {
        for (const auto& e : map) {
            if (e.input != input || e.count <= 0 || e.slave != slave) continue;
            if (chanByte < e.slaveByte || chanByte >= e.slaveByte + e.count) continue;
            return e.imageByte + (chanByte - e.slaveByte);
        }
        return -1;
    };
    for (const auto& b : project_.ethercat.ioBits) {
        // 位宽 >1 的通道是**多字节**字段（WORD/DWORD/LWORD/REAL...）：它不再落成单个
        // 位，而是从某字节起占 nBytes 个字节。定址仍按起始字节走同一条路由，但占位要
        // 按整段算 —— 否则一个 16 位模拟量只映射到 1 位，读写只剩最低位，是典型的
        // "ESI 导进来的 AI/AO 通道不工作"。
        const int nBits = b.bits > 1 ? b.bits : 1;
        // 占位取整到 IEC 的地址档位（1/2/4 字节），与下面生成 %I*B/%I*W/%I*D 的判据
        // 同源；非标准宽度（如 24 位）宁可多占一格，也不能让地址跨度大于实际占位。
        const int nBytes = (nBits + 7) / 8 <= 1 ? 1
                         : ((nBits + 7) / 8 <= 2 ? 2 : 4);
        const int chanByte = b.idx / 8;
        const int bit = b.idx % 8;
        int img = routedImageByte(effMap, b.input, b.slave, chanByte);
        if (img < 0) img = routedImageByte(derived, b.input, b.slave, chanByte);
        if (img < 0 && b.slave == 0) img = chanByte;   // 直线 1:1
        if (img < 0) {                                  // 需要新开 nBytes 格
            if (b.input && inB + static_cast<size_t>(nBytes) >
                               static_cast<size_t>(IoConfig::kBytesMax)) {
                Log("I/O: ioBit '" + b.name + "' 顶不进输入映像（已用满 " +
                    std::to_string(IoConfig::kBytesMax) + " 字节），该位读 0");
                continue;
            }
            if (!b.input && outB + static_cast<size_t>(nBytes) >
                                static_cast<size_t>(IoConfig::kBytesMax)) {
                Log("I/O: ioBit '" + b.name + "' 顶不进输出映像（已用满 " +
                    std::to_string(IoConfig::kBytesMax) + " 字节），该位写丢弃");
                continue;
            }
            img = b.input ? static_cast<int>(inB) : static_cast<int>(outB);
            if (b.input) inB += static_cast<size_t>(nBytes);
            else         outB += static_cast<size_t>(nBytes);
            derived.push_back(IoMapEntry{b.input, b.slave, chanByte, img, nBytes});
            derivedForBits += nBytes;
        }
        if (img >= 0) {
            if (b.input) inB = std::max<size_t>(inB, static_cast<size_t>(img) + nBytes);
            else         outB = std::max<size_t>(outB, static_cast<size_t>(img) + nBytes);
        }
        IoBitSlot slot;
        slot.imageByte = img;
        slot.bit = bit;
        slot.input = b.input;
        slot.slave = b.slave;
        slot.chanByte = chanByte;
        slot.bits = nBits;
        slot.bytes = nBytes;
        ioBitSlots_[b.name] = slot;
    }
    // 直线语义下必须补 catch-all：derived 一旦非空，Route 对"表外字节"会返回未绑定，
    // 原本 1:1 的那些字节就全变成读 0 / 写丢弃 —— 显式补回 0 号通道的直线条目。
    if (linearFallback && !derived.empty()) {
        auto fillGaps = [&derived](bool input, size_t total) {
            std::vector<bool> covered(total, false);
            for (const auto& e : derived) {
                if (e.input != input) continue;
                for (int k = 0; k < e.count; ++k) {
                    const int p = e.imageByte + k;
                    if (p >= 0 && p < static_cast<int>(total)) covered[static_cast<size_t>(p)] = true;
                }
            }
            int start = -1;
            for (size_t b = 0; b <= total; ++b) {
                const bool cov = b < total && covered[b];
                if (!cov && start < 0) start = static_cast<int>(b);
                if (cov && start >= 0) {
                    derived.push_back(IoMapEntry{input, 0, start, start,
                                                 static_cast<int>(b) - start});
                    start = -1;
                }
            }
        };
        fillGaps(true, inB);
        fillGaps(false, outB);
    }
    // ioBit 条目排在前面：Route 取首个匹配，ioBit 的地址不该被后面的条目抢走
    if (!derived.empty()) {
        std::vector<IoMapEntry> merged = derived;
        merged.insert(merged.end(), effMap.begin(), effMap.end());
        effMap = std::move(merged);
    }
    ioImageInBytes_ = static_cast<int>(inB);
    ioImageOutBytes_ = static_cast<int>(outB);
    ioBitDerivedBytes_ = derivedForBits;

    // 通道表引用到的从站号（外加 0：空表按直线 1:1，全落在 0 号那一路）。
    // 网络设备的键（kSlaveBase+i）也要有通道可路由，否则映射条目解析不到源。
    std::vector<int> slaves{0};
    for (const auto& e : effMap)
        if (std::find(slaves.begin(), slaves.end(), e.slave) == slaves.end())
            slaves.push_back(e.slave);

    virtCh_.clear();
    for (int s : slaves) {
        if (s >= NetworkManager::kSlaveBase)
            virtCh_.emplace(s, ladderapp::VirtualChannels(0, 0));   // 占位：网络走 netSrc_
        else
            virtCh_.emplace(s, ladderapp::VirtualChannels(inB * 8, outB * 8));
    }
    // 面板顶到**输入映像第 0 字节**所路由的那个从站：面板按键的位号就是那一路上
    // 的位号。不能取"第一条输入条目" —— ioBits 顶进来的条目可能排在前面（比如挂在
    // 2 号从站上），那样面板键会被顶到另一路去，按了却不落在 %IX0.0。
    ioPanelSlave_ = 0;
    for (const auto& e : effMap) {
        if (!e.input || e.count <= 0) continue;
        if (e.imageByte <= 0 && 0 < e.imageByte + e.count) { ioPanelSlave_ = e.slave; break; }
    }

    ioSrc_.clear();
    if (ioMode_ == "ethercat")
        for (int s : slaves)
            ioSrc_.emplace(s, std::make_unique<EtherCatChannels>(bridge_, s));
    // 网络设备的源：键 >= kSlaveBase 的都从 net_ 取（通道按索引一一对应）
    for (const auto& b : nets) {
        auto* ch = net_.Channel(b.slaveKey - NetworkManager::kSlaveBase);
        if (ch != nullptr) netSrc_.emplace(b.slaveKey, ch);
    }

    // off（或两个方向都是 0 字节）= 不建板：解释器 BindIoBoard(nullptr) 后
    // 周期头尾都不搬运，直接寻址只在映像内部自洽，比挂一块空转的板诚实。
    ioBoard_.reset();
    if (ioMode_ != "off" && (inB > 0 || outB > 0)) {
        auto resolve = [this](int slave) -> ladderapp::IoChannelSource* {
            {
                auto it = netSrc_.find(slave);
                if (it != netSrc_.end()) return it->second;
            }
            if (ioMode_ == "ethercat") {
                auto it = ioSrc_.find(slave);
                return it == ioSrc_.end() ? nullptr : it->second.get();
            }
            auto it = virtCh_.find(slave);
            return it == virtCh_.end() ? nullptr : &it->second;
        };
        ioBoard_ = std::make_unique<ladderapp::MappedIoBoard>(std::move(effMap), resolve,
                                                              inB, outB);
    }
    interp_.BindIoBoard(ioBoard_.get());
    // ioBit 变量名 -> 映像地址：一行绑定之后，程序里的 ioBit 与 %IX/%QX 走同一张
    // 映像、同一套搬运（周期头 RefreshInputs / 周期尾 FlushOutputs）。
    for (const auto& b : project_.ethercat.ioBits) {
        const auto it = ioBitSlots_.find(b.name);
        if (it == ioBitSlots_.end() || it->second.imageByte < 0) continue;
        const IoBitSlot& s = it->second;
        // 地址形态跟随位宽：位通道绑 %IX/%QX，多字节字段绑 %IB/%IW/%ID（输入）或
        // %QB/%QW/%QD（输出）。位偏移只在位通道里有效，多字节字段从字节边界起算。
        std::string addr;
        if (s.bits <= 1) {
            addr = (b.input ? "%IX" : "%QX") + std::to_string(s.imageByte) + "." +
                   std::to_string(s.bit);
        } else if (s.bit == 0) {
            const char* area = b.input ? "%I" : "%Q";
            // 尺寸码跟着**实际占位**走（1/2/4 字节 → B/W/D），不跟 bits 走：
            // 17..24 位这类既不满 4 字节又超 2 字节的通道，取整后是 4 字节一格。
            const char sizeCode = s.bytes <= 1 ? 'B' : (s.bytes <= 2 ? 'W' : 'D');
            addr = std::string(area) + sizeCode + std::to_string(s.imageByte);
        } else {
            // 通道字节内带了位偏移的多字节字段：降级成 %MB 区间绑定，保证字节对齐。
            // 这类工程极少（ESI 条目一般在字节边界），给条日志提示即可。
            Log("I/O: ioBit '" + b.name + "' 位宽 " + std::to_string(s.bits) +
                " 但起始位不是字节边界（bit=" + std::to_string(s.bit) +
                "），按字节对齐绑定");
            const char* area = b.input ? "%IB" : "%QB";
            addr = std::string(area) + std::to_string(s.imageByte);
        }
        interp_.BindDirectAddress(b.name, addr);
    }
    Log("I/O " + IoSummary());
    if (!project_.ethercat.ioBits.empty())
        Log("I/O: " + std::to_string(project_.ethercat.ioBits.size()) +
            " 个命名 ioBits 已并入过程映像（读写与 %I/%Q 同一条通路）");
    if (ioMode_ == "off")
        Log("I/O: 不接板 —— %I 不被外灌、%Q 不推到板，控制台按键只改内存里的虚拟通道");
    else if (ioMode_ == "ethercat")
        Log("I/O: 现场通路是映射板（bridge 的 GetIO/SetIO 经通道表）；"
            "面板键与上位机写的虚拟通道不进映像");
    if (netBound)
        Log("I/O: 过程数据有 " + std::to_string(nets.size()) +
            " 条网络数据链接经映射板进映像；这些字节字段由网络驱动写入，"
            "面板/虚拟通道不再参与");
}

// selftest 注入直接寻址名时，值必须落到"板"上：周期头会用板灌 %I 映像，只写映像
// 的注入在同一次扫描读之前就被冲掉（样例的输入等于没生效）。字节序与位号语义照
// 解释器的映像读法（小端拼字节、%MX5.9 落在第 6 字节的第 1 位），两边才不会分叉。
bool RuntimeEngine::SeedInputChannel(const std::string& name, long long value)
{
    // ioBits 现在是"绑了映像地址的变量名"，不是 vars_ 里的普通槽：注入必须灌到**板**
    // （虚拟通道）上，否则周期头 RefreshInputs 一搬运就把当前值冲掉。落点照装载期
    // 定好的 (slave, chanByte, bit)，与 %IX 地址形态共用后面的收尾逻辑。
    const auto bitSlot = ioBitSlots_.find(name);
    if (bitSlot != ioBitSlots_.end()) {
        const IoBitSlot& s = bitSlot->second;
        if (!s.input) return true;              // 输出位无需灌入
        if (ioMode_ != "virtual" || s.imageByte < 0) return false;
        auto it = virtCh_.find(s.slave);
        if (it == virtCh_.end()) return false;
        VirtualChannels& ch = it->second;
        if (s.bits <= 1) {
            const size_t idx = static_cast<size_t>(s.chanByte) * 8 + static_cast<size_t>(s.bit);
            if (idx >= ch.InputBits()) return false;
            ch.SetInputBit(idx, value != 0);
        } else {
            // 多字节字段：按小端把值逐字节写进通道（与 %IB/%IW 的映像读法同口径）。
            const int nBytes = (s.bits + 7) / 8;
            for (int i = 0; i < nBytes; ++i) {
                const unsigned char byteVal = static_cast<unsigned char>(
                    (static_cast<unsigned long long>(value) >> (8 * i)) & 0xFFu);
                const size_t base = static_cast<size_t>(s.chanByte + i) * 8;
                if (base + 8 > ch.InputBits()) return false;
                for (int b = 0; b < 8; ++b)
                    ch.SetInputBit(base + static_cast<size_t>(b), (byteVal & (1u << b)) != 0);
            }
        }
        return true;
    }
    const ladderapp::DirectAddr d = ladderapp::ParseDirectAddr(name);
    if (!d.ok || d.area != ladderapp::DirectArea::Input) return true;  // 不是 %I：无需灌板
    if (ioMode_ != "virtual") return false;   // 现场板不是内存里能预置的

    const bool bitAccess = d.isBit();
    const long long firstImgByte = bitAccess ? d.bitByte() : d.byte;
    const int nBytes = bitAccess ? 1 : (d.bits > 0 ? d.bits : 8) / 8;
    for (int i = 0; i < nBytes; ++i) {
        int slave = 0;
        int chanByte = 0;
        if (!project_.io.Resolve(true, static_cast<int>(firstImgByte + i), &slave, &chanByte))
            return false;   // 这一格没绑通道：灌不进去，让调用侧如实报
        auto it = virtCh_.find(slave);
        if (it == virtCh_.end()) return false;
        VirtualChannels& ch = it->second;
        if (bitAccess) {
            ch.SetInputBit(static_cast<size_t>(chanByte) * 8 + (d.bit % 8), value != 0);
        } else {
            const unsigned char byteVal =
                static_cast<unsigned char>((static_cast<unsigned long long>(value) >> (8 * i)) & 0xFFu);
            for (int b = 0; b < 8; ++b)
                ch.SetInputBit(static_cast<size_t>(chanByte) * 8 + b, (byteVal & (1u << b)) != 0);
        }
    }
    return true;
}

// 通道表向某个从站要的字节超过它实际位数时如实告警。"配了 16 字节输入，EL1008
// 只有 8 位"是现场最常见的一类组态错，静默按 0 读会把排查引到程序里去。
// 位数只有主站运行后才问得到（未运行时 bridge 返回 0 = 不知道），故由
// StartEtherCat 末尾调用，不在装载期猜。
void RuntimeEngine::CheckIoMapBounds()
{
    if (ioMode_ != "ethercat" || !bridge_.Up()) return;

    std::vector<IoMapEntry> entries = project_.io.map;
    if (entries.empty()) {   // 空表 = 直线 1:1，两个方向都压在 0 号那一路
        entries.push_back(IoMapEntry{true, 0, 0, 0, project_.io.inputBytes});
        entries.push_back(IoMapEntry{false, 0, 0, 0, project_.io.outputBytes});
    }
    for (const auto& e : entries) {
        if (e.count <= 0) continue;
        auto it = ioSrc_.find(e.slave);
        if (it == ioSrc_.end()) continue;
        const size_t bits = e.input ? it->second->InputBits() : it->second->OutputBits();
        const size_t need = static_cast<size_t>(e.slaveByte + e.count) * 8;
        if (bits == 0) {
            Log("I/O: 从站 " + std::to_string(e.slave) + (e.input ? " 没有输入通道"
                                                                  : " 没有输出通道") +
                "（不是数字量从站？）—— 映射到它的映像字节读 0 / 写丢弃");
            continue;
        }
        if (need > bits) {
            Log("I/O 越界: 从站 " + std::to_string(e.slave) +
                (e.input ? " 输入" : " 输出") + " 表里要第 " + std::to_string(e.slaveByte) +
                ".." + std::to_string(e.slaveByte + e.count - 1) + " 字节（" +
                std::to_string(need) + " 位），该从站只有 " + std::to_string(bits) +
                " 位 —— 超出部分读 0 / 写丢弃");
        }
    }
}

// ---- 任务调度：把工程任务表变成真正的执行节拍 ----
// 修之前 tasks 段只影响"段的先后"，intervalUs/priority 谁都不读 —— 配了 10ms 慢任务
// 照样每微秒跑一遍，配置是摆设。这里起，任务表决定谁在什么时候跑。

long long RuntimeEngine::BasePeriodUs() const {
    const long long scan = EffectiveCycleUs();
    long long best = scan;
    if (taskScheduled_) {
        for (const auto& t : schedTasks_)
            if (t.intervalUs > 0 && t.intervalUs < best) best = t.intervalUs;
    }
    const long long res = best > 0 ? best : scan;
    return res < 100 ? 100 : res;  // 下限 100us，防止 cycleUs <= 0 退化为 100% CPU 忙等
}

void RuntimeEngine::BuildSchedule(const std::vector<std::string>& segmentPous) {
    schedTasks_.clear();
    taskScheduled_ = false;
    if (project_.tasks.empty()) return;   // 无任务表 = 每周期全跑（历史行为）

    std::map<std::string, int> segOf;      // PROGRAM 名 -> 执行段下标
    for (size_t i = 0; i < segmentPous.size(); ++i)
        segOf[segmentPous[i]] = static_cast<int>(i);

    for (const auto& tc : project_.tasks) {
        ScheduledTask st;
        st.name = tc.name.empty()
                      ? "Task" + std::to_string(schedTasks_.size() + 1)
                      : tc.name;
        st.intervalUs = tc.intervalUs > 0 ? tc.intervalUs : 0;
        st.priority = tc.priority;
        st.watchdogUs = tc.watchdogUs > 0 ? tc.watchdogUs : 0;
        st.type = tc.type;
        st.eventVar = tc.eventVar;
        st.watchdogEnable = tc.watchdogEnable;
        st.watchdogSensitivity = tc.watchdogSensitivity > 0 ? tc.watchdogSensitivity : 1;
        st.stopped = !tc.autoStart;
        // 事件任务没有触发变量 = 永远不激活。装载期已经在 LoadTasks 拦过一次，
        // 但 CONFIGURATION 派生的任务不走那条路，这里补一道（点名，不静默跳过）。
        if (st.type == ladderapp::TaskType::Event && st.eventVar.empty()) {
            Log("警告: 任务 " + st.name + " 是事件任务但没有触发变量，不会激活",
                kLogWarning, kDiagSystem, "task");
        }
        // 非周期任务没有"周期"概念：把 intervalUs 归零，免得监视页显示一个不存在的
        // 周期，也免得 BasePeriodUs 把一个自由运行任务当成"最快周期"。
        if (st.type != ladderapp::TaskType::Cyclic) st.intervalUs = 0;
        for (const auto& p : tc.pous) {
            auto it = segOf.find(p);
            if (it == segOf.end()) {
                Log("警告: 任务 " + st.name + " 里的 '" + p +
                        "' 不是可执行的 PROGRAM 段（不存在 / 不是 PROGRAM），该条分配忽略",
                    kLogWarning, kDiagSystem, "task");
                continue;
            }
            st.segIds.push_back(it->second);
        }
        if (st.segIds.empty()) {
            Log("警告: 任务 " + st.name + " 没有任何可执行段，不会激活", kLogWarning,
                kDiagSystem, "task");
            continue;
        }
        schedTasks_.push_back(std::move(st));
    }
    if (schedTasks_.empty()) {
        // 任务表写了、却一条都排不出来（段名打错 / 任务里没有可执行的 PROGRAM）：
        // 不能回退成"整段全跑"—— 那等于用旧行为盖住一份看起来生效、实际有错的
        // 配置，机器照样动，但没人说得清它是按哪张表在动。如实"什么都不执行"，
        // 错误在装载期就摆到诊断里。
        taskScheduled_ = true;
        Log("错误: 任务表里没有任何可执行的任务，程序不会执行（检查任务里的 PROGRAM 名与分配）",
            kLogError, kDiagSystem, "task");
        return;
    }
    taskScheduled_ = true;

    // 没排进任何任务的 PROGRAM 不再执行 —— 这是配置的语义（谁跑由任务表说了算），
    // 但"配了却不跑"必须点名：悄悄全跑等于把旧行为盖在一个看起来生效的配置下面。
    std::vector<std::string> orphan;
    for (size_t i = 0; i < segmentPous.size(); ++i) {
        const int seg = static_cast<int>(i);
        bool used = false;
        for (const auto& t : schedTasks_)
            if (std::find(t.segIds.begin(), t.segIds.end(), seg) != t.segIds.end()) {
                used = true;
                break;
            }
        if (!used) orphan.push_back(segmentPous[i]);
    }
    if (!orphan.empty()) {
        std::string s;
        for (const auto& n : orphan) s += " " + n;
        Log("警告: 以下 PROGRAM 未分配给任何任务，不会执行:" + s, kLogWarning,
            kDiagSystem, "task");
    }
    std::string detail;
    for (const auto& t : schedTasks_)
        detail += " " + t.name + "(interval=" + std::to_string(t.intervalUs) +
                  "us,prio=" + std::to_string(t.priority) +
                  ",watchdog=" + std::to_string(t.WatchdogLimit()) +
                  "us,segs=" + std::to_string(t.segIds.size()) + ")";
    Log("任务调度启用:" + detail);
    if (BasePeriodUs() != EffectiveCycleUs())
        Log("基周期取最快任务周期 " + std::to_string(BasePeriodUs()) + "μs（工程扫描周期 " +
            std::to_string(EffectiveCycleUs()) + "μs）");
}

bool AccountActivation(ScheduledTask& t, long long usedUs,
                         long long basePeriodUs) {
    if (t.activations == 0 || usedUs < t.minUs) t.minUs = usedUs;
    ++t.activations;
    t.lastUs = usedUs;
    if (usedUs > t.maxUs) t.maxUs = usedUs;
    // 看门狗关掉 = 只记耗时、不判超时（对侧 Task 配置的 Enable 勾选框）。
    // 耗时统计照旧，否则关掉看门狗就看不到"这一拍跑了多久"了。
    if (!t.watchdogEnable) return false;
    long long limit = t.WatchdogLimit();
    if (limit <= 0) limit = basePeriodUs > 0 ? 2 * basePeriodUs : 0;
    if (limit <= 0 || usedUs <= limit) {
        t.watchdogHits = 0;   // 灵敏度数的是**连续**超时，没超就清零
        return false;
    }
    ++t.overruns;
    ++t.watchdogHits;
    const int need = t.watchdogSensitivity > 0 ? t.watchdogSensitivity : 1;
    if (t.watchdogHits < need) return false;
    t.inError = true;
    return true;
}

bool RuntimeEngine::TaskFaulted() const {
    // 读镜像而不是 schedTasks_：后者由扫描线程改，UI/控制台读它就是竞争
    return errBits_.load(std::memory_order_relaxed) != 0;
}

int RuntimeEngine::TaskIndexByName(const std::string& name) const {
    for (size_t i = 0; i < schedTasks_.size(); ++i) {
        std::string a, b;
        for (unsigned char ch : schedTasks_[i].name)
            a += static_cast<char>(std::toupper(ch));
        for (unsigned char ch : name) b += static_cast<char>(std::toupper(ch));
        if (a == b) return static_cast<int>(i);
    }
    return -1;
}

bool RuntimeEngine::StopTask(const std::string& name) {
    const int i = TaskIndexByName(name);
    if (i < 0) return false;
    reqStop_.fetch_or(1ULL << i);
    return true;
}

bool RuntimeEngine::StartTask(const std::string& name) {
    const int i = TaskIndexByName(name);
    if (i < 0) return false;
    reqStart_.fetch_or(1ULL << i);
    return true;
}

bool RuntimeEngine::ResetTask(const std::string& name) {
    const int i = TaskIndexByName(name);
    if (i < 0) return false;
    reqReset_.fetch_or(1ULL << i);
    return true;
}

void RuntimeEngine::ApplyTaskRequests() {
    const uint64_t stop = reqStop_.exchange(0), start = reqStart_.exchange(0),
                   reset = reqReset_.exchange(0);
    if (stop | start | reset) {
        for (size_t i = 0; i < schedTasks_.size(); ++i) {
            const uint64_t bit = 1ULL << i;
            ScheduledTask& t = schedTasks_[i];
            if ((stop & bit) && !t.stopped) {
                t.stopped = true;
                Log("任务 " + t.name + " 停止：当前激活跑完后不再激活（t.STOP()）");
            }
            if ((stop & bit) && t.pending) t.pending = false;   // 停止撤掉未消费的触发
            if ((start & bit) && t.stopped) {
                t.stopped = false;
                Log("任务 " + t.name + " 启动（t.START()）");
            }
            // 外部事件任务的 START = 触发一次（不管是否在跑，攒到下一次激活；不加
            // 日志 —— 周期任务里每拍都 START 的话会刷爆日志，状态行里看 pending 即可）。
            // Event 任务只认变量上升沿，不响应 START：那是它的触发源，不是服务调用。
            if ((start & bit) && t.type == ladderapp::TaskType::ExternalEvent)
                t.pending = true;
            if ((reset & bit) && t.inError) {
                t.inError = false;
                t.watchdogHits = 0;
                Log("任务 " + t.name + " 复位：清除 ERROR 状态（t.RESET()；"
                    "任务变量的初值不动，那要等每实例作用域）");
            }
            if ((reset & bit) && t.pending) t.pending = false;  // 复位连未消费的触发一起撤
        }
    }
    // 显示镜像每拍重算：读侧（控制台/状态栏）只看这两个原子量
    uint64_t e = 0, s = 0;
    for (size_t i = 0; i < schedTasks_.size(); ++i) {
        if (schedTasks_[i].inError) e |= 1ULL << i;
        if (schedTasks_[i].stopped) s |= 1ULL << i;
    }
    errBits_.store(e, std::memory_order_relaxed);
    stopBits_.store(s, std::memory_order_relaxed);
}

// 任务状态词：ERROR/STOPPED 优先，其次触发型任务的 PENDING/IDLE，其余 RUNNING。
// TaskStatusText 与 TaskStatsSnapshot 共用一份，免得两处各写一遍条件链后分叉
//（"控制台说 RUNNING、设备页说 IDLE"是最难查的一类不一致）。
static const char* TaskStateName(const ScheduledTask& t, bool err, bool stop) {
    if (err) return "ERROR";
    if (stop) return "STOPPED";
    const bool trig = t.type != ladderapp::TaskType::Cyclic &&
                      t.type != ladderapp::TaskType::Freewheeling;
    if (trig) return t.pending ? "PENDING" : "IDLE";
    return "RUNNING";
}

std::string RuntimeEngine::TaskStatusText() const {
    // 在线修改在锁内换 schedTasks_（BuildSchedule 的产物整表替换），控制台这个只读
    // 入口因此也要拿同一把锁 —— 否则换表瞬间这里可能读到半张表。
    std::lock_guard<std::mutex> lk(varsMtx_);
    if (schedTasks_.empty()) return "任务: 无任务表（每周期全段执行）";
    const uint64_t e = errBits_.load(std::memory_order_relaxed);
    const uint64_t s = stopBits_.load(std::memory_order_relaxed);
    std::string out = "任务（基周期 " + std::to_string(BasePeriodUs()) + " μs）:";
    for (size_t i = 0; i < schedTasks_.size(); ++i) {
        const ScheduledTask& t = schedTasks_[i];
        const char* st = TaskStateName(t, (e & (1ULL << i)) != 0, (s & (1ULL << i)) != 0);
        std::string period = "single-shot";
        if (t.type == ladderapp::TaskType::Cyclic)
            period = std::to_string(t.intervalUs) + "us";
        else if (t.type == ladderapp::TaskType::Freewheeling)
            period = "freewheeling";
        out += " " + t.name + "[" + st + "] interval=" + period +
               " prio=" + std::to_string(t.priority) +
               " watchdog=" + std::to_string(t.WatchdogLimit()) +
               " last=" + std::to_string(t.lastUs) + "us max=" + std::to_string(t.maxUs) +
               "us segs=" + std::to_string(t.segIds.size());
    }
    return out;
}

std::vector<TaskStats> RuntimeEngine::TaskStatsSnapshot() const {
    std::lock_guard<std::mutex> lk(varsMtx_);
    std::vector<TaskStats> out;
    out.reserve(schedTasks_.size());
    const uint64_t e = errBits_.load(std::memory_order_relaxed);
    const uint64_t s = stopBits_.load(std::memory_order_relaxed);
    for (size_t i = 0; i < schedTasks_.size(); ++i) {
        const ScheduledTask& t = schedTasks_[i];
        TaskStats st;
        st.name = t.name;
        st.type = ladderapp::TaskTypeName(t.type);
        st.state = TaskStateName(t, (e & (1ULL << i)) != 0, (s & (1ULL << i)) != 0);
        st.intervalUs = t.intervalUs;
        st.priority = t.priority;
        st.watchdogUs = t.WatchdogLimit();
        st.watchdogEnable = t.watchdogEnable;
        st.watchdogSensitivity = t.watchdogSensitivity;
        st.lastUs = t.lastUs;
        st.minUs = t.minUs;
        st.maxUs = t.maxUs;
        st.lastIntervalUs = t.lastIntervalUs;
        st.avgIntervalUs = t.sumIntervalCount > 0 ? t.sumIntervalUs / t.sumIntervalCount : 0;
        st.maxJitterUs = t.maxJitterUs;
        st.activations = t.activations;
        st.overruns = t.overruns;
        st.segs = t.segIds.size();
        out.push_back(std::move(st));
    }
    return out;
}

std::vector<std::size_t> RuntimeEngine::TakeDueTasks(long long nowUs) {
    // 先落地 STOP/START/RESET 的请求再决定谁跑：放在这里而不是周期开头，是为了
    // "停过的任务下一拍就不在名单上"这个结论对控制台/单测也成立（它们不起扫描线程）。
    ApplyTaskRequests();
    // 状态任务：应用状态**切到** RUN 的那一拍攒一次触发（每次进入 RUN 只触发一次，
    // 停在 RUN 里不重复触发）。与 CODESYS 的 Status 任务同形：初始化逻辑靠它跑一次。
    const RunState rs = state_.load(std::memory_order_relaxed);
    if (rs == RunState::Running && lastSeenState_ != RunState::Running) {
        for (auto& t : schedTasks_)
            if (t.type == ladderapp::TaskType::Status) t.pending = true;
    }
    lastSeenState_ = rs;
    // 事件任务：每个基周期采一次触发变量的上升沿（放在这里而不是激活后，是因为
    // 触发源可能由别的任务改写 —— 同一基周期内先写后判，边沿不会丢）。
    PollEventTasks();

    std::vector<std::size_t> due;
    for (size_t i = 0; i < schedTasks_.size(); ++i) {
        const ScheduledTask& t = schedTasks_[i];
        if (t.inError || t.stopped) continue;
        switch (t.type) {
            case ladderapp::TaskType::Cyclic:
                if (t.nextDueUs > nowUs) continue;
                break;
            case ladderapp::TaskType::Freewheeling:
                break;   // 每基周期都跑（排在所有到期任务之后，见下面的排序）
            case ladderapp::TaskType::Event:
            case ladderapp::TaskType::ExternalEvent:
            case ladderapp::TaskType::Status:
                if (!t.pending) continue;   // 触发型任务不看时钟，只看攒下的触发
                break;
        }
        due.push_back(i);
    }
    if (due.empty()) return due;   // 这一拍没有任务到期（基周期比所有任务周期都快）

    // 同一拍里多个任务到期：优先级大的先跑，同优先级按声明序。单线程协作式调度，
    // 没有真抢占 —— 优先级只决定"谁先算"；看门狗是事后判（见 AccountActivation），
    // 超时的那个任务从下一拍起不再激活。
    // 自由运行任务**恒排最后**：它的语义是"把空闲时间用掉"，抢在周期任务前面跑
    // 就等于给周期任务加了抖动（对侧也是这个次序）。
    std::sort(due.begin(), due.end(), [this](size_t a, size_t b) {
        const ScheduledTask& x = schedTasks_[a];
        const ScheduledTask& y = schedTasks_[b];
        const bool xf = x.type == ladderapp::TaskType::Freewheeling;
        const bool yf = y.type == ladderapp::TaskType::Freewheeling;
        if (xf != yf) return !xf;
        if (x.priority != y.priority) return x.priority > y.priority;
        return a < b;
    });
    for (size_t i : due) {
        ScheduledTask& t = schedTasks_[i];
        if (t.type == ladderapp::TaskType::Freewheeling) continue;   // 不推进到期时刻
        if (t.type != ladderapp::TaskType::Cyclic) {
            t.pending = false;   // 触发随"被选中"消费（同周期任务在这里推进 nextDueUs）
            continue;
        }
        const long long iv = t.intervalUs > 0 ? t.intervalUs : BasePeriodUs();
        t.nextDueUs += iv;
        // 落后就重置基准、不补跑：把上一拍漏算的输出补出来，比丢一拍更危险
        if (t.nextDueUs <= nowUs) t.nextDueUs = nowUs + iv;
    }
    return due;
}

void RuntimeEngine::PollEventTasks() {
    for (auto& t : schedTasks_) {
        if (t.type != ladderapp::TaskType::Event) continue;
        if (t.eventVar.empty()) continue;   // 装载期已告警过
        if (!interp_.KnownVar(t.eventVar)) {
            // 变量不存在 = 永远等不到边沿。点名一次（每基周期都报会刷爆日志），
            // 而不是静默把任务挂死在那儿。
            if (!t.eventWarned) {
                t.eventWarned = true;
                Log("警告: 任务 " + t.name + " 的事件变量 '" + t.eventVar +
                        "' 不存在，该任务不会激活",
                    kLogWarning, kDiagSystem, "task");
            }
            t.eventArmed = false;
            continue;
        }
        // 整数视图判电平：BOOL 的非零即真（与解释器的位变量语义一致）。
        const bool level = interp_.GetVar(t.eventVar) != 0;
        if (level && !t.eventArmed) t.pending = true;   // 上升沿
        t.eventArmed = level;
    }
}

void RuntimeEngine::RunScheduledCycle(long long nowUs) {
    watchdogTrippedInCycle_ = false;
    for (size_t idx : TakeDueTasks(nowUs)) {
        ScheduledTask& t = schedTasks_[idx];
        // 实际周期与抖动：只有周期任务才有"应该多久跑一次"这个基准，触发型任务的
        // 间隔取决于事件何时来，记了也没有意义。第一次激活没有间隔可比，只记起点。
        if (t.type == ladderapp::TaskType::Cyclic) {
            if (t.lastStartUs > 0 && nowUs > t.lastStartUs) {
                const long long iv = nowUs - t.lastStartUs;
                t.lastIntervalUs = iv;
                t.sumIntervalUs += iv;
                ++t.sumIntervalCount;
                const long long want = t.intervalUs > 0 ? t.intervalUs : BasePeriodUs();
                const long long jit = iv > want ? iv - want : want - iv;
                if (jit > t.maxJitterUs) t.maxJitterUs = jit;
            }
            t.lastStartUs = nowUs;
        }
        const auto t0 = std::chrono::steady_clock::now();
        ActivateTask(t.segIds);
        // 断点闸门：本任务命中断点后跳过未完成任务的 Trace 采样与看门狗记账，立即退出交由 DoScanCycle 处理
        if (interp_.Paused()) break;
        // Task-bound Trace sampling: right after this task finished, while the values are
        // still the ones it produced (later tasks in the same cycle have not run yet).
        // The tick is this task's activation count, so a slow task is sampled at its own
        // rate instead of being recorded as N identical points of one base cycle.
        if (!traces_.empty()) {
            ++t.taskCycle;
            SampleTracesForTaskLocked(static_cast<int>(idx), t.taskCycle, nowUs);
        }
        const long long usedUs = std::chrono::duration_cast<std::chrono::microseconds>(
                                     std::chrono::steady_clock::now() - t0).count();
        // 看门狗：超过线就累计一次，连续超时达到灵敏度才转入 ERROR 并点名。
        // 旧行为只是限频告警、任务照样每拍跑，等于把"这一拍已经算不完了"这件事
        // 只写在日志里。
        if (AccountActivation(t, usedUs, BasePeriodUs())) {
            Log("任务 " + t.name + " 连续 " + std::to_string(t.watchdogHits) +
                " 次激活耗时超过看门狗 " + std::to_string(t.WatchdogLimit()) +
                "μs（最近一次 " + std::to_string(usedUs) +
                "μs）→ 转入 ERROR，后续不再激活（重新装载工程才复位）",
                kLogError, kDiagSystem, "watchdog");
            // 安全联动：丢弃本拍已累积的伺服动作、清零 %Q 安全输出映像并阻止本拍后续任务与输出推送
            (void)interp_.TakeActions();
            watchdogTrippedInCycle_ = true;
            const std::size_t qSize = interp_.ImageSize(DirectArea::Output);
            if (qSize > 0) {
                std::vector<unsigned char> zeros(qSize, 0);
                interp_.LoadImage(DirectArea::Output, zeros.data(), zeros.size());
                interp_.FlushOutputs();
            }
            if (scanStarted_.load(std::memory_order_acquire)) {
                stopAxesPending_.store(true, std::memory_order_release);
            }
            break;
        }
    }
}

// ---- IR 原生执行（irnative）----

bool RuntimeEngine::TryBuildNative(const std::vector<std::vector<IrOp>>& segments) {
    // **默认关闭**，要试用请设 LADDERAPP_IRNATIVE=1。
    //
    // 为什么默认不开：收益在执行期，代价在装载期，而且**收益比直觉小得多**。
    // 实测（全指令集样例 basic_instr：11 段、8965 个 Op、186 拍；两种形态用
    // 同一口径计时 —— 都包住整个周期派发，见 [执行统计]）：
    //     解释器        执行 ≈ 76~136ms（本机噪声大，取多次最小值 76ms）
    //     机器码(-O0)   执行 ≈ 50~83ms（其中桥回调 9~15ms）
    //     装载期编译      ≈ 4.4~8.4s（生成 15714 个原生 Op / 697 个桥区间）
    // 即执行快约 1.5 倍，而整进程**反而慢**（多付编译 + 装载/卸载）。
    // 所以：短跑不划算，控制周期以小时计的生产机才回本；开发期反复改程序时
    // 这笔账是反的 —— 默认关闭、一键开启，让人按工况自己决定。
    // 倍率上不去的主因是仍有 26.6% 的桥流量（OP_ELEM_* 一族：元素名要运行期
    // 拼出来，静态定不了槽号）。详见 irnative 的桥内 Op 分布统计。
    // 功能本身完整可用：语义等价已由 45 个逐 Op 对照用例 + e2e 自检确认。
    const char* env = std::getenv("LADDERAPP_IRNATIVE");
    if (env == nullptr || std::string(env) != "1") {
        Log("IR 原生执行：未启用（默认关闭；设 LADDERAPP_IRNATIVE=1 试用）");
        return false;
    }
    ladderapp::native::NativeBuildOptions opt;
    // 优化级别默认取 0——**不是**因为代码质量无所谓，而是实测高优化档在编译
    // 与执行上同时更差。同一份生成的 C（2.6MB / 5 万行 / 16411 个标签）：
    //     -O0  3.3s    -O1  13.6s    -O2  21.9s    -Os  47.4s
    // 原因是生成的段函数有上万条语句与分支，gcc 对它的优化是超线性的，而展开
    // 内联之后 I-cache 装不下——多花的十几秒同时买到更慢的代码。
    // 要换档用 LADDERAPP_IRNATIVE_OPT=1/2/3（可用来排查"是不是优化引起的差异"）。
    opt.optLevel = 0;
    if (const char* o = std::getenv("LADDERAPP_IRNATIVE_OPT")) {
        const int v = std::atoi(o);
        if (v >= 0 && v <= 3) opt.optLevel = v;
    }
    // 保留生成的 .c 与动态库不删（诊断生成代码时用）。
    // 必须把路径写进日志：留下产物却不说放在哪，等于没留。
    if (const char* k = std::getenv("LADDERAPP_IRNATIVE_KEEP")) {
        if (std::string(k) == "1") opt.keepArtifacts = true;
    }
    // 传 interp_ 进去：生成代码里的槽号取自它的槽表，机器码寻址的就是它
    // 真正持有的那块内存 —— 这是"直连"成立的前提，也是为什么同一个
    // RuntimeEngine 只能有这一个解释器实例。
    {
        std::lock_guard<std::mutex> lk(observerMtx_);
        if (!nativeIncludeDirs_.empty()) opt.includeDirs = nativeIncludeDirs_;
    }
    const ladderapp::native::NativeBuildReport rep = native_.Build(interp_, segments, opt);
    if (rep.ok) {
        Log("IR 原生执行：段 " + std::to_string(rep.nativeSegments) + "/" +
            std::to_string(rep.totalSegments) + " 走机器码（原生 Op " +
            std::to_string(rep.nativeOps) + "，桥接 Op " + std::to_string(rep.bridgeOps) + "，桥区间 " +
            std::to_string(rep.bridgeRanges) + "）");
        Log("  编译器 " + rep.toolchainDesc + "；代码生成 " +
            std::to_string(static_cast<int>(rep.codegenMs)) + "ms，编译 " +
            std::to_string(static_cast<int>(rep.compileMs)) + "ms，装载 " +
            std::to_string(static_cast<int>(rep.loadMs)) + "ms");
        for (const std::string& n : rep.notes) Log("  · " + n);
        if (opt.keepArtifacts)
            Log("  生成物已保留：" + rep.sourcePath + "\n            " + rep.libPath);
        return true;
    }
    // 不是错误路径：没有 C 编译器是完全正常的一种运行形态（量产机上很常见）。
    // 但必须把原因写进日志 —— 否则"这台机器为什么没加速"会变成要翻源码才能
    // 回答的问题。stage 指名哪一步失败，error 是编译器原文（含行列号）。
    Log("IR 原生执行不可用（阶段 " + rep.stage + "），本工程使用解释器：" + rep.error);
    return false;
}

void RuntimeEngine::ActivateTask(const std::vector<int>& segIds) {
    const auto t0 = std::chrono::steady_clock::now();
    if (nativeReady_) {
        native_.RunActivation(interp_, segIds);
    } else {
        interp_.RunActivation(segIds);
    }
    execMs_ += std::chrono::duration<double, std::milli>(
                   std::chrono::steady_clock::now() - t0)
                   .count();
    ++execRuns_;
    execSegRuns_ += static_cast<long long>(segIds.size());
}

void RuntimeEngine::RunFullCycle() {
    // 计时包住整个 RunOneCycle（含 CycleStart 的映像刷新与 FlushOutputs）——
    // 两条执行形态走的是同一个函数名、同一个调用点，所以这两个数可以直接相减。
    const auto t0 = std::chrono::steady_clock::now();
    if (nativeReady_) {
        native_.RunOneCycle(interp_);
    } else {
        interp_.RunOneCycle();
    }
    execMs_ += std::chrono::duration<double, std::milli>(
                   std::chrono::steady_clock::now() - t0)
                   .count();
    ++execRuns_;
    execSegRuns_ += static_cast<long long>(interp_.SegmentCount());
}

std::string WallClockText() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmv{};
    localtime_s(&tmv, &t);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now.time_since_epoch()).count() % 1000;
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d.%03d",
                  tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour,
                  tmv.tm_min, tmv.tm_sec, static_cast<int>(ms));
    return buf;
}

void RuntimeEngine::EnsureLogThreadLocked() {
    if (logIoStarted_) return;
    logIoStarted_ = true;
    logIoStop_ = false;
    logIoThread_ = std::thread(&RuntimeEngine::LogWorkerLoop, this);
}

void RuntimeEngine::StopLogThread() {
    {
        std::lock_guard<std::mutex> lk(logIoMtx_);
        logIoStop_ = true;
        if (!logIoStarted_) return;
    }
    logIoCv_.notify_all();
    if (logIoThread_.joinable()) logIoThread_.join();
    {
        std::lock_guard<std::mutex> lk(logIoMtx_);
        logIoStarted_ = false;
    }
}

void RuntimeEngine::LogWorkerLoop() {
#ifdef _WIN32
    ::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    for (;;) {
        std::deque<LogIoItem> batch;
        {
            std::unique_lock<std::mutex> lk(logIoMtx_);
            logIoCv_.wait(lk, [this] { return logIoStop_ || !logIoQueue_.empty(); });
            if (logIoStop_ && logIoQueue_.empty()) return;
            batch.swap(logIoQueue_);
        }
        bool anyFile = false;
        for (const auto& item : batch) {
            std::printf("%s\n", item.line.c_str());
            if (item.writeFile) anyFile = true;
        }
        std::fflush(stdout);
        if (anyFile) {
            std::lock_guard<std::mutex> lk(logMtx_);
            if (logFileCfg_.enabled) {
                for (const auto& item : batch) {
                    if (item.writeFile) WriteLogFileLineLocked(item.line);
                }
            }
        }
    }
}

void RuntimeEngine::Log(const std::string& msg, int level, int category,
                        const std::string& source) {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmv{};
    localtime_s(&tmv, &t);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  now.time_since_epoch()).count() % 1000;
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "[%02d:%02d:%02d.%03d]", tmv.tm_hour,
                  tmv.tm_min, tmv.tm_sec, static_cast<int>(ms));
    std::string line;
    LogEntry entryCopy;
    LogObserver logObs;
    bool writeFile = false;
    {
        std::lock_guard<std::mutex> lk(observerMtx_);
        logObs = logObserver_;
    }
    {
        std::lock_guard<std::mutex> lk(logMtx_);
        // 环形缓冲：上位机 GetLog 服务读取（保持最近 logCapacity_ 条，容量可配）。
        if (logRing_.size() >= logCapacity_) logRing_.pop_front();
        LogEntry e;
        e.seq = ++logSeq_;
        e.uptimeMs = static_cast<long long>(UptimeMs());
        e.stamp = stamp;
        e.wallClock = WallClockText();
        e.level = level;
        e.category = category;
        e.source = source.empty() ? std::string("runtime") : source;
        e.text = msg;
        line = e.Render();
        if (logObs) entryCopy = e;
        logRing_.push_back(std::move(e));
        writeFile = logFileCfg_.enabled;
    }
    if (logObs) logObs(entryCopy);
    // 扫描线程运行期间轻锁入队，由后台线程异步输出 stdout 与落盘，避免扫描热路径同步 fflush；
    // 非实时扫描态（启动前、单测或退机后）直接同步写出，确保日志立即落盘可观测。
    if (scanStarted_ && !quit_.load(std::memory_order_acquire)) {
        std::lock_guard<std::mutex> lk(logIoMtx_);
        if (!logIoStop_) {
            logIoQueue_.push_back(LogIoItem{std::move(line), writeFile});
            EnsureLogThreadLocked();
            logIoCv_.notify_one();
            return;
        }
    }
    // 退机后兜底直出
    std::printf("%s\n", line.c_str());
    std::fflush(stdout);
    if (writeFile) {
        std::lock_guard<std::mutex> lk(logMtx_);
        if (logFileCfg_.enabled) WriteLogFileLineLocked(line);
    }
}

bool RuntimeEngine::OpenLogFileLocked() {
    namespace fs = std::filesystem;
    const fs::path dir = logFileCfg_.dir.empty() ? fs::path(".") : fs::path(logFileCfg_.dir);
    std::error_code ec;
    if (!logFileCfg_.dir.empty()) {
        fs::create_directories(dir, ec);
        if (ec) return false;
        // 必须自己确认目录真的在：盘符不存在时 create_directories 可能不置错，
        // 而把那种路径喂给 ofstream::open，Debug CRT 按"非法参数"直接 abort ——
        // 一个写不了的日志目录不该有能力让设备当场退出。
        if (!fs::is_directory(dir, ec) || ec) return false;
    }
    logFilePath_ = (dir / (logFileCfg_.prefix + ".log")).string();
    logFile_.close();
    // 追加打开：进程重启不该抹掉上一段历史，"丢旧"是轮转的活
    logFile_.open(logFilePath_, std::ios::app | std::ios::out);
    if (!logFile_.is_open()) return false;
    const long long sz = static_cast<long long>(fs::file_size(logFilePath_, ec));
    logFileBytes_ = ec ? 0 : sz;
    return true;
}

void RuntimeEngine::RotateLogFileLocked() {
    namespace fs = std::filesystem;
    logFile_.close();
    const std::string base = logFilePath_;
    // maxFiles 含正在写的这一份：keep=3 就是 base / base.1 / base.2；上限 100 防循环锁死
    unsigned keep = logFileCfg_.maxFiles == 0u ? 1u : logFileCfg_.maxFiles;
    if (keep > 100u) keep = 100u;
    std::error_code ec;
    fs::remove(fs::path(base + "." + std::to_string(keep - 1)), ec);
    for (unsigned i = keep - 1; i >= 2; --i)
        fs::rename(base + "." + std::to_string(i - 1),
                   base + "." + std::to_string(i), ec);
    if (keep >= 2)
        fs::rename(base, fs::path(base + ".1"), ec);
    else
        fs::remove(fs::path(base), ec);
    logFile_.open(base, std::ios::trunc | std::ios::out);
    logFileBytes_ = 0;
}

void RuntimeEngine::WriteLogFileLineLocked(const std::string& line) {
    if (!logFile_.is_open() && !OpenLogFileLocked()) {
        // 打不开就自我关闭，不再每写一条重试一次（扫描线程持着 logMtx_，
        // 每次都去 stat 一个建不出来的目录是白给的周期抖动）。
        // 常见的失败原因（目录不可写）已经在 SetLogFileConfig 里点过一次名。
        logFileCfg_.enabled = false;
        return;
    }
    logFile_ << line << "\n";
    logFile_.flush();
    logFileBytes_ += static_cast<long long>(line.size() + 1);
    if (logFileCfg_.maxSizeKb > 0u &&
        logFileBytes_ >= static_cast<long long>(logFileCfg_.maxSizeKb) * 1024)
        RotateLogFileLocked();
}

void RuntimeEngine::SetLogFileConfig(const LogFileConfig& cfg) {
    std::string opened;
    bool failed = false;
    {
        std::lock_guard<std::mutex> lk(logMtx_);
        // 没变就别重开文件、别再点一次名：ApplySettingsToEngine 在每次
        // SetSettings（哪怕改的是别的项）都会调到这里。
        if (cfg.enabled == logFileCfg_.enabled && cfg.dir == logFileCfg_.dir &&
            cfg.prefix == logFileCfg_.prefix && cfg.maxSizeKb == logFileCfg_.maxSizeKb &&
            cfg.maxFiles == logFileCfg_.maxFiles)
            return;
        logFileCfg_ = cfg;
        logFile_.close();
        logFileBytes_ = 0;
        logFilePath_.clear();
        if (cfg.enabled) {
            if (OpenLogFileLocked())
                opened = logFilePath_;
            else
                failed = true;
        }
    }
    // 点名必须在锁外：Log() 自己就要拿 logMtx_
    if (failed)
        Log("日志落盘打不开（目录：" + (cfg.dir.empty() ? "当前工作目录" : cfg.dir) +
                "），只走内存环形缓冲",
            kLogWarning, kDiagSystem, "logfile");
    else if (!opened.empty())
        Log("日志落盘已开启：" + opened + "（单文件上限 " +
                std::to_string(cfg.maxSizeKb) + "KB，保留 " +
                std::to_string(cfg.maxFiles) + " 份）",
            kLogInfo, kDiagSystem, "logfile");
}

void RuntimeEngine::LogScanOverrun(long long elapsedUs, long long periodUs) {
    auto now = std::chrono::steady_clock::now();
    if (now - lastOverrunLog_ < std::chrono::seconds(1)) return;  // 限频 1s
    lastOverrunLog_ = now;
    Log("警告: 扫描执行耗时 " + std::to_string(elapsedUs) + "us 超过周期 " +
            std::to_string(periodUs) + "us 的 2 倍",
        kLogWarning, kDiagSystem, "scan");
}

IlContext RuntimeEngine::BuildIlContext(const PouDoc* pou, const StTypeTable& types,
                                        const std::vector<StPouSignature>& catalog,
                                        const std::vector<std::string>& extraNames) const {
    IlContext ictx;
    std::set<std::string> have;
    auto lowerName = [](const std::string& t) {
        std::string r;
        r.reserve(t.size());
        for (char c : t)
            r += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return r;
    };
    if (pou != nullptr) {
        for (const auto& v : pou->vars) {
            ictx.decls.push_back(IlVarDecl{v.name, v.type});
            have.insert(lowerName(v.name));
        }
    }
    for (const auto& [n, t] : VisibleVarDecls(project_)) {
        if (!have.insert(lowerName(n)).second) continue;
        ictx.externals.push_back(IlVarDecl{n, t});
    }
    for (const auto& n : extraNames) {   // 只有名字、没有类型的那批
        if (n.empty() || !have.insert(lowerName(n)).second) continue;
        ictx.externals.push_back(IlVarDecl{n, ""});
    }
    ictx.types = &types;
    ictx.catalog = &catalog;
    return ictx;
}

namespace {

// 变量声明的段别归一：编辑器声明表写 "INPUT"/"VAR_INPUT" 两种形态都收（ST 声明表
// 用完整关键字），输出统一为 INPUT / OUTPUT / IN_OUT / VAR / TEMP / EXTERNAL / GLOBAL。
std::string VarClsOf(const std::string& cls) {
    std::string s;
    s.reserve(cls.size());
    for (char c : cls) s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const std::string kVar = "VAR";
    if (s.rfind(kVar, 0) == 0 && s.size() > kVar.size() && s[kVar.size()] == '_')
        s = s.substr(kVar.size() + 1);
    return s;
}

// 非 ST 的 FB/FUNCTION 的调用签名：接口只读变量表，不需要编译。
// 与 stengine 的 SignatureOf 同形（catalog 里两种 POU 混放，调用点不分来源）。
// FUNCTION 的返回值变量 = POU 名（IEC 惯例，与 ST 侧一致）；变量表里没有同名变量
// 时按 VOID 处理（retVar 空）—— 不凭空造一个槽。
StPouSignature SignatureOfPouDoc(const PouDoc& pou) {
    StPouSignature sig;
    sig.name = pou.name;
    const bool isFunc = pou.kind == PouKind::Function;
    // INTERFACE 正常走不到这里（它的语言固定为 ST，签名由 stengine 编译产出）。映射
    // 仍写全：漏掉它就会静默落成 FunctionBlock —— 那正是"接口被当成 FB 调用"的入口。
    sig.kind = pou.kind == PouKind::Interface ? StPouKind::Interface
             : isFunc                         ? StPouKind::Function
                                              : StPouKind::FunctionBlock;
    // FUNCTION 的返回值变量 = 与 POU 同名的那个变量（IEC 惯例）。它只当返回值用：
    // 再进一次 outputs/varDecls 会让位置实参的元数多算一个（ST 侧调 Dbl(21) 会报
    // "缺少实参 Dbl"）—— 与 ST 函数一致：返回值写在 FUNCTION 头上，不在 VAR 段里。
    std::string retName;
    if (isFunc) {
        std::string low;
        for (char c : pou.name) low += static_cast<char>(std::tolower((unsigned char)c));
        for (const auto& v : pou.vars) {
            std::string vl;
            for (char c : v.name) vl += static_cast<char>(std::tolower((unsigned char)c));
            if (vl == low) { retName = v.name; sig.retVar = v.name; sig.retType = v.type; break; }
        }
    }
    for (const auto& v : pou.vars) {
        if (!retName.empty() && v.name == retName) continue;
        const std::string cls = VarClsOf(v.cls);
        StParamInfo p;
        p.name = v.name;
        p.type = v.type;
        if (cls == "INPUT")
            sig.inputs.push_back(p);
        else if (cls == "OUTPUT")
            sig.outputs.push_back(p);
        else if (cls == "IN_OUT")
            sig.inOuts.push_back(p);
        if (isFunc && (cls == "INPUT" || cls == "OUTPUT" || cls == "IN_OUT"))
            sig.varDecls.push_back(p);
    }
    return sig;
}

// 内联进段之前整理被调 FB/FUNCTION 体：
//  1) 体尾的 END_OF_PROGRAM(255) 剥掉：它是"段结束"标记，留在被内联的体里会把
//     调用方剩下的部分整段截断（解释器的 case 255 直接 `pc = n; return`）。各语言
//     的编译器（LD/IL/FBD/SFC）都以它收尾，只有 ST 的 FB/FUNCTION 体不带。
//  2) 体**内部**的 255（IL 的 RET/RETC/RETCN 就编成它）不能跟着剥 —— 以前一刀
//     全剥，"提前返回"静默消失、RET 之后的语句照跑。改写成 OP_JMP、目标=体长
//     （解释器坐标里就是"跳到体末"），StLink 内联时平移到本体的输出拷出位置，
//     语义与 ST 编译器生成的 RETURN 一致。
void PreparePouBodyForInline(std::vector<IrOp>* ops) {
    if (ops == nullptr) return;
    while (!ops->empty() && ops->back().op == ir::OP_END_OF_PROGRAM)
        ops->pop_back();
    for (IrOp& o : *ops) {
        if (o.op != ir::OP_END_OF_PROGRAM) continue;
        o.op = ir::OP_JMP;
        o.name1.clear();
        o.name2.clear();
        o.name3.clear();
        o.literal = IrValue(static_cast<long long>(ops->size()));
    }
}

} // namespace

int RuntimeEngine::LoadAndCompileText(const std::string& projectText,
                                        const std::string& includeDir,
                                        bool skipNetwork) {
    static std::atomic<std::uint64_t> s_textLoadSeq{0};
    std::string prevPath;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        prevPath = projectPath_;
    }
    const auto ticks = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch().count());
    const auto addrTag = reinterpret_cast<std::uintptr_t>(this);
    const std::filesystem::path tmpDir = std::filesystem::temp_directory_path();
    const std::filesystem::path tmpPath =
        tmpDir / ("ladderapp_sdk_load_" +
                  std::to_string(addrTag) + "_" +
                  std::to_string(ticks) + "_" +
                  std::to_string(s_textLoadSeq.fetch_add(1, std::memory_order_relaxed)) + ".ldproj");
    {
        std::ofstream f(tmpPath, std::ios::binary | std::ios::trunc);
        if (!f) return 1;
        f.write(projectText.data(), static_cast<std::streamsize>(projectText.size()));
        if (!f) {
            std::error_code ec;
            std::filesystem::remove(tmpPath, ec);
            return 1;
        }
    }
    const int rc = LoadAndCompile(tmpPath.string(), includeDir, skipNetwork);
    std::error_code ec;
    std::filesystem::remove(tmpPath, ec);
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        projectPath_ = (rc == 0) ? std::string() : prevPath;
    }
    return rc;
}

void RuntimeEngine::SetNativeIncludeDirs(std::vector<std::string> dirs) {
    std::lock_guard<std::mutex> lk(observerMtx_);
    nativeIncludeDirs_ = std::move(dirs);
}

void RuntimeEngine::SetLogObserver(LogObserver cb) {
    std::lock_guard<std::mutex> lk(observerMtx_);
    logObserver_ = std::move(cb);
}

void RuntimeEngine::SetDiagObserver(DiagObserver cb) {
    std::lock_guard<std::mutex> lk(observerMtx_);
    diagObserver_ = std::move(cb);
}

void RuntimeEngine::SetStateObserver(StateObserver cb) {
    std::lock_guard<std::mutex> lk(observerMtx_);
    stateObserver_ = std::move(cb);
}

int RuntimeEngine::LoadAndCompile(const std::string& path,
                                  const std::string& includeDir,
                                  bool skipNetwork) {
    // 按固定锁序 scanExecMtx_ -> varsMtx_ 串行化完整装载与扫描周期/外部快照读，防止热下载期间数据竞争与 UAF
    std::lock_guard<std::mutex> scanLk(scanExecMtx_);
    std::lock_guard<std::mutex> varsLk(varsMtx_);
    loaded_.store(false, std::memory_order_release);
    // 装载新工程先清空断点、强制表与旧工程非持久槽位/别名残留（保留 PERSISTENT 变量值）。
    interp_.ClearBreakpoints();
    debugBps_.clear();
    debugPaused_.store(false, std::memory_order_relaxed);
    if (const std::size_t n = interp_.ReleaseAllForces())
        Log("装载新工程：撤除强制 " + std::to_string(n) + " 处");
    interp_.ResetForNewProject();
    projectPath_ = path;
    varTypes_.clear();  // 变量类型表随工程重建（见 RuntimeEngine::VarTypes）
    types_ = StTypeTable{};   // 工程 TYPE 表同理（OPC UA 展开结构体符号要用它）
    exportTypesDirty_ = true;  // 导出集是它的派生视图，跟着作废
    fbVarTypes_.clear();
    // 登记一条变量类型（先登记者为准）：ST/声明表先于 LD 符号引用，IO 位与
    // 轴状态变量在装载末尾以工程配置为准补登。重名已在下方跨 POU 重名检查拦截，
    // 这里的覆盖顺序只是防御性语义。
    auto setType = [this](const std::string& n, const std::string& t) {
        if (n.empty()) return;
        varTypes_.emplace(n, NormIecType(t));
    };
    std::string err;
    if (!ProjectDoc::LoadFromFile(path, project_, err)) {
        std::fprintf(stderr, "加载工程失败: %s\n", err.c_str());
        return 1;
    }
    // EtherCAT 运动组态校验（轴缩放为正、轴组成员合法、凸轮表单调等）：MC_* FB
    // 与运行时运动管理层都假定这些不变量成立，装载期挡住比跑到一半 oops 强。
    if (!ValidateEtherCatConfig(project_.ethercat, err)) {
        std::fprintf(stderr, "EtherCAT 组态无效: %s\n", err.c_str());
        return 1;
    }
    Log("工程已加载: " + path + "（format=" + std::to_string(project_.format) +
        ", ethercat.cycleUs=" + std::to_string(project_.ethercat.cycleUs) +
        ", axes=" + std::to_string(project_.ethercat.axes.size()) +
        ", groups=" + std::to_string(project_.ethercat.groups.size()) +
        ", camTables=" + std::to_string(project_.ethercat.camTables.size()) +
        ", ioBits=" + std::to_string(project_.ethercat.ioBits.size()) +
        ", pous=" + std::to_string(project_.pous.size()) + "）");
    for (const auto& g : project_.ethercat.groups) {
        std::string axes;
        for (int id : g.axes) {
            if (!axes.empty()) axes += ",";
            axes += std::to_string(id);
        }
        Log("  轴组 " + g.name + ": 轴 [" + axes + "]");
    }
    for (const auto& t : project_.ethercat.camTables) {
        Log("  凸轮表 " + t.name + ": " + std::to_string(t.points.size()) + " 点、" +
            (t.periodic ? "周期" : "非周期"));
    }

    // 外部变量基础集（PROGRAM 可引用）：各 LD POU 符号 + IO 位 + 轴状态变量
    // + 全局变量 + 各 POU 声明变量（多语言共享同一变量表）
    std::vector<std::string> baseExternals;
    for (const auto& p : project_.pous) {
        if (p.language == PouLanguage::Ld) {
            for (const auto& s : p.ir.symbols) baseExternals.push_back(s.name);
        }
    }
    for (const auto& b : project_.ethercat.ioBits) baseExternals.push_back(b.name);
    for (const auto& a : project_.ethercat.axes) {
        baseExternals.push_back(a.name);  // AXIS_REF 全局实例（成员访问只需基名）
        for (const auto& n : AxisStatusVars(a.name)) baseExternals.push_back(n);
    }
    for (const auto& g : project_.ethercat.groups)
        baseExternals.push_back(g.name);  // AXIS_GROUP_REF 全局实例
    for (const auto& v : project_.globals) baseExternals.push_back(v.name);
    for (const auto& p : project_.pous) {
        for (const auto& v : p.vars) baseExternals.push_back(v.name);
    }

    // FB/FUNCTION 编译产物进链接目录（不作独立执行段）。v1 仅 ST。
    // 工程 TYPE...END_TYPE 数据类型声明先行解析（全部 ST POU 共用）
    // 工程文件所在目录：{#include} 的解析基准（POU 文本、TYPE 段、配置段都从这里找）。
    // includeDir 非空时用它 —— 上行下载的工程文本落在临时目录，按临时目录解析会让
    // 所有 {#include} 找不到文件（在线修改因此静默丢半截程序）。
    std::string projDir;
    if (!includeDir.empty()) {
        projDir = includeDir;
    } else {
        const size_t sep = path.find_last_of("/\\");
        if (sep != std::string::npos) projDir = path.substr(0, sep);
    }
    StIncludeMap typeInc("TYPE");
    if (!typeInc.Expand(project_.stTypes, projDir, projDir)) {
        for (const auto& d : typeInc.diags())
            std::fprintf(stderr, "%s: %s\n", d.where.c_str(), d.message.c_str());
        return 2;
    }
    StTypeTable types;
    // 内置运动控制类型（AXIS_REF/AXIS_GROUP_REF）与工程 TYPE 拼成一段文本只解析一次：
    // ParseTypes 每次调用都会清空 out，分两次解析既查不到"工程重名定义内置类型"，
    // 还会把先入表的内置类型冲掉。工程里重名定义会以"重复类型"被拒绝，保证 47 个
    // MC FB 的形参类型只有一份。
    const std::string builtinTypes = IecBuiltinTypeSource();
    const int builtinTypeLines =
        static_cast<int>(std::count(builtinTypes.begin(), builtinTypes.end(), '\n') + 1);
    const std::string allTypeSrc =
        project_.stTypes.empty() ? builtinTypes
                                 : builtinTypes + "\n" + typeInc.text();
    {
        std::vector<StError> terrs;
        if (!StEngine::ParseTypes(allTypeSrc, types, &terrs)) {
            for (const auto& e : terrs) {
                const int localLine = e.line - builtinTypeLines;
                if (project_.stTypes.empty() || localLine <= 0)
                    std::fprintf(stderr, "内置 TYPE:%d:%d: %s\n", e.line, e.col,
                                 e.message.c_str());
                else
                    std::fprintf(stderr, "%s: %s\n",
                                 typeInc.Locate(localLine, e.col).c_str(),
                                 e.message.c_str());
            }
            return 2;
        }
    }
    // Keep the parsed table: the OPC UA address space is built *after* load and needs
    // the struct/array declarations to expand structured symbols into child nodes.
    types_ = types;
    StEngine st;
    std::map<std::string, StLinkedPou> linkedPous;
    // 已编译 POU 的签名表：被 PROGRAM（或后编的 FB）调用时用。编译顺序保证
    // 调用点上能看到的签名都已就位；FB 之间互相调用需按工程顺序书写。
    StPouCatalog catalog;
    // VAR RETAIN 变量名汇总（各 ST 编译结果 + 声明表），装载末尾交给解释器
    std::vector<std::string> retainNames;
    // VAR PERSISTENT 名单（与 retainNames 并行收集，但落盘介质与清除时机不同）
    std::vector<std::string> persistentNames;
    // 定位变量（x AT %MW0）的名字→地址登记，装载末尾交给解释器引到 I/O 映像上
    std::vector<std::pair<std::string, std::string>> addrBindings;
    // 未完成定位（x AT %I*）：只用于装载日志提示"偏移待组态补"，不参与绑定
    std::vector<std::string> incompleteLocs;
    // 可调用 POU（FB/FUNCTION）的编译输入：先内置三库、后工程定义 —— 同名时用户的
    // 覆盖库（排除被覆盖的库条目，确保 catalog 首命中与 linkedPous 都落到工程定义），
    // 并且必须说出来：改了 TON 的源码却静默跑内置版本，是"看着没生效"那一类最难查的问题。
    const BuiltinLibCache& libCache = GetBuiltinLibCache();
    const MemberSynthesis earlySyn = SynthesizeMemberPous(project_);

    std::set<std::string> overriddenLower;
    for (const auto& p : project_.pous) {
        if (p.kind == PouKind::Program) continue;
        overriddenLower.insert(ToLowerAscii(p.name));
        if (IsLibraryPou(p.name) || libCache.lowerNames.count(ToLowerAscii(p.name)))
            Log("POU '" + p.name + "' 与内置标准库同名，按工程里的定义编译（库版本被覆盖）");
    }
    for (const auto& sp : earlySyn.items)
        overriddenLower.insert(ToLowerAscii(sp.pou.name));

    bool hasLibOverride = false;
    for (const auto& nm : overriddenLower) {
        if (libCache.lowerNames.count(nm)) {
            hasLibOverride = true;
            break;
        }
    }
    // 工程自定义 TYPE 若与内置库 POU 名或基本类型名重名，可能改变内置库内声明的类型
    // 绑定（StCodegen 先查 types_ 再查 catalog_），此时回退为带完整 types 重编三库；
    // 常规自定义结构体/枚举/联合/别名与三库无名冲突，可直接走进程级缓存。
    bool typeConflictsLib = false;
    auto checkTypeConflict = [&](const std::string& typeName) {
        if (typeConflictsLib) return;
        const std::string low = ToLowerAscii(typeName);
        if (libCache.lowerNames.count(low) || StIsBasicType(typeName))
            typeConflictsLib = true;
    };
    for (const auto& kv : types.structs) checkTypeConflict(kv.first);
    for (const auto& kv : types.unions)  checkTypeConflict(kv.first);
    for (const auto& kv : types.enums)   checkTypeConflict(kv.first);
    for (const auto& kv : types.aliases) checkTypeConflict(kv.first);

    const bool useBuiltinCache = libCache.ok && !hasLibOverride && !typeConflictsLib;

    std::vector<const PouDoc*> fbSources;
    if (useBuiltinCache) {
        catalog = libCache.catalog;
        linkedPous = libCache.linkedPous;
        fbVarTypes_ = libCache.fbVarTypes;
        retainNames.insert(retainNames.end(),
                           libCache.retainNames.begin(), libCache.retainNames.end());
        persistentNames.insert(persistentNames.end(),
                               libCache.persistentNames.begin(),
                               libCache.persistentNames.end());
        addrBindings.insert(addrBindings.end(),
                            libCache.addrBindings.begin(), libCache.addrBindings.end());
        incompleteLocs.insert(incompleteLocs.end(),
                              libCache.incompleteLocs.begin(),
                              libCache.incompleteLocs.end());
        for (const auto& msg : libCache.logs) Log(msg);
    } else {
        auto addBuiltinIfNotOverridden = [&](const std::vector<PouDoc>& lib) {
            for (const auto& libPou : lib) {
                if (overriddenLower.count(ToLowerAscii(libPou.name))) continue;
                fbSources.push_back(&libPou);
            }
        };
        addBuiltinIfNotOverridden(IecStandardLibrary());
        addBuiltinIfNotOverridden(McMotionLibrary());
        addBuiltinIfNotOverridden(IecExtensionLibrary());
    }
    for (const auto& p : project_.pous) {
        if (p.kind == PouKind::Program) continue;
        fbSources.push_back(&p);
    }

    // {#include "file"} 展开（宿主负责文件 I/O，stengine 不碰文件系统）：包含路径
    // 先按 POU 所在目录解析、再落到工程文件所在目录。展开失败即整体失败 —— 没展开的
    // 文本送进编译器会让指令静默变成一条被忽略的 pragma，用户以为引入了、其实没有。
    // 展开文本 -> 源文件的行映射：被包含文件里的语法错报那个文件的行，
    // 而不是拼接后的偏移（诊断按 POU 名索引，同一份文本编两次也只映射一次）。
    std::map<std::string, StIncludeMap> incMaps;
    std::vector<StPouSource> fbSrcs;
    // 与 fbSrcs 同序的 POU 文档（**只含 ST 的**）：非 ST 的 FB/FUNCTION 不进
    // CompileInDependencyOrder，所以不能用 fbSources 的下标去取 fbResults ——
    // 那样会越界读到不存在的结果（fbResults 比 fbSources 短）。
    std::vector<const PouDoc*> stFbSources;
    fbSrcs.reserve(fbSources.size());
    stFbSources.reserve(fbSources.size());
    for (const PouDoc* pp : fbSources) {
        const PouDoc& pou = *pp;
        // 非 ST 的 FB/FUNCTION 不走这条路：它们没有 {#include}（那是 ST 的预处理
        // 指示），体在下面的"非 ST 分派编译"里用各自语言的编译器产出。
        if (pou.language != PouLanguage::St) continue;
        StIncludeMap inc(pou.name);
        if (!inc.Expand(pou.text, projDir, projDir)) {
            for (const auto& d : inc.diags())
                std::fprintf(stderr, "%s: %s\n", d.where.c_str(), d.message.c_str());
            return 2;
        }
        if (inc.hasIncludes())
            Log("POU '" + pou.name + "' 展开 {#include}：" + std::to_string(inc.files().size()) +
                " 个文件");
        fbSrcs.push_back(StPouSource{pou.name, inc.text(), {}});
        stFbSources.push_back(pp);
        incMaps.emplace(pou.name, std::move(inc));
    }

    // 非 ST 的 FB/FUNCTION 先把**签名**补进目录（接口只读变量表的 cls 列，不需要
    // 编译），这样 ST 侧的调用点也能看见它们 —— 否则"ST 调用 IL 写的 FUNCTION"
    // 会在 ST 编译阶段就被当成未声明 POU 拒掉，而体其实编得出来。
    for (const PouDoc* pp : fbSources) {
        if (pp->language == PouLanguage::St) continue;
        catalog.push_back(SignatureOfPouDoc(*pp));
    }

    // POU 子对象接口桩（成员体编译前登记）：宿主自己的体与其它 POU 对成员的调用
    // 在编译期即可解析；真实签名在成员编译段按名覆盖（upsertSig）。
    for (const auto& sp : earlySyn.items)
        catalog.push_back(StEngine::MemberStubSignature(sp));

    // 宿主 -> SFC 解析表：动作/转移成员名 → 展平条目（与 editor CompileFbBatch 同构）
    const auto lcName = [](const std::string& s) { return ToLowerAscii(s); };
    std::map<std::string, SfcOwnerMembers> sfcOwners;
    for (const auto& sp : earlySyn.items) {
        if (sp.memberKind != PouMemberKind::Action &&
            sp.memberKind != PouMemberKind::Transition)
            continue;
        auto& o = sfcOwners[lcName(sp.owner)];
        o.owner = sp.owner;
        if (sp.memberKind == PouMemberKind::Action)
            o.actions.push_back({sp.member, sp.pou.name});
        else
            o.transitions.push_back({sp.member, sp.pou.name});
    }

    // 按依赖顺序编译（前向引用）：源码里 FB 的书写顺序不再要求"被调方在前"，
    // 循环依赖（本运行时按内联展开、没有调用栈）会带着环上各条错误一起被拒绝。
    std::vector<StCompileResult> fbResults;
    std::vector<StError> fbErrs;
    if (!fbSrcs.empty() &&
        !StEngine::CompileInDependencyOrder(fbSrcs, &types, &fbResults, &catalog, &fbErrs)) {
        // 统一从 fbErrs 打：失败条目的 StCompileResult.errors 可能已被搬进这里，
        // 逐条目打印会一声不响地放走整批错误。每条错误自带 POU 名（= 条目名），
        // 按它映射回展开文本里的行号。
        for (const auto& e : fbErrs) {
            const auto mapIt = incMaps.find(e.pou);
            const std::string where =
                mapIt != incMaps.end()
                    ? mapIt->second.Locate(e.line, e.col)
                    : e.pou + ":" + std::to_string(e.line) + ":" + std::to_string(e.col);
            std::fprintf(stderr, "%s: %s\n", where.c_str(), e.message.c_str());
        }
        return 2;
    }

    auto logFn = [this](const std::string& msg) { Log(msg); };
    for (size_t i = 0; i < stFbSources.size() && i < fbResults.size(); ++i) {
        IngestStFbResult(stFbSources[i]->name, fbResults[i], linkedPous, fbVarTypes_,
                         retainNames, persistentNames, addrBindings, incompleteLocs,
                         logFn);
    }

    // 编译产物中的 ST_CALL 描述行：FB 实例前缀变量补入 PROGRAM 外部变量集
    //（ST 程序可直接读写 实例_输入/输出 名的实例状态），并预置实例变量为 0。
    // LD 的 IR 是保存期编好的（上表直接扫），ST/IL 是装载期才编（在各段分支里扫）。
    // 递归进被调 FB 体内自己的实例（组合型 FB，如 PID 里的 INTEGRAL/DERIVATIVE）：
    // 那些槽名是 "<外实例>_<内实例>_<成员>"，不递归就只有最外层被登记 ——
    // 上位机/Modbus 侧看不到内层状态，且首次外部写会被"只写已存在槽位"静默跳过。
    auto registerFbInstances = [&](const std::vector<IrOp>& ops,
                                   std::vector<std::string>* externals) {
        std::function<void(const std::vector<IrOp>&, const std::string&, int)> walk =
            [&](const std::vector<IrOp>& cur, const std::string& prefix, int depth) {
                if (depth > 8) return;   // 深度护栏（环已由 StLink 拒绝）
                for (const auto& op : cur) {
                    if (op.op != ir::OP_ST_CALL || op.literal != 0) continue;
                    const auto it = linkedPous.find(op.name1);
                    if (it == linkedPous.end())
                        continue;  // 未定义/未编译的 POU 由 ExpandStCalls 报错
                    if (op.name2.empty()) continue;   // FUNCTION：调用点没有实例状态
                    // OOP 方法：它的形参/局部量是按**调用点序号**命名的（见 StLink 的
                    // localPrefix），根本没有 "<实例>_<形参>" 这种槽。按名字补登记会造出
                    // 一批没人用的槽，还可能把正好同名的成员槽清成 0。
                    if (it->second.isFunction && !it->second.selfVar.empty()) continue;
                    const std::string inst = prefix + op.name2;
                    for (const auto& v : it->second.inputs)
                        externals->push_back(inst + "_" + v);
                    for (const auto& v : it->second.outputs)
                        externals->push_back(inst + "_" + v);
                    for (const auto& v : it->second.inOuts)
                        externals->push_back(inst + "_" + v);
                    for (const auto& v : it->second.declaredVars)
                        interp_.SetVar(inst + "_" + v, 0);
                    // 实例状态变量类型随基名派生（Modbus 线圈/OPC UA 节点类型判定）
                    const auto ft = fbVarTypes_.find(op.name1);
                    if (ft != fbVarTypes_.end()) {
                        for (const auto& [base, type] : ft->second)
                            setType(inst + "_" + base, type);
                    }
                    walk(it->second.ops, inst + "_", depth + 1);
                }
            };
        walk(ops, "", 0);
    };
    std::vector<std::string> externalVars = baseExternals;
    for (const auto& pou : project_.pous) {
        if (pou.language != PouLanguage::Ld) continue;
        registerFbInstances(pou.ir.ops, &externalVars);
    }
    // FBD 段的跨周期状态槽（TON/TOF 的 acc、CTU/CTD 的 cv、R/F_TRIG 的 clkp…）。
    // 编译器把它们派生在 "$<POU>_<实例>_xxx" 名字下并在 FbdCompileResult::stateVars
    // 里报出来，这里登记类型与槽位 —— 不登记的话这些量只活在解释器的"读即建 0"
    // 里：上位机（LA1/Modbus/OPC UA）按类型表与槽位枚举，都看不到定时器当前
    // 累计时间、计数器当前值这些最该被监视的量。
    std::vector<std::string> fbdStateVarNames;
    // 外部变量带类型表（ST PROGRAM 里访问外部结构体成员需要，例如工程自动生成的
    // AX0:AXIS_REF 上的 .Id）。FB 实例前缀名不在此表，按无类型标量退化（旧行为）。
    const std::vector<std::pair<std::string, std::string>> externalDecls =
        VisibleVarDecls(project_);

    // ---- 非 ST 的 FB/FUNCTION（IL / FBD / SFC / LD）：分派到各自语言的编译器 ----
    // 以前这里是"FUNCTION_BLOCK/FUNCTION 目前仅支持 ST"的硬拒绝。现在它们与 ST 的
    // FB/FUNCTION 一样：编译成 IrOp → 进链接目录 → 由 ExpandStCalls 在装载期内联展开。
    // 跨语言调用因此不再要求被调方是 ST —— 被调方只需要"有接口 + 有体"这两件事。
    //
    // 两条必须守住的规则：
    //  · 接口从变量表的 cls 列派生（与编辑器声明表、ST 的 VAR_INPUT/... 同一口径）；
    //  · 体尾的 END_OF_PROGRAM(255) 剥掉（见 PreparePouBodyForInline）：留在被内联的体里
    //    会把调用方剩下的部分整段截断。
    // 依赖序用"重试到不动点"：非 ST POU 可以调 ST POU（签名已在目录里），也可以调
    // 别的非 ST POU（先编出来的先进目录）。一轮没有任何进展就停，剩下的按真错误报。
    {
        std::vector<const PouDoc*> pending;
        for (const PouDoc* pp : fbSources)
            if (pp->language != PouLanguage::St)
                pending.push_back(pp);

        auto compileBody = [&](const PouDoc& pou, std::vector<IrOp>* body,
                               std::vector<std::string>* errs,
                               const std::vector<VarDecl>* ownerVars = nullptr) -> bool {
            switch (pou.language) {
            case PouLanguage::Il: {
                const IlContext ictx0 = BuildIlContext(&pou, types, catalog, baseExternals);
                IlContext ictx = ictx0;
                if (ownerVars != nullptr)
                    for (const auto& v : *ownerVars)
                        ictx.ownerDecls.push_back(IlVarDecl{v.name, v.type});
                IlEngine il;
                IlCompileResult r = il.Compile(pou.name, pou.text, ictx);
                if (!r.ok) {
                    for (const auto& e : r.errors)
                        errs->push_back(pou.name + ":" + std::to_string(e.line) + ":" +
                                        std::to_string(e.col) + ": " + e.message);
                    return false;
                }
                *body = std::move(r.ops);
                return true;
            }
            case PouLanguage::Fbd: {
                FbdGraph g;
                std::string jerr;
                if (!FbdFromJson(pou.fbd, g, jerr)) {
                    errs->push_back(pou.name + ": FBD 数据无效: " + jerr);
                    return false;
                }
                FbdCompiler fc;   // 周期实参已无效（见 FbdCompiler.hpp）
                std::vector<std::string> vars;
                for (const auto& v : pou.vars) vars.push_back(v.name);
                for (const auto& [n, t] : externalDecls) vars.push_back(n);
                // 带类型的声明表（与 SFC 分支的 decls 同源）：FBD 的 REAL 通道
                // 按它判实型，而且必须在这里给——编辑器 F7 编译用的是同一份表，
                // 漏掉就会出现"编辑器编得过、装载期行为不同"的两套口径。
                std::vector<std::pair<std::string, std::string>> fbdDecls =
                    externalDecls;
                for (const auto& v : pou.vars) fbdDecls.emplace_back(v.name, v.type);
                // 宿主变量（成员体）：裸名进可见/类型表（pou 形参已在前，局部优先）
                std::vector<std::pair<std::string, std::string>> ownerPairs;
                if (ownerVars != nullptr)
                    for (const auto& v : *ownerVars) {
                        vars.push_back(v.name);
                        fbdDecls.emplace_back(v.name, v.type);
                        ownerPairs.emplace_back(v.name, v.type);
                    }
                FbdCompileResult r = fc.Compile(
                    pou.name, g, vars, &catalog, &fbdDecls,
                    ownerPairs.empty() ? nullptr : &ownerPairs);
                if (!r.ok) {
                    for (const auto& e : r.errors)
                        errs->push_back(pou.name + ": [" + e.nodeId + "] " + e.message);
                    return false;
                }
                // FB/FUNCTION 自己的体也可能有有状态块（TON/CTU…），状态槽一并登记。
                // PROGRAM 段那条路径（下面 2166 行附近）同样登记，两处共用同一个
                // DeclareState 语义，避免"程序段能监视、功能块段不能"。
                for (const auto& sv : r.stateVars) fbdStateVarNames.push_back(sv.first);
                *body = std::move(r.ops);
                return true;
            }
            case PouLanguage::Cfc: {
                // CFC 体：图 JSON -> CfcGraph -> 生成的 ST 文本 -> stengine。
                // 可见表/带类型表与 FBD、SFC 分支同一份来源（externalDecls + 本 POU
                // 变量表），少了它就会出现"编辑器编得过、装载期行为不同"的两套口径。
                CfcGraph cg;
                std::string jerr;
                if (!CfcFromJson(pou.cfc, cg, jerr)) {
                    errs->push_back(pou.name + ": CFC 数据无效: " + jerr);
                    return false;
                }
                std::vector<std::string> ext;
                for (const auto& v : pou.vars) ext.push_back(v.name);
                for (const auto& [n, t] : externalDecls) ext.push_back(n);
                for (const auto& n : baseExternals) ext.push_back(n);
                std::vector<std::pair<std::string, std::string>> decls = externalDecls;
                for (const auto& v : pou.vars) decls.emplace_back(v.name, v.type);
                std::vector<std::pair<std::string, std::string>> ownerPairs;
                if (ownerVars != nullptr)
                    for (const auto& v : *ownerVars) {
                        ext.push_back(v.name);
                        decls.emplace_back(v.name, v.type);
                        ownerPairs.emplace_back(v.name, v.type);
                    }
                CfcCompiler cc;
                // 工艺参数发射形态与编辑器 BuildPou 的 CFC 分支同一条判据
                // （FUNCTION 与合成出来的成员体走调用点内联，PROGRAM/FB 走复位期一次）。
                const auto paramEmission = pou.kind == PouKind::Function
                                               ? CfcParamEmission::InlineEachScan
                                               : CfcParamEmission::InitOncePerReset;
                CfcCompileResult r = cc.Compile(pou.name, cg, ext, &types, &catalog,
                                                &decls, paramEmission);
                if (!r.ok) {
                    for (const auto& e : r.errors)
                        errs->push_back(pou.name + ": " + e.context + ": " + e.message);
                    return false;
                }
                // 隐式网变量是编译期派生名：工程声明表看不到它们（这正是 hide 通道
                // 想要的），但在线监视要能读，所以与 FBD 的状态槽走同一本登记账。
                for (const auto& iv : r.implicitVars) fbdStateVarNames.push_back(iv.first);
                *body = std::move(r.ops);
                return true;
            }
            case PouLanguage::Sfc: {
                SfcChart ch;
                std::string jerr;
                if (!SfcFromJson(pou.sfc, ch, jerr)) {
                    errs->push_back(pou.name + ": SFC 数据无效: " + jerr);
                    return false;
                }
                SfcCompiler sc(project_.ethercat.cycleUs);
                std::vector<std::string> ext;
                for (const auto& v : pou.vars) ext.push_back(v.name);
                for (const auto& [n, t] : externalDecls) ext.push_back(n);
                for (const auto& n : baseExternals) ext.push_back(n);
                // 本 POU 的变量表带类型（含 FB 实例声明）：动作体里的 `Cnt1(EN := x)`
                // 要靠它认出 Cnt1 是 FB 实例而不是普通变量。
                std::vector<std::pair<std::string, std::string>> decls = externalDecls;
                for (const auto& v : pou.vars) decls.emplace_back(v.name, v.type);
                const IlContext ictx = BuildIlContext(&pou, types, catalog, ext);
                const SfcOwnerMembers* som = nullptr;
                if (auto fit = sfcOwners.find(lcName(pou.name));
                    fit != sfcOwners.end()) som = &fit->second;
                SfcCompileResult r =
                    sc.Compile(pou.name, ch, ext, &ictx, &types, &catalog, &decls, som);
                if (!r.ok) {
                    for (const auto& e : r.errors)
                        errs->push_back(pou.name + ": " + e.context + ": " + e.message);
                    return false;
                }
                *body = std::move(r.ops);
                return true;
            }
            case PouLanguage::Ld:
                // LD 的 FB/FUNCTION 用保存期编译好的 ir.ops（与 LD PROGRAM 同一产物）。
                if (pou.ir.ops.empty()) {
                    errs->push_back(pou.name + ": 梯形图还没有编译产物（先保存一次工程）");
                    return false;
                }
                *body = pou.ir.ops;
                return true;
            case PouLanguage::Ir:
                // IR 级库 POU：体就是随库导入的编译产物（与 LD 同为"保存期产物直接
                // 用"，只是没有源码）。接口由下面按 vars 的公共段派生，与 FBD/SFC
                // 的非 ST FB 完全同一套 —— 调用侧无感知。
                if (pou.ir.ops.empty()) {
                    errs->push_back(pou.name + ": IR POU 没有编译产物（库文件损坏或导出不完整）");
                    return false;
                }
                *body = pou.ir.ops;
                return true;
            default:
                errs->push_back(pou.name + ": FUNCTION_BLOCK/FUNCTION 不支持的语言 '" +
                                PouLangName(pou.language) + "'");
                return false;
            }
        };

        std::set<const PouDoc*> done;
        std::vector<std::string> lastErrs;
        bool progress = true;
        while (progress && done.size() < pending.size()) {
            progress = false;
            lastErrs.clear();
            for (const PouDoc* pp : pending) {
                if (done.count(pp)) continue;
                const PouDoc& pou = *pp;
                std::vector<IrOp> body;
                std::vector<std::string> errs;
                if (!compileBody(pou, &body, &errs)) {
                    for (auto& e : errs) lastErrs.push_back(std::move(e));
                    continue;
                }
                PreparePouBodyForInline(&body);
                const bool isFunc = pou.kind == PouKind::Function;
                // FUNCTION 的返回值变量 = 与 POU 同名的那个变量（IEC 惯例）。它只能当
                // 返回值用：再从变量表进一次 outputs/formals 会让"位置实参"元数多算一个
                // （ST 侧 Dbl(21) 于是报"缺少实参 Dbl"）—— 与 ST 函数一致：返回值写在
                // FUNCTION 头上，不在 VAR 段里。
                std::string retName;
                if (isFunc) {
                    std::string low;
                    for (char c : pou.name)
                        low += static_cast<char>(std::tolower((unsigned char)c));
                    for (const auto& v : pou.vars) {
                        std::string vl;
                        for (char c : v.name)
                            vl += static_cast<char>(std::tolower((unsigned char)c));
                        if (vl == low) { retName = v.name; break; }
                    }
                }
                StLinkedPou lp;
                lp.ops = std::move(body);
                lp.isFunction = isFunc;
                lp.retVar = retName;
                for (const auto& v : pou.vars) {
                    lp.declaredVars.push_back(v.name);
                    fbVarTypes_[pou.name][v.name] = NormIecType(v.type);
                    if (!retName.empty() && v.name == retName) continue;
                    const std::string cls = VarClsOf(v.cls);
                    if (cls == "INPUT") {
                        lp.inputs.push_back(v.name);
                        if (isFunc) lp.formals.push_back(v.name);
                    } else if (cls == "OUTPUT") {
                        lp.outputs.push_back(v.name);
                        if (isFunc) lp.formals.push_back(v.name);
                    } else if (cls == "IN_OUT") {
                        lp.inOuts.push_back(v.name);
                        if (isFunc) lp.formals.push_back(v.name);
                    } else if (cls == "GLOBAL" || cls == "EXTERNAL") {
                        // 与 ST 的 sharedVars 同判据：不加实例前缀，否则全局被拷成
                        // 每次调用一份、写哪份都不对
                        lp.sharedVars.push_back(v.name);
                    }
                }
                linkedPous[pou.name] = std::move(lp);
                done.insert(pp);
                progress = true;
            }
        }

        // ---- POU 子对象（动作/方法/属性/转移）合成与编译 ----
        // 与编辑器同一入口 SynthesizeMemberPous；宿主全部就位后按依赖序编译成员。
        MemberSynthesis syn = SynthesizeMemberPous(project_);
        if (!syn.errors.empty()) {
            for (const auto& e : syn.errors)
                std::fprintf(stderr, "%s\n", e.c_str());
            return 2;
        }
        // 属性元数据注入宿主签名（与编辑器同入口，成员体/外部 POU 解析 inst.P 用）
        auto ieq = [](const std::string& a, const std::string& b) {
            if (a.size() != b.size()) return false;
            for (size_t k = 0; k < a.size(); ++k)
                if (std::toupper(static_cast<unsigned char>(a[k])) !=
                    std::toupper(static_cast<unsigned char>(b[k])))
                    return false;
            return true;
        };
        for (const auto& sp : syn.items) {
            if (sp.memberKind != PouMemberKind::Property) continue;
            for (auto& sig : catalog) {
                if (!ieq(sig.name, sp.owner)) continue;
                std::string propType = sp.returnType;
                if (propType.empty())
                    for (const auto& v : sp.pou.vars)
                        if (v.name == "Value") propType = v.type;
                StPropertyInfo* dst = nullptr;
                for (auto& pp : sig.properties)
                    if (ieq(pp.name, sp.member)) dst = &pp;
                if (dst == nullptr) {
                    StPropertyInfo pi;
                    pi.name = sp.member;
                    pi.type = propType;
                    pi.hasGet = (sp.accessor == "Get");
                    pi.hasSet = (sp.accessor == "Set");
                    sig.properties.push_back(std::move(pi));
                } else {
                    if (sp.accessor == "Get") dst->hasGet = true;
                    if (sp.accessor == "Set") dst->hasSet = true;
                    if (dst->type.empty()) dst->type = propType;
                }
            }
        }
        // 签名按名覆盖接口桩
        const auto upsertSig = [&](const StPouSignature& s) {
            for (auto& q : catalog)
                if (q.name == s.name) { q = s; return; }
            catalog.push_back(s);
        };
        const size_t mcnt = syn.items.size();
        std::vector<char> mdone(mcnt, 0);
        bool mprogress = true;
        while (mprogress) {
            mprogress = false;
            for (size_t i = 0; i < mcnt; ++i) {
                if (mdone[i]) continue;
                const SyntheticPou& sp = syn.items[i];

                // 抽象方法：接口进 catalog，链接条目声明型（调用被拒）
                if (sp.declarationOnly) {
                    upsertSig(SignatureOfPouDoc(sp.pou));
                    StLinkedPou mlp;
                    mlp.isFunction = true;
                    mlp.selfVar = "__self";
                    mlp.programScope = sp.programOwner;
                    mlp.declarationOnly = true;
                    linkedPous[sp.pou.name] = std::move(mlp);
                    mdone[i] = 1;
                    mprogress = true;
                    continue;
                }

                if (sp.pou.language == PouLanguage::St) {
                    StEngine::StMemberCompileInput ci;
                    ci.flatName = sp.pou.name;
                    ci.ownerType = sp.owner;
                    ci.baseName = sp.member;
                    ci.retType = sp.returnType;
                    ci.programOwner = sp.programOwner;
                    ci.bodyText = sp.pou.text;
                    ci.vars = sp.pou.vars;
                    ci.isMethod =
                        sp.memberKind == PouMemberKind::Method;
                    if (ci.isMethod)
                        if (const PouDoc* op = project_.FindPou(sp.owner))
                            if (const PouMemberDoc* mm =
                                    FindMember(*op, sp.member)) {
                                ci.isOverride = mm->isOverride;
                                ci.isFinal = mm->isFinal;
                                ci.isAbstract = mm->isAbstract;
                            }
                    StMethodResult mres = StEngine::CompileMember(
                        ci, &types,
                        catalog.empty() ? nullptr : &catalog, nullptr);
                    if (!mres.ok) {
                        bool defer = false;
                        for (const auto& e : mres.errors)
                            for (size_t k = 0; k < mcnt; ++k)
                                if (!mdone[k] &&
                                    syn.items[k].pou.name == e.symbol)
                                    defer = true;
                        if (defer) continue;
                        for (const auto& e : mres.errors)
                            lastErrs.push_back(e.message);
                        mdone[i] = 1;
                        mprogress = true;
                        continue;
                    }
                    StLinkedPou mlp;
                    mlp.ops = mres.ops;
                    mlp.opLines = mres.opLines;
                    mlp.declaredVars = mres.declaredVars;
                    for (const auto& p : mres.sig.varDecls)
                        mlp.formals.push_back(p.name);
                    for (const auto& p : mres.sig.inputs)
                        mlp.inputs.push_back(p.name);
                    for (const auto& p : mres.sig.outputs)
                        mlp.outputs.push_back(p.name);
                    for (const auto& p : mres.sig.inOuts)
                        mlp.inOuts.push_back(p.name);
                    mlp.retVar = mres.sig.retVar;
                    mlp.isFunction = true;
                    mlp.sharedVars = mres.sharedVars;
                    mlp.selfVar = mres.selfVar;
                    mlp.programScope = sp.programOwner;
                    linkedPous[mres.sig.name] = std::move(mlp);
                    upsertSig(mres.sig);
                    mdone[i] = 1;
                    mprogress = true;
                } else {
                    std::vector<IrOp> body;
                    std::vector<std::string> errs;
                    const PouDoc* ownerPd = project_.FindPou(sp.owner);
                    if (!compileBody(sp.pou, &body, &errs,
                                     ownerPd != nullptr ? &ownerPd->vars : nullptr)) {
                        bool anyPending = false;
                        for (size_t k = 0; k < mcnt; ++k)
                            if (!mdone[k]) anyPending = true;
                        if (anyPending) continue;
                        for (auto& e : errs) lastErrs.push_back(std::move(e));
                        mdone[i] = 1;
                        mprogress = true;
                        continue;
                    }
                    // 图形体首补宿主类初值块（ST CompileMember 已自带）
                    if (ownerPd != nullptr)
                        PrependOwnerInitBlock(body, sp.owner, ownerPd->vars);
                    PreparePouBodyForInline(&body);
                    StLinkedPou lp;
                    lp.ops = std::move(body);
                    lp.isFunction = true;
                    lp.selfVar = "__self";
                    lp.programScope = sp.programOwner;
                    for (const auto& v : sp.pou.vars) {
                        lp.declaredVars.push_back(v.name);
                        fbVarTypes_[sp.pou.name][v.name] =
                            NormIecType(v.type);
                        // 合成层注入的隐式返回槽：不占接口形参
                        if (v.cls.empty()) continue;
                        const std::string cls = VarClsOf(v.cls);
                        if (cls == "INPUT") {
                            lp.inputs.push_back(v.name);
                            lp.formals.push_back(v.name);
                        } else if (cls == "OUTPUT") {
                            lp.outputs.push_back(v.name);
                            lp.formals.push_back(v.name);
                        } else if (cls == "IN_OUT") {
                            lp.inOuts.push_back(v.name);
                            lp.formals.push_back(v.name);
                        } else if (cls == "GLOBAL" || cls == "EXTERNAL") {
                            lp.sharedVars.push_back(v.name);
                        }
                    }
                    if (!sp.returnType.empty())
                        lp.retVar = sp.member;   // 返回槽=成员原名
                    linkedPous[sp.pou.name] = std::move(lp);
                    StPouSignature sig2 = SignatureOfPouDoc(sp.pou);
                    if (!sp.returnType.empty()) {
                        sig2.retVar = sp.member;
                        sig2.retType = sp.returnType;
                    }
                    upsertSig(sig2);
                    mdone[i] = 1;
                    mprogress = true;
                }
            }
        }
        for (size_t i = 0; i < mcnt; ++i) {
            if (mdone[i]) continue;
            lastErrs.push_back(
                "成员 '" + syn.items[i].pou.name +
                "' 编译失败（很可能与其它成员互相调用：本运行时按内联展开执行、"
                "没有调用栈，成员递归不受支持）");
        }

        if (done.size() < pending.size()) {
            for (const auto& e : lastErrs)
                std::fprintf(stderr, "%s\n", e.c_str());
            return 2;
        }
        // 成员有未决错误（普通非 ST 全好的情况下 lastErrs 也可能有内容）
        bool memberBad = false;
        for (size_t i = 0; i < mcnt; ++i)
            if (!mdone[i]) memberBad = true;
        if (memberBad) {
            for (const auto& e : lastErrs)
                std::fprintf(stderr, "%s\n", e.c_str());
            return 2;
        }
    }

    // PROGRAM POU：按任务顺序（无任务 = 声明顺序）逐个按语言编译为执行段；
    // LD 为正式 POU 语言 —— 每个 LD POU 用保存期编译的 ir.ops 独立成段
    //（ST_CALL 已按实例前缀内联展开）。
    std::vector<std::vector<IrOp>> segments;
    // 与 segments 同序的 POU 名：任务表按 PROGRAM 名字分配执行段，装载完要把
    // 名字换回段下标（段是调度器唯一认识的东西）
    std::vector<std::string> segmentPous;
    int rc = 0;

    // ---- CONFIGURATION：有配置时它决定"跑谁、什么节拍、变量归谁"----
    // 段按**实例**建（同一个 PROGRAM 可以有多个实例，各自一份以 "实例名.变量" 命名
    // 的槽），任务表由 TASK 声明生成并覆盖工程 tasks 段。覆盖与"没挂任务的实例"
    // 都在日志/错误里点名 —— 悄悄少跑一个程序是最难查的一类配置错。
    struct SegSource {
        std::string segName;    // 段名：无配置 = PROGRAM 名，有配置 = 实例名
        const PouDoc* pou = nullptr;
        std::string prefix;     // 实例前缀（空 = 变量不改名）
        std::vector<StConfigConn> conns;
    };
    std::vector<SegSource> segSources;
    StConfiguration cfg;
    const bool hasCfg = !project_.configText.empty();
    if (hasCfg) {
        StIncludeMap cfgInc("CONFIGURATION");
        if (!cfgInc.Expand(project_.configText, projDir, projDir)) {
            for (const auto& d : cfgInc.diags())
                std::fprintf(stderr, "%s: %s\n", d.where.c_str(), d.message.c_str());
            return 5;
        }
        std::vector<StError> cerr;
        if (!StEngine::ParseConfiguration(cfgInc.text(), cfg, &types, &cerr)) {
            for (const auto& e : cerr)
                std::fprintf(stderr, "%s: %s\n", cfgInc.Locate(e.line, e.col).c_str(),
                             e.message.c_str());
            return 5;
        }
        std::vector<const StConfigInstance*> insts;
        for (const auto& in : cfg.instances) insts.push_back(&in);
        for (const auto& r : cfg.resources)
            for (const auto& in : r.instances) insts.push_back(&in);

        // 实例引用的 POU 必须是 ST PROGRAM：LD/FBD/SFC 的符号表不区分局部与全局，
        // 改名会连全局一起改 —— 那比拒绝更糟，所以这里点名而不是硬做。
        for (const auto* in : insts) {
            const PouDoc* p = project_.FindPou(in->pou);
            if (p == nullptr || p->kind != PouKind::Program) {
                std::fprintf(stderr, "配置:%d:%d: 实例 '%s' 引用的 '%s' 不是 PROGRAM\n",
                             in->line, in->col, in->name.c_str(), in->pou.c_str());
                return 5;
            }
            if (p->language != PouLanguage::St) {
                std::fprintf(stderr,
                             "配置:%d:%d: 实例 '%s' 引用的 '%s' 是 %s；实例化本版本只支持 "
                             "ST PROGRAM（其它语言的符号表分不局部与全局）\n",
                             in->line, in->col, in->name.c_str(), in->pou.c_str(),
                             PouLangName(p->language));
                return 5;
            }
        }
        // 配置级 / 资源级 VAR_GLOBAL 并入工程全局表：走同一条登记路径，
        // 监视表、上位机读写、类型表就都看得见它们。
        std::string gerr;
        auto addGlobals = [&](const std::vector<StConfigVar>& vs) -> bool {
            for (const auto& v : vs) {
                for (const auto& g : project_.globals) {
                    if (g.name != v.name) continue;
                    gerr = "全局变量 '" + v.name + "' 在配置与工程全局表里重复声明";
                    return false;
                }
                VarDecl d;
                d.name = v.name;
                d.type = v.type;
                d.cls = "VAR_GLOBAL";
                d.address = v.addr;
                d.retain = v.retain;
                d.persistent = v.persistent;
                d.constant = v.constant;
                d.init = v.hasInit ? v.init.AsInt() : 0;
                d.initText = v.initText;
                project_.globals.push_back(std::move(d));
            }
            return true;
        };
        if (!addGlobals(cfg.globals)) {
            std::fprintf(stderr, "配置: %s\n", gerr.c_str());
            return 5;
        }
        for (const auto& r : cfg.resources)
            if (!addGlobals(r.globals)) {
                std::fprintf(stderr, "配置: %s\n", gerr.c_str());
                return 5;
            }

        // 任务表：配置级与资源级的 TASK 合并成一张调度表（解析器已判过重名）
        std::vector<TaskConfig> derived;
        auto taskOf = [&](const std::string& n) {
            for (auto& t : derived)
                if (t.name == n) return &t;
            return static_cast<TaskConfig*>(nullptr);
        };
        // 显式赋字段而不是位置初始化：TaskConfig 的字段序会随对齐批次增长，
        // 位置初始化在加字段时最容易静默错位（少一个 {} 就把类型读成优先级）。
        auto makeTask = [](const auto& tk) {
            TaskConfig d;
            d.name = tk.name;
            d.intervalUs = tk.hasInterval ? static_cast<int>(tk.intervalUs) : 0;
            d.priority = tk.priority;
            // CONFIGURATION 的 SINGLE 写法 = 外部事件任务（由任务服务触发）
            d.type = tk.hasSingle ? ladderapp::TaskType::ExternalEvent
                                  : ladderapp::TaskType::Cyclic;
            return d;
        };
        for (const auto& tk : cfg.tasks) derived.push_back(makeTask(tk));
        for (const auto& r : cfg.resources)
            for (const auto& tk : r.tasks) derived.push_back(makeTask(tk));
        for (const auto* in : insts) {
            std::string tn = in->task;
            if (tn.empty()) {
                // 没写 WITH：只有一个任务时跟它；多个任务时必须写清楚 —— 替调用方
                // 挑一个节拍，等于让程序的执行周期取决于任务表的书写顺序。
                if (derived.size() > 1) {
                    std::fprintf(stderr,
                                 "配置:%d:%d: 实例 '%s' 没写 WITH，而配置里有 %d 个任务，"
                                 "无法确定它跟哪个节拍\n",
                                 in->line, in->col, in->name.c_str(),
                                 static_cast<int>(derived.size()));
                    return 5;
                }
                if (derived.size() == 1) tn = derived.front().name;
            }
            if (tn.empty()) continue;
            TaskConfig* t = taskOf(tn);
            if (t == nullptr) {
                std::fprintf(stderr, "配置:%d:%d: 实例 '%s' WITH 的任务 '%s' 没有 TASK 声明\n",
                             in->line, in->col, in->name.c_str(), tn.c_str());
                return 5;
            }
            t->pous.push_back(in->name);
        }
        if (!project_.tasks.empty())
            Log("配置: 工程 tasks 段的 " + std::to_string(project_.tasks.size()) +
                " 条任务已被 CONFIGURATION 取代");
        project_.tasks = derived;
        Log("配置: CONFIGURATION " + cfg.name + "，任务 " +
            std::to_string(derived.size()) + " 个，程序实例 " +
            std::to_string(insts.size()) + " 个，资源 " +
            std::to_string(cfg.resources.size()) + " 个");
        for (const auto* in : insts) {
            SegSource s;
            s.segName = in->name;
            s.pou = project_.FindPou(in->pou);
            s.prefix = in->name;
            s.conns = in->conns;
            segSources.push_back(std::move(s));
        }
    } else {
        for (const auto& name : project_.ProgramOrder()) {
            const PouDoc* p = project_.FindPou(name);
            if (p == nullptr || p->kind != PouKind::Program) continue;
            SegSource s;
            s.segName = name;
            s.pou = p;
            segSources.push_back(std::move(s));
        }
    }

    // FUNCTION 省略实例名时的自动序号表，**跨段共享**：每段各自从 1 开始会让同一个
    // FUNCTION 在不同 PROGRAM 段里得到相同前缀（如 Add1_1_），而展开后的局部槽是按
    // 名字进同一张变量表的 —— 前缀相同即等于两段共用那个函数的局部变量。
    std::map<std::string, int> fnOrdinals;
    std::vector<std::pair<std::string, std::vector<std::string>>> declaredByPou;
    // ---- 路径解析：VAR_ACCESS 的目标与实例连接的另一端都走这一条 ----
    // 这里只做**结构**解析（去掉资源名限定、把访问名换成它指向的路径）；"这一格
    // 到底存不存在、类型对不对"要等段表与类型表建完才判得动，放到下面第二段。
    std::set<std::string> instNames, resNames;
    std::map<std::string, std::string> accessTarget;   // 小写访问名 -> 路径原文
    std::vector<StAccessDecl> allAccesses;
    std::vector<StVarConfigDecl> allVarConfigs;
    std::string cfgErr;
    auto lowerOf = [](std::string t) {
        for (char& c : t) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return t;
    };
    auto takeAcc = [&](const std::vector<StAccessDecl>& vs) {
        for (const auto& a : vs) {
            const std::string key = lowerOf(a.name);
            if (accessTarget.count(key)) {
                cfgErr = "访问名 '" + a.name + "' 重复声明";
                return false;
            }
            accessTarget[key] = a.path;
            allAccesses.push_back(a);
        }
        return true;
    };
    auto takeCfg = [&](const std::vector<StVarConfigDecl>& vs) {
        for (const auto& v : vs) allVarConfigs.push_back(v);
        return true;
    };
    if (hasCfg) {
        for (const auto& i : cfg.instances) instNames.insert(i.name);
        for (const auto& r : cfg.resources) {
            resNames.insert(r.name);
            for (const auto& i : r.instances) instNames.insert(i.name);
        }
        bool accOk = takeAcc(cfg.accesses) && takeCfg(cfg.varConfigs);
        for (const auto& r : cfg.resources)
            accOk = takeAcc(r.accesses) && takeCfg(r.varConfigs) && accOk;
        if (!accOk) {
            std::fprintf(stderr, "配置: %s\n", cfgErr.c_str());
            return 5;
        }
    }
    auto structPath = [&](const std::string& in) {
        std::string p = in;
        for (int hop = 0; hop < 4; ++hop) {
            const size_t dot = p.find('.');
            const std::string root = dot == std::string::npos ? p : p.substr(0, dot);
            auto a = accessTarget.find(lowerOf(root));
            if (a != accessTarget.end()) {
                p = dot == std::string::npos ? a->second : a->second + p.substr(dot);
                continue;
            }
            // 资源名限定（R1.A.c1）：本运行时是一张平坦槽、一个执行体，资源名只作
            // 书写上的归属，去掉之后按实例路径解析
            if (dot != std::string::npos && resNames.count(root)) {
                p = p.substr(dot + 1);
                continue;
            }
            break;
        }
        return p;
    };

    // PROGRAM 文本的 {#include} 展开：一个 POU 可能被多个实例编译（每个实例一份
    // 槽），展开只做一次；含 include 时行映射跟着走，段内诊断报到被包含文件的行。
    // 返回 nullptr = 展开失败（诊断在 progIncs 里）。
    std::map<const PouDoc*, StIncludeMap> progIncs;
    std::map<const PouDoc*, std::string> progTexts;
    auto expandedProgText = [&](const PouDoc& p) -> const std::string* {
        auto it = progTexts.find(&p);
        if (it != progTexts.end()) return it->second.empty() ? nullptr : &it->second;
        StIncludeMap inc(p.name);
        if (!inc.Expand(p.text, projDir, projDir)) {
            progIncs.emplace(&p, std::move(inc));
            progTexts.emplace(&p, std::string());
            return nullptr;
        }
        if (inc.hasIncludes())
            Log("POU '" + p.name + "' 展开 {#include}：" + std::to_string(inc.files().size()) +
                " 个文件");
        const std::string text = inc.text();
        progIncs.emplace(&p, std::move(inc));
        auto [pos, inserted] = progTexts.emplace(&p, text);
        (void)inserted;
        return &pos->second;
    };

    for (const auto& src : segSources) {
        const std::string& name = src.segName;
        const PouDoc* pou = src.pou;
        if (pou == nullptr || pou->kind != PouKind::Program) continue;

        std::vector<IrOp> ops;
        if (pou->language == PouLanguage::Ld || pou->language == PouLanguage::Ir) {
            // LD：保存期编译产物；Ir：随库导入的编译产物（库不装 PROGRAM，这个
            // 分支只防御手写工程文件 —— 语义与 LD 相同：产物直接用、内联展开）。
            ops = pou->ir.ops;
            // 梯形图源里有梯级、文件里的产物却是空的（手写工程、旧版本产物，或保存
            // 被跳过）：设备不重编梯形图，这段就变成"这个程序什么都不做"，而上位机
            // 那边照着自己编的那份把断点折在第 21 条指令上 —— 断点发得出去、永远不停，
            // 是静默错误（批BO #12 实测：上位机 DebugLd#21 / 设备 DebugLd#0）。拒绝装载。
            if (pou->language == PouLanguage::Ld && ops.empty() &&
                pou->ladder.is_object() && pou->ladder.contains("Program") &&
                pou->ladder["Program"].is_array() &&
                !pou->ladder["Program"].empty()) {
                std::fprintf(stderr,
                             "%s: 梯形图有 %zu 个梯级，但工程文件里没有编译产物"
                             "（ir.ops 为空）：请用编辑器保存一次工程后再下载\n",
                             pou->name.c_str(), pou->ladder["Program"].size());
                rc = 2;
                break;
            }
            if (!ops.empty() && !linkedPous.empty()) {
                std::vector<StLinkError> linkErrs;
                if (!ExpandStCalls(ops, linkedPous, &linkErrs, nullptr, nullptr,
                                   &fnOrdinals)) {
                    for (const auto& e : linkErrs) {
                        std::fprintf(stderr, "%s: ST_CALL 链接失败(op#%d): %s\n",
                                     pou->name.c_str(), e.opIndex,
                                     e.message.c_str());
                    }
                    rc = 3;
                    break;
                }
            }
        } else if (pou->language == PouLanguage::St) {
            // 实例段用实例名当编译名：`$st_init_<名>` 的初始化守卫与错误归属都跟着走，
            // 同一个 PROGRAM 的两个实例才会各自初始化自己的变量。
            const std::string compileName = src.prefix.empty() ? pou->name : src.prefix;
            const std::string* ptext = expandedProgText(*pou);
            if (ptext == nullptr) {
                for (const auto& d : progIncs.find(pou)->second.diags())
                    std::fprintf(stderr, "%s: %s\n", d.where.c_str(), d.message.c_str());
                rc = 2;
                break;
            }
            // 任务名清单：ST 里 `T1.STOP()` 要照它校验任务名。此刻 project_.tasks
            // 已经是最终表（CONFIGURATION 的 TASK 在前面已经覆盖过它）
            std::vector<std::string> taskNames;
            for (const auto& tc : project_.tasks) taskNames.push_back(tc.name);
            StCompileResult r = st.Compile(compileName, *ptext, externalVars, &types,
                                           &catalog, &taskNames, &externalDecls);
            if (!r.ok) {
                const StIncludeMap& imap = progIncs.find(pou)->second;
                for (const auto& e : r.errors)
                    std::fprintf(stderr, "%s: %s\n", imap.Locate(e.line, e.col).c_str(),
                                 e.message.c_str());
                rc = 2;
                break;
            }
            if (r.declarationOnly) {  // {disable code generation} 的 PROGRAM 没有执行体
                std::fprintf(stderr,
                             "%s: PROGRAM 只有声明没有实现（源码位于 {disable code generation} "
                             "段内），不能作为执行段装入\n",
                             pou->name.c_str());
                rc = 2;
                break;
            }
            // 实例化改名：局部声明换成 "实例名.变量"，VAR_GLOBAL/VAR_EXTERNAL 留在
            // 原名（那是共享作用域）。所有登记路径（保持名单、定位变量、初值、类型表）
            // 都过同一个 Q()，否则监视表与上位机看到的名字和程序用的不是同一格。
            const std::set<std::string> shared(r.sharedVars.begin(), r.sharedVars.end());
            std::set<std::string> locals;
            for (const auto& n : r.declaredVars)
                if (!shared.count(n)) locals.insert(n);
            auto Q = [&](const std::string& n) {
                if (src.prefix.empty() || !locals.count(n)) return n;
                return src.prefix + "." + n;
            };
            for (const auto& n : r.retains) retainNames.push_back(Q(n));
            for (const auto& n : r.persistents) persistentNames.push_back(Q(n));
            for (const auto& [nm, addr] : r.addrOf)
                addrBindings.emplace_back(Q(nm), addr);
            for (const auto& [nm, loc] : r.incompleteLocs)
                incompleteLocs.push_back(Q(nm) + " AT " + loc);
            ops = std::move(r.ops);
            // 实例状态登记要在展开**之前**做：描述行（OP_ST_CALL）展开后就没了，
            // 而 "<实例>_<成员>" 槽名与类型只能从描述行推出来。
            registerFbInstances(ops, &externalVars);
            // ST 源码里的 POU 调用编成了与梯形图同形的 OP_ST_CALL，所以这里也要
            // 展开：解释器没有 OP_ST_CALL 的 case，未展开的调用会落到"未知 Op"
            // 并终止整段执行（等于调用点静默失效）。
            if (!ops.empty() && !linkedPous.empty()) {
                std::vector<StLinkError> linkErrs;
                if (!ExpandStCalls(ops, linkedPous, &linkErrs, nullptr, nullptr,
                                   &fnOrdinals)) {
                    for (const auto& e : linkErrs) {
                        std::fprintf(stderr, "%s: ST 调用链接失败(op#%d): %s\n",
                                     pou->name.c_str(), e.opIndex, e.message.c_str());
                    }
                    rc = 3;
                    break;
                }
            }
            if (!src.prefix.empty()) {
                // 改名必须在展开之后：StLink 注入的 pre/post 拷贝里也引用本段的局部
                // 变量，先改名会让那些 Op 指到不存在的槽上。
                QualifyOps(ops, locals, src.prefix);
                // 实例连接：体首灌输入（等价于过程映像写入），体尾把输出送出去。
                std::vector<IrOp> pre;
                for (const auto& c : src.conns) {
                    if (HasDot(c.var)) {
                        std::fprintf(stderr,
                                     "配置:%d:%d: 实例 '%s' 的连接变量 '%s' 是成员路径，"
                                     "本版本只支持接口变量整体连接\n",
                                     c.line, c.col, src.prefix.c_str(), c.var.c_str());
                        rc = 5;
                        break;
                    }
                    const std::string slot = src.prefix + "." + c.var;
                    if (c.output) {
                        if (std::find(r.outputs.begin(), r.outputs.end(), c.var) ==
                            r.outputs.end()) {
                            std::fprintf(stderr,
                                         "配置:%d:%d: 实例 '%s' 的 '=>' 连接 '%s' 不是 "
                                         "VAR_OUTPUT\n",
                                         c.line, c.col, src.prefix.c_str(), c.var.c_str());
                            rc = 5;
                            break;
                        }
                        const std::string dstOperand = structPath(c.other);
                        if (IsInstancePath(dstOperand) || IsNumericText(dstOperand)) {
                            std::fprintf(stderr,
                                         "配置:%d:%d: 实例 '%s' 的输出 '%s' 的目标 '%s' "
                                         "必须是直接变量、访问名或实例路径（不能是常量）\n",
                                         c.line, c.col, src.prefix.c_str(), c.var.c_str(),
                                         c.other.c_str());
                            rc = 5;
                            break;
                        }
                        ops.push_back(CopyOp(dstOperand, slot));
                    } else {
                        if (std::find(r.inputs.begin(), r.inputs.end(), c.var) ==
                            r.inputs.end()) {
                            std::fprintf(stderr,
                                         "配置:%d:%d: 实例 '%s' 的 ':=' 连接 '%s' 不是 "
                                         "VAR_INPUT\n",
                                         c.line, c.col, src.prefix.c_str(), c.var.c_str());
                            rc = 5;
                            break;
                        }
                        const std::string srcOperand = structPath(c.other);
                        if (IsInstancePath(srcOperand)) {
                            std::fprintf(stderr,
                                         "配置:%d:%d: 实例 '%s' 的输入 '%s' 的源 '%s' "
                                         "既不是直接变量、访问名，也不是实例路径\n",
                                         c.line, c.col, src.prefix.c_str(), c.var.c_str(),
                                         c.other.c_str());
                            rc = 5;
                            break;
                        }
                        IrOp o;
                        if (IsNumericText(srcOperand)) {
                            o.op = ir::OP_SET_VAR_TO_LITERAL;
                            o.name1 = slot;
                            o.literal = IrValue(std::atoll(srcOperand.c_str()));
                        } else {
                            o = CopyOp(slot, srcOperand);
                        }
                        pre.push_back(std::move(o));
                    }
                }
                if (rc != 0) break;
                PrependOps(ops, pre);
            }
            for (const auto& v : r.declaredVars) interp_.SetVar(Q(v), 0);
            for (const auto& d : r.varDecls) setType(Q(d.name), d.type);
            std::vector<std::string> qdecls;
            for (const auto& v : r.declaredVars) qdecls.push_back(Q(v));
            declaredByPou.push_back({name, std::move(qdecls)});
        } else if (pou->language == PouLanguage::Il) {
            IlEngine il;
            // IL 与 ST 共用同一套词法（参考实现里就是同一个 lexer），{#include}
            // 在 IL 里同样成立，展开与诊断映射跟 ST 段走同一条路。
            const std::string* ptext = expandedProgText(*pou);
            if (ptext == nullptr) {
                for (const auto& d : progIncs.find(pou)->second.diags())
                    std::fprintf(stderr, "%s: %s\n", d.where.c_str(), d.message.c_str());
                rc = 2;
                break;
            }
            // 声明表：IL 没有源码里的声明段（本项目的工程模型把变量放在变量表里），
            // 不喂进来就只剩"名字照写、类型未知"的退化行为 —— 未声明名点名、
            // 类型分流（REAL/位串）、S/R 与 CAL 的实例分流全都失效。
            const IlContext ictx = BuildIlContext(pou, types, catalog, externalVars);
            IlCompileResult r = il.Compile(pou->name, *ptext, ictx);
            if (!r.ok) {
                const StIncludeMap& imap = progIncs.find(pou)->second;
                for (const auto& e : r.errors)
                    std::fprintf(stderr, "%s: %s\n", imap.Locate(e.line, e.col).c_str(),
                                 e.message.c_str());
                rc = 2;
                break;
            }
            ops = std::move(r.ops);
            // 调用点（CAL/CALC/CALCN/函数）编成与梯形图同形的 OP_ST_CALL：解释器
            // 没有它的 case，不展开就会落到"未知 Op"并停止本段（调用点静默失效）。
            registerFbInstances(ops, &externalVars);
            if (!ops.empty() && !linkedPous.empty()) {
                std::vector<StLinkError> linkErrs;
                if (!ExpandStCalls(ops, linkedPous, &linkErrs, nullptr, nullptr,
                                   &fnOrdinals)) {
                    for (const auto& e : linkErrs) {
                        std::fprintf(stderr, "%s: IL 调用链接失败(op#%d): %s\n",
                                     pou->name.c_str(), e.opIndex, e.message.c_str());
                    }
                    rc = 3;
                    break;
                }
            }
            for (const auto& v : pou->vars) interp_.SetVar(v.name, v.init);
        } else if (pou->language == PouLanguage::Fbd) {
            FbdGraph g;
            std::string jerr;
            if (!FbdFromJson(pou->fbd, g, jerr)) {
                std::fprintf(stderr, "%s: FBD 数据无效: %s\n", pou->name.c_str(),
                             jerr.c_str());
                rc = 2;
                break;
            }
            // 实参已无作用（定时器增量改走 OP_TIME_NOW 差分，见 FbdCompiler.hpp）：
            // 传 project_.ethercat.cycleUs 是个会误导人的无效实参。
            FbdCompiler fc;
            // 本 POU 看不见的变量名一律拒绝（与 IL 分支同一判据：变量表 + 工程共享
            // 变量 + LD 符号 + IO 位 + 轴状态）
            std::vector<std::string> fbdVars;
            for (const auto& v : pou->vars) fbdVars.push_back(v.name);
            for (const auto& vd : VisibleVarDecls(project_)) fbdVars.push_back(vd.first);
            // 带类型的声明表（externalDecls 就是 VisibleVarDecls(project_)，
            // 与 SFC 分支的 sfcDecls、编辑器 F7 编译同源）：FBD 的 REAL 通道
            // 按它判实型，链式算术的类型沿连线前推。
            std::vector<std::pair<std::string, std::string>> fbdTyped = externalDecls;
            for (const auto& v : pou->vars) fbdTyped.emplace_back(v.name, v.type);
            // catalog 给进去：块节点的 blockType 可以是一个 POU 名（FB/FUNCTION），
            // 编成 OP_ST_CALL —— 以前 FBD 只认 21 个内建块，调不了工程里的 POU。
            FbdCompileResult r = fc.Compile(pou->name, g, fbdVars, &catalog, &fbdTyped);
            if (!r.ok) {
                for (const auto& e : r.errors) {
                    std::fprintf(stderr, "%s: [%s] %s\n", pou->name.c_str(),
                                 e.nodeId.c_str(), e.message.c_str());
                }
                rc = 2;
                break;
            }
            // 跨周期状态槽（TON 的 acc、CTU 的 cv、边沿记忆…）登记进共享变量表。
            // 不登记的话它们只活在解释器里：VisibleVarDecls 枚举不到，OPC UA /
            // Modbus 侧看不到定时器当前累计时间与计数器当前值。
            for (const auto& [svName, svType] : r.stateVars) {
                setType(svName, svType);
                fbdStateVarNames.push_back(svName);
            }
            ops = std::move(r.ops);
            // 与 LD/ST/IL 同一条展开路径：解释器没有 OP_ST_CALL 的 case，不展开会
            // 落到"未知 Op"并停止整段（等于这个块静默不干活）。
            registerFbInstances(ops, &externalVars);
            if (!ops.empty() && !linkedPous.empty()) {
                std::vector<StLinkError> linkErrs;
                if (!ExpandStCalls(ops, linkedPous, &linkErrs, nullptr, nullptr,
                                   &fnOrdinals)) {
                    for (const auto& e : linkErrs) {
                        std::fprintf(stderr, "%s: FBD 调用链接失败(op#%d): %s\n",
                                     pou->name.c_str(), e.opIndex,
                                     e.message.c_str());
                    }
                    rc = 3;
                    break;
                }
            }
            for (const auto& v : pou->vars) interp_.SetVar(v.name, v.init);
        } else if (pou->language == PouLanguage::Sfc) {
            SfcChart ch;
            std::string jerr;
            if (!SfcFromJson(pou->sfc, ch, jerr)) {
                std::fprintf(stderr, "%s: SFC 数据无效: %s\n", pou->name.c_str(),
                             jerr.c_str());
                rc = 2;
                break;
            }
            SfcCompiler sc(project_.ethercat.cycleUs);
            // 声明表与 IL POU 同一份：SFC 里挂 IL 动作体时，动作体能看见的名字与类型
            // 必须和 IL POU 里一致（否则"同一个动作在两种宿主里结论不同"）。
            const IlContext ictx = BuildIlContext(pou, types, catalog, externalVars);
            // SFC 没有源码声明段：本 POU 的变量表（含 FB 实例声明 `Cnt1 : Cnt`）要带
            // 类型进动作体/转换条件的可见集，否则 `Cnt1(EN := x)` 退化成"'Cnt1' 是
            // 变量、不是 FB 实例"（实例类型查不到）。可见名同步补进 ext。
            std::vector<std::pair<std::string, std::string>> sfcDecls = externalDecls;
            std::vector<std::string> sfcExt = externalVars;
            for (const auto& v : pou->vars) {
                sfcDecls.emplace_back(v.name, v.type);
                sfcExt.push_back(v.name);
            }
            // 本 POU 的变量表要**带类型**进动作体的外部表：FB 实例（`Cnt1 : Cnt`）的
            // 类型名是 FB 名，stengine 会照签名表把它认成 FB 实例（否则退化成普通变量）。
            // 动作体/转换条件里的 POU 调用与 ST POU 同一口径：类型表 + 已编译 POU 的
            // 签名表都要给，否则动作体里的 `fb1(IN := x)` 只能退化成未解析调用。
            const SfcOwnerMembers* som = nullptr;
            if (auto fit = sfcOwners.find(lcName(pou->name));
                fit != sfcOwners.end()) som = &fit->second;
            SfcCompileResult r =
                sc.Compile(pou->name, ch, sfcExt, &ictx, &types, &catalog,
                           &sfcDecls, som);
            if (!r.ok) {
                for (const auto& e : r.errors) {
                    std::fprintf(stderr, "%s: %s: %s\n", pou->name.c_str(),
                                 e.context.c_str(), e.message.c_str());
                }
                rc = 2;
                break;
            }
            ops = std::move(r.ops);
            // 动作体里的 POU 调用（ST 的 `fb1(...)`、IL 的 `CAL fb1`）编成 OP_ST_CALL，
            // 必须在这里展开：解释器没有它的 case，未展开会落到"未知 Op"并停止整段
            // —— 以前 SFC 段不走这一步，IL 动作体写 CAL 就是那个症状。
            registerFbInstances(ops, &externalVars);
            if (!ops.empty() && !linkedPous.empty()) {
                std::vector<StLinkError> linkErrs;
                if (!ExpandStCalls(ops, linkedPous, &linkErrs, nullptr, nullptr,
                                   &fnOrdinals)) {
                    for (const auto& e : linkErrs) {
                        std::fprintf(stderr, "%s: SFC 调用链接失败(op#%d): %s\n",
                                     pou->name.c_str(), e.opIndex,
                                     e.message.c_str());
                    }
                    rc = 3;
                    break;
                }
            }
            for (const auto& v : pou->vars) interp_.SetVar(v.name, v.init);
        } else {  // FUNCTION_BLOCK/FUNCTION 已在上面过滤，其余语言未知
            std::fprintf(stderr, "%s: 不支持的 POU 语言\n", pou->name.c_str());
            rc = 2;
            break;
        }
        if (pou->language != PouLanguage::St) {
            std::vector<std::string> names;
            names.reserve(pou->vars.size());
            for (const auto& v : pou->vars) names.push_back(v.name);
            declaredByPou.push_back({pou->name, std::move(names)});
        }
        segments.push_back(std::move(ops));
        segmentPous.push_back(name);   // 实例段记实例名：任务表按名字分配的就是它
    }
    if (rc != 0) return rc;

    // ---- 跨 POU 变量重名检查 ----
    // 全部变量落在同一张运行期表中：两个 POU 各自声明的"局部"变量同名会共享
    // 同一存储、互相覆盖（IEC 要求局部变量私有；本实现为共享表架构，故在加载
    // 期显式报错 —— 须重命名，或确需共享时改入全局变量表）。FB 实例变量已按
    // 实例名前缀隔离，不参与检查。
    {
        std::map<std::string, std::string> ownerOf;  // 小写名 -> 首个声明者
        std::vector<std::string> collisions;
        auto claim = [&](const std::string& n, const std::string& owner) {
            if (n.empty()) return;
            std::string lower;
            lower.reserve(n.size());
            for (char c : n)
                lower += static_cast<char>(
                    std::tolower(static_cast<unsigned char>(c)));
            auto it = ownerOf.find(lower);
            if (it == ownerOf.end()) {
                ownerOf.emplace(std::move(lower), owner);
            } else if (it->second != owner) {
                collisions.push_back("变量 '" + n + "' 同时由 " + it->second +
                                     " 与 " + owner +
                                     " 声明（运行期共享同一存储，须重命名或改为全局变量）");
            }
        };
        // LD 符号是"引用"而非声明（触点/线圈名即共享变量名，可与 IO 位/
        // 全局变量同名绑定同一存储），因此不参与重名归主检查
        for (const auto& b : project_.ethercat.ioBits) claim(b.name, "IO 位配置");
        for (const auto& a : project_.ethercat.axes) {
            claim(a.name, "轴引用 AXIS_REF");
            for (const auto& n : AxisStatusVars(a.name)) claim(n, "轴状态变量");
        }
        for (const auto& g : project_.ethercat.groups)
            claim(g.name, "轴组引用 AXIS_GROUP_REF");
        for (const auto& v : project_.globals) claim(v.name, "全局变量表");
        for (const auto& [owner, vars] : declaredByPou) {
            for (const auto& v : vars) claim(v, "POU " + owner);
        }
        if (!collisions.empty()) {
            for (const auto& m : collisions)
                std::fprintf(stderr, "变量重名: %s\n", m.c_str());
            return 4;
        }
    }

    // VAR RETAIN 名单：重载工程时这些变量若已有值就不再初始化，值即跨重载保留
    // （SetVar 里判定，见 IrInterpreter::SetVar）
    {
        std::vector<std::string> retains;
        for (const auto& v : project_.globals)
            if (v.retain) retains.push_back(v.name);
        for (const auto& p : project_.pous)
            for (const auto& v : p.vars)
                if (v.retain) retains.push_back(v.name);
        for (const auto& n : retainNames) retains.push_back(n);
        std::sort(retains.begin(), retains.end());
        retains.erase(std::unique(retains.begin(), retains.end()), retains.end());
        interp_.SetRetainVars(std::move(retains));
    }

    // VAR PERSISTENT 名单（IEC 61131-3 第 3 版）：与 RETAIN 同一条"已有值就跳过
    // 初始化"的机制，但生命周期更长 —— 冷复位不清，只有显式"删除保持数据"才清。
    // 因此名单必须**独立**登记，混进 RETAIN 会让冷复位把该留的量一起清掉。
    {
        std::vector<std::string> persistents;
        for (const auto& v : project_.globals)
            if (v.persistent) persistents.push_back(v.name);
        for (const auto& p : project_.pous)
            for (const auto& v : p.vars)
                if (v.persistent) persistents.push_back(v.name);
        for (const auto& n : persistentNames) persistents.push_back(n);
        std::sort(persistents.begin(), persistents.end());
        persistents.erase(std::unique(persistents.begin(), persistents.end()),
                          persistents.end());
        interp_.SetPersistentVars(std::move(persistents));
    }

    // 定位变量登记：名字读写因此穿过 I/O 映像，与同一格的其它写法共用存储单元。
    // 顺带把地址区间冲突在这里报出来（%MW0 与 %MB0 重叠是合法视图，不是错误；
    // 错误是**同一格被两个不同宽度的名字声明**这类自相矛盾，交给 DirectAddr 判）。
    for (const auto& [nm, addr] : addrBindings)
        interp_.BindDirectAddress(nm, addr);

    // 未完成定位（AT %I* 一类）：标准把"补哪个偏移"交给软件配置，编译侧不绑定，
    // 所以这里必须让操作者看见 —— 否则"声明了输入变量却永远读不到板"是静默的。
    if (!incompleteLocs.empty()) {
        std::string list;
        for (const auto& t : incompleteLocs) list += (list.empty() ? "" : ", ") + t;
        Log("未完成定位变量 " + std::to_string(incompleteLocs.size()) + " 个（" + list +
            "）：区已定、偏移待组态补，当前按普通内部变量运行，不与过程映像交换");
    }

    // 符号表/全局变量初始 0（其余变量按需自动创建）；同时登记各来源的变量类型
    for (const auto& p : project_.pous) {
        if (p.language == PouLanguage::Ld) {
            for (const auto& s : p.ir.symbols) {
                interp_.InitVar(s.name, 0);
                setType(s.name, s.type);  // LD 符号历史类型形态 "bool"/"int"
            }
        }
    }
    for (const auto& v : project_.globals) {
        interp_.InitVar(v.name, v.init);
        setType(v.name, v.type);
    }
    for (const auto& p : project_.pous)
        for (const auto& v : p.vars) setType(v.name, v.type);
    // FBD 有状态块的跨周期内部量：类型已在编译各 FBD 段时登记（setType），这里补
    // 建槽位，让上位机在扫描线程启动前读写就能命中（否则首写被"只写已存在槽位"
    // 守卫静默跳过，与 ioBit/轴状态同一个道理）。名字都带 $ 前缀，不与工程声明
    // 的变量重名，也就不进跨 POU 重名检查。
    for (const auto& n : fbdStateVarNames) interp_.InitVar(n, 0);
    // IO 位与轴状态变量是程序的已知外部变量：加载期预建槽位，上位机
    //（LA1/Modbus/OPC UA）在扫描线程启动前读写才命中 —— 否则槽位要等首个扫描
    // 周期注入反馈才创建，SetVars 的"只写已存在槽位"守卫会把首写静默跳过。
    for (const auto& b : project_.ethercat.ioBits) {
        interp_.InitVar(b.name, 0);
        setType(b.name, "BOOL");
    }
    for (const auto& a : project_.ethercat.axes) {
        const auto names = AxisStatusVars(a.name);
        for (size_t i = 0; i < names.size(); ++i) {
            // names: 0=_ACT_POS 1=_ACT_SPD（32 位反馈量），2..5 = 忙/完/错/回零完成
            interp_.InitVar(names[i], 0);
            setType(names[i], i < 2 ? "DINT" : "BOOL");
        }
    }
    // MC_* 轴/轴组引用实例：工程每配置一个轴/组就给一个同名全局结构实例，
    // 槽位按结构体扁平名 "<name>.<Field>" 落。Id 装载期写死为配置下标（用户手改
    // 以工程配置为准覆盖）；bSim 跟随 --fake（MC FB 据此选仿真/真实后端行为）。
    for (size_t i = 0; i < project_.ethercat.axes.size(); ++i) {
        const std::string& nm = project_.ethercat.axes[i].name;
        interp_.InitVar(nm + ".Id", static_cast<long long>(i));
        interp_.InitVar(nm + ".bSim", fakeMode_ ? 1 : 0);
        setType(nm, "AXIS_REF");
        setType(nm + ".Id", "DINT");
        setType(nm + ".bSim", "BOOL");
    }
    for (size_t i = 0; i < project_.ethercat.groups.size(); ++i) {
        const std::string& nm = project_.ethercat.groups[i].name;
        interp_.InitVar(nm + ".Id", static_cast<long long>(i));
        setType(nm, "AXIS_GROUP_REF");
        setType(nm + ".Id", "DINT");
    }

    // ---- VAR_ACCESS / VAR_CONFIG 落地（此时段表与类型表都已建齐）----
    if (hasCfg) {
        // 点分路径可能落在 FB 实例的状态上：StLink 把实例变量拼成 "实例_变量"，
        // 所以两种拼法都试，认得哪个用哪个；都不认得就是路径写错，点名而不是
        // 悄悄建一个 0 槽（那等于把错拼写成"存在但恒零"的变量）。
        auto resolveVar = [&](const std::string& path) {
            if (interp_.KnownVar(path)) return path;
            for (size_t dot = path.find('.'); dot != std::string::npos;
                 dot = path.find('.', dot + 1)) {
                const std::string alt = path.substr(0, dot) + "_" + path.substr(dot + 1);
                if (interp_.KnownVar(alt)) return alt;
            }
            return std::string();
        };
        for (const auto& a : allAccesses) {
            const std::string target = resolveVar(structPath(a.path));
            if (target.empty()) {
                std::fprintf(stderr, "配置:%d:%d: 访问 '%s' 的目标 '%s' 不是已知变量\n",
                             a.line, a.col, a.name.c_str(), a.path.c_str());
                return 5;
            }
            const auto vt = varTypes_.find(target);
            if (vt != varTypes_.end() && NormIecType(vt->second) != NormIecType(a.type)) {
                std::fprintf(stderr,
                             "配置:%d:%d: 访问 '%s' 声明为 %s，目标 '%s' 是 %s"
                             "（IEC 要求访问类型与目标一致）\n",
                             a.line, a.col, a.name.c_str(), a.type.c_str(),
                             target.c_str(), vt->second.c_str());
                return 5;
            }
            interp_.BindAlias(a.name, target, a.readOnly);
            setType(a.name, a.type);   // 上位机/Modbus 按访问名判类型
        }
        for (const auto& v : allVarConfigs) {
            if (v.addr.empty()) {
                std::fprintf(stderr, "配置:%d:%d: VAR_CONFIG 条目 '%s' 必须带 AT 直接变量\n",
                             v.line, v.col, v.path.c_str());
                return 5;
            }
            const std::string target = resolveVar(structPath(v.path));
            if (target.empty()) {
                std::fprintf(stderr, "配置:%d:%d: VAR_CONFIG 的目标 '%s' 不是已知变量\n",
                             v.line, v.col, v.path.c_str());
                return 5;
            }
            // 与 `x AT %MW0` 同一条机制：名字与地址是同一格的两个句柄，写哪边都算
            interp_.BindDirectAddress(target, v.addr);
            if (v.hasInit) interp_.SetVar(target, v.init.AsInt());
        }
        if (!allAccesses.empty() || !allVarConfigs.empty())
            Log("配置: VAR_ACCESS " + std::to_string(allAccesses.size()) + " 条、VAR_CONFIG " +
                std::to_string(allVarConfigs.size()) + " 条已绑定");
    }

    // 运行期故障同时进诊断缓冲区：纯文本日志只能"人读一遍"，进缓冲区之后上位机
    // 才能按码/级别过滤、确认、清除。code 用 1000+op 号，同因同码便于合并计数。
    interp_.SetWarnSink([this](const std::string& m) {
        Log("警告: 解释器 " + m, kLogWarning, kDiagApp, "interpreter");
        int op = 0;
        if (m.compare(0, 3, "op=") == 0) {
            const std::size_t sp = m.find(' ');
            if (sp != std::string::npos) op = std::atoi(m.substr(3, sp - 3).c_str());
        }
        PushDiag(1000 + op, kDiagWarning, kDiagApp, m, "interpreter");
    });
    // 网络组态驱动先起：Modbus/EtherNet/IP/Melsec 主站与从站的通道要在下面
    // ApplyIoConfig 合成有效映射表之前就位（驱动起不来只记日志，不阻断装载）。
    // skipNetwork（在线修改的预编译）：现场的驱动归正在运行的引擎管，这里不能再起
    // 一套 —— 同一个从站会收到双份轮询，监听端口也bind 不上去。
    std::string netErr;
    if (!skipNetwork) {
        if (!net_.Setup(project_.network, netErr) && !netErr.empty()) {
            Log("网络组态: " + netErr);
        }
        Log("网络组态: 驱动 " + std::to_string(net_.ActiveDriverCount()) + " 个、数据链接 " +
            std::to_string(net_.Bindings().size()) + " 条（驱动明细见上一行）");
    } else {
        Log("网络组态: 预编译模式，不启动驱动（现场驱动由运行中的引擎继续持有）");
    }
    // 按工程 io 段接上"对面"：解释器每个周期头灌输入、周期尾推输出
    ApplyIoConfig();
    // 按工程 memory 段给 %M/%I/%Q 定容并实算各区已用（记忆区划分）
    if (!ApplyMemoryConfig()) return 6;
    // 位宽补注：SHL/SHR/ROL/ROR/按位 NOT 必须在**操作数声明位宽**内回绕（IEC 61131-3
    // 结果类型 = 操作数类型）。ST 段在编译期就带上了位宽；LD 段现在也在产码期带上
    // （intcode.cpp 按宿主递进的声明表填 literal），这里只对带不上宽度的段兜底 ——
    // FBD 的图元只存变量名，编译期拿不到声明类型。
    // 不补的话 `w : WORD; w := SHL(w,1)` 会在 64 位存储槽上一路涨到 2^16 以上。
    {
        std::map<std::string, int> bits;
        auto addBits = [&bits](const std::string& n, const std::string& t) {
            if (n.empty()) return;
            const StBasicType bt = StClassifyBasic(NormIecType(t));
            const StBasicTypeInfo* info = StFindBasic(bt);
            // 位串/整型才有位宽；BOOL 记 1 位（按位 NOT 在 1 位上等价逻辑非）。
            // 实型/字符串/时间族不参与——它们的移位在编译期就被拒了。
            if (info == nullptr || info->isReal || info->isString ||
                StIsTimeFamily(bt)) return;
            bits.emplace(n, info->bits);
        };
        for (const auto& v : project_.globals) addBits(v.name, v.type);
        for (const auto& p : project_.pous)
            for (const auto& v : p.vars) addBits(v.name, v.type);
        // ST POU 的声明在源码里，varTypes_ 是装载期登记好的那份（含 FB 实例派生名）
        for (const auto& [n, t] : varTypes_) addBits(n, t);
        std::size_t nOps = 0;
        for (auto& seg : segments) nOps += StAnnotateOpBits(seg, bits);
        if (nOps > 0)
            Log("位宽补注: " + std::to_string(nOps) +
                " 处移位/旋转/按位取反按声明位宽计算");
    }
    // 残留调用复检：解释器没有 OP_ST_CALL 的 case，任何没被 ExpandStCalls 展开
    // 掉的调用都会在扫描期落到"未知 Op 停段"——工程一个 FB/FUNCTION 都没有时，
    // 五处装载期展开点全部被 `!linkedPous.empty()` 短路，这里的兜底扫描就是
    // 唯一能把它在装载期点名的地方（引用未定义 POU、形参不匹配的静默通过路径）。
    {
        for (std::size_t si = 0; si < segments.size(); ++si) {
            for (const IrOp& op : segments[si]) {
                if (op.op != ir::OP_ST_CALL || op.literal != 0) continue;
                std::fprintf(stderr,
                             "%s: POU 调用 '%s' 未被展开（引用了未定义的 "
                             "FB/FUNCTION，或装载期链接被跳过），拒绝装载\n",
                             segmentPous[si].c_str(), op.name1.c_str());
                rc = 3;
            }
        }
        if (rc != 0) return rc;
    }
    // 原生编译要在 move 之前做：编译器需要读全部段的 Op（它对 segments 只读）。
    // 失败即 nativeReady_ = false，后面三个执行入口原样走解释器 —— 装载流程
    // 不会因为"这台机器没有 C 编译器"而失败。
    nativeReady_.store(TryBuildNative(segments), std::memory_order_release);
    // 段表打印每条段的 Op 数：上位机的断点坐标是 (seg,pc)，而它折这个坐标用的是
    // 自己那份编译产物。两边段长不一致时，断点会"发得出去、永远不停"或停错指令，
    // 症状与断点本身坏掉一模一样 —— 没有这一行，这类错位只能靠猜（见盘点 §61 批BO #12）。
    {
        std::string segTable;
        for (std::size_t si = 0; si < segments.size(); ++si) {
            if (si != 0) segTable += ", ";
            segTable += segmentPous[si] + "#" + std::to_string(segments[si].size());
        }
        Log("段表: " + segTable);
    }
    // 缓存已展开的用户 FUNCTION 入口，供监视/报警/Trace 表达式求值无副作用调用。
    userFunctions_.clear();
    for (const auto& kv : linkedPous) {
        const std::string& pname = kv.first;
        const StLinkedPou& lp = kv.second;
        if (!lp.isFunction || lp.declarationOnly || lp.ops.empty() || lp.retVar.empty())
            continue;
        std::vector<IrOp> fnOps = lp.ops;
        std::vector<StLinkError> fnLinkErrs;
        if (!ExpandStCalls(fnOps, linkedPous, &fnLinkErrs)) continue;
        // 含残留未展开调用或输出/输入输出形参的函数跳过，保持表达式求值纯只读语义。
        if (!lp.outputs.empty() || !lp.inOuts.empty()) continue;
        UserFuncEntry entry;
        entry.origName = pname;
        entry.inputs = lp.inputs;
        entry.sharedVars = lp.sharedVars;
        entry.retVar = lp.retVar;
        const auto fbit = fbVarTypes_.find(pname);
        if (fbit != fbVarTypes_.end()) {
            const auto rtit = fbit->second.find(lp.retVar);
            if (rtit != fbit->second.end()) entry.retType = rtit->second;
        }
        entry.ops = std::move(fnOps);
        std::string upName;
        upName.reserve(pname.size());
        for (char c : pname) upName.push_back(static_cast<char>(std::toupper((unsigned char)c)));
        userFunctions_[std::move(upName)] = std::move(entry);
    }

    interp_.SetSegments(std::move(segments));
    BuildSchedule(segmentPous);
    // 任务表换了之后重新解析 Trace 的任务绑定（名字 -> 下标）。配置可能先于装载到达
    //（上位机先下发 SetTrace），所以两处都要解析，不能只在 ConfigureTrace 里做。
    ResolveTraceTasks();
    // 标准库定时器的时间源：逻辑时钟按**基周期**推进（有任务表时是最快任务的周期）
    interp_.SetCycleTimeUs(BasePeriodUs());
    // ST 里 `T1.STOP()/START()/RESET()` 的执行通道：解释器不懂调度，服务由这里转发。
    // 回调在扫描线程里跑，而三个入口只是往原子位图里记请求（扫描线程每拍开头落地），
    // 所以自等/交叉线程调都不会撞 schedTasks_。
    interp_.SetTaskControl([this](const std::string& n, int which) {
        switch (which) {
            case 0: return StopTask(n);
            case 1: return StartTask(n);
            case 2: return ResetTask(n);
            default: return false;
        }
    });

    axisVars_.clear();
    axisVarSlots_.clear();
    for (const auto& a : project_.ethercat.axes) {
        axisVars_.push_back(AxisStatusVars(a.name));
        axisVarSlots_.push_back({-2, -2, -2, -2, -2, -2});
    }
    BuildMotionLayer();
    // 记住工程源码：有了它，之后（下载成功/在线修改时）才能把当前程序落盘成
    // 启动工程。下载路径会再用 SetBootProjectText 覆盖一次（下发文本才是权威），
    // 这里兜住"用 --project 直接启动"的场景 —— 否则那种启动方式没有文本可持久化。
    {
        std::ifstream srcf(path, std::ios::binary);
        if (srcf) {
            std::ostringstream ss;
            ss << srcf.rdbuf();
            bootProjectText_ = ss.str();
        }
    }
    // 冷/热复位基准（初值已落地、扫描还没开始，此刻拍下的就是"刚下载完"的状态）
    CaptureColdValues();
    // 保持区：有 boot 保持区就恢复 RETAIN / PERSISTENT 现值，没有就从初值起步
    //（不阻断装载）。已持 varsMtx_，调用不重入锁的 *Locked 内部版本避免自死锁。
    RestoreRetainFromBootLocked();
    RestorePersistentFromBootLocked();
    // Alarm definitions are swapped in with the project: runtime state and history restart
    // (the old project's alarm names do not correspond to the new one, so keeping them would
    // mean "something is active, but no configuration explains it").
    alarms_.Configure(project_.alarms);
    loaded_.store(true, std::memory_order_release);
    loadGen_.fetch_add(1, std::memory_order_release);  // 地址空间/映射表派生产物据此判断要不要刷新
    return 0;
}

std::map<std::string, long long> RuntimeEngine::VarsSnapshot() {
    std::lock_guard<std::mutex> lk(varsMtx_);
    // 整数视图：浮点槽按 AsInt 呈现（刀2 会把快照扩成带 kind 的结构，届时
    // 监视表与方块值芯片才需要区分小数显示）。直接寻址单元住在 I/O 映像里，
    // 必须一起出行，否则 %MW0 一类在监视表/上位机侧整个消失。
    return interp_.IntSnapshot();
}

std::map<std::string, IrValue> RuntimeEngine::VarValues() {
    std::lock_guard<std::mutex> lk(varsMtx_);
    // 与 VarsSnapshot 同一把锁、同一份数据，只是保留值形态（Int/Real/Str）——
    // Modbus 读保持寄存器、OPC UA 读节点需要知道是整数还是浮点/字符串
    return interp_.ValueSnapshot();
}

std::map<std::string, IrValue> RuntimeEngine::VarValues(
    const std::vector<std::string>& names) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    std::map<std::string, IrValue> out;
    for (const auto& n : names) {
        IrValue v;
        if (TryGetValueLocked(n, v)) out.emplace(n, std::move(v));
    }
    return out;
}

bool RuntimeEngine::TryGetValueLocked(const std::string& name, IrValue& out) {
    if (!interp_.KnownVar(name)) return false;
    const std::string aliasTarget = interp_.AliasTarget(name);
    const std::string& target = aliasTarget.empty() ? name : aliasTarget;
    if (interp_.IsDirectName(target)) {
        out = IrValue(interp_.GetVar(name));
        return true;
    }
    const int slot = interp_.SlotIndexOf(target);
    if (slot < 0 || static_cast<std::size_t>(slot) >= interp_.VarSlotCount()) return false;
    out = interp_.VarSlotValue(static_cast<std::size_t>(slot));
    return true;
}

bool RuntimeEngine::TryGetValue(const std::string& name, IrValue& out) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    return TryGetValueLocked(name, out);
}

std::size_t RuntimeEngine::ProgramCount() const {
    std::lock_guard<std::mutex> lk(varsMtx_);
    return project_.ProgramOrder().size();
}

std::size_t RuntimeEngine::PouCount() const {
    std::lock_guard<std::mutex> lk(varsMtx_);
    return project_.pous.size();
}

bool RuntimeEngine::AtomicUpdateValues(
    const std::vector<std::string>& names,
    const std::function<bool(const std::map<std::string, IrValue>& current,
                             std::map<std::string, IrValue>& updates)>& fn) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    std::map<std::string, IrValue> current;
    for (const auto& n : names) {
        IrValue v;
        if (TryGetValueLocked(n, v)) current.emplace(n, std::move(v));
    }
    std::map<std::string, IrValue> updates;
    if (!fn(current, updates)) return false;
    if (!updates.empty()) SetValuesLocked(updates, nullptr);
    return true;
}

std::uint64_t RuntimeEngine::UptimeMs() const {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - born_)
            .count());
}

// ---- Trace 采样记录 ----
//
// 采样点在 DoScanCycle / SingleCycle 的**锁内末尾**（执行完、输出已推）。不放在
// ScanLoop 里是因为那里锁已经放了：上位机写值或下一拍已经开始，采到的会是撕裂值。
//
// 一个应用可以有多个具名对象。绑定了任务的通道改在**该任务激活完**时采（见
// RunScheduledCycle），抽点按该任务的激活次数算 —— 多任务工程里慢任务不会再被
// 采成一串"同一个值重复 N 次"的点。

namespace {

std::string TraceTrim(const std::string& s)
{
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

bool TraceSameName(const std::string& a, const std::string& b)
{
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

}  // namespace

RuntimeEngine::TraceChannel* RuntimeEngine::FindTraceChannel(const std::string& name)
{
    const std::string clean = TraceTrim(name);
    if (clean.empty()) return traces_.empty() ? nullptr : &traces_.front();
    for (auto& ch : traces_)
        if (TraceSameName(ch.name, clean)) return &ch;
    return nullptr;
}

void RuntimeEngine::ResolveTraceTasks()
{
    for (auto& ch : traces_) {
        ch.taskIdx = -1;
        const std::string want = TraceTrim(ch.rec.Config().task);
        if (want.empty()) continue;
        for (std::size_t i = 0; i < schedTasks_.size(); ++i) {
            if (TraceSameName(schedTasks_[i].name, want)) {
                ch.taskIdx = static_cast<int>(i);
                break;
            }
        }
        // A typo here would silently sample at the base cycle, which looks like "the rate
        // setting does nothing" - name it once instead.
        if (ch.taskIdx < 0 && !ch.taskWarned) {
            ch.taskWarned = true;
            Log("Trace[" + ch.name + "]: 绑定的任务「" + want +
                    "」不存在，改按基周期采样",
                kLogWarning, kDiagSystem, "runtime");
        }
    }
}

void RuntimeEngine::ConfigureTrace(const TraceConfig& cfg) {
    ConfigureTrace("Trace", cfg);
}

void RuntimeEngine::ConfigureTrace(const std::string& name, const TraceConfig& cfg) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    const std::string clean = TraceTrim(name).empty() ? std::string("Trace") : TraceTrim(name);
    TraceChannel* ch = FindTraceChannel(clean);
    if (ch == nullptr) {
        constexpr std::size_t kMaxTraceChannels = 32;
        if (traces_.size() >= kMaxTraceChannels) {
            Log("Trace: 已达最大对象数上限（32），忽略新增「" + clean + "」",
                kLogWarning, kDiagSystem, "runtime");
            return;
        }
        traces_.push_back(TraceChannel{});
        ch = &traces_.back();
    }
    ch->name = clean;
    ch->rec.Configure(cfg);
    ch->exprWarned = false;
    ResolveTraceTasks();

    const TraceConfig& c = ch->rec.Config();
    // 不在声明表里的名字不拒绝整份配置，只点名：改程序时临时换掉一个变量名是常态，
    // 为此让整份采样配置失效会逼着人每次先看一遍声明表。
    std::string missing;
    for (const auto& n : c.vars)
        if (!interp_.KnownVar(n)) missing += (missing.empty() ? "" : ", ") + n;
    if (!c.triggerVar.empty() && !interp_.KnownVar(c.triggerVar)) {
        // 触发变量常常也是采样列：已经列过就别再报一遍（否则日志里是 "N, N"）。
        bool listed = false;
        for (const auto& n : c.vars)
            if (n == c.triggerVar) {
                listed = true;
                break;
            }
        if (!listed) missing += (missing.empty() ? "" : ", ") + c.triggerVar;
    }

    // %g keeps the log readable (80 instead of 80.000000); the exact threshold is in the
    // config echo, not in the log line.
    auto num = [](double v) {
        char buf[40];
        std::snprintf(buf, sizeof(buf), "%g", v);
        return std::string(buf);
    };
    std::string trigDesc = "无";
    if (!c.triggerExpr.empty()) {
        trigDesc = "表达式 " + c.triggerExpr;
        if (c.triggerHysteresis > 0.0) trigDesc += "（回差 " + num(c.triggerHysteresis) + "）";
    } else if (!c.triggerVar.empty()) {
        trigDesc = c.triggerVar + "/" + TraceEdgeName(c.triggerEdge);
        const TraceEdge e = c.triggerEdge;
        if (e == TraceEdge::Above || e == TraceEdge::Below) {
            trigDesc += " " + num(c.triggerLevel);
        } else if (e == TraceEdge::Equal) {
            trigDesc += " " + num(c.triggerLevel) + " ±" + num(c.triggerTolerance);
        }
        if (c.triggerHysteresis > 0.0) trigDesc += " 回差 " + num(c.triggerHysteresis);
    }
    const std::string rate =
        c.task.empty()
            ? ("每 " + std::to_string(c.decimation) + " 个基周期采一点")
            : ("任务「" + c.task + "」每 " + std::to_string(c.decimation) + " 次激活采一点");
    Log("Trace[" + ch->name + "]: 配置 " + std::to_string(c.vars.size()) + " 个变量，" +
        rate + "，容量 " + std::to_string(c.capacity) + " 点，触发 " + trigDesc);
    if (!missing.empty())
        Log("Trace[" + ch->name + "]: 这些名字当前不在声明表里，对应采样列将为空：" +
                missing,
            kLogWarning, kDiagSystem, "runtime");
}

bool RuntimeEngine::RemoveTrace(const std::string& name) {
    const std::string clean = TraceTrim(name);
    if (clean.empty()) return false;   // 不拿"空名字"当"删第一个"
    std::lock_guard<std::mutex> lk(varsMtx_);
    for (auto it = traces_.begin(); it != traces_.end(); ++it) {
        if (TraceSameName(it->name, clean)) {
            traces_.erase(it);
            Log("Trace[" + clean + "]: 已删除该对象（设备侧采样数据一并丢弃）");
            return true;
        }
    }
    return false;
}

std::vector<std::string> RuntimeEngine::TraceNames() {
    std::lock_guard<std::mutex> lk(varsMtx_);
    std::vector<std::string> out;
    out.reserve(traces_.size());
    for (const auto& ch : traces_) out.push_back(ch.name);
    return out;
}

void RuntimeEngine::SetTraceArmed(bool on) { SetTraceArmed(std::string(), on); }

void RuntimeEngine::SetTraceArmed(const std::string& name, bool on) {
    std::size_t n = 0;
    bool now = false;
    std::string who;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        TraceChannel* ch = FindTraceChannel(name);
        if (ch != nullptr) {
            ch->rec.SetArmed(on);
            n = ch->rec.Size();
            now = ch->rec.Armed();
            who = ch->name;
        }
    }
    if (who.empty()) {
        Log("Trace: 没有可操作的采样对象（" + TraceTrim(name) + "）", kLogWarning,
            kDiagSystem, "runtime");
        return;
    }
    Log("Trace[" + who + "]: " + (now ? "开始记录" : "停止记录") + "（已有 " +
        std::to_string(n) + " 点）");
}

void RuntimeEngine::ClearTrace() { ClearTrace(std::string()); }

void RuntimeEngine::ClearTrace(const std::string& name) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    if (TraceChannel* ch = FindTraceChannel(name)) ch->rec.Clear();
}

std::size_t RuntimeEngine::TraceSize() { return TraceSize(std::string()); }

std::size_t RuntimeEngine::TraceSize(const std::string& name) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    TraceChannel* ch = FindTraceChannel(name);
    return ch == nullptr ? 0 : ch->rec.Size();
}

RuntimeEngine::TraceSnapshot RuntimeEngine::TraceState(std::size_t maxN) {
    return TraceState(std::string(), maxN);
}

RuntimeEngine::TraceSnapshot RuntimeEngine::TraceState(const std::string& name,
                                                       std::size_t maxN) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    TraceSnapshot s;
    s.name = TraceTrim(name);
    TraceChannel* ch = FindTraceChannel(name);
    if (ch == nullptr) return s;   // exists=false：设备上没有这个对象
    s.exists = true;
    s.name = ch->name;
    s.config = ch->rec.Config();
    s.armed = ch->rec.Armed();
    s.triggered = ch->rec.Triggered();
    s.triggerCycle = ch->rec.TriggerCycle();
    s.triggerCount = ch->rec.TriggerCount();
    s.total = ch->rec.Size();
    s.points = maxN == 0
                   ? std::vector<TracePoint>(ch->rec.Points().begin(),
                                             ch->rec.Points().end())
                   : ch->rec.Tail(maxN);
    return s;
}

std::string RuntimeEngine::TraceCsv() { return TraceCsv(std::string()); }

std::string RuntimeEngine::TraceCsv(const std::string& name) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    TraceChannel* ch = FindTraceChannel(name);
    return ch == nullptr ? std::string() : ch->rec.ToCsv();
}

bool RuntimeEngine::ReadTraceVarLocked(const std::string& name, double* out) {
    // KnownVar 先判：GetVar/GetReal 都是"读即建 0"，不判会凭一个拼错的名字造出
    // 幽灵槽，之后快照/监视表里就多一个永远 0 的变量（PollEventTasks 同一条纪律）。
    if (out == nullptr || !interp_.KnownVar(name)) return false;
    const auto vt = varTypes_.find(name);
    if (vt != varTypes_.end() && (vt->second == "REAL" || vt->second == "LREAL"))
        *out = interp_.GetReal(name);
    else
        *out = static_cast<double>(interp_.GetVar(name));
    return true;
}

int RuntimeEngine::EvalUserFunctionLocked(const std::string& name,
                                          const std::vector<expreval::Value>& args,
                                          expreval::Value& out, std::string& why) {
    std::string up;
    up.reserve(name.size());
    for (char c : name) up.push_back(static_cast<char>(std::toupper((unsigned char)c)));
    const auto it = userFunctions_.find(up);
    if (it == userFunctions_.end()) return 0;
    const UserFuncEntry& fn = it->second;
    if (args.size() != fn.inputs.size()) {
        why = "用户函数 '" + fn.origName + "' 需要 " + std::to_string(fn.inputs.size()) +
              " 个参数，实际给了 " + std::to_string(args.size()) + " 个";
        return -1;
    }
    IrInterpreter scratch;
    scratch.SetSegments({fn.ops});
    // 全局/外部变量只读快照：不回写主解释器，保证表达式求值无副作用。
    for (const std::string& sv : fn.sharedVars) {
        IrValue val;
        if (!TryGetValueLocked(sv, val)) continue;
        if (val.IsReal())
            scratch.SetReal(sv, val.AsReal());
        else if (val.IsStr())
            scratch.SetStr(sv, val.AsStr(), 0);
        else
            scratch.SetVar(sv, val.AsInt());
    }
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& param = fn.inputs[i];
        const expreval::Value& a = args[i];
        if (a.kind == expreval::Kind::Real)
            scratch.SetReal(param, a.d);
        else if (a.kind == expreval::Kind::Str)
            scratch.SetStr(param, a.s, 0);
        else
            scratch.SetVar(param, a.i);
    }
    const StBasicType retBasic = StClassifyBasic(fn.retType);
    if (retBasic == StBasicType::Real || retBasic == StBasicType::Lreal)
        scratch.SetReal(fn.retVar, 0.0);
    else if (retBasic == StBasicType::String || retBasic == StBasicType::Wstring ||
             retBasic == StBasicType::Lstring || retBasic == StBasicType::Char ||
             retBasic == StBasicType::Wchar)
        scratch.SetStr(fn.retVar, std::string(), 0);
    else
        scratch.SetVar(fn.retVar, 0);

    scratch.RunSegmentOnce(0);

    const int slot = scratch.SlotIndexOf(fn.retVar);
    if (slot < 0 || static_cast<std::size_t>(slot) >= scratch.VarSlotCount()) {
        out = expreval::Value::Int(0);
        return 1;
    }
    const IrValue& rv = scratch.VarSlotValue(static_cast<std::size_t>(slot));
    if (retBasic == StBasicType::Bool)
        out = expreval::Value::Bool(rv.AsInt() != 0);
    else if (retBasic == StBasicType::Real || retBasic == StBasicType::Lreal || rv.IsReal())
        out = expreval::Value::Real(rv.AsReal());
    else if (retBasic == StBasicType::String || retBasic == StBasicType::Wstring ||
             retBasic == StBasicType::Lstring || retBasic == StBasicType::Char ||
             retBasic == StBasicType::Wchar || rv.IsStr())
        out = expreval::Value::Str(rv.AsStr());
    else
        out = expreval::Value::Int(rv.AsInt());
    return 1;
}

bool RuntimeEngine::EvalBoolExprLocked(const std::string& expr, bool& out,
                                       std::string& why) {
    out = false;
    why.clear();
    // 变量按声明类型取值：BOOL 必须保持 BOOL，否则 NOT/AND 在表达式层会被当成
    // 数值运算拒掉；REAL 走 GetReal（GetVar 是截断视图）；字符串族走 GetStr。
    const auto lookup = [this](const std::string& name, expreval::Value& v) -> bool {
        if (!interp_.KnownVar(name)) return false;
        std::string type;
        if (const auto it = varTypes_.find(name); it != varTypes_.end()) type = it->second;
        switch (StClassifyBasic(type)) {
            case StBasicType::Bool:
                v = expreval::Value::Bool(interp_.GetVar(name) != 0);
                return true;
            case StBasicType::Real:
            case StBasicType::Lreal:
                v = expreval::Value::Real(interp_.GetReal(name));
                return true;
            case StBasicType::String:
            case StBasicType::Char:
            case StBasicType::Wstring:
            case StBasicType::Wchar:
            case StBasicType::Lstring:
                v = expreval::Value::Str(interp_.GetStr(name));
                return true;
            default:
                v = expreval::Value::Int(interp_.GetVar(name));
                return true;
        }
    };
    // 声明类型查询：位串族按声明位宽回绕、转换族按目标位宽收尾都要它。
    // varTypes_ 的键与 lookup 查到的名字同一口径（解释器槽名）。
    const auto typeOf = [this](const std::string& name) -> std::string {
        const auto it = varTypes_.find(name);
        return it == varTypes_.end() ? std::string() : it->second;
    };
    const auto userCall = [this](const std::string& fnName,
                                 const std::vector<expreval::Value>& args,
                                 expreval::Value& fnOut, std::string& fnWhy) -> int {
        return EvalUserFunctionLocked(fnName, args, fnOut, fnWhy);
    };
    expreval::Value v;
    if (!expreval::Eval(expr, lookup, typeOf, userCall, v, why)) return false;
    // 结果必须是 BOOL：数值结果拿来当条件会引出"多少算真"的第二种口径
    //（监视表里 0/非 0，表达式里又一套），这里直接拒绝。
    if (v.kind != expreval::Kind::Bool) {
        why = "结果不是 BOOL";
        return false;
    }
    out = v.i != 0;
    return true;
}

bool RuntimeEngine::EvalAlarmSuppression(const std::string& expr, bool& suppressed) {
    std::string why;
    if (!EvalBoolExprLocked(expr, suppressed, why)) {
        suppressed = false;
        if (deactWarned_.insert(expr).second)
            Log("报警抑制表达式不可求值: " + expr + "（" + why + "），按不抑制处理",
                kLogWarning, kDiagSystem, "alarm");
        return false;
    }
    return true;
}

void RuntimeEngine::SampleTraceLocked(long long nowUs) {
    ++scanCycle_;
    // 绑定了任务的通道不在这里采：它们跟着自己任务的激活走（SampleTracesForTaskLocked）。
    for (auto& ch : traces_)
        if (ch.taskIdx < 0) SampleTraceChannelLocked(ch, scanCycle_, nowUs);
}

void RuntimeEngine::SampleTracesForTaskLocked(int taskIdx, long long tick,
                                              long long nowUs) {
    for (auto& ch : traces_)
        if (ch.taskIdx == taskIdx) SampleTraceChannelLocked(ch, tick, nowUs);
}

void RuntimeEngine::SampleTraceChannelLocked(TraceChannel& ch, long long tick,
                                             long long nowUs) {
    if (!ch.rec.Armed() || !ch.rec.ShouldSample(tick)) return;

    const TraceConfig& c = ch.rec.Config();
    std::vector<double> vals;
    vals.reserve(c.vars.size());
    for (const auto& n : c.vars) {
        double v = 0.0;
        // 读不到写 NaN：曲线在那里断开，CSV 那里留空 —— 比"记成 0"诚实得多，
        // 0 会被当成一次真实的读数拿去做判断。
        vals.push_back(ReadTraceVarLocked(n, &v) ? v : std::nan(""));
    }
    double trig = 0.0;
    if (!c.triggerExpr.empty()) {
        // The expression is evaluated here (the recorder stays free of the expression
        // engine). 1/0 are the BOOL states; NaN means "this sample cannot be judged"
        // (undefined name, division by zero, ...) and must not fake either state.
        bool holds = false;
        std::string why;
        if (EvalBoolExprLocked(c.triggerExpr, holds, why)) {
            trig = holds ? 1.0 : 0.0;
        } else {
            trig = std::nan("");
            if (!ch.exprWarned) {
                ch.exprWarned = true;
                Log("Trace[" + ch.name + "]: 触发表达式不可求值: " + c.triggerExpr + "（" +
                        why + "），这一拍按无法判断处理",
                    kLogWarning, kDiagSystem, "runtime");
            }
        }
    } else if (!c.triggerVar.empty() && !ReadTraceVarLocked(c.triggerVar, &trig)) {
        // An unreadable trigger variable becomes NaN, not 0: 0 is a real level that "below"
        // and "equal" would match immediately, and it would also look like a falling edge to
        // the edge kinds. NaN means "this cycle cannot be judged" for all of them.
        trig = std::nan("");
    }
    ch.rec.Push(tick, nowUs, std::move(vals), trig);
}

std::size_t RuntimeEngine::SetVars(const std::map<std::string, long long>& values,
                                   std::vector<std::string>* skipped) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    // 只写已存在的槽位：上位机写错名字时跳过而不是凭空造变量，
    // 否则变量表会被误写污染（快照/监视表出现幽灵变量）。
    std::size_t applied = 0;
    for (const auto& kv : values) {
        if (!interp_.KnownVar(kv.first)) {
            if (skipped != nullptr) skipped->push_back(kv.first);
            continue;
        }
        // 声明为 REAL/LREAL 的变量必须走 SetReal：SetVar 会把浮点槽整槽覆盖成
        // 整数形态，之后程序的浮点读写全部按整数承载，直到下一次浮点写才恢复。
        const auto vt = varTypes_.find(kv.first);
        if (vt != varTypes_.end() &&
            (vt->second == "REAL" || vt->second == "LREAL"))
            interp_.SetReal(kv.first, static_cast<double>(kv.second));
        else
            interp_.SetVar(kv.first, kv.second);
        applied++;
    }
    if (applied > 0) {
        std::string detail;
        for (const auto& kv : values)
            detail += kv.first + "=" + std::to_string(kv.second) + " ";
        Log("上位机写变量: " + detail);
    }
    return applied;
}

std::size_t RuntimeEngine::SetValues(const std::map<std::string, IrValue>& values,
                                     std::vector<std::string>* skipped) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    return SetValuesLocked(values, skipped);
}

std::size_t RuntimeEngine::SetValuesLocked(const std::map<std::string, IrValue>& values,
                                           std::vector<std::string>* skipped) {
    // 槽位形态说了算：REAL 槽收浮点（整数写入按 IEC 加宽），整型槽收整数，
    // 字符串槽收字符串并按**声明容量**截断（与程序内赋值同一条规则）。形态不符
    // 是双向的：数值写不进字符串槽、字符串也写不进数值槽，都点名进 skipped，
    // 不悄悄存个 0。同 SetVars 只写已存在槽位，上位机写错名字不凭空造变量。
    std::size_t applied = 0;
    for (const auto& kv : values) {
        IrValue curVal;
        if (!TryGetValueLocked(kv.first, curVal)) {
            if (skipped != nullptr) skipped->push_back(kv.first);
            continue;
        }
        const auto vt = varTypes_.find(kv.first);
        const std::string t = vt != varTypes_.end() ? vt->second : std::string();
        const bool declReal = (t == "REAL" || t == "LREAL");
        const bool declStr = !t.empty() &&
                             (t.compare(0, 6, "STRING") == 0 ||
                              t.compare(0, 7, "WSTRING") == 0 ||
                              t == "CHAR" || t == "WCHAR");
        const bool strSlot = declStr || (!declReal && curVal.IsStr());
        if (strSlot) {
            if (!kv.second.IsStr()) {
                if (skipped != nullptr) skipped->push_back(kv.first);
                continue;
            }
            interp_.SetStr(kv.first, kv.second.AsStr(), StrAuxForType(t));
            ++applied;
            continue;
        }
        if (kv.second.IsStr()) {   // 反向形态不符：字符串写数值槽
            if (skipped != nullptr) skipped->push_back(kv.first);
            continue;
        }
        if (declReal || curVal.IsReal()) {
            interp_.SetReal(kv.first, kv.second.AsReal());
        } else {
            interp_.SetVar(kv.first, kv.second.AsInt());
        }
        applied++;
    }
    if (applied > 0) {
        std::string detail;
        for (const auto& kv : values)
            detail += kv.first + "=" +
                      (kv.second.IsReal() ? std::to_string(kv.second.AsReal())
                                          : std::to_string(kv.second.AsInt())) +
                      " ";
        Log("上位机写变量(值形态): " + detail);
    }
    return applied;
}

// ---- 文本形式的写入（配方 / 只带文本的上位机）----
namespace {

std::string TextTrim(const std::string& s) {
    std::size_t b = 0;
    std::size_t e = s.size();
    while (b < e && (s[b] == ' ' || s[b] == '\t' || s[b] == '\r' || s[b] == '\n')) ++b;
    while (e > b && (s[e - 1] == ' ' || s[e - 1] == '\t' || s[e - 1] == '\r' ||
                     s[e - 1] == '\n'))
        --e;
    return s.substr(b, e - b);
}

std::string TextUpper(const std::string& s) {
    std::string up = s;
    for (char& c : up) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return up;
}

bool TextIsStringType(const std::string& up) {
    return up.compare(0, 6, "STRING") == 0 || up.compare(0, 7, "WSTRING") == 0 ||
           up == "CHAR" || up == "WCHAR";
}

// Radix forms first (IEC literals): 16#FF, 2#1010, 8#17, 0xFF, with an optional sign.
bool ParseRadixText(const std::string& text, long long& out) {
    std::size_t i = 0;
    bool neg = false;
    if (i < text.size() && (text[i] == '+' || text[i] == '-')) {
        neg = text[i] == '-';
        ++i;
    }
    int radix = 0;
    if (text.compare(i, 3, "16#") == 0) { radix = 16; i += 3; }
    else if (text.compare(i, 2, "2#") == 0) { radix = 2; i += 2; }
    else if (text.compare(i, 2, "8#") == 0) { radix = 8; i += 2; }
    else if (text.compare(i, 2, "0x") == 0 || text.compare(i, 2, "0X") == 0) {
        radix = 16;
        i += 2;
    }
    if (radix == 0 || i >= text.size()) return false;
    unsigned long long acc = 0;
    for (; i < text.size(); ++i) {
        const char c = text[i];
        int digit = -1;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        if (digit < 0 || digit >= radix) return false;
        acc = acc * static_cast<unsigned long long>(radix) +
              static_cast<unsigned long long>(digit);
    }
    out = neg ? -static_cast<long long>(acc) : static_cast<long long>(acc);
    return true;
}

bool ParsePlainInt(const std::string& text, long long& out) {
    if (text.empty()) return false;
    std::size_t i = 0;
    if (text[i] == '+' || text[i] == '-') ++i;
    if (i >= text.size()) return false;
    for (std::size_t k = i; k < text.size(); ++k)
        if (text[k] < '0' || text[k] > '9') return false;
    errno = 0;
    char* end = nullptr;
    const long long v = std::strtoll(text.c_str(), &end, 10);
    if (end == nullptr || *end != '\0' || errno == ERANGE) return false;
    out = v;
    return true;
}

bool ParseRealText(const std::string& text, double& out) {
    if (text.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const double v = std::strtod(text.c_str(), &end);
    if (end == nullptr || *end != '\0' || errno == ERANGE) return false;
    // strtod accepts "inf"/"nan"; a NaN setpoint is never what a recipe meant.
    if (!std::isfinite(v)) return false;
    out = v;
    return true;
}

// One value text -> the form the target slot takes. `type` is the declared type text
// (empty for a directly addressed unit or an element whose declaration is unknown, in
// which case the text itself decides int vs real).
bool ParseTextScalar(const std::string& raw, const std::string& type, IrValue& out,
                     std::string& why) {
    const std::string up = TextUpper(type);
    if (TextIsStringType(up)) {
        out = IrValue::FromStr(raw);   // verbatim: the slot truncates by capacity
        return true;
    }
    const std::string text = TextTrim(raw);
    if (text.empty()) {
        why = "空的数值";
        return false;
    }
    if (up == "BOOL") {
        const std::string t = TextUpper(text);
        if (t == "TRUE" || t == "1") { out = IrValue(1); return true; }
        if (t == "FALSE" || t == "0") { out = IrValue(0); return true; }
        why = "BOOL 只收 TRUE/FALSE/0/1";
        return false;
    }
    const bool wantsReal = up == "REAL" || up == "LREAL";
    long long iv = 0;
    if (ParseRadixText(text, iv)) {
        out = wantsReal ? IrValue::FromReal(static_cast<double>(iv)) : IrValue(iv);
        return true;
    }
    if (ParsePlainInt(text, iv)) {
        out = wantsReal ? IrValue::FromReal(static_cast<double>(iv)) : IrValue(iv);
        return true;
    }
    double dv = 0.0;
    if (ParseRealText(text, dv)) {
        if (!wantsReal && !up.empty()) {
            why = "整数变量不收小数（要写实数请用 REAL/LREAL 变量）";
            return false;
        }
        out = IrValue::FromReal(dv);
        return true;
    }
    why = "不是数字或布尔值";
    return false;
}

}  // namespace

std::size_t RuntimeEngine::SetTextValues(
    const std::map<std::string, std::vector<std::string>>& values,
    std::vector<std::pair<std::string, std::string>>* rejected) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    auto reject = [rejected](const std::string& name, const std::string& why) {
        if (rejected != nullptr) rejected->push_back({name, why});
    };
    auto writeOne = [this](const std::string& path, const std::string& type,
                           const IrValue& v) {
        if (TextIsStringType(TextUpper(type))) {
            interp_.SetStr(path, v.AsStr(), StrAuxForType(type));
            return;
        }
        if (type == "REAL" || type == "LREAL" || v.IsReal())
            interp_.SetReal(path, v.AsReal());
        else
            interp_.SetVar(path, v.AsInt());
    };
    std::size_t applied = 0;
    std::string logged;
    for (const auto& kv : values) {
        const std::string& name = kv.first;
        const std::vector<std::string>& texts = kv.second;
        if (texts.empty()) {
            reject(name, "没有给值");
            continue;
        }
        const auto vt = varTypes_.find(name);
        const std::string decl = vt != varTypes_.end() ? vt->second : std::string();
        // Aggregate first: an ARRAY/STRUCT root has no slot of its own, so the value
        // count is the whole story (one text per leaf, row-major).
        if (!decl.empty() && StIsAggregateType(types_, decl)) {
            std::vector<StTypeLeaf> leaves;
            std::string why;
            if (!StExpandTypeLeaves(types_, name, decl, leaves, why)) {
                reject(name, "展开不了：" + why);
                continue;
            }
            if (leaves.size() != texts.size()) {
                reject(name, "是聚合变量，需要 " + std::to_string(leaves.size()) +
                                 " 个值（按行主序），收到 " + std::to_string(texts.size()) +
                                 " 个");
                continue;
            }
            // Parse everything before writing anything: a bad element must not leave
            // the array half-updated (the caller cannot tell which half).
            std::vector<IrValue> parsed;
            parsed.reserve(leaves.size());
            std::string badLeaf;
            std::string badWhy;
            for (std::size_t i = 0; i < leaves.size(); ++i) {
                IrValue v;
                std::string w;
                if (!ParseTextScalar(texts[i], leaves[i].type, v, w)) {
                    badLeaf = leaves[i].path;
                    badWhy = w;
                    break;
                }
                parsed.push_back(std::move(v));
            }
            if (!badWhy.empty()) {
                reject(name, "元素「" + badLeaf + "」：" + badWhy);
                continue;
            }
            for (std::size_t i = 0; i < leaves.size(); ++i) {
                // No existence check here on purpose: an aggregate is stored as one slot
                // per element, created on first touch (the interpreter's OP_ELEM_* path
                // does exactly the same). The names come from the declared type, so this
                // cannot invent a variable - unlike a client-typed name.
                writeOne(leaves[i].path, leaves[i].type, parsed[i]);
            }
            ++applied;
            logged += name + "=" + std::to_string(leaves.size()) + "元素 ";
            continue;
        }
        if (texts.size() != 1) {
            reject(name, "是标量变量，只收一个值（收到 " + std::to_string(texts.size()) +
                             " 个）");
            continue;
        }
        if (!interp_.KnownVar(name)) {
            reject(name, "变量不存在（写值不创建槽位）");
            continue;
        }
        IrValue v;
        std::string why;
        if (!ParseTextScalar(texts[0], decl, v, why)) {
            reject(name, why);
            continue;
        }
        writeOne(name, decl, v);
        ++applied;
        logged += name + "=" + texts[0] + " ";
    }
    if (!logged.empty()) Log("上位机写变量(文本): " + logged);
    return applied;
}


// 声明类型文本 -> SetForce 的 slotForm（'r'/'s'/0）。判据与 SetValues 的分流同源：
// 按**声明类型**而不是槽位现状，否则没被程序写过浮点的 REAL 变量会被判成整数槽。
namespace {
char ForceFormOf(const std::string& t) {
    if (t == "REAL" || t == "LREAL") return 'r';
    if (t.empty()) return 0;
    if (t.compare(0, 6, "STRING") == 0 || t.compare(0, 7, "WSTRING") == 0 ||
        t == "CHAR" || t == "WCHAR")
        return 's';
    return 0;
}
}  // namespace

std::size_t RuntimeEngine::ForceValues(
    const std::map<std::string, IrValue>& values,
    std::vector<std::pair<std::string, std::string>>* rejected) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    // 使用 KnownVar 检查槽位/别名/直接寻址单元存在性，避免整表 ValueSnapshot 深拷贝。
    std::size_t applied = 0;
    for (const auto& kv : values) {
        if (!interp_.KnownVar(kv.first)) {
            if (rejected != nullptr)
                rejected->emplace_back(kv.first, "变量不存在（强制不创建槽位，与写值同一门禁）");
            continue;
        }
        const auto vt = varTypes_.find(kv.first);
        const std::string t = vt != varTypes_.end() ? vt->second : std::string();
        std::string why;
        if (!interp_.SetForce(kv.first, kv.second, why, StrAuxForType(t), ForceFormOf(t))) {
            if (rejected != nullptr) rejected->emplace_back(kv.first, why);
            continue;
        }
        ++applied;
        Log("强制下发: " + kv.first + " = " + FormatIecValueText(kv.second, t) +
            "（程序赋值/输入注入/上位机写值都不再改这一格，直到撤强制）");
    }
    return applied;
}

bool RuntimeEngine::ReleaseForce(const std::string& name) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    if (!interp_.ReleaseForce(name)) return false;
    const auto vt = varTypes_.find(name);
    Log("撤除强制: " + name + "（下一拍的输入注入/程序执行自然带回原值）" +
        (vt != varTypes_.end() ? "" : "（注意：该名字不在声明表里，可能访问的是别名）"));
    return true;
}

std::size_t RuntimeEngine::ReleaseAllForces() {
    std::lock_guard<std::mutex> lk(varsMtx_);
    const std::size_t n = interp_.ReleaseAllForces();
    if (n > 0) Log("撤除全部强制: " + std::to_string(n) + " 处");
    return n;
}

std::map<std::string, IrValue> RuntimeEngine::ForceTable() {
    std::lock_guard<std::mutex> lk(varsMtx_);
    return interp_.Forces();
}

std::vector<std::string> RuntimeEngine::RecentLog(std::size_t maxN) const {
    std::lock_guard<std::mutex> lk(logMtx_);
    if (maxN == 0 || logRing_.empty()) return {};
    const std::size_t take = std::min(maxN, logRing_.size());
    std::vector<std::string> out;
    out.reserve(take);
    for (auto it = logRing_.end() - static_cast<std::ptrdiff_t>(take);
         it != logRing_.end(); ++it)
        out.push_back(it->Render());
    return out;
}

std::vector<LogEntry> RuntimeEngine::RecentLogEntries(std::size_t maxN, unsigned levelMask,
                                                      int category,
                                                      const std::string& source,
                                                      std::uint64_t beforeSeq) const {
    std::lock_guard<std::mutex> lk(logMtx_);
    if (maxN == 0) return {};  // 与 RecentLog 同口径：0 条就是要 0 条，不是"全给"
    std::vector<LogEntry> pass;
    pass.reserve(logRing_.size());
    for (const auto& e : logRing_) {
        if (e.level < 0 || e.level >= 32 || (levelMask & (1u << e.level)) == 0u) continue;
        if (category >= 0 && e.category != category) continue;
        if (!source.empty() && e.source != source) continue;
        // 游标：只要更旧的那一段（"较旧一页"）。0 = 不限。
        if (beforeSeq != 0 && e.seq >= beforeSeq) continue;
        pass.push_back(e);
    }
    if (maxN >= pass.size()) return pass;
    return std::vector<LogEntry>(pass.end() - static_cast<std::ptrdiff_t>(maxN),
                                 pass.end());
}

std::vector<std::size_t> RuntimeEngine::LogLevelCounts(int category,
                                                       const std::string& source) const {
    std::vector<std::size_t> counts(5, 0);
    std::lock_guard<std::mutex> lk(logMtx_);
    for (const auto& e : logRing_) {
        if (category >= 0 && e.category != category) continue;
        if (!source.empty() && e.source != source) continue;
        if (e.level < 0 || e.level >= static_cast<int>(counts.size())) continue;
        ++counts[static_cast<std::size_t>(e.level)];
    }
    return counts;
}

std::vector<std::string> RuntimeEngine::LogSources() const {
    std::lock_guard<std::mutex> lk(logMtx_);
    std::vector<std::string> out;
    for (const auto& e : logRing_) {
        if (e.source.empty()) continue;
        if (std::find(out.begin(), out.end(), e.source) == out.end())
            out.push_back(e.source);
    }
    return out;
}

void RuntimeEngine::SetLogCapacity(std::size_t n) {
    if (n == 0) n = 1;  // 0 容量的环形缓冲写一条就丢一条，不是"不限"
    std::lock_guard<std::mutex> lk(logMtx_);
    logCapacity_ = n;
    // 缩小时丢最旧的：容量是"最多留多少条"，不是"下次写满了才生效"
    while (logRing_.size() > logCapacity_) logRing_.pop_front();
}

std::size_t RuntimeEngine::LogCapacity() const {
    std::lock_guard<std::mutex> lk(logMtx_);
    return logCapacity_;
}

std::pair<std::uint64_t, std::uint64_t> RuntimeEngine::LogSeqRange() const {
    std::lock_guard<std::mutex> lk(logMtx_);
    if (logRing_.empty()) return {0, 0};
    return {logRing_.front().seq, logRing_.back().seq};
}

void RuntimeEngine::SetFakeActionDelayUs(long long us) {
    fakeActionDelayUs_ = us;
    bridge_.FakeSetActionDelayUs(us);
    if (mcFake_) mcFake_->SetActionDelayUs(us);
}

bool RuntimeEngine::StartEtherCat(const std::string& adapter, std::string& err) {
    if (fakeMode_) {
        // fake 模拟：从站数取工程配置最大 slave+1，覆盖所有轴与 IO 位
        int maxSlave = 0;
        for (const auto& a : project_.ethercat.axes) maxSlave = std::max(maxSlave, a.slave);
        for (const auto& b : project_.ethercat.ioBits) maxSlave = std::max(maxSlave, b.slave);
        bridge_.SetFakeMode(true, maxSlave + 1);
        Log("EtherCAT fake 模拟模式: 不触碰真实硬件, 从站数=" + std::to_string(maxSlave + 1));
    }
    int slaveCount = 0;
    if (!bridge_.Init(adapter, slaveCount, err)) return false;
    Log("EtherCAT Init 成功: adapter=" + adapter + ", 从站数=" + std::to_string(slaveCount));

    for (const auto& a : project_.ethercat.axes) {
        // DC 同步周期必须传**纳秒**：SOEM 把这值直接写进 ESC 的 0x09A0/0x09A1
        // 周期寄存器（单位 ns），从站据此对齐 SYNC0。EffectiveCycleUs() 是微秒
        // （典型 1000 = 1ms），不乘 1000 会按 1µs 配 DC —— 比基周期快一千倍，
        // 从站跟不上就报同步丢失/丢步，多轴等距同步直接失效。
        // 处理顺序：本函数只登记参数，真正的 ec_configdc + ec_dcsync0 在
        // bridge_.Config() 里（Config 的末尾调 ConfigDC），顺序已正确。
        bridge_.SetDCParam(a.slave,
                           static_cast<unsigned>(EffectiveCycleUs()) * 1000u, 0);
        bridge_.SetHomeParam(a.slave, a.home.method, a.home.speedSwitch,
                             a.home.speedZero, a.home.acc);
    }
    bridge_.Config();
    bridge_.Loop();  // 只调用一次：内部起监控线程 + 8ms RT PDO 定时器，不阻塞

    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    bool allOp = false;
    while (std::chrono::steady_clock::now() < deadline) {
        if (bridge_.WaitRunStateAll()) { allOp = true; break; }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    if (allOp) {
        Log(std::string("EtherCAT: 全部从站进入 OPERATIONAL") + (fakeMode_ ? "（fake）" : ""));
    } else {
        std::string detail;
        for (size_t i = 0; i < project_.ethercat.axes.size(); ++i) {
            const auto& a = project_.ethercat.axes[i];
            detail += " " + a.name + "(slave " + std::to_string(a.slave) + ":OP=" +
                      (bridge_.IsReady(a.slave) ? "1" : "0") + ")";
        }
        Log("警告: 等待 5s 仍有从站未进入 OPERATIONAL，继续运行。" + detail,
            kLogWarning, kDiagComm, "ethercat");
    }

    ecatStarted_ = true;
    AttachMotionBackend();
    // 主站跑起来了才问得到各从站的位数：通道表越界在这里如实报，装载期不猜
    CheckIoMapBounds();
    return true;
}

void RuntimeEngine::AttachMotionBackend() {
    mcBackend_.reset();
    mcFake_.reset();
    mcDeferred_.reset();
    for (const auto& a : project_.ethercat.axes) bridge_.SetMode(a.slave, a.mode);
    // motion 层挂后端：supervisor 的总线动作经 DeferredMotionBackend 在扫描拍锁外
    // 排空。fake 模式用 FakeMotionBackend（按基周期确定性积分，不再走 bridge 的
    // 墙钟 FakeMotor）；真机用 EtherCatMotionBackend（SOEM 往返）。
    if (!mcAxes_.empty()) {
        if (fakeMode_) {
            mcFake_ = std::make_unique<FakeMotionBackend>(mcAxes_.size());
            mcFake_->SetActionDelayUs(fakeActionDelayUs_);
            mcDeferred_ = std::make_unique<DeferredMotionBackend>(mcFake_.get());
        } else {
            std::vector<int> slaves;
            slaves.reserve(project_.ethercat.axes.size());
            for (const auto& a : project_.ethercat.axes) slaves.push_back(a.slave);
            mcBackend_ = std::make_unique<EtherCatMotionBackend>(bridge_, std::move(slaves));
            mcDeferred_ = std::make_unique<DeferredMotionBackend>(mcBackend_.get());
        }
        mcDeferred_->SetErrorCallback([this](motion::McAxisId axis, motion::ErrorId err) {
            if (axis >= 0 && static_cast<std::size_t>(axis) < mcAxes_.size()) {
                auto& sup = *mcAxes_[static_cast<std::size_t>(axis)];
                if (sup.State() != motion::AxisState::ErrorDisabled) {
                    sup.EnterError(err);
                }
            }
        });
        for (auto& sup : mcAxes_) sup->AttachBackend(mcDeferred_.get());
    }
}

void RuntimeEngine::StartScanThread() {
    if (scanStarted_) return;
    scanStarted_ = true;
    const RunState old = state_.exchange(RunState::Running);
    Log("扫描线程启动: 状态=Running, cycleUs=" + std::to_string(EffectiveCycleUs()));
    scanThread_ = std::thread([this] { ScanLoop(); });
    if (old != RunState::Running) {
        StateObserver obs;
        {
            std::lock_guard<std::mutex> lk(observerMtx_);
            obs = stateObserver_;
        }
        if (obs) obs(old, RunState::Running);
    }
}

void RuntimeEngine::SetState(RunState s) {
    RunState old = state_.exchange(s);
    if (old == s) return;
    Log("状态: " + std::string(StateName(old)) + " -> " + StateName(s));
    if (s == RunState::Stopped) stopAxesPending_ = true;  // 由扫描线程执行全轴停止
    StateObserver obs;
    {
        std::lock_guard<std::mutex> lk(observerMtx_);
        obs = stateObserver_;
    }
    if (obs) obs(old, s);
}

void RuntimeEngine::StopAllAxes() {
    // MC 路径：先在 motion 层解除全部电平/命令（失能会中止在动命令并锁外排空
    // Disable/Stop 到总线）。与旧梯形图 ELEM_SERVO 通道的直接 bridge 停止并存
    // （Task 11 再统一到同一 supervisor）。
    for (auto& sup : mcAxes_) sup->SetPower(false, false, false);
    if (!mcAxes_.empty()) PumpMotion(0.0);
    if (!bridge_.Up()) return;
    for (const auto& a : project_.ethercat.axes) {
        bridge_.Stop(a.slave);
        bridge_.Enable(a.slave, false);
    }
    Log("已停止全部轴（Stop + Enable(false)）");
}

void RuntimeEngine::Quit() {
    if (quit_.exchange(true)) return;
    if (scanThread_.joinable()) {
        // 一个卡死的周期不能变成"进程退不掉、也没人说为什么"：阻塞式从站调用
        //（Move/JogS/Home 设计上就是几百毫秒）与网络驱动都可能长阻塞。所以先有界
        // 等 5s、超时就点名，然后**继续**等它收尾 —— 不 detach：那个线程还持有
        // interp_/bridge_，带着它退出进程是未定义行为，轴还会留在运行状态。
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
        while (!scanDone_.load(std::memory_order_acquire) &&
               std::chrono::steady_clock::now() < deadline)
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        if (!scanDone_.load(std::memory_order_acquire))
            Log("警告: 扫描线程 5s 内未退出（多半卡在阻塞的从站/网络调用里），"
                    "继续等待它收尾；期间请勿强杀进程，轴还没被停止",
                kLogWarning, kDiagSystem, "scan");
        scanThread_.join();
    }
    const RunState prevQuitState = state_.exchange(RunState::Stopped);
    if (prevQuitState != RunState::Stopped) {
        StateObserver obs;
        {
            std::lock_guard<std::mutex> lk(observerMtx_);
            obs = stateObserver_;
        }
        if (obs) obs(prevQuitState, RunState::Stopped);
    }
    // 停止运行带走全部强制：强制是给"在线调试这一版程序"用的临时手段，
    // 让它在停机后还悄悄改着输出，是现场最难查的那类问题（CODESYS 同口径）。
    if (const std::size_t n = interp_.ReleaseAllForces())
        Log("停止运行：撤除强制 " + std::to_string(n) + " 处");
    StopAllAxes();
    net_.StopAll();   // 网络驱动先于 EtherCAT 停：它们只碰映像与 socket，不碰轴
    bridge_.Exit();
    // 优雅刷空并 join 后台持久化与日志线程（确保退出前队列里的 RETAIN/报警历史/日志全部落盘）
    FlushAlarmHistory();
    StopPersistThread();
    // 退出前的最后一次保持区落盘：必须放在扫描线程 join、持久化线程收尾之后。
    // 旧实现写在 join 之前，值可能被随后几拍继续改写，且与后台线程抢同一个
    // 固定名临时文件（见 BootProject::SaveText 的串行化）。
    {
        std::string e;
        if (!SaveBootRetain(&e) && !e.empty())
            Log("警告: 退出时 RETAIN 落盘失败: " + e, kLogWarning, kDiagSystem, "retain");
        if (!SaveBootPersistent(&e) && !e.empty())
            Log("警告: 退出时 PERSISTENT 落盘失败: " + e, kLogWarning, kDiagSystem,
                "retain");
    }
    Log("运行时已退出（EtherCAT Exit）");
    StopLogThread();
}

void RuntimeEngine::ScanLoop() {
#ifdef _WIN32
    ::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
#endif
    using clock = std::chrono::steady_clock;
    const auto start = clock::now();
    auto next = start;
    while (!quit_.load(std::memory_order_relaxed)) {
        long long periodUs = 1000;
        {
            // 与 LoadAndCompile 互斥：避免完整下载重建状态时同时进入周期执行或读取调度表
            std::lock_guard<std::mutex> scanLk(scanExecMtx_);
            periodUs = BasePeriodUs();
            RunState st = state_.load(std::memory_order_relaxed);
            if (st == RunState::Running) {
                const long long nowUs = static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::microseconds>(clock::now() - start)
                        .count());
                auto t0 = clock::now();
                DoScanCycle(nowUs);
                auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
                                     clock::now() - t0).count();
                if (elapsedUs > 2 * periodUs)  // 周期超 2 倍：限频告警
                    LogScanOverrun(elapsedUs, periodUs);
                if (stopAxesPending_.exchange(false, std::memory_order_acq_rel)) {
                    StopAllAxes();  // 看门狗等安全联动触发的全轴停机
                }
            } else if (st == RunState::Stopped &&
                       stopAxesPending_.exchange(false, std::memory_order_acq_rel)) {
                StopAllAxes();  // 在扫描线程内执行，避免与管理器跨线程竞争
            }
        }
        // Paused/Stopped：不注入不执行不输出，保持调度节拍与 EtherCAT 循环
        const auto period = std::chrono::microseconds(periodUs);
        next += period;
        auto now = clock::now();
        if (now - next > period) next = now;  // 落后过多则重置基准，避免补跑爆发
        // 剩余时间 < 200µs 时改用短自旋尾降低调度抖动
        constexpr auto kSpinWindow = std::chrono::microseconds(200);
        if (next > now + kSpinWindow) {
            std::this_thread::sleep_until(next - kSpinWindow);
        }
        while (!quit_.load(std::memory_order_relaxed) && clock::now() < next) {
            std::this_thread::yield();
        }
    }
    // Quit() 的有界等待看这个标记：只在循环真退出后才置位
    scanDone_.store(true, std::memory_order_release);
}

void RuntimeEngine::DoScanCycle(long long nowUs) {
    // 持锁的只有"动 interp_ / 动过程映像"这一段：UI 线程 VarsSnapshot 拿到的仍是
    // 周期边界一致快照。运动指令挪到锁外派发 —— bridge_.Move/JogS/Home 是同步
    // 往返（真实总线上几十 ms 起，Move 最坏数百 ms），压在临界区里时监视表、
    // 上位机写变量、Modbus/OPC UA 读数全部一起冻住。
    std::vector<ServoAction> actions;
    bool bpHit = false;
    RunState bpPrevState = RunState::Running;
    std::size_t bpSeg = 0;
    std::size_t bpPc = 0;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        InjectFeedback();
        watchdogTrippedInCycle_ = false;
        if (taskScheduled_) {
            // 过程映像按**基周期**交换：一次输入采样、一次输出推送，中间按到期任务激活。
            // 不按任务各自灌/推 —— 那样同一拍里两个任务会看到两份不同的输入。
            interp_.CycleStart();
            RunScheduledCycle(nowUs);
            // 调试闸门 & 看门狗安全闸门：命中断点或看门狗超时触发 ERROR 时不推输出
            if (!interp_.Paused() && !watchdogTrippedInCycle_) interp_.FlushOutputs();
        } else {
            RunFullCycle();   // 无任务表：段序全跑（与历史行为一致；闸门在 irvm 内）
        }
        // 输出只有这一条路：%Q 映像（含绑到映像上的命名 ioBits）由 FlushOutputs
        // 周期尾一次性推到板。以前 ioBits 走 WriteOutputs 旁路直连 bridge_.SetIO，
        // 与映像各推各的 —— 现在合并了，"输出没出去"只看映像→板这一处。
        actions = interp_.TakeActions();
        (void)interp_.TakeMcActions();  // MC 命令已由 MotionHost 直派 supervisor
        if (watchdogTrippedInCycle_) {
            actions.clear();
        } else if (interp_.Paused()) {
            // 命中断点：这一拍只算到一半，运动动作同样不该派发（输出已被上面的
            // 闸门挡住），并让 RunState 落回 Paused —— 扫描循环下一轮就不再执行，
            // 等 DebugContinue / DebugStep。日志与状态观察者推迟到锁外调用，避免死锁。
            actions.clear();
            debugPaused_.store(true, std::memory_order_relaxed);
            bpPrevState = state_.exchange(RunState::Paused, std::memory_order_relaxed);
            bpSeg = interp_.CurrentSeg();
            bpPc = interp_.CurrentPc();
            bpHit = true;
        } else {
            // Trace 采样：只在**完整跑完的一拍**上采。上面那条断点分支里程序停在
            // 半截，采进去就是一条与真值不符的曲线（而且它会顶掉环形缓冲里一个
            // 好点），所以暂停拍不采。
            SampleTraceLocked(nowUs);
            // Alarm evaluation: same position as Trace (a fully executed scan, inside the
            // lock). A paused (breakpoint) scan is not evaluated - the program stopped
            // halfway, so the variables are not this scan's real values and an alarm raised
            // from them would mean nothing. Variables are read through ReadTraceVarLocked
            // (REAL goes through GetReal).
            alarms_.Evaluate(
                nowUs / 1000,
                [this](const std::string& n, double* out) {
                    return ReadTraceVarLocked(n, out);
                },
                [] { return WallClockText(); },
                [this](const std::string& expr, bool& suppressed) {
                    return EvalAlarmSuppression(expr, suppressed);
                },
                [this](const AlarmNotificationAction& na, const AlarmDef& def,
                       const char* tr) {
                    DispatchAlarmNotificationLocked(na, def, tr);
                },
                [this](const std::string& n, std::string* out) {
                    const auto it = varTypes_.find(n);
                    const bool isStrType =
                        it != varTypes_.end() &&
                        (it->second.rfind("STRING", 0) == 0 ||
                         it->second.rfind("WSTRING", 0) == 0);
                    if (!isStrType) return false;
                    if (out != nullptr) *out = interp_.GetStr(n);
                    return true;
                });
        }
    }
    if (bpHit) {
        Log("调试: 命中断点，停在段 " + std::to_string(bpSeg) +
            " 的第 " + std::to_string(bpPc) + " 条指令");
        if (bpPrevState != RunState::Paused) {
            StateObserver obs;
            {
                std::lock_guard<std::mutex> lk(observerMtx_);
                obs = stateObserver_;
            }
            if (obs) obs(bpPrevState, RunState::Paused);
        }
    }
    ExecuteActions(actions);
    // motion 层泵送锁外执行：延迟总线动作排空 + 反馈 + supervisor.Update(dt)
    PumpMotion(static_cast<double>(BasePeriodUs()) / 1'000'000.0);
    // RETAIN/PERSISTENT 周期落盘（扫描线程仅拍快照投递后台低优先级线程）
    PersistRetainIfDue();
    // 报警历史追加（扫描线程仅取待落盘事件投递后台线程，避免阻塞扫描周期）
    EnqueueAlarmHistoryFlush();
}

void RuntimeEngine::DispatchAlarmNotificationLocked(const AlarmNotificationAction& na,
                                                    const AlarmDef& def, const char* tr) {
    // Expand CODESYS-style notification placeholders ({STATE}/{ALARM}/{MESSAGE}/{CLASS}/{VALUE}/{LATCH1..N})
    const auto expandPlaceholders = [&](std::string s) -> std::string {
        if (s.find('{') == std::string::npos) return s;
        const std::string trStr = tr != nullptr ? std::string(tr) : std::string();
        std::string stateTxt = trStr;
        if (trStr == "raised") stateTxt = "ACTIVE";
        else if (trStr == "cleared") stateTxt = "NORMAL";
        else if (trStr == "ack") stateTxt = "ACK";
        else if (trStr == "confirm") stateTxt = "CONFIRMED";
        else if (trStr == "autoack") stateTxt = "AUTOACK";

        double curVal = 0.0;
        if (!def.var.empty()) ReadTraceVarLocked(def.var, &curVal);
        char numBuf[64];
        std::snprintf(numBuf, sizeof(numBuf), "%.6g", curVal);

        auto replaceAll = [](std::string& str, const std::string& from, const std::string& to) {
            if (from.empty()) return;
            std::size_t pos = 0;
            while ((pos = str.find(from, pos)) != std::string::npos) {
                str.replace(pos, from.size(), to);
                pos += to.size();
            }
        };
        replaceAll(s, "{STATE}", stateTxt);
        replaceAll(s, "{ALARM}", def.name);
        replaceAll(s, "{MESSAGE}", def.message.empty() ? def.name : def.message);
        replaceAll(s, "{CLASS}", def.className);
        replaceAll(s, "{VALUE}", numBuf);
        for (std::size_t li = 0; li < def.latchVars.size(); ++li) {
            const std::string key = "{LATCH" + std::to_string(li + 1) + "}";
            if (s.find(key) == std::string::npos) continue;
            const std::string& lv = def.latchVars[li];
            const auto it = varTypes_.find(lv);
            const bool isStr =
                it != varTypes_.end() &&
                (it->second.rfind("STRING", 0) == 0 || it->second.rfind("WSTRING", 0) == 0);
            if (isStr) {
                replaceAll(s, key, interp_.GetStr(lv));
            } else {
                double d = 0.0;
                ReadTraceVarLocked(lv, &d);
                char lb[64];
                std::snprintf(lb, sizeof(lb), "%.6g", d);
                replaceAll(s, key, lb);
            }
        }
        return s;
    };

    std::string tp = na.type;
    for (auto& ch : tp)
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (tp == "variable" && !na.target.empty()) {
        std::string v = expandPlaceholders(na.value);
        std::string vLow = v;
        for (auto& ch : vLow)
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        const auto itType = varTypes_.find(na.target);
        const bool isStrVar =
            itType != varTypes_.end() &&
            (itType->second.rfind("STRING", 0) == 0 ||
             itType->second.rfind("WSTRING", 0) == 0);
        if (isStrVar) {
            interp_.SetStr(na.target, v, 0);
        } else if (vLow == "true") {
            interp_.SetVar(na.target, 1);
        } else if (vLow == "false") {
            interp_.SetVar(na.target, 0);
        } else {
            char* endp = nullptr;
            const double dv = std::strtod(v.c_str(), &endp);
            if (endp != v.c_str() && *endp == '\0' && std::isfinite(dv)) {
                if (v.find('.') != std::string::npos || v.find('e') != std::string::npos ||
                    v.find('E') != std::string::npos) {
                    interp_.SetReal(na.target, dv);
                } else {
                    interp_.SetVar(na.target, static_cast<long long>(dv));
                }
            } else {
                // Support IEC expression on notification RHS (e.g. "Counter + 1" or "SensorVal")
                const auto lookup = [this](const std::string& nm, expreval::Value& out) -> bool {
                    const auto it = varTypes_.find(nm);
                    if (it != varTypes_.end() &&
                        (it->second.rfind("STRING", 0) == 0 ||
                         it->second.rfind("WSTRING", 0) == 0)) {
                        out = expreval::Value::Str(interp_.GetStr(nm));
                        return true;
                    }
                    double d = 0.0;
                    if (ReadTraceVarLocked(nm, &d)) {
                        if (it != varTypes_.end() && it->second == "BOOL")
                            out = expreval::Value::Bool(d != 0.0);
                        else if (it != varTypes_.end() &&
                                 (it->second == "REAL" || it->second == "LREAL"))
                            out = expreval::Value::Real(d);
                        else
                            out = expreval::Value::Int(static_cast<long long>(d));
                        return true;
                    }
                    return false;
                };
                const auto typeOf = [this](const std::string& nm) -> std::string {
                    const auto it = varTypes_.find(nm);
                    return it == varTypes_.end() ? std::string() : it->second;
                };
                const auto userCall = [this](const std::string& fnName,
                                             const std::vector<expreval::Value>& args,
                                             expreval::Value& fnOut, std::string& fnWhy) -> int {
                    return EvalUserFunctionLocked(fnName, args, fnOut, fnWhy);
                };
                expreval::Value ev;
                std::string why;
                if (expreval::Eval(v, lookup, typeOf, userCall, ev, why)) {
                    if (ev.kind == expreval::Kind::Real)
                        interp_.SetReal(na.target, ev.d);
                    else if (ev.kind == expreval::Kind::Str)
                        interp_.SetStr(na.target, ev.s, 0);
                    else
                        interp_.SetVar(na.target, ev.i);
                } else {
                    interp_.SetStr(na.target, v, 0);
                }
            }
        }
    } else if (tp == "message") {
        Log("报警通知 [" + def.name + "/" + (tr ? tr : "") + "]: " +
            expandPlaceholders(na.target));
    } else if (tp == "call" && !na.target.empty()) {
        // 回调动作：若存在同名触发标志或 FB 实例的 xExecute 字段则置位，并记入运行日志
        if (varTypes_.count(na.target)) {
            interp_.SetVar(na.target, 1);
        } else if (varTypes_.count(na.target + ".xExecute")) {
            interp_.SetVar(na.target + ".xExecute", 1);
        }
        const std::string args = expandPlaceholders(na.value);
        Log("报警回调 [" + def.name + "/" + (tr ? tr : "") + "]: " + na.target +
            (args.empty() ? "" : "(" + args + ")"));
    }
}

bool RuntimeEngine::RaiseAlarmEvent(const std::string& alarmName) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    return alarms_.RaiseEvent(
        alarmName, static_cast<long long>(UptimeMs()), [] { return WallClockText(); },
        [this](const std::string& expr, bool& suppressed) {
            return EvalAlarmSuppression(expr, suppressed);
        },
        [this](const AlarmNotificationAction& na, const AlarmDef& def, const char* tr) {
            DispatchAlarmNotificationLocked(na, def, tr);
        },
        [this](const std::string& n, double* out) { return ReadTraceVarLocked(n, out); },
        [this](const std::string& n, std::string* out) {
            const auto it = varTypes_.find(n);
            const bool isStrType =
                it != varTypes_.end() &&
                (it->second.rfind("STRING", 0) == 0 || it->second.rfind("WSTRING", 0) == 0);
            if (!isStrType) return false;
            if (out != nullptr) *out = interp_.GetStr(n);
            return true;
        });
}

int RuntimeEngine::AcknowledgeAlarms(const std::vector<std::string>& names, bool all,
                                     std::vector<std::string>* unknown,
                                     const AlarmEngine::AckFilter& allowAck,
                                     std::vector<std::string>* denied,
                                     const std::string& ackUser,
                                     const std::string& ackComment) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    return alarms_.Acknowledge(
        names, all, static_cast<long long>(UptimeMs()), [] { return WallClockText(); },
        unknown, allowAck, denied,
        [this](const AlarmNotificationAction& na, const AlarmDef& def, const char* tr) {
            DispatchAlarmNotificationLocked(na, def, tr);
        },
        [this](const std::string& expr, bool& suppressed) {
            return EvalAlarmSuppression(expr, suppressed);
        },
        ackUser, ackComment);
}

void RuntimeEngine::InjectFeedback() {
    const auto& axes = project_.ethercat.axes;
    if (axisVarSlots_.size() != axisVars_.size())
        axisVarSlots_.assign(axisVars_.size(), {-2, -2, -2, -2, -2, -2});
    for (size_t i = 0; i < axes.size() && i < axisVars_.size(); ++i) {
        const auto& a = axes[i];
        const auto& names = axisVars_[i];  // _ACT_POS/_ACT_SPD/_BUSY/_DONE/_ERR/_HOMED
        auto& slots = axisVarSlots_[i];
        if (mcFake_) {
            // fake 统一后（Task 11）：旧 6 状态变量与 MC FB 读同一运动层后端
            // （counts 原始值，与旧 bridge FakeMotor 反馈同形态/同量程）。
            const auto axis = static_cast<motion::McAxisId>(i);
            interp_.SetVarCached(slots[0], names[0], mcFake_->PositionCounts(axis));
            interp_.SetVarCached(slots[1], names[1], mcFake_->VelocityCounts(axis));
            interp_.SetVarCached(slots[2], names[2], mcFake_->IsBusyAxis(axis) ? 1 : 0);
            interp_.SetVarCached(slots[3], names[3], mcFake_->IsDoneAxis(axis) ? 1 : 0);
            interp_.SetVarCached(slots[4], names[4], mcFake_->IsErrorAxis(axis) ? 1 : 0);
            interp_.SetVarCached(slots[5], names[5], mcFake_->IsHomeAxis(axis) ? 1 : 0);
            continue;
        }
        interp_.SetVarCached(slots[0], names[0], bridge_.ActPosition(a.slave));
        interp_.SetVarCached(slots[1], names[1], bridge_.ActSpeed(a.slave));
        interp_.SetVarCached(slots[2], names[2], bridge_.IsBusy(a.slave) ? 1 : 0);
        interp_.SetVarCached(slots[3], names[3], bridge_.IsDone(a.slave) ? 1 : 0);
        interp_.SetVarCached(slots[4], names[4], bridge_.IsError(a.slave) ? 1 : 0);
        interp_.SetVarCached(slots[5], names[5], bridge_.IsHome(a.slave) ? 1 : 0);
    }
    // 命名 ioBits 不再在这里注入：装载期已把每个 ioBit 绑到 %I/%Q 的映像地址上，
    // 由周期头的 RefreshInputs 统一搬运（与 %IX/%QX 同一条通路）。以前这里是第二条
    // 旁路（bridge_.GetIO 直接写变量），"输入没进来"得两处分开查。
}

void RuntimeEngine::ExecuteActions(const std::vector<ServoAction>& actions) {
    const auto& axes = project_.ethercat.axes;
    // Task 11：旧梯形图 ELEM_SERVO_*（IR 105-109）通道不再直连 bridge，统一适配到
    // MC 同一套 AxisSupervisor——与 MC_* FB 共用仲裁/使能/剖面，后端（真机 bridge
    // 或 fake FakeMotionBackend）由 supervisor 经 DeferredMotionBackend 锁外排空。
    // 轴号映射不变（ServoAction.axis = ethercat.axes 0 基下标）。
    // 旧元件数值为 counts 原始值，按轴 Scale 反算工程单位后再投 supervisor。
    // 使能先于本拍其他动作派发（旧程序常把使能与定位放同一拍，rung 序不保证在前；
    // 旧 bridge Move 内部也有 IsEnable 守卫，未使能静默 no-op，这里被拒同样丢弃）。
    auto adaptOne = [&](const ServoAction& act) {
        if (act.axis < 0 || act.axis >= static_cast<int>(axes.size()) ||
            act.axis >= static_cast<int>(mcAxes_.size())) {
            Log("警告: 伺服动作轴号越界 axis=" + std::to_string(act.axis) +
                    "，忽略（kind=" + ServoKindName(act.kind) + "）",
                kLogWarning, kDiagMotion, "motion");
            return;
        }
        const auto ai = static_cast<std::size_t>(act.axis);
        auto& sup = *mcAxes_[ai];
        // 旧 fake bridge 的 Move/JogS/Home 不看使能位（FakeMotor 直接起剖面），
        // runtime_lock_test 等旧通道用法依赖这一行为：fake 模式下未显式使能也动。
        // 真机路径保持严格（与驱动器内部状态字守卫等价：未使能→拒绝/no-op）。
        const bool legacyAutoPower = fakeMode_ && !sup.PowerRequested();
        if (legacyAutoPower && act.kind != ServoKind::Enable &&
            act.kind != ServoKind::Stop)
            sup.SetPower(true, true, true);
        const motion::AxisScale& sc = sup.Scale();
        const std::string prefix = std::string("伺服动作下发(motion): kind=") +
                                   ServoKindName(act.kind) + " axis=" +
                                   std::to_string(act.axis) +
                                   " slave=" + std::to_string(axes[ai].slave);
        switch (act.kind) {
        case ServoKind::Enable:
            // 电平使能：旧元件为沿触发但语义是"使能/失能驱动器"，SetPower 内部
            // 保持电平直到下一次相反调用。
            Log(prefix + " enable=" + (act.enable ? "1" : "0"));
            sup.SetPower(act.enable, true, true);
            break;
        case ServoKind::Move: {
            motion::MoveRequest req;
            req.kind = act.absMove ? motion::MoveKind::Absolute
                                   : motion::MoveKind::Relative;
            req.position = motion::CountsToPosition(act.position, sc);
            req.velocity = motion::CountsToVelocity(act.speed, sc);
            req.accel = motion::CountsToAccel(act.acc, sc);
            req.decel = motion::CountsToAccel(act.dec, sc);
            motion::ErrorId err = motion::ErrorId::None;
            const int ticket = sup.Submit(req, err);
            if (ticket > 0) {
                Log(prefix + " pos=" + std::to_string(act.position) +
                    " speed=" + std::to_string(act.speed) +
                    " acc=" + std::to_string(act.acc) +
                    " dec=" + std::to_string(act.dec) +
                    " abs=" + (act.absMove ? "1" : "0") +
                    " ticket=" + std::to_string(ticket));
            } else {
                Log("警告: " + prefix + " 被 motion 层拒绝 error=" +
                        std::to_string(static_cast<int>(err)),
                    kLogWarning, kDiagMotion, "motion");
            }
            break;
        }
        case ServoKind::Jog: {
            // 旧 SERVO_JOG → JogS 速度模式（电平，rung 通电每拍重复下发）。
            const double vel = motion::CountsToVelocity(act.speed, sc);
            sup.SetJog(vel >= 0.0, vel < 0.0, std::abs(vel),
                       motion::CountsToAccel(act.acc, sc),
                       motion::CountsToAccel(act.dec, sc));
            break;
        }
        case ServoKind::Home: {
            motion::MoveRequest req;
            req.kind = motion::MoveKind::Home;
            req.position = 0.0;  // 旧元件回零完成坐标 = 0
            motion::ErrorId err = motion::ErrorId::None;
            const int ticket = sup.Submit(req, err);
            if (ticket <= 0)
                Log("警告: " + prefix + " 被 motion 层拒绝 error=" +
                        std::to_string(static_cast<int>(err)),
                    kLogWarning, kDiagMotion, "motion");
            else
                Log(prefix + " ticket=" + std::to_string(ticket));
            break;
        }
        case ServoKind::Stop: {
            // 旧 STOP 元件无对应解除元件：用 Halt（减速到停、不锁定），
            // 避免 MC_Stop 锁把旧通道轴永久锁在 Stopping。
            motion::ErrorId err = motion::ErrorId::None;
            sup.SubmitHalt(err);
            Log(prefix);
            break;
        }
        }
    };
    for (const auto& act : actions)
        if (act.kind == ServoKind::Enable) adaptOne(act);
    for (const auto& act : actions)
        if (act.kind != ServoKind::Enable) adaptOne(act);
}

// ---- motion 层接入（MC_* FB 经 irvm MotionHost → AxisSupervisor）-------------

void RuntimeEngine::BuildMotionLayer() {
    namespace ir = ladderapp::ir;
    mcAxes_.clear();
    mcBackend_.reset();
    mcFake_.reset();
    mcDeferred_.reset();
    for (std::size_t i = 0; i < project_.ethercat.axes.size(); ++i) {
        const auto& a = project_.ethercat.axes[i];
        motion::AxisMotionConfig cfg;
        cfg.name = a.name;
        cfg.slave = a.slave;
        cfg.unit = a.unit;
        cfg.scale.num = a.countsPerUnitNum;
        cfg.scale.den = a.countsPerUnitDen;
        mcAxes_.push_back(std::make_unique<motion::AxisSupervisor>(
            static_cast<motion::McAxisId>(i), cfg));
    }
    // 远程完整下载重建轴对象时，若 EtherCAT/模拟后端已启动则自动重挂，避免下载后轴永久失联
    if (ecatStarted_)
        AttachMotionBackend();

    MotionHost host;
    host.command = [this](const McCommand& c) -> McResult {
        namespace ir = ladderapp::ir;
        McResult res;
        const int axis = static_cast<int>(c.I(ir::kMcArgAxis));
        if (axis < 0 || axis >= static_cast<int>(mcAxes_.size())) {
            res.errorCode = static_cast<unsigned>(motion::ErrorId::AxisOutOfRange);
            return res;
        }
        auto& sup = *mcAxes_[static_cast<std::size_t>(axis)];
        const auto i = [&](int slot) -> long long { return c.I(slot); };
        const auto r = [&](int slot) -> double { return c.R(slot); };
        const int k = c.kind;
        if (k == static_cast<int>(ir::McCmdKind::Power)) {
            sup.SetPower(i(ir::kMcArgI1) != 0, i(ir::kMcArgI2) != 0,
                         i(ir::kMcArgI3) != 0);
            res.iv = 1;
            return res;
        }
        if (k == static_cast<int>(ir::McCmdKind::JogLevel) ||
            k == static_cast<int>(ir::McCmdKind::JogFwd) ||
            k == static_cast<int>(ir::McCmdKind::JogBack)) {
            long long mask = i(ir::kMcArgI1);
            if (k == static_cast<int>(ir::McCmdKind::JogFwd)) mask = 1;
            if (k == static_cast<int>(ir::McCmdKind::JogBack)) mask = 2;
            sup.SetJog((mask & 1) != 0, (mask & 2) != 0,
                       r(ir::kMcRArgVel), r(ir::kMcRArgAcc), r(ir::kMcRArgDec));
            res.iv = 1;
            return res;
        }
        if (k == static_cast<int>(ir::McCmdKind::ReleaseStop)) {
            sup.ReleaseStop();
            res.iv = 1;
            return res;
        }
        if (k == static_cast<int>(ir::McCmdKind::ProbeArm)) {
            motion::ErrorId perr = motion::ErrorId::None;
            int pt = sup.ArmProbe(i(ir::kMcArgI1) != 0,
                                  i(ir::kMcArgI2) != 0, perr);
            res.iv = pt;
            if (pt <= 0) res.errorCode = static_cast<unsigned>(perr);
            return res;
        }
        if (k == static_cast<int>(ir::McCmdKind::ProbeAbort)) {
            motion::ErrorId perr = motion::ErrorId::None;
            res.iv = sup.AbortProbe(perr);
            return res;
        }
        if (k == static_cast<int>(ir::McCmdKind::SdoRead) ||
            k == static_cast<int>(ir::McCmdKind::SdoReadBool)) {
            const bool asBool = k == static_cast<int>(ir::McCmdKind::SdoReadBool);
            const auto param = static_cast<std::uint32_t>(i(ir::kMcArgI1));
            motion::ErrorId serr = motion::ErrorId::None;
            int pt = 0;
            if (mcDeferred_) {
                pt = sup.SubmitSdoReadAsync(param, asBool, serr);
                if (pt > 0) {
                    motion::SdoPacking pk;
                    motion::DecodeSdoParameter(param, pk);
                    mcDeferred_->EnqueueSdoRead(
                        static_cast<motion::McAxisId>(axis), pt, param, pk.sizeBytes);
                }
            } else {
                pt = sup.SubmitSdoRead(param, asBool, serr);
            }
            res.iv = pt;
            if (pt <= 0) res.errorCode = static_cast<unsigned>(serr);
            return res;
        }
        if (k == static_cast<int>(ir::McCmdKind::SdoWrite) ||
            k == static_cast<int>(ir::McCmdKind::SdoWriteBool)) {
            const bool asBool = k == static_cast<int>(ir::McCmdKind::SdoWriteBool);
            const auto param = static_cast<std::uint32_t>(i(ir::kMcArgI1));
            const double val = asBool ? (i(ir::kMcArgI2) != 0 ? 1.0 : 0.0)
                                      : r(ir::kMcRArgPos);
            motion::ErrorId serr = motion::ErrorId::None;
            int pt = 0;
            if (mcDeferred_) {
                std::int64_t rawVal = 0;
                pt = sup.SubmitSdoWriteAsync(param, val, asBool, serr, &rawVal);
                if (pt > 0) {
                    motion::SdoPacking pk;
                    motion::DecodeSdoParameter(param, pk);
                    mcDeferred_->EnqueueSdoWrite(
                        static_cast<motion::McAxisId>(axis), pt, param, pk.sizeBytes, rawVal);
                }
            } else {
                pt = sup.SubmitSdoWrite(param, val, asBool, serr);
            }
            res.iv = pt;
            if (pt <= 0) res.errorCode = static_cast<unsigned>(serr);
            return res;
        }
        motion::ErrorId err = motion::ErrorId::None;
        int ticket = 0;
        if (k == static_cast<int>(ir::McCmdKind::Halt)) {
            ticket = sup.SubmitHalt(err);
        } else if (k == static_cast<int>(ir::McCmdKind::Stop)) {
            ticket = sup.SubmitStop(r(ir::kMcRArgDec), err);
        } else if (k == static_cast<int>(ir::McCmdKind::Reset)) {
            ticket = sup.SubmitReset(err);
        } else {
            motion::MoveRequest req;
            req.position = r(ir::kMcRArgPos);
            req.velocity = r(ir::kMcRArgVel);
            req.accel = r(ir::kMcRArgAcc);
            req.decel = r(ir::kMcRArgDec);
            req.jerk = r(ir::kMcRArgJerk);
            req.direction = static_cast<int>(i(ir::kMcArgI1));
            req.bufferMode = static_cast<int>(i(ir::kMcArgI2));
            switch (k) {
                case static_cast<int>(ir::McCmdKind::MoveAbs):
                    req.kind = motion::MoveKind::Absolute; break;
                case static_cast<int>(ir::McCmdKind::MoveRel):
                    req.kind = motion::MoveKind::Relative; break;
                case static_cast<int>(ir::McCmdKind::MoveAdd):
                    req.kind = motion::MoveKind::Additive; break;
                case static_cast<int>(ir::McCmdKind::MoveSuper):
                    req.kind = motion::MoveKind::SuperImposed; break;
                case static_cast<int>(ir::McCmdKind::MoveVel):
                    req.kind = motion::MoveKind::Velocity; break;
                case static_cast<int>(ir::McCmdKind::Home):
                    req.kind = motion::MoveKind::Home; req.mode = req.direction; break;
                case static_cast<int>(ir::McCmdKind::SetPos):
                    req.kind = motion::MoveKind::SetPosition;
                    req.mode = req.direction != 0 ? 1 : 0;
                    break;
                default:
                    res.errorCode =
                        static_cast<unsigned>(motion::ErrorId::InvalidParameter);
                    return res;
            }
            ticket = sup.Submit(req, err);
        }
        res.iv = ticket;
        if (ticket <= 0) res.errorCode = static_cast<unsigned>(err);
        return res;
    };
    // 回调发生在 irvm 执行期（varsMtx_ 内、扫描线程）：supervisor 只做台账/状态机
    // 更新，总线阻塞动作经 DeferredMotionBackend 入队，锁外 PumpMotion 排空。
    // GET 读到的是上一拍 PumpMotion 后的快照（边沿语义：登记当拍 Busy=0）。
    host.getI = [this](int axis, int selector) -> long long {
        if (axis < 0 || axis >= static_cast<int>(mcAxes_.size())) return 0;
        return mcAxes_[static_cast<std::size_t>(axis)]->GetI(selector);
    };
    host.getR = [this](int axis, int selector) -> double {
        if (axis < 0 || axis >= static_cast<int>(mcAxes_.size())) return 0.0;
        return mcAxes_[static_cast<std::size_t>(axis)]->GetR(selector);
    };
    interp_.SetMotionHost(std::move(host));
}

void RuntimeEngine::PumpMotion(double dt) {
    // TR-10.3 时序：本函数整体在 varsMtx_ 外（DoScanCycle 锁释放后；selftest 同一
    // 节拍直调）。每拍顺序：
    //   1) Drain：FIFO 排空锁内入队的总线动作（Move/JogS/Home/Enable/Stop/Reset/
    //      ProbeArm…），bridge 单次往返最坏数百 ms 也不冻住在线监控快照；
    //   2) 有后端时采样驱动反馈（counts→工程单位，下一拍 FB __MC_GET_R 读到此值；
    //      即"用上一拍反馈"）并按 Busy 下降沿收口真实回零；
    //   3) Update(dt)：supervisor 推进梯形剖面/仲裁/探针（ProbePoll 是总线 SDO 读，
    //      因此必须也只在锁外发生）。
    // 无后端（selftest/未 StartEtherCat）时跳过 1/2，supervisor 用内部理想剖面
    // 自行积分，位置同样推进、Done 脉冲照常产生。
    if (mcAxes_.empty()) return;
    if (mcDeferred_) {
        mcDeferred_->Drain();
        // 回收后台线程完成的异步 SDO 读写票据
        for (const auto& c : mcDeferred_->TakeSdoCompletions()) {
            if (c.axis >= 0 && static_cast<std::size_t>(c.axis) < mcAxes_.size()) {
                mcAxes_[static_cast<std::size_t>(c.axis)]->CompleteSdoTicket(
                    c.ticket, c.ok, c.error, c.value);
            }
        }
    }
    if (mcFake_) mcFake_->Step(dt);  // fake：动作本拍生效后确定性积分
    const auto& axes = project_.ethercat.axes;
    for (std::size_t i = 0; i < mcAxes_.size(); ++i) {
        auto& sup = *mcAxes_[i];
        const auto axis = static_cast<motion::McAxisId>(i);
        const motion::AxisScale& sc = sup.Scale();
        if (mcFake_) {
            // --fake：反馈读 FakeMotionBackend（旧 6 状态变量在 InjectFeedback
            // 同源读取，MC FB 与旧元件看到同一驱动）。
            sup.SetExternalFeedback(
                motion::CountsToPosition(mcFake_->PositionCounts(axis), sc),
                motion::CountsToVelocity(mcFake_->VelocityCounts(axis), sc));
            if (sup.State() == motion::AxisState::Homing) {
                if (mcFake_->IsErrorAxis(axis)) {
                    sup.NotifyHomingComplete(false, motion::ErrorId::DriveFault);
                } else if (!mcFake_->IsBusyAxis(axis)) {
                    sup.NotifyHomingComplete(mcFake_->IsHomeAxis(axis));
                }
            }
        } else if (mcBackend_ && i < axes.size()) {
            const int slave = axes[i].slave;
            sup.SetExternalFeedback(
                motion::CountsToPosition(bridge_.ActPosition(slave), sc),
                motion::CountsToVelocity(bridge_.ActSpeed(slave), sc));
            if (sup.State() == motion::AxisState::Homing) {
                if (bridge_.IsError(slave)) {
                    sup.NotifyHomingComplete(false, motion::ErrorId::DriveFault);
                } else if (!bridge_.IsBusy(slave)) {
                    sup.NotifyHomingComplete(bridge_.IsHome(slave));
                }
            }
        }
        sup.Update(dt);
    }
}

int RuntimeEngine::SelfTest(const std::string& path) {
    try {
        int rc = LoadAndCompile(path);  // ST 错误已打印 stderr（返回 2）
        if (rc != 0) return rc;

        // 读样例工程内嵌可选 selftest 字段（ProjectDoc 不解析透传字段，需重读原文）
        std::map<long long, std::map<std::string, long long>> inputs;
        std::string rawErr;
        std::string raw = ReadWholeFile(path, rawErr);
        if (!raw.empty()) {
            nlohmann::json root = nlohmann::json::parse(raw);
            if (root.contains("selftest") && root.at("selftest").is_object() &&
                root.at("selftest").contains("inputs") &&
                root.at("selftest").at("inputs").is_object()) {
                const nlohmann::json& in = root.at("selftest").at("inputs");
                for (auto it = in.begin(); it != in.end(); ++it) {
                    long long cycle = 0;
                    try { cycle = std::stoll(it.key()); } catch (...) { continue; }
                    if (!it.value().is_object()) continue;
                    for (auto vit = it.value().begin(); vit != it.value().end(); ++vit) {
                        long long val = 0;
                        if (vit.value().is_number()) val = vit.value().get<long long>();
                        else if (vit.value().is_boolean()) val = vit.value().get<bool>() ? 1 : 0;
                        else continue;
                        inputs[cycle][vit.key()] = val;
                    }
                }
            }
            // selftest.expectActions 由 Task 8 调用脚本比对 stdout，不在此断言
        }

        long long n = 5;  // 默认 5 个周期
        for (const auto& kv : inputs) n = std::max(n, kv.first + 1);

        for (long long c = 0; c < n; ++c) {
            nlohmann::json line;
            line["cycle"] = c;
            nlohmann::json inJ = nlohmann::json::object();
            auto it = inputs.find(c);
            if (it != inputs.end()) {
                for (const auto& kv : it->second) {
                    interp_.SetVar(kv.first, kv.second);
                    // 直接寻址的输入必须灌到板上才生效（周期头用板重灌 %I 映像）
                    if (!SeedInputChannel(kv.first, kv.second)) {
                        std::fprintf(stderr,
                                     "selftest: 输入 %s 是直接寻址单元，按当前 I/O 配置灌不进"
                                     "板 —— 周期头会用板覆盖映像，该输入不会生效（%s）\n",
                                     kv.first.c_str(), IoSummary().c_str());
                        return 1;
                    }
                    inJ[kv.first] = kv.second;
                }
            }
            line["inputs"] = inJ;

            // 与扫描线程共用同一条派发路径：有任务表时按到期/优先级激活，否则整段
            // 全跑。selftest 的"一个周期"就是一个基周期，两边必须同节拍，
            // 否则样例验的是 A、现场跑的是 B。
            if (taskScheduled_) {
                interp_.CycleStart();
                RunScheduledCycle(c * BasePeriodUs());
                interp_.FlushOutputs();
            } else {
                RunFullCycle();
            }
            std::vector<ServoAction> actions = interp_.TakeActions();
            (void)interp_.TakeMcActions();  // MC 命令已由 MotionHost 直派 supervisor
            nlohmann::json actJ = nlohmann::json::array();
            for (const auto& a : actions) actJ.push_back(ActionToJson(a));
            line["actions"] = actJ;

            // 与扫描线程同节拍泵送 motion 层（selftest 无 EtherCAT/后端：
            // supervisor 用内部理想剖面积分，位置推进与 Done 脉冲照常）。
            PumpMotion(static_cast<double>(BasePeriodUs()) / 1'000'000.0);

            nlohmann::json varJ = nlohmann::json::object();
            const std::map<std::string, long long> sorted = interp_.IntSnapshot();
            for (const auto& kv : sorted) varJ[kv.first] = kv.second;
            line["vars"] = varJ;

            std::printf("%s\n", line.dump().c_str());
        }
        // 执行耗时（与 irnative 的 [irnative 统计] 同口径，两种形态可直接比）。
        // 单独打一条，避免被每拍的大段 JSON 淹没。
        std::fprintf(stderr, "[执行统计] %s：周期 %lld 次、段执行 %lld 次、执行耗时 %.1f ms\n",
                     nativeReady_ ? "机器码" : "解释器", execRuns_, execSegRuns_, execMs_);
        // ---- 在线调试自检：断点 / 单步（设备侧真实门面）----
        // 走的是上位机远程调试会调用的同一条路径（SetBreakpoints → DebugStep →
        // DebugQuery → ClearBreakpoints）。输出走 stderr，不污染 stdout 的逐周期
        // JSON —— 外部脚本在比对那份输出。
        // 原生后端不过解释器、断点无处可挂：明确跳过，而不是让这条断言假装通过。
        if (nativeReady_) {
            std::fprintf(stderr, "[调试自检] 跳过：原生代码后端不支持断点\n");
        } else {
            int dbgFail = 0;
            auto expect = [&dbgFail](bool cond, const char* what) {
                if (!cond) {
                    std::fprintf(stderr, "[调试自检] 失败：%s\n", what);
                    ++dbgFail;
                }
            };
            DebugStatus st = DebugQuery();
            expect(!st.native, "解释器后端 native 应为 false");
            expect(!st.paused && st.breakCount == 0, "初始应为未暂停、0 断点");
            // 断点打在段 0 的第 0 条指令之前：首次单步从 CycleStart 的 (0,0) 出发
            // 必然立刻命中（resumeSkip 初始为 {-1,-1}，不豁免）。
            expect(DebugSetBreakpoints({{0, 0}}), "设置断点应被接受");
            st = DebugQuery();
            expect(st.breakCount == 1, "断点计数应为 1");
            expect(DebugStep(), "单步应被接受");
            st = DebugQuery();
            expect(st.paused, "单步后应停在断点");
            expect(st.seg == 0 && st.pc == 0, "应停在 (段0, 指令0)");
            // 断点期间 RunState 必须是 Paused —— 扫描循环下一轮据此不再推进，
            // 这是"命中断点后程序真的停住"的关键（否则只是记了个标志）。
            expect(st.state == RunState::Paused, "断点期间 RunState 应为 Paused");
            DebugClearBreakpoints();
            expect(DebugQuery().breakCount == 0, "清断点后计数应为 0");
            DebugDisable();
            if (dbgFail == 0)
                std::fprintf(stderr, "[调试自检] 断点/单步 OK\n");
        }
        std::printf("SELFTEST OK\n");
        std::fflush(stdout);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "selftest 异常: %s\n", e.what());
        return 1;
    } catch (...) {
        std::fprintf(stderr, "selftest 未知异常\n");
        return 1;
    }
}

} // namespace rt
} // namespace ladderapp
