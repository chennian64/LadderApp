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
constexpr int MNU_INSERT_READ_ADC = 0x31;
constexpr int MNU_INSERT_SET_PWM = 0x32;
constexpr int MNU_INSERT_UART_SEND = 0x33;
constexpr int MNU_INSERT_UART_RECV = 0x34;
constexpr int MNU_INSERT_EQU = 0x35;
constexpr int MNU_INSERT_NEQ = 0x36;
constexpr int MNU_INSERT_GRT = 0x37;
constexpr int MNU_INSERT_GEQ = 0x38;
constexpr int MNU_INSERT_LES = 0x39;
constexpr int MNU_INSERT_LEQ = 0x3a;
constexpr int MNU_INSERT_OPEN = 0x3b;
constexpr int MNU_INSERT_SHORT = 0x3c;
constexpr int MNU_INSERT_MASTER_RLY = 0x3d;
constexpr int MNU_INSERT_SHIFT_REG = 0x3e;
constexpr int MNU_INSERT_LUT = 0x3f;
constexpr int MNU_INSERT_FMTD_STR = 0x40;
constexpr int MNU_INSERT_PERSIST = 0x41;
constexpr int MNU_MAKE_NORMAL = 0x42;
constexpr int MNU_NEGATE = 0x43;
constexpr int MNU_MAKE_SET_ONLY = 0x44;
constexpr int MNU_MAKE_RESET_ONLY = 0x45;
constexpr int MNU_INSERT_PWL = 0x46;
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
// ---- 网络（梯级）右键菜单：折叠与表头文字编辑（0x11x 段，避开上面的插入段）----
constexpr int MNU_RUNG_TOGGLE_COLLAPSE = 0x110;   // 折叠/展开选择的网络
constexpr int MNU_RUNG_COLLAPSE_ALL = 0x111;      // 折叠所有网络
constexpr int MNU_RUNG_EXPAND_ALL = 0x112;        // 展开所有网络
constexpr int MNU_RUNG_TOGGLE_COMMENT = 0x113;    // 切换网络注释行的显示状态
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
constexpr int ELEM_READ_ADC = 0x28;
constexpr int ELEM_SET_PWM = 0x29;
constexpr int ELEM_UART_RECV = 0x2a;
constexpr int ELEM_UART_SEND = 0x2b;
constexpr int ELEM_MASTER_RELAY = 0x2c;
constexpr int ELEM_SHIFT_REGISTER = 0x2d;
constexpr int ELEM_LOOK_UP_TABLE = 0x2e;
constexpr int ELEM_FORMATTED_STRING = 0x2f;
constexpr int ELEM_PERSIST = 0x30;
constexpr int ELEM_PIECEWISE_LINEAR = 0x31;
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
        case ELEM_READ_ADC: \
        case ELEM_SET_PWM: \
        case ELEM_UART_SEND: \
        case ELEM_UART_RECV: \
        case ELEM_MASTER_RELAY: \
        case ELEM_SHIFT_REGISTER: \
        case ELEM_LOOK_UP_TABLE: \
        case ELEM_PIECEWISE_LINEAR: \
        case ELEM_FORMATTED_STRING: \
        case ELEM_RANGE: \
        case ELEM_PERSIST: \
        case ELEM_SERVO_MOVE: \
        case ELEM_SERVO_HOME: \
        case ELEM_SERVO_ENABLE: \
        case ELEM_SERVO_JOG: \
        case ELEM_SERVO_STOP: \
        case ELEM_ST_CALL: \
        case ELEM_RS:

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
};

struct ElemTimer {
    char    name[MAX_NAME_LEN];
    char    delay[MAX_NAME_LEN];
};

struct ElemReset {
    char    name[MAX_NAME_LEN];
};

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

struct ElemReadAdc {
    char    name[MAX_NAME_LEN];
};

struct ElemSetPwm {
    char    name[MAX_NAME_LEN];
    int     targetFreq;
};

struct ElemUart {
    char    name[MAX_NAME_LEN];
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
};

struct ElemPiecewiseLinear {
    char    dest[MAX_NAME_LEN];
    char    index[MAX_NAME_LEN];
    int     count;
    SWORD   vals[MAX_LOOK_UP_TABLE_LEN];
};

struct ElemFormattedString {
    char    var[MAX_NAME_LEN];
    char    string[MAX_LOOK_UP_TABLE_LEN];
};

struct ElemPersist {
    char    var[MAX_NAME_LEN];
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
};

// ELEM_RS：复位优先触发器。set/reset 为位输入实参，q 为位输出变量；
// Q 的状态由变量自身保持（等效 Set 线圈 + Reset 线圈合并）。
struct ElemRS {
    char    set[MAX_NAME_LEN];
    char    reset[MAX_NAME_LEN];
    char    q[MAX_NAME_LEN];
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
        ElemReadAdc         readAdc;
        ElemSetPwm       setPwm;
        ElemUart            uart;
        ElemShiftRegister   shiftRegister;
        ElemFormattedString fmtdStr;
        ElemLookUpTable     lookUpTable;
        ElemPiecewiseLinear piecewiseLinear;
        ElemPersist         persist;
        ElemRange           range;
        ElemServo           servo;
        ElemStCall          stCall;
        ElemRS              rs;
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
    static void ShowCoilDialog(BOOL *negated, BOOL *setOnly, BOOL *resetOnly, char *name);
    static void ShowTimerDialog(int which, char *delay, char *name);
    static void ShowCounterDialog(int which, char *count, char *name);
    static void ShowMoveDialog(char *dest, char *src);
    static void ShowRsDialog(char *set, char *reset, char *q);
    static void ShowCmpDialog(int which, char *op1, char *op2);
    static void ShowRangeDialog(char* max,char* min,char* base,char* op);
    static void ShowMathDialog(int which, char *dest, char *op1, char *op2);
    static void ShowShiftRegisterDialog(char *name, int *stages);
    static void ShowLookUpTableDialog(ElemLeaf *l);
    static void ShowResetDialog(char *name);
    static BOOL ShowServoDialog(int *which, ElemLeaf *l);
    static BOOL ShowStCallDialog(ElemLeaf *l);
    // CODESYS 式"输入助手"：从库/分组/条目目录里挑一个可插入对象
    static BOOL ShowInsertAssistant(const QList<StCallPouInfo>& cat,
                                    StCallPouInfo* out,
                                    QWidget* parent = nullptr);
    static void ShowConfDialog(void);
    static BOOL ShowSimpleDialog(QString title, int boxes, QStringList labels,
        DWORD numOnlyMask, DWORD alnumOnlyMask, DWORD fixedFontMask, char **dests,
        int nameIdx = -1, int descIdx = -1, char before = 0,
        int nameIdx2 = -1, int descIdx2 = -1, char before2 = 0);
    static void ShowReadAdcDialog(char *name);
    static void ShowSetPwmDialog(char *name, int *targetFreq);
    static void ShowUartDialog(int which, char *name);
    static void ShowFormattedStringDialog(char *var, char *string);
    static void ShowPersistDialog(char *var);
    static void ShowPiecewiseLinearDialog(ElemLeaf *l);
    /// 模态执行对话框（桥接回调接管时走回调）
    static int Exec(QDialog* dlg);
};

/// 杂项工具（原全局函数）：错误提示 / 调试输出 / IO 类型描述
class LdUtil {
public:
    LdUtil() = delete;
    static void Error(char *str, ...);
    static void Error(const char *str, ...);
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
#endif
