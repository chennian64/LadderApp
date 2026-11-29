#ifndef USERDATAROOT_H
#define USERDATAROOT_H

#include <QString>
#include <QStandardPaths>

#include "Config.hpp"

/// 活跃用户数据根的唯一解析口径（Personal Agent · Phase 0）。
///
/// `Configuration::userDataRoot()` 在未登录时返回空串，调用方需回落 AppDataLocation；
/// 这段三元表达式曾在 BotRegistry / PromptComposer / MemoryMaintainer / AIChatHelper /
/// ProjectContainer / AIChatDialogUiBinder 六处各写一遍 —— 任何一处漏改都会让记忆文件
/// 读写与 system prompt 注入落到不同目录（前端编辑可见、模型却读不到），且完全静默。
/// 统一到这里，新增消费点一律调 resolvedRoot()。
///
/// 注意：本文件是 header-only 内的 inline，不引入链接依赖 ——
/// MemoryMaintainer 的 MEMORY_MAINTAINER_SELF_TEST 单文件编译模式依赖这一点。
/// 线程：读的是 Configuration 的进程级静态，与既有调用方同样只在主线程调用。
namespace MVUserData {

inline QString resolvedRoot()
{
    const QString root = Configuration::userDataRoot();
    return root.isEmpty()
        ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        : root;
}

} // namespace MVUserData

#endif // USERDATAROOT_H
