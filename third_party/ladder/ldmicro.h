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
// Constants, structures, declarations etc. for the PIC ladder logic compiler
// Jonathan Westhues, Oct 2004
//-----------------------------------------------------------------------------

#ifndef __LDMICRO_H
#define __LDMICRO_H
#include "linuxUI.h"
#include "Config.hpp"
using SWORD = signed long long;
using SDWORD = signed long;

constexpr int FONT_WIDTH   = 8;
constexpr int FONT_HEIGHT = 16;

//-----------------------------------------------
// Constants for the GUI. We have drop-down menus, a listview for the I/Os,
// etc.

constexpr int NUM_SUPPORTED_MCUS = 16;
constexpr int IO_COLUMN_COUNT = 6;// Menu IDs
constexpr int MNU_NEW = 0x01;
constexpr int MNU_OPEN = 0x02;
constexpr int MNU_SAVE = 0x03;
constexpr int MNU_SAVE_AS = 0x04;
constexpr int MNU_EXPORT = 0x05;
constexpr int MNU_EXIT = 0x06;
constexpr int MNU_UNDO = 0x10;
constexpr int MNU_REDO = 0x11;
constexpr int MNU_PUSH_RUNG_UP = 0x12;
constexpr int MNU_PUSH_RUNG_DOWN = 0x13;
constexpr int MNU_INSERT_RUNG_BEFORE = 0x14;
constexpr int MNU_INSERT_RUNG_AFTER = 0x15;
constexpr int MNU_DELETE_ELEMENT = 0x16;
constexpr int MNU_DELETE_RUNG = 0x17;
constexpr int MNU_COPY_ELEMENT = 0x100;
constexpr int MNU_MOVE_ELEMENT = 0x101;
constexpr int MNU_PASTE_ELEMENT = 0x102;
constexpr int MNU_COPY_RUNG = 0x103;
constexpr int MNU_MOVE_RUNG = 0x104;
constexpr int MNU_PASTE_RUNG = 0x105;
constexpr int MNU_ADD_TO_PARENT = 0x106;
constexpr int MNU_PASTE_ABOVE = 0x107;
constexpr int MNU_PASTE_BELOW = 0x108;
constexpr int MNU_PASTE_RIGHT = 0x109;
constexpr int MNU_INSERT_COMMENT = 0x20;
constexpr int MNU_INSERT_CONTACTS = 0x21;
constexpr int MNU_INSERT_COIL = 0x22;
constexpr int MNU_INSERT_TON = 0x23;
constexpr int MNU_INSERT_TOF = 0x24;
constexpr int MNU_INSERT_RTO = 0x25;
constexpr int MNU_INSERT_RES = 0x26;
constexpr int MNU_INSERT_OSR = 0x27;
constexpr int MNU_INSERT_OSF = 0x28;
constexpr int MNU_INSERT_CTU = 0x29;
constexpr int MNU_INSERT_CTD = 0x2a;
constexpr int MNU_INSERT_CTC = 0x2b;
constexpr int MNU_INSERT_ADD = 0x2c;
constexpr int MNU_INSERT_SUB = 0x2d;
constexpr int MNU_INSERT_MUL = 0x2e;
constexpr int MNU_INSERT_DIV = 0x2f;
constexpr int MNU_INSERT_MOV = 0x30;
// 0x31..0x34 / 0x3d / 0x40 / 0x41 / 0x46 曾是 READ_ADC / SET_PWM / UART_SEND /
// UART_RECV / MASTER_RLY / FMTD_STR / PERSIST / PWL 的菜单码，随对应元件一并删除。
// 与 ELEM_* 同理：编号留空不复用。菜单码不落盘，但没有留着的理由。
constexpr int MNU_INSERT_EQU = 0x35;
constexpr int MNU_INSERT_NEQ = 0x36;
constexpr int MNU_INSERT_GRT = 0x37;
constexpr int MNU_INSERT_GEQ = 0x38;
constexpr int MNU_INSERT_LES = 0x39;
constexpr int MNU_INSERT_LEQ = 0x3a;
constexpr int MNU_INSERT_OPEN = 0x3b;
constexpr int MNU_INSERT_SHORT = 0x3c;
constexpr int MNU_INSERT_SHIFT_REG = 0x3e;
constexpr int MNU_INSERT_LUT = 0x3f;
constexpr int MNU_MAKE_NORMAL = 0x42;
constexpr int MNU_NEGATE = 0x43;
constexpr int MNU_MAKE_SET_ONLY = 0x44;
constexpr int MNU_MAKE_RESET_ONLY = 0x45;
constexpr int MNU_INSERT_CONTACTS_N = 0x47;
constexpr int MNU_INSERT_COIL_N = 0x48;
constexpr int MNU_INSERT_COIL_S = 0x49;
constexpr int MNU_INSERT_COIL_R = 0x4a;
constexpr int MNU_INSERT_RANGE = 0x4b;
constexpr int MNU_INSERT_SERVO_MOVE = 0x4c;
constexpr int MNU_INSERT_SERVO_HOME = 0x4d;
constexpr int MNU_INSERT_SERVO_ENABLE = 0x4e;
constexpr int MNU_INSERT_SERVO_JOG = 0x4f;
constexpr int MNU_INSERT_SERVO_STOP = 0x51;
constexpr int MNU_INSERT_ST_CALL = 0x52;
// 给选中的 ST_CALL 指令盒添加输入触点分支（CODESYS 多引脚喂养样式）
constexpr int MNU_ST_CALL_ADD_INPUT = 0x53;
// 插入 RS 指令（Set/Reset 合一的复位优先触发器方块）
constexpr int MNU_INSERT_RS = 0x54;
// 边沿检测线圈（IEC 61131-3 §9）：-(P)- 上升沿 / -(N)- 下降沿。
// 命名带 RISING/FALLING 而不是 P/N —— 0x48 的 MNU_INSERT_COIL_N 已经是
// "取反线圈"（Negated），再叫 _N 会撞名。
constexpr int MNU_INSERT_COIL_RISING = 0x55;
constexpr int MNU_INSERT_COIL_FALLING = 0x56;
// ---- 网络（梯级）右键菜单：折叠与表头文字编辑（0x11x 段，避开上面的插入段）----
constexpr int MNU_RUNG_TOGGLE_COLLAPSE = 0x110;   // 折叠/展开选择的网络
constexpr int MNU_RUNG_COLLAPSE_ALL = 0x111;      // 折叠所有网络
constexpr int MNU_RUNG_EXPAND_ALL = 0x112;        // 展开所有网络
constexpr int MNU_RUNG_TOGGLE_COMMENT = 0x113;    // 切换网络注释行的显示状态
constexpr int MNU_RUNG_TOGGLE_DISABLE = 0x114;    // 禁用/启用网络（保留图形、不参与编译）
// ---- CODESYS "LD/FBD" 菜单补齐（0x12x 段）----
constexpr int MNU_INSERT_BRANCH = 0x120;          // 插入分支（下方空走线支路）
constexpr int MNU_INSERT_BRANCH_ABOVE = 0x121;    // 在上面插入分支
constexpr int MNU_INSERT_PARALLEL_CONTACT_UP = 0x122;    // 插入并联上触点
constexpr int MNU_INSERT_PARALLEL_CONTACT_DOWN = 0x123;  // 插入并联下触点
constexpr int MNU_UPDATE_STCALL_PARAMS = 0x124;   // 更新参数（按目录刷新形参映射）
constexpr int MNU_PRUNE_STCALL_PARAMS = 0x125;    // 删除未使用的FB调用参数
constexpr int MNU_EDIT_OPERAND_COMMENT = 0x126;   // 编辑操作数注释
constexpr int MNU_INSERT_BOX = 0x127;             // 插入运算块（带 EN/ENO）
constexpr int MNU_INSERT_EMPTY_BOX = 0x128;       // 插入空运算块（不带 EN/ENO）
constexpr int MNU_INSERT_BOX_ENENO = 0x129;       // 插入带EN/ENO的运算块
constexpr int MNU_INSERT_EXEC_BOX = 0x12A;        // 插入执行块（线圈位调用）
constexpr int MNU_RUNG_EDIT_TITLE = 0x12B;        // 编辑网络标题（原地改名）
constexpr int MNU_RUNG_EDIT_COMMENT = 0x12C;      // 编辑网络注释（原地编辑）
constexpr int MNU_RUNG_GOTO = 0x12D;              // 转到指定网络
constexpr int MNU_INSERT_JMP = 0x12E;             // 插入跳转线圈（跳转至标签）
constexpr int MNU_INSERT_LBL = 0x12F;             // 插入标签
constexpr int MNU_INSERT_RET = 0x130;             // 插入返回线圈（返回到调用位置）
// ---- ST_CALL 指令盒右键菜单（作用于选中的盒，见 DrawWidget::contextMenuEvent）----
constexpr int MNU_ST_CALL_OPEN_SOURCE = 0x131;    // 编辑源码（到下一层）
constexpr int MNU_ST_CALL_EDIT_PARAMS = 0x132;    // 参数映射…（打开 ST_CALL 配置框）
constexpr int MNU_ST_CALL_TOGGLE_HIDE = 0x133;    // 隐藏默认参数（勾选切换）
// ---- 断点（CODESYS Debug 菜单：F9 = 切换；Enable/Disable Breakpoint = 禁用态）----
// 元素优先、梯级兜底，与 F9 走同一条 MainControl 路径；禁用态只对**已打上**的
// 断点有意义（没打上的不会有"禁用一个不存在的断点"这种中间态）。
constexpr int MNU_BREAKPOINT_TOGGLE = 0x134;      // 切换断点（F9 同款）
constexpr int MNU_BREAKPOINT_DISABLE = 0x135;     // 禁用/启用断点（标记保留，不停）
// ---- 支路（并联腿）结构编辑（0x137 段）：作用于"选中元件所在的那条并联支路" ----
// 语义上支路不是独立可选中对象（模型的选中粒度是元件），所以这几条都以**选中元件**
// 为锚：先点支路里的任一元件，再对整条支路下手。
constexpr int MNU_DELETE_BRANCH = 0x137;          // 删除整条并联支路
constexpr int MNU_BRANCH_MOVE_UP = 0x138;         // 支路上移（在并联块内换序）
constexpr int MNU_BRANCH_MOVE_DOWN = 0x139;       // 支路下移
// CODESYS 的 Ladder > EN/ENO 菜单：对**选中的方块**增删 EN/ENO 修饰符
//（插入时的带/不带是一次性的选择，这条管的是"插进来之后还想改"）。
constexpr int MNU_BOX_TOGGLE_EN_ENO = 0x13A;      // 增删选中方块的 EN/ENO 修饰符
// CODESYS 的 Ladder > Set Output Connection（Ctrl+W）：选"哪个输出引脚是输出线"
constexpr int MNU_SET_OUTPUT_CONN = 0x13B;        // 选输出连接引脚（仅 ST_CALL 调用盒）
// CODESYS 工具箱的 ContactParallelNegated（并联常闭触点）：与 0x123 同一条
// InsertBranchHere，只把 negated 标志置真。菜单里没有这条 —— CODESYS 的 LD/FBD
// 菜单同样只有不取反的上下两个，入口只在工具箱（取反仍可用 Negate 二次操作）。
constexpr int MNU_INSERT_PARALLEL_CONTACT_DOWN_N = 0x13C; // 插入并联下触点（常闭）
// CODESYS 工具箱里 AND/OR/ADD 各有"三输入"的独立条目（NWLToolBoxItem.cs 的
// And3/Or3/Add3）。元件本身是同一个可扩展输入框（ElemMath::extraCount），
// 这三条只是"插入时就带一个额外输入行"的入口 —— 落地后与点框边的 [+] 完全等价。
constexpr int MNU_INSERT_AND3 = 0x13D;
constexpr int MNU_INSERT_OR3 = 0x13E;
constexpr int MNU_INSERT_ADD3 = 0x13F;
// 类型转换框（CODESYS 工具箱 ConversionBox；LD/FBD 菜单里没有这一条，入口只在
// 工具箱与右键"插入指令"目录 —— 对侧同样只从工具箱进）
constexpr int MNU_INSERT_CONV = 0x140;

