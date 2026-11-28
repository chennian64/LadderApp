#include "AppIcons.h"

#include "Theme.h"   // 墨线色随主题走

#include <QCoreApplication>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QSvgRenderer>

#include <map>

namespace {

using Key = const char*;
// 墨线（前景线）在图标体里统一写成 kInkMarker，渲染时按主题替换成下面两者之一：
//   浅色主题 → kInkLight（深板岩，白底上清晰）；深色主题 → kInkDark（亮线，与改前一致）
constexpr const char* kInkMarker = "#6b7787";
constexpr const char* kInkLight  = "#6b7787";   // 浅色主题：深板岩，白底上清楚
constexpr const char* kInkDark   = "#d7dee8";   // 深色主题：亮线（与改前一致）
// 全部图标为 16×16 视窗、path/rect/circle 手绘（无 <text>，跨机渲染一致）。
// 颜色规范：墨线（前景线）统一写 #6b7787，渲染时按当前主题替换成
//           kInkLight（浅色底用深板岩）/ kInkDark（深色底用亮线），
//           这样同一份图标在深浅两种标题栏/工具条上都不发虚；
//           蓝 #4f8cff 绿 #35c287 青 #39c5cf 琥珀 #f0b429
//           紫 #b06cd8 橙 #e88b3a 红 #e5534b
const std::map<QString, QByteArray> kIcons = {
// ---------------- 设备树 ----------------
{"project", R"svg(<path d='M1.5 4.5 Q1.5 3 3 3 h3.2 l1.6 2 H13 Q14.5 5 14.5 6.5 V12 Q14.5 13.5 13 13.5 H3 Q1.5 13.5 1.5 12 Z' fill='#4f8cff' fill-opacity='0.85'/><path d='M1.5 6.6 H14.5' stroke='#ffffff' stroke-opacity='0.25' stroke-width='1'/>)svg"},
{"device", R"svg(<rect x='2' y='2.5' width='12' height='11' rx='1.5' fill='#1f6f4a'/><rect x='5.5' y='5.5' width='5' height='5' rx='0.8' fill='#6b7787' fill-opacity='0.92'/><path d='M4 4.2 h1.4 M7.3 4.2 h1.4 M10.6 4.2 h1.4 M4 11.8 h1.4 M7.3 11.8 h1.4 M10.6 11.8 h1.4' stroke='#6b7787' stroke-opacity='0.75' stroke-width='0.9' stroke-linecap='round'/>)svg"},
{"diag", R"svg(<path d='M8 2.2 L14.2 13 H1.8 Z' fill='#f0b429'/><path d='M8 6 v3.2' stroke='#20242a' stroke-width='1.4' stroke-linecap='round'/><circle cx='8' cy='11.4' r='0.85' fill='#20242a'/>)svg"},
{"network", R"svg(<circle cx='8' cy='3.4' r='1.8' fill='#39c5cf'/><circle cx='3.4' cy='12' r='1.8' fill='#39c5cf'/><circle cx='12.6' cy='12' r='1.8' fill='#39c5cf'/><path d='M6.9 5 L4.3 10.3 M9.1 5 L11.7 10.3 M5.2 12 h5.6' stroke='#39c5cf' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"plclogic", R"svg(<path d='M1.5 4.5 Q1.5 3 3 3 h3.2 l1.6 2 H13 Q14.5 5 14.5 6.5 V12 Q14.5 13.5 13 13.5 H3 Q1.5 13.5 1.5 12 Z' fill='#5d6b7e'/><rect x='5' y='6.8' width='6' height='4.4' rx='0.8' stroke='#6b7787' stroke-width='1'/><path d='M11 9 h1.6 M3.4 9 h1.6' stroke='#6b7787' stroke-width='1' stroke-linecap='round'/>)svg"},
// POU 分组文件夹（纯组织层级，与"打开文件夹"工具条图标区分开）
{"folder", R"svg(<path d='M1.8 12.6 V3.6 h4.4 l1.6 2 h6.4 v7 Z' fill='#4f8cff' fill-opacity='0.26' stroke='#4f8cff' stroke-width='1.2' stroke-linejoin='round'/><path d='M1.8 6.7 h12.4' stroke='#4f8cff' stroke-width='1'/>)svg"},
{"application", R"svg(<rect x='2.5' y='2.5' width='4.6' height='4.6' rx='1' fill='#4f8cff'/><rect x='8.9' y='2.5' width='4.6' height='4.6' rx='1' fill='#4f8cff' fill-opacity='0.5'/><rect x='2.5' y='8.9' width='4.6' height='4.6' rx='1' fill='#4f8cff' fill-opacity='0.5'/><rect x='8.9' y='8.9' width='4.6' height='4.6' rx='1' fill='#4f8cff'/>)svg"},
{"library", R"svg(<rect x='2' y='2.8' width='1.6' height='10.4' rx='0.4' fill='#4f8cff'/><rect x='5.2' y='2.8' width='1.6' height='10.4' rx='0.4' fill='#39c5cf'/><path d='M6.8 8.2 h7.2 Q14.4 8.2 14.4 9.4 V11.4 Q14.4 12.6 13.2 12.6 H6.8 Z' stroke='#6b7787' stroke-width='1.1' fill='none'/><path d='M6.8 8.2 V4.2 Q6.8 3 8 3 H10.6 Q11.8 3 11.8 4.2 V7.2' stroke='#6b7787' stroke-width='1.1' fill='none'/>)svg"},
{"globals", R"svg(<rect x='2' y='3' width='12' height='10' rx='1.2' stroke='#2fb37e' stroke-width='1.2'/><path d='M2 6.3 h12 M2 9.6 h12 M6.3 3 v10 M10 3 v10' stroke='#2fb37e' stroke-width='1'/>)svg"},
{"types", R"svg(<path d='M6 3 Q4 3 4 5 v1.5 Q4 8 2.8 8 Q4 8 4 9.5 V11 Q4 13 6 13' stroke='#b06cd8' stroke-width='1.3' stroke-linecap='round'/><path d='M10 3 Q12 3 12 5 v1.5 Q12 8 13.2 8 Q12 8 12 9.5 V11 Q12 13 10 13' stroke='#b06cd8' stroke-width='1.3' stroke-linecap='round'/><circle cx='8' cy='8' r='1' fill='#b06cd8'/>)svg"},
{"taskcfg", R"svg(<circle cx='8' cy='8.6' r='5.4' stroke='#e88b3a' stroke-width='1.3'/><path d='M8 6 V8.6 L10.2 10' stroke='#e88b3a' stroke-width='1.3' stroke-linecap='round'/><path d='M6.2 1.8 h3.6' stroke='#e88b3a' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"task", R"svg(<circle cx='8' cy='8' r='5.6' stroke='#e88b3a' stroke-width='1.3'/><path d='M8 5.2 V8 L10.2 9.4' stroke='#e88b3a' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"resources", R"svg(<path d='M2.5 13.5 h11' stroke='#35c287' stroke-width='1.2' stroke-linecap='round'/><rect x='3.4' y='8' width='2.2' height='4.5' rx='0.5' fill='#35c287'/><rect x='6.9' y='5' width='2.2' height='7.5' rx='0.5' fill='#35c287' fill-opacity='0.75'/><rect x='10.4' y='2.8' width='2.2' height='9.7' rx='0.5' fill='#35c287' fill-opacity='0.5'/>)svg"},
{"ethercat", R"svg(<circle cx='8' cy='8' r='6' stroke='#39c5cf' stroke-width='1.3'/><circle cx='8' cy='8' r='2.3' stroke='#39c5cf' stroke-width='1.1'/><path d='M8 2 v2.3 M8 11.7 V14 M2 8 h2.3 M11.7 8 H14' stroke='#39c5cf' stroke-width='1.1' stroke-linecap='round'/>)svg"},
// 轴组：三个轴节点用连线串起来（与单轴图标区分）
{"axisgroup", R"svg(<circle cx='3' cy='8' r='1.7' stroke='#2fb37e' stroke-width='1.2'/><circle cx='8' cy='8' r='1.7' stroke='#2fb37e' stroke-width='1.2'/><circle cx='13' cy='8' r='1.7' stroke='#2fb37e' stroke-width='1.2'/><path d='M4.7 8 h1.6 M9.7 8 h1.6' stroke='#2fb37e' stroke-width='1.2'/>)svg"},
// 凸轮表：主/从位置曲线（一段升程 + 回程）
{"cam", R"svg(<path d='M1.8 11.6 C4.6 4.2 11.4 4.2 14.2 11.6' stroke='#e88b3a' stroke-width='1.3'/><path d='M1.8 11.6 H14.2' stroke='#6b7787' stroke-width='1.1' stroke-dasharray='2 1.4'/><circle cx='8' cy='5.6' r='1.1' fill='#e88b3a'/>)svg"},
// 掉电保持：电池 + 闪电（掉电后保留）
{"retain", R"svg(<rect x='1.8' y='4.6' width='10.4' height='8' rx='1.3' stroke='#2fb37e' stroke-width='1.3'/><path d='M13.4 7 v3' stroke='#2fb37e' stroke-width='1.5' stroke-linecap='round'/><path d='M8.2 6 L5.9 9 h2.6 L7 12.2' stroke='#f0b429' stroke-width='1.2' stroke-linejoin='round'/>)svg"},
// 符号配置：标签 + 孔（对外导出的符号）
{"symbol", R"svg(<path d='M8.2 2.3 H13.6 V7.7 L7.8 13.5 L2.4 8.1 Z' stroke='#39c5cf' stroke-width='1.3' stroke-linejoin='round'/><circle cx='11.2' cy='4.7' r='1.1' fill='#39c5cf'/>)svg"},
{"axis", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#2fb37e' stroke-width='1.3'/><path d='M5.2 11 V5.4 L8 8.6 L10.8 5.4 V11' stroke='#2fb37e' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"io", R"svg(<path d='M5 2.8 v2.6 M8 2.8 v2.6 M11 2.8 v2.6' stroke='#b06cd8' stroke-width='1.3' stroke-linecap='round'/><rect x='3' y='5.4' width='10' height='7.8' rx='1.2' stroke='#b06cd8' stroke-width='1.2'/><path d='M5.2 9.3 h5.6' stroke='#b06cd8' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"io_in", R"svg(<rect x='6' y='5' width='8.5' height='6' rx='1.2' stroke='#2fb37e' stroke-width='1.2'/><path d='M1 8 h4.2 M3.4 6.2 L5.4 8 L3.4 9.8' stroke='#2fb37e' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"io_out", R"svg(<rect x='1.5' y='5' width='8.5' height='6' rx='1.2' stroke='#e88b3a' stroke-width='1.2'/><path d='M10.4 8 h4 M12.6 6.2 L14.6 8 L12.6 9.8' stroke='#e88b3a' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// ---------------- 设备目录（EtherCAT 从站型号，网络组态拓扑用）----------------
// 主站：PLC 机箱 + 向右的总线
{"ec_master", R"svg(<rect x='1.8' y='4.2' width='8.4' height='7.6' rx='1.1' fill='#1f6f4a'/><rect x='3.4' y='6' width='5.2' height='4' rx='0.6' stroke='#6b7787' stroke-width='1'/><path d='M11 8 h3.4 M12.6 6.4 L14.4 8 L12.6 9.6' stroke='#35c287' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// 耦合器：带网口的模块（分支起点）
{"ec_coupler", R"svg(<rect x='2.2' y='4.4' width='7.8' height='7.2' rx='1.1' stroke='#39c5cf' stroke-width='1.2'/><rect x='10.4' y='6.2' width='3.4' height='3.6' rx='0.6' stroke='#39c5cf' stroke-width='1.1'/><path d='M4.4 2.6 v1.8 M7.4 2.6 v1.8' stroke='#39c5cf' stroke-width='1.1' stroke-linecap='round'/>)svg"},
// 数字量输入：箭头指向模块
{"ec_di", R"svg(<rect x='6.4' y='4.6' width='7.6' height='6.8' rx='1' stroke='#2fb37e' stroke-width='1.2'/><path d='M1 8 h3.6 M3.2 6.3 L5 8 L3.2 9.7' stroke='#2fb37e' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// 数字量输出：箭头离开模块
{"ec_do", R"svg(<rect x='2' y='4.6' width='7.6' height='6.8' rx='1' stroke='#e88b3a' stroke-width='1.2'/><path d='M10.6 8 h3.6 M12.6 6.3 L14.4 8 L12.6 9.7' stroke='#e88b3a' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// 数字量 IO：双向箭头
{"ec_io", R"svg(<rect x='4.6' y='4.6' width='6.8' height='6.8' rx='1' stroke='#b06cd8' stroke-width='1.2'/><path d='M1 8 h2.6 M3.2 6.4 L4.4 8 L3.2 9.6 M15 8 h-2.6 M12.8 6.4 L11.6 8 L12.8 9.6' stroke='#b06cd8' stroke-width='1.1' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// 模拟量输入：模块里的正弦（连续量）
{"ec_ai", R"svg(<rect x='1.6' y='4.4' width='12.8' height='7.2' rx='1' stroke='#4f8cff' stroke-width='1.2'/><path d='M3.2 9.4 q1.3 -3.4 2.6 0 q1.3 3.4 2.6 0 q1.3 -3.4 2.6 0' stroke='#4f8cff' stroke-width='1.1' fill='none'/>)svg"},
// 模拟量输出：阶梯波
{"ec_ao", R"svg(<rect x='1.6' y='4.4' width='12.8' height='7.2' rx='1' stroke='#f0b429' stroke-width='1.2'/><path d='M3.2 10.2 V6.4 h3 V10 h3 V6.4 h3 v3.8' stroke='#f0b429' stroke-width='1.1' fill='none'/>)svg"},
// 驱动/伺服：驱动器 + 电机轴
{"ec_drive", R"svg(<rect x='1.8' y='4' width='8.2' height='8' rx='1.2' stroke='#e5534b' stroke-width='1.2'/><circle cx='12' cy='8' r='2.6' stroke='#e5534b' stroke-width='1.2'/><path d='M4.2 6.6 h3.4 M4.2 9.4 h3.4' stroke='#e5534b' stroke-width='1.1' stroke-linecap='round'/><path d='M10 8 h-0.2' stroke='#e5534b' stroke-width='1.1'/>)svg"},
// 通用从站：机箱
{"ec_other", R"svg(<rect x='2.4' y='3.6' width='11.2' height='8.8' rx='1.2' stroke='#6b7787' stroke-width='1.2'/><path d='M4.6 6.2 h6.8 M4.6 8.4 h4.2' stroke='#6b7787' stroke-width='1.1' stroke-linecap='round'/><circle cx='11.6' cy='10.4' r='1' fill='#6b7787'/>)svg"},
// ---------------- POU 语言/类型 ----------------
{"pou_ld", R"svg(<path d='M2.5 2.5 v11 M13.5 2.5 v11' stroke='#6b7787' stroke-width='1.4' stroke-linecap='round'/><path d='M2.5 8 h3.2' stroke='#6b7787' stroke-width='1.1' stroke-linecap='round'/><path d='M5.7 6 v4 M8.1 6 v4' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/><path d='M8.1 8 h2.2' stroke='#6b7787' stroke-width='1.1' stroke-linecap='round'/><circle cx='12' cy='8' r='1.5' stroke='#6b7787' stroke-width='1.1'/>)svg"},
{"pou_st", R"svg(<path d='M3 3.5 h8 M3 6.5 h10 M5.5 9.5 h5.5 M5.5 12.5 h4' stroke='#4f8cff' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"pou_il", R"svg(<path d='M3 4.5 L6.5 8 L3 11.5' stroke='#9a6fff' stroke-width='1.5' stroke-linecap='round' stroke-linejoin='round'/><path d='M8 11.5 h5' stroke='#9a6fff' stroke-width='1.5' stroke-linecap='round'/>)svg"},
{"pou_fbd", R"svg(<rect x='2' y='3.8' width='4.6' height='3.4' rx='0.7' stroke='#2fb37e' stroke-width='1.1'/><rect x='9.4' y='8.8' width='4.6' height='3.4' rx='0.7' stroke='#2fb37e' stroke-width='1.1'/><path d='M6.6 5.5 h2.2 v5 h0.6' stroke='#2fb37e' stroke-width='1.1' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"pou_sfc", R"svg(<rect x='5.5' y='1.8' width='5' height='2.8' rx='0.5' fill='#e88b3a'/><rect x='1.8' y='11.4' width='5' height='2.8' rx='0.5' stroke='#e88b3a' stroke-width='1.1'/><rect x='9.2' y='11.4' width='5' height='2.8' rx='0.5' stroke='#e88b3a' stroke-width='1.1'/><path d='M8 4.6 v3.2 M8 7.8 L4.3 11.4 M8 7.8 L11.7 11.4' stroke='#e88b3a' stroke-width='1.1' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"pou_fb", R"svg(<rect x='4' y='4' width='8' height='8' rx='1.2' stroke='#b06cd8' stroke-width='1.2'/><rect x='6.5' y='6.5' width='3' height='3' rx='0.5' fill='#b06cd8'/><path d='M6 4 V2.2 M10 4 V2.2 M6 14 V12.2 M10 14 V12.2 M4 6 H2.2 M4 10 H2.2 M14 6 H12.2 M14 10 H12.2' stroke='#b06cd8' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"pou_fun", R"svg(<path d='M11.5 3 C9.5 3 9.3 4.6 9.3 6 V12 C9.3 13.2 8.6 13.5 7.8 13.2' stroke='#d8a04c' stroke-width='1.5' stroke-linecap='round'/><path d='M5.5 7.6 h6.6' stroke='#d8a04c' stroke-width='1.5' stroke-linecap='round'/>)svg"},
// 接口（OOP M2）：虚框（只有契约、没有实现）+ 两条方法签名
{"pou_itf", R"svg(<rect x='3' y='3' width='10' height='10' rx='1.4' fill='none' stroke='#3aa6b9' stroke-width='1.2' stroke-dasharray='2.2 1.6'/><path d='M5.8 6.6 h4.4 M5.8 9.4 h3' stroke='#3aa6b9' stroke-width='1.1' stroke-linecap='round'/>)svg"},
// ---- POU 子对象（CODESYS"添加对象"）：文档底座 + 类别色记号 ----
// 动作：绿色执行三角
{"member_action", R"svg(<path d='M4 2.2 h5.6 L12.6 5.2 V13.8 H4 Z' fill='none' stroke='#6b7787' stroke-width='1.05' stroke-linejoin='round'/><path d='M9.6 2.2 V5.2 h3' fill='none' stroke='#6b7787' stroke-width='0.9' stroke-linejoin='round'/><path d='M6.7 7.7 L10.4 9.6 L6.7 11.5 Z' fill='#35c287'/>)svg"},
// 方法：蓝色 f(x) 括号与斜杠
{"member_method", R"svg(<path d='M4 2.2 h5.6 L12.6 5.2 V13.8 H4 Z' fill='none' stroke='#6b7787' stroke-width='1.05' stroke-linejoin='round'/><path d='M9.6 2.2 V5.2 h3' fill='none' stroke='#6b7787' stroke-width='0.9' stroke-linejoin='round'/><path d='M6.9 7.9 q-0.85 1.7 0 3.4 M10.1 7.9 q0.85 1.7 0 3.4' fill='none' stroke='#4f8cff' stroke-width='1.05' stroke-linecap='round'/><path d='M9.1 7.5 L7.9 11.7' stroke='#4f8cff' stroke-width='1.05' stroke-linecap='round'/>)svg"},
// 属性：红色钥匙
{"member_property", R"svg(<path d='M4 2.2 h5.6 L12.6 5.2 V13.8 H4 Z' fill='none' stroke='#6b7787' stroke-width='1.05' stroke-linejoin='round'/><path d='M9.6 2.2 V5.2 h3' fill='none' stroke='#6b7787' stroke-width='0.9' stroke-linejoin='round'/><circle cx='7.5' cy='8.6' r='1.25' fill='none' stroke='#e5534b' stroke-width='1.1'/><path d='M8.5 9.5 L10.6 11.4' stroke='#e5534b' stroke-width='1.1' stroke-linecap='round'/><path d='M9.6 10.4 h1 M9.6 11.3 h1' stroke='#e5534b' stroke-width='1' stroke-linecap='round'/>)svg"},
// 转移：橙色箭头与分叉
{"member_transition", R"svg(<path d='M4 2.2 h5.6 L12.6 5.2 V13.8 H4 Z' fill='none' stroke='#6b7787' stroke-width='1.05' stroke-linejoin='round'/><path d='M9.6 2.2 V5.2 h3' fill='none' stroke='#6b7787' stroke-width='0.9' stroke-linejoin='round'/><path d='M7.6 7.9 v1.1 M10 7.9 v1.1' stroke='#e88b3a' stroke-width='1.05' stroke-linecap='round'/><path d='M6.2 10.2 h4 M9.2 9.3 l1 0.9 -1 0.9' fill='none' stroke='#e88b3a' stroke-width='1.05' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// 属性访问器：Get=向下写入（绿），Set=向上取出（橙）
{"accessor_get", R"svg(<path d='M8 3 v6.6 M5.9 7.9 L8 9.9 l2.1-2' fill='none' stroke='#35c287' stroke-width='1.25' stroke-linecap='round' stroke-linejoin='round'/><path d='M3.8 12.2 h8.4' stroke='#35c287' stroke-width='1.25' stroke-linecap='round'/>)svg"},
{"accessor_set", R"svg(<path d='M8 12 V5.4 M5.9 7.5 L8 5.5 l2.1 2' fill='none' stroke='#e88b3a' stroke-width='1.25' stroke-linecap='round' stroke-linejoin='round'/><path d='M3.8 12.2 h8.4' stroke='#e88b3a' stroke-width='1.25' stroke-linecap='round'/>)svg"},
// ---------------- 工具箱：分组 ----------------
{"fav", R"svg(<path d='M8 2 L9.8 6 L14 6.5 L10.9 9.4 L11.8 13.6 L8 11.4 L4.2 13.6 L5.1 9.4 L2 6.5 L6.2 6 Z' fill='#f0b429'/>)svg"},
{"basic", R"svg(<rect x='2' y='3.5' width='12' height='9' rx='1.5' stroke='#4f8cff' stroke-width='1.2'/><path d='M4.5 6.5 h3.6 M4.5 9.5 h6' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/><circle cx='11' cy='6.5' r='1' fill='#4f8cff'/><circle cx='9.4' cy='9.5' r='1' fill='#4f8cff'/>)svg"},
{"ld_rung", R"svg(<path d='M2.5 2.5 v11 M13.5 2.5 v11' stroke='#6b7787' stroke-width='1.5' stroke-linecap='round'/><path d='M2.5 8 h11' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/><path d='M6 6.2 v3.6 M8.6 6.2 v3.6' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"bit", R"svg(<path d='M1.5 8 h2.4 M6.4 8 h3.2 M12.1 8 H14.5' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/><path d='M3.9 5.9 v4.2 M6 5.9 v4.2 M10 5.9 v4.2 M12.1 5.9 v4.2' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"timer", R"svg(<circle cx='8' cy='9' r='5' stroke='#4f8cff' stroke-width='1.3'/><path d='M8 6.6 V9 L9.8 10.3' stroke='#4f8cff' stroke-width='1.3' stroke-linecap='round'/><path d='M6.4 2.2 h3.2' stroke='#4f8cff' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"counter", R"svg(<rect x='3' y='3' width='10' height='10' rx='1.2' stroke='#4f8cff' stroke-width='1.2'/><path d='M8 10.6 V5.6 M5.8 7.6 L8 5.3 L10.2 7.6' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"compare", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#e88b3a' stroke-width='1.2'/><path d='M5.6 6.4 h4.8 M5.6 9.6 h4.8' stroke='#e88b3a' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"math", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#4f8cff' stroke-width='1.2'/><path d='M8 5.2 v5.6 M5.2 8 h5.6' stroke='#4f8cff' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"word", R"svg(<path d='M4 3.5 h3.4 a4.5 4.5 0 0 1 0 9 H4 Z' stroke='#4f8cff' stroke-width='1.2'/><path d='M1.5 8 h2.5 M12.1 8 h2.4' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"data", R"svg(<ellipse cx='8' cy='4' rx='5' ry='1.8' stroke='#2fb37e' stroke-width='1.2'/><path d='M3 4 v8 c0 1 2.2 1.8 5 1.8 s5 -0.8 5 -1.8 V4' stroke='#2fb37e' stroke-width='1.2'/><path d='M3 8 c0 1 2.2 1.8 5 1.8 S13 9 13 8' stroke='#2fb37e' stroke-width='1.2'/>)svg"},
{"shift", R"svg(<path d='M3.5 4 L8 8 L3.5 12 M8.5 4 L13 8 L8.5 12' stroke='#4f8cff' stroke-width='1.4' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"fbd", R"svg(<rect x='2' y='3.8' width='4.6' height='3.4' rx='0.7' stroke='#4f8cff' stroke-width='1.1'/><rect x='9.4' y='8.8' width='4.6' height='3.4' rx='0.7' stroke='#4f8cff' stroke-width='1.1'/><path d='M6.6 5.5 h2.2 v5 h0.6' stroke='#4f8cff' stroke-width='1.1' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"cfc", R"svg(<rect x='2' y='2.8' width='5.2' height='3.8' rx='0.8' stroke='#c07ae0' stroke-width='1.2'/><rect x='8.8' y='9.4' width='5.2' height='3.8' rx='0.8' stroke='#c07ae0' stroke-width='1.2'/><path d='M7.2 4.7 h2.4 v6.6' stroke='#c07ae0' stroke-width='1.2' fill='none' stroke-linecap='round' stroke-linejoin='round'/><path d='M4.6 6.6 v3.9 h1.6' stroke='#c07ae0' stroke-width='1.2' fill='none' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// CFC 工具箱鼠标工具三枚（指针 / 输入引脚 / 输出引脚）。与元件图标同一族色（紫），
// 但形状刻意区分：指针是箭头，两个引脚工具是"盒 + 侧向短桩"。
{"cfc_pointer", R"svg(<path d='M4 2.6 L4 12.2 L6.5 9.9 L8.1 13.4 L9.8 12.6 L8.2 9.2 L11.6 8.9 Z' fill='#c07ae0'/>)svg"},
{"cfc_inpin", R"svg(<rect x='6.4' y='4' width='7' height='8' rx='1' stroke='#c07ae0' stroke-width='1.2'/><path d='M2 8 H6.4' stroke='#c07ae0' stroke-width='1.3' stroke-linecap='round'/><circle cx='2.2' cy='8' r='1.1' fill='#c07ae0'/>)svg"},
{"cfc_outpin", R"svg(<rect x='2.6' y='4' width='7' height='8' rx='1' stroke='#c07ae0' stroke-width='1.2'/><path d='M9.6 8 H14' stroke='#c07ae0' stroke-width='1.3' stroke-linecap='round'/><circle cx='13.8' cy='8' r='1.1' fill='#c07ae0'/>)svg"},
{"fbd_const", R"svg(<path d='M8 2.5 L13.5 8 L8 13.5 L2.5 8 Z' stroke='#f0b429' stroke-width='1.2' stroke-linejoin='round'/><circle cx='8' cy='8' r='1.1' fill='#f0b429'/>)svg"},
{"st", R"svg(<path d='M3 3.5 h8 M3 6.5 h10 M5.5 9.5 h5.5 M5.5 12.5 h4' stroke='#35c287' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"ext", R"svg(<path d='M5.5 2.5 V6 M10.5 2.5 V6' stroke='#e88b3a' stroke-width='1.4' stroke-linecap='round'/><path d='M4 6 h8 v2.4 A4 4 0 0 1 8.9 12.3 V14 H7.1 V12.3 A4 4 0 0 1 4 8.4 Z' stroke='#e88b3a' stroke-width='1.2' stroke-linejoin='round'/>)svg"},
{"hsio", R"svg(<path d='M2.5 11.5 A5.8 5.8 0 0 1 13.5 11.5' stroke='#f0b429' stroke-width='1.3' stroke-linecap='round'/><path d='M8 11.5 L11 7.4' stroke='#f0b429' stroke-width='1.3' stroke-linecap='round'/><circle cx='8' cy='11.5' r='1' fill='#f0b429'/>)svg"},
// 产品面三件：报警配置 / 配方 / 可视化（设备树 Application 下的对象节点）
{"alarm", R"svg(<path d='M8 2.2 c-2.6 0-3.8 2-3.8 4.2 0 2.8-1 3.6-1.7 4.4 h11 c-.7-.8-1.7-1.6-1.7-4.4 0-2.2-1.2-4.2-3.8-4.2 Z' stroke='#e5534b' stroke-width='1.2' stroke-linejoin='round'/><path d='M6.4 12.8 a1.6 1.6 0 0 0 3.2 0' stroke='#e5534b' stroke-width='1.2'/>)svg"},
{"recipe", R"svg(<rect x='3' y='2.4' width='9.2' height='11.2' rx='1.1' stroke='#2fb37e' stroke-width='1.2'/><path d='M5.2 5.2 h4.8 M5.2 7.6 h4.8 M5.2 10 h3' stroke='#2fb37e' stroke-width='1.1' stroke-linecap='round'/><path d='M12.2 9.4 L14.6 7 A0.9 0.9 0 0 0 13.4 5.8 L11 8.2 L10.8 10.2 Z' stroke='#f0b429' stroke-width='1' stroke-linejoin='round'/>)svg"},
{"visu", R"svg(<rect x='1.8' y='3' width='12.4' height='10' rx='1.2' stroke='#4f8cff' stroke-width='1.2'/><path d='M1.8 5.6 h12.4' stroke='#4f8cff' stroke-width='1.1'/><circle cx='5.4' cy='9.6' r='1.6' fill='#3ca03c'/><rect x='8.4' y='7.4' width='4.2' height='1.6' rx='0.5' fill='#4f8cff'/><rect x='8.4' y='10' width='2.8' height='1.6' rx='0.5' fill='#e88b3a'/>)svg"},
// Trace：一段趋势曲线 + 触发刻度（与示波器同义）
{"trace", R"svg(<path d='M1.8 11.6 H14.2' stroke='#6b7787' stroke-width='1' stroke-opacity='0.7'/><path d='M2 10 L4.6 10 L5.8 5.4 L7.4 8.6 L9.2 4.2 L10.8 7.2 L12 6.2 L14 3.4' stroke='#39c5cf' stroke-width='1.4' stroke-linecap='round' stroke-linejoin='round'/><path d='M9.2 2.4 v9.2' stroke='#f0b429' stroke-width='1' stroke-dasharray='1.6 1.2'/><path d='M7.9 2.4 L10.5 2.4' stroke='#f0b429' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"comm", R"svg(<path d='M2 4 h12 v7.5 l-2 2 H4 l-2 -2 Z' stroke='#39c5cf' stroke-width='1.2' stroke-linejoin='round'/><path d='M5 6.5 v2 M8 6.5 v2 M11 6.5 v2' stroke='#39c5cf' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"motion", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#e88b3a' stroke-width='1.3'/><path d='M5.2 11 V5.4 L8 8.6 L10.8 5.4 V11' stroke='#e88b3a' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"custom", R"svg(<path d='M3 13 L3.8 9.8 L10.9 2.7 A1.3 1.3 0 0 1 12.7 2.7 L13.3 3.3 A1.3 1.3 0 0 1 13.3 5.1 L6.2 12.2 Z' stroke='#6b7787' stroke-width='1.2' stroke-linejoin='round'/><path d='M9.9 3.7 L12.3 6.1' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"search", R"svg(<circle cx='7' cy='7' r='4.2' stroke='#6b7787' stroke-width='1.4'/><path d='M10.2 10.2 L13.5 13.5' stroke='#6b7787' stroke-width='1.4' stroke-linecap='round'/>)svg"},
// ---------------- 工具箱：扩展库分组（每组一枚，互不共用） ----------------
{"ext_pulse", R"svg(<path d='M1.5 11 h2.5 V5.5 h2.9 V11 h2.9 V5.5 h2.9 V11 H14.5' stroke='#39c5cf' stroke-width='1.3'/>)svg"},
{"ext_pid", R"svg(<circle cx='8' cy='8' r='5.2' stroke='#b06cd8' stroke-width='1.3'/><path d='M2.7 6.2 L2.4 4.4 L4.2 5.1' stroke='#b06cd8' stroke-width='1.1'/><circle cx='8' cy='8' r='1' fill='#b06cd8'/>)svg"},
{"ext_filter", R"svg(<path d='M1.8 9.5 L3.6 5.8 L5.4 11 L7.2 6.6 L8.8 10' stroke='#4f8cff' stroke-width='1.2'/><path d='M8.8 9.3 h5.4' stroke='#4f8cff' stroke-width='1.3'/>)svg"},
{"ext_alarm", R"svg(<path d='M8 2.2 c-2.6 0-3.8 2-3.8 4.2 0 2.8-1 3.6-1.7 4.4 h11 c-.7-.8-1.7-1.6-1.7-4.4 0-2.2-1.2-4.2-3.8-4.2 Z' stroke='#e5534b' stroke-width='1.2' stroke-linejoin='round'/><path d='M6.4 12.8 a1.6 1.6 0 0 0 3.2 0' stroke='#e5534b' stroke-width='1.2'/>)svg"},
{"ext_gray", R"svg(<rect x='2' y='5' width='5' height='6' rx='0.8' fill='#e88b3a'/><rect x='9' y='5' width='5' height='6' rx='0.8' stroke='#e88b3a' stroke-width='1.1'/><path d='M7.3 8 h1.1' stroke='#e88b3a' stroke-width='1.2'/>)svg"},
{"ext_bit", R"svg(<ellipse cx='5' cy='8' rx='2.1' ry='3' stroke='#2fb37e' stroke-width='1.2'/><path d='M10.2 5.4 L11.8 4.6 V11.4' stroke='#2fb37e' stroke-width='1.3'/>)svg"},
{"ext_array", R"svg(<rect x='2.5' y='3.5' width='11' height='9' rx='1' stroke='#35c287' stroke-width='1.2'/><path d='M2.5 6.8 h11 M2.5 9.9 h11 M6.2 3.5 v9 M9.8 3.5 v9' stroke='#35c287' stroke-width='1'/>)svg"},
{"ext_table", R"svg(<rect x='2' y='3' width='12' height='10' rx='1.1' stroke='#39c5cf' stroke-width='1.2'/><rect x='2' y='3' width='12' height='3' rx='1.1' fill='#39c5cf' fill-opacity='0.35'/><path d='M2 6 h12 M6.6 6 v7 M11 6 v7' stroke='#39c5cf' stroke-width='1'/>)svg"},
{"ext_str", R"svg(<rect x='1.8' y='4' width='12.4' height='8' rx='1.6' stroke='#f0b429' stroke-width='1.2'/><path d='M4 8.2 c.6-1.4 2-1.4 2.4 0 M7.6 8.2 c.6-1.4 2-1.4 2.4 0' stroke='#f0b429' stroke-width='1.1'/><circle cx='12' cy='8' r='0.9' fill='#f0b429'/>)svg"},
{"ext_byteshift", R"svg(<rect x='1.8' y='5' width='5.4' height='6' rx='1' stroke='#4f8cff' stroke-width='1.2'/><rect x='8.8' y='5' width='5.4' height='6' rx='1' stroke='#4f8cff' stroke-width='1.2' stroke-dasharray='2 1.4'/><path d='M7.4 8 h1 M8.4 6.8 L10 8 L8.4 9.2' stroke='#4f8cff' stroke-width='1.1'/>)svg"},
{"ext_clock", R"svg(<rect x='2.2' y='3.4' width='11.6' height='10' rx='1.2' stroke='#e88b3a' stroke-width='1.2'/><path d='M2.2 6.4 h11.6 M5.4 2 v2.8 M10.6 2 v2.8' stroke='#e88b3a' stroke-width='1.2'/><circle cx='5.6' cy='9' r='0.9' fill='#e88b3a'/><circle cx='8' cy='9' r='0.9' fill='#e88b3a' fill-opacity='0.6'/><circle cx='10.4' cy='9' r='0.9' fill='#e88b3a' fill-opacity='0.6'/><circle cx='5.6' cy='11.3' r='0.9' fill='#e88b3a' fill-opacity='0.3'/><circle cx='8' cy='11.3' r='0.9' fill='#e88b3a' fill-opacity='0.3'/>)svg"},
{"ext_fx", R"svg(<path d='M9.8 2.8 C7.8 2.8 7.4 4.4 7.4 6 V13.4' stroke='#b06cd8' stroke-width='1.4'/><path d='M5.4 7.2 h7' stroke='#b06cd8' stroke-width='1.4'/><path d='M10.6 9.4 L13.8 12.8 M13.8 9.4 L10.6 12.8' stroke='#b06cd8' stroke-width='1.3'/>)svg"},
{"ext_stack", R"svg(<rect x='3.4' y='2.6' width='9.2' height='2.6' rx='0.7' stroke='#35c287' stroke-width='1.1'/><rect x='3.4' y='6.7' width='9.2' height='2.6' rx='0.7' stroke='#35c287' stroke-width='1.1' stroke-dasharray='2 1.3'/><rect x='3.4' y='10.8' width='9.2' height='2.6' rx='0.7' stroke='#35c287' stroke-width='1.1'/>)svg"},
{"ext_file", R"svg(<path d='M4 2 h5.4 L13 5.6 V14 H4 Z' stroke='#4f8cff' stroke-width='1.2' stroke-linejoin='round'/><path d='M9.4 2 V5.6 H13' stroke='#4f8cff' stroke-width='1.1'/><path d='M5.8 8.2 h4.4 M5.8 10.6 h4.4' stroke='#4f8cff' stroke-width='1.1'/>)svg"},
{"ext_sys", R"svg(<rect x='4.2' y='4.2' width='7.6' height='7.6' rx='1' stroke='#e88b3a' stroke-width='1.2'/><rect x='6.6' y='6.6' width='2.8' height='2.8' rx='0.4' fill='#e88b3a' fill-opacity='0.6'/><path d='M6 4.2 V2.4 M10 4.2 V2.4 M6 13.6 V11.8 M10 13.6 V11.8 M4.2 6 H2.4 M4.2 10 H2.4 M13.6 6 H11.8 M13.6 10 H11.8' stroke='#e88b3a' stroke-width='1.1'/>)svg"},
{"ext_process", R"svg(<path d='M12.8 6.4 A5.2 5.2 0 0 0 3.6 5.6' stroke='#39c5cf' stroke-width='1.3'/><path d='M3.2 9.6 A5.2 5.2 0 0 0 12.4 10.4' stroke='#39c5cf' stroke-width='1.3'/><path d='M3.6 5.6 L2.4 3.7 M3.6 5.6 L5.7 5.9 M12.4 10.4 L13.6 12.3 M12.4 10.4 L10.3 10.1' stroke='#39c5cf' stroke-width='1.1'/>)svg"},
// ---------------- 声明区：表格 / 源码 视图切换 ----------------
{"decl_table", R"svg(<rect x='2' y='2.6' width='12' height='3.4' rx='1.1' fill='#4f8cff' fill-opacity='0.28'/><rect x='2' y='2.6' width='12' height='10.8' rx='1.1' fill='none' stroke='#4f8cff' stroke-width='1.2'/><path d='M2 6 h12' stroke='#4f8cff' stroke-width='1.2'/><path d='M6.5 6 v7.4 M10.9 6 v7.4' stroke='#4f8cff' stroke-width='1'/>)svg"},
{"decl_text", R"svg(<path d='M2.6 3.6 h10.8 M2.6 6.8 h7.4 M2.6 10 h10.8 M2.6 13.2 h5' stroke='#4f8cff' stroke-width='1.3' stroke-linecap='round'/>)svg"},
// ---------------- 工具箱：LD 指令叶 ----------------
{"rung", R"svg(<path d='M2 5 h12 M2 9 h12' stroke='#4f8cff' stroke-width='1.3' stroke-linecap='round'/><path d='M8 11.5 v2.5 M6.7 12.8 h2.6' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"comment", R"svg(<rect x='2.5' y='3' width='11' height='7.5' rx='1.5' fill='#2fb37e'/><path d='M5 10.5 L5 13.4 L8.2 10.5 Z' fill='#2fb37e'/>)svg"},
{"branch", R"svg(<path d='M2.5 8 h3.5 M6 8 C8 8 8 4 10.5 4 H13.5 M6 8 C8 8 8 12 10.5 12 H13.5' stroke='#4f8cff' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"input", R"svg(<path d='M1.5 8 h3.4 M8.9 8 H13' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M4.9 5.8 v4.4 M7.5 5.8 v4.4' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M12.9 3.2 v2.6 M11.6 4.5 h2.6' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"block", R"svg(<rect x='4.5' y='3.5' width='8' height='9' rx='1' stroke='#4f8cff' stroke-width='1.2'/><path d='M1.5 6 h3 M1.5 10 h3 M12.5 8 H14.5' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/><path d='M7 8 h3' stroke='#4f8cff' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"contact_no", R"svg(<path d='M1.5 8 h3.4 M8.9 8 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M4.9 5.7 v4.6 M7.5 5.7 v4.6' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"contact_nc", R"svg(<path d='M1.5 8 h3.4 M8.9 8 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M4.9 5.7 v4.6 M7.5 5.7 v4.6' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M4.2 11 L8.2 4.8' stroke='#e5534b' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"contact_edge_up", R"svg(<path d='M1.5 9 h3.4 M8.9 9 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M4.9 6.7 v4.6 M7.5 6.7 v4.6' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M6.2 4.4 L8 1.6 L9.8 4.4 Z' fill='#35c287'/>)svg"},
{"contact_edge_dn", R"svg(<path d='M1.5 9 h3.4 M8.9 9 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M4.9 6.7 v4.6 M7.5 6.7 v4.6' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M6.2 1.6 L9.8 1.6 L8 4.4 Z' fill='#e5534b'/>)svg"},
{"coil", R"svg(<path d='M1.5 8 h3.4 M11.1 8 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M11.1 8 A3.1 3.1 0 1 0 4.9 8 A3.1 3.1 0 1 0 11.1 8' stroke='#6b7787' stroke-width='1.3'/>)svg"},
{"coil_neg", R"svg(<path d='M1.5 8 h3.4 M11.1 8 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M11.1 8 A3.1 3.1 0 1 0 4.9 8 A3.1 3.1 0 1 0 11.1 8' stroke='#6b7787' stroke-width='1.3'/><path d='M5.6 10.6 L10.4 5.4' stroke='#e5534b' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"coil_s", R"svg(<path d='M1.5 8 h3.4 M11.1 8 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M11.1 8 A3.1 3.1 0 1 0 4.9 8 A3.1 3.1 0 1 0 11.1 8' stroke='#6b7787' stroke-width='1.3'/><path d='M9.6 6.6 Q9.6 5.7 8 5.7 Q6.4 5.7 6.4 6.8 Q6.4 7.8 8 8 Q9.6 8.2 9.6 9.2 Q9.6 10.3 8 10.3 Q6.4 10.3 6.4 9.4' stroke='#35c287' stroke-width='1.05' stroke-linecap='round'/>)svg"},
{"coil_r", R"svg(<path d='M1.5 8 h3.4 M11.1 8 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M11.1 8 A3.1 3.1 0 1 0 4.9 8 A3.1 3.1 0 1 0 11.1 8' stroke='#6b7787' stroke-width='1.3'/><path d='M6.4 10.2 V5.8 h2 a1.25 1.25 0 0 1 0 2.5 h-2 M8.4 8.3 L10 10.2' stroke='#e5534b' stroke-width='1.05' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"res", R"svg(<path d='M13 8 A5 5 0 1 1 9.8 3.3' stroke='#e5534b' stroke-width='1.4' stroke-linecap='round'/><path d='M9.4 1.2 L10.2 3.6 L12.6 2.8' stroke='#e5534b' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round'/><circle cx='8' cy='8' r='1.1' fill='#e5534b'/>)svg"},
{"rs", R"svg(<rect x='3' y='2.6' width='10' height='4.4' rx='0.8' stroke='#35c287' stroke-width='1.2'/><rect x='3' y='9' width='10' height='4.4' rx='0.8' stroke='#e5534b' stroke-width='1.2'/><path d='M5 4.8 h3 M8 11.2 h3' stroke='#6b7787' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"master", R"svg(<rect x='3' y='3.5' width='10' height='9' rx='1.2' stroke='#6b7787' stroke-width='1.2'/><path d='M5 10.5 V5.8 L8 8.6 L11 5.8 V10.5' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"osr", R"svg(<path d='M2 11.5 h3 V5 h3.4 v6.5 h2.2' stroke='#35c287' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round'/><path d='M11.6 8.4 L13.8 11.5 H9.4 Z' fill='#35c287'/>)svg"},
{"osf", R"svg(<path d='M2 4.5 h3 v6.5 h3.4 V4.5 h2.2' stroke='#e5534b' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round'/><path d='M9.4 7.6 L11.6 4.5 L13.8 7.6 Z' fill='#e5534b'/>)svg"},
{"jump", R"svg(<path d='M1.5 8 h3.4 M11.1 8 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M4.9 8 A3.1 3.1 0 1 0 11.1 8 A3.1 3.1 0 1 0 4.9 8' stroke='#6b7787' stroke-width='1.3'/><path d='M6.2 9.8 L9.8 6.2 M9.8 6.2 H7.4 M9.8 6.2 V8.6' stroke='#4f8cff' stroke-width='1.15' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"label", R"svg(<path d='M2.5 4.5 Q2.5 3.2 3.8 3.2 H9 L13.5 8 L9 12.8 H3.8 Q2.5 12.8 2.5 11.5 Z' fill='none' stroke='#f0b429' stroke-width='1.25' stroke-linejoin='round'/><circle cx='5.4' cy='8' r='1' fill='#f0b429'/>)svg"},
{"ret", R"svg(<path d='M1.5 8 h3.4 M11.1 8 H14.5' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/><path d='M4.9 8 A3.1 3.1 0 1 0 11.1 8 A3.1 3.1 0 1 0 4.9 8' stroke='#6b7787' stroke-width='1.3'/><path d='M9.8 9.8 L6.2 6.2 M6.2 6.2 H8.6 M6.2 6.2 V8.6' stroke='#b06cd8' stroke-width='1.15' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// 比较
{"cmp_eq", R"svg(<path d='M4 5.8 h8 M4 10.2 h8' stroke='#e88b3a' stroke-width='1.5' stroke-linecap='round'/>)svg"},
{"cmp_ne", R"svg(<path d='M4 5.8 h8 M4 10.2 h8 M4.6 12 L11.4 4' stroke='#e88b3a' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"cmp_gt", R"svg(<path d='M5 3.5 L11 8 L5 12.5' stroke='#e88b3a' stroke-width='1.5' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"cmp_ge", R"svg(<path d='M5 3.5 L11 8 L5 12.5 M5 13.6 h7' stroke='#e88b3a' stroke-width='1.4' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"cmp_lt", R"svg(<path d='M11 3.5 L5 8 L11 12.5' stroke='#e88b3a' stroke-width='1.5' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"cmp_le", R"svg(<path d='M11 3.5 L5 8 L11 12.5 M4 13.6 h7' stroke='#e88b3a' stroke-width='1.4' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"cmp_range", R"svg(<path d='M3.5 4 v8 M12.5 4 v8' stroke='#e88b3a' stroke-width='1.5' stroke-linecap='round'/><circle cx='8' cy='8' r='1.4' fill='#e88b3a'/><path d='M5.2 8 h1.2 M9.6 8 h1.2' stroke='#e88b3a' stroke-width='1.1' stroke-linecap='round'/>)svg"},
// 数学
{"math_add", R"svg(<path d='M8 3.8 v8.4 M3.8 8 h8.4' stroke='#4f8cff' stroke-width='1.5' stroke-linecap='round'/>)svg"},
{"math_sub", R"svg(<path d='M3.8 8 h8.4' stroke='#4f8cff' stroke-width='1.5' stroke-linecap='round'/>)svg"},
{"math_mul", R"svg(<path d='M4.8 4.8 L11.2 11.2 M11.2 4.8 L4.8 11.2' stroke='#4f8cff' stroke-width='1.5' stroke-linecap='round'/>)svg"},
{"math_div", R"svg(<path d='M3.8 8 h8.4' stroke='#4f8cff' stroke-width='1.5' stroke-linecap='round'/><circle cx='8' cy='4.6' r='1' fill='#4f8cff'/><circle cx='8' cy='11.4' r='1' fill='#4f8cff'/>)svg"},
{"math_mod", R"svg(<circle cx='5.4' cy='5.6' r='1.5' stroke='#4f8cff' stroke-width='1.2'/><circle cx='10.6' cy='10.4' r='1.5' stroke='#4f8cff' stroke-width='1.2'/><path d='M11.6 3.6 L4.4 12.4' stroke='#4f8cff' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"math_neg", R"svg(<path d='M5.6 3.4 Q3.4 5 3.4 8 T5.6 12.6' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/><path d='M6.8 8 h3.4' stroke='#4f8cff' stroke-width='1.4' stroke-linecap='round'/><path d='M10.4 3.4 Q12.6 5 12.6 8 T10.4 12.6' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"math_mov", R"svg(<rect x='1.8' y='5' width='6.4' height='6' rx='1' stroke='#4f8cff' stroke-width='1.2'/><path d='M9 8 h4.6 M11.6 5.8 L13.9 8 L11.6 10.2' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// 字逻辑
{"gate_and", R"svg(<path d='M4 3.5 h3.4 a4.5 4.5 0 0 1 0 9 H4 Z' stroke='#4f8cff' stroke-width='1.2'/><path d='M1.5 8 h2.5 M12.1 8 h2.4' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"gate_or", R"svg(<path d='M4 3.5 Q11 3.5 13.2 8 Q11 12.5 4 12.5 Q6.4 8 4 3.5 Z' stroke='#4f8cff' stroke-width='1.2' stroke-linejoin='round'/><path d='M1.5 8 h2.5 M13.2 8 h1.3' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"gate_xor", R"svg(<path d='M4.6 3.5 Q11.4 3.5 13.4 8 Q11.4 12.5 4.6 12.5 Q7 8 4.6 3.5 Z' stroke='#4f8cff' stroke-width='1.2' stroke-linejoin='round'/><path d='M2.4 3.9 Q4.7 8 2.4 12.1' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/><path d='M13.4 8 h1.1' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"gate_not", R"svg(<path d='M4.5 3.5 L11.3 8 L4.5 12.5 Z' stroke='#4f8cff' stroke-width='1.2' stroke-linejoin='round'/><circle cx='12.4' cy='8' r='1.1' stroke='#4f8cff' stroke-width='1.1'/><path d='M1.5 8 h3' stroke='#4f8cff' stroke-width='1.2' stroke-linecap='round'/>)svg"},
// 高速 I/O / 通信
{"adc", R"svg(<path d='M1.8 8 Q3.2 3.6 4.9 8 T8 8 T11.1 8 T14.2 8' stroke='#2fb37e' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"pwm", R"svg(<path d='M1.8 11 V5 h3.6 v6 h3.6 V5 h3.6 v6' stroke='#f0b429' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"comm_tx", R"svg(<path d='M2 4 h12 v7.5 l-2 2 H4 l-2 -2 Z' stroke='#39c5cf' stroke-width='1.2' stroke-linejoin='round'/><path d='M6.4 8 h3.4 M8.4 6.4 L10.4 8 L8.4 9.6' stroke='#39c5cf' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"comm_rx", R"svg(<path d='M2 4 h12 v7.5 l-2 2 H4 l-2 -2 Z' stroke='#39c5cf' stroke-width='1.2' stroke-linejoin='round'/><path d='M6.2 8 h3.4 M7.6 6.4 L5.6 8 L7.6 9.6' stroke='#39c5cf' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// ---------------- 主工具栏（CODESYS 风格标准工具条） ----------------
{"tb_new", R"svg(<path d='M3.4 2.5 h6.2 l3 3 v8 H3.4 Z' fill='#4f8cff' fill-opacity='0.18' stroke='#4f8cff' stroke-width='1.2' stroke-linejoin='round'/><path d='M9.6 2.5 v3.2 h3' stroke='#4f8cff' stroke-width='1.1'/>)svg"},
{"tb_open", R"svg(<path d='M1.8 12.8 V4.1 h4.3 l1.5 1.9 h6.6 v6.8 Z' fill='#f0b429' fill-opacity='0.22' stroke='#f0b429' stroke-width='1.2' stroke-linejoin='round'/><path d='M1.8 12.8 L4.2 7.9 h10 L11.8 12.8 Z' fill='#f0b429' fill-opacity='0.38' stroke='#f0b429' stroke-width='1.1' stroke-linejoin='round'/>)svg"},
{"tb_save", R"svg(<rect x='2.6' y='2.6' width='10.8' height='10.8' rx='1.3' fill='#4f8cff' fill-opacity='0.16' stroke='#4f8cff' stroke-width='1.2'/><path d='M5.3 2.6 v3.5 h5.4 V2.6' stroke='#4f8cff' stroke-width='1.1'/><rect x='5' y='9' width='6' height='4.4' rx='0.6' fill='#4f8cff' fill-opacity='0.55'/>)svg"},
{"tb_undo", R"svg(<path d='M6.1 4.2 L2.7 7.6 L6.1 11' stroke='#4f8cff' stroke-width='1.5'/><path d='M2.7 7.6 h6.4 a3.5 3.5 0 0 1 0 7 H5.6' stroke='#4f8cff' stroke-width='1.5'/>)svg"},
{"tb_redo", R"svg(<path d='M9.9 4.2 L13.3 7.6 L9.9 11' stroke='#4f8cff' stroke-width='1.5'/><path d='M13.3 7.6 H6.9 a3.5 3.5 0 0 0 0 7 h3.5' stroke='#4f8cff' stroke-width='1.5'/>)svg"},
{"tb_cut", R"svg(<circle cx='4.3' cy='11.6' r='1.7' stroke='#6b7787' stroke-width='1.2'/><circle cx='11.7' cy='11.6' r='1.7' stroke='#6b7787' stroke-width='1.2'/><path d='M5.4 10.4 L11.5 2.4 M10.6 10.4 L4.5 2.4' stroke='#6b7787' stroke-width='1.3'/>)svg"},
{"tb_copy", R"svg(<rect x='2.2' y='2.2' width='7.4' height='9.4' rx='1' stroke='#6b7787' stroke-width='1.2'/><rect x='6.4' y='5.6' width='7.4' height='8.2' rx='1' fill='#4f8cff' fill-opacity='0.28' stroke='#4f8cff' stroke-width='1.2'/>)svg"},
{"tb_paste", R"svg(<rect x='3.4' y='3.2' width='9.2' height='10.6' rx='1.2' fill='#f0b429' fill-opacity='0.16' stroke='#f0b429' stroke-width='1.2'/><rect x='6' y='1.9' width='4' height='2.5' rx='0.6' fill='#f0b429' fill-opacity='0.55' stroke='#f0b429' stroke-width='1'/><path d='M5.6 8 h4.8 M5.6 10.6 h3.2' stroke='#f0b429' stroke-width='1.1'/>)svg"},
{"tb_delete", R"svg(<path d='M4.2 4.2 L11.8 11.8 M11.8 4.2 L4.2 11.8' stroke='#e5534b' stroke-width='1.7'/>)svg"},
{"tb_check", R"svg(<circle cx='8' cy='8' r='5.9' fill='#35c287' fill-opacity='0.16' stroke='#35c287' stroke-width='1.3'/><path d='M5.2 8.3 L7.2 10.3 L10.9 6.2' stroke='#35c287' stroke-width='1.5'/>)svg"},
{"tb_run", R"svg(<path d='M5 3.2 L12.7 8 L5 12.8 Z' fill='#35c287' fill-opacity='0.85' stroke='#35c287' stroke-width='1.1' stroke-linejoin='round'/>)svg"},
{"tb_continue", R"svg(<path d='M3.6 3.5 L9.8 8 L3.6 12.5 Z' fill='#35c287' fill-opacity='0.85' stroke='#35c287' stroke-width='1' stroke-linejoin='round'/><rect x='10.8' y='3.5' width='1.8' height='9' rx='0.5' fill='#35c287'/>)svg"},
{"tb_step", R"svg(<path d='M2.8 4.4 H9.2 V10.8' stroke='#4f8cff' stroke-width='1.4'/><path d='M7.1 8.6 L9.2 11.1 L11.3 8.6' stroke='#4f8cff' stroke-width='1.4'/><circle cx='2.8' cy='12.2' r='1.3' fill='#4f8cff'/>)svg"},
{"tb_stop", R"svg(<rect x='4' y='4' width='8' height='8' rx='1.1' fill='#e5534b' fill-opacity='0.9' stroke='#e5534b' stroke-width='1.1'/>)svg"},
{"tb_monitor", R"svg(<path d='M1.6 8 Q8 2.5 14.4 8 Q8 13.5 1.6 8 Z' fill='#39c5cf' fill-opacity='0.14' stroke='#39c5cf' stroke-width='1.2'/><circle cx='8' cy='8' r='2.2' fill='#39c5cf' fill-opacity='0.9'/>)svg"},
{"tb_zoom_in", R"svg(<circle cx='7' cy='7' r='4.6' stroke='#4f8cff' stroke-width='1.3'/><path d='M10.5 10.5 L14.2 14.2' stroke='#4f8cff' stroke-width='1.6'/><path d='M4.9 7 h4.2 M7 4.9 v4.2' stroke='#4f8cff' stroke-width='1.2'/>)svg"},
{"tb_zoom_out", R"svg(<circle cx='7' cy='7' r='4.6' stroke='#4f8cff' stroke-width='1.3'/><path d='M10.5 10.5 L14.2 14.2' stroke='#4f8cff' stroke-width='1.6'/><path d='M4.9 7 h4.2' stroke='#4f8cff' stroke-width='1.2'/>)svg"},
{"tb_zoom_reset", R"svg(<rect x='3.4' y='3.4' width='9.2' height='9.2' rx='1.1' fill='#4f8cff' fill-opacity='0.16' stroke='#4f8cff' stroke-width='1.2'/><path d='M1.5 5.6 V1.5 H5.6 M10.4 1.5 H14.5 V5.6 M14.5 10.4 V14.5 H10.4 M5.6 14.5 H1.5 V10.4' stroke='#4f8cff' stroke-width='1.2'/>)svg"},
{"tb_fold_all", R"svg(<path d='M2.6 4.2 h7.4 M2.6 7.4 h7.4' stroke='#6b7787' stroke-width='1.2'/><path d='M2.6 10.6 h7.4' stroke='#6b7787' stroke-width='1.2'/><circle cx='12.2' cy='10.6' r='3.2' fill='#4f8cff' fill-opacity='0.9'/><path d='M10.6 10.6 h3.2' stroke='#ffffff' stroke-width='1.2'/>)svg"},
{"tb_unfold_all", R"svg(<path d='M2.6 4.2 h7.4 M2.6 7.4 h7.4' stroke='#6b7787' stroke-width='1.2'/><path d='M2.6 10.6 h7.4' stroke='#6b7787' stroke-width='1.2'/><circle cx='12.2' cy='10.6' r='3.2' fill='#35c287' fill-opacity='0.9'/><path d='M10.6 10.6 h3.2 M12.2 9 v3.2' stroke='#ffffff' stroke-width='1.2'/>)svg"},
// 全选：虚线框套一个实心块（CODESYS 工具条的 select-all）
{"tb_select_all", R"svg(<rect x='2.2' y='3.2' width='11.6' height='9.6' rx='1.2' fill='none' stroke='#4f8cff' stroke-width='1.2' stroke-dasharray='2.4 1.6'/><rect x='5' y='6' width='6' height='4' rx='0.8' fill='#4f8cff' fill-opacity='0.85'/>)svg"},
// ---------------- 菜单（主窗口文件/工程/视图/工具/帮助与右键菜单） ----------------
{"tb_saveas", R"svg(<rect x='1.8' y='1.8' width='9.6' height='9.6' rx='1.1' fill='#4f8cff' fill-opacity='0.16' stroke='#4f8cff' stroke-width='1.1'/><path d='M4.2 1.8 v3.2 h4.8 V1.8' stroke='#4f8cff' stroke-width='1'/><rect x='4' y='7.4' width='5.2' height='4' rx='0.5' fill='#4f8cff' fill-opacity='0.55'/><path d='M9.4 13.4 l0.4-2 3.1-3.1 1.6 1.6 -3.1 3.1 -2 0.4 Z' fill='#f0b429' fill-opacity='0.9' stroke='#f0b429' stroke-width='0.9' stroke-linejoin='round'/>)svg"},
{"tb_export", R"svg(<rect x='2.5' y='6' width='7.5' height='7.5' rx='1.2' fill='#4f8cff' fill-opacity='0.14' stroke='#4f8cff' stroke-width='1.2'/><path d='M9.5 6.5 L13.5 2.5 M13.5 2.5 H10.4 M13.5 2.5 V5.6' stroke='#35c287' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"tb_import", R"svg(<rect x='6' y='6' width='7.5' height='7.5' rx='1.2' fill='#4f8cff' fill-opacity='0.14' stroke='#4f8cff' stroke-width='1.2'/><path d='M6.5 6.5 L2.5 2.5 M2.5 2.5 H5.6 M2.5 2.5 V5.6' stroke='#e88b3a' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"tb_exit", R"svg(<path d='M9.5 2.5 H4.2 Q3.2 2.5 3.2 3.5 V12.5 Q3.2 13.5 4.2 13.5 H9.5' fill='none' stroke='#e5534b' stroke-width='1.3'/><path d='M7 8 H13.4 M11.2 5.8 L13.4 8 L11.2 10.2' fill='none' stroke='#e5534b' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"pou_new", R"svg(<rect x='2.5' y='3.5' width='8.5' height='8.5' rx='1.2' fill='none' stroke='#4f8cff' stroke-width='1.2'/><path d='M4.5 7.7 h4.5' stroke='#4f8cff' stroke-width='1.1' stroke-linecap='round'/><path d='M12.6 9.2 v4.6 M10.3 11.5 h4.6' stroke='#35c287' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"memory", R"svg(<rect x='3.5' y='3.5' width='9' height='9' rx='1.2' fill='none' stroke='#2fb37e' stroke-width='1.2'/><rect x='5.9' y='5.9' width='4.2' height='4.2' rx='0.5' fill='#2fb37e' fill-opacity='0.5'/><path d='M5.5 3.5 V1.9 M8 3.5 V1.9 M10.5 3.5 V1.9 M5.5 14.1 V12.5 M8 14.1 V12.5 M10.5 14.1 V12.5 M3.5 5.5 H1.9 M3.5 8 H1.9 M3.5 10.5 H1.9 M14.1 5.5 H12.5 M14.1 8 H12.5 M14.1 10.5 H12.5' stroke='#2fb37e' stroke-width='1' stroke-linecap='round'/>)svg"},
{"crossref", R"svg(<rect x='2.5' y='2.5' width='11' height='11' rx='1.2' fill='none' stroke='#39c5cf' stroke-width='1.2'/><path d='M2.5 6 h11 M6.8 2.5 v11' stroke='#39c5cf' stroke-width='1'/><rect x='7.6' y='7' width='5' height='5.6' rx='0.7' fill='#39c5cf' fill-opacity='0.45'/><circle cx='4.6' cy='4.2' r='0.7' fill='#39c5cf'/>)svg"},
{"config", R"svg(<path d='M2.5 5 h11 M2.5 8 h11 M2.5 11 h11' stroke='#e88b3a' stroke-width='1.2' stroke-linecap='round'/><circle cx='10.2' cy='5' r='1.6' fill='#e88b3a'/><circle cx='5.6' cy='8' r='1.6' fill='#e88b3a'/><circle cx='9' cy='11' r='1.6' fill='#e88b3a'/>)svg"},
{"theme", R"svg(<circle cx='8' cy='8' r='5.6' stroke='#b06cd8' stroke-width='1.3' fill='none'/><path d='M8 2.4 A5.6 5.6 0 0 1 8 13.6 Z' fill='#b06cd8'/>)svg"},
{"theme_dark", R"svg(<path d='M8 2 A4 4 0 0 0 14 8 A6 6 0 1 1 8 2 Z' fill='#f0b429' fill-opacity='0.9' stroke='#f0b429' stroke-width='1' stroke-linejoin='round'/>)svg"},
{"theme_light", R"svg(<circle cx='8' cy='8' r='2.7' fill='#f0b429'/><path d='M8 1.6 v2 M8 12.4 v2 M1.6 8 h2 M12.4 8 h2 M3.5 3.5 l1.4 1.4 M11.1 11.1 l1.4 1.4 M12.5 3.5 l-1.4 1.4 M4.9 11.1 l-1.4 1.4' stroke='#f0b429' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"help_about", R"svg(<circle cx='8' cy='8' r='5.8' fill='none' stroke='#4f8cff' stroke-width='1.2'/><path d='M8 7.2 v3.6' stroke='#4f8cff' stroke-width='1.4' stroke-linecap='round'/><circle cx='8' cy='5' r='0.9' fill='#4f8cff'/>)svg"},
{"display_mode", R"svg(<rect x='1.8' y='4.2' width='12.4' height='7.6' rx='1.2' fill='none' stroke='#39c5cf' stroke-width='1.2'/><path d='M5.9 4.2 v7.6 M10 4.2 v7.6' stroke='#39c5cf' stroke-width='0.9'/><circle cx='3.9' cy='8' r='0.9' fill='#39c5cf'/><circle cx='8' cy='8' r='0.9' fill='#39c5cf' fill-opacity='0.55'/><circle cx='12' cy='8' r='0.9' fill='#39c5cf' fill-opacity='0.3'/>)svg"},
{"radix_dec", R"svg(<circle cx='3.2' cy='4.6' r='0.85' fill='#39c5cf'/><circle cx='6.4' cy='4.6' r='0.85' fill='#39c5cf'/><circle cx='9.6' cy='4.6' r='0.85' fill='#39c5cf'/><circle cx='12.8' cy='4.6' r='0.85' fill='#39c5cf' fill-opacity='0.3'/><circle cx='3.2' cy='8' r='0.85' fill='#39c5cf'/><circle cx='6.4' cy='8' r='0.85' fill='#39c5cf'/><circle cx='9.6' cy='8' r='0.85' fill='#39c5cf' fill-opacity='0.3'/><circle cx='12.8' cy='8' r='0.85' fill='#39c5cf' fill-opacity='0.3'/><circle cx='3.2' cy='11.4' r='0.85' fill='#39c5cf'/><circle cx='6.4' cy='11.4' r='0.85' fill='#39c5cf' fill-opacity='0.3'/>)svg"},
{"radix_hex", R"svg(<circle cx='3.2' cy='3.6' r='0.8' fill='#39c5cf'/><circle cx='6.4' cy='3.6' r='0.8' fill='#39c5cf'/><circle cx='9.6' cy='3.6' r='0.8' fill='#39c5cf'/><circle cx='12.8' cy='3.6' r='0.8' fill='#39c5cf'/><circle cx='3.2' cy='6.9' r='0.8' fill='#39c5cf'/><circle cx='6.4' cy='6.9' r='0.8' fill='#39c5cf'/><circle cx='9.6' cy='6.9' r='0.8' fill='#39c5cf'/><circle cx='12.8' cy='6.9' r='0.8' fill='#39c5cf'/><circle cx='3.2' cy='10.2' r='0.8' fill='#39c5cf'/><circle cx='6.4' cy='10.2' r='0.8' fill='#39c5cf'/><circle cx='9.6' cy='10.2' r='0.8' fill='#39c5cf'/><circle cx='12.8' cy='10.2' r='0.8' fill='#39c5cf'/><circle cx='3.2' cy='13' r='0.8' fill='#39c5cf'/><circle cx='6.4' cy='13' r='0.8' fill='#39c5cf'/><circle cx='9.6' cy='13' r='0.8' fill='#39c5cf'/><circle cx='12.8' cy='13' r='0.8' fill='#39c5cf'/>)svg"},
{"radix_bin", R"svg(<rect x='3.2' y='3' width='2.4' height='10' rx='1.2' fill='#39c5cf'/><circle cx='11.2' cy='8' r='2.7' fill='none' stroke='#39c5cf' stroke-width='1.6'/>)svg"},
{"msg_panel", R"svg(<path d='M2.5 4 Q2.5 2.8 3.7 2.8 H12.3 Q13.5 2.8 13.5 4 V9 Q13.5 10.2 12.3 10.2 H6.4 L3.4 13.2 V10.2 Q2.5 10.2 2.5 9 Z' fill='#f0b429' fill-opacity='0.22' stroke='#f0b429' stroke-width='1.1' stroke-linejoin='round'/><path d='M5.2 5.4 h5.6 M5.2 7.5 h3.6' stroke='#f0b429' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"debug_panel", R"svg(<circle cx='8' cy='9' r='3.3' fill='none' stroke='#e5534b' stroke-width='1.3'/><path d='M6.3 5.2 a1.9 1.9 0 0 1 3.4 0' stroke='#e5534b' stroke-width='1.1'/><path d='M8 5.7 V3.9 M5.1 6.6 L3.5 5.2 M10.9 6.6 L12.5 5.2 M4.7 9 H2.8 M11.3 9 H13.2 M5.1 11.4 L3.5 12.8 M10.9 11.4 L12.5 12.8' stroke='#e5534b' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"toolbox_panel", R"svg(<path d='M9.8 4.2 a0.7 0.7 0 0 0 0 0.94 l1.06 1.06 a0.7 0.7 0 0 0 0.94 0 l2.5 -2.52 a4 4 0 0 1 -5.29 5.3 l-4.61 4.6 a1.4 1.4 0 0 1 -2 -2 l4.6 -4.61 a4 4 0 0 1 5.3 -5.29 l-2.5 2.52 Z' fill='none' stroke='#6b7787' stroke-width='1.2' stroke-linejoin='round'/>)svg"},
{"release_force", R"svg(<path d='M5 7 V4.9 a3 3 0 0 1 5.9 -0.8' fill='none' stroke='#f0b429' stroke-width='1.3' stroke-linecap='round'/><rect x='3.5' y='7' width='9' height='6.4' rx='1.2' fill='none' stroke='#f0b429' stroke-width='1.3'/><path d='M8 9.3 v1.9' stroke='#f0b429' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"rename", R"svg(<path d='M2.5 5 h6.6 M2.5 8 h4.8 M2.5 11 h6.6' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/><path d='M9.6 13.4 l0.35-1.7 3.3-3.3 1.35 1.35 -3.3 3.3 -1.7 0.35 Z' fill='#4f8cff' fill-opacity='0.9' stroke='#4f8cff' stroke-width='0.9' stroke-linejoin='round'/>)svg"},
// ---------------- 编译 / 在线 / 窗口菜单 ----------------
{"tb_build", R"svg(<circle cx='8' cy='8' r='3.1' fill='#f0b429' fill-opacity='0.9'/><circle cx='8' cy='8' r='1.1' fill='#20242a'/><path d='M8 1.8 v1.9 M8 12.3 v1.9 M1.8 8 h1.9 M12.3 8 h1.9 M3.6 3.6 l1.35 1.35 M11.05 11.05 l1.35 1.35 M12.4 3.6 l-1.35 1.35 M4.95 11.05 l-1.35 1.35' stroke='#6b7787' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"tb_download", R"svg(<path d='M8 1.8 V9.4' stroke='#4f8cff' stroke-width='1.6'/><path d='M4.6 6.4 L8 10 L11.4 6.4' stroke='#4f8cff' stroke-width='1.6'/><path d='M2.6 12.8 H13.4' stroke='#6b7787' stroke-width='1.4'/>)svg"},
{"tb_reset", R"svg(<path d='M13.2 8 A5.2 5.2 0 1 1 8 2.8' stroke='#6b7787' stroke-width='1.5'/><path d='M8 0.4 L11.2 2.8 L8 5.2 Z' fill='#35c287'/>)svg"},
{"tb_window", R"svg(<rect x='1.8' y='3' width='8.4' height='6.6' rx='1' stroke='#6b7787' stroke-width='1.2'/><rect x='5.8' y='6.4' width='8.4' height='6.6' rx='1' fill='#4f8cff' fill-opacity='0.8'/>)svg"},
};

QIcon Render(const QByteArray& svg)
{
    QIcon icon;
    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) return icon;
    for (int px : {16, 32, 64}) {
        QPixmap pm(px, px);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        renderer.render(&p, QRectF(0, 0, px, px));
        icon.addPixmap(pm);
    }
    return icon;
}

} // namespace

namespace AppIcons {

namespace {
QHash<QString, QIcon> g_cache;   // 键含主题：切主题后 RetuneAll() 清掉重取

bool IsDark()
{
    return ladderapp::CurrentTheme() == ladderapp::Theme::Dark;
}
} // namespace

void RetuneAll()
{
    g_cache.clear();
}

QIcon Get(const QString& key)
{
    static bool s_quitHooked = false;
    if (!s_quitHooked && QCoreApplication::instance() != nullptr) {
        s_quitHooked = true;
        QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit,
                         [] { g_cache.clear(); });
    }
    const QString cacheKey = key + (IsDark() ? QStringLiteral("\x01d") : QString());
    auto it = g_cache.find(cacheKey);
    if (it != g_cache.end()) return *it;
    const auto body = kIcons.find(key);
    QIcon icon;
    if (body != kIcons.end()) {
        QByteArray ink = body->second;
        // 前景线按主题取色：浅色底用深板岩，深色底用亮线
        ink.replace(kInkMarker, IsDark() ? kInkDark : kInkLight);
        const QByteArray svg =
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
            "<g fill='none' stroke-linecap='round' stroke-linejoin='round'>" +
            ink + "</g></svg>";
        icon = Render(svg);
    }
    g_cache.insert(cacheKey, icon);
    return icon;
}

} // namespace AppIcons
