#pragma once
// irnative 模块：IR 原生执行的运行期门面。
//
// 一件事：把"IR -> C 源码 -> 本机机器码动态库 -> 加载 -> 逐段执行"这条链
// 包成一个对象，并保证**解释器始终是可用的退路**：
//   · 没有 C 编译器（或编译失败）时 Build 返回 ok=false，调用方照常用解释器；
//   · 某段没有实质可原生化的 Op 时，该段自动走解释器；
//   · 两者共用同一个 IrInterpreter 实例的变量表 / 强制表 / IOB 映像 / IF 深度，
//     所以在同一次激活里混着跑不会分裂状态。
//
// 为什么不是"整程序替换"：真实工程里总有段落含字符串/文件/运动控制这类
// 需要宿主 C++ 对象参与的 Op，把它们也编译成机器码既不现实也无收益
// （生成代码仍要回调运行期）。逐段分派让"能加速的加速、不能的照旧"，
// 且任何一段的编译失败都不会影响整机的可运行性。
#include <memory>
#include <string>
#include <vector>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/irnative/IrCWriter.h"
#include "ladderapp/irvm/IrInterpreter.h"

namespace ladderapp {
namespace native {

// 解释器住在 ladderapp::rt（见 irvm/IrInterpreter.h）。这里引入名字是为了让
// 本头文件的签名读起来干净；下游不需要跟着写 rt:: 前缀。
using ladderapp::rt::IrInterpreter;

struct NativeBuildOptions {
    // 生成物目录；空 = 系统临时目录。生成的 .c / 动态库都放这里，
    // 析构时删除（Windows 上必须先把库卸载掉才能删）。
    std::string workDir;
    // 本机编译器的优化级别（0..3）。0 用于排查"是不是优化引起的差异"。
    int optLevel = 2;
    // 保留生成物不删（诊断：想看真正的 .c 长什么样时打开）
    bool keepArtifacts = false;
    // 把生成的 C 源码放进报告（大工程会很长，默认不带）
    bool includeSourceInReport = false;
    // 额外传给本机编译器的头文件搜索目录。默认由 CMake 注入的
    // LADDER_IRNATIVE_INCLUDE_DIR 提供（生成的 C 要 include LadderAbi.h）。
    std::vector<std::string> includeDirs;
    // 显式指定编译器可执行文件（空 = 自动探测）
    std::string compilerOverride;
    // 是否启用热路径耗时与桥 Op 分布诊断统计（默认关闭，避免 steady_clock::now() 开销）
    bool enableProfiling = false;
};

// 编译结果报告。失败时 stage / error 足以定位问题，不抛异常 ——
// "没有编译器"是完全正常的一种运行形态，不该让宿主去处理异常。
struct NativeBuildReport {
    bool ok = false;
    std::string stage;          // toolchain / codegen / write / compile / load / verify
    std::string error;          // 失败详情（编译器 stdout/stderr 原文透传，不转述）
    std::string toolchainDesc;  // 命中的编译器
    std::string sourcePath;
    std::string libPath;
    double codegenMs = 0.0;
    double compileMs = 0.0;
    double loadMs = 0.0;
    std::string cCode;                  // 生成的 C 源码（可选）
    std::vector<std::string> notes;     // 生成期诊断
    int totalSegments = 0;
    int nativeSegments = 0;
    int nativeOps = 0;
    int bridgeOps = 0;
    // 桥区间数。它是"执行期回调次数"的量级指标：桥区间每执行一次就是一次
    // 间接调用 + 一次 RunOpRange 进入，所以这个数直接决定桥接策略值不值。
    // 与 bridgeOps 一起看才有意义（7119 个桥 Op 落在 20 个区间里，和落在
    // 7000 个区间里，代价差三个数量级）。
    int bridgeRanges = 0;

    std::string Summary() const;
};

class IrNativeRuntime {
public:
    IrNativeRuntime();
    ~IrNativeRuntime();
    IrNativeRuntime(const IrNativeRuntime&) = delete;
    IrNativeRuntime& operator=(const IrNativeRuntime&) = delete;
    IrNativeRuntime(IrNativeRuntime&&) noexcept;
    IrNativeRuntime& operator=(IrNativeRuntime&&) noexcept;

    // 编译并装载。可重复调用（会先卸载上一次的产物）。
    // 失败不是异常路径：返回的报告里 ok=false，宿主继续用解释器即可。
    //
    // interp 是变量存储的唯一真相，两个用途：
    //   1. 槽号解析 —— 生成代码里的槽号取自 interp.SlotIndexOf()，于是机器码
    //      寻址的数组就是解释器真正持有的那块内存（这是直连成立的前提）；
    //   2. 间接名单 —— interp.IndirectVarNames() 给出不能直连的变量
    //      （地址形态 / AT 定位名 / VAR_ACCESS 访问名），它们的访问被钉成回调。
    // 装载期编译完成后解释器仍归调用方所有，本对象只借用它执行。
    //
    // **绑定约束**：本对象与"本次传入的段集合 + 这个解释器实例"绑定 ——
    // 段函数按段号硬编码、槽号按当时解释器的分配结果写死。换段集合或换解释器
    // 都必须重新 Build，否则会执行到错误的代码或寻址到别的实例的内存。
    NativeBuildReport Build(IrInterpreter& interp,
                            const std::vector<std::vector<IrOp>>& segments,
                            const NativeBuildOptions& options = NativeBuildOptions());

    // 卸载动态库并删除编译产物
    void Unload();

    bool Ready() const;
    int SegmentCount() const;
    int NativeSegmentCount() const;
    bool IsSegmentNative(int seg) const;
    const NativeBuildReport& Report() const;
    // 热路径诊断计时开关（可在运行期动态切换，默认关闭）
    void SetProfiling(bool enable);
    bool Profiling() const;

    // 让一个解释器实例的槽号表与本模块对齐。
    //
    // 为什么需要它：槽号是解释器按"变量名首次被访问的顺序"分配的，而机器码
    // 里写死的是 Build 那一刻的编号。同一个解释器实例天然一致（Build 就是
    // 往它上面分配），但"同一份 IR 要在多个实例上跑"时（单测对拍、编辑器
    // 仿真多会话），新实例必须按**同样的顺序**先把这些名字注册一遍，否则
    // 它会分出一套不同的编号，机器码随即寻址到别的变量。
    //
    // 顺带做一致性校验：返回 false 表示该实例的槽号分配已经与要求冲突
    //（典型原因是它先被另一份 IR 用过了）—— 这种实例不能跑本模块的原生代码。
    bool PrepareInterpreter(IrInterpreter& interp, std::string& err) const;

    // ---- 执行入口（语义与 IrInterpreter 的同名方法逐条一致）----
    // RunActivation：按给定顺序跑这些段；有原生函数的段走机器码，其余走解释器。
    // 返回值 = 是否命中断点而暂停（与 IrInterpreter::RunActivation 同义；
    // 原生段不会命中断点，所以只有解释段可能返回 true）。
    bool RunActivation(IrInterpreter& interp, const std::vector<int>& segIds);
    // RunOneCycle：CycleStart -> 全部段 -> FlushOutputs，与解释器同名方法同义。
    void RunOneCycle(IrInterpreter& interp);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace native
} // namespace ladderapp
