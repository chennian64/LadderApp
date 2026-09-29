#pragma once
// runtime 模块：EtherCAT C API 封装（纯 C++17，无 Qt）。
// third_party/ethercat/EtherCatApi.h 使用 ECT_EXPORT 宏但未自行定义
// （DLL 侧由 framework.h 定义为 dllexport），消费侧在此定义为 dllimport。
#ifndef ECT_EXPORT
#define ECT_EXPORT __declspec(dllimport)
#endif
#include <cstdint>  // EtherCatApi.h 使用 uint16_t 等但不自行包含
#include "EtherCatApi.h"

#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <vector>

namespace ladderapp {
namespace rt {

// EtherCatManager 源码研读结论（EtherCatManager.cpp）：
//   1. Init(adapter)：ec_init + ec_config_init，成功返回从站数（>0），失败返回 0
//      （内部 _lastError 打印）；wpcap/Packet 为 /DELAYLOAD 延迟加载，系统缺
//      WinPcap/Npcap 时首次调用抛 SEH 异常（0xC06D007E/007F），由本类 SEH 包装转错误。
//   2. PDO 交换不在监控线程：CheckRunState()/RestartState() 用
//      timeSetEvent(8ms) 起 Win32 多媒体定时器 RTthread 周期收发 processdata；
//      Loop() 只是“再起一个 ecatcheck 监控线程（默认 10ms 睡眠轮询 ScanOp()
//      驱动状态机 + 掉站恢复）并调用 CheckRunState()”，本身不阻塞、不睡眠，
//      全程仅调用一次。
//   3. Move/Jog/Home/Stop/Reset 内部 WaitSend() 等待 RT 节拍（每个约 8ms，
//      Move/Jog 最坏约 20+ 个节拍），会阻塞调用线程数百毫秒级别。
//   4. Jog(distance)=相对定位（Profile Position 模式新位置握手）；
//      JogS(condition,speed,acc,dec)=速度模式（0x3）condition 保持式点动，
//      内部还会 Enable(slave, condition)。
//   5. WaitRunStateAll()：最多 20 次 x 100ms 轮询，全部电机从站
//      （状态字 0x33/0x37 且 ec OP）才返回 true；无电机从站约 100ms 后返回 true。
//   6. IsError() 对无效从站返回 true（CheckSlave 失败短路）——Up() 前不得调用。
class EtherCatBridge {
public:
    EtherCatBridge() = default;
    ~EtherCatBridge();

    EtherCatBridge(const EtherCatBridge&) = delete;
    EtherCatBridge& operator=(const EtherCatBridge&) = delete;

    // 枚举网卡（C API：ListAllAdapters 返回数量，GetAdapter(id) 取名/越界为 null）。
    // 首次调用会触发 wpcap 延迟加载，SEH 保护转错误信息。
    bool ListAdapters(std::vector<std::string>& out, std::string& err);

    // 初始化主站。成功（返回从站数 >0）后 Up() 为 true；失败返回 false 不崩溃。
    bool Init(const std::string& adapter, int& slaveCount, std::string& err);
    bool Up() const { return up_; }

    // ---- 生命周期（以下仅 Up() 后调用；未 Up 时为安全 no-op/0 值）----
    void SetDCParam(int slave, unsigned cycleTime, int shiftTime);
    void SetHomeParam(int slave, int method, unsigned speedSwitch, unsigned speedZero, unsigned acc);
    void SetMode(int slave, int mode);
    void Config();
    void Loop();  // 内部起监控线程 + 8ms RT PDO 定时器；只调一次
    bool WaitRunStateAll();
    void Exit();

    // ---- 反馈 ----
    int32_t ActPosition(int slave);
    int32_t ActSpeed(int slave);
    bool IsBusy(int slave);
    bool IsDone(int slave);
    bool IsError(int slave);
    bool IsHome(int slave);
    bool IsEnable(int slave);
    bool IsReady(int slave);

