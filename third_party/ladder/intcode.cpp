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
// Generate intermediate code for the ladder logic. Basically generate code
// for a `virtual machine' with operations chosen to be easy to compile to
// AVR or PIC16 code.
// Jonathan Westhues, Nov 2004
//-----------------------------------------------------------------------------
#include "linuxUI.h"
#include <stdio.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "ldmicro.h"
#include "intcode.h"
#include "circuit.h"   // 批BO：LdCollectBreakpointKeys（断点 key 的唯一拼法）
//-----------------------------------------------------------------------------
// 名字字段拷贝。这些缓冲全是 MAX_NAME_LEN 定长，而源可以是工程文件里任意长度的
// 串（用户写的变量名、POU 名、描述），原版一律裸 strcpy —— 截断在这类字段上等于
// 悄悄换了一个变量，所以带上界并把截断判成致命诊断。
//-----------------------------------------------------------------------------
static void CopyName(char *dst, const char *src)
{
    if(src == nullptr) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if(n > MAX_NAME_LEN - 1) {
        LdUtil::Fatal(Lang::Tr("Name too long (max %d characters): '%.*s...'."),
                      MAX_NAME_LEN - 1, MAX_NAME_LEN - 1, src);
        n = MAX_NAME_LEN - 1;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}
//-----------------------------------------------------------------------------
// 派生名（"$<name>_bit" / "$<op1>_<op2>_%d_bit" 这类编译器私有量）的格式化。
// 原版一律 sprintf 进 MAX_NAME_LEN 缓冲：一个 124 字符以上的变量名就写穿，
// 而单纯换成 snprintf 会静默截断 —— 截断后的名字撞上另一个元件的派生名，
// 等于两个定时器共用一份状态，比崩更难查。所以放不下就判致命。
//-----------------------------------------------------------------------------
static void EmitName(char *dst, size_t cap, const char *fmt, ...)
{
    va_list f;
    char buf[MAX_NAME_LEN * 4];
    va_start(f, fmt);
    int n = vsnprintf(buf, sizeof(buf), fmt, f);
    va_end(f);
    if(n < 0) {
        dst[0] = '\0';
        return;
    }
    if(static_cast<size_t>(n) >= cap) {
        LdUtil::Fatal(Lang::Tr("Derived name '%s' does not fit (%d characters "
            "max); the operand name is too long."), buf,
            static_cast<int>(cap - 1));
        n = static_cast<int>(cap - 1);
    }
    memcpy(dst, buf, n);
    dst[n] = '\0';
}
//-----------------------------------------------------------------------------
// Pretty-print the intermediate code to a file, for debugging purposes.
//-----------------------------------------------------------------------------
void IntCodeBuilder::IntDumpListing(char *outFile)
{
    FILE *f = fopen(outFile, "w");
    if(!f) {
        LdUtil::Error(Lang::Tr("Couldn't dump intermediate code to '%s'."), outFile);
        return;
    }

    int i;
    int indent = 0;
    for(int i = 0; i < _intCodeLen; i++) {

        if(_intCode[i].op == INT_END_IF) indent--;
        if(_intCode[i].op == INT_ELSE) indent--;
    
        fprintf(f, "%3d:", i);
        int j;
        for(int j = 0; j < indent; j++) fprintf(f, "    ");

        switch(_intCode[i].op) {
            case INT_SET_BIT:
                fprintf(f, "set bit '%s'", _intCode[i].name1);
                break;

            case INT_CLEAR_BIT:
                fprintf(f, "clear bit '%s'", _intCode[i].name1);
                break;

            case INT_COPY_BIT_TO_BIT:
                fprintf(f, "let bit '%s' := '%s'", _intCode[i].name1,
                    _intCode[i].name2);
                break;

            case INT_SET_VARIABLE_TO_LITERAL:
                fprintf(f, "let var '%s' := %d", _intCode[i].name1,
                    _intCode[i].literal);
                break;

            case INT_SET_VARIABLE_TO_VARIABLE:
                fprintf(f, "let var '%s' := '%s'", _intCode[i].name1,
                    _intCode[i].name2);
                break;

            case INT_SET_VARIABLE_ADD:
                fprintf(f, "let var '%s' := '%s' + '%s'", _intCode[i].name1,
                    _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_SET_VARIABLE_SUBTRACT:
                fprintf(f, "let var '%s' := '%s' - '%s'", _intCode[i].name1,
                    _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_SET_VARIABLE_MULTIPLY:
                fprintf(f, "let var '%s' := '%s' * '%s'", _intCode[i].name1,
                    _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_SET_VARIABLE_DIVIDE:
                fprintf(f, "let var '%s' := '%s' / '%s'", _intCode[i].name1,
                    _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_INCREMENT_VARIABLE:
                fprintf(f, "increment '%s'", _intCode[i].name1);
                break;

            case INT_IF_BIT_SET:
                fprintf(f, "if '%s' {", _intCode[i].name1); indent++;
                break;

            case INT_IF_BIT_CLEAR:
                fprintf(f, "if not '%s' {", _intCode[i].name1); indent++;
                break;

            case INT_IF_VARIABLE_LES_LITERAL:
                fprintf(f, "if '%s' < %d {", _intCode[i].name1,
                    _intCode[i].literal); indent++;
                break;

            case INT_IF_VARIABLE_EQUALS_VARIABLE:
                fprintf(f, "if '%s' == '%s' {", _intCode[i].name1,
                    _intCode[i].name2); indent++;
                break;

            case INT_IF_VARIABLE_GRT_VARIABLE:
                fprintf(f, "if '%s' > '%s' {", _intCode[i].name1,
                    _intCode[i].name2); indent++;
                break;

            case INT_END_IF:
                fprintf(f, "}");
                break;

            case INT_ELSE:
                fprintf(f, "} else {"); indent++;
                break;

            case INT_SIMULATE_NODE_STATE:
            case INT_SIMULATE_LEAF_STATE:
                // simulation-only; the real code generators don't care
                break;

            case INT_COMMENT:
                fprintf(f, "# %s", _intCode[i].name1);
                break;

            case INT_SERVO_MOVE:
            case INT_SERVO_HOME:
            case INT_SERVO_ENABLE:
            case INT_SERVO_JOG:
            case INT_SERVO_STOP:
                fprintf(f, "servo action %d, axis %d", _intCode[i].op,
                    static_cast<int>(_intCode[i].literal));
                break;

            case INT_SERVO_PARAM:
                fprintf(f, "servo param %d := '%s'", static_cast<int>(_intCode[i].literal),
                    _intCode[i].name1);
                break;

            case INT_JMP:
                fprintf(f, "jmp %d", static_cast<int>(_intCode[i].literal));
                break;

            case INT_JMP_IF_BIT_CLEAR:
                fprintf(f, "jmp if not '%s' %d", _intCode[i].name1,
                    static_cast<int>(_intCode[i].literal));
                break;

            case INT_JMP_IF_BIT_SET:
                fprintf(f, "jmp if '%s' %d", _intCode[i].name1,
                    static_cast<int>(_intCode[i].literal));
                break;

            // ---- REAL 变体（缺这些会在转储时撞 default→oops()→exit(1)）----
            case INT_SET_VARIABLE_TO_REAL:
                fprintf(f, "let var '%s' := %g (real)", _intCode[i].name1,
                    _intCode[i].realLit);
                break;

            case INT_SET_VARIABLE_TO_FVAR:
                fprintf(f, "let var '%s' := '%s' (real)", _intCode[i].name1,
                    _intCode[i].name2);
                break;

            case INT_SET_VARIABLE_FADD:
            case INT_SET_VARIABLE_FSUB:
            case INT_SET_VARIABLE_FMUL:
            case INT_SET_VARIABLE_FDIV: {
                // 运算符按 Op 号取（和上面整数版那几条同形）
                const char *sym = _intCode[i].op == INT_SET_VARIABLE_FADD ? "+" :
                                  _intCode[i].op == INT_SET_VARIABLE_FSUB ? "-" :
                                  _intCode[i].op == INT_SET_VARIABLE_FMUL ? "*" : "/";
                fprintf(f, "let var '%s' := '%s' %s '%s' (real)", _intCode[i].name1,
                    _intCode[i].name2, sym, _intCode[i].name3);
                break;
            }
            case INT_IF_FVAR_LES_LITERAL:
                fprintf(f, "if '%s' < %g (real) {", _intCode[i].name1,
                    _intCode[i].realLit); indent++;
                break;

            case INT_IF_FVAR_EQUALS_VARIABLE:
                fprintf(f, "if '%s' == '%s' (real) {", _intCode[i].name1,
                    _intCode[i].name2); indent++;
                break;

            case INT_IF_FVAR_GRT_VARIABLE:
                fprintf(f, "if '%s' > '%s' (real) {", _intCode[i].name1,
                    _intCode[i].name2); indent++;
                break;

            case INT_SET_VARIABLE_AND:
            case INT_SET_VARIABLE_OR:
            case INT_SET_VARIABLE_XOR:
            case INT_SET_VARIABLE_SHL:
            case INT_SET_VARIABLE_SHR:
            case INT_SET_VARIABLE_ROL:
            case INT_SET_VARIABLE_ROR:
            case INT_SET_VARIABLE_MOD: {
                const char *sym =
                    _intCode[i].op == INT_SET_VARIABLE_AND ? "&" :
                    _intCode[i].op == INT_SET_VARIABLE_OR  ? "|" :
                    _intCode[i].op == INT_SET_VARIABLE_XOR ? "^" :
                    _intCode[i].op == INT_SET_VARIABLE_SHL ? "<<" :
                    _intCode[i].op == INT_SET_VARIABLE_SHR ? ">>" :
                    _intCode[i].op == INT_SET_VARIABLE_ROL ? "rol" :
                    _intCode[i].op == INT_SET_VARIABLE_ROR ? "ror" : "%";
                fprintf(f, "let var '%s' := '%s' %s '%s'", _intCode[i].name1,
                    _intCode[i].name2, sym, _intCode[i].name3);
                break;
            }
            case INT_SET_VARIABLE_NOT:
                fprintf(f, "let var '%s' := !'%s'", _intCode[i].name1, _intCode[i].name2);
                break;

            case INT_SET_VARIABLE_BIT_NOT:
                fprintf(f, "let var '%s' := ~'%s'", _intCode[i].name1, _intCode[i].name2);
                break;

            case INT_SET_VARIABLE_NEG:
                fprintf(f, "let var '%s' := -'%s'", _intCode[i].name1, _intCode[i].name2);
                break;

            case INT_SET_VARIABLE_BIT:
                fprintf(f, "set var bit '%s'.%lld", _intCode[i].name1,
                    static_cast<long long>(_intCode[i].literal));
                break;

            case INT_CLEAR_VARIABLE_BIT:
                fprintf(f, "clear var bit '%s'.%lld", _intCode[i].name1,
                    static_cast<long long>(_intCode[i].literal));
                break;

            case INT_COPY_BIT_TO_VAR_BIT:
                fprintf(f, "let var bit '%s'.%lld := '%s'", _intCode[i].name1,
                    static_cast<long long>(_intCode[i].literal), _intCode[i].name2);
                break;

            case INT_COPY_VAR_BIT_TO_BIT:
                fprintf(f, "let bit '%s' := '%s'.%lld", _intCode[i].name1,
                    _intCode[i].name2, static_cast<long long>(_intCode[i].literal));
                break;

            case INT_IF_BIT_SET_IN_VAR:
                fprintf(f, "if '%s'.%lld {", _intCode[i].name1,
                    static_cast<long long>(_intCode[i].literal)); indent++;
                break;

            case INT_IF_BIT_CLEAR_IN_VAR:
                fprintf(f, "if not '%s'.%lld {", _intCode[i].name1,
                    static_cast<long long>(_intCode[i].literal)); indent++;
                break;

            case INT_CONVERT_INT_TO_REAL:
                fprintf(f, "let var '%s' := real('%s')", _intCode[i].name1, _intCode[i].name2);
                break;

            case INT_CONVERT_REAL_TO_INT:
                fprintf(f, "let var '%s' := int('%s')", _intCode[i].name1, _intCode[i].name2);
                break;

            case INT_ST_CALL:
                fprintf(f, "st_call '%s' inst '%s' map '%s'",
                    _intCode[i].name1, _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_EXEC_ST:
                fprintf(f, "exec_st #%lld", static_cast<long long>(_intCode[i].literal));
                break;

            default:
                fprintf(f, "op %d", _intCode[i].op);
                break;
        }
        fprintf(f, "\n");
        fflush(f);
    }
    fclose(f);
}

//-----------------------------------------------------------------------------
// Convert a hex digit (0-9a-fA-F) to its hex value, or return -1 if the
// character is not a hex digit.
//-----------------------------------------------------------------------------
static int HexDigit(int c)
{
    if((c >= '0') && (c <= '9')) {
        return c - '0';
    } else if((c >= 'a') && (c <= 'f')) {
        return 10 + (c - 'a');
    } else if((c >= 'A') && (c <= 'F')) {
        return 10 + (c - 'A');
    }
    return -1;
}

//-----------------------------------------------------------------------------
// Generate a unique symbol (unique with each call) having the given prefix
// guaranteed not to conflict with any user symbols.
//-----------------------------------------------------------------------------
void IntCodeBuilder::SetSymPrefix(const char* pou)
{
    _symTag[0] = '\0';
    if(pou == nullptr || pou[0] == '\0')
        return;
    // FNV-1a：POU 名 -> 定长 8 位十六进制标签（长度可控，不会撑爆名字缓冲）
    unsigned int h = 2166136261u;
    for(const char* p = pou; *p; ++p) {
        h ^= static_cast<unsigned char>(*p);
        h *= 16777619u;
    }
    snprintf(_symTag, sizeof(_symTag), "_%08x", h);
}
//-----------------------------------------------------------------------------
// 喂养上下文（B3）：并联喂养分支在发射盒体之前，把"每条腿喂到哪个引脚、用哪个
// 内部位名"放进来。名字优先取引脚字段 / mapping 里的存量文本（老档的
// $wf_<键>_<形参> —— 这样老档产码逐字节不变），字段空着（B3 起新建的支路，
// 引脚的实参已经搬进支路首触点、字段被清空）就现合成一个 $wf_<程序标签><序号>
// —— 与 $parThis_* 同族，同样是纯内部量，不进变量表。喂拷贝
// （INT_COPY_BIT_TO_BIT）与盒体发射（RS/RES 读引脚字段、ST_CALL 造 mapping）
// 都从这里取名字，两边不可能对不上。喂养分支可以嵌套（支路里还有被喂的盒）→
// 进分支前整份保存、出分支后还原。
//-----------------------------------------------------------------------------
struct LdFeedEmitPin {
    char *field;              // 原生块：引脚字段指针（按指针认领）
    const ElemStCall *stCall; // ST_CALL：mapping 所在（按指针认领）
    char formal[MAX_NAME_LEN];
    char var[MAX_NAME_LEN];   // 这条腿写进的内部位名
};
struct LdFeedEmitCtx {
    const ElemLeaf *box;
    int n;
    LdFeedEmitPin pin[LD_FEED_MAX_LEGS];
};
static LdFeedEmitCtx s_feedEmit;

// 这条引脚字段是不是被当前喂养分支喂着 → 是则给内部位名。字段指针唯一，
// 兄弟盒/嵌套盒都不会串。
static char *LdFeedEmitVarForField(char *field)
{
    if(field == nullptr || s_feedEmit.box == nullptr) return nullptr;
    for(int i = 0; i < s_feedEmit.n; i++)
        if(s_feedEmit.pin[i].field == field && s_feedEmit.pin[i].var[0] != '\0')
            return s_feedEmit.pin[i].var;
    return nullptr;
}

// mapping 文本里补喂着的形参：有非空实参就不动（存量文本优先，老档不变）；
// 只有空实参对（"Formal="）就就地补上 —— 同名对出现两次下游按哪条拾取不确定；
// 压根没有这条对就追加。
static void LdFeedInjectActual(std::string &mapping, const char *formal,
                               const char *var)
{
    const std::string want(formal);
    size_t pos = 0;
    while(pos <= mapping.size()) {
        const size_t comma = mapping.find(',', pos);
        const size_t end = (comma == std::string::npos) ? mapping.size() : comma;
        const size_t eq = mapping.find('=', pos);
        if(eq != std::string::npos && eq < end) {
            std::string f = mapping.substr(pos, eq - pos);
            const size_t fb = f.find_first_not_of(" \t");
            const size_t fe = f.find_last_not_of(" \t");
            f = (fb == std::string::npos) ? std::string()
                                          : f.substr(fb, fe - fb + 1);
            if(f == want) {
                std::string a = mapping.substr(eq + 1, end - eq - 1);
                const size_t ab = a.find_first_not_of(" \t");
                const size_t ae = a.find_last_not_of(" \t");
                a = (ab == std::string::npos) ? std::string()
                                              : a.substr(ab, ae - ab + 1);
                if(!a.empty()) return;
                mapping = mapping.substr(0, eq + 1) + var +
                          ((end < mapping.size()) ? mapping.substr(end)
                                                 : std::string());
                return;
            }
        }
        if(comma == std::string::npos) break;
        pos = comma + 1;
    }
    if(!mapping.empty()) mapping += ',';
    mapping += formal;
    mapping += '=';
    mapping += var;
}

void IntCodeBuilder::GenSymFeedPin(char *dest)
{
    EmitName(dest, MAX_NAME_LEN, "$wf_%s%04x", _symTag, _genSymCountFeedPin);
    _genSymCountFeedPin++;
}
void IntCodeBuilder::GenSymRsState(char *dest)
{
    // RS 锁存位的**回退**键（实例名为空的旧档才走这里）；正常路径按实例名
    // 出 "$rs_<tag>_<name>"（见 ELEM_RS）
    EmitName(dest, MAX_NAME_LEN, "$rs_%s%04x", _symTag, _genSymCountRsState);
    _genSymCountRsState++;
}
void IntCodeBuilder::GenSymParThis(char *dest)
{
    EmitName(dest, MAX_NAME_LEN, "$parThis_%s%04x", _symTag, _genSymCountParThis);
    _genSymCountParThis++;
}
void IntCodeBuilder::GenSymParOut(char *dest)
{
    EmitName(dest, MAX_NAME_LEN, "$parOut_%s%04x", _symTag, _genSymCountParOut);
    _genSymCountParOut++;
}
void IntCodeBuilder::GenSymOneShot(char *dest)
{
    EmitName(dest, MAX_NAME_LEN, "$oneShot_%s%04x", _symTag, _genSymCountOneShot);
    _genSymCountOneShot++;
}
void IntCodeBuilder::GenSymContacts(char *dest)
{
    EmitName(dest, MAX_NAME_LEN, "$contacts_%s%04x", _symTag, _genSymCountContacts);
    _genSymCountContacts++;
}
void IntCodeBuilder::GenSymFormattedString(char *dest)
{
    EmitName(dest, MAX_NAME_LEN, "$formattedString_%s%04x", _symTag,
             _genSymCountFormattedString);
    _genSymCountFormattedString++;
}

bool IntUtil::GetNameAndBit(char* name,char* variableName,int& bit)
{
    QString na(name);
    auto names=na.split('.',Qt::SkipEmptyParts);
    if(names.size()<2)
        return false;
    bool isOK=false;
    auto b=names[1].toInt(&isOK);
    if(!isOK)
        return false;
    // 位号必须是 [0,63]（运行期存储宽度 int64）：原版不校验，"M1.99" 一路走到
    // 仿真器/解释器后才按 &63 回绕成 bit 35，等于静默换一个位。
    if(b < 0 || b > 63) {
        // 不拦就一路走到解释器按 &63 回绕成另一个位 —— 静默改语义，致命。
        LdUtil::Fatal(Lang::Tr("Bit index out of range (0..63) in '%s'."), name);
        return false;
    }
    strcpy(variableName,names[0].toStdString().c_str());
    bit=b;
    return true;
}
//-----------------------------------------------------------------------------
// Compile an instruction to the program.
//-----------------------------------------------------------------------------
void IntCodeBuilder::Op(int op, char *name1, char *name2, char *name3, SWORD lit)
{
    // 越界就是静默的堆踩踏（_intCode 是定长数组），所以在这里挡。
    // 正常工程到不了上限：MAX_RUNGS(99) x MAX_ELEMENTS_IN_SUBCKT(256) 的结构上限
    // 远小于 16384，但 codegen 里像 ELEM_SHIFT_REGISTER 那样按"级数"展开的循环
    // 会随元件参数线性放大，值得在这里兜一道。
    if(_intCodeLen >= MAX_INT_OPS) {
        // 被挡掉的就是缺失的一条 Op —— 程序少一条指令照样能跑出"看着对"的结果，
        // 所以这是致命诊断，不能让编译继续宣称成功。
        LdUtil::Fatal(Lang::Tr(
            "Out of intermediate code space (max %d ops); "
            "the program is too large or an element has an out-of-range count."),
            (int)MAX_INT_OPS);
        return;
    }
    TrackNesting(op);
    // 整槽先归零：本条 Op 不用的字段（例如 Op(INT_ST_CALL, nullptr, nullptr, …) 的
    // name1）必须留空，不能带上一次编译的残值 —— _intCode 是复用的定长缓冲，
    // 而 export.cpp 是无条件把 name1/2/3 写进 IR JSON 的。
    memset(&_intCode[_intCodeLen], 0, sizeof(_intCode[_intCodeLen]));
    _intCode[_intCodeLen].op = op;
    if(name1) CopyName(_intCode[_intCodeLen].name1, name1);
    if(name2) CopyName(_intCode[_intCodeLen].name2, name2);
    if(name3) CopyName(_intCode[_intCodeLen].name3, name3);
    _intCode[_intCodeLen].literal = lit;
    // 批BO：归属表与 _intCode 同下标增长（pc -> key），一条 Op 一个格子。
    _opOwner.push_back(_curBpKey);
    _intCodeLen++;
}
//-----------------------------------------------------------------------------
// IF 嵌套深度跟踪：INT_IF_* 进层、INT_END_IF 出层（INT_ELSE 不变层）。
// 用于跳转/标签的"同层"校验 —— 跳进或跳出 IF 组中间会让解释器的 ELSE/END_IF
// 配对扫描错乱，必须在编译期报出来。
//-----------------------------------------------------------------------------
void IntCodeBuilder::TrackNesting(int op)
{
    if(INT_IF_GROUP(op)) {
        _ifDepth++;
    } else if(op == INT_END_IF) {
        if(_ifDepth > 0) _ifDepth--;
    }
}
void IntCodeBuilder::Op(int op, char *name1, char *name2, SWORD lit)
{
    Op(op, name1, name2, nullptr, lit);
}
void IntCodeBuilder::Op(int op, char *name1, SWORD lit)
{
    Op(op, name1, nullptr, nullptr, lit);
}
void IntCodeBuilder::Op(int op, char *name1, char *name2)
{
    Op(op, name1, name2, nullptr, 0);
}
void IntCodeBuilder::Op(int op, char *name1)
{
    Op(op, name1, nullptr, nullptr, 0);
}
void IntCodeBuilder::Op(int op)
{
    Op(op, nullptr, nullptr, nullptr, 0);
}
//-----------------------------------------------------------------------------
// Compile the instruction that the simulator uses to keep track of which
// nodes are energized (so that it can display which branches of the circuit
// are energized onscreen). The MCU code generators ignore this, of course.
//-----------------------------------------------------------------------------
void IntCodeBuilder::SimState(BOOL *b, char *name)
{
    if(_isGenRun)
        return;
    // 原来这两族直写 _intCode[_intCodeLen++]，绕过了 Op() 的容量护栏
    if(_intCodeLen >= MAX_INT_OPS) {
        LdUtil::Fatal(Lang::Tr("Out of intermediate code space (max %d ops) "
            "while building the simulation display."), (int)MAX_INT_OPS);
        return;
    }
    memset(&_intCode[_intCodeLen], 0, sizeof(_intCode[_intCodeLen]));
    _intCode[_intCodeLen].op = INT_SIMULATE_NODE_STATE;
    CopyName(_intCode[_intCodeLen].name1, name);
    _intCode[_intCodeLen].poweredAfter = b;
    _opOwner.push_back(_curBpKey);   // 批BO：与 _intCode 同下标（这两族 export 侧会跳过）
    _intCodeLen++;
}
void IntCodeBuilder::SimLeafState(BOOL *b, char *name)
{
    if(_isGenRun)
        return;
    if(_intCodeLen >= MAX_INT_OPS) {
        LdUtil::Fatal(Lang::Tr("Out of intermediate code space (max %d ops) "
            "while building the simulation display."), (int)MAX_INT_OPS);
        return;
    }
    memset(&_intCode[_intCodeLen], 0, sizeof(_intCode[_intCodeLen]));
    _intCode[_intCodeLen].op = INT_SIMULATE_LEAF_STATE;
    CopyName(_intCode[_intCodeLen].name1, name);
    _intCode[_intCodeLen].poweredAfter = b;
    _opOwner.push_back(_curBpKey);   // 批BO：与 _intCode 同下标（这两族 export 侧会跳过）
    _intCodeLen++;
}
//-----------------------------------------------------------------------------
// printf-like comment function
//-----------------------------------------------------------------------------
void IntCodeBuilder::Comment(char *str, ...)
{
    va_list f;
    char buf[MAX_NAME_LEN];
    va_start(f, str);
    // 梯级注释是用户文本，裸 vsprintf 进定长缓冲会溢出；顺手补上漏掉的 va_end
    vsnprintf(buf, sizeof(buf), str, f);
    va_end(f);
    Op(INT_COMMENT, buf);
}

//-----------------------------------------------------------------------------
// Calculate the period in scan units from the period in microseconds, and
// raise an error if the given period is unachievable.
//-----------------------------------------------------------------------------
int IntCodeBuilder::TimerPeriod(int pr)
{
    if(_plc->cycleTime <= 0) {
        // 除数是扫描周期：0 周期在编译期就是硬错（原版在这里整数除零崩进程）
        LdUtil::Fatal(Lang::Tr("Cycle time must be positive (in microseconds)."));
        return -1;
    }
    int period = (pr / _plc->cycleTime) - 1;

    if(period < 1)  {
        // period<1 会让"ET < period"恒假，定时器当拍即通 —— 定时功能静默消失，致命。
        LdUtil::Fatal(Lang::Tr("Timer period too short (needs faster cycle time)."));
    }
    if(period >= (1 << 15)) {
        LdUtil::Fatal(Lang::Tr("Timer period too long (max 32767 times cycle time); use a "
            "slower cycle time."));
    }

    return period;
}

//-----------------------------------------------------------------------------
// Is an expression that could be either a variable name or a number a number?
//-----------------------------------------------------------------------------
BOOL IntUtil::IsNumber(char *str)
{
    if(*str == '-' || isdigit(static_cast<unsigned char>(*str))) {
        return TRUEQ;
    } else if(*str == '\'') {
        // special case--literal single character
        return TRUEQ;
    } else {
        return FALSEQ;
    }
}

//-----------------------------------------------------------------------------
// Report an error if a constant doesn't fit the runtime value width.
// 原版写成 SWORD(int64) 比 int64 上下界，条件恒假 -> 死代码；而常量的真实
// 静默截断发生在 CheckMakeNumber 的 atoll 溢出（返回 LLONG_MIN/MAX 且不报错），
// 故这里按存储宽度显式校验，并把 int32 的历史说法改为实际的 int64。
//-----------------------------------------------------------------------------
void IntUtil::CheckConstantInRange(SWORD v)
{
    if(v == LLONG_MIN || v == LLONG_MAX) {
        // atoll 溢出专用哨兵：正常程序不会用到这两个边界值
        LdUtil::Fatal(Lang::Tr("Constant %lld is out of range (int64 storage)."), v);
    }
}

//-----------------------------------------------------------------------------
// Try to turn a string into a constant, and raise an error if
// something bad happens when we do so (e.g. out of range).
//-----------------------------------------------------------------------------
SWORD IntUtil::CheckMakeNumber(char *str)
{
    SWORD val;

    if(*str == '\'') {
        val = str[1];
    } else {
        errno = 0;
        char *endp = nullptr;
        val = std::strtoll(str, &endp, 10);
        if(errno == ERANGE) {
            // 溢出时 strtoll 返回边界值：按原文报错，避免把用户输入的数值改写后
            // 再打印，看不出是哪一个字面量出的问题。
            LdUtil::Error(Lang::Tr("Constant '%s' is out of range (int64 storage)."), str);
            val = 0;
        } else if(strchr(str, '#') == nullptr && !IntUtil::IsRealNumber(str)) {
            // 只解析了前缀也必须报：'12abc' / '-X' 以前分别静默变成 12 / 0，
            // 现场表现是"填的值和跑出来的值不是一回事"。
            // 两处**不动**：带 '#' 的 16#FF / 2#1010 按十进制前缀解释是既有口径；
            // 成形 REAL 字面量（2.5 / 1e9）在整数路径上按旧行为截断 —— 那是
            // REAL→INT 窄化的既定语义，由调用点自己的"类型不符"诊断负责说明。
            while(endp != nullptr && *endp == ' ') endp++;
            if(endp == str || *endp != '\0') {
                LdUtil::Error(Lang::Tr("'%s' is not a clean integer constant."), str);
                val = 0;
            }
        }
    }

    IntUtil::CheckConstantInRange(val);

    return val;
}
//-----------------------------------------------------------------------------
// 是否是 REAL 字面量。整串必须形如
//   [+-] ( 数字+ [ '.' 数字* ] | '.' 数字+ ) [ ('e'|'E') [+-] 数字+ ]
// 判据刻意收紧到"必须有小数点或指数"：纯整数串继续交给 CheckMakeNumber，整数
// 路径的产物因此一字不变（现有测试是这条边界的护栏）。
//
// 为什么不复用 IsNumber：IsNumber 只看首字符，"3.14" 在它那里已经是"常量"了，
// 于是 CheckMakeNumber 的 atoll 把 3.14 静默截成 3 —— 这个洞就是本函数要堵的。
// IsNumber 本身不动：它被定时器/计数器/伺服/属性对话框等十几处当"是不是常量"用，
// 改它的语义会连坐（调用点要的是"是不是常量"，不是"是不是实数"）。
//
// 含 '#' 的串一律不认：16#FF / 2#1010 这类 ST 前缀形态在整数侧按 atoll 解析是
// 既有行为（本任务不动它）；若这里也认，同一个字面量会被两处按两种值解释。
//-----------------------------------------------------------------------------
BOOL IntUtil::IsRealNumber(const char *str)
{
    if(str == nullptr) return FALSEQ;
    if(strchr(str, '#') != nullptr) return FALSEQ;
    const char *p = str;
    if(*p == '+' || *p == '-') p++;
    int digits = 0;
    while(isdigit((unsigned char)*p)) { p++; digits++; }
    bool hasDot = false;
    if(*p == '.') {
        hasDot = true;
        p++;
        while(isdigit((unsigned char)*p)) { p++; digits++; }
    }
    if(digits == 0) return FALSEQ;
    if(*p == 'e' || *p == 'E') {
        p++;
        if(*p == '+' || *p == '-') p++;
        int expDigits = 0;
        while(isdigit((unsigned char)*p)) { p++; expDigits++; }
        // "1e" / "1e+" 既不是合法实数也不是合法整数：不认，让它按名字走原有路径
        // （由 CheckMakeNumber/装载期报错），本函数不自造新口径。
        if(expDigits == 0) return FALSEQ;
        return *p == '\0' ? TRUEQ : FALSEQ;
    }
    if(!hasDot) return FALSEQ;   // 没有小数点也没有指数 = 整数串
    return *p == '\0' ? TRUEQ : FALSEQ;
}
//-----------------------------------------------------------------------------
// 把 REAL 字面量文本转成 double；转不动就报一次（与 CheckMakeNumber 同口径：
// 报出来，但不静默把用户写的数改写成另一个像样的值）。
//-----------------------------------------------------------------------------
double IntUtil::CheckMakeReal(const char *str)
{
    if(str == nullptr || *str == '\0') return 0.0;
    if(*str == '\'') {
        // 字符字面量在实型上下文里就是它的字符码（与整数侧 CheckMakeNumber 同值）。
        return static_cast<double>(static_cast<unsigned char>(str[1]));
    }
    errno = 0;
    char *end = nullptr;
    double v = std::strtod(str, &end);
    if(end == str) {
        LdUtil::Error(Lang::Tr("Real constant '%s' could not be parsed."), str);
        return 0.0;
    }
    if(errno == ERANGE) {
        // 上溢留着 strtod 的 ±inf、下溢留着 0（IEEE 语义，解释器的 FDIV 同口径），
        // 但必须吭一声：静默把 1e400 变成 inf 用户看不出来。
        LdUtil::Error(Lang::Tr("Real constant '%s' over/underflows the double range."), str);
    }
    return v;
}
//-----------------------------------------------------------------------------
// 定时器/计数器编译前的操作数体检：
//   · 实例名与 PT/PV 为空串 → 致命。空串既不是常量也不是合法变量名，原实现把
//     它当"变量名"走变量路径，生成 `store := "" / ct` 的除法 —— 被除数为 0 →
//     定时器当拍即通、计数器永不置位（静默错误；本该拦住的 TimerPeriod 越界
//     校验也因为空串不进常量分支而走不到）。
//   · PT/PV 是实数形态（带小数点/指数）→ 致命。定时器/计数器是整数语义，
//     atoll 会把 "9.9" 静默读成 9。MOVE/数学/比较已由 ClassifyOperand 分流到
//     浮点路径，这几处此前漏了。
// 两者都判致命：编译失败会让宿主丢弃产物，比"产出一份看着对的错码"安全。
//-----------------------------------------------------------------------------
static void RequireTcName(const char *name, const char *element)
{
    if(name == nullptr || name[0] == '\0') {
        LdUtil::Fatal(Lang::Tr("%s has no instance name; double-click the element "
            "and give it one."), element);
    }
}
static void RequireTcParam(const char *text, const char *name, const char *what,
                           const char *element)
{
    if(text == nullptr || text[0] == '\0') {
        LdUtil::Fatal(Lang::Tr("%s of %s '%s' is empty; double-click the element "
            "and set it."), what, element, name);
        return;
    }
    if(IntUtil::IsRealNumber(text)) {
        LdUtil::Fatal(Lang::Tr("%s of %s '%s' is a real constant ('%s') but the "
            "timer/counter path is integer; use an integer value."),
            what, element, name, text);
    }
}
//-----------------------------------------------------------------------------
// 定时器整定值的体检 + 换算（标准时间格式 T#2s / T#200ms）：
//   常数（字面量 / 旧式裸数字）→ 返回 Literal/BareNumber，ptUs 是整定值的微秒数；
//   变量名                     → 返回 Name（运行期按**毫秒**折算成拍数，见
//                                EmitVarPtPeriod），ptUs 无意义；
//   空 / 实数 / 写错的字面量    → 返回 Bad（致命）：调用方 break 掉这个元件，
//                                "产出一份看着对的错码"比编不过更糟。
// 旧式裸数字（旧版对话框写出的微秒值）另外给一条**可操作**的诊断：单位口径已经
// 从"裸数字=微秒"改成"裸数字=毫秒、时间一律写 T#…"，静默按毫秒重算会让旧工程的
// 定时时间整体差 1000 倍 —— 那是本仓最忌讳的静默错值。
//-----------------------------------------------------------------------------
IntCodeBuilder::TimerInfo IntCodeBuilder::TimerPreset(ElemTimer *t)
{
    TimerInfo info;
    long long us = 0;
    std::string why;
    info.kind = LdTime::Resolve(t->delay, &us, &why);
    if(info.kind == LdTime::Kind::Bad) {
        LdUtil::Fatal(Lang::Tr("定时器 '%s' 的整定值 '%s' 非法：%s"),
                      t->name, t->delay, why.c_str());
        return info;
    }
    if(info.kind == LdTime::Kind::BareNumber) {
        LdUtil::Error(Lang::Tr("定时器 '%s' 的整定值 '%s' 是旧式裸数字（按微秒解释）。"
                               "时间现在一律写标准格式，等同于 '%s'；"
                               "裸数字的新口径是毫秒，不改写会被按毫秒重算。"),
                      t->name, t->delay, LdTime::Text(us).c_str());
    }
    // TimerPeriod 收 int（微秒）：超宽的字面量先在这里拦下，别让它静默截断
    if(us > 2147483647LL || us < -2147483648LL) {
        LdUtil::Fatal(Lang::Tr("Timer '%s' preset '%s' is out of range (max 2147 s)."),
                      t->name, t->delay);
        info.kind = LdTime::Kind::Bad;
        return info;
    }
    info.us = us;
    return info;
}
//-----------------------------------------------------------------------------
// 变量整定值 → 拍数暂存槽。PT 变量按**毫秒**（与 ST/FBD 的 TIME 同口径），而扫描
// 周期是微秒，所以先 ×1000 再除；乘法的两个操作数都必须是变量名，故先把 1000 物化
// 进 $<T>_scale。原实现是 store := PT / cycleUs —— 那是"PT 变量按微秒"的旧口径。
//-----------------------------------------------------------------------------
void IntCodeBuilder::EmitVarPtPeriod(char *timerName, char *ptVar, char *store)
{
    if(_plc->cycleTime <= 0) {
        LdUtil::Fatal(Lang::Tr("Invalid PLC cycle time (%lld us); must be > 0."),
                      static_cast<long long>(_plc->cycleTime));
        return;
    }
    char ct[MAX_NAME_LEN];
    char scale[MAX_NAME_LEN];
    char ptUs[MAX_NAME_LEN];
    EmitName(ct, sizeof(ct), "$%s_ct", timerName);
    EmitName(scale, sizeof(scale), "$%s_scale", timerName);
    EmitName(ptUs, sizeof(ptUs), "$%s_ptus", timerName);
    Op(INT_SET_VARIABLE_TO_LITERAL, ct, SWORD(_plc->cycleTime));
    Op(INT_SET_VARIABLE_TO_LITERAL, scale, SWORD(1000));
    Op(INT_SET_VARIABLE_MULTIPLY, ptUs, ptVar, scale, 0);
    // 与常数 PT 的 TimerPeriod() 同口径（pr/cycleTime - 1）：TON 的判定是
    // "T < period 时 T++"，少这个 -1 会让变量 PT 比常数 PT 晚一拍翻转。
    // 先除再减 1，避免 ptUs < ct 时向零截断得到 0 而非 -1。
    Op(INT_SET_VARIABLE_DIVIDE, store, ptUs, ct, 0);
    Op(INT_SET_VARIABLE_TO_LITERAL, scale, SWORD(1));
    Op(INT_SET_VARIABLE_SUBTRACT, store, store, scale, 0);
}
//-----------------------------------------------------------------------------
// ST_CALL 的映射串体检：实参可以直写时长字面量（"PT=T#2s"，即 CODESYS 画布上的
// 写法），但链接器（common/StLink）的实参必须是名字（IsIdent），字面量在那里是
// "未声明的变量"级硬错。所以这里先把字面量物化进本元件私有的暂存槽
//   $st<序号>_<形参> := <毫秒>
// 映射里换成槽名 —— 与 FBD 的常量节点同一条思路（那边也是先物化为槽再进 ST_CALL）。
// 暂存槽赋值放在**本元件的 IF 之外**：与调用是否被执行无关，值恒定，写多次幂等。
// 变量名/裸数字/其它文本原样透传：前两者链接期本来就是合法实参，后者该由链接器
// 按它自己的口径报错（这里不抢着判），只有**写得像字面量但非法**才当场点名。
//-----------------------------------------------------------------------------
std::string IntCodeBuilder::StCallMapping(const ElemStCall &sc)
{
    std::string out;
    const char *m = sc.mapping;
    while(*m) {
        const char *comma = strchr(m, ',');
        const size_t len = comma ? static_cast<size_t>(comma - m) : strlen(m);
        std::string pair(m, len);
        const size_t eq = pair.find('=');
        if(eq != std::string::npos && eq + 1 < pair.size()) {
            std::string actual = pair.substr(eq + 1);
            const size_t b = actual.find_first_not_of(" \t");
            const size_t e = actual.find_last_not_of(" \t");
            actual = (b == std::string::npos) ? std::string() : actual.substr(b, e - b + 1);
            long long us = 0;
            std::string why;
            const LdTime::Kind kind = actual.empty()
                ? LdTime::Kind::Name : LdTime::Resolve(&actual[0], &us, &why);
            if(kind == LdTime::Kind::Literal) {
                std::string formal = pair.substr(0, eq);
                const size_t fb = formal.find_first_not_of(" \t");
                const size_t fe = formal.find_last_not_of(" \t");
                formal = (fb == std::string::npos) ? formal : formal.substr(fb, fe - fb + 1);
                char slot[MAX_NAME_LEN];
                EmitName(slot, sizeof(slot), "$st%u_%s", ++_stCallLitSeq, formal.c_str());
                // TIME 在本运行时就是毫秒整数（见 IecLib 的 TON/TOF 声明），
                // 亚毫秒的字面量在这里落到 0ms —— LdTime::Resolve 已拒过非法写法
                Op(INT_SET_VARIABLE_TO_LITERAL, slot, SWORD(us / 1000));
                pair = formal + "=" + slot;
            } else if(kind == LdTime::Kind::Bad && actual.find('#') != std::string::npos) {
                LdUtil::Fatal(Lang::Tr("ST_CALL '%s' 的实参 '%s' 不是合法时长：%s"),
                    sc.pou, actual.c_str(), why.c_str());
            }
        }
        if(!out.empty()) out += ',';
        out += pair;
        m += len + (comma ? 1 : 0);
    }
    return out;
}
//-----------------------------------------------------------------------------
// 整数语义指令（RANGE）上的实数常量同样会被 atoll 静默截断，在这里拦下。
//-----------------------------------------------------------------------------
static void RejectRealInIntPath(const char *text, const char *what)
{
    if(text != nullptr && IntUtil::IsRealNumber(text)) {
        LdUtil::Fatal(Lang::Tr("%s is a real constant ('%s') but this instruction "
            "is integer; use an integer value."), what, text);
    }
}
//-----------------------------------------------------------------------------
// 标识符比较：IEC 的名字大小写不敏感，而声明文本来自宿主工程（编辑器那边
// 的 globals/POU vars 用什么大小写没有约束），所以判据必须也是 CI 的。
//-----------------------------------------------------------------------------
static bool SameIdentCI(const char *a, const char *b)
{
    for(; *a && *b; a++, b++) {
        if(tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    }
    return *a == '\0' && *b == '\0';
}
//-----------------------------------------------------------------------------
// 声明类型文本是否是实型：只认标量 REAL/LREAL。"ARRAY [0..3] OF REAL" 的开头
// 标识符是 ARRAY，自然落回假 —— 梯形图元件的操作数是标量名，数组元素（speed[2]）
// 在声明表里查不到就是查不到，按整数路径走比"猜一个元素的类型"安全。
//-----------------------------------------------------------------------------
BOOL IntUtil::IsRealType(const char *type)
{
    if(type == nullptr) return FALSEQ;
    const char *p = type;
    while(*p == ' ' || *p == '\t') p++;
    char head[MAX_NAME_LEN];
    size_t n = 0;
    while(*p && (isalnum((unsigned char)*p) || *p == '_') && n + 1 < sizeof(head)) {
        head[n++] = *p++;
    }
    head[n] = '\0';
    return (SameIdentCI(head, "REAL") || SameIdentCI(head, "LREAL")) ? TRUEQ : FALSEQ;
}
//-----------------------------------------------------------------------------
// 在宿主传入的声明表里查一个名字的声明类型；找不到返回 nullptr。
// 表是宿主每次编译临时摊平的 vector（见 export.h），这里只读不改。
//-----------------------------------------------------------------------------
const char *IntUtil::FindDeclaredType(const LdVarTypeTable *types, const char *name)
{
    if(types == nullptr || types->entries == nullptr || types->count <= 0)
        return nullptr;
    if(name == nullptr || name[0] == '\0') return nullptr;
    for(int i = 0; i < types->count; i++) {
        const char *n = types->entries[i].name;
        if(n == nullptr) continue;
        if(SameIdentCI(n, name)) return types->entries[i].type;
    }
    return nullptr;
}
int IntUtil::FindDeclaredBits(const LdVarTypeTable *types, const char *name)
{
    if(types == nullptr || types->entries == nullptr || types->count <= 0)
        return 0;
    if(name == nullptr || name[0] == '\0') return 0;
    for(int i = 0; i < types->count; i++) {
        const char *n = types->entries[i].name;
        if(n == nullptr) continue;
        if(SameIdentCI(n, name)) return types->entries[i].bits;
    }
    return 0;
}
//-----------------------------------------------------------------------------
// 递归收集定时器/计数器元件的实例名（见 intcode.h 的 _tcInstNames 说明）。
// TON/TOF/RTO 走 union 的 timer 分支、CTU/CTD/CTC 走 counter 分支 —— 两分支的
// name 同偏移，但按类型分开取避免又一处类型双关。
//-----------------------------------------------------------------------------
static void CollectTcNamesFrom(int which, void *any,
                               std::vector<std::string> &timers,
                               std::vector<std::string> &counters)
{
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            for(int i = 0; i < s->count; i++)
                CollectTcNamesFrom(s->contents[i].which, s->contents[i].d.any,
                                   timers, counters);
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            for(int i = 0; i < p->count; i++)
                CollectTcNamesFrom(p->contents[i].which, p->contents[i].d.any,
                                   timers, counters);
            break;
        }
        case ELEM_TON:
        case ELEM_TOF:
        case ELEM_RTO: {
            ElemLeaf *l = static_cast<ElemLeaf *>(any);
            if(l->d.timer.name[0] != '\0') timers.push_back(l->d.timer.name);
            break;
        }
        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC: {
            ElemLeaf *l = static_cast<ElemLeaf *>(any);
            if(l->d.counter.name[0] != '\0') counters.push_back(l->d.counter.name);
            break;
        }
        default:
            break;
    }
}
void IntCodeBuilder::CollectTimerCounterNames()
{
    _timerInstNames.clear();
    _counterInstNames.clear();
    if(_plc == nullptr) return;
    for(int i = 0; i < _plc->numRungs; i++)
        CollectTcNamesFrom(ELEM_SERIES_SUBCKT, _plc->rungs[i],
                           _timerInstNames, _counterInstNames);
}
static bool NameInListCI(const std::vector<std::string> &names, const char *name)
{
    if(name == nullptr || name[0] == '\0') return false;
    for(const std::string &n : names) {
        if(SameIdentCI(n.c_str(), name)) return true;
    }
    return false;
}
bool IntCodeBuilder::IsTimerCounterInstance(const char *name) const
{
    return NameInListCI(_timerInstNames, name) || NameInListCI(_counterInstNames, name);
}
bool IntCodeBuilder::IsTimerInstance(const char *name) const
{
    return NameInListCI(_timerInstNames, name);
}
//-----------------------------------------------------------------------------
// 操作数的实型判定，三态而不是 bool。
// 根因：LD 元件只把操作数文本存进 ElemLeaf（char MAX_NAME_LEN），编译链手上没有
// 类型表，纯名字（speed）看不出是 INT 还是 REAL。而猜错的代价是不对称的：
//   · 把 REAL 槽按整数视图写（解释器 SetVar）会把槽的形态从 Real 翻成 Int，
//     值静默截断 —— 本仓出过同类事故（DREF(p)+1.0 把 REAL 槽按整数截断）；
//   · 反过来把 INT 槽按浮点视图读写只是隐式加宽，AsReal/AsInt 两侧都自洽。
// 所以 OPND_UNK（声明表里查不到的名字）一律不升级：整数路径的产物与本功能引入前
// 逐字节相同。
//
// 类型面的来源（三条，覆盖 LD 操作数的全部合法形态）：
//   ① 宿主声明表 LdVarTypeTable：编辑器把 globals / POU 变量 / ioBit 通道 / 轴状态
//      位摊平后传进来（见 EditorWindow.cpp 的 MakeLdVarTypes / VisibleVarDecls），
//      纯名字（speed）由它分 INT/REAL；
//   ② 字面量自证：带小数点/指数的常量一眼是 REAL（IsRealNumber）；
//   ③ 语法自证：直接地址（%IW4）与变量.位（speed.0）不需要声明表 —— 前者的位宽
//      写在地址里，后者恒是 BOOL 位访问，都属于"整数语义"，见下面的显式分支。
// 三条之外仍查不到的名字才落 OPND_UNK 兜底（整数路径）。
//-----------------------------------------------------------------------------
IntCodeBuilder::OperandKind IntCodeBuilder::ClassifyOperand(const char *text) const
{
    if(text == nullptr || text[0] == '\0') return OPND_INT;
    // 实型常量是"确定"的，先判；其它常量（整数、'c'、16#… 形态）归整数侧。
    if(IntUtil::IsRealNumber(text)) return OPND_REAL;
    if(IntUtil::IsNumber((char *)text)) return OPND_INT;
    // 直接地址（%IW4/%MD8/%QW2）：位宽从地址本身就能读出（W=16/D=32/L=64，
    // 无宽度字母或 X=位）。**位寻址的地址（%IX0.0/%MX1.3）值域是 0/1，不是
    // 实数**；带 B/W/D/L 的按整型处理。这里一律归 INT：地址区没有 REAL 形态
    //（%MW/%MD 都是整型槽），归 INT 既不会误升级、也让"混合读写 REAL 槽"
    // 这类隐患无从发生。OPND_INT 与 OPND_UNK 在产码上是同一条整数路径，
    // 给出确定态只是为了不把"能判定的"留在 UNK 里。
    if(text[0] == '%') {
        for(const char *p = text + 1; *p != '\0'; p++) {
            if(*p == 'X' || *p == 'x') return OPND_INT;   // 位地址：BOOL
            if(*p == 'B' || *p == 'W' || *p == 'D' || *p == 'L' ||
               *p == 'b' || *p == 'w' || *p == 'd' || *p == 'l')
                return OPND_INT;
        }
        return OPND_INT;
    }
    // 变量.位（"speed.0"）：声明表里只有基名（speed），带后缀整串查不到。
    // 位选择之后语义上是一个 BOOL 位，**绝不该**按基名的 REAL 类型升级 ——
    // 否则 `MOVE dest := speed.0` 会走浮点路径把位读成 0.0/1.0 双精度再写回
    // 整型槽。所以这里显式判成 INT（位访问恒是整数语义），不必再查声明表。
    {
        const char *dot = strchr(text, '.');
        if(dot != nullptr && dot != text) {
            bool tailAllDigits = true;
            for(const char *p = dot + 1; *p != '\0'; p++)
                if(*p < '0' || *p > '9') { tailAllDigits = false; break; }
            const char *base = dot + 1;
            if(*base != '\0' && tailAllDigits) return OPND_INT;
        }
    }
    const char *decl = IntUtil::FindDeclaredType(_types, text);
    if(decl != nullptr) return IntUtil::IsRealType(decl) ? OPND_REAL : OPND_INT;
    return OPND_UNK;
}
//-----------------------------------------------------------------------------
// 浮点 Op 的落点：double 进 realLit、并置 literalIsReal，export.cpp 据此写
// IR 的 literalKind:"real"（见 intcode.h 的 IntOp 注释）。整数字面量在浮点
// Op 上不算错（隐式加宽），但走的是同一条路，所以这里不收 SWORD 版本。
//-----------------------------------------------------------------------------
void IntCodeBuilder::OpReal(int op, char *name1, double lit)
{
    int before = _intCodeLen;
    Op(op, name1, nullptr, nullptr, 0);
    // Op() 容量不足时已经判了致命、也没追加这一条 —— 必须看出来，否则会去改
    // 上一条 Op 的字面量（那是别的元件的值）。
    if(_intCodeLen == before) return;
    _intCode[before].realLit = lit;
    _intCode[before].literalIsReal = TRUEQ;
}
//-----------------------------------------------------------------------------
// Return an integer power of ten.
//-----------------------------------------------------------------------------
static int TenToThe(int x)
{
    int i;
    int r = 1;
    for(int i = 0; i < x; i++) {
        r *= 10;
    }
    return r;
}

//-----------------------------------------------------------------------------
// 操作数文本"像不像表达式"。
//
// 本引擎的 LD 操作数只认三种：①常量（整数/实数/字符字面量）②位变量名 ③变量.位
// （0..63）。像 "X0+X1"、"Arr[2]"、"Motor.Run"、"X0 AND Y1" 这样的串**不是**名字，
// 但旧实现会把它原样登记成一个符号 —— 运行期没人写它，值恒 0：不报错、不生效，
// 而界面上看起来一切正常。这类"静默恒 0"是 LD 里最难查的一种失败，所以在编译期
// 就拦下来并说清替代写法。
//
// 判据宁松勿严：只认"一眼就不是名字"的字符（空白/运算符/括号/下标/逗号/非位号的点）。
// 存疑的一律放过，与旧行为一致 —— 误杀会在改名/导入老工程时炸出一堆假错。
//-----------------------------------------------------------------------------
static bool OperandLooksLikeExpression(const char *text)
{
    if(text == nullptr || text[0] == '\0') return false;
    const size_t n = strlen(text);
    if(n >= 2 && text[0] == '\'' && text[n-1] == '\'') return false;   // 字符字面量
    // IEC 直接地址（%IX0.0 / %MW8_000 / %QW1）：'%' 不是合法标识符字符，但它是
    // **合法操作数**。不放行的话，用户在触点/线圈里填 CODESYS 风格的 "%I0.0" 会被
    // CheckOperandText 判成表达式而致命。文法与 common/DirectAddr 对齐（这里是
    // 轻量副本，避免梯形图库反向依赖 common）。
    if(text[0] == '%') {
        const char *p = text + 1;
        if(*p != 'I' && *p != 'Q' && *p != 'M') return true;
        p++;
        if(*p == 'X' || *p == 'B' || *p == 'W' || *p == 'D' || *p == 'L') p++;
        bool seenDigit = false, seenDot = false;
        for(; *p != '\0'; p++) {
            if(*p >= '0' && *p <= '9') { seenDigit = true; continue; }
            if(*p == '_') continue;                       // IEC 下划线分隔
            if(*p == '.' && !seenDot && seenDigit) { seenDot = true; continue; }
            return true;                                  // 其它字符 = 不是地址
        }
        return false;                                     // 形态合法
    }
    bool seenDot = false;
    for(const char *s = text; *s != '\0'; s++) {
        const char c = *s;
        if((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
           (c >= '0' && c <= '9')) continue;
        if(c == '.' && !seenDot) { seenDot = true; continue; }
        // 常量的一部分：开头一个负号（-5、-.5）、指数里的正负号（1e-3）
        if((c == '-' || c == '+') &&
           (s == text || s[-1] == 'e' || s[-1] == 'E'))
            continue;
        return true;   // 空白、运算符、括号、下标、逗号 …… 都不是名字
    }
    if(seenDot) {
        // "Motor.Run"：有点，但点后不是 0..63 的位号 → 既不是"变量.位"也不是变量名
        const char *p = strchr(text, '.') + 1;
        if(*p == '\0') return true;
        for(; *p != '\0'; p++)
            if(*p < '0' || *p > '9') return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
// Compile code to evaluate the given bit of ladder logic. The rung input
// state is in stateInOut before calling and will be in stateInOut after
// calling.
//-----------------------------------------------------------------------------
char * IntCodeBuilder::VarFromExpr(char *expr, char *tempName)
{
    if(IntUtil::IsNumber(expr)) {
        // 首字符像数字不等于就是常量："12+3" 会被 atoll 静默截成 12
        if(OperandLooksLikeExpression(expr)) {
            LdUtil::Fatal(Lang::Tr("'%s' 不是干净的常量：常量后面不能再接运算。"
                                   "请先算好写结果，或用运算块。"), expr);
        }
        Op(INT_SET_VARIABLE_TO_LITERAL, tempName, IntUtil::CheckMakeNumber(expr));
        return tempName;
    }
    CheckOperandText(expr, Lang::Tr("操作数"));
    return expr;
}

// 操作数文本的闸门（触点/线圈/运算操作数共用一句话）：表达式串一律致命并给替代写法。
// 返回 false = 这个元件不该继续产码（调用方 break）。
bool IntCodeBuilder::CheckOperandText(const char *text, const char *what)
{
    if(!OperandLooksLikeExpression(text)) return true;
    LdUtil::Fatal(Lang::Tr("%s 不支持表达式：'%s'。LD 操作数只认常量、位变量、"
                           "变量.位 —— 运算请用运算块（数学/比较），或改用 ST。"),
                  what, text);
    return false;
}
//-----------------------------------------------------------------------------
// Write-target gate (coil / Move-Math destination / RS output): the names
// TRUE/FALSE belong to the constant-contact pseudo-symbols - ELEM_CONTACTS
// evaluates them as literal constants by name, so no contact ever reads them
// back as variables. Using one as a write target produces a value that
// nothing can read: the project silently gains a "written but never read"
// variable. CODESYS rejects these names as "not a variable" too; report
// fatal and let the caller skip the element (same shape as CheckOperandText).
//-----------------------------------------------------------------------------
static bool CheckWriteTargetText(const char *text, const char *what)
{
    if(text == nullptr || text[0] == '\0') return true;
    const QString q = QString::fromLatin1(text).toLower();
    if(q != "true" && q != "false") return true;
    LdUtil::Fatal(Lang::Tr("%s 不能是常量 '%s'：TRUE/FALSE 是常量触点的专用符号，"
                           "写进去的值没有任何触点读得回来。请改用变量名。"),
                  what, text);
    return false;
}
//-----------------------------------------------------------------------------
// VarFromExpr 的实型版。两条规则：
//   · 常量一律物化进**浮点**暂存槽：整型常量按 IEC 的隐式加宽变 double
//     （`speed(REAL) > 5` 里的 5 就是这条），实数常量走 CheckMakeReal；
//   · 名字原样返回 —— 解释器的 GetReal 对整型形态的槽也是加宽读
//     （IrValue::AsReal 非 Real 形态返回 (double)i），不会截断。
// 暂存槽必须用**独立**的名字（调用方给 "$fscratch"/"$fscratch2"）：$scratch 在
// 整数路径上是 int 形态的槽，两处共用一个名字会让槽形态在两条路径间来回翻，
// 而符号表里那个名字也只能登记一种类型。
//-----------------------------------------------------------------------------
char * IntCodeBuilder::VarFromExprReal(char *expr, char *tempName)
{
    if(!IntUtil::IsNumber(expr)) {
        // 与整数路径同一条闸门（见 OperandLooksLikeExpression）
        CheckOperandText(expr, Lang::Tr("操作数"));
        return expr;
    }
    if(OperandLooksLikeExpression(expr)) {
        LdUtil::Fatal(Lang::Tr("'%s' 不是干净的常量：常量后面不能再接运算。"), expr);
    }
    double v = IntUtil::IsRealNumber(expr)
        ? IntUtil::CheckMakeReal(expr)
        : static_cast<double>(IntUtil::CheckMakeNumber(expr));
    OpReal(INT_SET_VARIABLE_TO_REAL, tempName, v);
    return tempName;
}
void IntCodeBuilder::IntCodeFromCircuit(int which, void *any, char *stateInOut)
{
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    // B-4: element-level breakpoint hook (CODESYS BreakPointList is keyed by
    // the element). Record the pc of the element's first op together with its
    // rung; Simulate stops the cycle there. Containers are not elements, and
    // comments/placeholders emit no op of their own - they must not claim the
    // next element's first pc.
    if(_bpCurRung >= 0 && which != ELEM_SERIES_SUBCKT &&
       which != ELEM_PARALLEL_SUBCKT && which != ELEM_COMMENT &&
       which != ELEM_PLACEHOLDER && l != nullptr && l->breakpoint) {
        elemBreakpointPcs.push_back(ElemBpEntry{_intCodeLen, _bpCurRung, l});
    }
    // 批BO：本段产码的归属 key。容器（串联/并联）自己的接线 Op 记**梯级级** key，
    // 真实元件记它自己的 key；_bpKeyOf 查不到的叶（注释/占位/填充——它们没有身份）
    // 同样落回梯级级。用守卫还原：并联每根腿之后还要补三条 Op，还原不干净就会把
    // 那些 Op 记到上一枚元件头上（判据见 element_bp_test 的"腿后 Op 仍属本级"）。
    BpKeyScope bpScope(this);
    if(_bpCurRung >= 0) {
        auto kit = (which == ELEM_SERIES_SUBCKT || which == ELEM_PARALLEL_SUBCKT)
                     ? _bpKeyOf.end() : _bpKeyOf.find(l);
        if(kit != _bpKeyOf.end()) {
            _curBpKey = kit->second;
        } else {
            // 容器与"没有身份的叶"落回梯级级（守卫的还原是主保证，这里是补一道：
            // 万一某条路径没经过守卫，也不至于把归属留给上一枚元件）
            auto rit = _bpRungKeyOf.find(_bpCurRung);
            _curBpKey = (rit != _bpRungKeyOf.end()) ? rit->second : std::string();
        }
    }
    BOOL setLeaf=false;
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            int i;
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            
            Comment(Lang::Tr("start series ["));
            for(i = 0; i < s->count; i++) {
                IntCodeFromCircuit(s->contents[i].which, s->contents[i].d.any,
                    stateInOut);
            }
            Comment(Lang::Tr("] finish series"));
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *pf = static_cast<ElemSubcktParallel *>(any);
            // 喂养模式（CODESYS 多引脚功能块样式）：最后一个成员是"引脚被支路
            // 喂着"的指令盒 —— 喂养关系 = 并联结构，判定与顺序的唯一出处是
            // ldmicro.h 的 LdFeedPinsOf（支路 m ↔ 第 m 条记录）。分支 m 的结果
            // 拷入该记录的引脚所对应的位（原生块 = 该引脚的实参位；ST_CALL =
            // mapping 里该形参的实参），分支不复接、不影响本级梯级状态；方块
            // 本体最后执行，EN = 本级梯级供电。
            if(pf->count >= 2) {
                const int lastWhich = pf->contents[pf->count-1].which;
                ElemLeaf *feedBox =
                    (lastWhich == ELEM_SERIES_SUBCKT ||
                     lastWhich == ELEM_PARALLEL_SUBCKT)
                        ? nullptr
                        : static_cast<ElemLeaf *>(pf->contents[pf->count-1].d.any);
                ElemFeedPin feedPins[LD_FEED_MAX_LEGS];
                const int fedN = (feedBox != nullptr)
                    ? LdFeedPinsOf(pf, feedPins, LD_FEED_MAX_LEGS) : 0;
                if(fedN > 0) {
                    // 喂养上下文：腿 m → 引脚 m 的内部位名（存量名字优先，
                    // 字段空着的新支路现合成）。盒体发射就靠它读引脚。
                    const LdFeedEmitCtx saved = s_feedEmit;
                    s_feedEmit.box = feedBox;
                    s_feedEmit.n = 0;
                    for(int i = 0; i < fedN && i < LD_FEED_MAX_LEGS; i++) {
                        LdFeedEmitPin &e = s_feedEmit.pin[s_feedEmit.n];
                        e.field = (lastWhich == ELEM_ST_CALL)
                            ? nullptr
                            : BoxBitInputField(lastWhich, feedBox, feedPins[i].row);
                        e.stCall = (lastWhich == ELEM_ST_CALL) ? &feedBox->d.stCall
                                                              : nullptr;
                        snprintf(e.formal, sizeof(e.formal), "%s",
                                 feedPins[i].formal);
                        LdFeedPinOperand(lastWhich, feedBox, feedPins[i],
                                         e.var, sizeof(e.var));
                        if(e.var[0] == '\0') GenSymFeedPin(e.var);
                        s_feedEmit.n++;
                    }

                    Comment(Lang::Tr("start parallel feed ["));
                    for(int m = 0; m < pf->count-1; m++) {
                        char parThis[MAX_NAME_LEN];
                        GenSymParThis(parThis);

                        // 分支是独立的信号支路，从能量母线取电（起始为 TRUE），
                        // 不继承本级梯级状态
                        Op(INT_SET_BIT, parThis);
                        IntCodeFromCircuit(pf->contents[m].which,
                            pf->contents[m].d.any, parThis);

                        // 拷贝的目的位与盒体读的位是同一个名字（上下文里那份）
                        if(m < s_feedEmit.n)
                            Op(INT_COPY_BIT_TO_BIT, s_feedEmit.pin[m].var, parThis);
                    }
                    IntCodeFromCircuit(lastWhich, feedBox, stateInOut);
                    s_feedEmit = saved;
                    Comment(Lang::Tr("] finish parallel feed"));
                    break;
                }
            }

            char parThis[MAX_NAME_LEN];
            GenSymParThis(parThis);

            char parOut[MAX_NAME_LEN];
            GenSymParOut(parOut);

            Comment(Lang::Tr("start parallel ["));

            Op(INT_CLEAR_BIT, parOut);

            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(i = 0; i < p->count; i++) {
                Op(INT_COPY_BIT_TO_BIT, parThis, stateInOut);

                IntCodeFromCircuit(p->contents[i].which, p->contents[i].d.any,
                    parThis);

                Op(INT_IF_BIT_SET, parThis);
                Op(INT_SET_BIT, parOut);
                Op(INT_END_IF);
            }
            Op(INT_COPY_BIT_TO_BIT, stateInOut, parOut);
            Comment(Lang::Tr("] finish parallel"));

            break;
        }
        case ELEM_CONTACTS: {
            // 空名 = 还没补名的 ??? 占位（见 draw.cpp 的 UnnamedOperandText）：
            // 硬报错并指明"双击补名"，而不是登记一个空符号让运行期恒 0。
            if(l->d.contacts.name[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("触点尚未命名（画布上显示 ???）：双击它填写 "
                                       "操作数后才能编译。"));
                break;
            }
            // 表达式串（"X0+X1"/"Motor.Run"/"X0 AND Y1"）不是变量名：当符号登记
            // 会恒 0（见 OperandLooksLikeExpression），先拦在编译期
            if(!CheckOperandText(l->d.contacts.name,
                                 Lang::Tr("触点"))) break;
            char storeName[MAX_NAME_LEN];
            GenSymContacts(storeName);
            char varName[MAX_NAME_LEN];
            int bit=0;
            auto name=l->d.contacts.name;
            QString nameQ=name;
            if(IntUtil::GetNameAndBit(name,varName,bit)){
                if(!l->d.contacts.rising&&!l->d.contacts.falling){
                    if(l->d.contacts.negated) {
                        Op(INT_IF_BIT_SET_IN_VAR, varName,bit);
                    }else{
                        Op(INT_IF_BIT_CLEAR_IN_VAR, varName,bit);
                    }
                    Op(INT_CLEAR_BIT, stateInOut);
                    Op(INT_END_IF);
                }else{
                    // 串联边沿触点只做逻辑与：满足跳变条件时保持上游 stateInOut 原值，
                    // 绝不能用 INT_SET_BIT 把已被上游拉低的 stateInOut 强行置 1。
                    if(l->d.contacts.rising) {
                       Op(INT_IF_BIT_SET_IN_VAR, varName,bit);
                            Op(INT_IF_BIT_SET, storeName);
                                Op(INT_CLEAR_BIT, stateInOut);
                            Op(INT_END_IF);
                       Op(INT_ELSE);
                            Op(INT_CLEAR_BIT, stateInOut);
                       Op(INT_END_IF);
                    }else if(l->d.contacts.falling) {
                        Op(INT_IF_BIT_CLEAR_IN_VAR, varName,bit);
                             Op(INT_IF_BIT_CLEAR, storeName);
                                 Op(INT_CLEAR_BIT, stateInOut);
                             Op(INT_END_IF);
                        Op(INT_ELSE);
                             Op(INT_CLEAR_BIT, stateInOut);
                        Op(INT_END_IF);
                    }
                    Op(INT_COPY_VAR_BIT_TO_BIT, storeName, varName,bit);
                }
            }else{
                char ctName[MAX_NAME_LEN];
                // 只有名字**确为本 POU 的定时器/计数器实例**时，才读它的
                // $<name>_bit 状态位。原实现按首字符 'T'/'C' 猜：普通位变量
                // Temp/Count/Timer1 也会被改写去读写不存在的派生槽（恒 0），
                // 逻辑静默改写。判据来自 CollectTimerCounterNames 的预扫描。
                if(IsTimerCounterInstance(name)){
                    EmitName(ctName, sizeof(ctName), "$%s_bit", name);
                    name=ctName;
                }
                if(nameQ.toLower()=="true"){
                    // Constant contact: materialize the literal's value into the
                    // "TRUE"/"FALSE" slot (the symbol's single home in the symbol
                    // table; the generic test block below reads it). Do NOT fold
                    // negation in here - negation is applied exactly once, by
                    // that test block (IF_BIT_SET vs IF_BIT_CLEAR). Folding it in
                    // at both places cancelled out, so `-|/|-TRUE` / `-|/|-FALSE`
                    // silently lost the negation and always behaved like the
                    // plain literal (canvas colouring inverted for negated
                    // contacts, so the picture and the logic lied together).
                    // Regression: edge_coil_test TestConstContacts.
                    Op(INT_SET_BIT, name);
                }else if(nameQ.toLower()=="false"){
                    Op(INT_CLEAR_BIT, name);
                }
                if(!l->d.contacts.rising&&!l->d.contacts.falling){
                    if(l->d.contacts.negated) {
                        Op(INT_IF_BIT_SET, name);
                    }else{
                        Op(INT_IF_BIT_CLEAR, name);
                    }
                    Op(INT_CLEAR_BIT, stateInOut);
                    Op(INT_END_IF);
                }else{
                    // 同上：串联边沿触点必须与上游 stateInOut 相与，不可无条件置位。
                    if(l->d.contacts.rising) {
                       Op(INT_IF_BIT_SET, name);
                            Op(INT_IF_BIT_SET, storeName);
                                Op(INT_CLEAR_BIT, stateInOut);
                            Op(INT_END_IF);
                       Op(INT_ELSE);
                            Op(INT_CLEAR_BIT, stateInOut);
                       Op(INT_END_IF);
                    }else if(l->d.contacts.falling) {
                        Op(INT_IF_BIT_CLEAR, name);
                             Op(INT_IF_BIT_CLEAR, storeName);
                                 Op(INT_CLEAR_BIT, stateInOut);
                             Op(INT_END_IF);
                        Op(INT_ELSE);
                             Op(INT_CLEAR_BIT, stateInOut);
                        Op(INT_END_IF);
                    }
                    Op(INT_COPY_BIT_TO_BIT, storeName, name);
                }
            }
            setLeaf=true;
            // Monitor coloring ("energized" appearance) must show the power the
            // contact actually passes to the next element, not the raw operand.
            // For an edge contact ( -(P)- / -(N)- ) the raw operand may stay ON
            // for many scans while the contact only emits a one-scan pulse, so
            // reading the operand made the contact look permanently powered while
            // the downstream coil was correctly OFF -> looked like a monitor bug.
            // Edge contacts therefore publish the pulse held in stateInOut.
            if(l->d.contacts.rising || l->d.contacts.falling){
                SimLeafState(&(l->poweredAfter), stateInOut);
            }else{
                SimLeafState(&(l->poweredAfter), name);
            }
            break;
        }
        case ELEM_LBL: {
            // 标签：不产码，登记当前位置为跳转目标。重名报错（两个 JMP 跳同一个
            // 标签是合法的，两个同名标签不是 —— 目标不唯一）。
            const std::string name = l->d.jmp.name;
            if(name.empty()) {
                // empty name = ??? placeholder (AddLbl inserted without a name): hard error pointing at the
                // double-click remedy (same family as contacts/coils/RES); don't register an empty label.
                LdUtil::Fatal(Lang::Tr("标签尚未命名（画布上显示 ???）：双击它填写 "
                                       "名字后才能编译。"));
                _labelError = true;
                break;
            }
            if(_labels.count(name)) {
                LdUtil::Error(Lang::Tr("Duplicate label '%s'."), name.c_str());
                _labelError = true;
                break;
            }
            _labels[name] = static_cast<int>(_intCodeLen);
            _labelDepth[name] = _ifDepth;
            break;
        }
        case ELEM_JMP: {
            // 跳转线圈：供电时跳到同名标签。目标可能在其后（前向引用），
            // 先发占位 Op，生成完毕后在 ResolveJumps 里回填。
            char name[MAX_NAME_LEN];
            strncpy(name, l->d.jmp.name, MAX_NAME_LEN - 1);
            name[MAX_NAME_LEN - 1] = '\0';
            if(name[0] == '\0') {
                // empty name = ??? placeholder (AddJmp inserted without a name): hard error, double-click to fill;
                // no placeholder Op jumping to an empty label (same ELEM_LBL family).
                LdUtil::Fatal(Lang::Tr("跳转线圈尚未命名（画布上显示 ???）：双击它填写 "
                                       "目标标签后才能编译。"));
                _labelError = true;
                break;
            }
            JmpFixup f;
            f.opIndex = _intCodeLen;
            f.label = name;
            f.isEnd = false;
            f.depth = _ifDepth;
            _jmpFixups.push_back(f);
            Op(INT_JMP_IF_BIT_SET, stateInOut, static_cast<SWORD>(0));
            break;
        }
        case ELEM_RET: {
            // 返回线圈：供电时跳到程序末尾（结束本次扫描，后续梯级不执行）。
            JmpFixup f;
            f.opIndex = _intCodeLen;
            f.label.clear();
            f.isEnd = true;
            f.depth = _ifDepth;
            _jmpFixups.push_back(f);
            Op(INT_JMP_IF_BIT_SET, stateInOut, static_cast<SWORD>(0));
            break;
        }
        case ELEM_COIL: {
        // 空名 = ??? 占位：硬报错并指明"双击补名"（同 ELEM_CONTACTS）
        if(l->d.coil.name[0] == '\0') {
            LdUtil::Fatal(Lang::Tr("线圈尚未命名（画布上显示 ???）：双击它填写 "
                                   "操作数后才能编译。"));
            break;
        }
        // 与触点同一道闸门：表达式串当符号登记会恒 0
        if(!CheckOperandText(l->d.coil.name, Lang::Tr("线圈"))) break;
        // Write target: a coil named TRUE/FALSE writes a value no contact can
        // read back (see CheckWriteTargetText).
        if(!CheckWriteTargetText(l->d.coil.name, Lang::Tr("线圈"))) break;
        char varName[MAX_NAME_LEN];
        int bit=0;
        // 边沿线圈 -(P)- / -(N)-（IEC 61131-3 §9）：只在该梯级能量**跳变**的那一拍
        // 输出一个周期，其余时刻目标位为 0。与 OSR/OSF 元件同构（"上次能量"隐藏位
        // + 本次比较），区别只在落点是线圈目标位而不是后续梯级的能量流。
        // 两个隐藏位走 GenSymOneShot：它们必须**跨周期保持**，用 $scratch 一类
        // 临时名会在同一拍内被别的元件覆盖。
        if(l->d.coil.rising || l->d.coil.falling) {
            char prevName[MAX_NAME_LEN];
            char curName[MAX_NAME_LEN];
            GenSymOneShot(prevName);   // 上一拍的能量
            GenSymOneShot(curName);    // 本次是否跳变（1 = 输出一拍）
            const BOOL hasBit =
                IntUtil::GetNameAndBit(l->d.coil.name, varName, bit);
            Op(INT_COPY_BIT_TO_BIT, curName, stateInOut);
            if(l->d.coil.rising) {
                // 上次为 1（且本次也是 1）→ 不是上升沿
                Op(INT_IF_BIT_SET, prevName);
                Op(INT_CLEAR_BIT, curName);
                Op(INT_END_IF);
            } else {
                // 下降沿：本次为 1 不是；本次为 0 且上次为 1 才是
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_BIT, curName);
                Op(INT_ELSE);
                Op(INT_IF_BIT_SET, prevName);
                Op(INT_SET_BIT, curName);
                Op(INT_END_IF);
                Op(INT_END_IF);
            }
            // 目标位每拍都要刷新：只置位不清零的话，上一拍的脉冲会一直留在目标里，
            // 看起来就成了"边沿线圈变成了锁存线圈"。
            if(hasBit) {
                Op(INT_CLEAR_VARIABLE_BIT, varName, bit);
                Op(INT_IF_BIT_SET, curName);
                Op(INT_SET_VARIABLE_BIT, varName, bit);
                Op(INT_END_IF);
            } else {
                Op(INT_CLEAR_BIT, l->d.coil.name);
                Op(INT_IF_BIT_SET, curName);
                Op(INT_SET_BIT, l->d.coil.name);
                Op(INT_END_IF);
            }
            Op(INT_COPY_BIT_TO_BIT, prevName, stateInOut);   // 记住本次能量
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), l->d.coil.name);
            break;
        }
        // Field access fix: this is the coil branch, read d.coil.name (union
        // layout made it harmless before - contacts.name and coil.name share
        // offset 0 - but the wrong member was confusing).
        if(IntUtil::GetNameAndBit(l->d.coil.name,varName,bit)){
            if(l->d.coil.negated) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_VARIABLE_BIT, varName,bit);
                Op(INT_ELSE);
                Op(INT_SET_VARIABLE_BIT, varName,bit);
                Op(INT_END_IF);
            } else if(l->d.coil.setOnly) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_SET_VARIABLE_BIT, varName,bit);
                Op(INT_END_IF);
            } else if(l->d.coil.resetOnly) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_VARIABLE_BIT, varName,bit);
                Op(INT_END_IF);
            } else {
                Op(INT_COPY_BIT_TO_VAR_BIT, varName, stateInOut ,bit);
            }
        }else{
            if(l->d.coil.negated) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_BIT, l->d.coil.name);
                Op(INT_ELSE);
                Op(INT_SET_BIT, l->d.coil.name);
                Op(INT_END_IF);
            } else if(l->d.coil.setOnly) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_SET_BIT, l->d.coil.name);
                Op(INT_END_IF);
            } else if(l->d.coil.resetOnly) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_BIT, l->d.coil.name);
                Op(INT_END_IF);
            } else {
                Op(INT_COPY_BIT_TO_BIT, l->d.coil.name, stateInOut);
            }
        }
            setLeaf=true;
            // 着色绑**流量**（进线圈的能量），不绑操作数值 —— 与边沿触点同一条
            // 先例（见本文件 ELEM_CONTACTS 末尾那段注释）。绑数值会让取反线圈在
            // 输入失电时显示得电（值 = !能量 = 1），S/R 线圈显示成锁存值而不是
            // "这一拍有没有喂到它"；普通线圈两者等值，所以这个错一直只在
            // 取反/S/R 上露头。边沿线圈那一支仍绑操作数：它写的就是单拍脉冲。
            SimLeafState(&(l->poweredAfter), stateInOut);
            break;
        }
        case ELEM_RTO: {
            SWORD period = 0;
            RequireTcName(l->d.timer.name, "RTO timer");
            const TimerInfo pt = TimerPreset(&l->d.timer);
            if(pt.kind == LdTime::Kind::Bad) break;
            char bitName[MAX_NAME_LEN];
            EmitName(bitName, sizeof(bitName), "$%s_bit", l->d.timer.name);
            if(pt.kind != LdTime::Kind::Name) {
                period = TimerPeriod(static_cast<int>(pt.us));
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.timer.name, period);
            } else {
                char storeName[MAX_NAME_LEN];
                EmitName(storeName, sizeof(storeName), "$%s_mult", l->d.timer.name);
                EmitVarPtPeriod(l->d.timer.name, l->d.timer.delay, storeName);
                Op(INT_IF_VARIABLE_GRT_VARIABLE, storeName, l->d.timer.name);
            }
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_INCREMENT_VARIABLE, l->d.timer.name);
                Op(INT_END_IF);
            Op(INT_CLEAR_BIT, stateInOut);
            Op(INT_CLEAR_BIT, bitName);
            Op(INT_ELSE);
            Op(INT_SET_BIT, stateInOut);
            Op(INT_SET_BIT, bitName);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_RES: {
            // Gating follows the EN/ENO modifier, same convention as MOVE/math:
            // a box inserted "without EN/ENO" has no EN pin, so CODESYS
            // evaluates it unconditionally.
            // VAR 被支路喂着时字段是空的：值取喂养上下文里那个内部位名
            // （就是喂拷贝写进去的那一个，见 LdFeedEmitCtx）。
            char *var = LdFeedEmitVarForField(l->d.reset.name);
            // Empty operand + pin not fed = the target was never filled in
            // (AddReset inserts it empty on purpose, CODESYS style). Fail like
            // the unnamed contact/coil -- emitting SET_VARIABLE_TO_LITERAL ""
            // would silently create an empty-named slot. A fed pin keeps its
            // field empty and is fine: `var` carries the synthesized feed bit.
            if(var == nullptr && l->d.reset.name[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("RES 的复位目标尚未命名：双击指令盒填写定时器/"
                                       "计数器（或喂入一条支路）后才能编译。"));
                break;
            }
            const bool gated = !l->d.reset.noEN;
            if(gated) Op(INT_IF_BIT_SET, stateInOut);
            Op(INT_SET_VARIABLE_TO_LITERAL, var ? var : l->d.reset.name);
            if(gated) Op(INT_END_IF);
            break;
        }

        // RS 复位优先触发器（Set/Reset 合一）：本级梯级供电（EN）时，
        // SET 置位 Q、RESET 复位 Q。SET 先评估、RESET 后评估 → 两者同时
        // 有效时复位优先。状态由**本盒自己的锁存位**在扫描间保持（FB 实例
        // 语义，CODESYS 的 RS 是带实例存储的功能块：引脚 Q 的值 = 实例自己
        // 的锁存输出，Q 操作数只是每次扫描被赋值的下游变量——BoxTreePainter
        // 的 SetBoxOutputMonitor 取的就是实例输出）。旧实现把锁存直接建在
        // Q 变量上：多只盒写同一个变量时互相串电（用户实测："逻辑问题，
        // 没有得电却亮了"——本支路没通，Q 却读到别只盒刚写进共享变量的 1，
        // 输出引线与喂养收线被点蓝）。
        case ELEM_RS: {
            // noEN=1: the EN/ENO row is gone and, exactly like CODESYS, the
            // first Bool input (SET) takes the rung connection - the incoming
            // power flow IS what drives SET (the drawing puts SET on the rung
            // line, see BoxFirstPinOnRung). Q drives the rung onwards.
            // Re-evaluating SET/RESET every scan is the FB semantics: Q keeps
            // its own state between scans.
            // SET/RESET 被支路喂着时字段是空的：值取喂养上下文里那个内部位名
            // （就是喂拷贝写进去的那一个，见 LdFeedEmitCtx）。
            // Q is the output-mapping write target: reject the TRUE/FALSE
            // constant names like every other write target (see
            // CheckWriteTargetText). Boxes without a downstream write keep the
            // field empty and skip the mapping below.
            if(l->d.rs.q[0] != '\0' &&
               !CheckWriteTargetText(l->d.rs.q, Lang::Tr("RS 输出")))
                break;
            char *setVar = LdFeedEmitVarForField(l->d.rs.set);
            char *resetVar = LdFeedEmitVarForField(l->d.rs.reset);
            const bool setFromRung = (l->d.rs.noEN != 0);
            // Empty operand + pin not fed = the operand was never filled in
            // (AddRs inserts the box with empty SET/RESET on purpose, CODESYS
            // style). Fail like the unnamed contact/coil -- emitting
            // IF_BIT_SET "" would silently read an empty-named slot. A fed pin
            // keeps its field empty and is fine: setVar/resetVar above carry
            // the synthesized feed bit name in that case.
            if(!setFromRung && setVar == nullptr && l->d.rs.set[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("RS 的置位输入 SET 尚未命名：双击指令盒填写 "
                                       "操作数（或喂入一条支路）后才能编译。"));
                break;
            }
            if(resetVar == nullptr && l->d.rs.reset[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("RS 的复位输入 RESET 尚未命名：双击指令盒填写 "
                                       "操作数（或喂入一条支路）后才能编译。"));
                break;
            }
            // 锁存位键 = 实例名（FB 实例语义，与 CODESYS 的 <实例>.<成员> 同构；
            // 实例名保证程序内唯一，见 Circuit::AddRs/RenameConflictingNames）。
            // 无名（还没过装载出口的极端旧档）= 退回序号键。
            char stateName[MAX_NAME_LEN];
            if(l->d.rs.name[0] != '\0')
                EmitName(stateName, sizeof(stateName), "$rs_%s_%s",
                         _symTag, l->d.rs.name);
            else
                GenSymRsState(stateName);
            if(setFromRung) {
                // 无 EN/ENO：EN 那一行不存在，SET 顶上梯级线 —— 入线能量就是
                // SET（画面上 SET 直接坐在梯级线上，见 BoxFirstPinOnRung）
                Op(INT_IF_BIT_SET, stateInOut);
                    Op(INT_SET_BIT, stateName);
                Op(INT_END_IF);
                Op(INT_IF_BIT_SET, resetVar ? resetVar : l->d.rs.reset);
                    Op(INT_CLEAR_BIT, stateName);
                Op(INT_END_IF);
                // Q 操作数 = 输出映射（CODESYS 的 Q=>变量）：每次扫描把实例
                // 输出写进变量；没填 Q 的盒没有下游可写
                if(l->d.rs.q[0] != '\0')
                    Op(INT_COPY_BIT_TO_BIT, l->d.rs.q, stateName);
                // 画面上 Q 把梯级线带向右方（见 BoxFirstPinOnRung 的摆法），后级
                // 元件就得由 Q 驱动 —— 与 ST_CALL 输出连接同款（stateInOut :=
                // 引脚值）。锁存状态拷贝必须放在两个 IF 之外无条件执行：
                // 复位那一拍 SET 侧能量往往还亮着，放在 IF 里后级会多亮一拍。
                Op(INT_COPY_BIT_TO_BIT, stateInOut, stateName);
            } else {
                Op(INT_IF_BIT_SET, stateInOut);
                    Op(INT_IF_BIT_SET, setVar ? setVar : l->d.rs.set);
                        Op(INT_SET_BIT, stateName);
                    Op(INT_END_IF);
                    Op(INT_IF_BIT_SET, resetVar ? resetVar : l->d.rs.reset);
                        Op(INT_CLEAR_BIT, stateName);
                    Op(INT_END_IF);
                    if(l->d.rs.q[0] != '\0')
                        Op(INT_COPY_BIT_TO_BIT, l->d.rs.q, stateName);
                Op(INT_END_IF);
            }
            setLeaf=true;
            // 无 EN 模式下 stateInOut 已拷贝为 stateName(Q)；有 EN 模式下 stateInOut 为 ENO，
            // 统一绑定 stateInOut 保证画布出线能流与后级真实执行条件一致。
            SimLeafState(&(l->poweredAfter), stateInOut);
            break;
        }

        case ELEM_TON: {
            SWORD period = 0;
            RequireTcName(l->d.timer.name, "TON timer");
            const TimerInfo pt = TimerPreset(&l->d.timer);
            if(pt.kind == LdTime::Kind::Bad) break;
            char bitName[MAX_NAME_LEN];
            EmitName(bitName, sizeof(bitName), "$%s_bit", l->d.timer.name);
            Op(INT_IF_BIT_SET, stateInOut);
            if(pt.kind != LdTime::Kind::Name) {
                period = TimerPeriod(static_cast<int>(pt.us));
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.timer.name, period);
            } else {
                char storeName[MAX_NAME_LEN];
                EmitName(storeName, sizeof(storeName), "$%s_mult", l->d.timer.name);
                EmitVarPtPeriod(l->d.timer.name, l->d.timer.delay, storeName);
                Op(INT_IF_VARIABLE_GRT_VARIABLE, storeName, l->d.timer.name);
            }
                Op(INT_INCREMENT_VARIABLE, l->d.timer.name);
                Op(INT_CLEAR_BIT, stateInOut);
                Op(INT_CLEAR_BIT,bitName);
                Op(INT_ELSE);
                Op(INT_SET_BIT,bitName);
                Op(INT_END_IF);
            Op(INT_ELSE);
            Op(INT_CLEAR_BIT,bitName);
            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.timer.name);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_TOF: {


            // All variables start at zero by default, so by default the
            // TOF timer would start out with its output forced HIGH, until
            // it finishes counting up. This does not seem to be what
            // people expect, so add a special case to fix that up.
            RequireTcName(l->d.timer.name, "TOF timer");
            const TimerInfo pt = TimerPreset(&l->d.timer);
            if(pt.kind == LdTime::Kind::Bad) break;
            const bool ptConst = (pt.kind != LdTime::Kind::Name);
            SWORD period = ptConst ? TimerPeriod(static_cast<int>(pt.us)) : 0;
            // 变量 PT 的拍数暂存槽：两处（首拍预载 + 每拍比较）都现算一次 —— PT 变量
            // 运行期可变，与原来"每处各算一遍"的写法一致
            char storeName[MAX_NAME_LEN] = {};
            if(!ptConst)
                EmitName(storeName, sizeof(storeName), "$%s_mult", l->d.timer.name);
            char bitName[MAX_NAME_LEN];
            EmitName(bitName, sizeof(bitName), "$%s_bit", l->d.timer.name);
            char antiGlitchName[MAX_NAME_LEN];
            EmitName(antiGlitchName, sizeof(antiGlitchName), "$%s_antiglitch", l->d.timer.name);
            Op(INT_IF_BIT_CLEAR, antiGlitchName);
                if(ptConst) {
                    Op(INT_SET_VARIABLE_TO_LITERAL, l->d.timer.name, period);
                } else {
                    // 预载量是**拍数**（原来是直接塞 PT 变量，量纲上就不对）
                    EmitVarPtPeriod(l->d.timer.name, l->d.timer.delay, storeName);
                    Op(INT_SET_VARIABLE_TO_VARIABLE, l->d.timer.name, storeName, 0);
                }

            Op(INT_END_IF);
            Op(INT_SET_BIT, antiGlitchName);
            
            Op(INT_IF_BIT_CLEAR, stateInOut);
            if(ptConst) {
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.timer.name, period);
            } else {
                EmitVarPtPeriod(l->d.timer.name, l->d.timer.delay, storeName);
                Op(INT_IF_VARIABLE_GRT_VARIABLE, storeName, l->d.timer.name);
            }
                Op(INT_INCREMENT_VARIABLE, l->d.timer.name);
                Op(INT_SET_BIT, stateInOut);
                Op(INT_SET_BIT, bitName);
                Op(INT_ELSE);
                Op(INT_CLEAR_BIT, bitName);
                Op(INT_END_IF);
            Op(INT_ELSE);
            Op(INT_SET_BIT, bitName);
            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.timer.name);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_CTU: {
            SWORD max=0;
            RequireTcName(l->d.counter.name, "CTU counter");
            RequireTcParam(l->d.counter.max, l->d.counter.name, "preset value PV", "CTU counter");
            char bitName[MAX_NAME_LEN];
            EmitName(bitName, sizeof(bitName), "$%s_bit", l->d.counter.name);
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    Op(INT_INCREMENT_VARIABLE, l->d.counter.name);
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);
            if(IntUtil::IsNumber(l->d.counter.max)) {   // 判据必须是 counter.max：timer.delay 是 union 里的另一个成员，写错时字面量/变量两种形态全走错支
                max = IntUtil::CheckMakeNumber(l->d.counter.max);
                IntUtil::CheckConstantInRange(max);
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.counter.name, max);
            } else {
                Op(INT_IF_VARIABLE_GRT_VARIABLE, l->d.counter.max, l->d.counter.name);
            }
                Op(INT_CLEAR_BIT, stateInOut);
                Op(INT_CLEAR_BIT, bitName);
            Op(INT_ELSE);
                Op(INT_SET_BIT, stateInOut);
                Op(INT_SET_BIT, bitName);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_CTD: {
            RequireTcName(l->d.counter.name, "CTD counter");
            RequireTcParam(l->d.counter.max, l->d.counter.name, "preset value PV", "CTD counter");
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            char bitName[MAX_NAME_LEN];
            EmitName(bitName, sizeof(bitName), "$%s_bit", l->d.counter.name);
            // PV 的范围校验要留（原来靠 CheckMakeNumber/CheckConstantInRange 顺带报）。
            if(IntUtil::IsNumber(l->d.counter.max)) {
                SWORD pvCheck = IntUtil::CheckMakeNumber(l->d.counter.max);
                IntUtil::CheckConstantInRange(pvCheck);
            }

            // ---- IEC 装载：首拍见到 CV<=0（未预置）才装载 CV := PV ----
            // LD 元件没有 FBD/CODESYS 的 LD（装载）引脚，CV 只能靠变量初值或 MOVE
            // 预置；什么都不做时 CV 恒 0 → Q 恒 1（IEC 的 Q := CV<=0），元件不可用。
            // 这里补一次"上电装载"，且**只在 CV<=0 时**执行：用初值/MOVE 显式预置
            // 过（CV>0）的既有工程行为一字不变（$<name>_loaded 一次性位在冷启动/
            // 停机复位时随槽清零，重新上电会再装载一次）。
            {
                char loadedName[MAX_NAME_LEN];
                EmitName(loadedName, sizeof(loadedName), "$%s_loaded", l->d.counter.name);
                Op(INT_IF_BIT_CLEAR, loadedName);
                    Op(INT_IF_VARIABLE_LES_LITERAL, l->d.counter.name, 1);
                        if(IntUtil::IsNumber(l->d.counter.max)) {
                            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.counter.name,
                                IntUtil::CheckMakeNumber(l->d.counter.max));
                        } else {
                            Op(INT_SET_VARIABLE_TO_VARIABLE, l->d.counter.name,
                                l->d.counter.max, 0);
                        }
                    Op(INT_END_IF);
                    Op(INT_SET_BIT, loadedName);
                Op(INT_END_IF);
            }

            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), 1);
                    // IEC 61131-3：CV 不下穿零。原实现无条件 CV-=1，计数过头 CV 会
                    // 变负数（与本工程 FBD 的 CTD 行为不一致，FbdCompiler 里有
                    // "CV 只在 CV > 0 时递减" 这条）。52 号是**严格**小于
                    // （IrInterpreter.cpp 与 simulate.cpp 口径一致），故
                    // "CV >= 1" 写成 "IF CV < 1 THEN 不动 ELSE CV-1"。
                    Op(INT_IF_VARIABLE_LES_LITERAL, l->d.counter.name, 1);
                        Op(INT_ELSE);
                            Op(INT_SET_VARIABLE_SUBTRACT, l->d.counter.name,
                                l->d.counter.name, Lang::Tr("$scratch"), 0);
                        Op(INT_END_IF);
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);

            // IEC 61131-3 表 CTD 体：Q := CV <= 0。
            // 原实现是 "IF CV < PV THEN 清 Q ELSE 置 Q"，即 Q := CV >= PV —— 判据与
            // IEC、以及本工程 FBD（FbdCompiler 的 CTD 分支同样按 CV<1 出 Q）和 ST 库
            // 全部相反：同一个 CTD 放梯形图和放 FBD 会给出不同 Q。
            // 顺带修掉原来的判据来源笔误 `IsNumber(l->d.timer.delay)`：CTD 走的是
            // union 里的 counter 分支，拿 timer.delay 当判据是类型双关，读的是错位
            // 内存，PV 到底按常数还是按变量解释全看这段内存长什么样。
            //
            // 这是**行为变更**：既有梯形图工程里按旧判据（CV>=PV 出 Q）搭的逻辑，
            // 迁移后 Q 的置位时刻会变（改成减到 0 才出 Q）。basic_instr_manifest.json
            // 的 expects/notes 是按旧行为写的断言，已同步更新。
            Op(INT_IF_VARIABLE_LES_LITERAL, l->d.counter.name, 1);   // CV < 1
                Op(INT_SET_BIT, stateInOut);
                Op(INT_SET_BIT, bitName);
            Op(INT_ELSE);
                Op(INT_CLEAR_BIT, stateInOut);
                Op(INT_CLEAR_BIT, bitName);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_CTC: {
            SWORD max=0;
            RequireTcName(l->d.counter.name, "CTC counter");
            RequireTcParam(l->d.counter.max, l->d.counter.name, "maximum value", "CTC counter");
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    Op(INT_INCREMENT_VARIABLE, l->d.counter.name);
                    if(IntUtil::IsNumber(l->d.counter.max)) {
                        max = IntUtil::CheckMakeNumber(l->d.counter.max);
                        IntUtil::CheckConstantInRange(max);
                        Op(INT_IF_VARIABLE_LES_LITERAL, l->d.counter.name,
                            max+1);
                        Op(INT_ELSE);
                            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.counter.name,
                                static_cast<SWORD>(0));
                        Op(INT_END_IF);
                    } else {
                        Op(INT_IF_VARIABLE_GRT_VARIABLE, l->d.counter.name, l->d.counter.max);
                            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.counter.name,
                                static_cast<SWORD>(0));
                        Op(INT_END_IF);
                    }
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);

            break;
        }
        case ELEM_GRT:
        case ELEM_GEQ:
        case ELEM_LES:
        case ELEM_LEQ:
        case ELEM_NEQ:
        case ELEM_EQU: {
            // empty operand = not filled yet (AddCmp inserted empty): VarFromExpr returns the empty string as-is
            // and would silently compare against an empty name slot. Same message family as contacts/coils
            // (double-click to fill).
            if(l->d.cmp.op1[0] == '\0' || l->d.cmp.op2[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("比较指令的操作数尚未命名：双击指令盒填写 "
                                       "两个操作数后才能编译。"));
                break;
            }
            // 实型通道：任一侧是"确定的实型"就整体按浮点比较（另一侧由 GetReal
            // 加宽读，正是 IEC 的整型/实型混合比较语义）。比较的结果是**位**，
            // 没有"把 REAL 槽按整数视图写坏"的风险，所以不像 MOVE/数学族那样要求
            // 两侧都实型 —— 判得松一点不会造成静默错值。
            OperandKind r1 = ClassifyOperand(l->d.cmp.op1);
            OperandKind r2 = ClassifyOperand(l->d.cmp.op2);
            const bool realPath = (r1 == OPND_REAL || r2 == OPND_REAL);
            char *op1 = realPath ? VarFromExprReal(l->d.cmp.op1, Lang::Tr("$fscratch"))
                                 : VarFromExpr(l->d.cmp.op1, Lang::Tr("$scratch"));
            char *op2 = realPath ? VarFromExprReal(l->d.cmp.op2, Lang::Tr("$fscratch2"))
                                 : VarFromExpr(l->d.cmp.op2, Lang::Tr("$scratch2"));
            char bitName[MAX_NAME_LEN];
            EmitName(bitName, sizeof(bitName), "$%s_%s_%d_bit", l->d.cmp.op1,l->d.cmp.op2,which);
            Op(INT_SET_BIT, bitName);
            if(which == ELEM_GRT) {
                Op(realPath ? INT_IF_FVAR_GRT_VARIABLE : INT_IF_VARIABLE_GRT_VARIABLE,
                    op1, op2);
                Op(INT_ELSE);
            } else if(which == ELEM_GEQ) {
                Op(realPath ? INT_IF_FVAR_GRT_VARIABLE : INT_IF_VARIABLE_GRT_VARIABLE,
                    op2, op1);
            } else if(which == ELEM_LES) {
                Op(realPath ? INT_IF_FVAR_GRT_VARIABLE : INT_IF_VARIABLE_GRT_VARIABLE,
                    op2, op1);
                Op(INT_ELSE);
            } else if(which == ELEM_LEQ) {
                Op(realPath ? INT_IF_FVAR_GRT_VARIABLE : INT_IF_VARIABLE_GRT_VARIABLE,
                    op1, op2);
            } else if(which == ELEM_EQU) {
                Op(realPath ? INT_IF_FVAR_EQUALS_VARIABLE : INT_IF_VARIABLE_EQUALS_VARIABLE,
                    op1, op2);
                Op(INT_ELSE);
            } else if(which == ELEM_NEQ) {
                Op(realPath ? INT_IF_FVAR_EQUALS_VARIABLE : INT_IF_VARIABLE_EQUALS_VARIABLE,
                    op1, op2);
            } else oops();

            // CODESYS 式"无 EN/ENO 版本"（noEN=1）：不画 EN/ENO 引脚，能量沿框顶
            // 贯穿线直通 —— 判定结果只写 bitName（供 OUT 引脚/监控读），**不改写
            // stateInOut**，因此下游元件的供电不受本框影响，与数学族/MOVE 的
            // noEN 行为口径一致（此前只有这两族真直通，比较族仍在
            // 无条件 CLEAR_BIT，是"同一 UI 开关两种产码语义"的静默错）。
            // 有 EN 版本（noEN=0）：判定为假就切断能量线（LD 比较的传统语义，
            // 要门控能流请用带 EN 的版本）。
            //
            // ENO 输出实参已下线：ENO 在本引擎里就是能量出线（$rung_top），
            // 没有独立的可落地存储位，理由见 ldmicro.h 的 ElemMove 上方说明。
            if(!l->d.cmp.noEN) {
                Op(INT_CLEAR_BIT, stateInOut);
            }
            Op(INT_CLEAR_BIT, bitName);
            Op(INT_END_IF);
            setLeaf=true;
            // 监控芯片显示判定结果（bitName），不是能量输出 —— 见 P2-1：
            // 原先错显 stateInOut，上游断电且条件成立时会显示 TRUE 而实际输出 0。
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_RANGE:{
            // empty operand = not filled yet (AddRange inserted with all four slots empty): max/min/base/op are
            // all required ($max/$min are composed from max/min+base before comparison). Same message family.
            if(l->d.range.max[0] == '\0' || l->d.range.min[0] == '\0' ||
               l->d.range.base[0] == '\0' || l->d.range.op[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("RANGE 指令的操作数尚未命名：双击指令盒填写 "
                                       "上限/下限/基准/操作数后才能编译。"));
                break;
            }
            // RANGE 是整数比较：四个操作数上的实数常量都会被 atoll 静默截断
            // （3.9 → 3），在产码前逐个拦下（见 RejectRealInIntPath）。
            RejectRealInIntPath(l->d.range.max, "RANGE upper limit");
            RejectRealInIntPath(l->d.range.min, "RANGE lower limit");
            RejectRealInIntPath(l->d.range.base, "RANGE base");
            RejectRealInIntPath(l->d.range.op, "RANGE operand");
            char *op1 = VarFromExpr(l->d.range.max, Lang::Tr("$scratch1"));
            char *op2 = VarFromExpr(l->d.range.min, Lang::Tr("$scratch2"));
            char *op3 = VarFromExpr(l->d.range.base, Lang::Tr("$scratch3"));
            char *op = VarFromExpr(l->d.range.op, Lang::Tr("$scratch"));
            Op(INT_SET_VARIABLE_ADD,Lang::Tr("$max"),op1,op3,0);
            Op(INT_SET_VARIABLE_ADD,Lang::Tr("$min"),op2,op3,0);
            char bitName[MAX_NAME_LEN];
            EmitName(bitName, sizeof(bitName), "$%s_%s_%s_%s_%d_bit", l->d.range.max,l->d.range.min,
                    l->d.range.base,l->d.range.op,which);
            Op(INT_SET_BIT, bitName);
            // noEN=1：判定结果只写 bitName，**不改写 stateInOut** → 能量直通，
            // 与数学族/MOVE/比较族口径一致（见 ELEM_EQU 分支的说明）。
            if(!l->d.range.noEN) {
                Op(INT_IF_VARIABLE_GRT_VARIABLE,op,Lang::Tr("$max"));
                    Op(INT_CLEAR_BIT, stateInOut);
                    Op(INT_CLEAR_BIT, bitName);
                Op(INT_ELSE);
                    Op(INT_IF_VARIABLE_GRT_VARIABLE,Lang::Tr("$min"),op);
                        Op(INT_CLEAR_BIT, stateInOut);
                        Op(INT_CLEAR_BIT, bitName);
                    Op(INT_END_IF);
                Op(INT_END_IF);
            } else {
                // 只有 GRT（>）这一个变量比较码，没有 LT —— 用 ELSE 反向表达
                // "op <= $max"。下限同理写成 "NOT($min > op)"：原先只判了上限，
                // 低于下限的 op 会让判定位保持 1，下限等于没配。
                Op(INT_IF_VARIABLE_GRT_VARIABLE,op,Lang::Tr("$max"));
                    // op > $max：超出上限，清判定位但**保持**能量线
                    Op(INT_CLEAR_BIT, bitName);
                Op(INT_ELSE);
                    Op(INT_IF_VARIABLE_GRT_VARIABLE,Lang::Tr("$min"),op);
                        // op < $min：低于下限
                        Op(INT_CLEAR_BIT, bitName);
                    Op(INT_ELSE);
                        Op(INT_SET_BIT, bitName);
                    Op(INT_END_IF);
                Op(INT_END_IF);
            }
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_ONE_SHOT_RISING: {
            // 边沿状态位按实例名（CODESYS R_TRIG 的实例自带状态；与插入顺序
            // 无关、重名才共享——实例名由 Circuit 保证程序内唯一）。无名旧档
            // 退回序号键。
            char storeName[MAX_NAME_LEN];
            if(l->d.oneShot.name[0] != '\0')
                EmitName(storeName, MAX_NAME_LEN, "$trig_%s_%s",
                         _symTag, l->d.oneShot.name);
            else
                GenSymOneShot(storeName);

            Op(INT_COPY_BIT_TO_BIT, Lang::Tr("$scratch"), stateInOut);
            Op(INT_IF_BIT_SET, storeName);
            Op(INT_CLEAR_BIT, stateInOut);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, Lang::Tr("$scratch"));
            break;
        }
        case ELEM_ONE_SHOT_FALLING: {
            char storeName[MAX_NAME_LEN];
            if(l->d.oneShot.name[0] != '\0')
                EmitName(storeName, MAX_NAME_LEN, "$trig_%s_%s",
                         _symTag, l->d.oneShot.name);
            else
                GenSymOneShot(storeName);
        
            Op(INT_COPY_BIT_TO_BIT, Lang::Tr("$scratch"), stateInOut);

            Op(INT_IF_BIT_CLEAR, stateInOut);
            Op(INT_IF_BIT_SET, storeName);
            Op(INT_SET_BIT, stateInOut);
            Op(INT_END_IF);
            Op(INT_ELSE);
            Op(INT_CLEAR_BIT, stateInOut);
            Op(INT_END_IF);

            Op(INT_COPY_BIT_TO_BIT, storeName, Lang::Tr("$scratch"));
            break;
        }
        case ELEM_MOVE: {
            if(IntUtil::IsNumber(l->d.move.dest)) {
                LdUtil::Error(Lang::Tr("Move instruction: '%s' not a valid destination."),
                    l->d.move.dest);
            }
            // Destination is a write target: TRUE/FALSE rejected (see
            // CheckWriteTargetText).
            if(!CheckWriteTargetText(l->d.move.dest, Lang::Tr("传送目的地"))) break;
            // Empty operands = not filled in yet (AddMove inserts them empty,
            // CODESYS style): emitting a SET_VARIABLE_TO_* op with an empty
            // name would silently read/write an empty-named slot. Fail with
            // the same "double-click" guidance as the unnamed contact/coil.
            if(l->d.move.dest[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("MOVE 的传送目的地尚未命名：双击指令盒填写 "
                                       "操作数后才能编译。"));
                break;
            }
            if(l->d.move.src[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("MOVE 的源操作数尚未命名：双击指令盒填写 "
                                       "操作数后才能编译。"));
                break;
            }
            // 实型通道：源或目标任一是"确定的实型"就走浮点 Op。
            // 目标声明为整型而实参是实数时**不**升级，只报一条诊断保持整数路径 ——
            // 那是用户写的类型不符，静默把 REAL 视图写进 INT 槽（或反过来把
            // REAL 槽翻成 Int 形态）都比"和升级前一样截断，但吭一声"更糟。
            // 反过来（目标声明 REAL、源是整型常量或整型变量）走浮点写：IEC 允许
            // 整型→实型隐式加宽，而"绝不把 REAL 槽按整数视图写"这条是硬约束。
            OperandKind rs = ClassifyOperand(l->d.move.src);
            OperandKind rd = ClassifyOperand(l->d.move.dest);
            bool realPath = (rs == OPND_REAL || rd == OPND_REAL);
            if(realPath && rd == OPND_INT) {
                LdUtil::Error(Lang::Tr("Move instruction: real operand '%s' into "
                    "non-REAL destination '%s'; declare the destination as REAL."),
                    l->d.move.src, l->d.move.dest);
                realPath = false;
            }
            // CODESYS 式"无 EN/ENO 版本"（noEN=1）：不画 EN/ENO 引脚、能量沿框顶
            // 贯穿线直通。CODESYS 语义下这类框**无条件执行**（没有 EN 引脚可接，
            // 也就不受供电控制），故 noEN 时不发供电门控的 IF_BIT_SET/END_IF。
            // 有 EN 版本（noEN=0，默认）：受供电控制才执行 —— 与 CODESYS 的
            // "EN 引脚接了能流"一致。此前 noEN 只影响 draw.cpp 画不画引脚、产码侧
            // 一律包裹，于是框上画的"直通"是假的（图纸与程序逻辑不符且不报错）。
            const bool gated = !l->d.move.noEN;
            if(gated) Op(INT_IF_BIT_SET, stateInOut);
            if(realPath) {
                if(IntUtil::IsNumber(l->d.move.src)) {
                    OpReal(INT_SET_VARIABLE_TO_REAL, l->d.move.dest,
                           IntUtil::IsRealNumber(l->d.move.src)
                                ? IntUtil::CheckMakeReal(l->d.move.src)
                                : static_cast<double>(
                                      IntUtil::CheckMakeNumber(l->d.move.src)));
                } else {
                    // 浮点拷贝：源无论是实型槽还是整型槽，GetReal 都给出正确值
                    Op(INT_SET_VARIABLE_TO_FVAR, l->d.move.dest, l->d.move.src, 0);
                }
            } else if(IntUtil::IsNumber(l->d.move.src)) {
                Op(INT_SET_VARIABLE_TO_LITERAL, l->d.move.dest,
                    IntUtil::CheckMakeNumber(l->d.move.src));
            } else {
                Op(INT_SET_VARIABLE_TO_VARIABLE, l->d.move.dest, l->d.move.src,
                    0);
            }
            if(gated) Op(INT_END_IF);
            // ENO 输出实参已下线：ENO 在本引擎里就是能量出线（$rung_top），
            // 没有独立的可落地存储位，理由见 ldmicro.h 的 ElemMove 上方说明。
            break;
        }

        case ELEM_CONV: {
            // CODESYS 式类型转换框：OUT := <dst>(IN)，<src>/<dst> 是 LdConvTypes 的
            // 静态类型名。IR 里只有两条真正的转换 Op（140 整→实、141 实→整向零截断），
            // 其余组合都落成"按目标形态写一遍"：
            //   · 目标实型 → 实型源走浮点拷贝、整型源走 140；
            //   · 目标整型/位串/时间 → 实型源走 141、整型源走普通拷贝。
            // 整→整没有"按声明位宽回绕/符号扩展"的 Op（解释器 SetVar 原样存 int64），
            // 所以窄化组合只发一条诊断、不假装截断 —— 静默给出没被截断的值更糟。
            const LdConvType *ts = LdConvTypeOf(l->d.conv.src);
            const LdConvType *td = LdConvTypeOf(l->d.conv.dst);
            if(ts == nullptr || td == nullptr) {
                LdUtil::Fatal(Lang::Tr("类型转换框的类型名 '%s_TO_%s' 无法识别：双击指令盒"
                                       "重新选择源/目标类型。"),
                              l->d.conv.src, l->d.conv.dst);
                break;
            }
            if(ts->kind == 4 || td->kind == 4) {
                // 字符串转换要 IR 的 aux（容量 + 宽窄标记），梯形图的 IntOp 没有这个
                // 字段 —— 不支持就明说，不静默按整数槽读写
                LdUtil::Fatal(Lang::Tr("类型转换框不支持 STRING/WSTRING：请在 ST 里用 "
                                       "STRING_TO_* / *_TO_STRING 函数。"));
                break;
            }
            if(l->d.conv.in[0] == '\0' || l->d.conv.out[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("类型转换框的 IN/OUT 尚未填写：双击指令盒填写 "
                                       "操作数后才能编译。"));
                break;
            }
            if(IntUtil::IsNumber(l->d.conv.out)) {
                LdUtil::Error(Lang::Tr("类型转换框：'%s' 不是合法的输出目的地。"),
                              l->d.conv.out);
                break;
            }
            if(!CheckWriteTargetText(l->d.conv.out, Lang::Tr("转换输出"))) break;
            const bool srcReal = (ts->kind == 2);
            const bool dstReal = (td->kind == 2);
            // 与 common/ExprEval.cpp 的 ConvertValue 同口径：实型不能直接转 BOOL
            if(td->kind == 3 && srcReal) {
                LdUtil::Error(Lang::Tr("类型转换：实型不能直接转 BOOL（先用 TRUNC/ROUND "
                                       "取整，或用比较元件判断）。"));
                break;
            }
            // BOOL 是 1 位：整型→BOOL 在 IEC 里是"非零即真"，IR 没有对应的归一化 Op，
            // 直接拷贝会把 5 这样的值留在 BOOL 槽里。让用户用比较元件（CODESYS 的
            // 转换函数表里本来也没有 INT_TO_BOOL）。
            if(td->kind == 3 && ts->kind != 3) {
                LdUtil::Error(Lang::Tr("类型转换：整型/时间不能直接转 BOOL，请用比较元件"
                                       "（例如 = 0 / <> 0）判断。"));
                break;
            }
            if(!srcReal && !dstReal && td->kind != 3 && ts->bits > td->bits) {
                LdUtil::Error(Lang::Tr("类型转换 %s_TO_%s 会窄化，但梯形图的转换框不做按"
                    "目标位宽的回绕/符号扩展（值原样写入 '%s'）；需要 IEC 的截断语义请"
                    "在 ST 里写 %s_TO_%s(...)。"),
                    ts->name, td->name, l->d.conv.out, ts->name, td->name);
            }

            // CODESYS 式"无 EN/ENO 版本"：与 MOVE 同一口径（noEN=1 无条件执行）
            const bool gated = !l->d.conv.noEN;
            if(gated) Op(INT_IF_BIT_SET, stateInOut);
            const bool inIsRealLit = IntUtil::IsRealNumber(l->d.conv.in) != FALSEQ;
            if(inIsRealLit) {
                const double d = IntUtil::CheckMakeReal(l->d.conv.in);
                if(dstReal) {
                    OpReal(INT_SET_VARIABLE_TO_REAL, l->d.conv.out, d);
                } else if(d > 9.2e18 || d < -9.2e18) {
                    LdUtil::Error(Lang::Tr("类型转换：常量 '%s' 超出整数范围。"),
                                  l->d.conv.in);
                } else {
                    SWORD iv = static_cast<SWORD>(d);   // C++ 的浮点→整是向零截断
                    IntUtil::CheckConstantInRange(iv);
                    Op(INT_SET_VARIABLE_TO_LITERAL, l->d.conv.out, iv);
                }
            } else if(IntUtil::IsNumber(l->d.conv.in)) {
                SWORD iv = IntUtil::CheckMakeNumber(l->d.conv.in);
                if(dstReal) {
                    OpReal(INT_SET_VARIABLE_TO_REAL, l->d.conv.out,
                           static_cast<double>(iv));
                } else {
                    Op(INT_SET_VARIABLE_TO_LITERAL, l->d.conv.out, iv);
                }
            } else if(dstReal) {
                Op(srcReal ? INT_SET_VARIABLE_TO_FVAR : INT_CONVERT_INT_TO_REAL,
                   l->d.conv.out, l->d.conv.in, 0);
            } else {
                Op(srcReal ? INT_CONVERT_REAL_TO_INT : INT_SET_VARIABLE_TO_VARIABLE,
                   l->d.conv.out, l->d.conv.in, 0);
            }
            if(gated) Op(INT_END_IF);
            break;
        }

        // Servo (motion) instructions: triggered once on a rising edge of the
        // rung-in power flow (built-in one-shot, cf. ELEM_CTU). The body
        // stages every used parameter into a variable (INT_SERVO_PARAM, so
        // that the runtime only has to read fixed slots), then emits the
        // action op with the axis number as its literal.
        case ELEM_SERVO_MOVE:
        case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:
        case ELEM_SERVO_STOP: {
            if(!IntUtil::IsNumber(l->d.servo.axis)) {
                LdUtil::Error(Lang::Tr("Servo instruction: axis '%s' must be a number (0-7)."),
                    l->d.servo.axis);
            }
            int axis = static_cast<int>(IntUtil::CheckMakeNumber(l->d.servo.axis));
            if(axis < 0 || axis > 7) {
                LdUtil::Error(Lang::Tr("Servo instruction: axis %d out of range (0-7)."), axis);
            }

            // Servo motion parameters are user-filled (AddServo inserts them
            // empty; the dialog writes the fields directly). An empty field
            // would reach VarFromExpr and be compiled as the variable name ""
            // -- a slot nothing writes, silently read as 0. Gate per
            // instruction: HOME/STOP take no parameter, ENABLE uses the abs
            // checkbox only. Same "double-click" family as the unnamed
            // contact/coil.
            const auto servoRequire = [&](const char *field, const char *what) {
                if(field[0] != '\0') return true;
                LdUtil::Fatal(Lang::Tr("伺服指令的 %s 尚未填写：双击指令盒填写参数后 "
                                       "才能编译。"), what);
                return false;
            };
            if(which == ELEM_SERVO_MOVE &&
               !servoRequire(l->d.servo.position, "Position")) break;
            if((which == ELEM_SERVO_MOVE || which == ELEM_SERVO_JOG) &&
               !servoRequire(l->d.servo.speed, "Speed")) break;
            if((which == ELEM_SERVO_MOVE || which == ELEM_SERVO_JOG) &&
               !servoRequire(l->d.servo.acc, "Acceleration")) break;
            if((which == ELEM_SERVO_MOVE || which == ELEM_SERVO_JOG) &&
               !servoRequire(l->d.servo.dec, "Deceleration")) break;

            char storeName[MAX_NAME_LEN];
            // 边沿状态位按实例名（SoftMotion FB 实例自带状态，与插入顺序无关；
            // 无名旧档退回序号键）
            if(l->d.servo.name[0] != '\0')
                EmitName(storeName, MAX_NAME_LEN, "$sv_%s_%s",
                         _symTag, l->d.servo.name);
            else
                GenSymOneShot(storeName);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    if(which == ELEM_SERVO_MOVE) {
                        char *pos = VarFromExpr(l->d.servo.position, Lang::Tr("$sv_p"));
                        Op(INT_SERVO_PARAM, pos, nullptr, nullptr, 0);
                        char *spd = VarFromExpr(l->d.servo.speed, Lang::Tr("$sv_v"));
                        Op(INT_SERVO_PARAM, spd, nullptr, nullptr, 1);
                        char *acc = VarFromExpr(l->d.servo.acc, Lang::Tr("$sv_a"));
                        Op(INT_SERVO_PARAM, acc, nullptr, nullptr, 2);
                        char *dec = VarFromExpr(l->d.servo.dec, Lang::Tr("$sv_d"));
                        Op(INT_SERVO_PARAM, dec, nullptr, nullptr, 3);
                        char *absv = VarFromExpr(l->d.servo.abs, Lang::Tr("$sv_b"));
                        Op(INT_SERVO_PARAM, absv, nullptr, nullptr, 4);
                    } else if(which == ELEM_SERVO_JOG) {
                        char *spd = VarFromExpr(l->d.servo.speed, Lang::Tr("$sv_v"));
                        Op(INT_SERVO_PARAM, spd, nullptr, nullptr, 1);
                        char *acc = VarFromExpr(l->d.servo.acc, Lang::Tr("$sv_a"));
                        Op(INT_SERVO_PARAM, acc, nullptr, nullptr, 2);
                        char *dec = VarFromExpr(l->d.servo.dec, Lang::Tr("$sv_d"));
                        Op(INT_SERVO_PARAM, dec, nullptr, nullptr, 3);
                    } else if(which == ELEM_SERVO_ENABLE) {
                        char *en = VarFromExpr(l->d.servo.abs, Lang::Tr("$sv_e"));
                        Op(INT_SERVO_PARAM, en, nullptr, nullptr, 5);
                    }
                    int servoOp;
                    if(which == ELEM_SERVO_MOVE) {
                        servoOp = INT_SERVO_MOVE;
                    } else if(which == ELEM_SERVO_HOME) {
                        servoOp = INT_SERVO_HOME;
                    } else if(which == ELEM_SERVO_ENABLE) {
                        servoOp = INT_SERVO_ENABLE;
                    } else if(which == ELEM_SERVO_JOG) {
                        servoOp = INT_SERVO_JOG;
                    } else {
                        servoOp = INT_SERVO_STOP;
                    }
                    Op(servoOp, nullptr, nullptr, nullptr, axis);
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);
            break;
        }

        // ST 功能块/函数调用：不生成被调逻辑，只产出描述 Op（name1=POU，
        // name2=FB 实例名，name3=映射块），由 common/StLink::ExpandStCalls 在
        // 加载期按实例前缀内联展开。运行条件 = 本级梯级供电（IF 包裹）。
        // 空 POU（未配置的元件）跳过。映射按完整对分块：IntOp.name3 容量
        // MAX_NAME_LEN，超长时以 INT_ST_CALL(literal=1) 续行（链接器合并）。
        case ELEM_ST_CALL: {
            if(l->d.stCall.pou[0] == '\0')
                break;
            Op(INT_IF_BIT_SET, stateInOut);
            std::string mapping = StCallMapping(l->d.stCall);
            // 被支路喂着的输入形参：mapping 里没有实参（B3 起支路进引脚不再
            // 往 mapping 写 $wf_ 对，形参保持"未连接"）就补上喂拷贝写的那个
            // 内部位名 —— 被调方读到的就是这个位。
            if(s_feedEmit.box == l) {
                for(int i = 0; i < s_feedEmit.n; i++) {
                    const LdFeedEmitPin &e = s_feedEmit.pin[i];
                    if(e.stCall == &l->d.stCall && e.formal[0] != '\0' &&
                       e.var[0] != '\0')
                        LdFeedInjectActual(mapping, e.formal, e.var);
                }
            }
            const char *m = mapping.c_str();
            char part[MAX_NAME_LEN];
            size_t used = 0;
            bool haveDesc = false;
            while(*m) {
                const char *comma = strchr(m, ',');
                size_t len = comma ? static_cast<size_t>(comma - m) : strlen(m);
                if(len == 0) {
                    // 跳过空对（"a=b,,c=d" 容错）
                } else if(len > MAX_NAME_LEN - 1) {
                    // break 之后剩下的映射对不再产码 —— 形参少绑一条就是错程序，致命。
                    LdUtil::Fatal(Lang::Tr("ST_CALL: 映射对过长（形参/实参名过长）。"));
                    break;
                } else {
                    size_t extra = used ? len + 1 : len;
                    if(used + extra > MAX_NAME_LEN - 1 && used > 0) {
                        part[used] = '\0';
                        if(haveDesc) Op(INT_ST_CALL, nullptr, nullptr, part, 1);
                        else { Op(INT_ST_CALL, l->d.stCall.pou, l->d.stCall.instance, part, 0); haveDesc = true; }
                        used = 0;
                    }
                    if(used) part[used++] = ',';
                    memcpy(part + used, m, len);
                    used += len;
                }
                m += len + (comma ? 1 : 0);
            }
            part[used] = '\0';
            if(haveDesc) Op(INT_ST_CALL, nullptr, nullptr, part, 1);
            else Op(INT_ST_CALL, l->d.stCall.pou, l->d.stCall.instance, part, 0);
            // 输出连接（CODESYS: Set Output Connection / Ctrl+W）：显式选过引脚时
            // 本级能量线改取该引脚的值（它在 mapping 里的实参位）。没选（outPin 空
            // = 默认第一个输出引脚）保持老行为：能量原样传给后级 —— 老工程产码
            // 逐条不变。拷贝必须在调用之后：输出形参是这次调用写出来的；仍在
            // IF 里，上游断电就不执行（能量为 0 时不取引脚值）。
            {
                const QString outConn = StCallOutConnActual(l->d.stCall);
                if(!outConn.isEmpty()) {
                    // Op/SimLeafState 收 char*：拷进栈缓冲（实参名受 MAX_NAME_LEN
                    // 限制，超长截断，不影响这里的语义）
                    char outName[MAX_NAME_LEN];
                    snprintf(outName, sizeof(outName), "%s",
                             outConn.toUtf8().constData());
                    Op(INT_COPY_BIT_TO_BIT, stateInOut, outName);
                    setLeaf = true;
                    SimLeafState(&(l->poweredAfter), outName);
                }
            }
            Op(INT_END_IF);
            break;
        }


        case ELEM_ADD:
        case ELEM_SUB:
        case ELEM_MUL:
        case ELEM_DIV:
        case ELEM_AND:
        case ELEM_OR:
        case ELEM_XOR:
        case ELEM_NOT:
        case ELEM_SHL:
        case ELEM_SHR:
        case ELEM_ROR:
        case ELEM_ROL:
        case ELEM_MOD:
        case ELEM_NEG:
    {
            if(IntUtil::IsNumber(l->d.math.dest)) {
                LdUtil::Error(Lang::Tr("Math instruction: '%s' not a valid destination."),
                    l->d.math.dest);
            }
            // Destination is a write target: TRUE/FALSE rejected (see
            // CheckWriteTargetText).
            if(!CheckWriteTargetText(l->d.math.dest, Lang::Tr("运算目的地"))) break;
            // Empty operands = not filled in yet (AddMath inserts them empty,
            // CODESYS style): VarFromExpr returns the text unchanged, so an
            // empty operand would silently read an empty-named slot. Fail with
            // the same "double-click" guidance as the unnamed contact/coil.
            if(l->d.math.dest[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("运算指令的运算目的地尚未命名：双击指令盒填写 "
                                       "操作数后才能编译。"));
                break;
            }
            if(l->d.math.op1[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("运算指令的操作数尚未命名：双击指令盒填写 "
                                       "操作数后才能编译。"));
                break;
            }
            // NOT/NEG are unary (their dialog edits no second operand and
            // AddMath leaves op2 empty): only the binary families require op2.
            // Blank F2 extra-input rows are placeholders and are skipped by the
            // chain below, so they are legal.
            if(which != ELEM_NOT && which != ELEM_NEG &&
               l->d.math.op2[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("运算指令的操作数尚未命名：双击指令盒填写 "
                                       "操作数后才能编译。"));
                break;
            }
            // 实型通道只有算术四则（ADD/SUB/MUL/DIV）：按位族（AND/OR/XOR/NOT）与
            // 移位/旋转族在 IR 里没有浮点形态，语义上也不该有，永不升级。
            const bool isArith = (which == ELEM_ADD || which == ELEM_SUB ||
                                  which == ELEM_MUL || which == ELEM_DIV);
            OperandKind r1 = ClassifyOperand(l->d.math.op1);
            OperandKind r2 = ClassifyOperand(l->d.math.op2);
            OperandKind rd = ClassifyOperand(l->d.math.dest);
            bool extraHasReal = false;
            bool aliasDest = false;
            if(BoxExtraInputCap(which) > 0) {
                const int nEx = qMin(l->d.math.extraCount, MAX_BOX_EXTRA_INS);
                const QString destQ = QString::fromUtf8(l->d.math.dest);
                for(int ei = 0; ei < nEx; ei++) {
                    if(l->d.math.extraIn[ei][0] == '\0') continue;
                    if(isArith && ClassifyOperand(l->d.math.extraIn[ei]) == OPND_REAL) {
                        extraHasReal = true;
                    }
                    if(QString::compare(QString::fromUtf8(l->d.math.extraIn[ei]),
                                        destQ, Qt::CaseInsensitive) == 0) {
                        aliasDest = true;
                    }
                }
            }
            // 结果类型跟着实参走（两个 REAL 相加得 REAL），所以目标查不到声明也升级；
            // 目标**声明为整型**而实参有实数时不升级，报一条诊断后保持整数路径 ——
            // 不静默把浮点视图写进整型槽，也不静默截断了事。
            // 目标声明为 REAL 而实参全是整数/未知时也要升级：那是"REAL 槽绝不能被
            // 整数 Op 写"这条硬约束（整型实参由 GetReal 加宽读，值不会错）。
            bool realPath = isArith && (r1 == OPND_REAL || r2 == OPND_REAL ||
                                        rd == OPND_REAL || extraHasReal);
            if(realPath && rd == OPND_INT) {
                LdUtil::Error(Lang::Tr("Math instruction: REAL operand with non-REAL "
                    "destination '%s'; declare the destination as REAL."),
                    l->d.math.dest);
                realPath = false;
            }
            // CODESYS 式"无 EN/ENO 版本"：能量线穿过框缘、框体直通，不受供电
            // 控制（noEN=1）。此时**不**发供电门控的 IF_BIT_SET/END_IF —— 否则框
            // 上画的"直通"是假的、图纸与程序逻辑不符且不报错（noEN 此前只影响
            // draw.cpp 画不画引脚，产码侧一律包裹，是"有 EN 观感、无 EN 语义"）。
            // 有 EN 版本（noEN=0，默认）保持原样：受供电控制才执行，与 CODESYS 一致。
            const bool gated = !l->d.math.noEN;
            if(gated) Op(INT_IF_BIT_SET, stateInOut);

            char *op1, *op2;
            int intOp;
            if(realPath) {
                // 浮点暂存槽与整数那条分开（见 VarFromExprReal 的注释）
                op1 = VarFromExprReal(l->d.math.op1, Lang::Tr("$fscratch"));
                op2 = VarFromExprReal(l->d.math.op2, Lang::Tr("$fscratch2"));
                if(which == ELEM_ADD) {
                    intOp = INT_SET_VARIABLE_FADD;
                } else if(which == ELEM_SUB) {
                    intOp = INT_SET_VARIABLE_FSUB;
                } else if(which == ELEM_MUL) {
                    intOp = INT_SET_VARIABLE_FMUL;
                } else {
                    intOp = INT_SET_VARIABLE_FDIV;
                }
            } else {
            op1 = VarFromExpr(l->d.math.op1, Lang::Tr("$scratch"));
            op2 = VarFromExpr(l->d.math.op2, Lang::Tr("$scratch2"));

            if(which == ELEM_ADD) {
                intOp = INT_SET_VARIABLE_ADD;
            } else if(which == ELEM_SUB) {
                intOp = INT_SET_VARIABLE_SUBTRACT;
            } else if(which == ELEM_MUL) {
                intOp = INT_SET_VARIABLE_MULTIPLY;
            } else if(which == ELEM_DIV) {
                intOp = INT_SET_VARIABLE_DIVIDE;
            } else if(which == ELEM_AND) {
                intOp = INT_SET_VARIABLE_AND;
            } else if(which == ELEM_OR) {
                intOp = INT_SET_VARIABLE_OR;
            } else if(which == ELEM_XOR) {
                intOp = INT_SET_VARIABLE_XOR;
            } else if(which == ELEM_NOT) {
                // 字逻辑 NOT 走按位取反（246），不是逻辑非（27）：IEC 对位串/整型
                // 的 NOT 要求按位，WORD 上 `NOT 16#0001` 应得 16#FFFE 而不是 0。
                // 回绕宽度在下面统一按声明表带上（NOT 取源操作数 op1 的位宽）。
                intOp = INT_SET_VARIABLE_BIT_NOT;
            } else if(which == ELEM_NEG) {
                intOp = INT_SET_VARIABLE_NEG;
            } else if(which == ELEM_SHL) {
                intOp = INT_SET_VARIABLE_SHL;
            } else if(which == ELEM_SHR) {
                intOp = INT_SET_VARIABLE_SHR;
            } else if(which == ELEM_ROL) {
                intOp = INT_SET_VARIABLE_ROL;
            } else if(which == ELEM_ROR) {
                intOp = INT_SET_VARIABLE_ROR;
            } else if(which == ELEM_MOD) {
                intOp = INT_SET_VARIABLE_MOD;
            } else oops();
            }

            // 移位/旋转/按位 NOT 的回绕宽度按**操作数声明位宽**带上（IEC：结果类型 =
            // 操作数类型）。这里以前留 0、注释说"位宽由宿主在装载期补注"，可补注只发生在
            // RuntimeEngine 与 StDebugger 两条路，编辑器自己的仿真（Simulate::SimulateIntCode）
            // 吃的是这份原始码 —— 同一个 WORD 变量，画布仿真按 64 位一路涨、下机按 16 位回绕。
            // 产码期就带上，两条路再也分不开。判据与运行期 IrInterpreter::DeclaredWidth 同源：
            // 只有 1/2/4/8/16/32/64 是合法位宽，其余（实型、表里查不到）留 0 = 按存储宽度。
            int opBits = 0;
            if(which == ELEM_SHL || which == ELEM_SHR ||
               which == ELEM_ROL || which == ELEM_ROR)
                opBits = IntUtil::FindDeclaredBits(_types, l->d.math.dest);
            else if(which == ELEM_NOT)
                opBits = IntUtil::FindDeclaredBits(_types, op1);
            if(opBits != 1 && opBits != 2 && opBits != 4 && opBits != 8 &&
               opBits != 16 && opBits != 32 && opBits != 64) opBits = 0;

            char *accDest = aliasDest
                ? (realPath ? Lang::Tr("$fscratch_acc") : Lang::Tr("$scratch_acc"))
                : l->d.math.dest;

            Op(intOp, accDest, op1, op2, opBits);

            // F2 (CODESYS extensible inputs): chain the extra operands onto
            // dest for the associative families -- dest = dest OP extra[i].
            // Literals are materialized through the same scratch slots as
            // op1/op2 (VarFromExpr / VarFromExprReal); blank rows are
            // placeholder slots, not zeros, and are skipped.
            if(BoxExtraInputCap(which) > 0) {
                const int nEx = qMin(l->d.math.extraCount, MAX_BOX_EXTRA_INS);
                for(int ei = 0; ei < nEx; ei++) {
                    if(l->d.math.extraIn[ei][0] == '\0') continue;
                    if(realPath) {
                        const int fop = (which == ELEM_ADD)
                            ? INT_SET_VARIABLE_FADD : INT_SET_VARIABLE_FMUL;
                        char *ex = VarFromExprReal(l->d.math.extraIn[ei],
                                                   Lang::Tr("$fscratch2"));
                        Op(fop, accDest, accDest, ex, 0);
                    } else {
                        char *ex = VarFromExpr(l->d.math.extraIn[ei],
                                               Lang::Tr("$scratch2"));
                        Op(intOp, accDest, accDest, ex, 0);
                    }
                }
            }
            if(aliasDest) {
                Op(realPath ? INT_SET_VARIABLE_TO_FVAR : INT_SET_VARIABLE_TO_VARIABLE,
                   l->d.math.dest, accDest);
            }

            if(gated) Op(INT_END_IF);
            // ENO 输出实参已下线：ENO 在本引擎里就是能量出线（$rung_top），
            // 没有独立的可落地存储位，理由见 ldmicro.h 的 ElemMove 上方说明。
            break;
        }
        case ELEM_SHIFT_REGISTER: {
            // empty base name = unnamed yet (AddShiftRegister inserted empty): the "%s%d" expansion below would
            // spell "0".."N" ghost names nobody recognizes. Same message family.
            if(l->d.shiftRegister.name[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("移位寄存器的基名尚未命名：双击指令盒填写 "
                                       "变量名后才能编译。"));
                break;
            }
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    int i;
                    for(i = (l->d.shiftRegister.stages-2); i >= 0; i--) {
                        char dest[MAX_NAME_LEN+10], src[MAX_NAME_LEN+10];
                        EmitName(src, sizeof(src), "%s%d", l->d.shiftRegister.name, i);
                        EmitName(dest, sizeof(dest), "%s%d", l->d.shiftRegister.name, i+1);
                        Op(INT_SET_VARIABLE_TO_VARIABLE, dest, src);
                    }
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);
            break;
        }
        case ELEM_LOOK_UP_TABLE: {
            // God this is stupid; but it will have to do, at least until I
            // add new int code instructions for this.
            int i;
            // empty target/index = not filled yet (AddLookUpTable inserted empty): the Ops below read the
            // fields as-is (no VarFromExpr), so an empty field is an empty name slot. Same message family.
            if(l->d.lookUpTable.dest[0] == '\0' ||
               l->d.lookUpTable.index[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("查表指令的目标/索引尚未命名：双击指令盒填写 "
                                       "操作数后才能编译。"));
                break;
            }
            // A lookup is a pure function of Index, so the "without EN/ENO"
            // variant simply runs unconditionally (no EN pin to gate it).
            const bool gated = !l->d.lookUpTable.noEN;
            if(gated) Op(INT_IF_BIT_SET, stateInOut);
            ElemLookUpTable *t = &(l->d.lookUpTable);
            for(i = 0; i < t->count; i++) {
                Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), i);
                Op(INT_IF_VARIABLE_EQUALS_VARIABLE, t->index, Lang::Tr("$scratch"));
                    Op(INT_SET_VARIABLE_TO_LITERAL, t->dest, t->vals[i]);
                Op(INT_END_IF);
            }
            if(gated) Op(INT_END_IF);
            break;
        }
        case ELEM_OPEN:
            Op(INT_CLEAR_BIT, stateInOut);
            break;

        case ELEM_SHORT:
            // goes straight through
            break;

        case ELEM_COMMENT:
            // 注释不产码，编译期直接跳过。
            // 正常插入路径只允许注释独占一个梯级（AddComment 查 CanInsertComment，
            // 该标志仅在选中占位符时为真，见 WhatCanWeDoFromCursorAndTopology），
            // 但 Circuit::PasteElement 绕过了这道护栏，把注释贴到已有元件的梯级
            // 旁；GenerateIntermediateCode 只跳过 count==1 的注释梯级，于是 count>=2
            // 的注释梯级会走到这里 —— 以前没有本 case，落到 default 里的 oops()
            // （ldmicro.h 的 oops = stderr 打一行 + exit(1)）直接把整个进程打死。
            // 加载手改工程文件同样能造出这种梯级，故这里必须容错而不是崩。
            break;

        case ELEM_EXEC:
            // 执行块（CODESYS 的 Execute Box）：盒内是一段自由 ST，按本级供电执行。
            // 本库不链 stengine，编不动（与 ELEM_CONV 的注释同因），所以这里只发一条
            // **描述 Op**：literal = 片段在本 POU 里的序号，代码文本随 IR 的
            // ir["execSnippets"] 旁路带出，由宿主 BuildPou 用与 LD 同一张工程声明表
            // 就地换成真实 Op —— 作用域因此就是这一页的变量（对侧同形：文本住在盒子
            // 自己的 STSnippetMetaObject 里、名字为空无法被调用，见批 BP 的取证）。
            // 空代码是"还没编辑"，不是"什么都不做"：报致命，别编出一个静默空盒。
            if(l->d.exec.code[0] == '\0') {
                LdUtil::Fatal(Lang::Tr("执行块（EXEC）里还没有代码：双击它填写 ST 语句"));
                break;
            }
            {
                const BOOL gated = !l->d.exec.noEN;
                if(gated) Op(INT_IF_BIT_SET, stateInOut);
                const int ordinal = (int)execSnippets.size();
                execSnippets.push_back(
                    ExecSnippet{std::string(l->d.exec.code), gated});
                Op(INT_EXEC_ST, nullptr, nullptr, nullptr, (SWORD)ordinal);
                if(gated) Op(INT_END_IF);
            }
            break;

        case ELEM_PLACEHOLDER:
            LdUtil::Error(
              Lang::Tr("Empty row; delete it or add instructions before compiling."));
            break;

        default:
            // 以前这里是 oops()（stderr 打一行 + exit(1)）：加载一个带未知元件类型的
            // 工程文件就把整个编辑器打死。改成致命诊断，让编译失败但进程活着。
            LdUtil::Fatal(Lang::Tr("Unsupported element type %d in the project file."),
                          (int)which);
            break;
    }

    if(which != ELEM_SERIES_SUBCKT && which != ELEM_PARALLEL_SUBCKT&&!setLeaf) {
        // then it is a leaf; let the simulator know which leaf it
        // should be updating for display purposes
        SimState(&(l->poweredAfter), stateInOut);
    }
}
//-----------------------------------------------------------------------------
// Generate intermediate code for the entire program. Return TRUE if it worked,
// else FALSE.
//-----------------------------------------------------------------------------
BOOL IntCodeBuilder::GenerateIntermediateCode()
{
    _genSymCountParThis = 0;
    _genSymCountParOut = 0;
    _genSymCountFeedPin = 0;
    _genSymCountOneShot = 0;
    _genSymCountRsState = 0;
    _genSymCountContacts = 0;
    _genSymCountFormattedString = 0;
    _stCallLitSeq = 0;

    // The EEPROM addresses for the `Make Persistent' op are assigned at
    // int code generation time.
    _eepromAddrFree = 0;

    // 跳转/标签状态复位（本类可能被复用多次编译）
    _jmpFixups.clear();
    _labels.clear();
    _labelDepth.clear();
    _ifDepth = 0;
    _labelError = false;

    // 触点引用定时器/计数器状态位要按"确有其元件"判定（见 _tcInstNames 说明）：
    // 先扫整棵树收实例名，再产码。
    CollectTimerCounterNames();

    _intCodeLen = 0;
    // 批BO：归属表每次编译重建（本类会被复用多次编译，旧树里的元件指针不能留）。
    // key 的拼法不在这里长出来 —— 它是 circuit.cpp 的 LdCollectBreakpointKeys
    // 按同一棵树算出来的，画布侧列"已打点清单"走的是同一个函数，两边天然对得上。
    _opOwner.clear();
    _opOwner.shrink_to_fit();
    execSnippets.clear();   // 批BP：片段表整表重建（序号从 0 重发，与描述 Op 的 literal 对齐）
    _curBpKey.clear();
    _bpKeyOf.clear();
    _bpRungKeyOf.clear();
    {
        std::vector<LdBpKey> keys;
        LdCollectBreakpointKeys(_plc, &keys);
        for(const LdBpKey &k : keys) {
            if(k.leaf != nullptr) _bpKeyOf[k.leaf] = k.key;
            else _bpRungKeyOf[k.rung] = k.key;
        }
    }
    // 原版写的是 memset(_intCode, 0, sizeof(_intCode)) —— _intCode 是指针，
    // sizeof 只有 8 字节，等于几乎没清；复用本类第二次编译时，Op() 不写的字段
    // （nullptr 形参对应的 name1/2/3、literal、poweredAfter）会带着上一次的残值
    // 进新码。现在由 Op()/SimState() 在落每一条之前把整槽归零，这里不再清全表。

//    if(setjmp(CompileErrorBuf) != 0) {
//        return FALSE;
//    }

    Op(INT_SET_BIT, Lang::Tr("$mcr"));

    int i;
    // 断点挂点表复位：每级在进入产码前登记自己的首条 Op 下标
    for(int i = 0; i < MAX_RUNGS; i++) rungFirstOpPc[i] = -1;
    // B-4: element-level hooks too - stale entries from the previous compile
    // must not survive a rebuild.
    elemBreakpointPcs.clear();
    for(int i = 0; i < _plc->numRungs; i++) {
        if(_plc->rungs[i]->count == 1 &&
            _plc->rungs[i]->contents[0].which == ELEM_COMMENT)
        {
            // nothing to do for this one
            continue;
        }
        // 诊断的坐标：进入每一级先登记，后面任何一处 LdUtil::Error/Fatal 都会
        // 带上"这条错在第几级"（见 miscutil.cpp 的 DiagEntry::rung）。放在这里
        // 而不是每个诊断调用点：产码期报错的点有二十来处，逐处传坐标既啰嗦又
        // 容易漏，而"当前在哪一级"本来就只有这个循环知道。
        LdUtil::SetDiagRung(i + 1);
        // 禁用的网络：图形照旧、不产码（CODESYS 的 Disable Network）。
        // 位置刻意在 $rung_top/SimState 之前 —— 整级跳过就该一点痕迹都不留。
        if(_plc->rungs[i]->disabled) {
            continue;
        }
        rungFirstOpPc[i] = _intCodeLen;
        _bpCurRung = i;   // B-4: element-level hooks record this rung
        // 批BO：本级自己的接线 Op（$rung_top 拷贝、SimState）归属到梯级级 key，
        // 命中它就等于"停在进入这一级之前" —— 与仿真按 rungFirstOpPc 停在同一条。
        {
            auto rit = _bpRungKeyOf.find(i);
            _curBpKey = (rit != _bpRungKeyOf.end()) ? rit->second : std::string();
        }
        Comment(Lang::Tr(""));
        Comment(Lang::Tr("start rung %d"), i+1);
        Op(INT_COPY_BIT_TO_BIT, Lang::Tr("$rung_top"), Lang::Tr("$mcr"));
        SimState(&(_plc->rungPowered[i]), Lang::Tr("$rung_top"));
        IntCodeFromCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i], Lang::Tr("$rung_top"));
    }
    _bpCurRung = -1;   // B-4: out of rung scope
    _curBpKey.clear(); // 批BO：级外的收尾 Op（$mcr 那条）不归属任何元件

    ResolveJumps();
    // 坐标登记归零：出了产码循环之后（例如装载/IO 表的检查）再报的错不该顶着
    // "最后一个梯级"的号 —— 那会把上位机的双击定位指到无关的一级上。
    LdUtil::SetDiagRung(0);
    // 记下产码时的节点代际。上面这一路产码本身不分配节点（只有读），所以取
    // 末尾的当前值即可；Simulate 靠它判断这份码里的 poweredAfter 裸指针还有效没。
    // 扫描周期同理：定时器拍数在产码期定死，周期变了必须重编。
    _codeEpoch = UiPort::NodeEpoch();
    _codeCycleUs = (_plc != nullptr) ? _plc->cycleTime : 0;
    return _labelError ? FALSEQ : TRUEQ;
}
//-----------------------------------------------------------------------------
// 回填跳转目标：全部梯级生成完毕后调用。标签可能出现在跳转之后（前向引用），
// 所以 JMP 的目标 literal 生成期只是占位。RET 的目标是程序末尾（Op 数组的
// "再往后一格"：解释器主循环 pc >= 长度即结束本段）。
//-----------------------------------------------------------------------------
void IntCodeBuilder::ResolveJumps()
{
    for(const JmpFixup &f : _jmpFixups) {
        SWORD target;
        if(f.isEnd) {
            // 末尾：解释器循环到 pc >= 长度自然结束（literal-1 后 ++ 抵消）
            target = static_cast<SWORD>(_intCodeLen);
        } else {
            auto it = _labels.find(f.label);
            if(it == _labels.end()) {
                LdUtil::Error(Lang::Tr("Jump references undefined label '%s'."),
                    f.label.c_str());
                _labelError = true;
                continue;
            }
            // 同层校验：JMP 与 LBL 必须在同一 IF 嵌套深度上（正常都为 0，即两者
            // 都在梯级主干上）。跳进/跳出 IF 组中间会让解释器的 ELSE/END_IF 配对
            // 扫描错乱，编译期就报出来。
            auto dit = _labelDepth.find(f.label);
            if(dit != _labelDepth.end() && dit->second != f.depth) {
                LdUtil::Error(Lang::Tr("Jump '%s' and its label are on different "
                    "nesting levels; put the label on its own rung."),
                    f.label.c_str());
                _labelError = true;
                continue;
            }
            target = static_cast<SWORD>(it->second);
        }
        // Op() 在中间码空间耗尽时只报 Fatal、不追加（_intCodeLen 不前进），
        // 这条 fixup 的目标下标可能已经 == MAX_INT_OPS：再写就是数组外 8 字节。
        if(f.opIndex >= _intCodeLen) continue;
        _intCode[f.opIndex].literal = target;
    }
    _jmpFixups.clear();
}
IntCodeBuilder::IntCodeBuilder(PlcProgram* plc):
    _plc(plc)
{
    _intCode=new IntOp[MAX_INT_OPS]{};
}
IntCodeBuilder::IntCodeBuilder(PlcProgram* plc,IntOp* opPtr,int len):
     _plc(plc),_intCode(opPtr),_intCodeLen(len),_isInitOut(true)
{
}
void IntCodeBuilder::Release()
{
    if(!_isInitOut){
        delete [] _intCode;
        _intCode=nullptr;
    }
}
