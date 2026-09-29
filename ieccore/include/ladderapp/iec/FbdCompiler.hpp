#pragma once
// ieccore 模块：FBD 编译器 —— 将 FbdGraph 编译为通用 IR Op 序列。
// 纯 C++17，无 Qt。执行顺序按数据流拓扑排序（反馈环报错）。
// 布尔块输入统一归一化为 0/1；定时器/计数器语义与梯形图库一致
//（TON/TOF 与 LDmicro 相同的扫描周期累加模型，PT 单位 ms 且须为常数）。
#include <string>
#include <vector>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/iec/FbdModel.hpp"

namespace ladderapp {

struct FbdError {
    std::string nodeId;   // 出错节点（画布定位用；拓扑/边错误可为空）
    std::string message;
};

struct FbdCompileResult {
    bool ok = false;
    std::vector<IrOp> ops;   // 编译产物（失败时为空）
    std::vector<FbdError> errors;
};

class FbdCompiler {
public:
    // cycleUs 用于 TON/TOF 的 ms -> 扫描周期数换算
    explicit FbdCompiler(int cycleUs = 1000) : cycleUs_(cycleUs) {}

    // pouName 用于内部临时变量命名（跨 POU 唯一）。externalVars = 本 POU 看得见的
    // 变量名（接口 + 工程全局 + IO 位 + 轴状态）：为空是退化模式（老调用方只给图，
    // 名字照写），非空是严格模式 —— var/out 节点引用表里没有的名字就报错，不再让
    // 解释器"读即建 0"把拼错变量名变成静默错。判据与 IL 的 IlContext 同一条。
    FbdCompileResult Compile(const std::string& pouName, const FbdGraph& graph,
                             const std::vector<std::string>& externalVars = {});

private:
    int cycleUs_;
};

} // namespace ladderapp
