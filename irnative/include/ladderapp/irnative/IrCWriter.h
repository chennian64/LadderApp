#pragma once
// irnative 模块：IR -> C 源码生成器。
//
// 生成策略：**原生 Op 直译 + 慢路径区间桥接**。
//   · 位/整数/浮点运算与全部控制流（IF 组 / ELSE / END_IF / JMP / 段尾）
//     直译成 C 语句：Op 分派在编译期消失，IF 的真假目标与 ELSE/END_IF 的
//     配对在编译期静态求解。
//   · 变量访问分两条路（详见 LadderAbi.h）：普通变量按**编译期定下的槽号**
//     直接寻址宿主槽数组（无函数调用、无哈希查找）；直接地址 / AT 定位变量名 /
//     VAR_ACCESS 访问名走宿主回调 —— 它们共享存储单元，表达不成一对一的下标。
//   · 其余 Op（字符串 / 数组批量 / 元素间接寻址 / 文件 / BCD / 伺服 / MC /
//     指针解引用 / 各种陷阱）合并成"桥区间"，由一次回调交给解释器的同一份
//     语义实现执行 —— 覆盖率是全量的，而语义只有一份，不存在两处实现漂移。
//
// 为什么敢把控制流静态求解：解释器的 IF 组语义虽然写成"条件为真则 ifDepth_++
// 并顺序进体、为假则扫描到同级 ELSE/END_IF"，但两次扫描（IfFalse 与 ELSE 收尾）
// 都只依赖 Op 序列本身，与运行期数据无关 —— 于是它们是可以离线算出来的。
// 唯一与运行期相关的是 ifDepth_（跨段保持的嵌套计数），它被 ELSE/END_IF 用来
// 判定"裸边界"（<=0 即停段）；生成代码用一个同名局部量精确复刻它的加减时机，
// 因此即便 JMP 跳进 IF 体中间这类非结构化控制流，行为也与解释器一致。
#include <functional>
#include <string>
#include <vector>

#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {
namespace native {

// 生成结果：C 源码 + 编译期已知的槽表。
struct NativePlan {
    std::string source;                 // C99 源码（纯 ASCII，任何编译器都不会踩编码坑）
    std::vector<std::string> slotNames;     // 编译期槽号 -> 变量名（UTF-8）
    std::vector<int> slotIds;           // 编译期槽号 -> 宿主存储里的槽号（生成代码用这个）
    std::vector<bool> slotIndirect;     // 编译期槽号 -> 是否走回调（直接地址/AT 名/访问名）
    std::vector<bool> segCompiled;      // 该段是否生成了原生函数
    std::vector<int> segNativeOps;      // 该段的原生 Op 数（编译覆盖率诊断用）
    std::vector<int> segBridgeRanges;   // 该段的桥区间数
    std::vector<std::string> notes;     // 编译期诊断（不可编译的段及原因等）
    int totalNativeOps = 0;
    int totalBridgeOps = 0;
};

// 生成器。无状态，全部通过参数进出。
class IrCWriter {
public:
    // 槽号解析器：把变量名换成"宿主存储里的槽号"。宿主传自己的
    // IrInterpreter::SlotIndexOf，于是机器码里的槽号与运行期存储的槽号
    // 是同一套编号 —— 这是直连成立的前提。为空时退回编译器自己的顺序编号
    //（此时生成物不能直连宿主存储，只适合纯代码生成的自检）。
    using SlotIdFn = std::function<int(const std::string&)>;

    struct Options {
        // 不能直连槽数组的变量名：直接地址（%MW0）、AT 定位变量名、
        // VAR_ACCESS 访问名。它们的访问会被钉成宿主回调。
        std::vector<std::string> indirectVars;
        SlotIdFn slotId;
    };

    // segments 即 IrInterpreter::SetSegments 接收的形态（每段一个 Op 数组）。
    // 失败（内部错误）返回 false 并填 err；"某段不可编译"不算失败，
    // 而是记进 plan.notes 且 segCompiled[i] = false（宿主该段回退解释器）。
    static bool Write(const std::vector<std::vector<IrOp>>& segments, const Options& opt,
                      NativePlan& plan, std::string& err);
};

} // namespace native
} // namespace ladderapp