constexpr int MNU_MCU_SETTINGS = 0x50;
constexpr int MNU_PROCESSOR_0 = 0xa0;
constexpr int MNU_SIMULATION_MODE = 0x60;
constexpr int MNU_START_SIMULATION = 0x61;
constexpr int MNU_STOP_SIMULATION = 0x62;
constexpr int MNU_SINGLE_CYCLE = 0x63;
constexpr int MNU_COMPILE = 0x70;
constexpr int MNU_COMPILE_AS = 0x71;
constexpr int MNU_MANUAL = 0x80;
constexpr int MNU_ABOUT = 0x81;
constexpr int MNU_MAKE_RISING = 0x90;
constexpr int MNU_MAKE_FALLING = 0x91;
constexpr int MNU_INSERT_CONTACTS_R = 0x92;
constexpr int MNU_INSERT_CONTACTS_F = 0x93;
constexpr int MNU_INSERT_SHL = 0x94;
constexpr int MNU_INSERT_SHR = 0x95;
constexpr int MNU_INSERT_ROL = 0x96;
constexpr int MNU_INSERT_ROR = 0x97;
constexpr int MNU_INSERT_AND = 0x98;
constexpr int MNU_INSERT_OR = 0x99;
constexpr int MNU_INSERT_XOR = 0x9a;
constexpr int MNU_INSERT_NOT = 0x9b;
constexpr int MNU_INSERT_NEG = 0x9c;
constexpr int MNU_INSERT_MOD = 0x9d;// #define MNU_ADV_SIMULATIO
// extern MenuPtr MNU_ADV_SIMULATION;

// Columns within the I/O etc. listview.
constexpr int LV_IO_NAME = 0x00;
constexpr int LV_IO_TYPE = 0x01;
constexpr int LV_IO_STATE = 0x02;
constexpr int LV_IO_PIN = 0x03;
constexpr int LV_IO_PORT = 0x04;//-----------------------------------------------
// Data structures for the actual ladder logic. A rung on the ladder
// is a series subcircuit. A series subcircuit contains elements or
// parallel subcircuits. A parallel subcircuit contains elements or series
// subcircuits. An element is a set of contacts (possibly negated) or a coil.

constexpr int MAX_ELEMENTS_IN_SUBCKT = 256;
constexpr int ELEM_PLACEHOLDER = 0x01;
constexpr int ELEM_SERIES_SUBCKT = 0x02;
constexpr int ELEM_PARALLEL_SUBCKT = 0x03;
constexpr int ELEM_PADDING = 0x04;
constexpr int ELEM_COMMENT = 0x05;
constexpr int ELEM_CONTACTS = 0x10;
constexpr int ELEM_COIL = 0x11;
constexpr int ELEM_TON = 0x12;
constexpr int ELEM_TOF = 0x13;
constexpr int ELEM_RTO = 0x14;
constexpr int ELEM_RES = 0x15;
constexpr int ELEM_ONE_SHOT_RISING = 0x16;
constexpr int ELEM_ONE_SHOT_FALLING = 0x17;
constexpr int ELEM_MOVE = 0x18;
constexpr int ELEM_ADD = 0x19;
constexpr int ELEM_SUB = 0x1a;
constexpr int ELEM_MUL = 0x1b;
constexpr int ELEM_DIV = 0x1c;
constexpr int ELEM_EQU = 0x1d;
constexpr int ELEM_NEQ = 0x1e;
constexpr int ELEM_GRT = 0x1f;
constexpr int ELEM_GEQ = 0x20;
constexpr int ELEM_LES = 0x21;
constexpr int ELEM_LEQ = 0x22;
constexpr int ELEM_CTU = 0x23;
constexpr int ELEM_CTD = 0x24;
constexpr int ELEM_CTC = 0x25;
constexpr int ELEM_SHORT = 0x26;
constexpr int ELEM_OPEN = 0x27;
// 0x28..0x2c 与 0x2f..0x31 曾是 READ_ADC / SET_PWM / UART_RECV / UART_SEND /
// MASTER_RELAY / FORMATTED_STRING / PERSIST / PIECEWISE_LINEAR —— LDmicro 面向
// 具体 MCU（ADC/PWM/UART/EEPROM）的非标准元件。本工程运行时没有对应硬件模型，
// 它们导出成 IR 后会在解释器里撞“未知 Op”，故整体删除。编号**刻意留空、不复用**：
// 旧工程 JSON 存的就是这些数值，复用会让它们被静默解析成别的元件（比加载失败危险得多）。
constexpr int ELEM_SHIFT_REGISTER = 0x2d;
constexpr int ELEM_LOOK_UP_TABLE = 0x2e;
constexpr int ELEM_SHL = 0x32;
constexpr int ELEM_SHR = 0x33;
constexpr int ELEM_ROL = 0x34;
constexpr int ELEM_ROR = 0x35;
constexpr int ELEM_AND = 0x36;
constexpr int ELEM_OR = 0x37;
constexpr int ELEM_XOR = 0x38;
constexpr int ELEM_NOT = 0x39;
constexpr int ELEM_NEG = 0x3a;
constexpr int ELEM_MOD = 0x3b;
constexpr int ELEM_RANGE = 0x3c;
constexpr int ELEM_SERVO_MOVE = 0x3d;
constexpr int ELEM_SERVO_HOME = 0x3e;
constexpr int ELEM_SERVO_ENABLE = 0x3f;
constexpr int ELEM_SERVO_JOG = 0x40;
constexpr int ELEM_SERVO_STOP = 0x41;// ST 功能块/函数调用：双击配置（POU 名 + FB 实例名 + 形参映射）。编译为一个
// INT_ST_CALL 描述 Op（映射超长时续行），由运行时/链接器在加载期内联展开。
constexpr int ELEM_ST_CALL = 0x42;
// RS 复位优先触发器（Set/Reset 合一）：EN（本级梯级供电）时 SET 置位 Q、
// RESET 复位 Q，同时有效时复位优先。锁存状态在每个盒自己的实例位里保持
//（FB 实例语义，见 intcode.cpp ELEM_RS）；Q 操作数只是每次扫描被赋值的
// 下游变量 —— 多只盒共用同一 Q 变量时各自独立，与 CODESYS 的 RS FB 同口径。
constexpr int ELEM_RS = 0x43;
// 跳转/标签/返回（信捷指令树的"跳转至标签 / 返回到 POU 调用位置"）：
//   ELEM_JMP 线圈供电时跳到同名 ELEM_LBL 所在位置（跳过的梯级本周期不执行）；
//   ELEM_LBL 只登记位置不产码；ELEM_RET 线圈供电时跳到程序末尾结束本次扫描。
// 编译为 INT_JMP_IF_BIT_SET（literal=目标 Op 下标，前向引用在生成完毕后回填）。
constexpr int ELEM_JMP = 0x44;
constexpr int ELEM_LBL = 0x45;
constexpr int ELEM_RET = 0x46;
// 类型转换框（CODESYS 工具箱的 ConversionBox）。对侧不是独立元件：它把框的
// 类型名写成 "<源>_TO_<目标>"（NWLEditor.ProcessConversionBox），走普通 InsertBox。
// 我方元件只存源/目标两个类型名，框体标题由它们拼出，产码直接发共享 IR 的转换
// Op（INT_ITOR / INT_RTOI / INT_ZEXT / INT_SEXT / 字符串与时间族那几个）。
// 之所以不照抄"名字即代码"：LD 编译器（ladder.dll）不链 stengine，认不出
// ParseIecConvName 的拼法；把类型拆成两个字段，判据只有一张静态表（IEC 基本
// 类型是固定事实，不随工程漂移）。
constexpr int ELEM_CONV = 0x47;
// 执行块（CODESYS 的 Execute Box / InsertSTBox）：盒内一段自由 ST，按所在梯级的
// 供电执行。对侧是一个 BoxType=EXECUTE 的盒子（Common.EXECUTEBOX_TYPE），文本住在
// 盒子自己的实现对象里（STSnippetEditor），EN/ENO 由 "eneno" 参数带出。
// 我方只存代码文本 + noEN；产码期发 INT_EXEC_ST 描述 Op（代码按块带出），
// 由编辑器保存前用 stengine 编成真实 Op 就地替换 —— 装载期与运行时零改动。
// 之所以不在 ladder.dll 里直接编：该模块不链 stengine（与 ELEM_CONV 的注释同因）。
constexpr int ELEM_EXEC = 0x48;
// 盒内 ST 代码上限。CODESYS 的 snippet 没有硬上限，但我们的存档/文本行是定长字段；
// 4 KB 足够写一段中等长度的语句序列，超出在对话框里拒绝并提示拆分。
constexpr int EXEC_CODE_LEN = 4096;
#define CASE_LEAF \
        case ELEM_PLACEHOLDER: \
        case ELEM_COMMENT: \
        case ELEM_COIL: \
        case ELEM_CONTACTS: \
        case ELEM_TON: \
        case ELEM_TOF: \
        case ELEM_RTO: \
        case ELEM_CTD: \
        case ELEM_CTU: \
        case ELEM_CTC: \
        case ELEM_RES: \
        case ELEM_ONE_SHOT_RISING: \
        case ELEM_ONE_SHOT_FALLING: \
        case ELEM_EQU: \
        case ELEM_NEQ: \
        case ELEM_GRT: \
        case ELEM_GEQ: \
        case ELEM_LES: \
        case ELEM_LEQ: \
        case ELEM_ADD: \
        case ELEM_SUB: \
        case ELEM_MUL: \
        case ELEM_DIV: \
        case ELEM_MOD: \
        case ELEM_SHL: \
        case ELEM_SHR: \
        case ELEM_ROL: \
        case ELEM_ROR: \
        case ELEM_AND: \
        case ELEM_OR: \
        case ELEM_XOR: \
        case ELEM_NOT: \
        case ELEM_NEG: \
        case ELEM_MOVE: \
        case ELEM_SHORT: \
        case ELEM_OPEN: \
        case ELEM_SHIFT_REGISTER: \
        case ELEM_LOOK_UP_TABLE: \
        case ELEM_RANGE: \
        case ELEM_SERVO_MOVE: \
        case ELEM_SERVO_HOME: \
        case ELEM_SERVO_ENABLE: \
        case ELEM_SERVO_JOG: \
        case ELEM_SERVO_STOP: \
        case ELEM_ST_CALL: \
        case ELEM_RS: \
        case ELEM_CONV: \
        case ELEM_EXEC: \
        case ELEM_JMP: \
        case ELEM_LBL: \
        case ELEM_RET:

struct ElemSubcktParallel;

struct ElemComment {
    char    str[MAX_COMMENT_LEN];
};

struct ElemContacts {
    char    name[MAX_NAME_LEN];
    BOOL    negated;
    BOOL    rising;
    BOOL    falling;
};

// ELEM_ONE_SHOT_RISING / FALLING：CODESYS 的 R_TRIG / F_TRIG（标准库 FB，画成
// 指令盒：CLK 入、Q 出，框体上方是实例名）。方块的触发源就是梯级能流本身
//（CLK 顶上梯级行，见 BoxFirstPinOnRung），固定无 EN/ENO —— CODESYS 里
// R_TRIG/F_TRIG 插入时就没有 EN/ENO 那一行。
// name = 实例名（自动编号 R_TRIG_1/F_TRIG_1…）：边沿状态位按它命名
//（$trig_<tag>_<name>，见 intcode.cpp），重名即共享边沿状态。
struct ElemOneShot {
    char    name[MAX_NAME_LEN];    // 实例名（"R_TRIG_1"/"F_TRIG_1"…）
};

struct ElemCoil {
    char    name[MAX_NAME_LEN];
    BOOL    negated;
    BOOL    setOnly;
    BOOL    resetOnly;
    // 边沿检测线圈 -(P)- / -(N)-（IEC 61131-3 §9 的 edge-detecting coil）：
    // 只在该梯级能量**跳变**的那一拍把目标位置一个周期，其余时刻清零。
    // 与上面三个标志互斥（四种线圈形态是单选，对话框里是同一组单选按钮）。
    // 实现走"上次能量"隐藏位（与 OSR/OSF 元件同机制），见 intcode.cpp 的
    // ELEM_COIL 分支：状态跨周期保持，因此不能用 $scratch 一类临时名。
    BOOL    rising;
    BOOL    falling;
};

struct ElemTimer {
    char    name[MAX_NAME_LEN];
    char    delay[MAX_NAME_LEN];
};

struct ElemReset {
    char    name[MAX_NAME_LEN];
    int     noEN;           // 1 = without EN/ENO variant (CODESYS box modifier)
};

