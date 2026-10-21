#pragma once
// 库存储库：本机安装的 .ldlib（独立于任何工程）。
//
// 与设备存储库同一条纪律（DeviceRepository.hpp）：
//   * 目录可被环境变量覆盖（测试用 LADDERAPP_LIBRARY_REPO），否则按用户目录；
//   * 安装 = **先解析、后拷贝**：装得进去的文件一定读得出来，坏文件不会进库；
//   * 同名同版本只能有一份（版本不同可并存，这正是"存储库"相对"导入本地文件"的
//     价值）；替换必须显式 replace，不静默覆盖；
//   * 卸载按"库名 + 版本"（大小写不敏感）找文件，手工拷进来的重复份一并删掉，
//     否则下一轮列表里又冒出来，看起来像卸载没生效。
// 纯 C++17（无 Qt）；UI 在 LibraryManagerDialog 的「从存储库添加 / 安装到存储库」。
#include <string>
#include <vector>

namespace ladderapp {

struct LibraryRepoEntry {
    std::string name;
    std::string version;      // 空 = 文件没写版本
    std::string vendor;
    std::string description;
    std::string path;         // .ldlib 的完整路径
};

// 环境变量 LADDERAPP_LIBRARY_REPO 优先；否则 Windows:
// %APPDATA%/LadderApp/LibraryRepository，其他平台 $XDG_CONFIG_HOME 或 ~/.config。
std::string LibraryRepositoryDir();

// 扫描存储库（目录不存在 = 空表，不是错误）。读不出来的文件逐条进 errors
// （"文件名: 原因"），不影响其余条目；同名同版本的手工重复份只保留第一份并记一条。
std::vector<LibraryRepoEntry> ListLibraryRepository(std::vector<std::string>* errors = nullptr);

// 安装一个 .ldlib。拒绝：读不出/解析失败、没有库名、没有任何内容（POU/TYPE/全局
// 变量全空）、同名同版本已存在（replace=false 时）。
bool InstallLibraryToRepository(const std::string& file, std::string& err,
                                bool replace = false);

// 按名 + 版本卸载所有匹配文件（大小写不敏感；version 为空 = 匹配未写版本的条目）。
bool UninstallLibraryFromRepository(const std::string& name, const std::string& version,
                                    std::string& err);

}  // namespace ladderapp
