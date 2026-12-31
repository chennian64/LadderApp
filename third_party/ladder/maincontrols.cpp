//-----------------------------------------------------------------------------
// Copyright 2007 Jonathan Westhues
//
// This file is part of LDmicro.
// 
// LDmicro is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// 
// LDmicro is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// 
// You should have received a copy of the GNU General Public License
// along with LDmicro.  If not, see <http://www.gnu.org/licenses/>.
//------
//
// Common controls in the main window. The main window consists of the drawing
// area, where the ladder diagram is displayed, plus various controls for
// scrolling, I/O list, menus.
// Jonathan Westhues, Nov 2004
//-----------------------------------------------------------------------------
#include "linuxUI.h"
#include <typeinfo>
#include <stdio.h>
#include <stdlib.h>
#include <QKeySequence>
#include <QStatusBar>
#include "ldmicro.h"
#include <QTranslator>
#include "simulate.h"
#include "maincontrols.h"
#include "circuit.h"
#include "drawwindow.h"
#include "iolist.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QColor>
#include <QtSvg/QSvgRenderer>
#include <QtXml/QDomDocument>
#include <QGraphicsDropShadowEffect>
#include <QSet>
#include <QApplication>
#include <QPalette>
#include <QPainter>
#include <QPixmap>
#include <QEvent>
#include <QMenuBar>
#include <map>

//-----------------------------------------------------------------------------
// 菜单图标。File/Edit/Instructions/Simulate 与 LD/FBD 菜单条目原先全是纯文字，
// 这里补齐：
//   * LD 元素类条目（触点/线圈/定时器/计数器/比较/四则…）直接复用工具条的
//     qrc 单色图标（:/icons/toolbox/*.svg，经 ToolboxIcon 渲染），菜单与工具
//     条同形好认；
//   * 其余条目用下方 kMenuIconBodies 里的 16×16 内联 SVG glyph —— 墨线统一
//     写 '#ink' 占位，渲染时替换成调色板 WindowText 前景色，与 ToolboxIcon
//     同一主题口径（浅色主题深墨、深色主题亮线）。
// 图标通过 MainControl::SetMenuIcon 设置并登记，调色板变化时
// MainControl::changeEvent → ApplyMenuIcons 按表重取，主题切换不吃旧色。
//-----------------------------------------------------------------------------
static QIcon ToolboxIcon(const QString& fileName);   // 定义在文件后部（SVGLoader 之后）

