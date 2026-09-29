#pragma once
// IEC 61131-3 扩展指令库（对齐国产 PLC 的扩展指令集）：日期和时间 / 字符串 /
// 队列 / BCD 码 / 格雷码 / 模拟监视与波形 / 滤波 / PID / 表格和区间 / 文件操作 /
// 诊断与系统（SysHC_*）。
//
// 与 IecStandardLibrary 同一机制：ST 源码字符串 + 装载期先编库后编工程，
// 用户同名定义覆盖库版本。需要宿主能力的部分（墙上时钟、文件 I/O、字符串
// 大小写/裁剪/千分位）经 __SYS_*/__FILE_*/TOUCASE 等内建函数落地（见
// stengine 的 StCodegen EmitCall/EmitStringExpr 分支）。
//
// 仿真口径（README 有完整说明）：
//  · 日期/时间以 1970-01-01 起算；SetSystemDate 真改本机时钟（可能因权限失败）。
//  · SysHC_* 诊断/系统族是硬件相关接口，仿真环境返回空闲值或 uStatus=16#00FF_FFFF
//    （"不支持"），保证用户程序能编译、能跑、能区分"没实现"。
//  · 表格和区间的数组形参固定 ARRAY[0..63] OF REAL。
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {

// 全部扩展库 POU（FUNCTION / FUNCTION_BLOCK，ST 源码），装载语义与
// IecStandardLibrary 相同：先编库、后编工程，同名工程定义覆盖库版本。
const std::vector<PouDoc>& IecExtensionLibrary();

} // namespace ladderapp
