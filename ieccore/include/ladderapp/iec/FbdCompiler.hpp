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

    // pouName 用于内部临时变量命名（跨 POU 唯一）。externalVars 未用（FBD 直接
    // 引用共享变量表），保留与 ST/IL 引擎对称。
    FbdCompileResult Compile(const std::string& pouName, const FbdGraph& graph,
                             const std::vector<std::string>& externalVars = {});

private:
    int cycleUs_;
};

} // namespace ladderapp