// ENO 说明（重要，不要再加回 eno 实参字段）：
// LDmicro 的产码里一条梯级只有一个能量位（$rung_top），串联成员原地读改写
// 同一个位，**不存在"每个方块一个输出位"这回事**。曾给四族加过 `eno` 输出
// 实参（位变量名），但它在 intcode.cpp 里只有 INT_COPY_BIT_TO_BIT 的**写**、
// 没有任何一条 Op 把它当**源**读 —— 画布上 ENO→EN 那根线是装饰性的。
// 现在它看起来"能用"，只是因为数学族/MOVE 不改写能量位，$rung_top 穿过方块
// 不变，下游恰好吃到等值 —— 巧合相等。链上换 TON/比较/计数器即分叉，ENO 成
// 与梯级当前状态无关的陈旧位。
// CODESYS 语义下 ENO 就是"本框的输出能量"，在本引擎里等价于 $rung_top 本身，
// 故**不再单独立一个存储位**：画布仍画 ENO 引脚（它就是能量出线），
// 但不带实参小方块。需要"框执行过"的可复用信号请用比较族的判定结果位。
// noEN：1 = 无 EN/ENO 版本（首行仅类型名，能量线穿过框缘，CODESYS 式）。
//       noEN=1 时该框不吃能量门控、也不改写能量线（直通），四族口径一致。
// Scope (CODESYS-accurate): EN/ENO is a *box modifier*, not a property of the
// instruction. CODESYS inserts an EN/ENO box by default and lets the Ladder >
// EN/ENO menu add/remove the modifier on any box, so "without EN/ENO" is legal
// for operators, functions and FB instances alike - it is NOT limited to
// functions. The field therefore exists on every element whose box draws an
// EN/ENO row: math / cmp / move / range + RES / RS / LUT. Elements whose only
// trigger IS the rung power flow (timers, counters, shift register, servo,
// ST_CALL) cannot lose EN/ENO: deleting the row would also delete their IN/CLK,
// so they keep the modifier and report it via EditorServices::TakeNoEnNotice().
struct ElemMove {
    char    src[MAX_NAME_LEN];
    char    dest[MAX_NAME_LEN];
    int     noEN;           // 1 = 无 EN/ENO 版本（首行仅类型名，能量线穿过框缘，CODESYS 式）
};

// F2 (CODESYS): upper bound of extra (beyond op1/op2) inputs an extensible
// box may carry -- CODESYS caps operand counts per type; we cap the chain at 4
// extras (6 inputs total), plenty for real arithmetic chains.
constexpr int MAX_BOX_EXTRA_INS = 4;

struct ElemMath {
    char    op1[MAX_NAME_LEN];
    char    op2[MAX_NAME_LEN];
    char    dest[MAX_NAME_LEN];
    int     noEN;           // 1 = 无 EN/ENO 版本
    // F2 (CODESYS NWLBoxCell.cs:203-243): extensible inputs. The associative
    // operators (ADD/MUL/AND/OR/XOR) may carry extra input operands beyond
    // op1/op2 -- drawn as a "(-" bracket with a "+" hot zone on the box edge
    // (CODESYS DrawExtensibleInputParenthesis / ExecuteInsertInputCommand),
    // removed with Del while count > 2, folded as a pin group (F3). intcode
    // chains them as dest = dest OP extra[i]. ElemLeaf is malloc'd
    // (AllocLeaf): every allocation point must zero these explicitly.
    int     extraCount;     // 0..MAX_BOX_EXTRA_INS
    int     extraFold;      // F3: 1 = extra-input group drawn folded
    char    extraIn[MAX_BOX_EXTRA_INS][MAX_NAME_LEN];
};

struct ElemCmp {
    char    op1[MAX_NAME_LEN];
    char    op2[MAX_NAME_LEN];
    int     noEN;           // 1 = 无 EN/ENO 版本
};

struct ElemCounter {
    char    name[MAX_NAME_LEN];
    char    max[MAX_NAME_LEN];
};

struct ElemShiftRegister {
    char    name[MAX_NAME_LEN];
    int     stages;
};

struct ElemLookUpTable {
    char    dest[MAX_NAME_LEN];
    char    index[MAX_NAME_LEN];
    int     count;
    BOOL    editAsString;
    SWORD   vals[MAX_LOOK_UP_TABLE_LEN];
    int     noEN;           // 1 = without EN/ENO variant (CODESYS box modifier)
};

struct ElemRange {
    char    max[MAX_NAME_LEN];
    char    min[MAX_NAME_LEN];
    char    base[MAX_NAME_LEN];
    char    op[MAX_NAME_LEN];
    int     noEN;           // 1 = 无 EN/ENO 版本
};

struct ElemServo {
    char    name[MAX_NAME_LEN];     // 实例名（MC 式：SERVO_MOVE_1…，框体上方显示）
    char    axis[MAX_NAME_LEN];     // axis number "0".."7" (must be a number)
    char    abs[MAX_NAME_LEN];      // MOVE: '1' absolute / '0' relative; ENABLE: '1' enable / '0' disable
    char    position[MAX_NAME_LEN]; // MOVE: variable name or number
    char    speed[MAX_NAME_LEN];    // JOG/MOVE: variable name or number (may be negative for JOG)
    char    acc[MAX_NAME_LEN];      // JOG/MOVE: variable name or number
    char    dec[MAX_NAME_LEN];      // JOG/MOVE: variable name or number
    // 伺服指令 = CODESYS SoftMotion 的 MC_* 功能块实例（MC_MoveAbsolute_1…）：
    // name 是实例名，显示/编辑/存档同 RS，边沿状态位按它命名（$sv_<tag>_<name>）
};

// ELEM_ST_CALL：调用 ST FUNCTION_BLOCK / FUNCTION。mapping 为 "形参=实参,..."
// （实参必须是梯形图变量名，不支持字面量；FUNCTION 的返回值形参即 POU 名）。
constexpr int ST_CALL_MAPPING_LEN = 512;
struct ElemStCall {
    char    pou[MAX_NAME_LEN];              // 被调 POU 名
    char    instance[MAX_NAME_LEN];         // FB 实例名（FUNCTION 留空 = 自动前缀）
    char    mapping[ST_CALL_MAPPING_LEN];   // 形参映射 "pv=M0,q=Y1"
    // 输出连接（CODESYS: Set Output Connection / Ctrl+W）：存**输出引脚形参名**，
    // 空 = 默认（第一个输出引脚，能量原样传下去）。非空时本级梯级的能量去向改成
    // 该引脚的映射变量（见 intcode.cpp 的 ELEM_ST_CALL）。存形参名而不是行号：
    // 引脚表随目录与"隐藏默认参数"漂，行号会指错引脚。
    char    outPin[MAX_NAME_LEN];
    // 隐藏默认参数：开时方块只画映射里带实参的形参行（$wf_ 喂养线也算有实参），
    // 留空走缺省的形参不占行。纯显示属性 —— 代码生成读 mapping，不受影响。
    // 不能带类内初始化器：ElemLeaf 是 malloc 出来的（AllocLeaf），构造器不跑，
    // 带了反而给 ElemLeaf 生成出被删除的默认构造（栈上 ElemLeaf 直接编不过）。
    // 分配点（AddStCall/AddStCallFromInfo/LoadLeafFromBuffer）各自显式清零。
    BOOL    hideUnused;
};

// ELEM_RS：复位优先触发器。set/reset 为位输入实参，q 为位输出变量；
// 锁存由每盒自己的实例位保持（FB 实例语义），q 每次扫描被赋值。
// name = 实例名（CODESYS 的 RS 是带实例存储的功能块，插入自动编号 RS_1、
// RS_2…）。它显示在框体上方、双击会话框/框上文字可改，并且是产码锁存位的
// 键（$rs_<tag>_<name>，见 intcode.cpp 的 ELEM_RS）——两盒重名即共享锁存，
// 所以插入取空闲编号、粘贴走 RenameConflictingNames 避重。
struct ElemRS {
    char    name[MAX_NAME_LEN];   // 实例名（"RS_1"…）
    char    set[MAX_NAME_LEN];
    char    reset[MAX_NAME_LEN];
    char    q[MAX_NAME_LEN];
    int     noEN;           // 1 = without EN/ENO variant (CODESYS box modifier)
};

// ELEM_CONV：类型转换框。in/out 是引脚实参（IN / OUT），src/dst 是 IEC 基本
// 类型名（"BOOL"/"INT"/"REAL"/"STRING"…，大写、取自 LdConvType 那张静态表）。
// 框体标题由两者拼成 "<SRC>_TO_<DST>"，与 CODESYS 画出来的名字一致。
// 空 in 且没有喂养支路 = 没填，编译期报错（同 MOVE 的空操作数口径）。
struct ElemConv {
    char    in[MAX_NAME_LEN];
    char    out[MAX_NAME_LEN];
    char    src[MAX_NAME_LEN];
    char    dst[MAX_NAME_LEN];
    int     noEN;           // 1 = without EN/ENO variant (CODESYS box modifier)
};

// ELEM_EXEC：执行块。code 是盒内自由 ST（语句序列，不含 VAR 段也允许写 ——
// 编辑器把它整段包进合成 PROGRAM 交给 stengine，声明段自然生效）。
// noEN 与其它盒同义：1 = 去掉 EN/ENO 那一行，代码在梯级到达时照样执行。
// 与 ELEM_ST_CALL 的区别：后者是"调用一个已存在的 POU"，本元素是"就地写一段代码"，
// 不产生 POU、不占实例名，也不需要 POU 目录。
struct ElemExec {
    char    code[EXEC_CODE_LEN];
    int     noEN;           // 1 = without EN/ENO variant (CODESYS box modifier)
};

// ELEM_CONV 的类型表：IEC 61131-3 基本类型。转换框对话框只列这一张，产码只认它。
// 名字与 stengine 的 StBasicTypes 是同一组，但 ladder.dll 不链 stengine —— 这张表
// 是**静态语言事实**（位宽/符号性不随工程变），不是会漂移的第二张工程表。
// kind: 0 = 有符号整数 / 1 = 无符号整数·位串 / 2 = 实型 / 3 = BOOL /
//       4 = 字符串（bits 无意义）/ 5 = 日期时间族（int64 存毫秒）
struct LdConvType { const char *name; int bits; int kind; };

static inline const LdConvType *LdConvTypes(int *count)
{
    static const LdConvType kTypes[] = {
        { "BOOL",   1, 3 }, { "SINT",   8, 0 }, { "INT",   16, 0 }, { "DINT",  32, 0 },
        { "LINT",  64, 0 }, { "USINT",  8, 1 }, { "UINT",  16, 1 }, { "UDINT", 32, 1 },
        { "ULINT", 64, 1 }, { "BYTE",   8, 1 }, { "WORD",  16, 1 }, { "DWORD", 32, 1 },
        { "LWORD", 64, 1 }, { "REAL",  32, 2 }, { "LREAL", 64, 2 },
        { "STRING", 0, 4 }, { "WSTRING", 0, 4 },
        { "TIME",  64, 5 }, { "DATE",  64, 5 }, { "TOD",  64, 5 }, { "DT",    64, 5 },
    };
    if(count) *count = int(sizeof(kTypes) / sizeof(kTypes[0]));
    return kTypes;
}

static inline const LdConvType *LdConvTypeOf(const char *name)
{
    if(name == nullptr || name[0] == '\0') return nullptr;
    int n = 0;
    const LdConvType *t = LdConvTypes(&n);
    for(int i = 0; i < n; i++) {
        const char *a = t[i].name;
        const char *b = name;
        // IEC 标识符大小写不敏感（与 IntUtil::FindDeclaredType 同口径），
        // 但落盘/显示一律用表里的大写拼法
        for(;; a++, b++) {
            const char ca = (*a >= 'a' && *a <= 'z') ? char(*a - 'a' + 'A') : *a;
            const char cb = (*b >= 'a' && *b <= 'z') ? char(*b - 'a' + 'A') : *b;
            if(ca != cb) break;
            if(ca == '\0') return &t[i];
        }
    }
    return nullptr;
}

// ELEM_JMP / ELEM_LBL：跳转线圈与标签共用一个名字字段（标签名，如 "L1"）；
// ELEM_RET 无操作数（name 留空）。
struct ElemJmp {
    char    name[MAX_NAME_LEN];
};

