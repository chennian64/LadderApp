// 拓扑装配：把一行行的文本配置变成环上的虚拟从站。
//
// 文本格式（每行一台，按顺序就是拓扑顺序——离主站最近的排在最前）：
//   # 注释
//   motor  [name=Axis1] [vendor=0x00100000] [product=0x000C0112]
//   io     [name=IO1]   [slots=0x620,0x620]
//
// motor 的 vendor/product 就是主站 EtherCatManager::IsMotorHC 认的那组值，
// 想让主站把它当别的型号就把 product 换成白名单里的另一个；io 的 slots 是槽位
// 模块代号（0x620=16DI/16DO、0x626=32DI、0x622=32DO）。
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ladderapp/ethercatsim/SimRing.hpp"
#include "ladderapp/ethercatsim/VirtualDrive.hpp"
#include "ladderapp/ethercatsim/VirtualIo.hpp"

namespace ladderapp {
namespace ecsim {

// 返回 false 时 err 里是给人看的原因（哪一行、哪个键不对）
bool BuildRing(const std::string& text, SimRing& ring,
               std::vector<std::unique_ptr<VirtualSlave>>& owners, std::string& err);

// 没给 --topology 时的缺省：一台虚拟伺服 + 一个 16DI/16DO 端子
std::string DefaultTopologyText();

}  // namespace ecsim
}  // namespace ladderapp