namespace {

// 内联菜单 glyph：path/rect/circle 手绘（无 <text>，跨机渲染一致）；
// 一律 '#ink' 墨线，实心形状写 fill='#ink'。
const char* MenuIconBody(const QString& key)
{
    static const std::map<QString, QByteArray> kBodies = {
    // 配色与编辑器 AppIcons 一套规范：蓝 #4f8cff 绿 #35c287 青 #39c5cf
    // 琥珀 #f0b429 紫 #b06cd8 橙 #e88b3a 红 #e5534b；导线/骨架等中性笔画
    // 写 '#ink'（渲染时取调色板前景色，随主题深浅自适配）。
    // ---- 文件 ----
    {"m_new", R"svg(<path d='M3 2.5 H8.5 L11.5 5.5 V10.5 H3 Z' fill='#4f8cff' fill-opacity='0.14' stroke='#4f8cff'/><path d='M8.5 2.5 V5.5 H11.5' stroke='#4f8cff'/><path d='M12.6 8.6 V13.4 M10.2 11 H15' stroke='#35c287'/>)svg"},
    {"m_open", R"svg(<path d='M1.8 12.6 V4 Q1.8 3.1 2.7 3.1 H5.9 L7.4 5 H13.3 Q14.2 5 14.2 5.9 V12.6 Z' fill='#f0b429' fill-opacity='0.22' stroke='#f0b429'/><path d='M1.8 12.6 L3.9 7.9 H14.1 L12 12.6 Z' fill='#f0b429' fill-opacity='0.4' stroke='#f0b429'/>)svg"},
    {"m_save", R"svg(<rect x='2.5' y='2.5' width='11' height='11' rx='1.2' fill='#4f8cff' fill-opacity='0.16' stroke='#4f8cff'/><path d='M5 2.5 V6 H11 V2.5' stroke='#4f8cff'/><rect x='4.8' y='8.8' width='6.4' height='4.7' rx='0.6' fill='#4f8cff' fill-opacity='0.55'/>)svg"},
    {"m_saveas", R"svg(<rect x='1.8' y='1.8' width='9.6' height='9.6' rx='1.1' fill='#4f8cff' fill-opacity='0.16' stroke='#4f8cff'/><path d='M4 1.8 V5 H8.8 V1.8' stroke='#4f8cff'/><rect x='3.9' y='7.3' width='5.4' height='4.1' rx='0.5' fill='#4f8cff' fill-opacity='0.55'/><path d='M9.4 13.4 L9.8 11.4 L12.9 8.3 L14.5 9.9 L11.4 13 Z' fill='#f0b429' fill-opacity='0.9' stroke='#f0b429' stroke-width='0.9' stroke-linejoin='round'/>)svg"},
    {"m_exit", R"svg(<path d='M9.5 2.5 H4.2 Q3.2 2.5 3.2 3.5 V12.5 Q3.2 13.5 4.2 13.5 H9.5' stroke='#e5534b'/><path d='M7 8 H13.4 M11.2 5.8 L13.4 8 L11.2 10.2' stroke='#e5534b'/>)svg"},
    // ---- 编辑 ----
    {"m_undo", R"svg(<path d='M6.3 4.2 L2.9 7.6 L6.3 11' stroke='#4f8cff'/><path d='M2.9 7.6 H9.3 A3.4 3.4 0 0 1 9.3 14.4 H5.9' stroke='#4f8cff'/>)svg"},
    {"m_redo", R"svg(<path d='M9.7 4.2 L13.1 7.6 L9.7 11' stroke='#4f8cff'/><path d='M13.1 7.6 H6.7 A3.4 3.4 0 0 0 6.7 14.4 H10.1' stroke='#4f8cff'/>)svg"},
    {"m_ins_net", R"svg(<path d='M2 3 V13 M14 3 V13' stroke='#ink'/><path d='M2 6 H14' stroke='#4f8cff'/><path d='M9 10.6 H13 M11 8.6 V12.6' stroke='#35c287'/>)svg"},
    {"m_ins_net_b", R"svg(<path d='M2 3 V13 M14 3 V13' stroke='#ink'/><path d='M2 5.5 H14 M2 12.5 H14' stroke='#ink'/><path d='M6 9 H10 M8 7 V11' stroke='#35c287'/>)svg"},
    {"m_rung_up", R"svg(<path d='M2 2.5 V13.5 M14 2.5 V13.5 M2 11.5 H14' stroke='#ink'/><path d='M8 8.5 V3.6 M6.2 5.4 L8 3.6 L9.8 5.4' stroke='#4f8cff'/>)svg"},
    {"m_rung_dn", R"svg(<path d='M2 2.5 V13.5 M14 2.5 V13.5 M2 4.5 H14' stroke='#ink'/><path d='M8 7.5 V12.4 M6.2 10.6 L8 12.4 L9.8 10.6' stroke='#4f8cff'/>)svg"},
    {"m_del_el", R"svg(<rect x='3.5' y='3.5' width='9' height='9' rx='1' stroke='#ink'/><path d='M6 6 L10 10 M10 6 L6 10' stroke='#e5534b'/>)svg"},
    {"m_del_rung", R"svg(<path d='M2 2.5 V13.5 M14 2.5 V13.5 M2 6 H14 M2 11.5 H14' stroke='#ink'/><path d='M5.9 7.5 L10.1 9.9 M10.1 7.5 L5.9 9.9' stroke='#e5534b'/>)svg"},
    {"m_copy", R"svg(<rect x='2.2' y='2.2' width='7.2' height='9' rx='1' stroke='#ink'/><rect x='6.6' y='4.8' width='7.2' height='9' rx='1' fill='#4f8cff' fill-opacity='0.28' stroke='#4f8cff'/>)svg"},
    {"m_move", R"svg(<rect x='2' y='3' width='6.5' height='9.5' rx='1' stroke='#ink'/><path d='M3.8 6.2 H6.8 M3.8 8.7 H6.8' stroke='#ink'/><path d='M9.6 8 H14 M11.9 5.9 L14 8 L11.9 10.1' stroke='#4f8cff'/>)svg"},
    {"m_paste", R"svg(<rect x='3' y='3' width='10' height='11' rx='1.2' fill='#f0b429' fill-opacity='0.16' stroke='#f0b429'/><rect x='5.8' y='1.8' width='4.4' height='2.6' rx='0.6' fill='#f0b429' fill-opacity='0.55' stroke='#f0b429' stroke-width='0.9'/><path d='M5.5 7.6 H10.5 M5.5 10.2 H8.9' stroke='#f0b429'/>)svg"},
    {"m_add_parent", R"svg(<rect x='7.5' y='5' width='6.6' height='6' rx='1' stroke='#4f8cff'/><path d='M1.5 8 H5.4 M3.5 6.1 L5.5 8 L3.5 9.9' stroke='#4f8cff'/>)svg"},
    // ---- 断点（调试：实心 = 启用，空心 = 禁用态）----
    {"m_bp", R"svg(<circle cx='8' cy='8' r='4.6' fill='#e5534b'/>)svg"},
    {"m_bp_off", R"svg(<circle cx='8' cy='8' r='4.6' fill='none' stroke='#e5534b' stroke-width='1.4'/>)svg"},
    // ---- 指令：LD 元素（导线触点中性墨线，属性点缀用彩色，与编辑器工具条同风格）----
    {"m_contact", R"svg(<path d='M1.5 8 H4.5 M11.5 8 H14.5' stroke='#ink'/><path d='M4.9 5.7 V10.3 M7.5 5.7 V10.3' stroke='#ink'/>)svg"},
    {"m_contact_n", R"svg(<path d='M1.5 8 H4.5 M11.5 8 H14.5' stroke='#ink'/><path d='M4.9 5.7 V10.3 M7.5 5.7 V10.3' stroke='#ink'/><path d='M4.2 11 L8.2 4.8' stroke='#e5534b'/>)svg"},
    {"m_edge_up", R"svg(<path d='M1.5 9 H4.5 M11.5 9 H14.5' stroke='#ink'/><path d='M4.9 6.7 V11.3 M7.5 6.7 V11.3' stroke='#ink'/><path d='M6.2 4.4 L8 1.6 L9.8 4.4 Z' fill='#35c287'/>)svg"},
    {"m_edge_dn", R"svg(<path d='M1.5 9 H4.5 M11.5 9 H14.5' stroke='#ink'/><path d='M4.9 6.7 V11.3 M7.5 6.7 V11.3' stroke='#ink'/><path d='M6.2 1.6 L9.8 1.6 L8 4.4 Z' fill='#e5534b'/>)svg"},
    {"m_coil", R"svg(<path d='M1.5 8 H4.5 M11.5 8 H14.5' stroke='#ink'/><path d='M11.5 8 A3.5 3.5 0 1 0 4.5 8 A3.5 3.5 0 1 0 11.5 8' stroke='#ink'/>)svg"},
    {"m_coil_s", R"svg(<path d='M1.5 8 H4.5 M11.5 8 H14.5' stroke='#ink'/><path d='M11.5 8 A3.5 3.5 0 1 0 4.5 8 A3.5 3.5 0 1 0 11.5 8' stroke='#ink'/><path d='M9.7 6.5 Q9.7 5.6 8 5.6 Q6.3 5.6 6.3 6.8 Q6.3 7.9 8 8 Q9.7 8.2 9.7 9.2 Q9.7 10.4 8 10.4 Q6.3 10.4 6.3 9.5' stroke='#35c287' stroke-width='1.05'/>)svg"},
    {"m_coil_r", R"svg(<path d='M1.5 8 H4.5 M11.5 8 H14.5' stroke='#ink'/><path d='M11.5 8 A3.5 3.5 0 1 0 4.5 8 A3.5 3.5 0 1 0 11.5 8' stroke='#ink'/><path d='M6.3 10.3 V5.7 h2.1 a1.3 1.3 0 0 1 0 2.6 h-2.1 M8.5 8.4 L10.1 10.3' stroke='#e5534b' stroke-width='1.05' stroke-linejoin='round'/>)svg"},
    {"m_res", R"svg(<path d='M13 8 A5 5 0 1 1 9.8 3.3' stroke='#e5534b'/><path d='M9.4 1.2 L10.2 3.6 L12.6 2.8' stroke='#e5534b' stroke-linejoin='round'/><circle cx='8' cy='8' r='1.1' fill='#e5534b'/>)svg"},
    {"m_rs", R"svg(<rect x='3' y='2.6' width='10' height='4.4' rx='0.8' stroke='#35c287'/><rect x='3' y='9' width='10' height='4.4' rx='0.8' stroke='#e5534b'/><path d='M5 4.8 H8 M8 11.2 H11' stroke='#ink'/>)svg"},
    {"m_ton", R"svg(<circle cx='8' cy='9' r='5' stroke='#4f8cff'/><path d='M8 6.6 V9 L9.8 10.3' stroke='#4f8cff'/><path d='M6.4 2.2 H9.6' stroke='#4f8cff'/>)svg"},
    {"m_tof", R"svg(<circle cx='8' cy='9' r='5' stroke='#39c5cf'/><path d='M8 6.6 V9 L9.8 10.3' stroke='#39c5cf'/><path d='M6.4 2.2 H9.6' stroke='#39c5cf'/>)svg"},
    {"m_rto", R"svg(<circle cx='8' cy='7.3' r='4.7' stroke='#b06cd8'/><path d='M8 4.9 V7.3 L9.8 8.7' stroke='#b06cd8'/><path d='M6.3 1.9 H9.7' stroke='#b06cd8'/><path d='M3.4 13.9 H12.6' stroke='#b06cd8' stroke-dasharray='1.7 1.3'/>)svg"},
    {"m_ctu", R"svg(<rect x='3' y='3' width='10' height='10' rx='1.2' stroke='#4f8cff'/><path d='M8 10.6 V5.6 M5.8 7.6 L8 5.3 L10.2 7.6' stroke='#4f8cff'/>)svg"},
    {"m_ctd", R"svg(<rect x='3' y='3' width='10' height='10' rx='1.2' stroke='#e88b3a'/><path d='M8 5.4 V10.4 M5.8 8.4 L8 10.7 L10.2 8.4' stroke='#e88b3a'/>)svg"},
    {"m_ctc", R"svg(<path d='M13 8 A5 5 0 1 1 9.8 3.3' stroke='#b06cd8'/><path d='M9.4 1.2 L10.2 3.6 L12.6 2.8' stroke='#b06cd8' stroke-linejoin='round'/><circle cx='8' cy='8' r='1' fill='#b06cd8'/>)svg"},
    // ---- 指令：比较 / 数学（比较琥珀、数学蓝）----
    {"m_cmp", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#e88b3a'/><path d='M5.6 6.4 H10.4 M5.6 9.6 H10.4' stroke='#e88b3a'/>)svg"},
    {"m_eq", R"svg(<path d='M4 5.8 H12 M4 10.2 H12' stroke='#e88b3a'/>)svg"},
    {"m_neq", R"svg(<path d='M4 5.8 H12 M4 10.2 H12 M4.6 12 L11.4 4' stroke='#e88b3a'/>)svg"},
    {"m_grt", R"svg(<path d='M5 3.5 L11 8 L5 12.5' stroke='#e88b3a'/>)svg"},
    {"m_geq", R"svg(<path d='M5 3.5 L11 8 L5 12.5 M5 13.8 H12' stroke='#e88b3a'/>)svg"},
    {"m_les", R"svg(<path d='M11 3.5 L5 8 L11 12.5' stroke='#e88b3a'/>)svg"},
    {"m_leq", R"svg(<path d='M11 3.5 L5 8 L11 12.5 M4 13.8 H11' stroke='#e88b3a'/>)svg"},
    {"m_range", R"svg(<path d='M3.5 4 V12 M12.5 4 V12' stroke='#e88b3a'/><circle cx='8' cy='8' r='1.3' fill='#e88b3a'/><path d='M5.3 8 H6.4 M9.6 8 H10.7' stroke='#e88b3a'/>)svg"},
    {"m_mov", R"svg(<rect x='1.8' y='5' width='6.4' height='6' rx='1' stroke='#4f8cff'/><path d='M9 8 H13.6 M11.6 5.8 L13.9 8 L11.6 10.2' stroke='#4f8cff'/>)svg"},
    {"m_add", R"svg(<path d='M8 3.8 V12.2 M3.8 8 H12.2' stroke='#4f8cff'/>)svg"},
    {"m_sub", R"svg(<path d='M3.8 8 H12.2' stroke='#4f8cff'/>)svg"},
    {"m_mul", R"svg(<path d='M4.8 4.8 L11.2 11.2 M11.2 4.8 L4.8 11.2' stroke='#4f8cff'/>)svg"},
    {"m_div", R"svg(<path d='M3.8 8 H12.2' stroke='#4f8cff'/><circle cx='8' cy='4.6' r='1' fill='#4f8cff'/><circle cx='8' cy='11.4' r='1' fill='#4f8cff'/>)svg"},
    {"m_and", R"svg(<path d='M4 3.5 H7.4 A4.5 4.5 0 0 1 7.4 12.5 H4 Z' stroke='#4f8cff'/><path d='M1.5 8 H4 M11.9 8 H14.4' stroke='#4f8cff'/>)svg"},
    {"m_or", R"svg(<path d='M4 3.5 Q11 3.5 13.2 8 Q11 12.5 4 12.5 Q6.4 8 4 3.5 Z' stroke='#4f8cff'/><path d='M1.5 8 H4 M13.2 8 H14.4' stroke='#4f8cff'/>)svg"},
    {"m_xor", R"svg(<path d='M4.6 3.5 Q11.4 3.5 13.4 8 Q11.4 12.5 4.6 12.5 Q7 8 4.6 3.5 Z' stroke='#4f8cff'/><path d='M2.4 3.9 Q4.7 8 2.4 12.1' stroke='#4f8cff'/><path d='M13.4 8 H14.4' stroke='#4f8cff'/>)svg"},
    {"m_not", R"svg(<path d='M4.5 3.5 L11.3 8 L4.5 12.5 Z' stroke='#4f8cff'/><circle cx='12.4' cy='8' r='1.1' stroke='#4f8cff'/><path d='M1.5 8 H4.5' stroke='#4f8cff'/>)svg"},
    {"m_neg", R"svg(<path d='M5.4 3.2 Q3.2 5 3.2 8 Q3.2 11 5.4 12.8' stroke='#4f8cff'/><path d='M10.6 3.2 Q12.8 5 12.8 8 Q12.8 11 10.6 12.8' stroke='#4f8cff'/><path d='M6.4 8 H9.6' stroke='#4f8cff'/>)svg"},
    {"m_mod", R"svg(<circle cx='5.2' cy='5.4' r='1.5' stroke='#4f8cff'/><circle cx='10.8' cy='10.6' r='1.5' stroke='#4f8cff'/><path d='M11.6 3.4 L4.4 12.6' stroke='#4f8cff'/>)svg"},
    // 最值：向下收拢 = 取较小，向上收拢 = 取较大（与 FBD 盒类型图标同一张表）
    {"m_min", R"svg(<path d='M4 3.4 L8 8.4 L12 3.4' stroke='#4f8cff'/><path d='M3.2 11.6 H12.8' stroke='#4f8cff'/>)svg"},
    {"m_max", R"svg(<path d='M4 12.6 L8 7.6 L12 12.6' stroke='#4f8cff'/><path d='M3.2 4.4 H12.8' stroke='#4f8cff'/>)svg"},
    {"m_shl", R"svg(<path d='M12.5 4 L8 8 L12.5 12 M7.5 4 L3 8 L7.5 12' stroke='#4f8cff'/>)svg"},
    {"m_shr", R"svg(<path d='M3.5 4 L8 8 L3.5 12 M8.5 4 L13 8 L8.5 12' stroke='#4f8cff'/>)svg"},
    {"m_rol", R"svg(<rect x='2.5' y='2.5' width='11' height='11' rx='1.2' stroke='#4f8cff'/><path d='M4.5 9.6 A3.6 3.6 0 1 0 6.1 5.1' stroke='#4f8cff'/><path d='M6.6 3.7 L5.9 5.3 L4.2 4.8' stroke='#4f8cff' stroke-linejoin='round'/><circle cx='8' cy='8' r='0.9' fill='#4f8cff'/>)svg"},
    {"m_ror", R"svg(<rect x='2.5' y='2.5' width='11' height='11' rx='1.2' stroke='#4f8cff'/><path d='M11.5 9.6 A3.6 3.6 0 1 1 9.9 5.1' stroke='#4f8cff'/><path d='M9.4 3.7 L10.1 5.3 L11.8 4.8' stroke='#4f8cff' stroke-linejoin='round'/><circle cx='8' cy='8' r='0.9' fill='#4f8cff'/>)svg"},
    {"m_shiftreg", R"svg(<rect x='1.8' y='5' width='5' height='6' rx='1' stroke='#4f8cff'/><rect x='9.2' y='5' width='5' height='6' rx='1' stroke='#4f8cff' stroke-dasharray='2 1.3'/><path d='M7.2 8 H8.4 M8 6.9 L9.4 8 L8 9.1' stroke='#4f8cff'/>)svg"},
    {"m_lut", R"svg(<rect x='2.2' y='2.8' width='11.6' height='10.4' rx='1' stroke='#39c5cf'/><path d='M2.2 6.3 H13.8 M6.1 2.8 V13.2 M10 2.8 V13.2' stroke='#39c5cf'/><circle cx='4.15' cy='4.55' r='0.8' fill='#39c5cf'/><circle cx='11.9' cy='11.4' r='0.8' fill='#39c5cf'/>)svg"},
    // ---- 运动控制（橙，停止红）----
    {"m_sv_move", R"svg(<circle cx='4.6' cy='8' r='2.7' stroke='#e88b3a'/><path d='M7.3 8 H11.2 M9.4 6.1 L11.4 8 L9.4 9.9' stroke='#e88b3a'/><path d='M13.4 5.8 V10.2' stroke='#e88b3a'/>)svg"},
    {"m_sv_home", R"svg(<path d='M4.5 3 V13 M2.8 13 H6.2' stroke='#e88b3a'/><path d='M12.9 8 H6.9 M9.1 5.9 L7 8 L9.1 10.1' stroke='#e88b3a'/>)svg"},
    {"m_sv_en", R"svg(<circle cx='8' cy='8.6' r='4.8' stroke='#e88b3a'/><path d='M8 1.6 V8' stroke='#e88b3a'/>)svg"},
    {"m_sv_jog", R"svg(<path d='M5.4 6.4 L8 3.8 L10.6 6.4 M5.4 9.6 L8 12.2 L10.6 9.6' stroke='#e88b3a'/><path d='M8 3.8 V12.2' stroke='#e88b3a'/>)svg"},
    {"m_sv_stop", R"svg(<rect x='4' y='4' width='8' height='8' rx='1.1' fill='#e5534b' fill-opacity='0.85' stroke='#e5534b'/>)svg"},
    {"m_stcall", R"svg(<rect x='4.5' y='3.5' width='7' height='9' rx='1' fill='#b06cd8' fill-opacity='0.16' stroke='#b06cd8'/><path d='M1.5 6 H4.5 M1.5 10 H4.5 M11.5 8 H14.5' stroke='#ink'/><path d='M6.8 8 H9.2' stroke='#b06cd8'/>)svg"},
    {"m_box_in", R"svg(<rect x='6.5' y='4.5' width='7' height='7' rx='1' stroke='#b06cd8'/><path d='M1.5 8 H5.6 M3.9 6.3 L5.7 8 L3.9 9.7' stroke='#4f8cff'/><path d='M10 6.3 V9.7 M8.2 8 H11.8' stroke='#b06cd8'/>)svg"},
    {"m_timer", R"svg(<circle cx='8' cy='8.4' r='5.2' stroke='#4f8cff'/><path d='M8 5.9 V8.4 L9.9 9.8' stroke='#4f8cff'/><path d='M6.2 1.7 H9.8' stroke='#4f8cff'/>)svg"},
    {"m_counter", R"svg(<rect x='3' y='3' width='10' height='10' rx='1.2' stroke='#4f8cff'/><path d='M8 10.6 V5.6 M5.8 7.6 L8 5.3 L10.2 7.6' stroke='#4f8cff'/>)svg"},
    // ---- 注释/标签（绿气泡系）----
    {"m_comment", R"svg(<path d='M2.5 4.2 Q2.5 3 3.7 3 H10.3 Q11.5 3 11.5 4.2 V8.8 Q11.5 10 10.3 10 H6 L3.2 12.8 V10 H3.7 Q2.5 10 2.5 8.8 Z' fill='#35c287' fill-opacity='0.22' stroke='#35c287'/><path d='M12.9 9 V13 M10.9 11 H14.9' stroke='#35c287'/>)svg"},
    {"m_osr", R"svg(<path d='M2 11.5 H4.5 V5 H7.4 V11.5 H9.6' stroke='#ink'/><path d='M11.4 8.4 L13.6 11.5 H9.2 Z' fill='#35c287'/>)svg"},
    {"m_osf", R"svg(<path d='M2 4.5 H4.5 V11 H7.4 V4.5 H9.6' stroke='#ink'/><path d='M9.2 7.6 L11.4 4.5 L13.6 7.6 Z' fill='#e5534b'/>)svg"},
    {"m_tgl_comment", R"svg(<path d='M2.5 4.2 Q2.5 3 3.7 3 H12.3 Q13.5 3 13.5 4.2 V9 Q13.5 10.2 12.3 10.2 H6.4 L3.4 13 V10.2 H3.7 Q2.5 10.2 2.5 9 Z' fill='#35c287' fill-opacity='0.85' stroke='#35c287'/><path d='M5.3 6.6 L7.1 8.4 L10.7 4.9' stroke='#ffffff'/>)svg"},
    {"m_ed_comment", R"svg(<path d='M2.5 4.2 Q2.5 3 3.7 3 H12.3 Q13.5 3 13.5 4.2 V9 Q13.5 10.2 12.3 10.2 H6.4 L3.4 13 V10.2 H3.7 Q2.5 10.2 2.5 9 Z' fill='#35c287' fill-opacity='0.18' stroke='#35c287'/><path d='M5.2 5.5 H10.8 M5.2 7.6 H8.6' stroke='#ink'/>)svg"},
    {"m_ed_title", R"svg(<path d='M2.5 4.2 Q2.5 3 3.7 3 H12.3 Q13.5 3 13.5 4.2 V9 Q13.5 10.2 12.3 10.2 H6.4 L3.4 13 V10.2 H3.7 Q2.5 10.2 2.5 9 Z' fill='#35c287' fill-opacity='0.18' stroke='#35c287'/><path d='M5 6.9 H11' stroke-width='1.7' stroke='#ink'/>)svg"},
    {"m_label", R"svg(<path d='M2.5 4.5 Q2.5 3.2 3.8 3.2 H9 L13.5 8 L9 12.8 H3.8 Q2.5 12.8 2.5 11.5 Z' fill='#f0b429' fill-opacity='0.16' stroke='#f0b429'/><circle cx='5.4' cy='8' r='1' fill='#f0b429'/>)svg"},
    // ---- 分支/并联（蓝）----
    {"m_branch", R"svg(<path d='M2.5 8 H6 M6 8 C8 8 8 4 10.5 4 H13.6 M6 8 C8 8 8 12 10.5 12 H13.6' stroke='#4f8cff'/>)svg"},
    {"m_branch_a", R"svg(<path d='M2.5 8 H13.6 M6 8 C8 8 8 4 10.5 4 H13.6' stroke='#4f8cff'/>)svg"},
    {"m_par_below", R"svg(<path d='M1.5 8 H4.3 M8.7 8 H13.6 M11.2 8 V12 H13.6' stroke='#ink'/><path d='M4.3 5.9 V10.1 M6.7 5.9 V10.1' stroke='#ink'/><circle cx='11.2' cy='8' r='1.1' fill='#4f8cff'/>)svg"},
    {"m_par_above", R"svg(<path d='M1.5 8 H4.3 M8.7 8 H13.6 M11.2 8 V4 H13.6' stroke='#ink'/><path d='M4.3 5.9 V10.1 M6.7 5.9 V10.1' stroke='#ink'/><circle cx='11.2' cy='8' r='1.1' fill='#4f8cff'/>)svg"},
    {"m_jump", R"svg(<path d='M1.5 8 H4.5 M11.5 8 H14.5' stroke='#ink'/><path d='M11.5 8 A3.5 3.5 0 1 0 4.5 8 A3.5 3.5 0 1 0 11.5 8' stroke='#ink'/><path d='M6.2 9.8 L9.8 6.2 M9.8 6.2 H7.5 M9.8 6.2 V8.5' stroke='#4f8cff'/>)svg"},
    {"m_ret", R"svg(<path d='M1.5 8 H4.5 M11.5 8 H14.5' stroke='#ink'/><path d='M11.5 8 A3.5 3.5 0 1 0 4.5 8 A3.5 3.5 0 1 0 11.5 8' stroke='#ink'/><path d='M9.8 9.8 L6.2 6.2 M6.2 6.2 H8.5 M6.2 6.2 V8.5' stroke='#b06cd8'/>)svg"},
    // ---- 运算块（蓝，EN/ENO 点青）----
    {"m_ins_box", R"svg(<rect x='2.5' y='5' width='8.5' height='7' rx='1' stroke='#4f8cff'/><path d='M4.3 8.5 H9.2' stroke='#4f8cff'/><path d='M13.1 1.9 V6.1 M11 4 H15.2' stroke='#35c287'/>)svg"},
    {"m_ins_box_e", R"svg(<rect x='2.5' y='5' width='8.5' height='7' rx='1' stroke='#4f8cff' stroke-dasharray='2 1.3'/><path d='M13.1 1.9 V6.1 M11 4 H15.2' stroke='#35c287'/>)svg"},
    {"m_ins_box_en", R"svg(<rect x='3.5' y='4.5' width='8' height='7' rx='1' stroke='#4f8cff'/><circle cx='1.7' cy='8' r='0.8' fill='#39c5cf'/><circle cx='14.3' cy='8' r='0.8' fill='#39c5cf'/><path d='M5.6 8 H9.4' stroke='#4f8cff'/>)svg"},
    {"m_par_box", R"svg(<rect x='3.5' y='2.4' width='9' height='4.7' rx='0.8' stroke='#4f8cff'/><rect x='3.5' y='8.9' width='9' height='4.7' rx='0.8' stroke='#4f8cff'/>)svg"},
    {"m_exec_box", R"svg(<rect x='4' y='3.5' width='8' height='9' rx='1' fill='#4f8cff' fill-opacity='0.45' stroke='#4f8cff'/><path d='M1.5 6 H4 M1.5 10 H4 M12 8 H14.5' stroke='#ink'/>)svg"},
    {"m_upd_par", R"svg(<rect x='2.5' y='4.5' width='8' height='7' rx='1' stroke='#ink'/><path d='M9.7 13.2 L10 11.5 L13.2 8.3 L14.6 9.7 L11.4 12.9 Z' fill='#f0b429' fill-opacity='0.9' stroke='#f0b429' stroke-width='0.9' stroke-linejoin='round'/>)svg"},
    {"m_prune_par", R"svg(<rect x='2.5' y='4.5' width='8' height='7' rx='1' stroke='#ink'/><path d='M10.4 11.5 H14.2' stroke='#e5534b'/>)svg"},
    {"m_goto", R"svg(<circle cx='10.4' cy='8' r='3.7' stroke='#ink'/><circle cx='10.4' cy='8' r='0.9' fill='#e5534b'/><path d='M1.5 8 H5.4 M3.9 6.4 L5.6 8 L3.9 9.6' stroke='#4f8cff'/>)svg"},
    {"m_fold", R"svg(<path d='M4 9.2 L8 5.2 L12 9.2 M4 13 L8 9 L12 13' stroke='#4f8cff'/>)svg"},
    {"m_unfold", R"svg(<path d='M4 3 L8 7 L12 3 M4 6.8 L8 10.8 L12 6.8' stroke='#35c287'/>)svg"},
    {"m_rename", R"svg(<path d='M2.5 5 H9 M2.5 8 H7 M2.5 11 H9' stroke='#ink'/><path d='M9.6 13.4 L9.95 11.7 L13.25 8.4 L14.6 9.75 L11.3 13.05 Z' fill='#4f8cff' fill-opacity='0.9' stroke='#4f8cff' stroke-width='0.9' stroke-linejoin='round'/>)svg"},
    // ---- 仿真 ----
    {"m_sim_mode", R"svg(<rect x='1.8' y='3' width='12.4' height='10' rx='1.2' stroke='#39c5cf'/><path d='M3.4 8.2 H5 L6.3 5.4 L7.9 11 L9.2 8.2 H12.6' stroke='#39c5cf'/>)svg"},
    {"m_sim_start", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#35c287'/><path d='M6.6 5.5 L11.1 8 L6.6 10.5 Z' fill='#35c287'/>)svg"},
    {"m_sim_stop", R"svg(<circle cx='8' cy='8' r='5.8' stroke='#e5534b'/><rect x='5.5' y='5.5' width='5' height='5' rx='0.8' fill='#e5534b'/>)svg"},
    {"m_sim_cycle", R"svg(<path d='M3.4 4.4 V11.6' stroke='#4f8cff'/><path d='M6.3 5.3 L11.2 8 L6.3 10.7 Z' fill='#4f8cff'/>)svg"},
    };
    auto it = kBodies.find(key);
    return it == kBodies.end() ? "" : it->second.constData();
}

// 内联 glyph → QIcon：墨线占位 '#ink' 替换为调色板前景色后交给 QSvgRenderer，
// 16/32/64 三档位图 + 半透明 disabled 档（Fusion 深色主题下自动灰化几乎不可见，
// 与 ToolboxIcon 的 disabled 处理同法）
QIcon RenderMenuSvg(const QByteArray& body)
{
    const QColor ink = QApplication::palette().color(QPalette::WindowText);
    QByteArray svg =
        "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 16 16'>"
        "<g fill='none' stroke-linecap='round' stroke-linejoin='round'>"
        + body + "</g></svg>";
    svg.replace("#ink", ink.name().toLatin1());
    QSvgRenderer renderer(svg);
    QIcon icon;
    if (!renderer.isValid()) return icon;
    QVector<QPixmap> normals;
    for (int px : {16, 32, 64}) {
        QPixmap pm(px, px);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        renderer.render(&p, QRectF(0, 0, px, px));
        p.end();
        icon.addPixmap(pm);
        normals.append(pm);
    }
    for (const QPixmap& pm : normals) {
        QPixmap dis(pm.size());
        dis.fill(Qt::transparent);
        QPainter p(&dis);
        p.setOpacity(0.5);
        p.drawPixmap(0, 0, pm);
        p.end();
        icon.addPixmap(dis, QIcon::Disabled);
    }
    return icon;
}

QIcon MenuIcon(const QString& key)
{
    const char* body = MenuIconBody(key);
    if (body == nullptr || body[0] == '\0') return QIcon();
    return RenderMenuSvg(QByteArray(body));
}

} // namespace

// 库内共用出口（声明见 maincontrols.h）：qrc 路径走 ToolboxIcon（自带
// disabled 档），glyph 键走内联 SVG 渲染。draw.cpp 的网络右键菜单也用它。
QIcon LadderMenuIcon(const QString& key)
{
    return key.startsWith(QLatin1Char(':')) ? ToolboxIcon(key)
                                            : MenuIcon(key);
}

//-----------------------------------------------------------------------------
// 菜单图标的登记与（重）应用。键以 ':' 开头 → qrc 资源路径（复用工具条图标，
// ToolboxIcon 会在渲染时按当前调色板重新上色）；否则 → 内联 glyph 键。
//-----------------------------------------------------------------------------
void MainControl::SetMenuIcon(QObject* obj, const char* key)
{
    if (obj == nullptr || key == nullptr || key[0] == '\0') return;
    m_menuIconKeys.append({obj, QByteArray(key)});
    ApplyOneMenuIcon(obj, QByteArray(key));
}

void MainControl::ApplyOneMenuIcon(QObject* obj, const QByteArray& key)
{
    const QIcon icon = key.startsWith(':') ? ToolboxIcon(QString::fromLatin1(key))
                                           : MenuIcon(QString::fromLatin1(key));
    if (auto* a = qobject_cast<QAction*>(obj)) a->setIcon(icon);
    else if (auto* m = qobject_cast<QMenu*>(obj)) m->setIcon(icon);
}

void MainControl::ApplyMenuIcons()
{
    for (const auto& it : m_menuIconKeys)
        ApplyOneMenuIcon(it.first, it.second);
}

// 主题切换 → 调色板广播：菜单墨线色跟着重取（与画布 MarkContentDirty 同时机）
void MainControl::changeEvent(QEvent* event)
{
    switch (event->type()) {
    case QEvent::ApplicationPaletteChange:
    case QEvent::PaletteChange:
    case QEvent::StyleChange:
    case QEvent::ThemeChange:
        ApplyMenuIcons();
        break;
    default:
        break;
    }
    QDialog::changeEvent(event);
}

//-----------------------------------------------------------------------------
// ST_CALL 可调用 POU 目录（见 maincontrols.h）。编辑器在 ST 源变更后注入；
// 对话框与菜单插入逻辑只读。
//-----------------------------------------------------------------------------
static QList<StCallPouInfo> _stCallCatalog;
static unsigned long long _stCallCatalogGen = 0;
static unsigned long long _stCallCatalogPins = 0;

// 只看布局/绘制会读的那几列（InsnBoxSpec → StCallPins）：POU 名 + 三组引脚名。
// params/doc/callable 只喂对话框，变了不必让布局作废。
static unsigned long long StCallPinsFingerprint(const QList<StCallPouInfo>& cat)
{
    unsigned long long h = 1469598103934665603ULL;
    auto mix = [&h](unsigned v) { h ^= v; h *= 1099511628211ULL; };
    auto mixStr = [&mix](const QString& s) {
        for(QChar c : s) mix((unsigned)c.unicode());
        mix(0xFFFFu);   // 分隔符：{"ab","c"} 与 {"a","bc"} 不能同值
    };
    for(const StCallPouInfo& i : cat) {
        mixStr(i.name);
        for(const QString& p : i.inputs)  mixStr(p);
        mix(0x1111u);
        for(const QString& p : i.outputs) mixStr(p);
        mix(0x2222u);
        for(const QString& p : i.inOuts)  mixStr(p);
        mix(0x3333u);
    }
    return h;
}

void EditorServices::SetStCallCatalog(const QList<StCallPouInfo>& cat) {
    _stCallCatalog = cat;
    const unsigned long long pins = StCallPinsFingerprint(cat);
    if(pins != _stCallCatalogPins) { _stCallCatalogPins = pins; ++_stCallCatalogGen; }
}
QList<StCallPouInfo> EditorServices::GetStCallCatalog() { return _stCallCatalog; }
unsigned long long EditorServices::StCallCatalogGen() { return _stCallCatalogGen; }
// 输入助手的跨 DLL 出口（见 maincontrols.h 同名声明的注释）
bool EditorServices::ShowInsertAssistant(const QList<StCallPouInfo>& cat,
                                         StCallPouInfo* out, QWidget* parent) {
    return Dialogs::ShowInsertAssistant(cat, out, parent) != FALSEQ;
}

// Operand-side input-assistant export (see maincontrols.h): same reason as the
// one above - the Dialogs class is not LD_EXPORT, so the editor side (the "..."
// button on an SFC transition condition) enters through here.
bool EditorServices::ShowOperandAssistant(const QVector<LdOperandCandidate>& entries,
                                          const QString& title, const QString& cur,
                                          QString* out, QWidget* parent) {
    return Dialogs::ShowOperandAssistant(entries, title, cur, out, parent) != FALSEQ;
}

// 带类型过滤的重载：编辑点知道期望类型时经 filter 预选"类型"下拉（见 LdOperandFilter）
bool EditorServices::ShowOperandAssistant(const QVector<LdOperandCandidate>& entries,
                                          const QString& title, const QString& cur,
                                          QString* out, QWidget* parent,
                                          const LdOperandFilter& filter) {
    return Dialogs::ShowOperandAssistant(entries, title, cur, out, parent, filter) != FALSEQ;
}

// 类型过滤规则（纯函数，见 maincontrols.h）：下拉条目 = 候选里出现过的类型，
// 去重（大小写不敏感）、保留原拼法、按大小写不敏感排序 —— 稳定可测。
QStringList EditorServices::OperandTypeChoices(const QVector<LdOperandCandidate>& entries)
{
    QStringList out;
    QSet<QString> seen;   // 小写键
    for(const LdOperandCandidate& e : entries) {
        if(e.type.isEmpty()) continue;
        const QString k = e.type.toLower();
        if(seen.contains(k)) continue;
        seen.insert(k);
        out << e.type;
    }
    out.sort(Qt::CaseInsensitive);
    return out;
}

int EditorServices::OperandTypeComboIndex(const QStringList& types, const QString& type)
{
    const QString want = type.trimmed();
    if(want.isEmpty()) return 0;
    for(int i = 0; i < types.size(); i++)
        if(types[i].compare(want, Qt::CaseInsensitive) == 0) return i + 1;
    return 0;   // 没命中 -> "全部类型"（见头文件注释：预选到空类型只会一开就空列表）
}

bool EditorServices::OperandMatchesType(const LdOperandCandidate& e, const QString& type)
{
    if(type.isEmpty()) return true;
    return e.type.compare(type, Qt::CaseInsensitive) == 0;
}

// 档位归属（纯函数，见 maincontrols.h）：局部/全局成组看 separateScopes，
// 关键字成组看 keywordGroup —— 两个开关各管一刀（对侧：关键字档恒独立）。
int EditorServices::OperandGroupOf(const LdOperandCandidate& e, bool separateScopes,
                                   bool keywordGroup)
{
    switch(e.local) {
    case 2:  return keywordGroup ? 2 : -1;          // 关键字 -> 档 2
    case 1:  return separateScopes ? 0 : -1;        // 局部变量 -> 档 0
    case 0:  return separateScopes ? 1 : -1;        // 全局变量 -> 档 1
    default: return -1;                             // -1 未知（纯名表）：平铺
    }
}

// 老签名（纯名表）：转成结构化候选（type/addr 空、local=-1 未知），
// 助手行为与"纯名形态"一致（不分组、地址列空白）。
bool EditorServices::ShowOperandAssistant(const QStringList& words,
                                          const QString& title, const QString& cur,
                                          QString* out, QWidget* parent) {
    QVector<LdOperandCandidate> entries;
    entries.reserve(words.size());
    for(const QString& w : words) {
        LdOperandCandidate e;
        e.name = w;
        entries.push_back(std::move(e));
    }
    return Dialogs::ShowOperandAssistant(entries, title, cur, out, parent) != FALSEQ;
}

//-----------------------------------------------------------------------------
// 插入运算框 EN/ENO 选择（工具箱复选框设置；Circuit::AddMath/AddCmp/AddMove 读取）
//-----------------------------------------------------------------------------
static bool _insertWithoutEn = false;
// "此元件不能去掉 EN/ENO" 提示的去重位：开关每打开一次只报一次。此前是
// circuit.cpp 里的进程级 static，报过一次之后再插多少只都悄无声息 ——
// 用户看到的就是"选了不带、画出来还是带"。改由开关自己复位。
static bool _noEnNoticeShown = false;
void EditorServices::SetInsertWithoutEn(bool on) {
    _insertWithoutEn = on;
    if(on) _noEnNoticeShown = false;
}
bool EditorServices::IsInsertWithoutEn() { return _insertWithoutEn; }
bool EditorServices::TakeNoEnNotice() {
    if(_noEnNoticeShown) return false;
    _noEnNoticeShown = true;
    return true;
}

//-----------------------------------------------------------------------------
// LD 编辑风格（CODESYS 式 / 经典）：只被绘制层读（draw.cpp 的占位符分支与
// 插入点刻线），模型层不感知；默认 CODESYS 式，编辑器按 EditorSettings 推送
//-----------------------------------------------------------------------------
static bool _ldCursorStyle = true;
void EditorServices::SetLdCursorStyle(bool codesys) { _ldCursorStyle = codesys; }
bool EditorServices::IsLdCursorStyle() { return _ldCursorStyle; }

//-----------------------------------------------------------------------------
// 双击/右键 ST_CALL 盒 -> 打开被调 POU 的源码（见 maincontrols.h 的说明）。
// 钩子没注册（独立跑 ldmicro，没有宿主）时一律返回 false，调用方退回参数
// 映射对话框 —— 行为与没有这条链路时完全一致。
//-----------------------------------------------------------------------------
static EditorServices::OpenPouSourceFn _openPouSourceFn = nullptr;
static void* _openPouSourceCtx = nullptr;
void EditorServices::SetOpenPouSourceHook(OpenPouSourceFn fn, void* ctx)
{
    _openPouSourceFn = fn;
    _openPouSourceCtx = ctx;
}
bool EditorServices::OpenPouSource(const QString& pou)
{
    return _openPouSourceFn != nullptr &&
           _openPouSourceFn(pou.toUtf8().constData(), _openPouSourceCtx) != 0;
}
static EditorServices::MonitorValueFn _monitorValueFn = nullptr;
static void* _monitorValueCtx = nullptr;
void EditorServices::SetMonitorValueHook(MonitorValueFn fn, void* ctx)
{
    _monitorValueFn = fn;
    _monitorValueCtx = ctx;
}
void EditorServices::MonitorValueDoubleClicked(const QString& name)
{
    if(_monitorValueFn != nullptr && !name.isEmpty())
        _monitorValueFn(name.toUtf8().constData(), _monitorValueCtx);
}
// 批BO：在线画布「单步到此」的宿主钩子。进程级一份（与上面两条钩子同形）：
// 落点属于"当前那一页"，宿主按活动页签去认 POU，不需要每页各注一个钩子。
static EditorServices::ElementStepToFn _elementStepToFn = nullptr;
static void* _elementStepToCtx = nullptr;
void EditorServices::SetElementStepToHook(ElementStepToFn fn, void* ctx)
{
    _elementStepToFn = fn;
    _elementStepToCtx = ctx;
}
bool EditorServices::HasElementStepToHook()
{
    return _elementStepToFn != nullptr;
}
void EditorServices::RequestElementStepTo(const QString& key)
{
    if(_elementStepToFn != nullptr && !key.isEmpty())
        _elementStepToFn(key.toUtf8().constData(), _elementStepToCtx);
}
static EditorServices::ElementOnlineActionFn _elementOnlineActionFn = nullptr;
static void* _elementOnlineActionCtx = nullptr;
void EditorServices::SetElementOnlineActionHook(ElementOnlineActionFn fn, void* ctx)
{
    _elementOnlineActionFn = fn;
    _elementOnlineActionCtx = ctx;
}
bool EditorServices::HasElementOnlineActionHook()
{
    return _elementOnlineActionFn != nullptr;
}
void EditorServices::RequestElementOnlineAction(const QString& varName, int action)
{
    if(_elementOnlineActionFn != nullptr && !varName.isEmpty())
        _elementOnlineActionFn(varName.toUtf8().constData(), action, _elementOnlineActionCtx);
}
// 批BR：断点集变更通知（宿主据此重算汇总表/重新下发设备断点）。进程级一份，与上面
// 三条钩子同形 —— 断点属于"当前那一页"，宿主按活动页签认 POU。
static EditorServices::BpChangedFn _bpChangedFn = nullptr;
static void* _bpChangedCtx = nullptr;
void EditorServices::SetBreakpointChangedHook(BpChangedFn fn, void* ctx)
{
    _bpChangedFn = fn;
    _bpChangedCtx = ctx;
}
void EditorServices::NotifyBreakpointsChanged()
{
    if(_bpChangedFn != nullptr) _bpChangedFn(_bpChangedCtx);
}
static EditorServices::ClipboardSyncFn _clipPushFn = nullptr;
static EditorServices::ClipboardHasFn  _clipHasFn  = nullptr;
static EditorServices::ClipboardPullFn _clipPullFn = nullptr;
static void* _clipCtx = nullptr;
void EditorServices::SetClipboardHooks(ClipboardSyncFn pushFn, ClipboardHasFn hasFn,
                                       ClipboardPullFn pullFn, void* ctx)
{
    _clipPushFn = pushFn;
    _clipHasFn  = hasFn;
    _clipPullFn = pullFn;
    _clipCtx    = ctx;
}
void EditorServices::PushClipboard(MainControl* mc)
{
    if(_clipPushFn != nullptr && mc != nullptr) _clipPushFn(mc, _clipCtx);
}
bool EditorServices::HasExternalClipboard()
{
    return _clipHasFn != nullptr && _clipHasFn(_clipCtx);
}
bool EditorServices::PullClipboard(MainControl* mc)
{
    return _clipPullFn != nullptr && mc != nullptr && _clipPullFn(mc, _clipCtx);
}
static EditorServices::ElementSymbolActionFn _elementSymbolActionFn = nullptr;
static void* _elementSymbolActionCtx = nullptr;
void EditorServices::SetElementSymbolActionHook(ElementSymbolActionFn fn, void* ctx)
{
    _elementSymbolActionFn  = fn;
    _elementSymbolActionCtx = ctx;
}
bool EditorServices::HasElementSymbolActionHook()
{
    return _elementSymbolActionFn != nullptr;
}
void EditorServices::RequestElementSymbolAction(const QString& name, int action)
{
    if(_elementSymbolActionFn != nullptr && !name.isEmpty())
        _elementSymbolActionFn(name.toUtf8().constData(), action, _elementSymbolActionCtx);
}
//-----------------------------------------------------------------------------
// Create the top-level menu bar for the main window. Mostly static, but we
// create the "select processor" menu from the list in mcutable.h dynamically.
//-----------------------------------------------------------------------------
MenuPtr MainControl::MakeMainWindowMenus(void)
{
    MenuPtr  TimersMenu = new QMenu(QObject::tr("&Timers"),this);
    MenuPtr  CountersMenu = new QMenu(QObject::tr("C&ounters"),this);
    MenuPtr  ComparisonMenu = new QMenu(QObject::tr("Com&parison Operators"),this);
    
    ArithmeticMenu = new QMenu(QObject::tr("A&rithmetic Operators"),this);
    //int i;
    // Creating various menus
    FileMenu        = new QMenu(QObject::tr("&File"), this);
    EditMenu        = new QMenu(QObject::tr("&Edit"), this);
    InstructionMenu = new QMenu(QObject::tr("&Instructions"), this);
    SimulateMenu    = new QMenu(QObject::tr("&Simulate"), this);
    UiPort::SetMenuBackgroundBlur(ArithmeticMenu);
    UiPort::SetMenuBackgroundBlur(FileMenu);
    UiPort::SetMenuBackgroundBlur(InstructionMenu);
    UiPort::SetMenuBackgroundBlur(EditMenu);
    UiPort::SetMenuBackgroundBlur(SimulateMenu);
    UiPort::SetMenuBackgroundBlur(TimersMenu);
    UiPort::SetMenuBackgroundBlur(CountersMenu);
    UiPort::SetMenuBackgroundBlur(ComparisonMenu);
    // Creating labels for File Menu
    NewMenu = new QAction(QObject::tr("&New"), this);
    NewMenu->setShortcuts(QKeySequence::New);
    OpenMenu = new QAction(QObject::tr("&Open"), this);
    OpenMenu->setShortcuts(QKeySequence::Open);
    SaveMenu = new QAction(QObject::tr("&Save"), this);
    SaveMenu->setShortcuts(QKeySequence::Save);
    SaveAsMenu = new QAction(QObject::tr("&Save As"), this);
    SaveAsMenu->setShortcuts(QKeySequence::SaveAs);
    ExitMenu = new QAction(QObject::tr("&Exit"), this);

    // Appending menu items (labels) to File menu and adding separators
    FileMenu->addAction(NewMenu);
    FileMenu->addAction(OpenMenu);
    FileMenu->addAction(SaveMenu);
    FileMenu->addAction(SaveAsMenu);
    FileMenu->addSeparator();
    //FileMenu->addAction(ExportMenu);
    FileMenu->addSeparator();
    FileMenu->addAction(ExitMenu);

    // Creating labels for Edit Menu
    UndoMenu = new QAction(QObject::tr("&Undo"), this);
    UndoMenu->setShortcuts(QKeySequence::Undo);
    RedoMenu = new QAction(QObject::tr("&Redo"), this);
    // Ctrl+Y 与 Ctrl+Shift+Z 都绑：QKeySequence::Redo 在 Windows 上解析为 Ctrl+Y，
    // 但部分键盘布局/平台习惯下 Ctrl+Shift+Z 才是 redo 的实际按键 —— 只给单序列
    // 会让后者无响应。
    RedoMenu->setShortcuts({QKeySequence(Qt::CTRL | Qt::Key_Y),
                            QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Z)});
    InsertRungBeforeMenu = new QAction(QObject::tr("&Insert Rung Before"), this);
    InsertRungBeforeMenu->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_6));
    InsertRungAfterMenu = new QAction(QObject::tr("&Insert Rung After"), this);
    InsertRungAfterMenu->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_V));
    // Shift+方向 归"扩展选择"（CODESYS OnKeyDown/MoveToCell 口径），梯级上/下移
    // 因此让到 Ctrl+Shift+↑/↓（见 DrawWidget::keyPressEvent 的分支）。
    PushRungUpMenu = new QAction(QObject::tr("&Move Selected Rung Up"), this);
    PushRungUpMenu->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Up));
    PushRungDownMenu = new QAction(QObject::tr("&Move Selected Rung Down"), this);
    PushRungDownMenu->setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Down));
    DeleteElementMenu = new QAction(QObject::tr("&Delete Selected Element"), this);
    DeleteElementMenu->setShortcut(QKeySequence(Qt::Key_Delete));
    DeleteRungMenu = new QAction(QObject::tr("&Delete Rung"), this);
    DeleteRungMenu->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_Delete));

    CopyElementMenu = new QAction(QObject::tr("&Copy Element"), this);
    CopyElementMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_C));
    MoveElementMenu = new QAction(QObject::tr("&Move Element"), this);
    MoveElementMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_X));
    PasteElementMenu = new QAction(QObject::tr("&Paste Element"), this);
    PasteElementMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_V));

    CopyRungMenu = new QAction(QObject::tr("&Copy Rung"), this);
    MoveRungMenu = new QAction(QObject::tr("&Move Rung"), this);
    PasteRungMenu = new QAction(QObject::tr("&Paste Rung"), this);
    AddToParentMenu = new QAction(QObject::tr("&Add To Parent"), this);
    AddToParentMenu->setCheckable(true);
    // Appending menu items to Edit menu and adding separators
    EditMenu->addAction(UndoMenu);
    EditMenu->addAction(RedoMenu);
    EditMenu->addSeparator();
    EditMenu->addAction(InsertRungBeforeMenu);
    EditMenu->addAction(InsertRungAfterMenu);
    EditMenu->addAction(PushRungUpMenu);
    EditMenu->addAction(PushRungDownMenu);
    EditMenu->addSeparator();
    EditMenu->addAction(DeleteElementMenu);
    EditMenu->addAction(DeleteRungMenu);
    EditMenu->addAction(CopyElementMenu);
    EditMenu->addAction(CopyRungMenu);
    EditMenu->addAction(MoveElementMenu);
    EditMenu->addAction(MoveRungMenu);
    EditMenu->addAction(PasteElementMenu);
    EditMenu->addAction(PasteRungMenu);
    EditMenu->addAction(AddToParentMenu);
    InsertCommentMenu = new QAction(QObject::tr("&Insert Comment"), this);
    InsertCommentMenu->setShortcut(QKeySequence(Qt::Key_Semicolon));
    InsertContactsMenu = new QAction(QObject::tr("&Insert Contacts"), this);
    InsertContactsMenu->setShortcut(QKeySequence(Qt::Key_C));
    InsertOsrMenu = new QAction(QObject::tr("&Insert OSR (One Shot Rising)"), this);
    InsertOsrMenu->setShortcut(QKeySequence(Qt::Key_Slash));
    InsertOsfMenu = new QAction(QObject::tr("&Insert OSF (One Shot Falling)"), this);
    InsertOsfMenu->setShortcut(QKeySequence(Qt::Key_Backslash));
    InsertTonMenu = new QAction(QObject::tr("&Insert TON (Delayed Turn On)"), this);
    InsertTonMenu->setShortcut(QKeySequence(Qt::Key_O));
    InsertTofMenu = new QAction(QObject::tr("&Insert TOF (Delayed Turn Off)"), this);
    InsertTofMenu->setShortcut(QKeySequence(Qt::Key_F));
    InsertRtoMenu = new QAction(QObject::tr("&Insert RTO (Retentive Delayed Turn On)"),
        this);
    InsertRtoMenu->setShortcut(QKeySequence(Qt::Key_T));
    InsertCtuMenu = new QAction(QObject::tr("&Insert CTU (Count Up)"), this);
    InsertCtuMenu->setShortcut(QKeySequence(Qt::Key_U));
    InsertCtdMenu = new QAction(QObject::tr("&Insert CTD (Count Down)"), this);
    InsertCtdMenu->setShortcut(QKeySequence(Qt::Key_I));
    InsertCtcMenu = new QAction(QObject::tr("&Insert CTC (Count Circular)"), this);
    InsertCtcMenu->setShortcut(QKeySequence(Qt::Key_J));
    InsertEquMenu = new QAction(QObject::tr("&Insert EQU (Compare for Equals)"), this);
    InsertEquMenu->setShortcut(QKeySequence(Qt::Key_Equal));
    InsertNeqMenu = new QAction(QObject::tr("&Insert NEQ (Compare for Not Equals)"),
        this);
    InsertGrtMenu = new QAction(QObject::tr("&Insert GRT (Compare for Greater Than)"),
        this);
    InsertGrtMenu->setShortcut(QKeySequence(Qt::Key_Greater));
    InsertGeqMenu = new QAction(
        QObject::tr("&Insert GEQ (Compare for Greater Than or Equal)"), this);
    InsertGeqMenu->setShortcut(QKeySequence(Qt::Key_Period));
    InsertLesMenu = new QAction(
        QObject::tr("&Insert LES (Compare for Less Than)"), this);
    InsertLesMenu->setShortcut(QKeySequence(Qt::Key_Less));
    InsertLeqMenu = new QAction(
        QObject::tr("&Insert LEQ (Compare for Less Than or Equal)"), this);
    InsertLeqMenu->setShortcut(QKeySequence(Qt::Key_Comma));
    InsertRangeMenu = new QAction(
        QObject::tr("&Insert RANGE(Compare for in range)"), this);
    InsertRangeMenu->setShortcut(QKeySequence(Qt::Key_K));
    InsertCoilMenu = new QAction(QObject::tr("&Insert Coil"), this);
    InsertCoilMenu->setShortcut(QKeySequence(Qt::Key_L));
    InsertResMenu = new QAction(QObject::tr("&Insert RES (Counter/RTO Reset)"), this);
    InsertRsMenu = new QAction(QObject::tr("Insert &RS (Set/Reset Flip-flop)"), this);
    InsertResMenu->setShortcut(QKeySequence(Qt::Key_E));
    InsertMovMenu = new QAction(QObject::tr("&Insert MOV (Move)"), this);
    InsertMovMenu->setShortcut(QKeySequence(Qt::Key_M));
    InsertConvMenu = new QAction(QObject::tr("Insert &CONV (Type Conversion)"), this);
    InsertConvMenu->setShortcut(QKeySequence(Qt::Key_Y));
    InsertAddMenu = new QAction(QObject::tr("&Insert ADD (64-bit Integer Add)"), this);
    InsertAddMenu->setShortcut(QKeySequence(Qt::Key_Plus));
    InsertSubMenu = new QAction(
        QObject::tr("&Insert SUB (64-bit Integer Subtract)"), this);
    InsertSubMenu->setShortcut(QKeySequence(Qt::Key_Minus));
    InsertMulMenu = new QAction(
        QObject::tr("&Insert MUL (64-bit Integer Multiply)"), this);
    InsertMulMenu->setShortcut(QKeySequence(Qt::Key_Asterisk));
    InsertDivMenu = new QAction(
        QObject::tr("&Insert DIV (64-bit Integer Division)"), this);
    InsertDivMenu->setShortcut(QKeySequence(Qt::Key_D));
    InsertAndMenu = new QAction(QObject::tr("&Insert AND (64-bit Integer And)"), this);
    InsertAndMenu->setShortcut(QKeySequence(Qt::Key_Ampersand));
    InsertOrMenu = new QAction(
        QObject::tr("&Insert OR (64-bit Integer OR)"), this);
    InsertOrMenu->setShortcut(QKeySequence(Qt::Key_Bar));
    InsertXorMenu = new QAction(
        QObject::tr("&Insert XOR (64-bit Integer XOR)"), this);
    InsertXorMenu->setShortcut(QKeySequence(Qt::Key_AsciiCircum));
    InsertNotMenu = new QAction(
        QObject::tr("&Insert NOT (64-bit Integer NOT)"), this);
    InsertNotMenu->setShortcut(QKeySequence(Qt::Key_Exclam));
    InsertModMenu = new QAction(
        QObject::tr("&Insert MOD (64-bit Integer Module)"), this);
    InsertModMenu->setShortcut(QKeySequence(Qt::Key_Percent));
    InsertNegMenu = new QAction(
        QObject::tr("&Insert NEG (64-bit Integer Negated)"), this);
    InsertNegMenu->setShortcut(QKeySequence(Qt::Key_AsciiTilde));
    InsertShlMenu = new QAction(
        QObject::tr("&Insert SHL (64-bit Integer SHL)"), this);
    InsertShrMenu = new QAction(
        QObject::tr("&Insert SHR (64-bit Integer SHR)"), this);
    InsertRolMenu = new QAction(
        QObject::tr("&Insert ROL (64-bit Integer ROL)"), this);
    InsertRorMenu = new QAction(
        QObject::tr("&Insert ROR (64-bit Integer ROR)"), this);
    InsertShiftRegMenu = new QAction(QObject::tr("&Insert Shift Register"), this);
    InsertLutMenu = new QAction(QObject::tr("&Insert Look-Up Table"), this);
    InsertServoMoveMenu = new QAction(QObject::tr("&Insert SERVO_MOVE (Move Axis)"), this);
    InsertServoHomeMenu = new QAction(QObject::tr("&Insert SERVO_HOME (Home Axis)"), this);
    InsertServoEnableMenu = new QAction(QObject::tr("&Insert SERVO_ENABLE (Enable Axis)"), this);
    InsertServoJogMenu = new QAction(QObject::tr("&Insert SERVO_JOG (Jog Axis)"), this);
    InsertServoStopMenu = new QAction(QObject::tr("&Insert SERVO_STOP (Stop Axis)"), this);
    InsertStCallMenu = new QAction(QObject::tr("&Insert ST_CALL (Call FB/Function)"), this);
    StCallAddInputMenu = new QAction(QObject::tr("Add &Input Contact to Box (add input branch)"), this);
    StCallAddInputMenu->setShortcut(QKeySequence(Qt::Key_B));
    ServoMenu = new QMenu(QObject::tr("&Motion (Servo)"), this);
    MakeNormalMenu = new QAction(QObject::tr("&Make Normal"), this);
    MakeNormalMenu->setShortcut(QKeySequence(Qt::Key_A));
    NegateMenu = new QAction(QObject::tr("&Make Negated"), this);
    NegateMenu->setShortcut(QKeySequence(Qt::Key_N));
    MakeRisingMenu = new QAction(QObject::tr("&Make Rising"), this);
    MakeRisingMenu->setShortcut(QKeySequence(Qt::Key_P));
    MakeFallingMenu = new QAction(QObject::tr("&Make Falling"), this);
    MakeFallingMenu->setShortcut(QKeySequence(Qt::Key_G));
    MakeSetOnlyMenu = new QAction(QObject::tr("&Make Set-Only"), this);
    MakeSetOnlyMenu->setShortcut(QKeySequence(Qt::Key_S));
    MakeResetOnlyMenu = new QAction(QObject::tr("&Make Reset-Only"), this);
    MakeResetOnlyMenu->setShortcut(QKeySequence(Qt::Key_R));

    // Appending menu items to Instruction menu and adding separators
    InstructionMenu->addAction(InsertCommentMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(InsertContactsMenu);
    InstructionMenu->addAction(InsertCoilMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(InsertOsrMenu);
    InstructionMenu->addAction(InsertOsfMenu);
    InstructionMenu->addSeparator();

    TimersMenu->addAction(InsertTonMenu);
    TimersMenu->addAction(InsertTofMenu);
    TimersMenu->addAction(InsertRtoMenu);
    InstructionMenu->addMenu(TimersMenu);
    InstructionMenu->addAction(InsertResMenu);
    InstructionMenu->addAction(InsertRsMenu);
    InstructionMenu->addSeparator();

    CountersMenu->addAction(InsertCtuMenu);
    CountersMenu->addAction(InsertCtdMenu);
    CountersMenu->addAction(InsertCtcMenu);
    InstructionMenu->addMenu(CountersMenu);
    InstructionMenu->addSeparator();
    ComparisonMenu->addAction(InsertEquMenu);
    ComparisonMenu->addAction(InsertNeqMenu);
    ComparisonMenu->addAction(InsertGrtMenu);
    ComparisonMenu->addAction(InsertGeqMenu);
    ComparisonMenu->addAction(InsertLesMenu);
    ComparisonMenu->addAction(InsertLeqMenu);
    ComparisonMenu->addAction(InsertRangeMenu);
    InstructionMenu->addMenu(ComparisonMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(InsertMovMenu);
    InstructionMenu->addAction(InsertConvMenu);
    ArithmeticMenu->addAction(InsertAddMenu);
    ArithmeticMenu->addAction(InsertSubMenu);
    ArithmeticMenu->addAction(InsertMulMenu);
    ArithmeticMenu->addAction(InsertDivMenu);
    ArithmeticMenu->addAction(InsertAndMenu);
    ArithmeticMenu->addAction(InsertOrMenu);
    ArithmeticMenu->addAction(InsertXorMenu);
    ArithmeticMenu->addAction(InsertNotMenu);
    ArithmeticMenu->addAction(InsertNegMenu);
    ArithmeticMenu->addAction(InsertModMenu);
    ArithmeticMenu->addAction(InsertShlMenu);
    ArithmeticMenu->addAction(InsertShrMenu);
    ArithmeticMenu->addAction(InsertRolMenu);
    ArithmeticMenu->addAction(InsertRorMenu);

    InstructionMenu->addMenu(ArithmeticMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(InsertShiftRegMenu);
    InstructionMenu->addAction(InsertLutMenu);
    InstructionMenu->addSeparator();
    ServoMenu->addAction(InsertServoMoveMenu);
    ServoMenu->addAction(InsertServoHomeMenu);
    ServoMenu->addAction(InsertServoEnableMenu);
    ServoMenu->addAction(InsertServoJogMenu);
    ServoMenu->addAction(InsertServoStopMenu);
    InstructionMenu->addMenu(ServoMenu);
    InstructionMenu->addAction(InsertStCallMenu);
    InstructionMenu->addAction(StCallAddInputMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(MakeNormalMenu);
    InstructionMenu->addAction(NegateMenu);
    InstructionMenu->addAction(MakeRisingMenu);
    InstructionMenu->addAction(MakeFallingMenu);
    InstructionMenu->addAction(MakeSetOnlyMenu);
    InstructionMenu->addAction(MakeResetOnlyMenu);
    // Creating labels for Simulation Menu
    SimulationModeMenu = new QAction(QObject::tr("&Simulation Mode"), this);
    SimulationModeMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_M));
    StartSimulationMenu = new QAction(QObject::tr("&Start Real-Time Simulation"), this);
    StartSimulationMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_R));
    StopSimulationMenu = new QAction(QObject::tr("&Halt Simulation"), this);
    StopSimulationMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_H));
    SingleCycleMenu = new QAction(QObject::tr("&Single Cycle"), this);
    SingleCycleMenu->setShortcut(QKeySequence(Qt::Key_Space));
    // Appending menu items to Simulate menu and adding separators
    SimulateMenu->addAction(SimulationModeMenu);
    SimulateMenu->addAction(StartSimulationMenu);
    SimulateMenu->addAction(StopSimulationMenu);
    SimulateMenu->addAction(SingleCycleMenu);
    SimulateMenu->addSeparator();

    // Appending the menu item to the menu bar
    MainMenu->addMenu(FileMenu);
    BuildLdFbdMenu();
    MainMenu->addMenu(EditMenu);
    MainMenu->addMenu(InstructionMenu);
    MainMenu->addMenu(SimulateMenu);

    // ---- 菜单图标（LD 元素类复用工具条 qrc 图标，其余用内联 glyph）。
    // 顶层菜单标题（File/Edit/…）不给图标：内嵌模式整条菜单栏隐藏，独立
    // 运行时顶层标题挂图标反而突兀；内层子菜单与条目统一挂。----
    SetMenuIcon(NewMenu, "m_new");
    SetMenuIcon(OpenMenu, "m_open");
    SetMenuIcon(SaveMenu, "m_save");
    SetMenuIcon(SaveAsMenu, "m_saveas");
    SetMenuIcon(ExitMenu, "m_exit");
    SetMenuIcon(UndoMenu, "m_undo");
    SetMenuIcon(RedoMenu, "m_redo");
    SetMenuIcon(InsertRungBeforeMenu, "m_ins_net");
    SetMenuIcon(InsertRungAfterMenu, "m_ins_net_b");
    SetMenuIcon(PushRungUpMenu, "m_rung_up");
    SetMenuIcon(PushRungDownMenu, "m_rung_dn");
    SetMenuIcon(DeleteElementMenu, "m_del_el");
    SetMenuIcon(DeleteRungMenu, "m_del_rung");
    SetMenuIcon(CopyElementMenu, "m_copy");
    SetMenuIcon(CopyRungMenu, "m_copy");
    SetMenuIcon(MoveElementMenu, "m_move");
    SetMenuIcon(MoveRungMenu, "m_move");
    SetMenuIcon(PasteElementMenu, "m_paste");
    SetMenuIcon(PasteRungMenu, "m_paste");
    SetMenuIcon(AddToParentMenu, "m_add_parent");
    SetMenuIcon(InsertCommentMenu, "m_comment");
    SetMenuIcon(InsertContactsMenu, "m_contact");
    SetMenuIcon(InsertCoilMenu, "m_coil");
    SetMenuIcon(InsertOsrMenu, "m_osr");
    SetMenuIcon(InsertOsfMenu, "m_osf");
    SetMenuIcon(TimersMenu, "m_timer");
    SetMenuIcon(InsertTonMenu, "m_ton");
    SetMenuIcon(InsertTofMenu, "m_tof");
    SetMenuIcon(InsertRtoMenu, "m_rto");
    SetMenuIcon(InsertResMenu, "m_res");
    SetMenuIcon(InsertRsMenu, "m_rs");
    SetMenuIcon(CountersMenu, "m_counter");
    SetMenuIcon(InsertCtuMenu, "m_ctu");
    SetMenuIcon(InsertCtdMenu, "m_ctd");
    SetMenuIcon(InsertCtcMenu, "m_ctc");
    SetMenuIcon(ComparisonMenu, "m_cmp");
    SetMenuIcon(InsertEquMenu, "m_eq");
    SetMenuIcon(InsertNeqMenu, "m_neq");
    SetMenuIcon(InsertGrtMenu, "m_grt");
    SetMenuIcon(InsertGeqMenu, "m_geq");
    SetMenuIcon(InsertLesMenu, "m_les");
    SetMenuIcon(InsertLeqMenu, "m_leq");
    SetMenuIcon(InsertRangeMenu, "m_range");
    SetMenuIcon(InsertMovMenu, "m_mov");
    SetMenuIcon(ArithmeticMenu, "m_add");
    SetMenuIcon(InsertAddMenu, "m_add");
    SetMenuIcon(InsertSubMenu, "m_sub");
    SetMenuIcon(InsertMulMenu, "m_mul");
    SetMenuIcon(InsertDivMenu, "m_div");
    SetMenuIcon(InsertAndMenu, "m_and");
    SetMenuIcon(InsertOrMenu, "m_or");
    SetMenuIcon(InsertXorMenu, "m_xor");
    SetMenuIcon(InsertNotMenu, "m_not");
    SetMenuIcon(InsertNegMenu, "m_neg");
    SetMenuIcon(InsertModMenu, "m_mod");
    SetMenuIcon(InsertShlMenu, "m_shl");
    SetMenuIcon(InsertShrMenu, "m_shr");
    SetMenuIcon(InsertRolMenu, "m_rol");
    SetMenuIcon(InsertRorMenu, "m_ror");
    SetMenuIcon(InsertShiftRegMenu, "m_shiftreg");
    SetMenuIcon(InsertLutMenu, "m_lut");
    SetMenuIcon(ServoMenu, "m_sv_move");
    SetMenuIcon(InsertServoMoveMenu, "m_sv_move");
    SetMenuIcon(InsertServoHomeMenu, "m_sv_home");
    SetMenuIcon(InsertServoEnableMenu, "m_sv_en");
    SetMenuIcon(InsertServoJogMenu, "m_sv_jog");
    SetMenuIcon(InsertServoStopMenu, "m_sv_stop");
    SetMenuIcon(InsertStCallMenu, "m_stcall");
    SetMenuIcon(StCallAddInputMenu, "m_box_in");
    SetMenuIcon(MakeNormalMenu, "m_contact");
    SetMenuIcon(NegateMenu, "m_contact_n");
    SetMenuIcon(MakeRisingMenu, "m_edge_up");
    SetMenuIcon(MakeFallingMenu, "m_edge_dn");
    SetMenuIcon(MakeSetOnlyMenu, "m_coil_s");
    SetMenuIcon(MakeResetOnlyMenu, "m_coil_r");
    SetMenuIcon(SimulationModeMenu, "m_sim_mode");
    SetMenuIcon(StartSimulationMenu, "m_sim_start");
    SetMenuIcon(StopSimulationMenu, "m_sim_stop");
    SetMenuIcon(SingleCycleMenu, "m_sim_cycle");
    return FileMenu;
}