constexpr int SELECTED_NONE = 0;
constexpr int SELECTED_ABOVE = 1;
constexpr int SELECTED_BELOW = 2;
constexpr int SELECTED_RIGHT = 3;
constexpr int SELECTED_LEFT = 4;
// Dropping a dragged element dead-centre on an existing same-family element
// = whole-element replacement (CODESYS Pos.Inside: contact over contact).
// Used for probing / drop markers only; on a hit DrawWidget lands through
// ReplaceSelectedElementAt / InsertLeafAsReplacementOf and does NOT go
// through the CanInsertAtSpot END/OTHER gate (replacement cares about
// family, not about whether the downstream can be wired).
constexpr int SELECTED_INSIDE = 5;

// Replacement family for the Pos.Inside drop (element drag or toolbox drag).
// 0 = no family. Same family swaps type/modifiers in-place while preserving operands.
static inline int ReplaceFamilyOf(int which)
{
    switch(which) {
        case ELEM_CONTACTS: return 1;
        case ELEM_COIL: return 2;
        case ELEM_TON: case ELEM_TOF: case ELEM_RTO: return 3;
        case ELEM_CTU: case ELEM_CTD: case ELEM_CTC: return 4;
        case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV: case ELEM_MOD: return 5;
        case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT: case ELEM_GEQ: case ELEM_LES: case ELEM_LEQ: return 6;
        default: return 0;
    }
}

static inline BOOL SameReplaceFamily(int a, int b)
{
    const int fa = ReplaceFamilyOf(a);
    return (fa != 0 && fa == ReplaceFamilyOf(b)) ? TRUEQ : FALSEQ;
}

// F2: which operators are extensible (CODESYS flags ADD/MUL and the bitwise
// associative operators extensible -- DrawExtensibleInputParenthesis only
// runs when the box has Extensible input cells). Chaining is semantic for
// exactly these families, so the cap is 0 for everything else (SUB/DIV/shifts
// are NOT associative and stay 2-input).
static inline int BoxExtraInputCap(int which)
{
    switch(which) {
        case ELEM_ADD: case ELEM_MUL:
        case ELEM_AND: case ELEM_OR: case ELEM_XOR:
            return MAX_BOX_EXTRA_INS;
        default:
            return 0;
    }
}
struct ElemLeaf {
    int     selectedState;
    BOOL    poweredAfter;
    union {
        ElemComment         comment;
        ElemContacts        contacts;
        ElemCoil            coil;
        ElemTimer           timer;
        ElemReset           reset;
        ElemMove            move;
        ElemMath            math;
        ElemCmp             cmp;
        ElemCounter         counter;
        ElemShiftRegister   shiftRegister;
        ElemLookUpTable     lookUpTable;
        ElemRange           range;
        ElemServo           servo;
        ElemStCall          stCall;
        ElemRS              rs;
        ElemOneShot         oneShot;
        ElemConv            conv;
        ElemExec            exec;
        ElemJmp             jmp;
    }       d;
    // B-4: element-level breakpoint (CODESYS BreakPointList hangs breakpoints
    // off the element; the rung-level flag lives on ElemSubcktSeries and stays
    // independent). Appended at the end on purpose so every existing member
    // keeps its offset. Fresh leaves are zeroed by AllocLeaf, DeepCopy's
    // whole-leaf memcpy carries it, and the JSON side stores a sparse
    // "Breakpoint" key (written only when set).
    // breakpointOff = 禁用态（CODESYS BreakPointList 的 Enable/Disable）：
    // 标记还在、画布上画空心，但仿真不停在它上面。
    BOOL    breakpoint{false};
    BOOL    breakpointOff{false};
};

struct ElemSubcktSeries {
    struct {
        int     which;
        union {
            void                   *any;
            ElemSubcktParallel     *parallel;
            ElemLeaf               *leaf;
        } d;
    } contents[MAX_ELEMENTS_IN_SUBCKT];
    int count;
    // 网络（梯级）级元数据：只有作为梯级的 depth-0 串联电路会用到，嵌套的串联
    // 子电路恒为空。刻意挂在梯级结构上而不是 PlcProgram 的平行数组里——增删、
    // 上下移、复制粘贴都只是搬 rungs[] 指针，元数据自动跟着走。
    char    name[MAX_NAME_LEN];        // 程序段名称（表头 "程序段 N : " 之后）
    char    comment[MAX_COMMENT_LEN];  // 网络注释（表头下方单独一行）
    BOOL    collapsed{false};          // 折叠：只显示表头，不画网络体
    BOOL    commentShown{false};       // 注释行是否显示（可隐藏而不清空内容）
    // 禁用（CODESYS 的 Disable Network）：图形保留、能编辑，但**不参与编译**。
    // 与"整级注释"的分工：注释是把这一级换成注释元件（图形没了），禁用是保留
    // 逻辑原样、临时停用它——调试"这段是不是它的问题"时用，改回来不用重画。
    BOOL    disabled{false};
    // 书签/断点（CODESYS：BookmarkMgr / IHasModifiableBreakpoints，梯级粒度）。
    // bookmark = 书签编号（0 = 无；1..N 按全程序顺序发号，显示在表头左缘）；
    // breakpoint = 断点标记（仿真运行到该梯级首条 Op 前暂停，见 simulate.cpp）；
    // breakpointOff = 禁用态（CODESYS Enable/Disable Breakpoint）：标记保留、
    // 表头圆点画空心，仿真不停。与 collapsed 一样挂在梯级结构上：增删/移动/
    // 复制梯级时 DeepCopy 要带着走。
    int     bookmark{0};
    BOOL    breakpoint{false};
    BOOL    breakpointOff{false};
};

//---- P5b B1：支路进引脚（喂养模式的替代结构，2026-10-08）---------------------
// 并联的最后一个成员是"带喂养形参的指令盒"时（见 IsParallelFeedMode），每条腿
// 其实是各接盒子的一个输入引脚。B1 把这条"腿序↔引脚"映射落成显式结构：老工程
// 在装载出口由 $wf_ 字段折进（LdFeedPinsSync），新结构走并联对象的 "Feed" 稀疏键
// 存读。B1 是纯加法（结构只做镜像）；B2 起查询口 LdFeedPinsOf **结构优先**，
// 渲染/产码/编辑全读它，$wf_ 前缀不再当判据（只剩装载折叠与取号读字面量）；
// B3 删 $wf_ 协议后结构就是唯一来源。
//   · formal：目标引脚形参名（原生盒 = BoxBitInputPins 的表项；ST_CALL = mapping
//     左侧的形参名 —— 行号要 POU 目录才能换算，模型层推不出）；
//   · row：目标引脚行号；-1 = 待视图侧补（ST_CALL）。
constexpr int LD_FEED_MAX_LEGS = 16;
struct ElemFeedPin {
    int  row;
    char formal[MAX_NAME_LEN];
};

struct ElemSubcktParallel {
    struct {
        int     which;
        union {
            void                   *any;
            ElemSubcktSeries       *series;
            ElemLeaf               *leaf;
        } d;
    } contents[MAX_ELEMENTS_IN_SUBCKT];
    int count;
    // P5b B1：支路进引脚镜像（0 = 无喂养/老档缺键；AllocSubcktParallel 显式清零）。
    int          feedLegs;
    ElemFeedPin  feedPin[LD_FEED_MAX_LEGS];
};

struct McuIoInfo;

// I/O 类型（PlcProgramSingleIo::type）
constexpr int IO_TYPE_PENDING = 0;
constexpr int IO_TYPE_DIG_INPUT = 1;
constexpr int IO_TYPE_DIG_OUTPUT = 2;
constexpr int IO_TYPE_READ_ADC = 3;
constexpr int IO_TYPE_UART_TX = 4;
constexpr int IO_TYPE_UART_RX = 5;
constexpr int IO_TYPE_PWM_OUTPUT = 6;
constexpr int IO_TYPE_INTERNAL_RELAY = 7;
constexpr int IO_TYPE_TON = 8;
constexpr int IO_TYPE_TOF = 9;
constexpr int IO_TYPE_RTO = 10;
constexpr int IO_TYPE_COUNTER = 11;
constexpr int IO_TYPE_GENERAL = 12;
constexpr int IO_TYPE_VARIABLE_BIT = 13;
constexpr int NO_PIN_ASSIGNED = 0;// 梯级数上限（PlcProgram::rungs）
constexpr int MAX_RUNGS = 99;

// 元件操作数名的输入掩码（对话框里 QRegularExpressionValidator 用）。既允许普通
// 标识符（含 IEC 的 `.` 位后缀，如 Motor.Run），也允许直接地址（%IX0.0、%MW8_000、
// %QW1）。*这只是一层宽松的输入过滤* —— 真正的合法性由 codegen 的
// CheckOperandText / GetNameAndBit 判定，掩码不该比它们更严，否则用户连
// CODESYS 风格的 %I0.0 都打不进去。
constexpr const char *kOperandNamePattern =
    "[a-zA-Z0-9_%'-]+([.][0-9]+)*|%[IQM][XBWDL]?[0-9_]*([.][0-9]+)?";
struct PlcProgramSingleIo {
    char        name[MAX_NAME_LEN];
    int         type;
    int         pin;
};

constexpr int MAX_IO = 512;
struct PlcProgram {
    struct {
        PlcProgramSingleIo  assignment[MAX_IO];
        int                 count;
    }           io;
    McuIoInfo  *mcu;
    int         cycleTime;      // 扫描周期，单位**微秒**（QTimer 的间隔是毫秒，须 /1000）
    int         mcuClock;
    int         baudRate;
    ElemSubcktSeries *rungs[MAX_RUNGS];
    BOOL              rungPowered[MAX_RUNGS];
    int               numRungs;
};

//-----------------------------------------------
// For actually drawing the ladder logic on screen; constants that determine
// how the boxes are laid out in the window, need to know that lots of
// places for figuring out if a mouse click is in a box etc.

// dimensions, in characters, of the area reserved for 1 leaf element
constexpr int POS_WIDTH = 17;
constexpr int POS_HEIGHT = 3;// offset from the top left of the window at which we start drawing, in pixels
constexpr int X_PADDING = 35;
constexpr int Y_PADDING = 24;
class PlcCursor  {
    int left;
    int top;
    int width;
    int height;
};

//-----------------------------------------------
// The syntax highlighting style colours; a structure for the palette.

struct SyntaxHighlightingColours {
    ColorReferanceQ    bg;             // background
    ColorReferanceQ    def;            // default foreground
    ColorReferanceQ    selected;       // selected element
    ColorReferanceQ    op;             // `op code' (like OSR, OSF, ADD, ...)
    ColorReferanceQ    punct;          // punctuation, like square or curly braces
    ColorReferanceQ    lit;            // a literal number
    ColorReferanceQ    name;           // the name of an item
    ColorReferanceQ    rungNum;        // rung numbers
    ColorReferanceQ    comment;        // user-written comment text

    ColorReferanceQ    bus;            // the `bus' at the right and left of screen

    ColorReferanceQ    simBg;          // background, simulation mode
    ColorReferanceQ    simRungNum;     // rung number, simulation mode
    ColorReferanceQ    simOff;         // de-energized element, simulation mode
    ColorReferanceQ    simOn;          // energzied element, simulation mode
    ColorReferanceQ    simBusLeft;     // the `bus,' can be different colours for
    ColorReferanceQ    simBusRight;    // right and left of the screen

    // 符号/方块填充类颜色：原先散在 draw.cpp 里写死成 CODESYS 浅蓝，亮暗两套
    // 主题必须各自给值，故收进配色表（注意：新增字段只能追加在末尾）
    ColorReferanceQ    boxFill;        // 指令方块体、触点竖杆、线圈弧带的填充
    ColorReferanceQ    boxBorder;      // 上述元素的边框
    ColorReferanceQ    slotFill;       // 引脚输入/输出预留方块、仿真失电状态块
    ColorReferanceQ    chipBg;         // 运行值芯片底色
    ColorReferanceQ    chipText;       // 运行值芯片文字
    ColorReferanceQ    errText;        // 未声明变量波浪线（编辑器设置可覆盖）
    // 触点档的得电标记墨色（P/N 与常闭斜线，落在两杆之间的通电框上）。不能拿
    // simBg(画布底色)或写死的黑当反白 —— 暗色主题的得电蓝是亮天蓝，黑墨压在上面
    // 就是"高亮时字变黑"，那一档要白墨。线圈弧内的标记不并入这一档：亮色原本
    // 就是白，并进来会顺手动掉没人抱怨过的亮色外观（见 draw.cpp 的 ELEM_COIL）。
    ColorReferanceQ    simMark;        // 在线得电态触点标记的墨色（亮=黑、暗=白）
};
extern SyntaxHighlightingColours HighlightColours;

