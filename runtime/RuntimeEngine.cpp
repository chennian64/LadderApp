// RuntimeEngine 实现：加载/编译、EtherCAT 生命周期、扫描线程、状态机、selftest。
// 并发约定：变量表/动作队列仅扫描线程访问（selftest 为单线程直调）；
// 控制状态用原子量；EtherCAT 管理器调用集中在扫描线程（Quit 先 join 再收尾）。
#include "RuntimeEngine.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>
#include <utility>

#include <nlohmann/json.hpp>

#include "ladderapp/common/DirectAddr.hpp"
#include "ladderapp/common/IecLib.hpp"
#include "ladderapp/common/IecExtLib.hpp"
#include "ladderapp/common/StInclude.hpp"
#include "ladderapp/common/StLink.hpp"
#include "ladderapp/iec/FbdCompiler.hpp"
#include "ladderapp/iec/IlEngine.hpp"
#include "ladderapp/iec/SfcCompiler.hpp"
#include "ladderapp/st/StEngine.hpp"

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
        return info != nullptr ? info->name : t;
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
long long StrAuxForType(const std::string& t) {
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

RuntimeEngine::~RuntimeEngine() { Quit(); }

// ---- I/O 绑定：工程 io 段 → 映射板 ----

ladderapp::VirtualChannels& RuntimeEngine::Io()
{
    // ioPanelSlave_ 必然是 virtCh_ 的键：构造函数先兜住 0，ApplyIoConfig 按
    // "0 + 通道表引用的从站"重建并把面板指向其中之一。所以这里不判存在性。
    return virtCh_[ioPanelSlave_];
}

std::string RuntimeEngine::IoSummary() const
{
    std::ostringstream ss;
    ss << "mode=" << ioMode_
       << " 输入映像 " << project_.io.inputBytes << " 字节"
       << " 输出映像 " << project_.io.outputBytes << " 字节"
       << " 通道表 " << project_.io.map.size()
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
    interp_.SetAreaLimit(DirectArea::Mem, static_cast<size_t>(mc.memBytes));
    interp_.SetAreaLimit(DirectArea::Input, static_cast<size_t>(mc.inputBytes));
    interp_.SetAreaLimit(DirectArea::Output, static_cast<size_t>(mc.outputBytes));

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

MemUsageReport RuntimeEngine::MemoryReport() const
{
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
    const size_t inB = static_cast<size_t>(cfg.inputBytes);
    const size_t outB = static_cast<size_t>(cfg.outputBytes);

    // ---- 有效通道表：工程 io.map ∪ 网络数据链接 ----
    const std::vector<NetworkManager::Binding>& nets = net_.Bindings();
    std::string overlaps;
    std::vector<IoMapEntry> effMap = EffectiveIoMap(cfg, nets, &overlaps);
    if (!overlaps.empty()) Log("I/O: 映射重叠：" + overlaps);
    const bool netBound = !nets.empty() &&
        std::any_of(nets.begin(), nets.end(), [](const NetworkManager::Binding& b) {
            return b.inCount > 0 || b.outCount > 0;
        });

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
    ioPanelSlave_ = 0;
    for (const auto& e : effMap) {
        if (e.input) { ioPanelSlave_ = e.slave; break; }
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
    Log("I/O " + IoSummary());
    if (ioMode_ == "off")
        Log("I/O: 不接板 —— %I 不被外灌、%Q 不推到板，控制台按键只改内存里的虚拟通道");
    else if (ioMode_ == "ethercat")
        Log("I/O: 现场通路是 bridge 的 GetIO/SetIO；面板键与上位机写的虚拟通道不进映像");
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
    if (!taskScheduled_) return scan;
    long long best = scan;
    for (const auto& t : schedTasks_)
        if (t.intervalUs > 0 && t.intervalUs < best) best = t.intervalUs;
    return best > 0 ? best : scan;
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
        st.single = tc.single;
        for (const auto& p : tc.pous) {
            auto it = segOf.find(p);
            if (it == segOf.end()) {
                Log("警告: 任务 " + st.name + " 里的 '" + p +
                    "' 不是可执行的 PROGRAM 段（不存在 / 不是 PROGRAM），该条分配忽略");
                continue;
            }
            st.segIds.push_back(it->second);
        }
        if (st.segIds.empty()) {
            Log("警告: 任务 " + st.name + " 没有任何可执行段，不会激活");
            continue;
        }
        schedTasks_.push_back(std::move(st));
    }
    if (schedTasks_.empty()) return;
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
        Log("警告: 以下 PROGRAM 未分配给任何任务，不会执行:" + s);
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
    t.lastUs = usedUs;
    if (usedUs > t.maxUs) t.maxUs = usedUs;
    long long limit = t.WatchdogLimit();
    if (limit <= 0) limit = basePeriodUs > 0 ? 2 * basePeriodUs : 0;
    if (limit <= 0 || usedUs <= limit) return false;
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
            if ((stop & bit) && t.single) t.pending = false;   // 停止撤掉未消费的触发
            if ((start & bit) && t.stopped) {
                t.stopped = false;
                Log("任务 " + t.name + " 启动（t.START()）");
            }
            // SINGLE 的 START = 触发一次（不管是否在跑，攒到下一次激活；不加日志——
            // 周期任务里每拍都 START 的话会刷爆日志，状态行里看 pending 即可）
            if ((start & bit) && t.single) t.pending = true;
            if ((reset & bit) && t.inError) {
                t.inError = false;
                Log("任务 " + t.name + " 复位：清除 ERROR 状态（t.RESET()；"
                    "任务变量的初值不动，那要等每实例作用域）");
            }
            if ((reset & bit) && t.single) t.pending = false;  // 复位连未消费的触发一起撤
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

std::string RuntimeEngine::TaskStatusText() const {
    if (schedTasks_.empty()) return "任务: 无任务表（每周期全段执行）";
    const uint64_t e = errBits_.load(std::memory_order_relaxed);
    const uint64_t s = stopBits_.load(std::memory_order_relaxed);
    std::string out = "任务（基周期 " + std::to_string(BasePeriodUs()) + " μs）:";
    for (size_t i = 0; i < schedTasks_.size(); ++i) {
        const ScheduledTask& t = schedTasks_[i];
        const char* st = (e & (1ULL << i))    ? "ERROR"
                       : (s & (1ULL << i))    ? "STOPPED"
                       : t.single && t.pending ? "PENDING"
                       : t.single              ? "IDLE"
                                               : "RUNNING";
        out += " " + t.name + "[" + st + "] interval=" +
               (t.single ? std::string("single-shot") : std::to_string(t.intervalUs) + "us") +
               " prio=" + std::to_string(t.priority) +
               " watchdog=" + std::to_string(t.WatchdogLimit()) +
               " last=" + std::to_string(t.lastUs) + "us max=" + std::to_string(t.maxUs) +
               "us segs=" + std::to_string(t.segIds.size());
    }
    return out;
}

std::vector<std::size_t> RuntimeEngine::TakeDueTasks(long long nowUs) {
    // 先落地 STOP/START/RESET 的请求再决定谁跑：放在这里而不是周期开头，是为了
    // "停过的任务下一拍就不在名单上"这个结论对控制台/单测也成立（它们不起扫描线程）。
    ApplyTaskRequests();
    std::vector<std::size_t> due;
    for (size_t i = 0; i < schedTasks_.size(); ++i) {
        const ScheduledTask& t = schedTasks_[i];
        if (t.inError || t.stopped) continue;
        // SINGLE 任务不看时钟，只看 START() 攒下的触发；周期任务照旧按 nextDueUs
        if (t.single ? !t.pending : t.nextDueUs > nowUs) continue;
        due.push_back(i);
    }
    if (due.empty()) return due;   // 这一拍没有任务到期（基周期比所有任务周期都快）

    // 同一拍里多个任务到期：优先级大的先跑，同优先级按声明序。单线程协作式调度，
    // 没有真抢占 —— 优先级只决定"谁先算"；看门狗是事后判（见 AccountActivation），
    // 超时的那个任务从下一拍起不再激活。
    std::sort(due.begin(), due.end(), [this](size_t a, size_t b) {
        const ScheduledTask& x = schedTasks_[a];
        const ScheduledTask& y = schedTasks_[b];
        if (x.priority != y.priority) return x.priority > y.priority;
        return a < b;
    });
    for (size_t i : due) {
        ScheduledTask& t = schedTasks_[i];
        if (t.single) {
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

void RuntimeEngine::RunScheduledCycle(long long nowUs) {
    for (size_t idx : TakeDueTasks(nowUs)) {
        ScheduledTask& t = schedTasks_[idx];
        const auto t0 = std::chrono::steady_clock::now();
        interp_.RunActivation(t.segIds);
        const long long usedUs = std::chrono::duration_cast<std::chrono::microseconds>(
                                     std::chrono::steady_clock::now() - t0).count();
        // 看门狗：超过线就转入 ERROR 并点名一次。旧行为只是限频告警、任务照样
        // 每拍跑，等于把"这一拍已经算不完了"这件事只写在日志里。
        if (AccountActivation(t, usedUs, BasePeriodUs())) {
            Log("任务 " + t.name + " 激活耗时 " + std::to_string(usedUs) +
                "μs 超过看门狗 " + std::to_string(t.WatchdogLimit()) +
                "μs → 转入 ERROR，后续不再激活（重新装载工程才复位）");
        }
    }
}

void RuntimeEngine::Log(const std::string& msg) {
    std::lock_guard<std::mutex> lk(logMtx_);
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmv{};
    localtime_s(&tmv, &t);
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                  now.time_since_epoch()).count() % 1000;
    char stamp[32];
    std::snprintf(stamp, sizeof(stamp), "[%02d:%02d:%02d.%03d]", tmv.tm_hour,
                  tmv.tm_min, tmv.tm_sec, static_cast<int>(ms));
    std::printf("%s %s\n", stamp, msg.c_str());
    std::fflush(stdout);
    // 环形缓冲：上位机 GetLog 服务读取（保持最近 kLogCapacity 条）
    if (logRing_.size() >= kLogCapacity) logRing_.erase(logRing_.begin());
    logRing_.push_back(std::string(stamp) + " " + msg);
}

void RuntimeEngine::LogScanOverrun(long long elapsedUs, long long periodUs) {
    auto now = std::chrono::steady_clock::now();
    if (now - lastOverrunLog_ < std::chrono::seconds(1)) return;  // 限频 1s
    lastOverrunLog_ = now;
    Log("警告: 扫描执行耗时 " + std::to_string(elapsedUs) + "us 超过周期 " +
        std::to_string(periodUs) + "us 的 2 倍");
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

int RuntimeEngine::LoadAndCompile(const std::string& path) {
    loaded_ = false;
    // 装载新工程先清空强制表：旧工程的槽名与新工程没有对应关系，留着就是
    // "某个名字永远写不进去"却又说不出为什么。CODESYS 同口径（下载清强制）。
    if (const std::size_t n = interp_.ReleaseAllForces())
        Log("装载新工程：撤除强制 " + std::to_string(n) + " 处");
    projectPath_ = path;
    varTypes_.clear();  // 变量类型表随工程重建（见 RuntimeEngine::VarTypes）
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
    // 工程文件所在目录：{#include} 的解析基准（POU 文本、TYPE 段、配置段都从这里找）
    std::string projDir;
    {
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
    StEngine st;
    std::map<std::string, StLinkedPou> linkedPous;
    // 已编译 POU 的签名表：被 PROGRAM（或后编的 FB）调用时用。编译顺序保证
    // 调用点上能看到的签名都已就位；FB 之间互相调用需按工程顺序书写。
    StPouCatalog catalog;
    // VAR RETAIN 变量名汇总（各 ST 编译结果 + 声明表），装载末尾交给解释器
    std::vector<std::string> retainNames;
    // 定位变量（x AT %MW0）的名字→地址登记，装载末尾交给解释器引到 I/O 映像上
    std::vector<std::pair<std::string, std::string>> addrBindings;
    // 未完成定位（x AT %I*）：只用于装载日志提示"偏移待组态补"，不参与绑定
    std::vector<std::string> incompleteLocs;
    // 可调用 POU（FB/FUNCTION）的编译输入：先标准库、后工程定义 —— 同名时用户的
    // 覆盖库（后写进 catalog/linkedPous 的赢），并且必须说出来：改了 TON 的源码却
    // 静默跑内置版本，是"看着没生效"那一类最难查的问题。
    std::vector<const PouDoc*> fbSources;
    for (const auto& libPou : IecStandardLibrary()) fbSources.push_back(&libPou);
    for (const auto& libPou : McMotionLibrary()) fbSources.push_back(&libPou);
    for (const auto& libPou : IecExtensionLibrary()) fbSources.push_back(&libPou);
    for (const auto& p : project_.pous) {
        if (p.kind == PouKind::Program) continue;
        fbSources.push_back(&p);
        if (IsLibraryPou(p.name))
            Log("POU '" + p.name + "' 与内置标准库同名，按工程里的定义编译（库版本被覆盖）");
    }

    // {#include "file"} 展开（宿主负责文件 I/O，stengine 不碰文件系统）：包含路径
    // 先按 POU 所在目录解析、再落到工程文件所在目录。展开失败即整体失败 —— 没展开的
    // 文本送进编译器会让指令静默变成一条被忽略的 pragma，用户以为引入了、其实没有。
    // 展开文本 -> 源文件的行映射：被包含文件里的语法错报那个文件的行，
    // 而不是拼接后的偏移（诊断按 POU 名索引，同一份文本编两次也只映射一次）。
    std::map<std::string, StIncludeMap> incMaps;
    std::vector<StPouSource> fbSrcs;
    fbSrcs.reserve(fbSources.size());
    for (const PouDoc* pp : fbSources) {
        const PouDoc& pou = *pp;
        if (pou.language != PouLanguage::St) {
            std::fprintf(stderr,
                         "%s: FUNCTION_BLOCK/FUNCTION 目前仅支持 ST 语言（当前 %s）\n",
                         pou.name.c_str(), PouLangName(pou.language));
            return 2;
        }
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
        incMaps.emplace(pou.name, std::move(inc));
    }

    // 按依赖顺序编译（前向引用）：源码里 FB 的书写顺序不再要求"被调方在前"，
    // 循环依赖（本运行时按内联展开、没有调用栈）会带着环上各条错误一起被拒绝。
    std::vector<StCompileResult> fbResults;
    std::vector<StError> fbErrs;
    if (!StEngine::CompileInDependencyOrder(fbSrcs, &types, &fbResults, &catalog, &fbErrs)) {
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

    for (size_t i = 0; i < fbSources.size(); ++i) {
        const PouDoc& pou = *fbSources[i];
        const StCompileResult& r = fbResults[i];
        if (r.declarationOnly) {
            // {disable code generation} 段里的 POU：签名进目录供调用侧校验，但没有
            // 实现。必须说出来 —— 调用点会明确报错（StLink），这里给一条装载线索。
            Log("POU '" + pou.name + "' 只有声明（源码位于 {disable code generation} 段内），不产生代码");
        }
        for (const auto& n : r.retains) retainNames.push_back(n);
        for (const auto& [nm, addr] : r.addrOf) addrBindings.emplace_back(nm, addr);
        for (const auto& [nm, loc] : r.incompleteLocs)
            incompleteLocs.push_back(nm + " AT " + loc);
        // FB/FUNCTION 的声明类型按基名暂存：实例前缀名（实例_基名）要到
        // ST_CALL 调用点才确定，届时按此表派生（Modbus/OPC UA 判 BOOL 用）
        for (const auto& d : r.varDecls)
            fbVarTypes_[pou.name][d.name] = NormIecType(d.type);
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
        linkedPous[pou.name] = std::move(lp);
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
    // 外部变量带类型表（ST PROGRAM 里访问外部结构体成员需要，例如工程自动生成的
    // AX0:AXIS_REF 上的 .Id）。FB 实例前缀名不在此表，按无类型标量退化（旧行为）。
    const std::vector<std::pair<std::string, std::string>> externalDecls =
        VisibleVarDecls(project_);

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
        for (const auto& tk : cfg.tasks) {
            TaskConfig d{tk.name, tk.hasInterval ? static_cast<int>(tk.intervalUs) : 0,
                         tk.priority, {}, 0, tk.hasSingle};
            derived.push_back(std::move(d));
        }
        for (const auto& r : cfg.resources)
            for (const auto& tk : r.tasks) {
                TaskConfig d{tk.name,
                             tk.hasInterval ? static_cast<int>(tk.intervalUs) : 0,
                             tk.priority, {}, 0, tk.hasSingle};
                derived.push_back(std::move(d));
            }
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
        if (pou->language == PouLanguage::Ld) {
            ops = pou->ir.ops;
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
            FbdCompiler fc(project_.ethercat.cycleUs);
            // 本 POU 看不见的变量名一律拒绝（与 IL 分支同一判据：变量表 + 工程共享
            // 变量 + LD 符号 + IO 位 + 轴状态）
            std::vector<std::string> fbdVars;
            for (const auto& v : pou->vars) fbdVars.push_back(v.name);
            for (const auto& vd : VisibleVarDecls(project_)) fbdVars.push_back(vd.first);
            FbdCompileResult r = fc.Compile(pou->name, g, fbdVars);
            if (!r.ok) {
                for (const auto& e : r.errors) {
                    std::fprintf(stderr, "%s: [%s] %s\n", pou->name.c_str(),
                                 e.nodeId.c_str(), e.message.c_str());
                }
                rc = 2;
                break;
            }
            ops = std::move(r.ops);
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
            SfcCompileResult r = sc.Compile(pou->name, ch, externalVars, &ictx);
            if (!r.ok) {
                for (const auto& e : r.errors) {
                    std::fprintf(stderr, "%s: %s: %s\n", pou->name.c_str(),
                                 e.context.c_str(), e.message.c_str());
                }
                rc = 2;
                break;
            }
            ops = std::move(r.ops);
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

    interp_.SetWarnSink([this](const std::string& m) { Log("警告: 解释器 " + m); });
    // 网络组态驱动先起：Modbus/EtherNet/IP/Melsec 主站与从站的通道要在下面
    // ApplyIoConfig 合成有效映射表之前就位（驱动起不来只记日志，不阻断装载）
    std::string netErr;
    if (!net_.Setup(project_.network, netErr) && !netErr.empty()) {
        Log("网络组态: " + netErr);
    }
    Log("网络组态: 驱动 " + std::to_string(net_.ActiveDriverCount()) + " 个、数据链接 " +
        std::to_string(net_.Bindings().size()) + " 条（驱动明细见上一行）");
    // 按工程 io 段接上"对面"：解释器每个周期头灌输入、周期尾推输出
    ApplyIoConfig();
    // 按工程 memory 段给 %M/%I/%Q 定容并实算各区已用（记忆区划分）
    if (!ApplyMemoryConfig()) return 6;
    interp_.SetSegments(std::move(segments));
    BuildSchedule(segmentPous);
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
    for (const auto& a : project_.ethercat.axes) axisVars_.push_back(AxisStatusVars(a.name));
    loaded_ = true;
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

std::uint64_t RuntimeEngine::UptimeMs() const {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - born_)
            .count());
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
    // 槽位形态说了算：REAL 槽收浮点（整数写入按 IEC 加宽），整型槽收整数，
    // 字符串槽收字符串并按**声明容量**截断（与程序内赋值同一条规则）。形态不符
    // 是双向的：数值写不进字符串槽、字符串也写不进数值槽，都点名进 skipped，
    // 不悄悄存个 0。同 SetVars 只写已存在槽位，上位机写错名字不凭空造变量。
    std::size_t applied = 0;
    // 快照在循环外取一次（循环内取是 O(N²) 全表拷贝且全程持锁）。
    const auto snap = interp_.ValueSnapshot();
    for (const auto& kv : values) {
        // 直接寻址单元住在映像里、不在 vars_ 表内，所以存在性要问快照：
        // 它们按整数形态呈现（位/字节/字/双字/长字都是整数值）
        const auto it = snap.find(kv.first);
        if (it == snap.end()) {
            if (skipped != nullptr) skipped->push_back(kv.first);
            continue;
        }
        // 分流按**声明类型**而不是槽位形态：REAL/LREAL 变量在程序首次浮点写
        // 之前槽位是整数形态（装载期 SetVar(v,0) 建槽），按形态判定会把上位机
        // 写的 12.5 截成 12。声明表查不到的直接寻址单元退回按快照形态判定。
        const auto vt = varTypes_.find(kv.first);
        const std::string t = vt != varTypes_.end() ? vt->second : std::string();
        const bool declReal = (t == "REAL" || t == "LREAL");
        const bool declStr = !t.empty() &&
                             (t.compare(0, 6, "STRING") == 0 ||
                              t.compare(0, 7, "WSTRING") == 0 ||
                              t == "CHAR" || t == "WCHAR");
        const bool strSlot = declStr || (!declReal && it->second.IsStr());
        if (strSlot) {
            // 字符串槽收字符串值，按声明容量截断（与程序内赋值同一条规则）。
            // 数值写不进字符串槽：那是形态不符，点名跳过而不是悄悄存个 0。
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
        if (declReal || it->second.IsReal()) {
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
    // 存在性先问快照（循环内取是 O(N²) 全表拷贝）：直接寻址单元住在映像里、
    // 不在 vars_ 表内，只查 vars_ 会把 %MW0 一类说成"不存在"。
    const auto snap = interp_.ValueSnapshot();
    std::size_t applied = 0;
    for (const auto& kv : values) {
        if (snap.find(kv.first) == snap.end()) {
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

std::vector<std::string> RuntimeEngine::RecentLog(std::size_t maxN) {
    std::lock_guard<std::mutex> lk(logMtx_);
    if (maxN == 0 || logRing_.empty()) return {};
    const std::size_t take = std::min(maxN, logRing_.size());
    return std::vector<std::string>(logRing_.end() - static_cast<std::ptrdiff_t>(take),
                                    logRing_.end());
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
        // 规格要求：SetDCParam(slave, cycleUs, 0)。
        // 注意：SOEM ec_dcsync0 的 cycletime 惯例为 ns（示例代码传 8000000），
        // 此处按规格字面传 cycleUs 值；若驱动 DC 同步异常需改为 ns（cycleUs*1000）。
        bridge_.SetDCParam(a.slave, static_cast<unsigned>(EffectiveCycleUs()), 0);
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
        Log("警告: 等待 5s 仍有从站未进入 OPERATIONAL，继续运行。" + detail);
    }

    for (const auto& a : project_.ethercat.axes) bridge_.SetMode(a.slave, a.mode);
    // 主站跑起来了才问得到各从站的位数：通道表越界在这里如实报，装载期不猜
    CheckIoMapBounds();
    return true;
}

void RuntimeEngine::StartScanThread() {
    if (scanStarted_) return;
    scanStarted_ = true;
    state_ = RunState::Running;
    Log("扫描线程启动: 状态=Running, cycleUs=" + std::to_string(EffectiveCycleUs()));
    scanThread_ = std::thread([this] { ScanLoop(); });
}

void RuntimeEngine::SetState(RunState s) {
    RunState old = state_.exchange(s);
    if (old == s) return;
    Log("状态: " + std::string(StateName(old)) + " -> " + StateName(s));
    if (s == RunState::Stopped) stopAxesPending_ = true;  // 由扫描线程执行全轴停止
}

void RuntimeEngine::StopAllAxes() {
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
                "继续等待它收尾；期间请勿强杀进程，轴还没被停止");
        scanThread_.join();
    }
    state_ = RunState::Stopped;
    // 停止运行带走全部强制：强制是给"在线调试这一版程序"用的临时手段，
    // 让它在停机后还悄悄改着输出，是现场最难查的那类问题（CODESYS 同口径）。
    if (const std::size_t n = interp_.ReleaseAllForces())
        Log("停止运行：撤除强制 " + std::to_string(n) + " 处");
    StopAllAxes();
    net_.StopAll();   // 网络驱动先于 EtherCAT 停：它们只碰映像与 socket，不碰轴
    bridge_.Exit();
    Log("运行时已退出（EtherCAT Exit）");
}

void RuntimeEngine::ScanLoop() {
    using clock = std::chrono::steady_clock;
    // 基周期：有任务表时可能是"最快任务周期"，否则就是工程扫描周期
    const auto period = std::chrono::microseconds(BasePeriodUs());
    const auto start = clock::now();
    auto next = start;
    while (!quit_.load(std::memory_order_relaxed)) {
        RunState st = state_.load(std::memory_order_relaxed);
        if (st == RunState::Running) {
            const long long nowUs = static_cast<long long>(
                std::chrono::duration_cast<std::chrono::microseconds>(clock::now() - start)
                    .count());
            auto t0 = clock::now();
            DoScanCycle(nowUs);
            auto elapsedUs = std::chrono::duration_cast<std::chrono::microseconds>(
                                 clock::now() - t0).count();
            if (elapsedUs > 2 * period.count())  // 周期超 2 倍：限频告警
                LogScanOverrun(elapsedUs, period.count());
        } else if (st == RunState::Stopped && stopAxesPending_.exchange(false)) {
            StopAllAxes();  // 在扫描线程内执行，避免与管理器跨线程竞争
        }
        // Paused/Stopped：不注入不执行不输出，保持调度节拍与 EtherCAT 循环
        next += period;
        auto now = clock::now();
        if (now - next > period) next = now;  // 落后过多则重置基准，避免补跑爆发
        std::this_thread::sleep_until(next);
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
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        InjectFeedback();
        if (taskScheduled_) {
            // 过程映像按**基周期**交换：一次输入采样、一次输出推送，中间按到期任务激活。
            // 不按任务各自灌/推 —— 那样同一拍里两个任务会看到两份不同的输入。
            interp_.CycleStart();
            RunScheduledCycle(nowUs);
            interp_.FlushOutputs();
        } else {
            interp_.RunOneCycle();   // 无任务表：段序全跑（与历史行为一致）
        }
        WriteOutputs();
        actions = interp_.TakeActions();
    }
    ExecuteActions(actions);
}

void RuntimeEngine::InjectFeedback() {
    const auto& axes = project_.ethercat.axes;
    for (size_t i = 0; i < axes.size() && i < axisVars_.size(); ++i) {
        const auto& a = axes[i];
        const auto& names = axisVars_[i];  // _ACT_POS/_ACT_SPD/_BUSY/_DONE/_ERR/_HOMED
        interp_.SetVar(names[0], bridge_.ActPosition(a.slave));
        interp_.SetVar(names[1], bridge_.ActSpeed(a.slave));
        interp_.SetVar(names[2], bridge_.IsBusy(a.slave) ? 1 : 0);
        interp_.SetVar(names[3], bridge_.IsDone(a.slave) ? 1 : 0);
        interp_.SetVar(names[4], bridge_.IsError(a.slave) ? 1 : 0);
        interp_.SetVar(names[5], bridge_.IsHome(a.slave) ? 1 : 0);
    }
    for (const auto& b : project_.ethercat.ioBits) {
        if (b.input) interp_.SetVar(b.name, bridge_.GetIO(b.slave, b.idx) ? 1 : 0);
    }
}

void RuntimeEngine::ExecuteActions(const std::vector<ServoAction>& actions) {
    const auto& axes = project_.ethercat.axes;
    for (const auto& act : actions) {
        if (act.axis < 0 || act.axis >= static_cast<int>(axes.size())) {
            Log("警告: 伺服动作轴号越界 axis=" + std::to_string(act.axis) +
                "，忽略（kind=" + ServoKindName(act.kind) + "）");
            continue;
        }
        int slave = axes[act.axis].slave;
        std::string msg = std::string("伺服动作下发: kind=") + ServoKindName(act.kind) +
                          " axis=" + std::to_string(act.axis) +
                          " slave=" + std::to_string(slave);
        switch (act.kind) {
        case ServoKind::Move:
            msg += " pos=" + std::to_string(act.position) + " speed=" + std::to_string(act.speed) +
                   " acc=" + std::to_string(act.acc) + " dec=" + std::to_string(act.dec) +
                   " abs=" + (act.absMove ? "1" : "0");
            Log(msg);
            bridge_.Move(slave, static_cast<int>(act.position),
                         static_cast<unsigned>(act.speed), static_cast<unsigned>(act.acc),
                         static_cast<unsigned>(act.dec), act.absMove);
            break;
        case ServoKind::Jog:
            // SERVO_JOG 映射 JogS（依据 EtherCatManager.cpp 源码研读，见
            // EtherCatBridge.h 注释 4）：梯形图编译器只为 JOG 暂存 speed/acc/dec
            // 三个槽位（third_party/ladder/intcode.cpp ELEM_SERVO_JOG，无 position），
            // Jog(distance) 需要距离参数故不适用；JogS 即速度模式点动。
            // 方向：speed 为有符号值，转 uint32 后保持二补码位型（CiA402 60FF
            // 为有符号 32 位速度），负速即反向。
            msg += " speed=" + std::to_string(act.speed) + " acc=" + std::to_string(act.acc) +
                   " dec=" + std::to_string(act.dec);
            Log(msg);
            bridge_.JogS(slave, true, static_cast<unsigned>(act.speed),
                         static_cast<unsigned>(act.acc), static_cast<unsigned>(act.dec));
            break;
        case ServoKind::Enable:
            msg += " enable=" + (act.enable ? std::string("1") : std::string("0"));
            Log(msg);
            bridge_.Enable(slave, act.enable);
            break;
        case ServoKind::Home:
            Log(msg);
            bridge_.Home(slave);
            break;
        case ServoKind::Stop:
            Log(msg);
            bridge_.Stop(slave);
            break;
        }
    }
}

void RuntimeEngine::WriteOutputs() {
    for (const auto& b : project_.ethercat.ioBits) {
        if (!b.input) bridge_.SetIO(b.slave, b.idx, interp_.GetVar(b.name) != 0);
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
                interp_.RunOneCycle();
            }
            std::vector<ServoAction> actions = interp_.TakeActions();
            nlohmann::json actJ = nlohmann::json::array();
            for (const auto& a : actions) actJ.push_back(ActionToJson(a));
            line["actions"] = actJ;

            nlohmann::json varJ = nlohmann::json::object();
            const std::map<std::string, long long> sorted = interp_.IntSnapshot();
            for (const auto& kv : sorted) varJ[kv.first] = kv.second;
            line["vars"] = varJ;

            std::printf("%s\n", line.dump().c_str());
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
