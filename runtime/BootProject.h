#pragma once
// =============================================================================
// BootProject —— 启动工程与保持区（RETAIN）的落盘介质
//
// 为什么必须有这一层：在此之前运行时**没有任何持久化**，程序只活在上位机
// 下载时写的临时文件里（`DeviceServer.cpp` 装载完即 `remove`），RETAIN 也只在
// 进程内"装载期不覆盖已有值"（`IrInterpreter::InitVar`）。后果是 PLC 断电
// 或进程重启后必须人工重新下载 —— 这是"能不能放到现场"的否决项。
//
// 落盘三件事：
//   1. 工程源码（.ldproj 文本）—— 启动时自动装载，无需人工下载；
//   2. RETAIN 变量现值 —— IEC 的 RETAIN 语义要求掉电保持；
//   3. 原子写 —— 先写 .tmp 再 rename。写一半掉电把启动工程写坏 = 设备起不来，
//      比不持久化还糟。
//
// 掉电保存位置（DeviceSettings::powerFailSave）在这里才变成真行为：
//   RAM   = 不落盘（开发/调试用，也是历史行为）
//   Flash = 落盘到启动目录（默认 boot/）
//   SD    = 落盘到启动目录（与 Flash 同介质，目录可由 --boot-dir 指向外置存储）
// 两个非 RAM 档在本实现里指向同一套文件，区别只在运维把目录挂到哪里；
// 把它们分开是为了让上位机的设置项与实际行为一一对上，不再出现"设了没用"。
// =============================================================================
#include <map>
#include <string>

#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {
namespace rt {

class BootProject {
public:
    // 默认启动目录（相对运行时工作目录）
    static std::string DefaultDir();
    static std::string ProjectName();
    static std::string RetainName();
    // PERSISTENT 与 RETAIN 是**两个文件**：两者的清除时机不同（RETAIN 冷复位清、
    // PERSISTENT 只认显式删除），混在一个文件里，"删除保持数据"就无法只删其一。
    static std::string PersistentName();
    // dir 为空时用 DefaultDir()
    static std::string ProjectPath(const std::string& dir);
    static std::string RetainPath(const std::string& dir);
    static std::string PersistentPath(const std::string& dir);

    // ---- 原子写：写 .tmp -> flush -> rename ----
    // rename 在同一卷内是原子的，掉电要么拿到旧文件要么拿到新文件，不会拿到半截。
    static bool SaveText(const std::string& path, const std::string& text,
                         std::string* err = nullptr);
    static bool LoadText(const std::string& path, std::string& text,
                         std::string* err = nullptr);

    // RETAIN 值：{"name": {"k":"int"|"real"|"str", "v": …}}
    // 形态必须跟着走，否则 REAL 12.5 回读成整数 12，保持区就变成了"两份真相"。
    static bool SaveRetain(const std::string& path,
                           const std::map<std::string, IrValue>& values,
                           std::string* err = nullptr);
    // 回读失败（文件损坏/形态不认识）返回 false 并给 err：调用方应当**放弃恢复**
    // 而不是恢复一半 —— 一半的保持区比全丢更难排查。
    static bool LoadRetain(const std::string& path,
                           std::map<std::string, IrValue>& values,
                           std::string* err = nullptr);

    // 目录存在性（不存在时建；失败给 err）
    static bool EnsureDir(const std::string& dir, std::string* err = nullptr);
};

}  // namespace rt
}  // namespace ladderapp