//-----------------------------------------------------------------------------
// CODESYS 的 "LD/FBD" 菜单：条目与顺序照抄截图，快捷键照抄 CODESYS。
// 四类例外：
//   * 引擎里没有对应概念（标签/跳转/返回/分支起点/并行运算块/执行块/输出连接）
//     的条目摆灰，并在 tooltip 里说明原因，不摆假命令；
//   * 与 File/Edit/Simulate 已有 Ctrl 键冲突的（Ctrl+O 打开、Ctrl+N 新建、
//     Ctrl+R 启动仿真、Ctrl+M 仿真模式），只留菜单项不设快捷键；
//   * 命令一律走 ProcessMenu，与工具栏/右键菜单同一落地函数。
//-----------------------------------------------------------------------------
void MainControl::BuildLdFbdMenu()
{
    LdFbdMenu = new QMenu(QObject::tr("&LD/FBD"), this);

    // 有对应命令的：接 ProcessMenu（与工具栏/右键菜单同一落地路径）。
    // icon：qrc 路径（复用工具条 LD 元素图标）或内联 glyph 键（见文件顶部说明）
    const auto ok = [this](const QString& t, int code, const QKeySequence& k,
                           const char* icon = nullptr) {
        QAction* a = LdFbdMenu->addAction(t);
        if(!k.isEmpty()) a->setShortcut(k);
        SetMenuIcon(a, icon);
        connect(a, &QAction::triggered, this, [this, code] { ProcessMenu(code); });
    };
    // 引擎里没有对应概念的：照 CODESYS 摆出来但置灰，tooltip 说清为什么
    const auto no = [this](const QString& t, const QString& why,
                           const QKeySequence& k = QKeySequence(),
                           const char* icon = nullptr) {
        QAction* a = LdFbdMenu->addAction(t);
        if(!k.isEmpty()) a->setShortcut(k);   // 置灰项的快捷键不会生效，纯展示
        a->setEnabled(false);
        a->setToolTip(why);
        SetMenuIcon(a, icon);
    };
    const QKeySequence N;                    // 与既有命令抢键的项：不给快捷键
    const auto sub = [this](const QString& t, const char* icon = nullptr) {
        QMenu* m = LdFbdMenu->addMenu(t);
        SetMenuIcon(m, icon);
        return m;
    };
    const auto subOk = [this](QMenu* m, const QString& t, int code,
                              const QKeySequence& k,
                              const char* icon = nullptr) {
        QAction* a = m->addAction(t);
        if(!k.isEmpty()) a->setShortcut(k);
        SetMenuIcon(a, icon);
        connect(a, &QAction::triggered, this, [this, code] { ProcessMenu(code); });
    };

    ok(QObject::tr("Insert Network"), MNU_INSERT_RUNG_BEFORE, QKeySequence(QStringLiteral("Ctrl+I")), "m_ins_net");
    ok(QObject::tr("Insert Network Below"), MNU_INSERT_RUNG_AFTER, QKeySequence(QStringLiteral("Ctrl+T")), "m_ins_net_b");
    // CODESYS 的 Ctrl+O 已被"打开工程"占用；改用与 ST/IL 统一的 Ctrl+/
    ok(QObject::tr("Toggle Network Comment"), MNU_RUNG_TOGGLE_COMMENT, QKeySequence(QStringLiteral("Ctrl+/")), "m_tgl_comment");
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Insert Box Operation"), MNU_INSERT_BOX, QKeySequence(QStringLiteral("Ctrl+B")), "m_ins_box");
    ok(QObject::tr("Insert Empty Box Operation"), MNU_INSERT_EMPTY_BOX, QKeySequence(QStringLiteral("Ctrl+Shift+B")), "m_ins_box_e");
    ok(QObject::tr("Insert Box Operation with EN/ENO"), MNU_INSERT_BOX_ENENO, QKeySequence(QStringLiteral("Ctrl+Shift+E")), "m_ins_box_en");
    no(QObject::tr("Insert Empty Box Operation with EN/ENO"),
       QObject::tr("空运算块 + EN/ENO 就是“插入运算块”(Ctrl+B) 本身，不另立条目"), N, "m_ins_box_en");
    no(QObject::tr("Insert Parallel Box Below"),
       QObject::tr("并联支路用“插入分支/并联触点”"), QKeySequence(QStringLiteral("Ctrl+Shift+N")), "m_par_box");
    no(QObject::tr("Insert Parallel EnEn Box Below"),
       QObject::tr("同上"), N, "m_par_box");
    // 批BP：执行块的盒内 ST 已接上编译 —— 产码发描述 Op，宿主在**存盘前**就把它铺开
    // （BuildPou 与 recompileLdIr 共用同一个展开入口；设备侧只吃存盘的 pou.ir.ops，
    // 装载期不重编，所以展开必须落在存盘那一份上）。放回可用，快捷键沿用预留的 Ctrl+Shift+X。
    ok(QObject::tr("Insert Execution Box"), MNU_INSERT_EXEC_BOX,
       QKeySequence(QStringLiteral("Ctrl+Shift+X")), "m_exec_box");
    ok(QObject::tr("Add Input"), MNU_ST_CALL_ADD_INPUT, QKeySequence(QStringLiteral("Ctrl+Q")), "m_box_in");
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Insert Coil"), MNU_INSERT_COIL, QKeySequence(QStringLiteral("Ctrl+Shift+A")), "m_coil");
    ok(QObject::tr("Insert Set Coil"), MNU_INSERT_COIL_S, QKeySequence(QStringLiteral("Ctrl+Shift+S")), "m_coil_s");
    // CODESYS 的 Ctrl+R 已被"启动仿真"占用，这里用 Ctrl+Shift+R
    ok(QObject::tr("Insert Reset Coil"), MNU_INSERT_COIL_R, QKeySequence(QStringLiteral("Ctrl+Shift+R")), "m_coil_r");
    ok(QObject::tr("Insert Jump"), MNU_INSERT_JMP, QKeySequence(QStringLiteral("Ctrl+L")), "m_jump");
    ok(QObject::tr("Insert Label"), MNU_INSERT_LBL, N, "m_label");
    ok(QObject::tr("Insert Return"), MNU_INSERT_RET, QKeySequence(QStringLiteral("Ctrl+Shift+Y")), "m_ret");
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Insert Contact"), MNU_INSERT_CONTACTS, QKeySequence(QStringLiteral("Ctrl+K")), "m_contact");
    ok(QObject::tr("Insert Negated Contact"), MNU_INSERT_CONTACTS_N, QKeySequence(QStringLiteral("Ctrl+Shift+W")), "m_contact_n");
    // CODESYS 的 Ctrl+R 已被"启动仿真"占用；与上方并联 Ctrl+P 成对用 Ctrl+Shift+P
    ok(QObject::tr("Insert Parallel Contact Below"), MNU_INSERT_PARALLEL_CONTACT_DOWN, QKeySequence(QStringLiteral("Ctrl+Shift+P")), "m_par_below");
    ok(QObject::tr("Insert Parallel Contact Above"), MNU_INSERT_PARALLEL_CONTACT_UP, QKeySequence(QStringLiteral("Ctrl+P")), "m_par_above");
    LdFbdMenu->addSeparator();

    // CODESYS 的 Ctrl+N 已被"新建工程"占用；改用不冲突的 Alt+N
    ok(QObject::tr("Negate"), MNU_NEGATE, QKeySequence(QStringLiteral("Alt+N")), "m_contact_n");
    {
        QMenu* m = sub(QObject::tr("Edge Detection"), "m_osr");
        m->setToolTipsVisible(true);
        subOk(m, QObject::tr("Rising Edge"), MNU_MAKE_RISING, QKeySequence(QStringLiteral("Ctrl+E")), "m_edge_up");
        subOk(m, QObject::tr("Falling Edge"), MNU_MAKE_FALLING, N, "m_edge_dn");
        subOk(m, QObject::tr("No Edge Detection"), MNU_MAKE_NORMAL, N, "m_contact");
    }
    {
        QMenu* m = sub(QObject::tr("Set/Reset"), "m_rs");
        subOk(m, QObject::tr("Set Only"), MNU_MAKE_SET_ONLY, N, "m_coil_s");
        subOk(m, QObject::tr("Reset Only"), MNU_MAKE_RESET_ONLY, N, "m_coil_r");
        subOk(m, QObject::tr("Normal"), MNU_MAKE_NORMAL, N, "m_coil");
    }
    ok(QObject::tr("Set Output Connection"), MNU_SET_OUTPUT_CONN, QKeySequence(QStringLiteral("Ctrl+W")), "m_box_in");
    ok(QObject::tr("Insert Branch"), MNU_INSERT_BRANCH, QKeySequence(QStringLiteral("Ctrl+Shift+V")), "m_branch");
    ok(QObject::tr("Insert Branch Above"), MNU_INSERT_BRANCH_ABOVE, QKeySequence(QStringLiteral("Ctrl+Shift+M")), "m_branch_a");
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Update Parameters"), MNU_UPDATE_STCALL_PARAMS, QKeySequence(QStringLiteral("Ctrl+U")), "m_upd_par");
    ok(QObject::tr("Delete Unused FB Parameters"), MNU_PRUNE_STCALL_PARAMS, QKeySequence(QStringLiteral("Ctrl+Del")), "m_prune_par");
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Go To..."), MNU_RUNG_GOTO, QKeySequence(QStringLiteral("Ctrl+Shift+G")), "m_goto");
    ok(QObject::tr("Edit Operand Comment"), MNU_EDIT_OPERAND_COMMENT, QKeySequence(QStringLiteral("Ctrl+J")), "m_ed_comment");
    ok(QObject::tr("Edit Network Title"), MNU_RUNG_EDIT_TITLE, QKeySequence(QStringLiteral("Ctrl+Shift+T")), "m_ed_title");
    ok(QObject::tr("Edit Network Comment"), MNU_RUNG_EDIT_COMMENT, QKeySequence(QStringLiteral("Ctrl+Shift+C")), "m_ed_comment");
    no(QObject::tr("Set Branch Start"),
       QObject::tr("支路起点由拉线决定，无独立命令"), QKeySequence(QStringLiteral("Ctrl+D")), "m_branch");
    no(QObject::tr("Toggle Parallel Mode"),
       QObject::tr("本梯级模型无并行编辑模式"), N, "m_par_box");
    LdFbdMenu->addSeparator();

    // 本地仿真（画布内嵌解释器）：库自己那份 SimulateMenu 是挂在**隐藏的主菜单**
    // 上的，而编辑器只镜像 LdFbdMenu —— 不把这一组放进来，编辑器用户在菜单里连
    // "有这回事"都看不到。放末尾单独一组：它不属于 CODESYS 的 LD/FBD 菜单条目集
    // （那边挂在"在线"下），插进前面对齐好的序列反而会打乱。
    //
    // 四个条目**复用同一批 QAction**（勾选/置灰继续由 EnableMenuItemQ 那套维护，
    // 这里不另建一套）。在嵌入式宿主里"启动/停止/单周期"是置灰的，而且是**故意**
    // 置灰：画布的值此时由宿主推快照（在线监视/本机仿真），再让画布自己的定时器去
    // 算同一批值槽，两边会互相覆盖。所以这里给每条写明原因与替代入口 —— 摆一组
    // 点不动的条目却不说为什么，比不摆更让人困惑。
    {
        QMenu* sim = sub(QObject::tr("Local Simulation"), "m_sim_mode");
        // Stable, text-independent anchor for probes/tests: the visible title is
        // translated (zh "本机仿真"), so lookups must not match on caption text.
        sim->setObjectName(QStringLiteral("ldLocalSimMenu"));
        sim->setToolTipsVisible(true);
        sim->addAction(SimulationModeMenu);
        sim->addAction(StartSimulationMenu);
        sim->addAction(StopSimulationMenu);
        sim->addAction(SingleCycleMenu);
        sim->setToolTip(QObject::tr("在编辑器里跑这一页的梯形图（画布内嵌解释器，"
                                    "与「调试 → 启动调试（本机仿真）」是两套：后者把"
                                    "整个工程编成 IR 在内嵌 irvm 里跑）"));
        if(SimulationModeMenu != nullptr) {
            SimulationModeMenu->setToolTip(QObject::tr("画布进入带电视图：值由画布自己的"
                                                       "解释器算（或宿主推来的快照）"));
        }
        const QString liveNote =
            QObject::tr("画布自己的解释器按扫描周期跑这一页；跑起来时画布按结果着色，"
                        "触点可以直接点着切换（强制）");
        if(StartSimulationMenu != nullptr) StartSimulationMenu->setToolTip(liveNote);
        if(StopSimulationMenu != nullptr) StopSimulationMenu->setToolTip(liveNote);
        if(SingleCycleMenu != nullptr) SingleCycleMenu->setToolTip(liveNote);
    }
    MainMenu->addMenu(LdFbdMenu);
}
static QTranslator translate;
static bool translateInstalled=false;
void MainControl::LoadLang(void)
{
    Configuration config;
    auto lang=config.getString("language");
    if(lang=="chisim"){
        if(!translateInstalled){  // 多实例共享同一静态翻译器，只装一次
            if(translate.load(":/cn.qm")){
                qApp->installTranslator(&translate);
                translateInstalled=true;
            }
        }
    }else if(translateInstalled){
        qApp->removeTranslator(&translate);
        translateInstalled=false;
    }
}
//-----------------------------------------------------------------------------
// Create the standard Windows controls used in the main window: a Listview
// for the I/O list, and a status bar for settings.
//-----------------------------------------------------------------------------
void MainControl::MakeMainWindowControls(void)
{
    QVBoxLayout* PackBoxMenu = new QVBoxLayout;
    QSplitter *splitter = new QSplitter(Qt::Orientation::Vertical);
    setLayout(PackBoxMenu);
    PackBoxMenu->setMenuBar(MainMenu);
    IoList = new QTreeWidget();
    IoList->setColumnCount(IO_COLUMN_COUNT);
    IoList->setSelectionMode(QAbstractItemView::SingleSelection);
    QStringList ColumnNames = {QObject::tr("Name"),
            QObject::tr("Display"),
            QObject::tr("Type"),
            QObject::tr("State"),
            QObject::tr("HEX"),
            QObject::tr("BIN")};
    IoList->setHeaderLabels(ColumnNames);
    IoList->setColumnWidth(4,200);
    IoList->setColumnWidth(5,200);
    _drawWindow->setAutoFillBackground(true);
    QSize DWSize;
    Scrollbar = new QScrollArea();
    Scrollbar->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    Scrollbar->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    Scrollbar->setFocusPolicy(Qt::NoFocus);
    DWSize.setHeight(height() - IoListHeight);
    DWSize.setWidth(width());
    _drawWindow->setMinimumHeight(100);
    Scrollbar->resize(DWSize);
    Scrollbar->setWidget(_drawWindow);
    PackBoxMenu->setSpacing(3);
    PackBoxMenu->setContentsMargins(10,0,10,0);
    PackBoxMenu->addWidget(EasyAccessTool);
    splitter->addWidget(Scrollbar);
    DWSize.setWidth(width() -
        (Scrollbar->sizeHint().width()+ sizeHint().width()));
    _drawWindow->resize(DWSize);
    DWSize.setHeight(IoListHeight);
    IoList->resize(DWSize);
    splitter->addWidget(IoList);
    MainStatusBar = new QStatusBar(this);
    PackBoxMenu->addWidget(splitter);
    for(int i = 0; i<3;i++)
    {
        StatusBar[i] = new QLabel(MainStatusBar);
        StatusBar[i]->setText(QObject::tr("LDDiagram Started"));
        MainStatusBar->addPermanentWidget(StatusBar[i], 1);
    }
    PackBoxMenu->addWidget(MainStatusBar);
}

