#pragma once
// ieccore 模块：SFC 编译器 —— 将 SfcChart 编译为通用 IR Op 序列。
// 纯 C++17，无 Qt。转换条件与动作体复用 stengine（合成 PROGRAM 包装编译，
// 外部变量 = 工程共享变量表），因此 SFC 动作内可用完整 ST 语句子集。
//
// 动作体语言：ST 与 IL 都支持（IEC 不要求动作体是 ST，matiec 的 body_state 两种都认）。
// 转换条件仍然只有 ST —— 那是表达式，不是一段指令序列。
//
// 每扫描周期语义（全部编译为 IR，由 irvm 执行）：
//   1. 首周期初始化：初始步激活（$SFC_<pou>_INIT 标志）
//   2. 逐转换求 fire = 源步X AND 条件
//   3. 步状态方程：X' = (X AND NOT OR(出边fire)) OR OR(入边fire)
//   4. 动作执行：N=激活期间；P=激活沿；S/R=存储标志置/复位
//   5. 步上一拍状态保存（P 沿检测用）
#include <string>
#include <vector>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/iec/IlEngine.hpp"
#include "ladderapp/iec/SfcModel.hpp"

namespace ladderapp {

struct SfcError {
    std::string context;   // 出错对象描述（"步 Step0"、"转换 S0->S1"、"动作 Act1"）
    std::string message;
};

struct SfcCompileResult {
    bool ok = false;
    std::vector<IrOp> ops;   // 编译产物（失败时为空）
    std::vector<SfcError> errors;
};

class SfcCompiler {
public:
    explicit SfcCompiler(int cycleUs = 1000) : cycleUs_(cycleUs) {}

    // pouName 用于内部状态变量命名；externalVars 为条件/动作体可引用的变量全集。
    // ilCtx：IL 动作体的声明表（POU 自己的 var + 工程可见变量，带类型）。
    // **图里有 IL 动作体却没给这张表就直接报错**：没有它，IL 编出来的是"名字照写、
    // 类型未知"的退化产物 —— 未声明名不点名、REAL/位串不分流，表现是"编辑器里看着
    // 过了、下载后行为不对"。宁可报错也不悄悄退化（宿主侧 IL POU 走的是同一张表，
    // 见 RuntimeEngine::BuildIlContext）。
    SfcCompileResult Compile(const std::string& pouName, const SfcChart& chart,
                             const std::vector<std::string>& externalVars,
                             const IlContext* ilCtx = nullptr);

private:
    int cycleUs_;
};

} // namespace ladderapp