//-----------------------------------------------
// Processor definitions. These tables tell us where to find the I/Os on
// a processor, what bit in what register goes with what pin, etc. There
// is one master SupportedMcus table, which contains entries for each
// supported microcontroller.

struct McuIoPinInfo {
    char    port;
    int     bit;
    int     pin;
};

struct McuAdcPinInfo {
    int     pin;
    BYTE    muxRegValue;
};

constexpr int ISA_AVR = 0x00;
constexpr int ISA_PIC16 = 0x01;
constexpr int ISA_ANSIC = 0x02;
constexpr int ISA_INTERPRETED = 0x03;
constexpr int ISA_ARDUINO = 0x04;
constexpr int MAX_IO_PORTS = 10;
constexpr int MAX_RAM_SECTIONS = 5;
struct McuIoInfo {
    char            *mcuName;
    char             portPrefix;
    DWORD            inputRegs[MAX_IO_PORTS];         // a is 0, j is 9
    DWORD            outputRegs[MAX_IO_PORTS];
    DWORD            dirRegs[MAX_IO_PORTS];
    DWORD            flashWords;
    struct {
        DWORD            start;
        int              len;
    }                ram[MAX_RAM_SECTIONS];
    McuIoPinInfo    *pinInfo;
    int              pinCount;
    McuAdcPinInfo   *adcInfo;
    int              adcCount;
    int              adcMax;
    struct {
        int             rxPin;
        int             txPin;
    }                uartNeeds;
    int              pwmNeedsPin;
    int              whichIsa;
    BOOL             avrUseIjmp;
    DWORD            configurationWord;
};
#include "intcode.h"
#include <QStringList>
//-----------------------------------------------
/// 元件属性对话框（原全局 Show*Dialog 函数族收口于此）
// ST_CALL 可调用 POU 目录：编辑器在 ST 源加载/变更后注入（SetStCallCatalog），
// 供 ST_CALL 插入/编辑对话框展示 POU 列表与形参接口（对话框在梯形图库内，
// 无法直接访问 stengine）。
// 纯数据（无成员函数），跨 DLL 按值/引用传递，不需要 LD_EXPORT——ldmicro.h
// 里也还看不到 export.h 的宏。
// 一个形参：名字 + 数据类型 + 段（VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT）+ 注释。
// 注释由 common::StDecl 从 POU 声明源码里抽出，输入助手的接口面板用它。
struct StCallParamInfo {
    QString name;
    QString type = QStringLiteral("BOOL");
    QString dir;      // VAR_INPUT / VAR_OUTPUT / VAR_INPUT_OUT
    QString comment;
};
// 结构化操作数候选（输入助手的类型/地址列与作用域分组）：宿主经
// SetOperandTableCallback 给 C 结构（export.h 的 LdOperandEntry），库内
// 转成这份 QString 形态给对话框；纯名表（OperandWords）转换来时 type/addr
// 为空、local=-1（未知）—— 助手据此不分组、地址列空白。
struct LdOperandCandidate {
    QString name;
    QString type;
    QString addr;
    int local = -1;   // 1 局部 / 0 全局 / 2 关键字；-1 = 未知
};
// 输入助手的类型过滤（可选）：候选带类型（结构化表）时，对话框多一个"类型"
// 下拉，把候选按 type 收窄。type 非空 = 按它**预选**（编辑点知道期望类型时给，
// 例如盒实例名单元格给块类型）；纯名表（type 全空）不显示下拉。
struct LdOperandFilter {
    QString type;   // 预选类型（空 = 全部类型）
};
struct StCallPouInfo {
    QString name;
    bool isFunctionBlock = false;
    QStringList inputs;   // FB: VAR_INPUT 名；FUNCTION: 可传入形参（全部 VAR）
    QStringList outputs;  // FB: VAR_OUTPUT 名；FUNCTION: 单元素 = 返回值名
    QStringList inOuts;   // FB: VAR_IN_OUT 名
    // ---- 输入助手（CODESYS 调用助手）额外需要的字段 ----
    QString library = QStringLiteral("Standard");  // 所属库（树的顶层）
    QString group;                                 // 库内分组（Bistable/Timers/…）
    QString doc;                                   // 文档面板正文
    QString version;                               // "初始"列：库, 版本 (厂商)
    int     insertCmd = 0;   // 非 0：内置元件，落地走 ProcessMenu；0：ST 调用盒
    // 该名字在运行时/链接期真的能解析成 POU（工程 POU、内置库 POU、stengine
    // 内建函数）。insertCmd != 0 且这里为 false = 只有专属梯形图元件（ADD/
    // MOVE/CONV/RE/FE…），名字查不到 —— ST_CALL 的 POU 下拉必须滤掉，否则
    // 用户选中后只会得到一条链接期"查无此 POU"。
    bool    callable = false;
    // Project-owned POU (not an imported library): the "POU" category and its
    // filtering key off this data anchor, NOT the library text (that is
    // tr("Project POUs"), which follows the UI language - matching on it in
    // the library would drop the whole category on an English UI).
    bool    isProjectPou = false;
    QString retType;                               // FUNCTION: return type text
                                                   // (empty for FB); the shared
                                                   // realness source for both the
                                                   // compiler and the FBD menu.
    QList<StCallParamInfo> params;                 // 带类型/段/注释的完整接口
};

class Dialogs {
public:
    Dialogs() = delete;
    static void ShowCommentDialog(char *comment);
    static void ShowContactsDialog(BOOL *negated, BOOL *rising, BOOL *falling, char *name);
    // 五种线圈形态同一组单选：普通 / 取反 / 置位 / 复位 / 上升沿 -P- / 下降沿 -N-
    static void ShowCoilDialog(BOOL *negated, BOOL *setOnly, BOOL *resetOnly,
                               BOOL *rising, BOOL *falling, char *name);
    static void ShowTimerDialog(int which, char *delay, char *name);
    static void ShowCounterDialog(int which, char *count, char *name);
    // 对话框不再收/回 eno 实参：ENO 在 LD 里就是能量出线（$rung_top），
    // 没有可落地的独立存储位。理由见上面 ElemMove 上方的说明。
    static void ShowMoveDialog(char *dest, char *src);
    // 执行块：盒内自由 ST。与 CODESYS 的 STSnippetControl 同口径 —— 代码就是
    // 这段文本本身，没有形参表；EN/ENO 修饰符一并在这里给（菜单也能改）。
    static BOOL ShowExecBoxDialog(ElemLeaf *l);
    // 类型转换框：只挑源/目标类型与两个操作数；EN/ENO 的有无在插入时就定了
    // （与 MOVE 同口径，见 AddConv 里的 IsInsertWithoutEn）
    static void ShowConvDialog(char *src, char *dst, char *in, char *out);
    static void ShowRsDialog(char *set, char *reset, char *q, char *name,
                             BOOL noEn = FALSEQ);
    static void ShowCmpDialog(int which, char *op1, char *op2);
    static void ShowRangeDialog(char* max,char* min,char* base,char* op);
    static void ShowMathDialog(int which, char *dest, char *op1, char *op2);
    static void ShowShiftRegisterDialog(char *name, int *stages);
    static void ShowLookUpTableDialog(ElemLeaf *l);
    static void ShowResetDialog(char *name);
    static BOOL ShowServoDialog(int *which, ElemLeaf *l);
    static BOOL ShowStCallDialog(ElemLeaf *l);
    // 输出连接引脚选择（CODESYS: Set Output Connection / Ctrl+W）。pins[0] 是
    // "默认"项，回传的是列表下标（*out）。列表由 Circuit::SetStCallOutputConn 生成
    static BOOL ShowStCallOutPinDialog(const QStringList& pins, int cur, int* out);
    // CODESYS 式"输入助手"：从库/分组/条目目录里挑一个可插入对象
    static BOOL ShowInsertAssistant(const QList<StCallPouInfo>& cat,
                                    StCallPouInfo* out,
                                    QWidget* parent = nullptr);
    // 操作数版输入助手（CODESYS NWLTextCell 的 "..." → InputAssistant 的
    // Variables 分类）：就地编辑一个操作数/实例名文本单元时，从符号表候选里
    // 搜着选一个。entries 为空（宿主没装操作数词表回调）时退化为普通文本输入框，
    // 不让 "..." 变成"点了没反应"。候选带类型/地址/作用域（输入助手的
    // "地址列"与"局部/全局分离"两个开关据此生效；纯名表 type/addr 为空、
    // local=-1，助手不分组、地址列空白）。
    static BOOL ShowOperandAssistant(
        const QVector<LdOperandCandidate>& entries,
        const QString& title, const QString& cur, QString* out,
        QWidget* parent = nullptr);
    // 带类型过滤的重载（编辑点知道期望类型时给 filter.type；见 LdOperandFilter）
    static BOOL ShowOperandAssistant(
        const QVector<LdOperandCandidate>& entries,
        const QString& title, const QString& cur, QString* out,
        QWidget* parent, const LdOperandFilter& filter);
    static void ShowConfDialog(void);
    static BOOL ShowSimpleDialog(QString title, int boxes, QStringList labels,
        DWORD numOnlyMask, DWORD alnumOnlyMask, DWORD fixedFontMask, char **dests,
        int nameIdx = -1, int descIdx = -1, char before = 0,
        int nameIdx2 = -1, int descIdx2 = -1, char before2 = 0);
    /// 模态执行对话框（桥接回调接管时走回调）
    static int Exec(QDialog* dlg);
};

/// 杂项工具（原全局函数）：错误提示 / 调试输出 / IO 类型描述
class LdUtil {
public:
    LdUtil() = delete;
    static void Error(char *str, ...);
    static void Error(const char *str, ...);
    // Translated-text version: tr()/QObject::tr() return QString directly; don't hand-convert to
    // char* at call sites. The implementation converts the QString to UTF-8 and feeds the same
    // DiagFormat (vsnprintf is UTF-8-byte transparent; high bytes don't collide with '%').
    // varargs arguments are the same as the char* version.
    static void Error(QString str, ...);
    // 致命诊断：与 Error 走同一采集通道，但额外置失败标志。分界是"继续产码是不是
    // 错程序"——越界被挡掉的 Op、位号回绕、常量溢出、定时器时基越界、ST_CALL 映射
    // 被截断都算致命；空梯级/注释梯级只是提示（空工程本身是合法程序）。
    // 原移植版只 fprintf(stderr)，WIN32 GUI 子系统里没人看得见，编译期报错全哑。
    static void Fatal(const char *str, ...);
    static void Fatal(QString str, ...);
    static void ResetDiagnostics();
    static bool HasFatal();
    // 把文本收进定长字段：超长时报一条可见诊断再截断（截断不当成功处理）。
    // 各属性对话框原先各自 strncpy(...,16)/(...,20)，比字段真实宽度（MAX_NAME_LEN）
    // 窄得多，于是"拖进来的长名字变量，双击确认后就被重绑成另一个名字"。拼法与
    // 上限只留这一份，对话框不许再自己写一份。
    static void CopyBack(char *dst, size_t cap, const char *src);
    // 采集到的诊断文本，每项一行、致命行带 "致命: " 前缀。返回内部缓冲，只在下一次
    // ResetDiagnostics 之前有效。
    static const char *Diagnostics();
    // 带坐标的诊断：每行 "rung\t致命\t文本"（rung 1 基，0 = 与该级无关）。
    // 产码期由 IntCodeBuilder 在每个梯级开头登记（SetDiagRung），采集时自动带上。
    static const char *DiagnosticsEx();
    // 登记"当前在第几级"：只有产码循环知道这件事，所以由它设置、DiagAdd 读取。
    static void SetDiagRung(int rung);
    static void dbp(char *str, ...);
    static char *IoTypeToString(int ioType);
};

/// 多语言翻译入口（原全局 _ 函数；语言表见 lang.cpp）
/// 编辑器（exe）侧的 --selftest 也要直接喂译文验格式符护栏，所以必须导出。
class LD_EXPORT Lang {
public:
    Lang() = delete;
    static char *Tr(const char *in);
};

constexpr int DISPLAY_MATRIX_X_SIZE = 32;
constexpr int DISPLAY_MATRIX_Y_SIZE = 512;// miscutil.cpp
#define oops() { \
        LdUtil::Error(Lang::Tr("Internal error at line %d file '%s'\n"), __LINE__, __FILE__); \
        exit(1); \
    }

