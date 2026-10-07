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
// RESET 复位 Q，同时有效时复位优先；Q 为位变量，状态由其自身保持。
constexpr int ELEM_RS = 0x43;
// 跳转/标签/返回（信捷指令树的"跳转至标签 / 返回到 POU 调用位置"）：
//   ELEM_JMP 线圈供电时跳到同名 ELEM_LBL 所在位置（跳过的梯级本周期不执行）；
//   ELEM_LBL 只登记位置不产码；ELEM_RET 线圈供电时跳到程序末尾结束本次扫描。
// 编译为 INT_JMP_IF_BIT_SET（literal=目标 Op 下标，前向引用在生成完毕后回填）。
constexpr int ELEM_JMP = 0x44;
constexpr int ELEM_LBL = 0x45;
constexpr int ELEM_RET = 0x46;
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

struct ElemMath {
    char    op1[MAX_NAME_LEN];
    char    op2[MAX_NAME_LEN];
    char    dest[MAX_NAME_LEN];
    int     noEN;           // 1 = 无 EN/ENO 版本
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
    char    axis[MAX_NAME_LEN];     // axis number "0".."7" (must be a number)
    char    abs[MAX_NAME_LEN];      // MOVE: '1' absolute / '0' relative; ENABLE: '1' enable / '0' disable
    char    position[MAX_NAME_LEN]; // MOVE: variable name or number
    char    speed[MAX_NAME_LEN];    // JOG/MOVE: variable name or number (may be negative for JOG)
    char    acc[MAX_NAME_LEN];      // JOG/MOVE: variable name or number
    char    dec[MAX_NAME_LEN];      // JOG/MOVE: variable name or number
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
// Q 的状态由变量自身保持（等效 Set 线圈 + Reset 线圈合并）。
struct ElemRS {
    char    set[MAX_NAME_LEN];
    char    reset[MAX_NAME_LEN];
    char    q[MAX_NAME_LEN];
    int     noEN;           // 1 = without EN/ENO variant (CODESYS box modifier)
};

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
        ElemJmp             jmp;
    }       d;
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
    int         cycleTime;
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
    QString dir;      // VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT
    QString comment;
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
    static void ShowRsDialog(char *set, char *reset, char *q, BOOL noEn = FALSEQ);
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
    // 致命诊断：与 Error 走同一采集通道，但额外置失败标志。分界是"继续产码是不是
    // 错程序"——越界被挡掉的 Op、位号回绕、常量溢出、定时器时基越界、ST_CALL 映射
    // 被截断都算致命；空梯级/注释梯级只是提示（空工程本身是合法程序）。
    // 原移植版只 fprintf(stderr)，WIN32 GUI 子系统里没人看得见，编译期报错全哑。
    static void Fatal(const char *str, ...);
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
class Lang {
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
    return FALSEQ;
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

// 已有的"喂养"输入：形式为 形参名 + $wf_ 临时位名，顺序 = 支路顺序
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

// 喂养模式并联：并联的最后一个成员是带"喂养形参"的指令盒（ST_CALL 的
// mapping 里有 $wf_ 对，或 RS/RES 这类原生块的位输入字段被写成了
// $wf_<键>_<形参>）。此时并联分支不再复接成右母线，而是各自接到方块的
// 一个输入引脚（行 0 = 梯级能量行，直连驱动）；支路 k ↔ 第 k 个喂养形参，
// 顺序判定只有一份（BoxFedInputs）。渲染（draw.cpp）与通用插入拦截
// （circuit.cpp 的 AddLeaf）共用本判定，别处不得再写副本。
static inline BOOL IsParallelFeedMode(const ElemSubcktParallel *p,
                                      ElemLeaf **box = nullptr,
                                      int *boxWhich = nullptr)
{
    if(p == nullptr || p->count < 2) return FALSEQ;
    const int w = p->contents[p->count-1].which;
    if(w == ELEM_SERIES_SUBCKT || w == ELEM_PARALLEL_SUBCKT) return FALSEQ;
    ElemLeaf *l = static_cast<ElemLeaf *>(p->contents[p->count-1].d.any);
    if(l == nullptr || !BoxHasFedInputs(w, l)) return FALSEQ;
    if(box) *box = l;
    if(boxWhich) *boxWhich = w;
    return TRUEQ;
}

#endif
