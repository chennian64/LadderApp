#pragma once
// 报警历史落盘（纯 C++17，无 Qt）。
//
// 位置：boot 目录下的 alarm_history.jsonl，一行一个 JSON 对象。报警**定义**住在
// 工程里，报警**记录**是设备现场数据 —— 与 Trace 采样点同一条口径：不进工程文件，
// 但要跨重启活着。选择 JSONL 而不是整段 JSON 数组：追加一条就是写一行，掉电最多
// 坏最后一行，读取时跳过坏行即可；整段数组一旦写坏就是全部历史都读不出来。
//
// 读取只留最近 AlarmEngine::kMaxEvents 条（与内存环形缓冲同一个上限）。文件超过
// 512 KB 时由调用方整写成最近的一批（Rewrite），避免长期运行把 Flash 写满。
#include <cstddef>
#include <string>
#include <vector>

#include "AlarmEngine.h"

namespace ladderapp {
namespace rt {

// bootDir 为空时用 BootProject::DefaultDir()
std::string AlarmHistoryPath(const std::string& bootDir);
// One file per alarm storage object (CODESYS: each DatabaseFileAlarmStorage owns its
// file). An empty `storage` is the project default and keeps the legacy file name, so
// existing histories are read as-is. Storage object names are identifier-shaped
// (ValidateAlarms enforces it), so they can go into a file name without escaping.
std::string AlarmHistoryPathFor(const std::string& bootDir, const std::string& storage,
                                const std::string& customPath = std::string(),
                                const std::string& subdirectory = std::string());

struct AlarmHistoryLoad {
    std::vector<AlarmEvent> events;  // 有效记录，旧 -> 新，最多 kMaxEvents 条
    std::size_t totalLines = 0;      // 非空行总数（含坏行）
    std::size_t badLines = 0;        // JSON 损坏/字段不全而跳过的行数
};

// 追加写入（每行 flush）。文件不存在时创建；父目录不存在时一并创建。
bool AppendAlarmHistoryFile(const std::string& path, const std::vector<AlarmEvent>& events,
                            std::string* err = nullptr);

// 读取。文件不存在 = 空历史（返回 true，不算错误）；打不开/读失败返回 false。
// 坏行只跳过并计数，不会让整份历史作废 —— 掉电写坏的通常只有最后一行。
// maxRecords = 最多取最近多少条（0 = AlarmEngine::kMaxEvents）；调用方按工程的报警
// 存储口径传，别让"文件里装着 3000 条、恢复时只认 500"变成第二份真相。
bool LoadAlarmHistoryFile(const std::string& path, AlarmHistoryLoad& out,
                          std::string* err = nullptr, std::size_t maxRecords = 0);

// 整份重写（压缩用）。走 BootProject::SaveText 的临时文件 + rename，掉电不会
// 留下半截文件。
bool RewriteAlarmHistoryFile(const std::string& path, const std::vector<AlarmEvent>& events,
                             std::string* err = nullptr);

// 删除历史文件；文件本来就不存在算成功。
bool ClearAlarmHistoryFile(const std::string& path, std::string* err = nullptr);

}  // namespace rt
}  // namespace ladderapp