//-----------------------------------------------------------------------------
// 指令盒（InsnBox）的"可喂养位输入"：CODESYS 里功能块的 BOOL 形参，选中它引
// 脚上的线再加一枚 Contact，这个形参就变成一条独立支路供电（落地见
// Circuit::AddBoxInputBranch）。下面这组工具是这条链路**唯一**的判定来源 ——
// 渲染（draw.cpp）、改结构（circuit.cpp）、产码（intcode.cpp）三处共用；任何
// 一处私自再写一份，迟早出现"画出来的支路和产出来的码对不上"。
//
// 约定：
//  · 行号 = InsnBoxSpec 的 ins 下标；行 0 恒为梯级连接行（EN/IN），不参与喂养
//    （去掉 EN/ENO 后第一个 BOOL 引脚顶上来的方块同此：见 BoxFirstPinOnRung）；
//  · formal 必须与 InsnBoxSpec 里 ins[i].first **逐字一致** —— 渲染靠它在引
//    脚表里反查行号，对不上支路就画到错误的一行；
//  · 某形参文本以 "$wf_" 开头 = 该输入已被喂养：支路结果写进这个临时位，功能
//    块读它。临时位名带程序内唯一的整数，见 Circuit 侧的分配逻辑；
//  · 只列**位**输入。数值参数（PT/PV、运算操作数、RANGE/SERVO 的数值引脚）
//    一律不可喂养 —— 把位线接到时间/数值参数上产码必错。
//-----------------------------------------------------------------------------
struct BoxBitPin { int row; const char *formal; };

static inline BOOL BoxNameIsWf(const char *s)
{
    return (s != nullptr) && s[0] == '$' && s[1] == 'w' && s[2] == 'f' && s[3] == '_';
}

// 「去掉 EN/ENO 后第一个 BOOL 输入引脚就落在梯级线上」的方块 —— CODESYS 的摆
// 法：块元素去掉 EN/ENO 后，EN/ENO 那一行整个消失，第一个 BOOL 输入引脚顶到梯
// 级线上，梯级线直接接进这个引脚（该引脚不再有自己的实参方块），块的 BOOL 输出
// 接着把梯级线带向右方。落地差别只有两处：引脚表行号比常态小 1（行 0 = 梯级连
// 接行，不参与喂养），类型名改画到框体上方而不是行 0。
// 只有"首个输入引脚是 BOOL 源"的方块能这么摆：目前是 RS 的 SET。数值输入型
// 的 noEN 家族（比较/数学/传送/RANGE/LUT）首引脚是数值实参，不能当梯级连接点；
// RES 的 VAR 是"被复位的目标"而不是源，两者都保留原来的空能量行摆法。
static inline BOOL BoxFirstPinOnRung(int which, const ElemLeaf *leaf)
{
    if(leaf == nullptr) return FALSEQ;
    if(which == ELEM_RS) return leaf->d.rs.noEN ? TRUEQ : FALSEQ;
    // R_TRIG / F_TRIG（CODESYS 单触发 FB）：CLK 就是梯级线接进来的那一位，
    // 固定无 EN/ENO 那一行（CODESYS 里这两个 FB 插入时就没有）
    if(which == ELEM_ONE_SHOT_RISING || which == ELEM_ONE_SHOT_FALLING) return TRUEQ;
    return FALSEQ;
}

// Pointer to the per-family noEN flag, or nullptr when the element has no such
// modifier. Single source of truth: BoxNoEn / BoxEnPinIsGate here and
// Circuit::NoEnStateOf / ToggleSelectedNoEn all read through this switch, so the
// applicability list cannot drift between drawing and the menu command.
static inline const int *BoxNoEnField(int which, const ElemLeaf *leaf)
{
    if(leaf == nullptr) return nullptr;
    switch(which) {
        case ELEM_RS:            return &leaf->d.rs.noEN;
        case ELEM_RES:           return &leaf->d.reset.noEN;
        case ELEM_MOVE:          return &leaf->d.move.noEN;
        case ELEM_CONV:          return &leaf->d.conv.noEN;
        case ELEM_EXEC:          return &leaf->d.exec.noEN;
        case ELEM_RANGE:         return &leaf->d.range.noEN;
        case ELEM_LOOK_UP_TABLE: return &leaf->d.lookUpTable.noEN;
        case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT:
        case ELEM_GEQ: case ELEM_LES: case ELEM_LEQ:
            return &leaf->d.cmp.noEN;
        case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV:
        case ELEM_MOD: case ELEM_SHL: case ELEM_SHR: case ELEM_ROL:
        case ELEM_ROR: case ELEM_AND: case ELEM_OR:  case ELEM_XOR:
        case ELEM_NOT: case ELEM_NEG:
            return &leaf->d.math.noEN;
        default:
            return nullptr;
    }
}

// Block inserted "without EN/ENO": the whole EN/ENO row disappears. The noEN flag
// is spread across the per-family element structs (ElemRs/ElemReset/ElemMove/
// ElemRange/ElemLookUpTable/ElemCompare/ElemMath); this collapses it into a single
// predicate shared by the output-side rung-wire decision.
static inline BOOL BoxNoEn(int which, const ElemLeaf *leaf)
{
    if(leaf == nullptr) return FALSEQ;
    // R_TRIG / F_TRIG 固定无 EN/ENO（CODESYS 默认形态，CLK 顶梯级行）
    if(which == ELEM_ONE_SHOT_RISING || which == ELEM_ONE_SHOT_FALLING) return TRUEQ;
    const int *p = BoxNoEnField(which, leaf);
    return (p != nullptr && *p) ? TRUEQ : FALSEQ;
}

// Does this box have any BOOL output pin -- i.e. **should a rung power wire be
// drawn out of it**. CODESYS has two kinds of block outputs: a BOOL output is the
// rung power wire (a plain wire segment with no argument box, cf. Q1 of the RS box
// in the reference drawing), a numeric output is a data pin (with an argument box,
// e.g. LastSN/Count). A box with **no BOOL output at all draws no outgoing wire**:
// once EN/ENO is removed the ENO row vanishes entirely, leaving only numeric pins
// -- that is exactly math/compare/MOVE/RANGE/LUT/RES (ENO *was* their power wire;
// with it gone there is no output to speak of).
// For any non-ST_CALL box the first BOOL output is always on row 0, so callers
// that get TRUEQ just draw on the existing outConnRow. ST_CALL's pin table comes
// from the POU catalog (StCallPins, carries no type info) so it is not part of
// this table -- it keeps drawing per the explicit choice (Set Output Connection /
// Ctrl+W, defaulting to the first output pin).
static inline BOOL BoxHasBoolOutput(int which, const ElemLeaf *leaf)
{
    if(leaf == nullptr) return FALSEQ;
    switch(which) {
        // Always have a BOOL output: timers/counters = Q (ET/CV are numeric pins);
        // shift register, servo = ENO
        case ELEM_TON: case ELEM_TOF: case ELEM_RTO:
        case ELEM_CTU: case ELEM_CTD: case ELEM_CTC:
        case ELEM_SHIFT_REGISTER:
        case ELEM_SERVO_MOVE: case ELEM_SERVO_HOME: case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:  case ELEM_SERVO_STOP:
            return TRUEQ;
        // RS: with EN/ENO the ENO is the outgoing wire; without it Q moves up
        // (Q is BOOL too) -- both layouts have a BOOL output
        case ELEM_RS:
            return TRUEQ;
        // R_TRIG / F_TRIG: Q 是 BOOL 输出，行 0 把梯级线带向右方
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING:
            return TRUEQ;
        // Only ENO is a BOOL output; removing EN/ENO leaves none
        case ELEM_RES:
        case ELEM_MOVE:
        case ELEM_CONV:
        case ELEM_EXEC:
        case ELEM_RANGE:
        case ELEM_LOOK_UP_TABLE:
        case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT:
        case ELEM_GEQ: case ELEM_LES: case ELEM_LEQ:
        case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV:
        case ELEM_MOD: case ELEM_SHL: case ELEM_SHR: case ELEM_ROL:
        case ELEM_ROR: case ELEM_AND: case ELEM_OR:  case ELEM_XOR:
        case ELEM_NOT: case ELEM_NEG:
            return BoxNoEn(which, leaf) ? FALSEQ : TRUEQ;
        // Pin table comes from the catalog with no type info: draw as before
        // (which output pin is the connection one is decided by StCallOutConnRow)
        case ELEM_ST_CALL:
            return TRUEQ;
        default:
            return FALSEQ;
    }
}

// F1 (CODESYS NWLEditor.cs:13201-13218): does this box's row-0 energy pin **act
// as an EN gate**? When that pin is FALSE the box is not enabled and its pin
// name / argument texts are drawn in the "off" colour (CODESYS draws them grey
// and keeps EN/ENO at full colour).
// Qualifying: the noEN families (RS/RES/MOVE/RANGE/LUT/compare/math) **while
// they still have EN**, plus ST_CALL (always gated).
// Excluded: timers/counters/shift/servo -- their row 0 is a functional input
// (IN/CU/CLK/start), not a gate; a low input must not grey the pin names
// (CODESYS keeps EN and IN as separate pins, we only have the latter).
static inline BOOL BoxEnPinIsGate(int which, const ElemLeaf *leaf)
{
    if(leaf == nullptr) return FALSEQ;
    // Pin table comes from the catalog with no type info: always gated
    if(which == ELEM_ST_CALL) return TRUEQ;
    // R_TRIG / F_TRIG row 0 is CLK, a functional input, not a gate
    if(which == ELEM_ONE_SHOT_RISING || which == ELEM_ONE_SHOT_FALLING) return FALSEQ;
    const int *p = BoxNoEnField(which, leaf);
    return (p != nullptr && !*p) ? TRUEQ : FALSEQ;
}

// 该指令盒的位输入引脚表（行 0 之后）。返回条数（可 > maxOut，此时只计数）
static inline int BoxBitInputPins(int which, const ElemLeaf *leaf,
                                  BoxBitPin *out, int maxOut)
{
    struct Ent { int which; int row; const char *formal; };
    static const Ent kEnts[] = {
        { ELEM_RS,  1, "SET"   },
        { ELEM_RS,  2, "RESET" },
        { ELEM_RES, 1, "VAR"   },
    };
    // 梯级行摆法：第一个 BOOL 引脚顶上行 0，其余引脚整体上移一行
    const int rowShift = BoxFirstPinOnRung(which, leaf) ? -1 : 0;
    int n = 0;
    for(const Ent &e : kEnts) {
        if(e.which != which) continue;
        const int row = e.row + rowShift;
        if(row <= 0) continue;   // 行 0 是梯级连接行，不参与喂养
        if(out != nullptr && n < maxOut) {
            out[n].row = row;
            out[n].formal = e.formal;
        }
        n++;
    }
    return n;
}

// 某个位输入引脚对应的定长形参字段（不可喂养的类型/行号返回 nullptr）
static inline char *BoxBitInputField(int which, ElemLeaf *leaf, int row)
{
    if(leaf == nullptr) return nullptr;
    // 梯级行摆法的方块：表里的行号整体上移了一行，取字段时补回来
    if(BoxFirstPinOnRung(which, leaf)) row++;
    switch(which) {
        case ELEM_RS:
            return (row == 1) ? leaf->d.rs.set
                 : (row == 2) ? leaf->d.rs.reset : nullptr;
        case ELEM_RES:
            return (row == 1) ? leaf->d.reset.name : nullptr;
        default:
            return nullptr;
    }
}

