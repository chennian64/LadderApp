#include "AppIcons.h"

#include "Theme.h"   // 墨线色随主题走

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
{"application", R"svg(<rect x='2.5' y='2.5' width='4.6' height='4.6' rx='1' fill='#4f8cff'/><rect x='8.9' y='2.5' width='4.6' height='4.6' rx='1' fill='#4f8cff' fill-opacity='0.5'/><rect x='2.5' y='8.9' width='4.6' height='4.6' rx='1' fill='#4f8cff' fill-opacity='0.5'/><rect x='8.9' y='8.9' width='4.6' height='4.6' rx='1' fill='#4f8cff'/>)svg"},
{"library", R"svg(<rect x='2' y='2.8' width='1.6' height='10.4' rx='0.4' fill='#4f8cff'/><rect x='5.2' y='2.8' width='1.6' height='10.4' rx='0.4' fill='#39c5cf'/><path d='M6.8 8.2 h7.2 Q14.4 8.2 14.4 9.4 V11.4 Q14.4 12.6 13.2 12.6 H6.8 Z' stroke='#6b7787' stroke-width='1.1' fill='none'/><path d='M6.8 8.2 V4.2 Q6.8 3 8 3 H10.6 Q11.8 3 11.8 4.2 V7.2' stroke='#6b7787' stroke-width='1.1' fill='none'/>)svg"},
{"globals", R"svg(<rect x='2' y='3' width='12' height='10' rx='1.2' stroke='#2fb37e' stroke-width='1.2'/><path d='M2 6.3 h12 M2 9.6 h12 M6.3 3 v10 M10 3 v10' stroke='#2fb37e' stroke-width='1'/>)svg"},
{"types", R"svg(<path d='M6 3 Q4 3 4 5 v1.5 Q4 8 2.8 8 Q4 8 4 9.5 V11 Q4 13 6 13' stroke='#b06cd8' stroke-width='1.3' stroke-linecap='round'/><path d='M10 3 Q12 3 12 5 v1.5 Q12 8 13.2 8 Q12 8 12 9.5 V11 Q12 13 10 13' stroke='#b06cd8' stroke-width='1.3' stroke-linecap='round'/><circle cx='8' cy='8' r='1' fill='#b06cd8'/>)svg"},
{"taskcfg", R"svg(<circle cx='8' cy='8.6' r='5.4' stroke='#e88b3a' stroke-width='1.3'/><path d='M8 6 V8.6 L10.2 10' stroke='#e88b3a' stroke-width='1.3' stroke-linecap='round'/><path d='M6.2 1.8 h3.6' stroke='#e88b3a' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"task", R"svg(<circle cx='8' cy='8' r='5.6' stroke='#e88b3a' stroke-width='1.3'/><path d='M8 5.2 V8 L10.2 9.4' stroke='#e88b3a' stroke-width='1.3' stroke-linecap='round'/>)svg"},
{"resources", R"svg(<path d='M2.5 13.5 h11' stroke='#35c287' stroke-width='1.2' stroke-linecap='round'/><rect x='3.4' y='8' width='2.2' height='4.5' rx='0.5' fill='#35c287'/><rect x='6.9' y='5' width='2.2' height='7.5' rx='0.5' fill='#35c287' fill-opacity='0.75'/><rect x='10.4' y='2.8' width='2.2' height='9.7' rx='0.5' fill='#35c287' fill-opacity='0.5'/>)svg"},
{"ethercat", R"svg(<circle cx='8' cy='8' r='6' stroke='#39c5cf' stroke-width='1.3'/><circle cx='8' cy='8' r='2.3' stroke='#39c5cf' stroke-width='1.1'/><path d='M8 2 v2.3 M8 11.7 V14 M2 8 h2.3 M11.7 8 H14' stroke='#39c5cf' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"axis", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#2fb37e' stroke-width='1.3'/><path d='M5.2 11 V5.4 L8 8.6 L10.8 5.4 V11' stroke='#2fb37e' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"io", R"svg(<path d='M5 2.8 v2.6 M8 2.8 v2.6 M11 2.8 v2.6' stroke='#b06cd8' stroke-width='1.3' stroke-linecap='round'/><rect x='3' y='5.4' width='10' height='7.8' rx='1.2' stroke='#b06cd8' stroke-width='1.2'/><path d='M5.2 9.3 h5.6' stroke='#b06cd8' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"io_in", R"svg(<rect x='6' y='5' width='8.5' height='6' rx='1.2' stroke='#2fb37e' stroke-width='1.2'/><path d='M1 8 h4.2 M3.4 6.2 L5.4 8 L3.4 9.8' stroke='#2fb37e' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"io_out", R"svg(<rect x='1.5' y='5' width='8.5' height='6' rx='1.2' stroke='#e88b3a' stroke-width='1.2'/><path d='M10.4 8 h4 M12.6 6.2 L14.6 8 L12.6 9.8' stroke='#e88b3a' stroke-width='1.2' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
// ---------------- POU 语言/类型 ----------------
{"pou_ld", R"svg(<path d='M2.5 2.5 v11 M13.5 2.5 v11' stroke='#6b7787' stroke-width='1.4' stroke-linecap='round'/><path d='M2.5 8 h3.2' stroke='#6b7787' stroke-width='1.1' stroke-linecap='round'/><path d='M5.7 6 v4 M8.1 6 v4' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/><path d='M8.1 8 h2.2' stroke='#6b7787' stroke-width='1.1' stroke-linecap='round'/><circle cx='12' cy='8' r='1.5' stroke='#6b7787' stroke-width='1.1'/>)svg"},
{"pou_st", R"svg(<path d='M3 3.5 h8 M3 6.5 h10 M5.5 9.5 h5.5 M5.5 12.5 h4' stroke='#4f8cff' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"pou_il", R"svg(<path d='M3 4.5 L6.5 8 L3 11.5' stroke='#9a6fff' stroke-width='1.5' stroke-linecap='round' stroke-linejoin='round'/><path d='M8 11.5 h5' stroke='#9a6fff' stroke-width='1.5' stroke-linecap='round'/>)svg"},
{"pou_fbd", R"svg(<rect x='2' y='3.8' width='4.6' height='3.4' rx='0.7' stroke='#2fb37e' stroke-width='1.1'/><rect x='9.4' y='8.8' width='4.6' height='3.4' rx='0.7' stroke='#2fb37e' stroke-width='1.1'/><path d='M6.6 5.5 h2.2 v5 h0.6' stroke='#2fb37e' stroke-width='1.1' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"pou_sfc", R"svg(<rect x='5.5' y='1.8' width='5' height='2.8' rx='0.5' fill='#e88b3a'/><rect x='1.8' y='11.4' width='5' height='2.8' rx='0.5' stroke='#e88b3a' stroke-width='1.1'/><rect x='9.2' y='11.4' width='5' height='2.8' rx='0.5' stroke='#e88b3a' stroke-width='1.1'/><path d='M8 4.6 v3.2 M8 7.8 L4.3 11.4 M8 7.8 L11.7 11.4' stroke='#e88b3a' stroke-width='1.1' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"pou_fb", R"svg(<rect x='4' y='4' width='8' height='8' rx='1.2' stroke='#b06cd8' stroke-width='1.2'/><rect x='6.5' y='6.5' width='3' height='3' rx='0.5' fill='#b06cd8'/><path d='M6 4 V2.2 M10 4 V2.2 M6 14 V12.2 M10 14 V12.2 M4 6 H2.2 M4 10 H2.2 M14 6 H12.2 M14 10 H12.2' stroke='#b06cd8' stroke-width='1.1' stroke-linecap='round'/>)svg"},
{"pou_fun", R"svg(<path d='M11.5 3 C9.5 3 9.3 4.6 9.3 6 V12 C9.3 13.2 8.6 13.5 7.8 13.2' stroke='#d8a04c' stroke-width='1.5' stroke-linecap='round'/><path d='M5.5 7.6 h6.6' stroke='#d8a04c' stroke-width='1.5' stroke-linecap='round'/>)svg"},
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
{"fbd_const", R"svg(<path d='M8 2.5 L13.5 8 L8 13.5 L2.5 8 Z' stroke='#f0b429' stroke-width='1.2' stroke-linejoin='round'/><circle cx='8' cy='8' r='1.1' fill='#f0b429'/>)svg"},
{"st", R"svg(<path d='M3 3.5 h8 M3 6.5 h10 M5.5 9.5 h5.5 M5.5 12.5 h4' stroke='#35c287' stroke-width='1.4' stroke-linecap='round'/>)svg"},
{"ext", R"svg(<path d='M5.5 2.5 V6 M10.5 2.5 V6' stroke='#e88b3a' stroke-width='1.4' stroke-linecap='round'/><path d='M4 6 h8 v2.4 A4 4 0 0 1 8.9 12.3 V14 H7.1 V12.3 A4 4 0 0 1 4 8.4 Z' stroke='#e88b3a' stroke-width='1.2' stroke-linejoin='round'/>)svg"},
{"hsio", R"svg(<path d='M2.5 11.5 A5.8 5.8 0 0 1 13.5 11.5' stroke='#f0b429' stroke-width='1.3' stroke-linecap='round'/><path d='M8 11.5 L11 7.4' stroke='#f0b429' stroke-width='1.3' stroke-linecap='round'/><circle cx='8' cy='11.5' r='1' fill='#f0b429'/>)svg"},
{"comm", R"svg(<path d='M2 4 h12 v7.5 l-2 2 H4 l-2 -2 Z' stroke='#39c5cf' stroke-width='1.2' stroke-linejoin='round'/><path d='M5 6.5 v2 M8 6.5 v2 M11 6.5 v2' stroke='#39c5cf' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"motion", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#e88b3a' stroke-width='1.3'/><path d='M5.2 11 V5.4 L8 8.6 L10.8 5.4 V11' stroke='#e88b3a' stroke-width='1.3' stroke-linecap='round' stroke-linejoin='round'/>)svg"},
{"custom", R"svg(<path d='M3 13 L3.8 9.8 L10.9 2.7 A1.3 1.3 0 0 1 12.7 2.7 L13.3 3.3 A1.3 1.3 0 0 1 13.3 5.1 L6.2 12.2 Z' stroke='#6b7787' stroke-width='1.2' stroke-linejoin='round'/><path d='M9.9 3.7 L12.3 6.1' stroke='#6b7787' stroke-width='1.2' stroke-linecap='round'/>)svg"},
{"search", R"svg(<circle cx='7' cy='7' r='4.2' stroke='#6b7787' stroke-width='1.4'/><path d='M10.2 10.2 L13.5 13.5' stroke='#6b7787' stroke-width='1.4' stroke-linecap='round'/>)svg"},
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