    // ---- 动作 / IO ----
    void Move(int slave, int position, unsigned speed, unsigned acc, unsigned dec, bool abs);
    void JogS(int slave, bool condition, unsigned speed, unsigned acc, unsigned dec);
    void Home(int slave);
    void Enable(int slave, bool enable);
    void Stop(int slave);
    bool GetIO(int slave, int idx);
    void SetIO(int slave, int idx, bool value);
    // 从站数字量通道位数（I/O 映射表的越界检查与加载日志用）。
    // 返回 0 = 不知道（主站未运行 / 该从站不是 IO 从站），调用侧不得据此报越界。
    // fake 模式按 kFakeIoBits 上报：没有真实 PDO 描述，报 0 会把所有映射误判成越界。
    int IoInputBits(int slave);
    int IoOutputBits(int slave);
    static constexpr int kFakeIoBits = 128;

    // ---- fake 模拟模式（无 EtherCAT 硬件时模拟 fake 马达 + fake IO）----
    // SetFakeMode(true) 后所有接口不再触碰真实硬件/DLL：
    //   Init 直接成功（slaveCount = 预设从站数，0 时取 1），WaitRunStateAll 立即 true。
    // 马达模拟：位置/速度/回零运动按真实时间积分（在反馈与状态查询时推进），
    //   speed 单位 counts/s，acc/dec 单位 counts/s²；到点即停（busy→done）。
    // IO 模拟：输入位由 FakeSetInput 预置（默认 false），输出位记录供检查。
    // 注：FakeSetInput/FakeGetOutput 可在扫描线程外调用（内部加锁）。
    void SetFakeMode(bool enable, int slaveCount = 0);
    bool FakeMode() const { return fakeMode_; }
    // fake 总线往返耗时：真实的 Move/JogS/Home/Enable/Stop 内部 WaitSend() 等 RT
    // 节拍（文件头结论 3），单次几十 ms、Move 最坏数百 ms；fake 默认 0 = 立即返回，
    // 于是"总线慢"这一条在现场会碰到的事，测试里从来复现不出来。给了这个旋钮，
    // 就能把扫描线程卡在动作下发里，从而断言它**没有**占住变量锁（见 RuntimeEngine
    // 的 DoScanCycle）。只在动作下发路径生效，反馈/IO 查询不受影响。
    void FakeSetActionDelayUs(long long us) { fakeActionDelayUs_ = us; }
    void FakeSetInput(int slave, int idx, bool value);
    bool FakeGetInput(int slave, int idx);
    bool FakeGetOutput(int slave, int idx);

private:
    // fake 马达单轴状态（fakeMtx_ 保护；运动在 FakeTickLocked 中按 dt 积分推进）
    struct FakeMotor {
        std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
        int32_t pos = 0;
        int32_t vel = 0;        // 当前速度（有符号 counts/s）
        unsigned acc = 0, dec = 0;  // 最近一次动作的加减速（counts/s²）
        bool moving = false;    // 位置模式（Move）
        int32_t target = 0;
        unsigned cruise = 0;    // 位置模式巡航速度
        bool jogging = false;   // 速度模式（JogS condition=true）
        int32_t jogVel = 0;     // 速度模式目标速度（有符号）
        bool homing = false;    // 回零中（向 0 运动，固定速度）
        bool enabled = false;
        bool homed = false;
    };

    static long long IoKey(int slave, int idx) {
        return static_cast<long long>(slave) * 65536 + idx;
    }
    void FakeRampLocked(FakeMotor& m, int32_t targetVel, unsigned acc, double dt);
    void FakeTickLocked(FakeMotor& m);
    // 动作下发路径上的总线往返模拟：**不持 fakeMtx_** 地等（真实驱动里这段等待
    // 发生在调用线程，不挡住别的从站查询）。0 时立即返回。
    void FakeWaitBusRoundTrip();

    bool up_ = false;
    bool fakeMode_ = false;
    int fakeSlaveCount_ = 0;
    long long fakeActionDelayUs_ = 0;  // fake 总线往返耗时（见 FakeSetActionDelayUs）
    std::mutex fakeMtx_;
    std::map<int, FakeMotor> fakeMotors_;
    std::map<long long, bool> fakeIn_;   // key = slave*65536 + idx
    std::map<long long, bool> fakeOut_;
};

} // namespace rt
} // namespace ladderapp
