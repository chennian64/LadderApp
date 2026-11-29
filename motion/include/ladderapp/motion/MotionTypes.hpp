// motion 模块基础类型：轴/组标识、轴缩放、组与凸轮表配置镜像。
// 纯 C++17 POD，刻意不依赖 common/ProjectDoc —— runtime 与编辑器装载后把
// ProjectDoc 的配置翻译成这里的镜像，motion 层（及 irvm 集成测试）可独立链接。
#pragma once

#include <string>
#include <vector>

#include <cstdint>

namespace ladderapp {
namespace motion {

using McAxisId = int;       // 0 基轴号（对应工程 ethercat.axes 下标；-1 = 未绑定）
using McGroupId = int;      // 0 基轴组号（对应 ethercat.groups 下标；-1 = 未绑定）
using McTableId = std::uint32_t;  // 凸轮表工程 Id（MC_* 的 TableNumber:DWORD）

// 轴缩放：counts = 工程单位 * Num / Den（位置 counts；速度 counts/s；加速度 counts/s^2）。
// Num/Den 必须均为正（装载期 ValidateEtherCatConfig 已拒非正；运行期换算再防御一次）。
struct AxisScale {
    std::int64_t num = 1;   // countsPerUnitNum
    std::int64_t den = 1;   // countsPerUnitDen

    bool valid() const noexcept { return num > 0 && den > 0; }
};

// 单轴运动侧配置镜像（只保留运动层关心的字段；从 ProjectDoc::AxisConfig 翻译）。
struct AxisMotionConfig {
    std::string name = "AX0";
    int slave = 1;                  // EtherCAT 从站号（1 基）
    AxisScale scale;                // 工程单位 ↔ counts
    std::string unit = "pulse";     // 工程单位名（mm/度…，展示用）
    double maxFollowingError = 0.0; // 允许最大跟随误差（工程单位；<=0 表示关闭监控）
};

// 轴组：成员为 0 基轴号，合法组 1..8 个且不重复（装载期校验）。
struct AxisGroupSpec {
    std::string name = "G0";
    std::vector<McAxisId> axes;
};

// 凸轮表点对（主/从位置均为工程单位 LREAL，主轴序列须严格单调、至少 2 点）。
struct CamPoint {
    double master = 0.0;
    double slave = 0.0;
};

struct CamTableSpec {
    std::string name = "C0";
    bool periodic = false;
    std::vector<CamPoint> points;
};

}  // namespace motion
}  // namespace ladderapp