//-----------------------------------------------------------------------------
// 文本单元（CODESYS NWLTextCell）的可编字段定位 —— draw.cpp 的 m_textCells
// 登记 / 就地编辑提交两侧共用同一份表：登记决定"哪儿能点"，提交决定"往哪写"，
// 两处各写一份迟早变成"点了编辑框却写不进去"。
//
// kind 口径与 DrawWidget::TextCellHit::kind 一致：
//   0 = 盒类型名   1 = 盒实例名   2 = 输入引脚实参   3 = 输出引脚目标
//   4 = 触点/线圈操作数名（符号上方那行文字）
// idx  = 引脚行号（kind 2/3；= InsnBoxSpec 的 ins/outs 下标，行 0 = 能量行不登记）
// 返回**定长 char 缓冲**（容量 MAX_NAME_LEN），不可编的单元返回 nullptr。
// ST_CALL 不在这里：它的引脚实参住在 mapping 串里（形参=实参,…），
// 类型名/实例名是两个独立字段 —— 由 Circuit::EditStCallText 单独处理。
//-----------------------------------------------------------------------------
static inline char *BoxTextField(int which, ElemLeaf *leaf, int kind, int idx)
{
    if(leaf == nullptr) return nullptr;
    if(kind == 1) {          // 实例名（框体上方那行文字）
        switch(which) {
            case ELEM_TON: case ELEM_TOF: case ELEM_RTO:
                return leaf->d.timer.name;
            case ELEM_CTU: case ELEM_CTD: case ELEM_CTC:
                return leaf->d.counter.name;
            case ELEM_RS:
                return leaf->d.rs.name;
            case ELEM_SERVO_MOVE: case ELEM_SERVO_HOME:
            case ELEM_SERVO_ENABLE: case ELEM_SERVO_JOG: case ELEM_SERVO_STOP:
                return leaf->d.servo.name;
            case ELEM_ONE_SHOT_RISING: case ELEM_ONE_SHOT_FALLING:
                return leaf->d.oneShot.name;
            default:
                return nullptr;
        }
    }
    if(kind == 2) {          // 输入引脚实参
        switch(which) {
            case ELEM_TON: case ELEM_TOF: case ELEM_RTO:
                return (idx == 1) ? leaf->d.timer.delay : nullptr;   // PT
            case ELEM_CTU: case ELEM_CTD: case ELEM_CTC:
                return (idx == 1) ? leaf->d.counter.max : nullptr;   // PV
            case ELEM_RS: {
                // 无 EN/ENO（梯级行摆法）时行 0 是 SET、行 1 是 RESET，还原行偏移（同 BoxBitInputField）
                const int r = idx + (BoxFirstPinOnRung(which, leaf) ? 1 : 0);
                return (r == 1) ? leaf->d.rs.set
                     : (r == 2) ? leaf->d.rs.reset : nullptr;
            }
            case ELEM_RES:
                return (idx == 1) ? leaf->d.reset.name : nullptr;    // VAR
            case ELEM_MOVE:
                return (idx == 1) ? leaf->d.move.src : nullptr;      // IN
            case ELEM_CONV:
                return (idx == 1) ? leaf->d.conv.in : nullptr;       // IN
            case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT:
            case ELEM_GEQ: case ELEM_LES: case ELEM_LEQ:
                return (idx == 1) ? leaf->d.cmp.op1
                     : (idx == 2) ? leaf->d.cmp.op2 : nullptr;
            case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV:
            case ELEM_MOD: case ELEM_SHL: case ELEM_SHR: case ELEM_ROL:
            case ELEM_ROR: case ELEM_AND: case ELEM_OR:  case ELEM_XOR:
            case ELEM_NOT: case ELEM_NEG:
                if(idx == 1) return leaf->d.math.op1;
                if(which == ELEM_NOT || which == ELEM_NEG) return nullptr;   // 单目运算无 IN2
                if(idx == 2) return leaf->d.math.op2;
                // IN3..：扩展实参（行号 = 2 + 扩展下标，见 InsnBoxSpec）
                if(idx >= 3 && idx - 3 < MAX_BOX_EXTRA_INS &&
                   idx - 3 < leaf->d.math.extraCount)
                    return leaf->d.math.extraIn[idx - 3];
                return nullptr;
            case ELEM_LOOK_UP_TABLE:
                return (idx == 1) ? leaf->d.lookUpTable.index : nullptr;   // IDX
            case ELEM_SERVO_MOVE:
                return (idx == 1) ? leaf->d.servo.axis
                     : (idx == 2) ? leaf->d.servo.position
                     : (idx == 3) ? leaf->d.servo.speed
                     : (idx == 4) ? leaf->d.servo.acc
                     : (idx == 5) ? leaf->d.servo.dec
                     : (idx == 6) ? leaf->d.servo.abs : nullptr;
            case ELEM_SERVO_JOG:
                return (idx == 1) ? leaf->d.servo.axis
                     : (idx == 2) ? leaf->d.servo.speed
                     : (idx == 3) ? leaf->d.servo.acc
                     : (idx == 4) ? leaf->d.servo.dec : nullptr;
            case ELEM_SERVO_ENABLE:
                return (idx == 1) ? leaf->d.servo.axis
                     : (idx == 2) ? leaf->d.servo.abs : nullptr;   // STATE
            case ELEM_SERVO_HOME:
            case ELEM_SERVO_STOP:
                return (idx == 1) ? leaf->d.servo.axis : nullptr;      // AX
            // RANGE 的 IN 是 "op - base"、RNG 是 "min~max"、SHIFT 的 REG 是
            // "name[0..n]"：都是**渲染出来的复合文本**，没有单一对应字段 ——
            // 不登记（CODESYS 里它们同样不是单个可编操作数单元）。
            default:
                return nullptr;
        }
    }
    if(kind == 3) {          // 输出引脚目标
        switch(which) {
            case ELEM_RS:
                return (idx == 1) ? leaf->d.rs.q : nullptr;          // Q
            case ELEM_MOVE:
                return (idx == 1) ? leaf->d.move.dest : nullptr;     // OUT
            case ELEM_CONV:
                return (idx == 1) ? leaf->d.conv.out : nullptr;      // OUT
            case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV:
            case ELEM_MOD: case ELEM_SHL: case ELEM_SHR: case ELEM_ROL:
            case ELEM_ROR: case ELEM_AND: case ELEM_OR:  case ELEM_XOR:
            case ELEM_NOT: case ELEM_NEG:
                return (idx == 1) ? leaf->d.math.dest : nullptr;     // OUT
            case ELEM_LOOK_UP_TABLE:
                return (idx == 1) ? leaf->d.lookUpTable.dest : nullptr;
            default:
                return nullptr;
        }
    }
    if(kind == 4) {          // 触点/线圈的操作数名（符号上方那行文字）
        switch(which) {
            case ELEM_CONTACTS: return leaf->d.contacts.name;
            case ELEM_COIL:     return leaf->d.coil.name;
            default:            return nullptr;
        }
    }
    return nullptr;
}