//-----------------------------------------------------------------------------
// Adjust the size and visibility of the scrollbars as necessary, either due
// to a change in the size of the program or a change in the size of the
// window.
//-----------------------------------------------------------------------------
/*void RefreshScrollbars(void)
{
}*/

//-----------------------------------------------------------------------------
// Set up the title bar text for the main window; indicate whether we are in
// simulation or editing mode, and indicate the filename.
//-----------------------------------------------------------------------------
void MainControl::UpdateMainWindowTitleBar(void)
{
    QString line;
    if(_simulate->IsInSimulateMode()){
        if(RealTimeSimulationRunning){
            line=QObject::tr("LDDiagram - Simulation (Running)");
        }else{
            line=QObject::tr("LDDiagram - Simulation (Stopped)");
        }
    }else if(_fromLD){
        line=QObject::tr("LDDiagram - Simulation (Running)");
    }else{
        line=QObject::tr("LDDiagram - Program Editor");
    }
    if(strlen(CurrentSaveFile)>0){
        line+=QString(" - %1").arg(CurrentSaveFile);
        if(ProgramChangedNotSaved){
            line+=QObject::tr(" - (not yet saved)");
        }
    }else{
        line+=QObject::tr(" - (not yet saved)");
    }
    setWindowTitle(line);
    auto parent=qobject_cast<QWidget*>(property("MainDialog").value<QObject*>());
    if(parent!=nullptr){
        parent->setWindowTitle(line);
    }
}

