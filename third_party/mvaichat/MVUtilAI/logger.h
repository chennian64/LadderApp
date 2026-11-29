#ifndef MVUTILAI_LOGGER_FORWARD_H
#define MVUTILAI_LOGGER_FORWARD_H

// 转发头，不维护副本。
//
// 编译 MVToolBase / MVisionFlow 时 include 路径里 MVUtilAI 排在 MVUtil 之前，
// `#include "logger.h"` 会先命中本文件。历史上这里放过一份完整副本，结果漂移了：
// logger.cpp 实际编译在 MVUtilAI 工程里（见 MVUtilAI.pro 的 $$PWD/../MVUtil/logger.cpp），
// 用的是 MVUtil/logger.h；而消费方从这里拿到的是旧副本 —— 单例签名一改就变成
// LNK2019「无法解析 Logger::self(void)」。统一转发到真身，两份永远不可能再分叉。
//
// 守卫名故意与真身（LOGGER_H）不同：同名会让真身误以为已被包含而整份跳过。
#include "../MVUtil/logger.h"

#endif // MVUTILAI_LOGGER_FORWARD_H