// 该单元能不能就地编辑：登记（绘制侧）与命中（交互侧）都问这一处。
// 类型名（kind 0）只有 ST_CALL 能改（改被调 POU）；定时器/计数器的 "TON"/"CTU"
// 是家族名而不是独立字段，改它等于换元件，不在本轮范围。
static inline BOOL BoxTextCellEditable(int which, ElemLeaf *leaf, int kind, int idx)
{
    if(leaf == nullptr) return FALSEQ;
    if(kind == 0) return (which == ELEM_ST_CALL) ? TRUEQ : FALSEQ;
    if(which == ELEM_ST_CALL) return TRUEQ;      // 类型/实例/引脚实参全走 mapping
    return BoxTextField(which, leaf, kind, idx) != nullptr ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// Slot-kind hint the inline-edit write-back asks the symbol gate for (LD_OPER_HINT_*) -- item by
// item aligned with the Show*Dialog batch's hints passed to CheckOperandNames: declaring the same
// name as INT in a dialog and as BOOL in inline editing would create a second rule set (the host's
// auto-declare and AddVarDialog's preselected type both read this hint; see
// EditorWindow::DeclTypeNameForHint).
// Returns -1 = this cell is not a project-variable slot; don't query the symbol table (blocking
// would only false-alarm):
//   - kind 0 type name / kind 1 instance name -- instance names live in LDmicro's own namespace
//     (codegen state keys $rs_ / 'T'·'C' prefixes); the project variable table never has them
//   - servo AX (axis number) and ABS (absolute/relative, enable flags) -- numbers and flags
//   - RES' VAR -- 'T'/'C'-prefixed timer/counter instance names (see resetdialog.cpp)
// ELEM_ST_CALL is not in this table: its arguments live in the mapping string and parameter types
// are decided by the callee POU; like ShowStCallParams, defer to the host as ANY.
//-----------------------------------------------------------------------------
static inline int BoxOperandHint(int which, int kind, int idx)
{
    if(kind == 4) return LD_OPER_HINT_BOOL;   // contact/coil operand name (same as Coil/ContactsDialog)
    if(kind != 2 && kind != 3) return -1;     // kind 0/1: type names and instance names are not variable slots
    switch(which) {
        case ELEM_RS:
            return LD_OPER_HINT_BOOL;                              // SET/RESET/Q
        case ELEM_RES:
            return -1;                                             // 'T'/'C' instance name
        case ELEM_TON: case ELEM_TOF: case ELEM_RTO:
        case ELEM_CTU: case ELEM_CTD: case ELEM_CTC:
            return idx == 1 ? LD_OPER_HINT_NUM : -1;               // PT / PV
        case ELEM_MOVE:
            return LD_OPER_HINT_NUM;                               // IN / OUT
        case ELEM_CONV:
            // IN/OUT 的类型由转换的源/目标决定，本函数拿不到叶（只有 which/kind/idx）。
            // 取 NUM 而不是 ANY：绝大多数转换是数值族，ANY 会按 BOOL 兜底声明。
            return LD_OPER_HINT_NUM;
        case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT:
        case ELEM_GEQ: case ELEM_LES: case ELEM_LEQ:
            return LD_OPER_HINT_NUM;                               // the two compared sides
        case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV:
        case ELEM_MOD: case ELEM_SHL: case ELEM_SHR: case ELEM_ROL:
        case ELEM_ROR: case ELEM_AND: case ELEM_OR:  case ELEM_XOR:
        case ELEM_NOT: case ELEM_NEG:
            return LD_OPER_HINT_NUM;                               // OUT / source operands
        case ELEM_LOOK_UP_TABLE:
            return LD_OPER_HINT_NUM;                               // IDX / OUT
        case ELEM_SERVO_MOVE:                                       // 1=AX 6=ABS, not variables
            return (idx >= 2 && idx <= 5) ? LD_OPER_HINT_NUM : -1;
        case ELEM_SERVO_JOG:                                        // 1=AX, not a variable
            return (idx >= 2 && idx <= 4) ? LD_OPER_HINT_NUM : -1;
        case ELEM_SERVO_ENABLE:                                     // AX / enable flag
        case ELEM_SERVO_HOME: case ELEM_SERVO_STOP:                 // AX only
            return -1;
        case ELEM_ST_CALL:
            return LD_OPER_HINT_ANY;                               // parameter types follow the callee POU
        default:
            return LD_OPER_HINT_ANY;
    }
}

// $wf_ 字面读点（B3 起只剩**迁移**用途：装载出口 / 加腿前把老档字段折进结构，
// 见 LdFeedPinsDeriveWf）：已有的"喂养"输入，形式为 形参名 + $wf_ 临时位名，
// 顺序 = 支路顺序。喂养判定一律看结构（ElemSubcktParallel::feedPin），不许再拿
// 这个表判"有没有被喂养"；新建的支路也不再往字段里写 $wf_ 名。
struct BoxFedInput { char formal[MAX_NAME_LEN]; char actual[MAX_NAME_LEN]; };

static inline int BoxFedInputs(int which, const ElemLeaf *leaf,
                               BoxFedInput *out, int maxOut)
{
    if(leaf == nullptr) return 0;
    int n = 0;
    auto put = [&](const char *formal, int formalLen,
                   const char *actual, int actualLen) {
        if(out != nullptr && n < maxOut) {
            int k = 0;
            while(k < formalLen && k + 1 < MAX_NAME_LEN) {
                out[n].formal[k] = formal[k];
                k++;
            }
            while(k > 0 && (out[n].formal[k-1] == ' ' || out[n].formal[k-1] == '\t'))
                k--;
            out[n].formal[k] = '\0';
            k = 0;
            while(k < actualLen && k + 1 < MAX_NAME_LEN) {
                out[n].actual[k] = actual[k];
                k++;
            }
            while(k > 0 && (out[n].actual[k-1] == ' ' || out[n].actual[k-1] == '\t'))
                k--;
            out[n].actual[k] = '\0';
        }
        n++;
    };

    if(which == ELEM_ST_CALL) {
        // ST 功能块：喂养对写在 mapping 串里（形参=$wf_<实例>_<形参>），
        // 按 mapping 顺序即支路顺序
        for(const char *p = leaf->d.stCall.mapping; *p != '\0'; ) {
            const char *eq = nullptr, *q = p;
            for(; *q != '\0' && *q != ','; q++)
                if(*q == '=' && eq == nullptr) eq = q;
            if(eq != nullptr) {
                const char *a = eq + 1;
                while(*a == ' ' || *a == '\t') a++;
                if(BoxNameIsWf(a)) put(p, static_cast<int>(eq - p), a,
                                       static_cast<int>(q - a));
            }
            if(*q == '\0') break;
            p = q + 1;
        }
        return n;
    }

    BoxBitPin pins[8];
    const int pn = BoxBitInputPins(which, leaf, pins, 8);
    for(int i = 0; i < pn; i++) {
        const char *v = BoxBitInputField(which,
                                         const_cast<ElemLeaf *>(leaf), pins[i].row);
        if(!BoxNameIsWf(v)) continue;
        int len = 0;
        while(v[len] != '\0') len++;
        int flen = 0;
        while(pins[i].formal[flen] != '\0') flen++;
        put(pins[i].formal, flen, v, len);
    }
    return n;
}

static inline BOOL BoxHasFedInputs(int which, const ElemLeaf *leaf)
{
    return (BoxFedInputs(which, leaf, nullptr, 0) > 0) ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// ST_CALL 的输出连接（CODESYS: Set Output Connection / Ctrl+W）：本框把哪一个
// 输出引脚当作本级梯级的能量去向。判据只有这一份 —— 绘制（DrawInsnBox 的出线
// 行）、产码（该引脚的实参位）、UI（可选引脚列表）都从这里取，别再各写一份。
//-----------------------------------------------------------------------------

// mapping "形参=实参,..." 里某形参的实参（空白已去）。$wf_ 喂养位也算实参 ——
// 它就是这个引脚的值所在。
static inline QString StCallMappingActual(const ElemStCall &v, const QString &formal)
{
    const QString mapping = QString::fromUtf8(v.mapping);
    for(const QString &pair : mapping.split(',')) {
        const int eq = pair.indexOf('=');
        if(eq <= 0) continue;
        if(pair.left(eq).trimmed() == formal)
            return pair.mid(eq + 1).trimmed();
    }
    return QString();
}

// 输出连接引脚在引脚表里的行号。outs 必须是**同一张**引脚表（InsnBoxSpec →
// StCallPins 生成的那张）：行号按表算，不能自己另推。空 outPin、或 POU 换过/
// 引脚没了 → 0（默认：第一个输出引脚），宁可按默认画也不画到错误的行上。
static inline int StCallOutConnRow(const ElemStCall &v,
                                   const QList<QPair<QString, QString>> &outs)
{
    if(v.outPin[0] == '\0') return 0;
    const QString formal = QString::fromUtf8(v.outPin);
    for(int i = 0; i < outs.size(); i++)
        if(outs[i].first == formal) return i;
    return 0;
}

// 显式选过输出连接、且该引脚有映射时的实参位；否则空串（= 保持老行为：能量
// 原样传给后级）。喂养临时位（$wf_）不是输出值，不能当输出连接。
static inline QString StCallOutConnActual(const ElemStCall &v)
{
    if(v.outPin[0] == '\0') return QString();
    const QString a = StCallMappingActual(v, QString::fromUtf8(v.outPin));
    return a.startsWith("$wf_") ? QString() : a;
}

// 喂养模式并联：并联的最后一个成员是"引脚被支路喂着"的指令盒 —— 喂养关系写在
// 并联结构里（ElemSubcktParallel::feedPin，支路 k ↔ 第 k 条记录），不在名字里。
// 此时并联分支不再复接成右母线，而是各自接到方块的一个输入引脚（行 0 = 梯级
// 能量行，直连驱动）。判定唯一出处是结构（查询口 LdFeedPinsOf），渲染
// （draw.cpp）、产码（intcode.cpp）与通用插入拦截（circuit.cpp 的 AddLeaf）共用
// 本判定，别处不得再写副本。结构为空（B1 之前的老档、装载折叠尚未跑到的中间态）
// 才回落到 $wf_ 字段派生。
static inline BOOL IsParallelFeedMode(const ElemSubcktParallel *p,
                                      ElemLeaf **box = nullptr,
                                      int *boxWhich = nullptr)
{
    if(p == nullptr || p->count < 2) return FALSEQ;
    const int w = p->contents[p->count-1].which;
    if(w == ELEM_SERIES_SUBCKT || w == ELEM_PARALLEL_SUBCKT) return FALSEQ;
    ElemLeaf *l = static_cast<ElemLeaf *>(p->contents[p->count-1].d.any);
    if(l == nullptr) return FALSEQ;
    if(p->feedLegs <= 0 && !BoxHasFedInputs(w, l)) return FALSEQ;
    if(box) *box = l;
    if(boxWhich) *boxWhich = w;
    return TRUEQ;
}

//---- P5b B1/B2：支路进引脚的结构查询（唯一查询口）与装载折叠 -------------------

// $wf_ 派生（只给装载折叠与结构为空的兜底用）：从引脚字段里的 $wf_<键>_<形参>
// 反推"支路 k → 第 k 个被喂引脚"。老档（$wf_ 字面写着喂养关系的那一档）只有它
// 说得清喂养关系；结构为空时也靠它兜底，老路径行为不变。B3 之后引脚字段不再是
// $wf_（退回真实实参），这里自然派生出空表 —— 那时结构就是唯一来源。
static inline int LdFeedPinsDeriveWf(const ElemSubcktParallel *p,
                                     ElemFeedPin *out, int maxOut)
{
    if(p == nullptr || p->count < 2) return 0;
    const int w = p->contents[p->count-1].which;
    if(w == ELEM_SERIES_SUBCKT || w == ELEM_PARALLEL_SUBCKT) return 0;
    ElemLeaf *box = static_cast<ElemLeaf *>(p->contents[p->count-1].d.any);
    if(box == nullptr || !BoxHasFedInputs(w, box)) return 0;

    BoxFedInput fed[LD_FEED_MAX_LEGS];
    const int fn = BoxFedInputs(w, box, fed, LD_FEED_MAX_LEGS);
    BoxBitPin pins[8];
    const int pn = BoxBitInputPins(w, box, pins, 8);
    int n = 0;
    for(int i = 0; i < fn; i++) {
        ElemFeedPin e;
        e.row = -1;
        int k = 0;
        while(fed[i].formal[k] != '\0' && k + 1 < MAX_NAME_LEN) {
            e.formal[k] = fed[i].formal[k];
            k++;
        }
        e.formal[k] = '\0';
        // 原生盒：形参名反查行号（ST_CALL 的形参不在表里 → 保持 -1，视图侧按
        // 形参名对号 —— 行号要 ST 目录才能换算，模型层推不出）
        for(int q = 0; q < pn; q++) {
            const char *f = pins[q].formal;
            int j = 0;
            while(f[j] != '\0' && e.formal[j] == f[j]) j++;
            if(f[j] == '\0' && e.formal[j] == '\0') {
                e.row = pins[q].row;
                break;
            }
        }
        if(out != nullptr && n < maxOut) out[n] = e;
        n++;
    }
    return n;
}

// 并联 → 每腿目标引脚（唯一查询口）。B3 起**结构是唯一来源**：支路 k ↔ 第 k 条
// 记录（原生块记录带行号；ST_CALL 记录形参名、行号留 -1 供视图按形参表对号）。
// 结构还空着（B1 之前的老档、装载折叠尚未跑到的中间态）才回落到 $wf_ 字段派生
// —— 老档在装载出口折一次（LdFeedPinsSync，纯迁移），此后没有"字段权威"的路径：
// 新建的支路不再往字段/mapping 写 $wf_ 名，引脚字段空着就是"被连线喂着"，
// 内部位名由产码期合成（intcode.cpp 的喂养上下文）。**别**再按派生回写结构：
// 新支路在字段里没有名字，派生天然比结构短，回写会把新支路抹掉。
static inline int LdFeedPinsOf(const ElemSubcktParallel *p,
                               ElemFeedPin *out, int maxOut)
{
    if(p == nullptr) return 0;
    if(p->feedLegs <= 0) return LdFeedPinsDeriveWf(p, out, maxOut);
    int n = 0;
    for(int i = 0; i < p->feedLegs && i < LD_FEED_MAX_LEGS; i++) {
        if(out != nullptr && n < maxOut) out[n] = p->feedPin[i];
        n++;
    }
    return n;
}

// 喂养结构里有没有这条引脚：原生块按引脚行号，ST_CALL 按形参名（模型层推不出
// ST_CALL 的行号）。创建侧问"这条输入是不是已经变成连线了"、视图问"这条引脚行
// 是不是支路喂着的"都走这里，不许再拿 "$wf_" 前缀当判据。
static inline BOOL LdFeedPinIsFedIn(const ElemSubcktParallel *par, int row,
                                    const QString &formal)
{
    ElemFeedPin pins[LD_FEED_MAX_LEGS];
    const int n = LdFeedPinsOf(par, pins, LD_FEED_MAX_LEGS);
    for(int i = 0; i < n; i++) {
        // 原生块记录带行号：两边都给得出行号时就**只用行号**对号，形参名不参与。
        // 两个键取并会互相冒充 —— noEN 摆法把首个 BOOL 引脚顶到行 0 后，RESET 的
        // 显示行号正好等于常态 SET 的行号，"这条输入已经喂过了"就此误判（AddBox
        // InputBranch 拒绝合法喂养、绘制层把两条引脚都当成接线）。
        if(pins[i].row >= 0 && row >= 0) {
            if(pins[i].row == row) return TRUEQ;
            continue;
        }
        // 记录没有行号（ST_CALL，行号在 ST 目录里）或调用方给不出行号时才看形参名
        if(!formal.isEmpty() && formal == QString::fromUtf8(pins[i].formal))
            return TRUEQ;
    }
    return FALSEQ;
}

// 第 k 条喂养腿的"值所在" = 产码拷分支结果的目标位：原生块取该引脚的实参字段
// （编译器写的临时位名），ST_CALL 取 mapping 里该形参的实参。字段文本只当"这个
// 引脚的实参"读，喂没喂一律看结构（LdFeedPinsOf）—— 名字里没有语义。
static inline void LdFeedPinOperand(int which, const ElemLeaf *box,
                                    const ElemFeedPin &pin, char *out, int outSize)
{
    if(out == nullptr || outSize <= 0) return;
    out[0] = '\0';
    if(box == nullptr) return;
    int k = 0;
    if(which == ELEM_ST_CALL) {
        const QByteArray a = StCallMappingActual(
            box->d.stCall, QString::fromUtf8(pin.formal)).toUtf8();
        const int an = static_cast<int>(a.size());
        while(k < an && k + 1 < outSize) { out[k] = a.at(k); k++; }
        out[k] = '\0';
        return;
    }
    const char *f = BoxBitInputField(which, const_cast<ElemLeaf *>(box), pin.row);
    if(f == nullptr) return;
    while(f[k] != '\0' && k + 1 < outSize) { out[k] = f[k]; k++; }
    out[k] = '\0';
}

// 把 $wf_ 喂养对折进并联结构（幂等；模型装载出口调用，老工程打开即派生）。
// 只填 $wf_ 说得清的部分：原生盒即时换算行号，ST_CALL 存形参名、行号留 -1 待
// 视图侧补。源是**字段派生**而不是查询口 —— 装载出口要拿字段（老档的权威）
// 重建结构；字段里没有 $wf_ 了（"Feed" 读回来的档、B3 之后的档）派生为空，
// 此时结构自证、原样留着，别抹掉。同一趟也顺手修掉会话内漏同步的漂移。
static inline void LdFeedPinsSync(int which, void *any)
{
    if(any == nullptr) return;
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        for(int i = 0; i < s->count; i++)
            LdFeedPinsSync(s->contents[i].which, s->contents[i].d.any);
        return;
    }
    if(which != ELEM_PARALLEL_SUBCKT) return;
    ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
    for(int i = 0; i < p->count; i++)
        LdFeedPinsSync(p->contents[i].which, p->contents[i].d.any);
    ElemFeedPin pins[LD_FEED_MAX_LEGS];
    const int n = LdFeedPinsDeriveWf(p, pins, LD_FEED_MAX_LEGS);
    if(n <= 0) return;
    p->feedLegs = (n < LD_FEED_MAX_LEGS) ? n : LD_FEED_MAX_LEGS;
    for(int i = 0; i < p->feedLegs; i++)
        p->feedPin[i] = pins[i];
}

#endif