//-----------------------------------------------------------------------------
// Set the enabled state of the logic menu items to reflect where we are on
// the schematic (e.g. can't insert two coils in series).
//-----------------------------------------------------------------------------
void MainControl::SetMenusEnabled(BOOL canNegate, BOOL canNormal, BOOL canRising,BOOL canFalling,
                     BOOL canResetOnly,BOOL canSetOnly, BOOL canDelete, BOOL canInsertEnd,
                     BOOL canInsertOther,BOOL canPushDown, BOOL canPushUp, BOOL canInsertComment)
{
    UiPort::EnableMenuItemQ(EditMenu, PushRungUpMenu,
        canPushUp ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(EditMenu, PushRungDownMenu,
        canPushDown ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(EditMenu, DeleteRungMenu,
        (_plc->numRungs > 1) ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    UiPort::EnableMenuItemQ(InstructionMenu, NegateMenu,
        canNegate ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeNormalMenu,
        canNormal ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeRisingMenu,
        canRising ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeFallingMenu,
        canFalling ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeResetOnlyMenu,
        canResetOnly ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeSetOnlyMenu,
        canSetOnly ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    UiPort::EnableMenuItemQ(InstructionMenu, InsertCommentMenu,
        canInsertComment ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    UiPort::EnableMenuItemQ(EditMenu, DeleteElementMenu,
        canDelete ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    // 粘贴元件也要跟着闸门置灰。PasteElement 现在会查 CanInsertOther/
    // CanInsertEnd（见 circuit.cpp），若菜单永远可按，用户按下 Ctrl+V 后
    // 什么都没发生、也没有任何解释 —— UI 与实际能力不一致。
    // PasteRung 是整梯级操作，不受这两个闸门约束，故不置灰。
    UiPort::EnableMenuItemQ(EditMenu, PasteElementMenu,
        (canInsertOther || canInsertEnd) ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    int t;
    t = canInsertEnd ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ;
    UiPort::EnableMenuItemQ(InstructionMenu, InsertCoilMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertResMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRsMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertMovMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertConvMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, ArithmeticMenu, t);

    UiPort::EnableMenuItemQ(InstructionMenu, InsertAddMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertSubMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertMulMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertDivMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertAndMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertOrMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertXorMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertNotMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertNegMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertModMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertShlMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertShrMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRolMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRorMenu, t);

    UiPort::EnableMenuItemQ(InstructionMenu, InsertCtcMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertShiftRegMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertLutMenu, t);

    // Disable tool buttons along with menus
    UiPort::EnableMenuItemQ(nullptr, CoilBtn, t);
    UiPort::EnableMenuItemQ(nullptr, NegCoilBtn, t);
    UiPort::EnableMenuItemQ(nullptr, SetCoilBtn, t);
    UiPort::EnableMenuItemQ(nullptr, ResetCoilBtn, t);
    UiPort::EnableMenuItemQ(nullptr, RsBtn, t);
    UiPort::EnableMenuItemQ(nullptr, MovBtn, t);
    UiPort::EnableMenuItemQ(nullptr, ShlBtn, t);
    UiPort::EnableMenuItemQ(nullptr, AddBtn, t);
    UiPort::EnableMenuItemQ(nullptr, SubBtn, t);
    UiPort::EnableMenuItemQ(nullptr, MulBtn, t);
    UiPort::EnableMenuItemQ(nullptr, DivBtn, t);

    t = canInsertOther ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ;
    UiPort::EnableMenuItemQ(InstructionMenu, InsertTonMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertTofMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertOsrMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertOsfMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRtoMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertContactsMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertCtuMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertCtdMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertEquMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertNeqMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertGrtMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertGeqMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertLesMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertLeqMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRangeMenu, t);
    UiPort::EnableMenuItemQ(nullptr, ContactBtn, t);
    UiPort::EnableMenuItemQ(nullptr, NegContactBtn, t);
    UiPort::EnableMenuItemQ(nullptr, RisingContactBtn, t);
    UiPort::EnableMenuItemQ(nullptr, FallingContactBtn, t);
    UiPort::EnableMenuItemQ(nullptr, TonBtn, t);
    UiPort::EnableMenuItemQ(nullptr, TofBtn, t);
    UiPort::EnableMenuItemQ(nullptr, CtuBtn, t);
    UiPort::EnableMenuItemQ(nullptr, CtdBtn, t);
    UiPort::EnableMenuItemQ(nullptr, EqCmpBtn, t);
    UiPort::EnableMenuItemQ(nullptr, NeqCmpBtn, t);
}

//-----------------------------------------------------------------------------
// Set the enabled state of the undo/redo menus.
//-----------------------------------------------------------------------------
void MainControl::SetUndoEnabled(BOOL undoEnabled, BOOL redoEnabled)
{
    UiPort::EnableMenuItemQ(EditMenu, UndoMenu, undoEnabled ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(EditMenu, RedoMenu, redoEnabled ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
}

//-----------------------------------------------------------------------------
// Toggle whether we are in simulation mode. A lot of options are only
// available in one mode or the other.
//-----------------------------------------------------------------------------
void MainControl::WhatCanWeDoFromCursorAndTopology()
{
    _circuit->WhatCanWeDoFromCursorAndTopology();
}
void MainControl::ToggleSimulationMode(void)
{
    if(_fromLD)
        return;
    _simulate->SetInSimulateMode(!_simulate->IsInSimulateMode());
    if(_simulate->IsInSimulateMode()) {
        UiPort::EnableMenuItemQ(SimulateMenu, StartSimulationMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(SimulateMenu, SingleCycleMenu, UiPort::MF_ENABLEDQ);

        UiPort::EnableMenuItemQ(FileMenu, OpenMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(FileMenu, SaveMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(FileMenu, SaveAsMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(FileMenu, NewMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(TopMenu, EditMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(TopMenu, InstructionMenu, UiPort::MF_GRAYEDQ);
        UiPort::CheckMenuItemQ(SimulateMenu, SimulationModeMenu, UiPort::MF_CHECKEDQ);

        // Disable our easy-access toolbox
        UiPort::EnableMenuItemQ(nullptr, ContactBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, NegContactBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, RisingContactBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, FallingContactBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, CoilBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, NegCoilBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, SetCoilBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, ResetCoilBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, RsBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, MovBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, ShlBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, AddBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, SubBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, MulBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, DivBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, TonBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, TofBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, CtuBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, CtdBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, EqCmpBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, NeqCmpBtn, UiPort::MF_GRAYEDQ);

        if(!_simulate->ClearSimulationData()){
            ToggleSimulationMode();
        }
    }
    else {
        RealTimeSimulationRunning = FALSEQ;
        _drawWindow->KillTimer(_drawWindow, TIMER_SIMULATEQ);
        UiPort::EnableMenuItemQ(SimulateMenu, StartSimulationMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(SimulateMenu, StopSimulationMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(SimulateMenu, SingleCycleMenu, UiPort::MF_GRAYEDQ);

        UiPort::EnableMenuItemQ(FileMenu, OpenMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(FileMenu, SaveMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(FileMenu, SaveAsMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(FileMenu, NewMenu, UiPort::MF_ENABLEDQ);

        UiPort::EnableMenuItemQ(TopMenu, EditMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(TopMenu, InstructionMenu, UiPort::MF_ENABLEDQ);

        //Enable our Easy-access Toolbar
        WhatCanWeDoFromCursorAndTopology();

        UiPort::CheckMenuItemQ(SimulateMenu, SimulationModeMenu, UiPort::MF_UNCHECKEDQ);
    }
    UpdateMainWindowTitleBar();
    RefreshControlsToSettings();
}

//-----------------------------------------------------------------------------
// Cause the status bar and the list view to be in sync with the actual data
// structures describing the settings and the I/O configuration. Listview
// does callbacks to get the strings it displays, so it just needs to know
// how many elements to populate.
//-----------------------------------------------------------------------------
void MainControl::RefreshControlsToSettings(void)
{
    // I/O 列表已被嵌入模式收掉（见 SetEmbeddedMode）：跳过整棵树的重建。
    // 状态栏那三格在嵌入模式里也是隐藏的，但对象还在，照旧填（无害且省得
    // 为"隐藏"再分叉一份填法）。
    if(!IoListHidden) {
        QTreeWidgetItem iter;
        QTreeWidgetItem* selection;
        if(!IoListOutOfSync) {
            selection = IoList->currentItem();
            IoListSelectionPoint =IoList->indexOfTopLevelItem(selection);
        }
        NMHDRQ h;
        h.code = LVN_GETDISPINFOQ;
        h.TreeFrom = IoList;
        IoList->clear();
        h.TreeIter.clear();
        for(int i = 0; i < _plc->io.count; i++) {
            h.item.iItem = i;
            _ioList->IoListProc(&h);
        }
        IoList->insertTopLevelItems(0, h.TreeIter);
        if(IoListSelectionPoint >= 0)
        {
            IoList->setCurrentItem(IoList->topLevelItem(IoListSelectionPoint));
        }
    }

    if(_plc->mcu) {
        StatusBar[0]->setText(_plc->mcu->mcuName);
    } 
    else {
        StatusBar[0]->setText(QObject::tr("SoftPLC"));
    }
    // cycleTime 的存储口径是**微秒**（工程 JSON 的 Cycle 与 CompileLadderToIR 的
    // cycleUs 同值，见 export.cpp 与 intcode.cpp 的 TimerPeriod）—— 旧标签按 ms
    // 直接印，1ms 周期显示成 "cycle time 1000 ms"。这里换算回毫秒再显示。
    auto buf=QString(QObject::tr("cycle time %1 ms"))
                 .arg(static_cast<double>(_plc->cycleTime) / 1000.0, 0, 'g', 6);

    StatusBar[1]->setText(buf);

    StatusBar[2]->setText(QString::number(_plc->io.count));

}

//-----------------------------------------------------------------------------
// Regenerate the I/O list, keeping the selection in the same place if
// possible.
//-----------------------------------------------------------------------------
void MainControl::GenerateIoListDontLoseSelection(void)
{
    // 列表不可见时不必重建：没人看它，而 _ioList->GenerateIoList 会遍历整张
    // 电路把所有操作数抽出来跑一遍 IOListProc —— 每次改梯级图/加载都触发，
    // 在一个永远隐藏的控件上是白烧。
    if(IoListHidden)
        return;
    QTreeWidgetItem* selection;
    selection = IoList->currentItem();
    IoListSelectionPoint =IoList->indexOfTopLevelItem(selection);
    IoListSelectionPoint = _ioList->GenerateIoList(IoListSelectionPoint);
    
    // can't just update the listview index; if I/O has been added then the
    // new selection point might be out of range till we refill it
    IoListOutOfSync = TRUEQ;
    RefreshControlsToSettings();
}

//-----------------------------------------------------------------------------
// Called when the main window has been resized. Adjust the size of the
// status bar and the listview to reflect the new window size.
//-----------------------------------------------------------------------------
void MainControl::MainWindowResized(void)
{
    IoListTop = _drawWindow->height();

}

//-----------------------------------------------------------------------------
// Start real-time simulation. Have to update the controls grayed status
// to reflect this.
//-----------------------------------------------------------------------------
void MainControl::StartSimulation(void)
{
    RealTimeSimulationRunning = TRUEQ;
    UiPort::EnableMenuItemQ(SimulateMenu, StartSimulationMenu, UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(SimulateMenu, StopSimulationMenu, UiPort::MF_ENABLEDQ);
    _simulate->StartSimulationTimer();
    UpdateMainWindowTitleBar();
}

//-----------------------------------------------------------------------------
// Stop real-time simulation. Have to update the controls grayed status
// to reflect this.
//-----------------------------------------------------------------------------
void MainControl::StopSimulation(void)
{
    RealTimeSimulationRunning = FALSEQ;

    UiPort::EnableMenuItemQ(SimulateMenu, StartSimulationMenu, UiPort::MF_ENABLEDQ);
    UiPort::EnableMenuItemQ(SimulateMenu, StopSimulationMenu, UiPort::MF_GRAYEDQ);
    _drawWindow->KillTimer(_drawWindow, TIMER_SIMULATEQ);
    
    UpdateMainWindowTitleBar();
}
class SVGLoader
{
public:
    SVGLoader(const QColor& color): _color(color){}
    QPixmap changeColor(const QString& fileName){
        QSvgRenderer svgRenderer(changeColorContents(fileName));
        QPixmap pix(svgRenderer.defaultSize());
        pix.fill(Qt::transparent);
        QPainter pixPainter(&pix);
        svgRenderer.render(&pixPainter);
        return pix;
    }
    QByteArray changeColorContents(const QString& fileName){
        QFile file(fileName);
        // 兜底图绝不能再递归自己：:/res/svg/funcblock.svg 在任何 qrc 里都
        // 不存在，原实现一遇图标缺失就无限递归直接栈溢出。读不到就返回空，
        // 并把缺失的路径报到 stderr（--shot 无人值守时能定位是哪个图标）。
        if(!file.open(QIODevice::ReadOnly)) {
            if(fileName != QLatin1String(":/res/svg/funcblock.svg"))
                std::fprintf(stderr, "[svg] missing icon: %s\n",
                             fileName.toUtf8().constData());
            QFile fb(QStringLiteral(":/res/svg/funcblock.svg"));
            if(!fb.open(QIODevice::ReadOnly)) return QByteArray();
            QByteArray baData=fb.readAll();
            fb.close();
            QDomDocument doc;
            doc.setContent(baData);
            auto delem=doc.documentElement();
            setAttrRecur(delem,_color.name());
            return doc.toByteArray();
        }
        QByteArray baData=file.readAll();
        file.close();
        QDomDocument doc;
        doc.setContent(baData);
        auto delem=doc.documentElement();
        setAttrRecur(delem,_color.name());
        return doc.toByteArray();
    }
    static QPixmap getIconPixmap(const QString& fileName){
        // 直接跟随应用主题调色板（QSettings 与 MV 项目共享注册表，
        // svgColor 有 MV 写入的 @Variant 残留，不可再读取）
        SVGLoader loader(QApplication::palette().color(QPalette::WindowText));
        auto pixmap=loader.changeColor(fileName);
        return pixmap;
    }
private:
    void setAttrRecur(QDomElement &elem,const QString& strattrval){
        auto tagName=elem.tagName();
        if (tagName=="path"||tagName=="polygon"||tagName=="circle"||
                tagName=="ellipse"||tagName=="rect"||tagName=="line"||tagName=="polyline"){
            if(!elem.hasAttribute("class")||elem.hasAttribute("fill"))
                elem.setAttribute("fill", strattrval);
        }
        if(tagName=="text")
            elem.setAttribute("fill",strattrval);
        if(tagName=="style"){
            if(elem.hasChildNodes()){
                auto txtNode=elem.childNodes().at(0).toText();
                auto et=txtNode.toText();
                auto txt=et.data();
                auto ntxt=txt.replace("stroke:#000000",QString("stroke:%1").arg(strattrval));
                et.setData(ntxt);
            }

        }
        // loop all children
        auto cNodes=elem.childNodes();
        for (qint32 i = 0; i < cNodes.count(); i++){
            auto cNode=cNodes.at(i);
            if (!cNode.isElement())
                continue;
            auto elemNext=cNode.toElement();
            setAttrRecur(elemNext, strattrval);
        }
    }
private:
    QColor _color;
};
// 工具栏图标：normal 用主题前景色渲染；disabled 显式提供半透明版——
// Fusion 对 disabled 图标自动灰化（alpha 大幅衰减），黑主题下几乎不可见
static QIcon ToolboxIcon(const QString& fileName)
{
    QIcon icon;
    QPixmap normal = SVGLoader::getIconPixmap(fileName);
    icon.addPixmap(normal, QIcon::Normal);
    QPixmap disabled(normal.size());
    disabled.fill(Qt::transparent);
    QPainter p(&disabled);
    p.setOpacity(0.5);
    p.drawPixmap(0, 0, normal);
    p.end();
    icon.addPixmap(disabled, QIcon::Disabled);
    return icon;
}
void MainControl::CreateToolBar()
{
    EasyAccessTool = new QToolBar(this);
    EasyAccessTool->addSeparator();
    // 图标一律走 LadderMenuIcon：它按 key.startswith(':') 分流（qrc 路径 → ToolboxIcon，
    // 内联 glyph 键 → MenuIcon）。原先这里直接调 ToolboxIcon，而 ToolboxIcon 无条件
    // QFile(key) —— 裸键（"m_contact" 这类）必然打不开，静默退化成通用 funcblock.svg，
    // 8 个 LD 元件按钮（触点×4 / 线圈×3 / RS）图标全是兜底图，菜单里却是对的。
    ContactBtn = EasyAccessTool->addAction(LadderMenuIcon("m_contact"),
                                           QObject::tr("Normal Contact"));
    NegContactBtn = EasyAccessTool->addAction(LadderMenuIcon("m_contact_n"),
                                              QObject::tr("Negated Contact"));
    RisingContactBtn = EasyAccessTool->addAction(LadderMenuIcon("m_edge_up"),
                                                 QObject::tr("Rising Contact"));
    FallingContactBtn = EasyAccessTool->addAction(LadderMenuIcon("m_edge_dn"),
                                                  QObject::tr("Falling Contact"));

    EasyAccessTool->addSeparator();
    CoilBtn = EasyAccessTool->addAction(LadderMenuIcon("m_coil"),
                                        QObject::tr("Normal Coil"));
    NegCoilBtn = EasyAccessTool->addAction(LadderMenuIcon(":/icons/toolbox/negated_coil.svg"),
                                           QObject::tr("Negated Coil"));
    SetCoilBtn = EasyAccessTool->addAction(LadderMenuIcon("m_coil_s"),
                                           QObject::tr("Set Only Coil"));
    ResetCoilBtn = EasyAccessTool->addAction(LadderMenuIcon("m_coil_r"),
                                             QObject::tr("Reset Only Coil"));
    RsBtn = EasyAccessTool->addAction(LadderMenuIcon("m_rs"),
                                      QObject::tr("RS (Set/Reset Flip-flop)"));
    EasyAccessTool->addSeparator();
    TonBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/ton.svg"),
                                       QObject::tr("On Timer"));
    TofBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/toff.svg"),
                                       QObject::tr("Off Timer"));
    EasyAccessTool->addSeparator();
    CtuBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/ctu.svg"),
                                       QObject::tr("Up Counter"));
    CtdBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/ctd.svg"),
                                       QObject::tr("Down Counter"));
    EasyAccessTool->addSeparator();
    EqCmpBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/eq_cmp.svg"),
                                       QObject::tr("EqualTo"));
    NeqCmpBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/neq_cmp.svg"),
                                       QObject::tr("NotEqualTo"));
    EasyAccessTool->addSeparator();
    MovBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/mov_ladder.svg"),
                                       QObject::tr("Mov"));
    ShlBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/sfl_calc.svg"),
                                       QObject::tr("Shl"));
    AddBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/add_calc.svg"),
                                       QObject::tr("Add"));
    SubBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/sub_calc.svg"),
                                       QObject::tr("Substract"));
    MulBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/mul_calc.svg"),
                                       QObject::tr("Multiply"));
    DivBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/div_calc.svg"),
                                       QObject::tr("Divide"));
    EasyAccessTool->addSeparator();
    EasyAccessTool->adjustSize();
    ToolBarHandler();
}

void MainControl::ToolBarHandler()
{
    if(CommandMapper==nullptr)
        CommandMapper = new QSignalMapper (this);
    CommandMapper->setMapping(ContactBtn, MNU_INSERT_CONTACTS);
    CommandMapper->setMapping(NegContactBtn, MNU_INSERT_CONTACTS_N);
    CommandMapper->setMapping(RisingContactBtn, MNU_INSERT_CONTACTS_R);
    CommandMapper->setMapping(FallingContactBtn, MNU_INSERT_CONTACTS_F);
    CommandMapper->setMapping(CoilBtn, MNU_INSERT_COIL);
    CommandMapper->setMapping(NegCoilBtn, MNU_INSERT_COIL_N);
    CommandMapper->setMapping(SetCoilBtn, MNU_INSERT_COIL_S);
    CommandMapper->setMapping(ResetCoilBtn, MNU_INSERT_COIL_R);
    CommandMapper->setMapping(RsBtn, MNU_INSERT_RS);
    CommandMapper->setMapping(TonBtn, MNU_INSERT_TON);
    CommandMapper->setMapping(TofBtn, MNU_INSERT_TOF);
    CommandMapper->setMapping(CtuBtn, MNU_INSERT_CTU);
    CommandMapper->setMapping(CtdBtn, MNU_INSERT_CTD);
    CommandMapper->setMapping(EqCmpBtn, MNU_INSERT_EQU);
    CommandMapper->setMapping(NeqCmpBtn, MNU_INSERT_NEQ);
    CommandMapper->setMapping(MovBtn, MNU_INSERT_MOV);
    CommandMapper->setMapping(ShlBtn, MNU_INSERT_SHL);
    CommandMapper->setMapping(AddBtn, MNU_INSERT_ADD);
    CommandMapper->setMapping(SubBtn, MNU_INSERT_SUB);
    CommandMapper->setMapping(MulBtn, MNU_INSERT_MUL);
    CommandMapper->setMapping(DivBtn, MNU_INSERT_DIV);
    QObject::connect(ContactBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(NegContactBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(RisingContactBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(FallingContactBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(CoilBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(NegCoilBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(SetCoilBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(ResetCoilBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(RsBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(TonBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(TofBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(CtuBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(CtdBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(EqCmpBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(NeqCmpBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(MovBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(ShlBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(AddBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(SubBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(MulBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(DivBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
}
void MainControl::MenuHandler(void)
{
    if(CommandMapper==nullptr)
        CommandMapper = new QSignalMapper (this);
    //Create mappings for each menu item
    CommandMapper->setMapping(NewMenu, MNU_NEW);
    CommandMapper->setMapping(OpenMenu, MNU_OPEN);
    CommandMapper->setMapping(SaveMenu, MNU_SAVE);
    CommandMapper->setMapping(SaveAsMenu, MNU_SAVE_AS);
    CommandMapper->setMapping(ExitMenu, MNU_EXIT);
    CommandMapper->setMapping(InsertCommentMenu, MNU_INSERT_COMMENT);
    CommandMapper->setMapping(InsertContactsMenu, MNU_INSERT_CONTACTS);
    CommandMapper->setMapping(InsertCoilMenu, MNU_INSERT_COIL);
    CommandMapper->setMapping(InsertTonMenu, MNU_INSERT_TON);
    CommandMapper->setMapping(InsertTofMenu, MNU_INSERT_TOF);
    CommandMapper->setMapping(InsertRtoMenu, MNU_INSERT_RTO);
    CommandMapper->setMapping(InsertCtuMenu, MNU_INSERT_CTU);
    CommandMapper->setMapping(InsertCtdMenu, MNU_INSERT_CTD);
    CommandMapper->setMapping(InsertCtcMenu, MNU_INSERT_CTC);
    CommandMapper->setMapping(InsertResMenu, MNU_INSERT_RES);
    CommandMapper->setMapping(InsertRsMenu, MNU_INSERT_RS);
    CommandMapper->setMapping(InsertShiftRegMenu, MNU_INSERT_SHIFT_REG);
    CommandMapper->setMapping(InsertLutMenu, MNU_INSERT_LUT);
    CommandMapper->setMapping(InsertOsrMenu, MNU_INSERT_OSR);
    CommandMapper->setMapping(InsertOsfMenu, MNU_INSERT_OSF);
    CommandMapper->setMapping(InsertMovMenu, MNU_INSERT_MOV);
    CommandMapper->setMapping(InsertConvMenu, MNU_INSERT_CONV);
    CommandMapper->setMapping(InsertAddMenu, MNU_INSERT_ADD);
    CommandMapper->setMapping(InsertSubMenu, MNU_INSERT_SUB);
    CommandMapper->setMapping(InsertMulMenu, MNU_INSERT_MUL);
    CommandMapper->setMapping(InsertDivMenu, MNU_INSERT_DIV);
    CommandMapper->setMapping(InsertModMenu, MNU_INSERT_MOD);

    CommandMapper->setMapping(InsertAndMenu, MNU_INSERT_AND);
    CommandMapper->setMapping(InsertXorMenu, MNU_INSERT_XOR);
    CommandMapper->setMapping(InsertOrMenu,  MNU_INSERT_OR);
    CommandMapper->setMapping(InsertNotMenu, MNU_INSERT_NOT);
    CommandMapper->setMapping(InsertNegMenu, MNU_INSERT_NEG);

    CommandMapper->setMapping(InsertShlMenu, MNU_INSERT_SHL);
    CommandMapper->setMapping(InsertShrMenu, MNU_INSERT_SHR);
    CommandMapper->setMapping(InsertRolMenu, MNU_INSERT_ROL);
    CommandMapper->setMapping(InsertRorMenu, MNU_INSERT_ROR);

    CommandMapper->setMapping(InsertEquMenu, MNU_INSERT_EQU);
    CommandMapper->setMapping(InsertNeqMenu, MNU_INSERT_NEQ);
    CommandMapper->setMapping(InsertGrtMenu, MNU_INSERT_GRT);
    CommandMapper->setMapping(InsertGeqMenu, MNU_INSERT_GEQ);
    CommandMapper->setMapping(InsertLesMenu, MNU_INSERT_LES);
    CommandMapper->setMapping(InsertLeqMenu, MNU_INSERT_LEQ);
    CommandMapper->setMapping(InsertRangeMenu, MNU_INSERT_RANGE);
    CommandMapper->setMapping(InsertServoMoveMenu, MNU_INSERT_SERVO_MOVE);
    CommandMapper->setMapping(InsertServoHomeMenu, MNU_INSERT_SERVO_HOME);
    CommandMapper->setMapping(InsertServoEnableMenu, MNU_INSERT_SERVO_ENABLE);
    CommandMapper->setMapping(InsertServoJogMenu, MNU_INSERT_SERVO_JOG);
    CommandMapper->setMapping(InsertServoStopMenu, MNU_INSERT_SERVO_STOP);
    CommandMapper->setMapping(InsertStCallMenu, MNU_INSERT_ST_CALL);
    CommandMapper->setMapping(StCallAddInputMenu, MNU_ST_CALL_ADD_INPUT);
    CommandMapper->setMapping(MakeNormalMenu, MNU_MAKE_NORMAL);
    CommandMapper->setMapping(NegateMenu, MNU_NEGATE);
    CommandMapper->setMapping(MakeRisingMenu, MNU_MAKE_RISING);
    CommandMapper->setMapping(MakeFallingMenu, MNU_MAKE_FALLING);
    CommandMapper->setMapping(MakeSetOnlyMenu, MNU_MAKE_SET_ONLY);
    CommandMapper->setMapping(MakeResetOnlyMenu, MNU_MAKE_RESET_ONLY);
    CommandMapper->setMapping(UndoMenu, MNU_UNDO);
    CommandMapper->setMapping(RedoMenu, MNU_REDO);
    CommandMapper->setMapping(InsertRungBeforeMenu, MNU_INSERT_RUNG_BEFORE);
    CommandMapper->setMapping(InsertRungAfterMenu, MNU_INSERT_RUNG_AFTER);
    CommandMapper->setMapping(DeleteRungMenu, MNU_DELETE_RUNG);
    CommandMapper->setMapping(CopyElementMenu, MNU_COPY_ELEMENT);
    CommandMapper->setMapping(MoveElementMenu, MNU_MOVE_ELEMENT);
    CommandMapper->setMapping(PasteElementMenu, MNU_PASTE_ELEMENT);
    CommandMapper->setMapping(CopyRungMenu, MNU_COPY_RUNG);
    CommandMapper->setMapping(MoveRungMenu, MNU_MOVE_RUNG);
    CommandMapper->setMapping(PasteRungMenu, MNU_PASTE_RUNG);
    CommandMapper->setMapping(PushRungUpMenu, MNU_PUSH_RUNG_UP);
    CommandMapper->setMapping(PushRungDownMenu, MNU_PUSH_RUNG_DOWN);
    CommandMapper->setMapping(DeleteElementMenu, MNU_DELETE_ELEMENT);
    CommandMapper->setMapping(AddToParentMenu, MNU_ADD_TO_PARENT);
    CommandMapper->setMapping(SimulationModeMenu, MNU_SIMULATION_MODE);
    CommandMapper->setMapping(StartSimulationMenu, MNU_START_SIMULATION);
    CommandMapper->setMapping(StopSimulationMenu, MNU_STOP_SIMULATION);
    CommandMapper->setMapping(SingleCycleMenu, MNU_SINGLE_CYCLE);

    QObject::connect(NewMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(OpenMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(SaveMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(SaveAsMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(ExitMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));

    QObject::connect(InsertCommentMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertContactsMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertCoilMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertTonMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertTofMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRtoMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertCtuMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertCtdMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertCtcMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertResMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRsMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertShiftRegMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertLutMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertOsrMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertOsfMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertMovMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertConvMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertAddMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertSubMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertMulMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertDivMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertAndMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertOrMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertXorMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertNotMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertNegMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertModMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertShlMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertShrMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRolMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRorMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertEquMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertNeqMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertGrtMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertGeqMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertLesMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertLeqMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRangeMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeNormalMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(NegateMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeRisingMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeFallingMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeSetOnlyMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeResetOnlyMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(UndoMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(RedoMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRungBeforeMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRungAfterMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(CopyRungMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(CopyElementMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MoveRungMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MoveElementMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(PasteRungMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(PasteElementMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(PushRungUpMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(PushRungDownMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(DeleteElementMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(DeleteRungMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(AddToParentMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(SimulationModeMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(StartSimulationMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(StopSimulationMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(SingleCycleMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));


    //Connect map to combined function call
    QObject::connect (CommandMapper, static_cast<void (QSignalMapper::*)(int)>(&QSignalMapper::mappedInt),
        this, &MainControl::ProcessMenu);
}
// 程序级改动（插入元件 / 改线圈型）的统一闸门。
// **IsMonitor() 必须在这里一起判**：ProcessMenu 里那三十多条 case（注释 / 触点 /
// 线圈 / JMP·LBL·RET / 定时器 / 计数器 / RES / RS / 移位 / 查表 / MOVE / 数学 14 /
// 比较 6 / RANGE / 伺服 5 / ST_CALL 盒 / ST_CALL 输入支 / 线圈改型 6）全走这个宏，
// 而逐 case 补判过的只有"插入支路""ST_CALL 参数"那几条（:2550 起）。原来这里只判
// IsSimulate()，于是**在线监视态下从 LD/FBD 菜单或工具条插元件照样真改程序**，还会
// UndoRemember() 推一步撤销、把工程置脏（能存能下载）。宿主侧 updateEditMenuState
// 只置灰了通用的撤销/剪切/粘贴/删除，没置灰 LD/FBD 菜单自己那批插入动作，挡不住。
// 逐个 case 补判容易漏（将来新增 case 又漏一个），收在这一处。
#define CHANGING_PROGRAM(x) { \
        if(!IsSimulate() && !IsMonitor()) \
        { \
        UndoRemember(); \
        x; \
        EditorServices::ProgramChanged();\
        } \
    }
//-----------------------------------------------------------------------------
// 网络（梯级）右键菜单：命令作用于点名的梯级下标，绕开"光标所在梯级"的旧
// 取径——折叠起来的梯级在显示矩阵里没有登记格，光标根本定位不过去。
//-----------------------------------------------------------------------------
void MainControl::ProcessRungMenu(int code, int rung)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    if(rung < 0 || rung >= _plc->numRungs) return;
    m_lastRungTarget = rung;   // 网络级菜单命令的"最近目标"，供顶部菜单复用

    switch(code) {
        case MNU_COPY_RUNG:
            // 纯复制（函数入口已挡仿真态）：不置脏、不推撤销步，与 CopySelected 同口径
            _circuit->CopyRung(rung);
            EditorServices::PushClipboard(this);
            break;

        case MNU_MOVE_RUNG:
            CHANGING_PROGRAM(_circuit->MoveRung(rung))
            EditorServices::PushClipboard(this);
            break;

        case MNU_PASTE_RUNG:
            EditorServices::PullClipboard(this);
            CHANGING_PROGRAM(_circuit->PasteRung(rung))
            break;

        case MNU_DELETE_RUNG:
            CHANGING_PROGRAM(_circuit->DeleteSelectedRung(rung))
            break;

        case MNU_INSERT_RUNG_BEFORE:
            CHANGING_PROGRAM(_circuit->InsertRung(FALSEQ, rung))
            break;

        case MNU_INSERT_RUNG_AFTER:
            CHANGING_PROGRAM(_circuit->InsertRung(TRUEQ, rung))
            break;

        case MNU_RUNG_TOGGLE_COLLAPSE:
            _circuit->ToggleRungCollapsed(rung);
            _drawWindow->update();   // 折叠只改视图，不弄脏工程
            break;

        case MNU_RUNG_COLLAPSE_ALL:
            CHANGING_PROGRAM(_circuit->SetAllRungsCollapsed(true))
            break;

        case MNU_RUNG_EXPAND_ALL:
            CHANGING_PROGRAM(_circuit->SetAllRungsCollapsed(false))
            break;

        case MNU_RUNG_TOGGLE_COMMENT:
            _circuit->ToggleRungCommentShown(rung);
            _drawWindow->update();
            break;

        case MNU_RUNG_TOGGLE_DISABLE:
            // 与折叠/注释不同：禁用是**语义**变更（这一段不再产码），所以要进撤销栈、
            // 置脏、并在保存/检查期重编 —— 走 CHANGING_PROGRAM，不走 update() 就完事。
            CHANGING_PROGRAM(_circuit->ToggleRungDisabled(rung))
            _drawWindow->update();
            break;

        default:
            break;
    }
}

void MainControl::CommitRungText(int rung, BOOL forComment, const char *text)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    if(rung < 0 || rung >= _plc->numRungs) return;

    if(forComment)
        CHANGING_PROGRAM(_circuit->SetRungComment(rung, text))
    else
        CHANGING_PROGRAM(_circuit->SetRungName(rung, text))
}

void MainControl::InsertViaAssistant()
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;

    StCallPouInfo picked;
    if(!Dialogs::ShowInsertAssistant(EditorServices::GetStCallCatalog(),
                                     &picked, _drawWindow))
        return;

    if(picked.insertCmd != 0) {
        // 内置元件（TON/CTU/ADD/触点/线圈…）：走既有的插入命令
        ProcessMenu(picked.insertCmd);
        return;
    }
    CHANGING_PROGRAM(_circuit->AddStCallFromInfo(picked))
}

int MainControl::CurrentRungTarget() const
{
    const int r = _circuit ? _circuit->RungContainingSelected() : -1;
    if(r >= 0) return r;
    if(m_lastRungTarget >= 0 && m_lastRungTarget < _plc->numRungs)
        return m_lastRungTarget;
    return _plc->numRungs > 0 ? 0 : -1;
}

BOOL MainControl::CheckSaveUserCancels(bool close)
{
    _needSave=false;
    if(!ProgramChangedNotSaved) {
        // no problem
        return FALSEQ;
    }

    int r = UiPort::MessageBoxQ(QObject::tr("The program has changed since it was last saved.\r\n\r\n"
        "Do you want to save the changes?"), QObject::tr("LDDiagram"),
        MB_YESNOCANCELQ , MB_ICONWARNINGQ);
    switch(r) {
    case IDYESQ:{
        if(close){
            _needSave=true;
            return FALSEQ;
        }else{
            if(SaveProgram())
                return FALSEQ;
            return TRUEQ;
        }
    }
        case IDNOQ:
            return FALSEQ;

        case IDCANCELQ:
            return TRUEQ;

        default:
            return TRUEQ;
            oops();
    }
}
#define LDMICRO_PATTERN "LDDiagram Ladder Logic Programs (*.ld)\0*.ld\0" \
                     "All files\0*\0\0"
//-----------------------------------------------------------------------------
// Get a filename with a common dialog box and then save the program to that
// file and then set our default filename to that.
//-----------------------------------------------------------------------------
BOOL MainControl::SaveAsDialog(void)
{
    OPENFILENAMEQ ofn;

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.parentWindow = this;
    ofn.lpstrFilter = LDMICRO_PATTERN;
    ofn.lpstrDefExt = "ld";
    ofn.lpstrFile = CurrentSaveFile;
    ofn.nMaxFile = sizeof(CurrentSaveFile);
    ofn.Flags = OFN_PATHMUSTEXISTQ | OFN_HIDEREADONLYQ | OFN_OVERWRITEPROMPTQ;

    if(!UiPort::GetSaveFileNameQ(&ofn))
        return FALSEQ;
    QJsonObject prog;
    if(!_circuit->SaveProjectToBuffer(prog)) {
        LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
        return FALSEQ;
    } else {
        try{
            QJsonDocument doc(prog);
            doc.toJson();
            QFile file(CurrentSaveFile);
            if(file.open(QIODevice::WriteOnly)){
                 file.write(doc.toJson());
                 file.close();
            }else{
                LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
                return FALSEQ;
            }
        }catch (...) {
            LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
            return FALSEQ;
        }
        ProgramChangedNotSaved = FALSEQ;
        UpdateMainWindowTitleBar();
        return TRUEQ;
    }
}


//-----------------------------------------------------------------------------
// If we already have a filename, save the program to that. Otherwise same
// as Save As. Returns TRUE if it worked, else returns FALSE.
//-----------------------------------------------------------------------------
BOOL MainControl::SaveProgram(void)
{
    if(strlen(CurrentSaveFile)) {
        QJsonObject prog;
        if(!_circuit->SaveProjectToBuffer(prog)) {
            LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
            return FALSEQ;
        } else {
            try{
                QJsonDocument doc(prog);
                if(strcmp(CurrentSaveFile,"buffer") == 0||
                    strcmp(CurrentSaveFile,"") == 0){
                    Q_EMIT onSave(doc.toJson());
                    ProgramChangedNotSaved = FALSEQ;
                    UpdateMainWindowTitleBar();
                    return TRUEQ;
                }
                QFile file(CurrentSaveFile);
                if(file.open(QIODevice::WriteOnly)){
                    file.write(doc.toJson());
                    file.close();
                }else{
                    LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
                    return FALSEQ;
                }
            }catch (...) {
                LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
                return FALSEQ;
            }
            ProgramChangedNotSaved = FALSEQ;
            UpdateMainWindowTitleBar();
            return TRUEQ;
        }
    } else {
        return SaveAsDialog();
    }
}
QJsonObject MainControl::SaveJson()
{
    if(_circuit!=nullptr&&_simulate!=nullptr)
        _circuit->SetComments(_simulate->GetComments());
    QJsonObject obj;
    _circuit->SaveProjectToBuffer(obj);
    return obj;
}

//-----------------------------------------------------------------------------
// F2/F3 (CODESYS NWLBoxCell.cs ExecuteInsertInputCommand / Del 删多余脚)：
// 扩展实参的加/插/删/折叠。整个事务包在一次 CHANGING_PROGRAM 里（撤销一步）；
// 容量/族判定先做，避免"没加成也推了一步撤销"。
//-----------------------------------------------------------------------------
bool MainControl::BoxAddExtraInputAt(ElemLeaf *box)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor() || box == nullptr) return false;
    const int which = _circuit->LeafWhichOf(box);
    if(_circuit->BoxCanAddExtraInput(which, box) == FALSEQ) return false;
    CHANGING_PROGRAM(_circuit->BoxAddExtraInput(box););
    return true;
}

// F2 drag-insert (CODESYS NWLBoxConnectorCell Up triangle): the "+" was
// dragged onto a pin's top edge instead of clicked -- the new empty input is
// born BEFORE that pin rather than at the group's tail.
bool MainControl::BoxInsertExtraInputAt(ElemLeaf *box, int idx)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor() || box == nullptr) return false;
    const int which = _circuit->LeafWhichOf(box);
    if(_circuit->BoxCanAddExtraInput(which, box) == FALSEQ) return false;
    if(idx < 0) return false;
    CHANGING_PROGRAM(_circuit->BoxInsertExtraInput(box, idx););
    return true;
}

bool MainControl::BoxRemoveExtraInputAt(ElemLeaf *box, int idx)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor() || box == nullptr || _circuit == nullptr) return false;
    const int which = _circuit->WhichOfLeaf(box);
    if(which == 0 || BoxExtraInputCap(which) <= 0) return false;
    if(idx < 0 || idx >= box->d.math.extraCount) return false;
    CHANGING_PROGRAM(_circuit->BoxRemoveExtraInput(box, idx););
    return true;
}

void MainControl::ToggleBoxExtraFoldAt(ElemLeaf *box)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor() || box == nullptr) return;
    CHANGING_PROGRAM(_circuit->ToggleBoxExtraFold(box););
}

bool MainControl::BoxEditExtraInputAt(ElemLeaf *box, int idx, const QString &text)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor() || box == nullptr || _circuit == nullptr) return false;
    const int which = _circuit->WhichOfLeaf(box);
    if(which == 0 || BoxExtraInputCap(which) <= 0) return false;
    if(idx < 0 || idx >= MAX_BOX_EXTRA_INS || idx >= box->d.math.extraCount)
        return false;
    const unsigned gen = _circuit->StructGen();
    // Same symbol gate as inline editing (BoxEditTextAt): this path is the QInputDialog fallback for
    // when the extended row is not registered as a text cell (the group folded into [+n]); it used to
    // write the text straight into extraIn, so an undeclared new variable neither prompted nor got
    // declared. Math-family extended arguments are value slots -- the hint follows ShowMathDialog: NUM.
    const QString val = text.trimmed();
    if(!val.isEmpty()) {
        const int hint = BoxOperandHint(which, 2, 3 + idx);
        if(hint >= 0 &&
           !EditorServices::CheckOperandNames(QStringList(val), hint))
            return false;   // blocked by the gate: don't write back
        if(IsSimulate() || IsMonitor() ||
           _circuit->StructGen() != gen || !_circuit->ContainsLeaf(box) ||
           idx >= box->d.math.extraCount)
            return false;
    }
    const QByteArray utf8 = text.left(MAX_NAME_LEN - 1).toUtf8();
    CHANGING_PROGRAM(
        memset(box->d.math.extraIn[idx], 0, MAX_NAME_LEN);
        strncpy(box->d.math.extraIn[idx], utf8.constData(), MAX_NAME_LEN - 1);
    );
    return true;
}

//-----------------------------------------------------------------------------
// CODESYS NWLTextCell 就地编辑的写回口（画布文字单元：类型名/实例名/引脚实参/
// 输出目标）。与 BoxEditExtraInputAt 的区别只在撤销口径：写回逻辑收在
// Circuit::EditBoxText 里（它自己 UndoRemember），这里只做"仿真/监视态不受理"
// 的门控与写后广播 —— 与 MNU_UPDATE_STCALL_PARAMS 那两条同款，不再套
// CHANGING_PROGRAM（那会记两步撤销：一步空动作）。
//
// Before writing back, EditorServices::CheckOperandNames must pass (LD_NAME_ASK): this path used to
// send only LD_NAME_DONE -- "recompute red lines once the name is already in the element" -- so an
// undeclared new variable neither popped "add variable" nor got silently declared: the canvas looks
// fixed while the variable table has no such entry. The property dialogs (Coil/Contacts/Simple/
// Lut/Servo...) and the toolbox/variable-table drops (DropOperandAtCursor) all pass this gate;
// inline editing was the one that missed it. Slot semantics come from BoxOperandHint, the same
// table as the dialogs.
//
// 写回后仍要 NotifyOperandsCommitted：宿主按新操作数名立刻重算"未声明"红线，
// 否则编辑完名字要等到下一次编译才变色。
//-----------------------------------------------------------------------------
bool MainControl::BoxEditTextAt(ElemLeaf *box, int kind, int idx,
                                const QString &formal, const QString &text,
                                bool *blockedBySymbol)
{
    _thisControl = this;
    if(blockedBySymbol != nullptr) *blockedBySymbol = false;
    if(IsSimulate() || IsMonitor() || box == nullptr || _circuit == nullptr) return false;
    const unsigned gen = _circuit->StructGen();
    const QString val = text.trimmed();
    if(!val.isEmpty()) {
        const int which = _circuit->WhichOfLeaf(box);
        if(which == 0) return false;
        const int hint = BoxOperandHint(which, kind, idx);
        // As in ContactsDialog, allow this POU's timer/counter instance names: that is LDmicro's own
        // instance namespace (codegen reads its $name_bit); the project symbol table never has them.
        const QByteArray utf8 = val.toUtf8();
        const bool tcInstance = kind == 4 &&
                                EditorServices::IsTimerCounterOperand(utf8.constData());
        if(hint >= 0 && !tcInstance &&
           !EditorServices::CheckOperandNames(QStringList(val), hint)) {
            if(blockedBySymbol != nullptr) *blockedBySymbol = true;
            return false;   // blocked by the gate: don't write back; wait for the user to rename
        }
        // CheckOperandNames 可能弹出模态对话框，返回后重验状态与指针有效性
        if(IsSimulate() || IsMonitor() ||
           _circuit->StructGen() != gen || !_circuit->ContainsLeaf(box))
            return false;
    }
    if(_circuit->EditBoxText(box, kind, idx, formal, text) != TRUEQ) return false;
    EditorServices::ProgramChanged();
    EditorServices::NotifyOperandsCommitted();
    return true;
}

//-----------------------------------------------------------------------------
// 书签/断点（CODESYS BookmarkMgr / IHasModifiableBreakpoints）：梯级粒度，
// 不走撤销栈（DeepCopy 快照会原样带着走，undo 一条编辑不会丢标记）。
//-----------------------------------------------------------------------------
void MainControl::ToggleBookmarkAtRung(int atRung)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    _circuit->ToggleRungBookmark(atRung);
    _drawWindow->repaint();
}

void MainControl::GotoBookmark(BOOL backward)
{
    _thisControl = this;
    const int from = _circuit->RungContainingSelected();
    const int r = _circuit->GotoNeighbourRungBookmark(from, backward);
    if(r < 0) return;
    HighlightElement(r, "");   // 选中该梯级第一个元件并滚到可见
}

void MainControl::ToggleBreakpointAtRung(int atRung)
{
    _thisControl = this;
    // 批BR：在线（监视）态受理。断点是"那台在线应用"的属性，不是源码编辑：
    // CODESYS 的断点表挂在 onlineApplication 上（BPMgr.GetBreakpoints(online…)），
    // 我方 FBD/SFC/CFC 三张画布也一直允许，工具条提示语写的就是"画布上按 F9 是切换断点"。
    if(IsSimulate()) return;
    // B-4: element level first. With a non-comment element under the cursor
    // F9 toggles its own breakpoint (CODESYS BreakPointList is keyed by the
    // element); with nothing selectable it falls back to the rung-level flag.
    ElemLeaf *sel = _circuit->GetSelected();
    if(sel != nullptr && _circuit->LeafWhichOf(sel) != ELEM_COMMENT)
        _circuit->ToggleElementBreakpoint(sel);
    else
        _circuit->ToggleRungBreakpoint(atRung);
    // 断点集变了：若仿真在跑，命中表下一轮重编/重载时刷新；编辑态下只重画
    _drawWindow->repaint();
    // 批BR：宿主那一份必须跟着走 —— LD 断点不落工程文件，宿主没有第二条路知道它变了
    // （汇总表重算 + 本机会话换命中表 + 设备会话重新折 (seg,pc) 下发）
    EditorServices::NotifyBreakpointsChanged();
}

void MainControl::ToggleBreakpointOff(int atRung)
{
    _thisControl = this;
    if(IsSimulate()) return;
    // 与 F9 同一条优先链：元素禁个元素的，没有选中的可断元素就禁梯级的。
    // Circuit 侧对"没打上断点"的情形一律不动（不制造中间态）。
    ElemLeaf *sel = _circuit->GetSelected();
    if(sel != nullptr && _circuit->LeafWhichOf(sel) != ELEM_COMMENT)
        _circuit->ToggleElementBreakpointOff(sel);
    else
        _circuit->ToggleRungBreakpointOff(atRung);
    _drawWindow->repaint();
    EditorServices::NotifyBreakpointsChanged();
}

void MainControl::ToggleBreakpointForElement(ElemLeaf *leaf)
{
    _thisControl = this;
    // 在线只读态的右键「切换断点」：落点就是命中的那一枚，不借用"当前选中"
    // （只读态下选中态随时会被在线刷新冲掉，借它就等于按到别处）。
    if(leaf == nullptr || IsSimulate()) return;
    if(_circuit->LeafWhichOf(leaf) == ELEM_COMMENT) return;   // 注释元件不断
    _circuit->ToggleElementBreakpoint(leaf);
    _drawWindow->repaint();
    EditorServices::NotifyBreakpointsChanged();
}

void MainControl::ClearBookmarks()
{
    _thisControl = this;
    _circuit->ClearAllRungBookmarks();
    _drawWindow->repaint();
}

void MainControl::ClearBreakpoints()
{
    _thisControl = this;
    _circuit->ClearAllRungBreakpoints();
    _circuit->ClearAllElementBreakpoints();
    _drawWindow->repaint();
    EditorServices::NotifyBreakpointsChanged();
}

//-----------------------------------------------------------------------------
// LD 查找/替换（FindReplaceDialog 的图形页目标）：查找命中后选中并滚到可见；
// 替换整个事务包进一次 CHANGING_PROGRAM。
//-----------------------------------------------------------------------------
bool MainControl::LdFind(const QString &term, bool cs, bool regex, bool whole,
                         bool forward)
{
    _thisControl = this;
    int rung = -1, gx = -1, gy = -1;
    int start = _circuit->RungContainingSelected();
    if(start < 0) start = forward ? 0 : _circuit->Plc()->numRungs - 1;
    if(!_circuit->FindOperandFrom(term, cs, regex, whole, start, forward,
                                  &rung, &gx, &gy))
        return false;
    if(gx >= 0 && gy >= 0)
        SelectElement(gx, gy, SELECTED_LEFT);
    else
        HighlightElement(rung, "");   // 折叠/滚出矩阵：退回"滚到该梯级"
    _drawWindow->repaint();
    return true;
}

int MainControl::LdReplaceAll(const QString &from, const QString &to,
                              bool cs, bool whole)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return 0;
    _circuit->UndoStage();
    const int n = _circuit->ReplaceOperandEverywhere(from, to, cs, whole);
    if(n > 0) {
        _circuit->UndoCommit();
        EditorServices::ProgramChanged();
    } else {
        _circuit->UndoDiscard();
    }
    return n;
}

// "替换"按钮：推进查找游标到下一处命中，然后当场改写那一处（CODESYS 的
// 替换语义 = 定位 + 就地换，不是"看到才换"——LD 页没有文本选区可依）。
// 找不到命中返回 -1（对话框提示"未找到"），找到并替换返回 1，找到但命中
// 字段不可写（折叠元件）返回 0。
int MainControl::LdReplaceOne(const QString &from, const QString &to,
                              bool cs, bool whole)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return -1;
    int rung = -1, gx = -1, gy = -1;
    int start = _circuit->RungContainingSelected();
    if(start < 0) start = 0;
    if(!_circuit->FindOperandFrom(from, cs, false, whole, start, true,
                                  &rung, &gx, &gy))
        return -1;
    _circuit->UndoStage();
    const int n = _circuit->ReplaceCurrentHit(to);
    if(n > 0) {
        _circuit->UndoCommit();
        EditorServices::ProgramChanged();
    } else {
        _circuit->UndoDiscard();
    }
    if(gx >= 0 && gy >= 0)
        SelectElement(gx, gy, SELECTED_LEFT);
    else
        HighlightElement(rung, "");
    _drawWindow->repaint();
    return n;
}

void MainControl::AcceptOnlineChanges()
{
    _thisControl = this;
    if(_drawWindow != nullptr) _drawWindow->AcceptOnlineChanges();
}

bool MainControl::RejectOnlineChanges()
{
    _thisControl = this;
    return _drawWindow != nullptr && _drawWindow->RejectOnlineChanges();
}

int MainControl::OnlineDiffCount() const
{
    return _drawWindow != nullptr ? _drawWindow->OnlineDiffCount() : 0;
}

bool MainControl::HasOnlineBaseline() const
{
    return _drawWindow != nullptr && _drawWindow->HasOnlineBaseline();
}
void MainControl::LoadJson(const QJsonObject& prog)
{
    if(!_circuit->LoadProjectFromBuffer(prog)) {
        LdUtil::Error(Lang::Tr("Couldn't open '%s'."), "buffer");
        CurrentSaveFile[0] = '\0';
    }else{
        ProgramChangedNotSaved = FALSEQ;
        UpdateMainWindowTitleBar();
        strcpy(CurrentSaveFile, "buffer");
        _circuit->UndoFlush();
    }
    if(_simulate!=nullptr){
        _simulate->SetComments(_circuit->GetComments());
    }
    _drawWindow->repaint();

    GenerateIoListDontLoseSelection();

    UpdateMainWindowTitleBar();
}
void MainControl::Load(const QString& fileName)
{
    QFile file(fileName);
    if(file.open(QIODevice::ReadOnly)){
        auto doc=QJsonDocument::fromJson(file.readAll());
        auto prog=doc.object();
        file.close();
        if(!_circuit->LoadProjectFromBuffer(prog)) {
            LdUtil::Error(Lang::Tr("Couldn't open '%s'."), fileName.toUtf8().data());
            CurrentSaveFile[0] = '\0';
        } else {
            ProgramChangedNotSaved = FALSEQ;
            UpdateMainWindowTitleBar();
            strcpy(CurrentSaveFile, fileName.toUtf8());
            _circuit->UndoFlush();
        }
    }else{
        LdUtil::Error(Lang::Tr("Couldn't open '%s'."), fileName.toUtf8().data());
        CurrentSaveFile[0] = '\0';
    }
    if(_simulate!=nullptr){
        _simulate->SetComments(_circuit->GetComments());
    }
    _drawWindow->repaint();

    GenerateIoListDontLoseSelection();

    UpdateMainWindowTitleBar();
}
//-----------------------------------------------------------------------------
// Load a new program from a file. If it succeeds then set our default filename
// to that, else we end up with an empty file then.
//-----------------------------------------------------------------------------
void MainControl::OpenDialog(void)
{
    OPENFILENAMEQ ofn;

    char tempSaveFile[MAX_PATH] = "";

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.parentWindow = this;
    ofn.lpstrFilter = LDMICRO_PATTERN;
    ofn.lpstrDefExt = "ld";
    ofn.lpstrFile = tempSaveFile;
    ofn.nMaxFile = sizeof(tempSaveFile);
    ofn.Flags = OFN_PATHMUSTEXISTQ | OFN_HIDEREADONLYQ;

    if(!UiPort::GetOpenFileNameQ(&ofn))
        return;
    QFile file(tempSaveFile);
    if(file.open(QIODevice::ReadOnly)){
        auto doc=QJsonDocument::fromJson(file.readAll());
        auto prog=doc.object();
        file.close();
        if(!_circuit->LoadProjectFromBuffer(prog)) {
            LdUtil::Error(Lang::Tr("Couldn't open '%s'."), tempSaveFile);
            CurrentSaveFile[0] = '\0';
        } else {
            ProgramChangedNotSaved = TRUEQ;
            UpdateMainWindowTitleBar();
            strcpy(CurrentSaveFile, tempSaveFile);
            _circuit->UndoFlush();
        }
    }else{
        LdUtil::Error(Lang::Tr("Couldn't open '%s'."), tempSaveFile);
        CurrentSaveFile[0] = '\0';
    }
    if(_simulate!=nullptr){
        _simulate->SetComments(_circuit->GetComments());
    }
    _drawWindow->repaint();

    GenerateIoListDontLoseSelection();

    UpdateMainWindowTitleBar();
}

//-----------------------------------------------------------------------------
// Housekeeping required when the program changes: mark the program as
// changed so that we ask if user wants to save before exiting, and update
// the I/O list.
//-----------------------------------------------------------------------------
void MainControl::ProgramChanged(void)
{
    ProgramChangedNotSaved = TRUEQ;
    if(_circuit != nullptr) _circuit->BumpEditGen();
    UpdateMainWindowTitleBar();
    GenerateIoListDontLoseSelection();
    // Canvas refresh belongs here too: menu/toolbar paths repaint at their own
    // call sites, but the drop landing paths (DropOperandAtCursor /
    // DropElementAtSpot / DropLeafAsParallel) and dialog commits only reach
    // this point. Since the P2 layout cache, an edit that mutated the model
    // without notifying the canvas kept serving the stale layout (--shot
    // ld_operand_drop: probe PASS, picture still stuck on the pre-drop empty
    // rung). update() == MarkContentDirty() + queued repaint on DrawWidget;
    // putting it at the single "program changed" gate covers every edit path
    // at once, and the duplicate calls on menu paths merge harmlessly.
    if(_drawWindow != nullptr) _drawWindow->update();
}
void MainControl::ActivateItem(QTreeWidgetItem* item, int column)
{
    _thisControl=this;  // 多实例：IO 列表激活可能弹出对话框，先修正当前实例
    NMHDRQ h;
    h.code = LVN_ITEMACTIVATEQ;
    h.TreeFrom = IoList;
    h.item.iItem = IoList->indexOfTopLevelItem(item);
    h.item.iSubItem = column;
    _ioList->IoListProc(&h);
}
void MainControl::EditSelectedElement()
{
    _thisControl=this;
    CHANGING_PROGRAM(_circuit->EditSelectedElement())
}
void MainControl::EditElementMouseDoubleclick(int x, int y)
{
    _thisControl=this;
    auto sim=IsSimulate();
    if(!sim){
        CHANGING_PROGRAM(_circuit->EditElementMouseDoubleclick(x,y,_simulate))
    }else{
        _circuit->EditElementMouseDoubleclick(x,y,_simulate);
    }
}
void MainControl::EditElementLeaf(ElemLeaf *leaf)
{
    _thisControl=this;
    if(IsSimulate()) return;   // 仿真模式：双击保留给输入触点翻转
    CHANGING_PROGRAM(_circuit->EditLeafElement(leaf))
}
void MainControl::UndoRemember()
{
    _circuit->UndoRemember();
}
void MainControl::Undo()
{
    _circuit->UndoUndo();
}
void MainControl::Redo()
{
    _circuit->UndoRedo();
}
BOOL MainControl::CanUndo()
{
    return _circuit->CanUndo();
}
BOOL MainControl::CanRedo()
{
    return _circuit->CanRedo();
}
void MainControl::UndoFlush()
{
    _circuit->UndoFlush();
}
void MainControl::SetEmbeddedMode(void)
{
    // 作为页签嵌入编辑器时：自带 chrome 与主窗口重复，File 菜单还会绕过工程
    // 文档直接读写控件私有文件（Ctrl+S/Ctrl+O 亦与主窗口冲突），统一收掉。
    if(MainMenu != nullptr)
        MainMenu->setVisible(false);
    if(EasyAccessTool != nullptr)
        EasyAccessTool->setVisible(false);
    if(MainStatusBar != nullptr)
        MainStatusBar->setVisible(false);
    // 自带的 I/O 列表（Name/Display/Type/State/HEX/BIN）也收掉：编辑器里每个 POU
    // 页签上方就是**同一张**变量声明表，运行模式下它自己就是监控表（带「值/准备
    // 值」两列，见 VarTableWidget 的监控态）。再在画布下面挂一份 IO 列表，等于把
    // 同一个东西摆两处、还各用一套刷新路径（这里是 _ioList 自己扫电路）。hide
    // 掉它同时让 GenerateIoListDontLoseSelection 早退，省掉每次改梯级图那次
    // 全电路遍历；独立运行 LDmicro 时它照旧显示。
    if(IoList != nullptr) {
        IoListHidden = TRUEQ;
        IoList->hide();
    }
    QAction* fileActs[] = {NewMenu, OpenMenu, SaveMenu, SaveAsMenu, ExitMenu};
    for(QAction* a : fileActs){
        if(a == nullptr)
            continue;
        a->setEnabled(false);
        a->setShortcuts(QList<QKeySequence>());
    }
}
void MainControl::CopySelected()
{
    if(_circuit == nullptr)
        return;
    // 纯复制：只写剪贴板缓冲，不改程序 —— 不能包 CHANGING_PROGRAM，否则
    // Ctrl+C 会置脏标并推出一个"按了没反应"的撤销步。
    if(IsSimulate()) return;
    _circuit->CopyElement();
    _drawWindow->repaint();
}
void MainControl::CutSelected()
{
    if(_circuit == nullptr)
        return;
    CHANGING_PROGRAM(_circuit->MoveElement())
    _drawWindow->repaint();
}
void MainControl::PasteSelected()
{
    if(_circuit == nullptr)
        return;
    CHANGING_PROGRAM(_circuit->PasteElement())
    _drawWindow->repaint();
}
void MainControl::DeleteSelected()
{
    if(_circuit == nullptr)
        return;
    CHANGING_PROGRAM(_circuit->DeleteSelectedFromProgram())
    _drawWindow->repaint();
}
void MainControl::MoveCursorKeyboard(int keyCode)
{
    _circuit->MoveCursorKeyboard(keyCode);
}
void MainControl::MoveCursorMouseClick(int x, int y)
{
    _circuit->MoveCursorMouseClick(x,y,_drawWindow->GetColsAvailable());
}
//-----------------------------------------------------------------------------
// 拉线连接（CODESYS 式）：把 (gxSrc,gySrc) 处拖连到 (gxDst,gyDst) 处。
// 按在元件上：拖到元件＝移动为并联支路；拖到空白＝拖出新触点支路。
// 按在导线上（节点）：拖到另一行导线＝拉一条短接连线（ELEM_SHORT 支路）；
// 拖到元件＝在其旁新建触点支路；拖到同行导线或空白＝在**被按住那条线的位置**
// 插入一条新 "???" 空触点腿（CODESYS 指示点语义，新腿占按点行、选中）。
// 不搬动既有元件。跨梯级时给出错误提示，其余失败静默。
//-----------------------------------------------------------------------------
bool MainControl::WireConnect(int gxSrc, int gySrc, int gxDst, int gyDst,
    bool srcIsWire, bool dstIsWire, ElemLeaf *dstHint)
{
    _thisControl=this;  // 多实例：本次编辑属于当前绘制窗口所在实例
    if(IsSimulate() || IsMonitor()) return false;
    ElemLeaf *src = srcIsWire ? nullptr
                              : _circuit->ConnectableLeafAt(gxSrc, gySrc);
    // 导线/空白处按下：取本行最近元件确定节点所属梯级
    ElemLeaf *rungLeaf = src ? src : _circuit->NearestLeafInRow(gxSrc, gySrc);
    if(!rungLeaf) return false;  // 梯级间空隙，无梯级上下文

    // 落点元件：绘制层已解析好（喂养腿锚定）就用它，否则按格反查
    ElemLeaf *dst = dstHint ? dstHint : _circuit->ConnectableLeafAt(gxDst, gyDst);
    // 线→线（不同能量行）：在目标节点所属元件旁拉一条短接支路（ELEM_SHORT
    // 编译期直通，即 CODESYS 的网络连线）
    if(srcIsWire && dstIsWire && gyDst != gySrc) {
        ElemLeaf *anchor = dst ? dst : _circuit->NearestLeafInRow(gxDst, gyDst);
        if(!anchor) return false;
        // 拖线/支路插入都要能在撤销栈上退回去：使用 UndoStage/Commit/Discard，
        // 失败时弹出暂存快照且不破坏已有 Redo 栈。
        _circuit->UndoStage();
        if(_circuit->AddShortBranchAt(anchor,
               gySrc < gyDst ? TRUEQ : FALSEQ) == Circuit::WIRE_OK) {
            _circuit->UndoCommit();
            ProgramChanged();
            return true;
        }
        _circuit->UndoDiscard();
        return false;
    }
    if(dst) {
        if(src && src == dst) return false;  // 拖回自身（如同一方块内引脚间）
        // 落点为元件。线起手用宽口径（CODESYS 式"拉线生成并联支路"）：同排
        // 落点、落点解析出起手就近的同一元件（复接点/线端格）都接受，落地在
        // 该元件旁新建触点支路；元件起手（拖元件）仍是窄口径。
        int rc = _circuit->WireConnectProbe(rungLeaf, dst, FALSEQ, FALSEQ,
                                            srcIsWire ? TRUEQ : FALSEQ);
        if(rc == Circuit::WIRE_OK) {
            _circuit->UndoStage();   // 与上面同源：拖线产生的并联支路必须可撤销
            if(src) {
                // 元件拖到元件：移动为并联支路
                rc = _circuit->ConnectLeavesInParallel(src, dst,
                    gyDst < gySrc ? TRUEQ : FALSEQ);
            } else {
                // 从导线拉到元件：在其旁新建触点支路。跨排按几何定上/下方位，
                // 同排落点（含复接点）挂下方 —— 与 CODESYS 新支路默认画在能量
                // 行下面一致
                rc = _circuit->AddContactBranchAt(dst,
                    gyDst < gySrc ? TRUEQ : FALSEQ);
            }
            if(rc == Circuit::WIRE_OK) {
                _circuit->UndoCommit();
                ProgramChanged();
                return true;
            }
            _circuit->UndoDiscard();
            return false;
        }
        if(rc == Circuit::WIRE_CROSS_RUNG) {
            LdUtil::Error(Lang::Tr("拉线连接只能在同一梯级内进行；跨梯级请分别搭建。"));
        } else if(rc == Circuit::WIRE_SAME_ROW) {
            LdUtil::Error(Lang::Tr("落点和起点在同一行：并联支路要落在元件的上一行或"
                                   "下一行。"));
        } else if(rc == Circuit::WIRE_INVALID) {
            LdUtil::Error(Lang::Tr("这两处连不成并联：目标元件必须与起点在同一个"
                                   "梯级里。"));
        }
        return false;
    }

    // 落点空白或同行导线：新腿插在**被按住那条线的位置**上（CODESYS 的指示点
    // 语义：两指示点落在同一条线/同一点时，InsertParallelBranch 走的是"在该点
    // 插一条空操作数腿"那条路，见 NWLEditor.cs:9865-9879 的 InsertContact
    // (bParallel:true) 与 :9921-9938 的 "???" 末腿）。锚点 = 按点行内最近的
    // 那个元件（rungLeaf，行锁定——旧代码按落点同列上下扫会跨行捞到上一行的
    // 元件，触点就"跑到上面去了"）；新腿插在锚点的上一位，占住按点所在的这一
    // 行（原元件顺次下移），这正是参考图里 ??? 落在被拉那条线那行的形态。
    _circuit->UndoStage();   // 拖线产生的支路必须可撤销
    if(_circuit->AddContactBranchAt(rungLeaf, TRUEQ) == Circuit::WIRE_OK) {
        _circuit->UndoCommit();
        ProgramChanged();
        return true;
    }
    _circuit->UndoDiscard();
    return false;   // 失败原因（喂养并联拒收等）由 AddContactBranchAt 内部给出
}
BOOL MainControl::MoveCursorTopLeft(void)
{
    return _circuit->MoveCursorTopLeft();
}
//-----------------------------------------------------------------------------
// 元件本体拖动落地（CODESYS 式插入点）：DrawWidget 的移动手势按插入点方位
// 分派到两条模型路径——LEFT/RIGHT（插到目标元件前/后）沿用格锚定的
// Circuit::DragMoveSelectedElement（内部再走一遍 MoveCursorNear 的同一套
// 几何）；ABOVE/BELOW（目标元件的上/下并联支路）改走 DragMoveToParallel，
// 用显式方位落地（格锚定那条对并联方位是按几何推断 above，同排嵌套会推错）。
// 整段事务包在一次 CHANGING_PROGRAM 里——一次 Ctrl+Z 回到拖动前状态。
//-----------------------------------------------------------------------------
void MainControl::DropElementAtSpot(int gx, int gy, ElemLeaf *target, int spot, bool copy)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    if(spot == SELECTED_ABOVE || spot == SELECTED_BELOW) {
        ElemLeaf *src = _circuit->GetSelected();
        if(src == nullptr || target == nullptr) return;
        // 与 WireConnect 同口径：并联落地也要能撤销（失败不报错——拖放已用
        // ⛔ 提示过有效性，这里静默即可，避免拖动中反复弹窗）
        _circuit->UndoStage();
        if(_circuit->DragMoveToParallel(src, target,
               spot == SELECTED_ABOVE ? TRUEQ : FALSEQ,
               copy ? TRUEQ : FALSEQ) == TRUEQ) {
            _circuit->UndoCommit();
            ProgramChanged();
        } else {
            _circuit->UndoDiscard();
        }
        return;
    }
    if(target != nullptr && spot == SELECTED_INSIDE) {
        // Inside replacement (G5): dropped dead-centre on a same-family
        // element -- contacts over contacts this round (the family gate
        // lives in Circuit). Same transaction shape as the other branches.
        ElemLeaf *src = _circuit->GetSelected();
        if(src == nullptr || src == target) return;   // dropped onto itself
        _circuit->UndoStage();
        if(_circuit->ReplaceSelectedElementAt(target, copy ? TRUEQ : FALSEQ) == TRUEQ) {
            _circuit->UndoCommit();
            ProgramChanged();
        } else {
            _circuit->UndoDiscard();
        }
        return;
    }
    if(target != nullptr && (spot == SELECTED_LEFT || spot == SELECTED_RIGHT)) {
        // 串联方位（插到目标元件前/后）：方位由预览探测（ProbeInsertSpot）显式
        // 给出，落地就走显式方位那条——老路径 DragMoveSelectedElement 用
        // MoveCursorNear 按格几何反推，同格时永远给 RIGHT，会出现"预览说绿、
        // 松手却贴着元件另一侧"的错位。
        ElemLeaf *src = _circuit->GetSelected();
        if(src == nullptr || src == target) return;   // 拖回自身：不动
        _circuit->UndoStage();
        if(_circuit->DragMoveSelectedElementAt(target, spot,
               copy ? TRUEQ : FALSEQ) == TRUEQ) {
            _circuit->UndoCommit();
            ProgramChanged();
        } else {
            _circuit->UndoDiscard();
        }
        return;
    }
    _circuit->UndoStage();
    if(_circuit->DragMoveSelectedElement(gx, gy,
           copy ? TRUEQ : FALSEQ) == TRUEQ) {
        _circuit->UndoCommit();
        EditorServices::ProgramChanged();
    } else {
        _circuit->UndoDiscard();
    }
}

void MainControl::DropMultiSelectionAtSpot(int gx, int gy, ElemLeaf *target, int spot, bool copy)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    const unsigned genBefore = _circuit->StructGen();
    _circuit->UndoStage();
    if(_circuit->DragMoveMultiSelectionAt(target, spot, gx, gy,
           copy ? TRUEQ : FALSEQ) == TRUEQ) {
        _circuit->UndoCommit();
        ProgramChanged();
    } else if(_circuit->StructGen() != genBefore) {
        // 移动模式下删源后目标拒收粘贴：通过暂存的快照立刻回滚，确保不丢元件
        _circuit->UndoCommit();
        _circuit->UndoUndo();
    } else {
        _circuit->UndoDiscard();
    }
}
//-----------------------------------------------------------------------------
// 左侧栏"新网络"落点（CODESYS 参考图）：在 beforeRung 分界处新建一个网络，把
// 当前选中元件搬/复制进去。与 DropElementAtSpot 同口径：包在一次
// CHANGING_PROGRAM 里，一次 Ctrl+Z 回到拖动前。
//-----------------------------------------------------------------------------
void MainControl::DropElementAsNewRung(int beforeRung, bool copy)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    _circuit->UndoStage();
    if(_circuit->MoveSelectedLeafToNewRung(beforeRung,
           copy ? TRUEQ : FALSEQ) == TRUEQ) {
        _circuit->UndoCommit();
        EditorServices::ProgramChanged();
    } else {
        _circuit->UndoDiscard();
    }
}
//-----------------------------------------------------------------------------
// Drag-rung reorder landing (G3): the canvas grabbed a rung header and let go
// at the boundary `before`. Dropping back on either of the rung's own
// boundaries (grabbed-and-released, the everyday gesture) takes no undo step
// and no repaint; a real move is one CHANGING_PROGRAM transaction.
//-----------------------------------------------------------------------------
void MainControl::DropRungAt(int from, int before)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    if(before == from || before == from + 1) return;
    _circuit->UndoStage();
    if(_circuit->MoveRungTo(from, before) == TRUEQ) {
        _circuit->UndoCommit();
        ProgramChanged();
    } else {
        _circuit->UndoDiscard();
    }
}
//-----------------------------------------------------------------------------
// 工具箱/变量表拖放落地（并联方位）：把幽灵阶段造好的新建叶挂成 target 的
// 上/下并联支路（Circuit::InsertLeafAsParallelTo 接管 leaf 所有权）。LEFT/
// RIGHT 方位的落地不走这里——那时幽灵只是"将要插什么"的预告，实际插入仍由
// ProcessMenu/DropOperandAtCursor 按光标插入点原样插新叶。
//-----------------------------------------------------------------------------
void MainControl::DropLeafAsParallel(ElemLeaf *target, bool above, int which, ElemLeaf *leaf)
{
    _thisControl = this;
    if(leaf == nullptr) return;
    // 接管语义：调用方交进来就不再持有它，本函数在"插不进去"的每条路上都要
    // 负责释放（门控挡住、target 为空、InsertLeafAsParallelTo 失败都算）
    if(IsSimulate() || IsMonitor() || target == nullptr) {
        UiPort::CheckFree(leaf);
        return;
    }
    _circuit->UndoStage();
    if(_circuit->InsertLeafAsParallelTo(target, above ? TRUEQ : FALSEQ, which, leaf) == TRUEQ) {
        _circuit->UndoCommit();
        ProgramChanged();
    } else {
        _circuit->UndoDiscard();
    }
}

//-----------------------------------------------------------------------------
// Feed-wire re-pin landing (G6): the canvas dragged a fed leg over to
// another pin of the same box. Same transaction shape as the parallel
// landing above (one CHANGING_PROGRAM per gesture; failure is silent --
// the drag preview already showed whether the drop was valid).
//-----------------------------------------------------------------------------
bool MainControl::DropFeedOnPin(ElemLeaf *box, int fromRow, int toRow)
{
    _thisControl = this;
    if(_circuit == nullptr || box == nullptr) return false;
    if(IsSimulate() || IsMonitor()) return false;
    _circuit->UndoStage();
    if(_circuit->MoveBoxInputFeed(box, fromRow, toRow) == TRUEQ) {
        _circuit->UndoCommit();
        ProgramChanged();
        return true;
    }
    _circuit->UndoDiscard();
    return false;
}

//-----------------------------------------------------------------------------
// 导线删除（CODESYS 式）：选中一段画出来的走线按 Del。走线段归其右侧（被
// 喂电的）叶，由 WireSpanOwnerAt 定位；删除包含该叶的并联支路（整条腿）。
// 串联导线不可删（模型里导线是隐式的），DeleteBranchContaining 返回假即不动。
//-----------------------------------------------------------------------------
bool MainControl::DeleteBranchOfLeaf(ElemLeaf *leaf)
{
    if(leaf == nullptr) return false;
    if(IsSimulate() || IsMonitor()) return false;
    _circuit->UndoStage();
    const BOOL ok = _circuit->DeleteBranchContaining(leaf);
    if(ok == TRUEQ) {
        _circuit->UndoCommit();
        EditorServices::ProgramChanged();
        return true;
    }
    _circuit->UndoDiscard();
    return false;
}

//-----------------------------------------------------------------------------
// 把 box 的某个位输入变成喂养支路（CODESYS：选中引脚上的线加触点 → 该 BOOL
// 形参变成一条支路供电）。box = nullptr 用当前选中项；row<0 = 自动挑第一个
// 未喂养的位输入（菜单命令）。整段包在一次 CHANGING_PROGRAM 里（撤销一步到底）。
//-----------------------------------------------------------------------------
bool MainControl::AddBoxInputBranch(ElemLeaf *box, int row,
    BOOL negated, BOOL rising, BOOL falling)
{
    if(_circuit == nullptr) return false;
    BOOL ok = FALSEQ;
    CHANGING_PROGRAM(ok = _circuit->AddBoxInputBranch(box, row,
                                                      negated, rising, falling));
    if(_drawWindow != nullptr) _drawWindow->repaint();
    return ok == TRUEQ;
}

//-----------------------------------------------------------------------------
// 选中"位输入引脚引线"时的"插入触点"：把该 BOOL 形参变成挂触点的喂养支路，
// 与画布上 Ctrl+K 同一条模型路径。画布只能拦住按键（DrawWidget::event 的
// ShortcutOverride），LD/FBD 菜单 / 工具条 / 工具箱这些鼠标入口全汇到
// ProcessMenu 才第一次有机会认这个选中态 —— 在这里认，三种入口一处生效。
// 没有引脚选中或仿真/监视态返回 false，调用方照旧走光标插入。
//-----------------------------------------------------------------------------
bool MainControl::ContactOnPinSelection(BOOL negated, BOOL rising, BOOL falling)
{
    if(_drawWindow == nullptr || IsSimulate() || IsMonitor()) return false;
    if(!_drawWindow->HasPinSelection()) return false;
    ElemLeaf *box = nullptr;
    int row = -1;
    _drawWindow->GetPinSelection(&box, &row);
    const unsigned pinGen = _drawWindow->PinSelectionStructGen();
    // 与画布 Ctrl+K 同序：先摘线/引脚选中（模型一重建它们就是悬垂指针），
    // 并做结构世代 + ContainsLeaf 双重校验，再做转换
    _drawWindow->ClearPinSelection();
    _drawWindow->ClearWireSelection();
    if(_circuit == nullptr || _circuit->StructGen() != pinGen ||
       !_circuit->ContainsLeaf(box)) return false;
    // 引脚选中成立就认定"对这条引脚操作"：转换失败（Circuit 层已弹过错误）
    // 也算已处理，不再回落到光标插入 —— 那是用户没有要求的另一个动作。
    AddBoxInputBranch(box, row, negated, rising, falling);
    return true;
}
void MainControl::MoveCursorNear(int gx, int gy)
{
    _circuit->MoveCursorNear(gx,gy);
}
void MainControl::SelectElement(int gx, int gy, int state)
{
    _circuit->SelectElement(gx,gy,state);
}
BOOL MainControl::DropOperandAtCursor(const char *name, int typeHint)
{
    _thisControl = this;
    // 与工具箱拖放同一套门控：仿真/监视态不受理编辑（画布那边已经拦了一遍，
    // 这里是防"别的入口直接调"的第二道）
    if(_circuit == nullptr || IsSimulate() || IsMonitor()) return FALSEQ;
    const QString qname = QString::fromUtf8(name != nullptr ? name : "").trimmed();
    if(qname.isEmpty()) return FALSEQ;
    // 与属性框同一条符号闸门（跨 DLL 钩子）：未声明名在这里就地补声明 ——
    // 自动声明开（默认）静默落库，关掉走三选一，"回去改名"即本次拖放作废。
    // 变量表拖进来的名字本就来自声明表，这一步对它是空转；从 ST 页拖声明文本
    // 进来（ParseDeclText 解出的名字）才真需要它。
    if(!EditorServices::CheckOperandNames(QStringList(qname), typeHint))
        return FALSEQ;
    BOOL ok = FALSEQ;
    // 一次插入 = 一次撤销步（CHANGING_PROGRAM 里还会推脏与 ProgramChanged），
    // 在仿真态它自己会跳过 —— 与菜单插入同一条事务口径
    CHANGING_PROGRAM(ok = _circuit->AddOperandAtCursor(qname.toUtf8().constData()));
    if(ok == TRUEQ)
        EditorServices::NotifyOperandsCommitted();   // 值已写回：立刻重算一次红线
    return ok;
}

BOOL MainControl::ReplaceLeafOperand(ElemLeaf *target, const char *name, int typeHint)
{
    _thisControl = this;
    if(_circuit == nullptr || target == nullptr || IsSimulate() || IsMonitor())
        return FALSEQ;
    const QString qname = QString::fromUtf8(name != nullptr ? name : "").trimmed();
    if(qname.isEmpty()) return FALSEQ;
    if(!EditorServices::CheckOperandNames(QStringList(qname), typeHint))
        return FALSEQ;
    BOOL ok = FALSEQ;
    CHANGING_PROGRAM(ok = _circuit->SetLeafOperand(target, qname.toUtf8().constData()));
    if(ok == TRUEQ)
        EditorServices::NotifyOperandsCommitted();
    return ok;
}

BOOL MainControl::ReplaceLeafFromMenu(ElemLeaf *target, int menuCode)
{
    _thisControl = this;
    if(_circuit == nullptr || target == nullptr || IsSimulate() || IsMonitor())
        return FALSEQ;
    BOOL ok = FALSEQ;
    CHANGING_PROGRAM(ok = _circuit->ReplaceLeafFromMenu(target, menuCode));
    return ok;
}

bool MainControl::HasClipboard() const
{
    return _circuit != nullptr && _circuit->HasClipboard();
}

bool MainControl::WantsDeleteKey() const
{
    return _drawWindow != nullptr && _drawWindow->WantsDeleteKey();
}

BOOL MainControl::HighlightElement(int rung, const char *path)
{
    // 交叉引用 / 编译诊断的"跳到那个元件"：模型层按 (梯级, 容器下标链) 选中，
    // 滚动由 Circuit::SelectElement 发的滚动信号带出来（不是这里自己算坐标）。
    if(_circuit == nullptr) return FALSEQ;
    // 用"可挂起"版：刚开的页签还没经过一次布局（显示矩阵空着），同步版会直接
    // 报失败 —— 那正是"双击引用跳过去却什么都没选中"的来源。挂起后由绘制路径
    // 在布局算完时补做（见 Circuit::ApplyPendingSelection）。
    _circuit->RequestSelectByPath(rung, path);
    if(_drawWindow != nullptr) _drawWindow->update();
    return TRUEQ;
}
//-----------------------------------------------------------------------------
// 批BO：画布上已启用的断点 -> key 清单。key 不在这儿拼：唯一的拼法是
// circuit.cpp 的 LdCollectBreakpointKeys，产码侧（intcode 的 opOwners）与这里读的是
// 同一棵树上的同一批字符串，所以"画布打了点"与"设备停在一条 Op 上"必然指向同一枚
// 元件。禁用的（breakpointOff）留画布、不进清单。
//-----------------------------------------------------------------------------
QStringList MainControl::BreakpointKeys() const
{
    QStringList out;
    if(_plc == nullptr) return out;
    std::vector<LdBpKey> keys;
    LdCollectBreakpointKeys(_plc, &keys);
    for(const LdBpKey& k : keys) {
        if(k.leaf != nullptr) {
            if(!k.leaf->breakpoint || k.leaf->breakpointOff) continue;
        } else {
            ElemSubcktSeries *s = (k.rung >= 0 && k.rung < _plc->numRungs)
                                    ? _plc->rungs[k.rung] : nullptr;
            if(s == nullptr || !s->breakpoint || s->breakpointOff) continue;
        }
        out << QString::fromUtf8(k.key.c_str());
    }
    return out;
}
BOOL MainControl::HighlightBreakpointKey(const QString &key)
{
    // "R<1起级号>[/<容器下标链>]"。没有链（梯级级）就落在本级第一个真实元件上，
    // 与 HighlightElement(r, "") 同口径。
    const QString t = key.trimmed();
    if(t.size() < 2 || t[0] != QLatin1Char('R')) return FALSEQ;
    const int slash = t.indexOf(QLatin1Char('/'));
    const QString rungText = (slash < 0) ? t.mid(1) : t.mid(1, slash - 1);
    const QString pathText = (slash < 0) ? QString() : t.mid(slash + 1);
    bool ok = false;
    const int rung = rungText.toInt(&ok) - 1;
    if(!ok || rung < 0) return FALSEQ;
    return HighlightElement(rung, pathText.toUtf8().constData());
}
QString MainControl::BreakpointKeyOf(const ElemLeaf *leaf) const
{
    if(_plc == nullptr || leaf == nullptr) return QString();
    std::vector<LdBpKey> keys;
    LdCollectBreakpointKeys(_plc, &keys);
    for(const LdBpKey& k : keys)
        if(k.leaf == leaf) return QString::fromUtf8(k.key.c_str());
    return QString();   // 这枚元件没有身份（注释/占位/填充，或不在任何梯级里）
}
void MainControl::ProcessMenu(int code)
{
    _thisControl=this;  // 多实例：菜单指令可能弹出对话框（经 EditorServices 回写 IO 描述）
    switch(code) {
        case MNU_NEW:
            if(CheckSaveUserCancels()) break;
            _circuit->NewProgram();
            _drawWindow->resize(Scrollbar->size());
            strcpy(CurrentSaveFile, "");
            GenerateIoListDontLoseSelection();
            // RefreshScrollbars();
            UpdateMainWindowTitleBar();
            break;

        case MNU_OPEN:
            _drawWindow->resize(Scrollbar->size());
            if(CheckSaveUserCancels()) break;
            OpenDialog();
            break;

        case MNU_SAVE:
            SaveProgram();
            UpdateMainWindowTitleBar();
            break;

        case MNU_SAVE_AS:
            SaveAsDialog();
            UpdateMainWindowTitleBar();
            break;

        case MNU_EXIT:
            if(CheckSaveUserCancels())
                break;
            reject();
            break;

        case MNU_INSERT_COMMENT:
            CHANGING_PROGRAM(_circuit->AddComment(Lang::Tr("--add comment here--")))
            break;

        case MNU_INSERT_CONTACTS:
            // 选中"位输入引脚引线"时，插触点＝该 BOOL 形参变喂养支路（与画布
            // Ctrl+K 同义）。工具条/工具箱/菜单全走这里，一处认齐三种入口。
            if(ContactOnPinSelection(FALSEQ, FALSEQ, FALSEQ)) break;
            CHANGING_PROGRAM(_circuit->AddContact())
            break;

        case MNU_INSERT_CONTACTS_N:
            if(ContactOnPinSelection(TRUEQ, FALSEQ, FALSEQ)) break;
            CHANGING_PROGRAM(_circuit->AddContactNeg())
            break;

        case MNU_INSERT_CONTACTS_R:
            if(ContactOnPinSelection(FALSEQ, TRUEQ, FALSEQ)) break;
            CHANGING_PROGRAM(_circuit->AddContactRising())
            break;

        case MNU_INSERT_CONTACTS_F:
            if(ContactOnPinSelection(FALSEQ, FALSEQ, TRUEQ)) break;
            CHANGING_PROGRAM(_circuit->AddContactFalling())
            break;

        case MNU_INSERT_COIL:
            CHANGING_PROGRAM(_circuit->AddCoil())
            break;

        case MNU_INSERT_COIL_N:
            CHANGING_PROGRAM(_circuit->AddCoilNeg())
            break;

        case MNU_INSERT_COIL_S:
            CHANGING_PROGRAM(_circuit->AddCoilSet())
            break;

        case MNU_INSERT_COIL_R:
            CHANGING_PROGRAM(_circuit->AddCoilRes())
            break;

        case MNU_INSERT_COIL_RISING:
            CHANGING_PROGRAM(_circuit->AddCoilRising())
            break;

        case MNU_INSERT_COIL_FALLING:
            CHANGING_PROGRAM(_circuit->AddCoilFalling())
            break;
        case MNU_INSERT_JMP:
            CHANGING_PROGRAM(_circuit->AddJmp())
            break;
        case MNU_INSERT_LBL:
            CHANGING_PROGRAM(_circuit->AddLbl())
            break;
        case MNU_INSERT_RET:
            CHANGING_PROGRAM(_circuit->AddRet())
            break;
        case MNU_INSERT_TON:
            CHANGING_PROGRAM(_circuit->AddTimer(ELEM_TON))
            break;

        case MNU_INSERT_TOF:
            CHANGING_PROGRAM(_circuit->AddTimer(ELEM_TOF))
            break;

        case MNU_INSERT_RTO:
            CHANGING_PROGRAM(_circuit->AddTimer(ELEM_RTO))
            break;

        case MNU_INSERT_CTU:
            CHANGING_PROGRAM(_circuit->AddCounter(ELEM_CTU))
            break;

        case MNU_INSERT_CTD:
            CHANGING_PROGRAM(_circuit->AddCounter(ELEM_CTD))
            break;

        case MNU_INSERT_CTC:
            CHANGING_PROGRAM(_circuit->AddCounter(ELEM_CTC))
            break;

        case MNU_INSERT_RES:
            CHANGING_PROGRAM(_circuit->AddReset())
            break;

        case MNU_INSERT_RS:
            CHANGING_PROGRAM(_circuit->AddRs())
            break;

        case MNU_INSERT_SHIFT_REG:
            CHANGING_PROGRAM(_circuit->AddShiftRegister())
            break;

        case MNU_INSERT_LUT:
            CHANGING_PROGRAM(_circuit->AddLookUpTable())
            break;

        case MNU_INSERT_OSR:
            CHANGING_PROGRAM(_circuit->AddEmpty(ELEM_ONE_SHOT_RISING))
            break;

        case MNU_INSERT_OSF:
            CHANGING_PROGRAM(_circuit->AddEmpty(ELEM_ONE_SHOT_FALLING))
            break;

        case MNU_INSERT_MOV:
            CHANGING_PROGRAM(_circuit->AddMove())
            break;

        case MNU_INSERT_CONV:
            CHANGING_PROGRAM(_circuit->AddConv())
            break;

        case MNU_INSERT_EXEC_BOX:
            CHANGING_PROGRAM(_circuit->AddExecBox())
            break;

        {
            int elem;
            case MNU_INSERT_ADD: elem = ELEM_ADD; goto math;
            case MNU_INSERT_SUB: elem = ELEM_SUB; goto math;
            case MNU_INSERT_MUL: elem = ELEM_MUL; goto math;
            case MNU_INSERT_DIV: elem = ELEM_DIV; goto math;
            case MNU_INSERT_AND: elem = ELEM_AND; goto math;
            case MNU_INSERT_OR:  elem = ELEM_OR;  goto math;
            case MNU_INSERT_XOR: elem = ELEM_XOR; goto math;
            case MNU_INSERT_NOT: elem = ELEM_NOT; goto math;
            case MNU_INSERT_NEG: elem = ELEM_NEG; goto math;
            case MNU_INSERT_SHL: elem = ELEM_SHL;  goto math;
            case MNU_INSERT_SHR: elem = ELEM_SHR; goto math;
            case MNU_INSERT_ROL: elem = ELEM_ROL; goto math;
            case MNU_INSERT_ROR: elem = ELEM_ROR; goto math;
            case MNU_INSERT_MOD: elem = ELEM_MOD; goto math;
math:
                CHANGING_PROGRAM(_circuit->AddMath(elem))
                break;
        }
        // 工具箱的"三输入"条目（CODESYS And3/Or3/Add3）：同一个可扩展输入框，
        // 插入时预置一个额外输入行，落地后与点框边 [+] 等价。
        case MNU_INSERT_AND3:
            CHANGING_PROGRAM(_circuit->AddMath(ELEM_AND, 1))
            break;
        case MNU_INSERT_OR3:
            CHANGING_PROGRAM(_circuit->AddMath(ELEM_OR, 1))
            break;
        case MNU_INSERT_ADD3:
            CHANGING_PROGRAM(_circuit->AddMath(ELEM_ADD, 1))
            break;

        {
            int elem;
            case MNU_INSERT_EQU: elem = ELEM_EQU; goto cmp;
            case MNU_INSERT_NEQ: elem = ELEM_NEQ; goto cmp;
            case MNU_INSERT_GRT: elem = ELEM_GRT; goto cmp;
            case MNU_INSERT_GEQ: elem = ELEM_GEQ; goto cmp;
            case MNU_INSERT_LES: elem = ELEM_LES; goto cmp;
            case MNU_INSERT_LEQ: elem = ELEM_LEQ; goto cmp;
cmp:
                CHANGING_PROGRAM(_circuit->AddCmp(elem))
                break;
        }
        case MNU_INSERT_RANGE:
            CHANGING_PROGRAM(_circuit->AddRange())
            break;
        case MNU_INSERT_SERVO_MOVE:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_MOVE))
            break;
        case MNU_INSERT_SERVO_HOME:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_HOME))
            break;
        case MNU_INSERT_SERVO_ENABLE:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_ENABLE))
            break;
        case MNU_INSERT_SERVO_JOG:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_JOG))
            break;
        case MNU_INSERT_SERVO_STOP:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_STOP))
            break;
        case MNU_INSERT_ST_CALL:
            CHANGING_PROGRAM(_circuit->AddStCall())
            break;
        case MNU_ST_CALL_ADD_INPUT:
            // "Add Input" 不再只服务 ST 功能块：任何有位输入（BOOL 形参）的
            // 指令盒都能把那个形参变成挂触点的支路（CODESYS：BOOL 参数变连线）
            AddBoxInputBranch(nullptr, -1);
            break;
        case MNU_MAKE_NORMAL:
            CHANGING_PROGRAM(_circuit->MakeNormalSelected())
            break;

        case MNU_NEGATE:
            CHANGING_PROGRAM(_circuit->NegateSelected())
            break;

        case MNU_MAKE_SET_ONLY:
            CHANGING_PROGRAM(_circuit->MakeSetOnlySelected())
            break;

        case MNU_MAKE_RESET_ONLY:
            CHANGING_PROGRAM(_circuit->MakeResetOnlySelected())
            break;

        case MNU_MAKE_RISING:
            CHANGING_PROGRAM(_circuit->MakeRisingSelected())
            break;

        case MNU_MAKE_FALLING:
            CHANGING_PROGRAM(_circuit->MakeFallingSelected())
            break;

        case MNU_UNDO:
            Undo();
            break;

        case MNU_REDO:
            Redo();
            break;

        case MNU_INSERT_RUNG_BEFORE:
            CHANGING_PROGRAM(_circuit->InsertRung(FALSEQ))
            break;

        // ---- CODESYS "LD/FBD" 菜单补进来的命令 ----
        case MNU_INSERT_BRANCH:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            // 走 CHANGING_PROGRAM：它先 UndoRemember() 再改程序。原来是直接改 +
            // ProgramChanged()，Ctrl+Z 退不回这次插入（拖线连接同一类）
            CHANGING_PROGRAM(_circuit->AddShortBranchAt(_circuit->GetSelected(), FALSEQ));
            break;

        case MNU_INSERT_BRANCH_ABOVE:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            CHANGING_PROGRAM(_circuit->AddShortBranchAt(_circuit->GetSelected(), TRUEQ));
            break;

        case MNU_INSERT_PARALLEL_CONTACT_DOWN:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            CHANGING_PROGRAM(_circuit->InsertBranchHere(FALSEQ, FALSEQ));
            break;

        case MNU_INSERT_PARALLEL_CONTACT_UP:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            CHANGING_PROGRAM(_circuit->InsertBranchHere(TRUEQ, FALSEQ));
            break;

        case MNU_INSERT_PARALLEL_CONTACT_DOWN_N:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            CHANGING_PROGRAM(_circuit->InsertBranchHere(FALSEQ, TRUEQ));
            break;

        case MNU_UPDATE_STCALL_PARAMS:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            _circuit->UpdateStCallParams();
            EditorServices::ProgramChanged();
            break;

        case MNU_PRUNE_STCALL_PARAMS:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            _circuit->PruneStCallParams();
            EditorServices::ProgramChanged();
            break;

        // ---- ST_CALL 指令盒右键菜单（DrawWidget 命中盒子后发来的命令）----
        case MNU_ST_CALL_OPEN_SOURCE: {
            if(IsSimulate() || IsMonitor()) break;
            const QString pou = _circuit->SelectedStCallPou();
            if(pou.isEmpty()) {
                LdUtil::Error(Lang::Tr("请先选中一个已配置的 ST 指令盒。"));
                break;
            }
            // 宿主打不开（内建标准/扩展库 POU、目录里查无此名）时如实说，
            // 别让"点了编辑源码却什么都没发生"。LdUtil::Error 是 printf 风格，
            // 带 % 的消息先格式化成 UTF-8 再按 %s 传
            if(!EditorServices::OpenPouSource(pou)) {
                const QByteArray msg = QObject::tr("找不到 “%1” 的可编辑源码"
                                                   "（内建库或 IR 级库 POU）。")
                                           .arg(pou).toUtf8();
                LdUtil::Error("%s", msg.constData());
            }
            break;
        }
        case MNU_ST_CALL_EDIT_PARAMS:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            // 走既有的"编辑选中元件"链路：ST_CALL 弹 ST_CALL 配置框
            EditSelectedElement();
            break;

        case MNU_ST_CALL_TOGGLE_HIDE:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            if(_circuit->ToggleStCallHideDefault() >= 0)
                EditorServices::ProgramChanged();
            break;

        // 断点（CODESYS Debug 菜单）：切换 = F9 同款链路；禁用 = Enable/Disable
        // Breakpoint。两条都不走撤销栈（断点标记在 undo 之外，与书签同契约）。
        // 批BR：在线（监视）态**照旧受理**。断点属于"那台在线的应用"而不是源码：
        // CODESYS 的断点表就挂在 onlineApplication 上（BPMgr.GetBreakpoints(online…)，
        // CFC 的 ForceValueAction 也是在已登录的应用上 CreateBreakpoint），在线设断点
        // 是常规动作；我方 FBD/SFC/CFC 三张画布一直允许，工具条提示语也写着
        // "画布上按 F9 是切换断点"。只有本机仿真态另说（它自己那套命中表）。
        case MNU_BREAKPOINT_TOGGLE:
            if(IsSimulate()) break;
            ToggleBreakpointAtRung();
            break;

        case MNU_BREAKPOINT_DISABLE:
            if(IsSimulate()) break;
            ToggleBreakpointOff();
            break;

        // CODESYS 的 Set Output Connection（Ctrl+W）：选调用盒的哪个 BOOL 输出
        // 引脚当作本级梯级的能量去向（UndoRemember 在 Circuit 里）
        case MNU_SET_OUTPUT_CONN:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            if(_circuit->SetStCallOutputConn() > 0)
                EditorServices::ProgramChanged();
            break;

        // EN/ENO 修饰符增删（CODESYS 的 Ladder > EN/ENO 菜单）：作用于**选中的
        // 方块**。插入时的"带/不带 EN/ENO"只决定新框的初值，这条让已经画在图纸上
        // 的框也能改 —— CODESYS 里 EN/ENO 本来就是个随时可增删的修饰符。
        // 不适用（定时器/计数器/移位寄存器/伺服/FB 调用）时 ToggleSelectedNoEn
        // 返回 -1，什么都不做也不标脏。
        case MNU_BOX_TOGGLE_EN_ENO:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            if(_circuit->ToggleSelectedNoEn() >= 0)
                EditorServices::ProgramChanged();
            break;

        // 运算块/空运算块：打开输入助手，按选中的目录条目落地（CODESYS 同行为）。
        // 这两条会改进程级的 _insertWithoutEn（Circuit::AddMove/AddMath/AddCmp/AddRange
        // 都读它），所以只在该命令存活期间临时改，用完必须还原 —— 否则双击一次空
        // 运算块后，后面所有传送/比较/数学/区间插进来的框都悄悄没了 EN/ENO，而工具箱
        // 那个勾选框还停在旧状态（它只在构造时读一次，见 ToolboxWidget 的 noEn）。
        case MNU_INSERT_BOX:
        case MNU_INSERT_BOX_ENENO: {
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            const bool prevNoEn = EditorServices::IsInsertWithoutEn();
            EditorServices::SetInsertWithoutEn(false);
            InsertViaAssistant();
            EditorServices::SetInsertWithoutEn(prevNoEn);
            break;
        }

        case MNU_INSERT_EMPTY_BOX: {
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            const bool prevNoEn = EditorServices::IsInsertWithoutEn();
            EditorServices::SetInsertWithoutEn(true);
            InsertViaAssistant();
            EditorServices::SetInsertWithoutEn(prevNoEn);
            break;
        }

        case MNU_EDIT_OPERAND_COMMENT: {
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            char name[MAX_NAME_LEN] = "";
            if(!_circuit->SelectedOperandName(name, sizeof(name))) {
                LdUtil::Error(Lang::Tr("请先选中一个带操作数的元件（触点/线圈/定时器/计数器）。"));
                break;
            }
            char desc[MAX_COMMENT_LEN] = "";
            const char *cur = GetIOName(name);
            if(cur) snprintf(desc, sizeof(desc), "%s", cur);
            QStringList labels;
            labels << QString::fromUtf8(name);
            char *dests[1] = { desc };
            if(Dialogs::ShowSimpleDialog(Lang::Tr("Operand comment"), 1, labels,
                                         0x0, 0x0, 0x0, dests)) {
                SetIOName(name, desc);
                ProgramChanged();
            }
            break;
        }

        case MNU_RUNG_EDIT_TITLE: {
            int r = CurrentRungTarget();
            if(r >= 0 && _drawWindow) _drawWindow->StartRungTextEdit(r, FALSEQ);
            break;
        }

        case MNU_RUNG_EDIT_COMMENT: {
            int r = CurrentRungTarget();
            if(r >= 0 && _drawWindow) _drawWindow->StartRungTextEdit(r, TRUEQ);
            break;
        }

        case MNU_RUNG_GOTO:
            if(_drawWindow) _drawWindow->AskGoToRung(CurrentRungTarget());
            break;

        // 网络级显示命令（折叠/展开/注释行）只在 ProcessRungMenu 里有分支，而本函数
        // （菜单栏 / 工具栏 / 工具箱都走这里）没有 default:，从主菜单或 LD 编辑工具条
        // 发过来就是彻底的空操作（只白 repaint 一次）。统一转发给 ProcessRungMenu，
        // 与右键菜单走同一条路。
        case MNU_RUNG_TOGGLE_COLLAPSE:
        case MNU_RUNG_COLLAPSE_ALL:
        case MNU_RUNG_EXPAND_ALL:
        case MNU_RUNG_TOGGLE_COMMENT:
            ProcessRungMenu(code, CurrentRungTarget());
            break;

        case MNU_INSERT_RUNG_AFTER:
            CHANGING_PROGRAM(_circuit->InsertRung(TRUEQ))
            break;

        case MNU_DELETE_RUNG:
            CHANGING_PROGRAM(_circuit->DeleteSelectedRung())
            break;

        case MNU_PUSH_RUNG_UP:
            CHANGING_PROGRAM(_circuit->PushRungUp())
            break;

        case MNU_PUSH_RUNG_DOWN:
            CHANGING_PROGRAM(_circuit->PushRungDown())
            break;

        case MNU_DELETE_ELEMENT:
            CHANGING_PROGRAM(_circuit->DeleteSelectedFromProgram())
            break;

        // ---- 支路（并联腿）结构命令：锚点是选中元件（模型没有"支路"这个可选对象）----
        case MNU_DELETE_BRANCH: {
            ElemLeaf *sel = _circuit->GetSelected();
            if(sel == nullptr || !_circuit->IsInParallelLeg(sel)) {
                // 说清判据，而不是默默什么都不做（右键菜单里这条本来就该是灰的）
                LdUtil::Error(Lang::Tr("选中元件不在并联支路里：先点支路中的任一元件，"
                                       "再删除整条支路。"));
                break;
            }
            CHANGING_PROGRAM(_circuit->DeleteBranchContaining(sel))
            break;
        }
        case MNU_BRANCH_MOVE_UP:
        case MNU_BRANCH_MOVE_DOWN: {
            ElemLeaf *sel = _circuit->GetSelected();
            const BOOL up = (code == MNU_BRANCH_MOVE_UP) ? TRUEQ : FALSEQ;
            if(sel == nullptr || !_circuit->IsInParallelLeg(sel)) {
                LdUtil::Error(Lang::Tr("支路换序只作用于并联支路：先点支路中的任一元件。"));
                break;
            }
            if(!_circuit->CanMoveBranchWithinParallel(sel, up)) {
                LdUtil::Error(up ? Lang::Tr("这已经是第一条支路。")
                                 : Lang::Tr("这已经是最后一条支路。"));
                break;
            }
            CHANGING_PROGRAM(_circuit->MoveBranchWithinParallel(sel, up))
            break;
        }
        case MNU_ADD_TO_PARENT:
            CHANGING_PROGRAM(_circuit->SetShift(AddToParentMenu->isChecked()))
            break;
        case MNU_SIMULATION_MODE:
            ToggleSimulationMode();
            break;

        case MNU_START_SIMULATION:
            StartSimulation();
            break;

        case MNU_STOP_SIMULATION:
            StopSimulation();
            break;

        case MNU_SINGLE_CYCLE:
            _simulate->SimulateOneCycle(TRUEQ);
            break;

        case MNU_COPY_ELEMENT:
            // 纯复制：只写剪贴板缓冲，不改程序 —— 不能包 CHANGING_PROGRAM，
            // 否则 Ctrl+C 就置脏标并推一个空撤销步（与 CopySelected /
            // ProcessRungMenu 的 CopyRung 同口径）。
            _circuit->CopyElement();
            EditorServices::PushClipboard(this);
            break;

        case MNU_MOVE_ELEMENT:
            CHANGING_PROGRAM(_circuit->MoveElement())
            EditorServices::PushClipboard(this);
            break;

        case MNU_PASTE_ELEMENT:
            EditorServices::PullClipboard(this);
            CHANGING_PROGRAM(_circuit->PasteElement())
            break;

        case MNU_PASTE_ABOVE:
            EditorServices::PullClipboard(this);
            CHANGING_PROGRAM(_circuit->PasteElementAt(SELECTED_ABOVE))
            break;

        case MNU_PASTE_BELOW:
            EditorServices::PullClipboard(this);
            CHANGING_PROGRAM(_circuit->PasteElementAt(SELECTED_BELOW))
            break;

        case MNU_PASTE_RIGHT:
            EditorServices::PullClipboard(this);
            CHANGING_PROGRAM(_circuit->PasteElementAt(SELECTED_RIGHT))
            break;

        case MNU_COPY_RUNG:
            // 同上：复制网络不改程序
            _circuit->CopyRung();
            EditorServices::PushClipboard(this);
            break;

        case MNU_MOVE_RUNG:
            CHANGING_PROGRAM(_circuit->MoveRung())
            EditorServices::PushClipboard(this);
            break;

        case MNU_PASTE_RUNG:
            EditorServices::PullClipboard(this);
            CHANGING_PROGRAM(_circuit->PasteRung())
            break;

    }
    _drawWindow->repaint();
}
void MainControl::resizeEvent(QResizeEvent *event)
{
    _drawWindow->resize(Scrollbar->size());
}
void MainControl::closeEvent(QCloseEvent* event)
{
    if(CheckSaveUserCancels(true))
        event->ignore();
    else
    {
        event->accept();
    }
}
int MainControl::GetSimulateTimer()const
{
    return _drawWindow->GetSimulateTimer();
}
bool MainControl::IsSimulate()const
{
    return _simulate->IsInSimulateMode();
}
void MainControl::SetShiftDown(bool shift)
{
    return _circuit->SetShift(shift);
}
void MainControl::Release()
{
    // 幂等：closePouTab/closeEvent/export.cpp AttachShow/SelfTest 会显式 Release，
    // 析构兜底随后还会再调一次——二次进入必须直接返回，否则对已删成员重放 delete
    if(_released)
        return;
    _released=true;
    // 多实例：每个实例独立释放；全局字体/翻译器不在此处销毁
    for(auto c:_connections){
        disconnect(c);
    }
    _connections.clear();
    if(_fromLD){
        // ld 模式：_plc/_circuit/_builder/_simulate 归 LadderData 持有，只摘掉
        // 仿真与窗口的互相引用，本体不动
        if(_simulate!=nullptr){
            _simulate->ExitSimulation();
            _simulate->SetDrawWindow(nullptr);
        }
        delete _drawWindow;
        delete _ioList;
    }else if(_plc!=nullptr){
        // Init 从未跑过时成员全为空（_plc 已补 nullptr 初始化），整支跳过
        if(_builder!=nullptr)
            _builder->Release();
        if(_circuit!=nullptr)
            _circuit->FreeEntireProgram();
        delete _ioList;
        delete _simulate;
        delete _builder;
        delete _drawWindow;
        delete _circuit;
        delete _plc;
    }
    _drawWindow=nullptr;
    _ioList=nullptr;
    _simulate=nullptr;
    _builder=nullptr;
    _circuit=nullptr;
    _plc=nullptr;
    qApp->removeTranslator(&translate);
    if(_thisControl==this)
        _thisControl=nullptr;
}
MainControl::~MainControl()
{
    // 兜底：--shot/selftest/ldmicro 等不走显式 Release 的路径由析构拆干净；
    // Qt 子对象（_drawWindow/_ioList 若有父）手动 delete 后自动移出父表，无二重释放
    Release();
}
void MainControl::Init(LadderData* ld)
{
    Qt::WindowFlags flags=Qt::Dialog;
    flags |=Qt::WindowMinMaxButtonsHint|Qt::WindowCloseButtonHint;
    setWindowFlags(flags);
    _drawWindow=new DrawWidget(this);
    if(ld==nullptr){
        _fromLD=false;
        _plc=new PlcProgram();
        _circuit=new Circuit(_plc);
        _builder=new IntCodeBuilder(_plc);
        _simulate=new Simulate(_plc,_builder,_drawWindow);
        _ioList=new IOList(_plc,_simulate,IoList);
    }else{
        _fromLD=true;
        _plc=ld->plc;
        _circuit=ld->circuit;
        _builder=ld->builder;
        _simulate=ld->simulate;
        _simulate->SetDrawWindow(_drawWindow);
        _ioList=new IOList(_plc,_simulate,IoList);
    }
    LoadLang();
    QSize MwSize(1024,720);
    setWindowIcon(QIcon(LDMICRO_ICON));
    MainMenu=new QMenuBar(this);
    setWindowTitle(QObject::tr("LDDiagram"));
    resize(MwSize);
    CreateToolBar();
    MakeMainWindowMenus();
    UiPort::MakeDialogBoxClass();
    MakeMainWindowControls();
    MainWindowResized();
    MenuHandler();
    _drawWindow->InitForDrawing();
    if(!_fromLD)
        _circuit->NewProgram();
    else{
        MainMenu->setVisible(false);
        EasyAccessTool->setVisible(false);
    }
    strcpy(CurrentSaveFile, "");
    //show();
    GenerateIoListDontLoseSelection();
    UpdateMainWindowTitleBar();
    _connections.append(QObject::connect(IoList, &QTreeWidget::itemActivated,this, &MainControl::ActivateItem));
    _connections.append(QObject::connect(_circuit, &Circuit::EnabledMenu,this, &MainControl::SetMenusEnabled));
    _connections.append(QObject::connect(_circuit, &Circuit::SelectedGxAfterNext,_drawWindow,
                                        &DrawWidget::SelectedAfterNextPaint));
    _connections.append(QObject::connect(_circuit, &Circuit::ScrollSelectedIntoViewAfterNext,_drawWindow,
                                        &DrawWidget::ScrollSelectedIntoViewAfterNextPaintOn));
    _connections.append(QObject::connect(_circuit, &Circuit::UndoEnabled,this, [this](BOOL undoEnabled, BOOL redoEnabled,BOOL update){
        SetUndoEnabled(undoEnabled,redoEnabled);
        if(update){
            RefreshControlsToSettings();
            _drawWindow->repaint();
        }
    }));
    _connections.append(QObject::connect(_simulate, &Simulate::UpdateSettings,this, &MainControl::RefreshControlsToSettings));
    _connections.append(QObject::connect(_simulate, &Simulate::Update,this, [this](){
        // G11：监视/仿真帧不走 MarkContentDirty —— 那会 bump 内容版本（布局纪
        // 元失配 → 全部梯级布局重建）、作废显示矩阵（walkAll）、顺手清掉走线/
        // 引脚选中。模型没动，按 Simulate 的差分台账局部重画即可。
        _drawWindow->MonitorRepaint(_simulate->MonitorPowDirty(),
                                    _simulate->MonitorVarDirty());
        _simulate->ClearMonitorDirt();
        RefreshControlsToSettings();
    }));
    _thisControl=this;
    if(_fromLD){
        _simulate->InitSimulation();
    }
}
MainControl* MainControl::_thisControl=nullptr;
void EditorServices::ProgramChanged()
{
    MainControl::_thisControl->ProgramChanged();
}
void MainControl::SetIOName(char* name,char* desc)
{
    _simulate->SetName(name,desc);
}
const char* MainControl::GetIOName(char* name)const
{
    return _simulate->GetName(name);
}
void EditorServices::AddDescription(char *name, char *desc)
{
    MainControl::_thisControl->SetIOName(name,desc);
}
const char* EditorServices::GetDescription(char* name)
{
    return MainControl::_thisControl->GetIOName(name);
}
bool EditorServices::IsTimerCounterOperand(const char* name)
{
    MainControl* c = MainControl::_thisControl;
    if(c == nullptr || name == nullptr || name[0] == '\0') return false;
    Circuit* cir = c->GetCircuit();
    return cir != nullptr && cir->IsTimerCounterName(name);
}
