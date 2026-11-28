#include "ToolboxWidget.h"

#include <QAbstractItemView>  // DragOnly（工具箱拖到画布）
#include <QAction>
#include <QCheckBox>
#include <QDrag>
#include <QLineEdit>
#include <QMimeData>
#include <QSet>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <functional>

#include "AppIcons.h"
#include "maincontrols.h"  // EditorServices（插入运算框 EN/ENO 选择）
#include "StandardLibrary.h"  // StandardLibraryCatalog（标准库无专属元件的条目）

#include "ladderapp/common/IecLib.hpp"    // IecStandardLibrary（TP/SR/计数类型变体）
#include "ladderapp/common/IecExtLib.hpp"  // IecExtensionLibrary（扩展指令组数据源）

#include <vector>

namespace {

enum Role { RoleId = Qt::UserRole, RoleDefaultExpand = Qt::UserRole + 1, RoleLangTag = Qt::UserRole + 2 };

//-----------------------------------------------------------------------------
// 工具箱树：支持把 LD 指令拖到梯形图画布（CODESYS 式）。
// 只放行 ld: 条目 —— fbd/st 有各自的插入入口、pou 要走输入助手，拖出去都没有
// 落点语义。载荷：MIME "application/x-LadderApp-ld-insn" + 条目 id（"ld:<hex>"），
// 接收端是 ladder.dll 的 DrawWidget::dropEvent（同一份约定写在那边），落点换算
// 成网格后走 MainControl::ProcessMenu —— 与双击插入完全同一条通路。
//-----------------------------------------------------------------------------
class ToolboxTree : public QTreeWidget
{
public:
    using QTreeWidget::QTreeWidget;
    static const char* LdMime() { return ToolboxWidget::DragMime(); }
protected:
    void startDrag(Qt::DropActions) override
    {
        QTreeWidgetItem* it = currentItem();
        if (it == nullptr) return;
        const QString id = it->data(0, RoleId).toString();
        // LD / FBD / SFC / CFC / POU elements are draggable (same payload mime; the landing canvas claims
        // its own prefix). st: text snippets stay double-click only.
        if (!id.startsWith(QStringLiteral("ld:")) &&
            !id.startsWith(QStringLiteral("fbd:")) &&
            !id.startsWith(QStringLiteral("sfc:")) &&
            !id.startsWith(QStringLiteral("cfc:")) &&
            !id.startsWith(QStringLiteral("pou:"))) return;
        auto* mime = new QMimeData;
        mime->setData(QLatin1String(LdMime()), id.toUtf8());
        auto* drag = new QDrag(this);
        drag->setMimeData(mime);
        const QIcon ic = it->icon(0);
        if (!ic.isNull()) drag->setPixmap(ic.pixmap(24, 24));   // 拖动时带指令图标
        drag->exec(Qt::CopyAction);
    }
};

// 基本指令 · 梯形图元素/位逻辑/定时器/计数器/比较/数学/字逻辑/数据处理/数据移位
// icon：AppIcons 键
struct LdItem { const char* name; const char* desc; int mnu; const char* icon; };
const LdItem kLdRung[] = {
    {QT_TRANSLATE_NOOP("QObject", "网络"), QT_TRANSLATE_NOOP("QObject", "插入新的梯级（网络）"), 0x15, "rung"},
    {QT_TRANSLATE_NOOP("QObject", "注释"), QT_TRANSLATE_NOOP("QObject", "插入梯级注释框"), 0x20, "comment"},
    {QT_TRANSLATE_NOOP("QObject", "分支"), QT_TRANSLATE_NOOP("QObject", "并接分支（先选中触点）"), 0x120, "branch"},
    {QT_TRANSLATE_NOOP("QObject", "输入"), QT_TRANSLATE_NOOP("QObject", "可扩展输入触点"), 0x21, "input"},
    {QT_TRANSLATE_NOOP("QObject", "运算块"), QT_TRANSLATE_NOOP("QObject", "插入带 EN/ENO 的 POU/FB 调用（ST_CALL）"), 0x52, "block"},
    // 空运算块（CODESYS 的 "Insert Empty Box Operation"）：走输入助手选指令/POU/FB，
    // 落地为不带 EN/ENO 引脚的运算框（首行仅类型名，能量线穿过框缘）
    {QT_TRANSLATE_NOOP("QObject", "空运算块"), QT_TRANSLATE_NOOP("QObject", "插入不带 EN/ENO 的运算块（空框）"), 0x128, "block"},
    {QT_TRANSLATE_NOOP("QObject", "跳转"), QT_TRANSLATE_NOOP("QObject", "供电时跳转到同名标签处（跳过的梯级本周期不执行）"), 0x12e, "jump"},
    {QT_TRANSLATE_NOOP("QObject", "标签"), QT_TRANSLATE_NOOP("QObject", "跳转目标标记（与 JMP 线圈同名配对）"), 0x12f, "label"},
    {QT_TRANSLATE_NOOP("QObject", "返回"), QT_TRANSLATE_NOOP("QObject", "供电时结束本次扫描（返回到 POU 调用位置）"), 0x130, "ret"},
};
const LdItem kLdBit[] = {
    {QT_TRANSLATE_NOOP("QObject", "常开触点"), QT_TRANSLATE_NOOP("QObject", "位逻辑 · 常开"), 0x21, "contact_no"},
    {QT_TRANSLATE_NOOP("QObject", "常闭触点"), QT_TRANSLATE_NOOP("QObject", "位逻辑 · 常闭"), 0x47, "contact_nc"},
    // CODESYS 工具箱的 ContactParallel / ContactParallelNegated：以选中触点为锚点
    // 在**下方**并接一条触点支路。上方变体（0x122）只在 LD/FBD 菜单里 —— 对侧工具
    // 箱同样只有向下的两个，不在这里重复摆。
    {QT_TRANSLATE_NOOP("QObject", "并联常开触点"), QT_TRANSLATE_NOOP("QObject", "位逻辑 · 在选中触点下方并接一个常开触点"), 0x123, "branch"},
    {QT_TRANSLATE_NOOP("QObject", "并联常闭触点"), QT_TRANSLATE_NOOP("QObject", "位逻辑 · 在选中触点下方并接一个常闭触点"), 0x13C, "branch"},
    {QT_TRANSLATE_NOOP("QObject", "上升沿触点"), QT_TRANSLATE_NOOP("QObject", "位逻辑 · 上升沿触点"), 0x92, "contact_edge_up"},
    {QT_TRANSLATE_NOOP("QObject", "下降沿触点"), QT_TRANSLATE_NOOP("QObject", "位逻辑 · 下降沿触点"), 0x93, "contact_edge_dn"},
    {QT_TRANSLATE_NOOP("QObject", "线圈"), QT_TRANSLATE_NOOP("QObject", "输出线圈"), 0x22, "coil"},
    {QT_TRANSLATE_NOOP("QObject", "取反线圈"), QT_TRANSLATE_NOOP("QObject", "取反输出线圈"), 0x48, "coil_neg"},
    {QT_TRANSLATE_NOOP("QObject", "置位线圈 (S)"), QT_TRANSLATE_NOOP("QObject", "置位保持（S）"), 0x49, "coil_s"},
    {QT_TRANSLATE_NOOP("QObject", "复位线圈 (R)"), QT_TRANSLATE_NOOP("QObject", "复位（R）"), 0x4a, "coil_r"},
    // IEC 61131-3 §9 的边沿检测线圈：只在该梯级能量跳变的那一拍输出一个周期
    {QT_TRANSLATE_NOOP("QObject", "上升沿线圈 (P)"), QT_TRANSLATE_NOOP("QObject", "位逻辑 · 边沿检测线圈（IEC -(P)-）"), 0x55, "coil"},
    {QT_TRANSLATE_NOOP("QObject", "下降沿线圈 (N)"), QT_TRANSLATE_NOOP("QObject", "位逻辑 · 边沿检测线圈（IEC -(N)-）"), 0x56, "coil"},
    {QT_TRANSLATE_NOOP("QObject", "复位 RES"), QT_TRANSLATE_NOOP("QObject", "复位定时器/计数器"), 0x26, "res"},
    {QT_TRANSLATE_NOOP("QObject", "RS 触发器"), QT_TRANSLATE_NOOP("QObject", "置位/复位触发器"), 0x54, "rs"},
    {QT_TRANSLATE_NOOP("QObject", "上升沿检测"), QT_TRANSLATE_NOOP("QObject", "单脉冲上升沿（OSR）"), 0x27, "osr"},
    {QT_TRANSLATE_NOOP("QObject", "下降沿检测"), QT_TRANSLATE_NOOP("QObject", "单脉冲下降沿（OSF）"), 0x28, "osf"},
};
const LdItem kLdTimer[] = {
    {QT_TRANSLATE_NOOP("QObject", "TON 接通延时"), QT_TRANSLATE_NOOP("QObject", "接通延时定时器"), 0x23, "timer"},
    {QT_TRANSLATE_NOOP("QObject", "TOF 关断延时"), QT_TRANSLATE_NOOP("QObject", "关断延时定时器"), 0x24, "timer"},
    {QT_TRANSLATE_NOOP("QObject", "RTO 保持延时"), QT_TRANSLATE_NOOP("QObject", "保持型接通延时定时器"), 0x25, "timer"},
};
const LdItem kLdCounter[] = {
    {QT_TRANSLATE_NOOP("QObject", "CTU 加计数"), QT_TRANSLATE_NOOP("QObject", "递增计数器"), 0x29, "counter"},
    {QT_TRANSLATE_NOOP("QObject", "CTD 减计数"), QT_TRANSLATE_NOOP("QObject", "递减计数器"), 0x2a, "counter"},
    {QT_TRANSLATE_NOOP("QObject", "CTC 循环计数"), QT_TRANSLATE_NOOP("QObject", "循环计数器"), 0x2b, "counter"},
};
const LdItem kLdCompare[] = {
    {"EQU =", QT_TRANSLATE_NOOP("QObject", "比较相等"), 0x35, "cmp_eq"},
    {"NEQ <>", QT_TRANSLATE_NOOP("QObject", "比较不等"), 0x36, "cmp_ne"},
    {"GRT >", QT_TRANSLATE_NOOP("QObject", "大于"), 0x37, "cmp_gt"},
    {"GEQ >=", QT_TRANSLATE_NOOP("QObject", "大于等于"), 0x38, "cmp_ge"},
    {"LES <", QT_TRANSLATE_NOOP("QObject", "小于"), 0x39, "cmp_lt"},
    {"LEQ <=", QT_TRANSLATE_NOOP("QObject", "小于等于"), 0x3a, "cmp_le"},
    {QT_TRANSLATE_NOOP("QObject", "RANGE 区间"), QT_TRANSLATE_NOOP("QObject", "区间判断（下限..上限）"), 0x4b, "cmp_range"},
};
const LdItem kLdMath[] = {
    {QT_TRANSLATE_NOOP("QObject", "ADD 加"), QT_TRANSLATE_NOOP("QObject", "加法"), 0x2c, "math_add"},
    // CODESYS 工具箱的 Add3（与 And3/Or3 同款）：同一个可扩展输入框，插入时就带
    // 三个输入行。对侧靠图标区分 2/3 输入，文本树里只能把"3 输入"写进名字。
    {QT_TRANSLATE_NOOP("QObject", "ADD 加（3 输入）"), QT_TRANSLATE_NOOP("QObject", "加法（插入即带三个输入）"), 0x13F, "math_add"},
    {QT_TRANSLATE_NOOP("QObject", "SUB 减"), QT_TRANSLATE_NOOP("QObject", "减法"), 0x2d, "math_sub"},
    {QT_TRANSLATE_NOOP("QObject", "MUL 乘"), QT_TRANSLATE_NOOP("QObject", "乘法"), 0x2e, "math_mul"},
    {QT_TRANSLATE_NOOP("QObject", "DIV 除"), QT_TRANSLATE_NOOP("QObject", "除法"), 0x2f, "math_div"},
    {QT_TRANSLATE_NOOP("QObject", "MOD 取模"), QT_TRANSLATE_NOOP("QObject", "取模"), 0x9d, "math_mod"},
    {QT_TRANSLATE_NOOP("QObject", "NEG 取负"), QT_TRANSLATE_NOOP("QObject", "算术取负"), 0x9c, "math_neg"},
    {QT_TRANSLATE_NOOP("QObject", "MOV 传送"), QT_TRANSLATE_NOOP("QObject", "赋值传送"), 0x30, "math_mov"},
};
const LdItem kLdWord[] = {
    {QT_TRANSLATE_NOOP("QObject", "AND 与"), QT_TRANSLATE_NOOP("QObject", "按位与"), 0x98, "gate_and"},
    {QT_TRANSLATE_NOOP("QObject", "AND 与（3 输入）"), QT_TRANSLATE_NOOP("QObject", "按位与（插入即带三个输入）"), 0x13D, "gate_and"},
    {QT_TRANSLATE_NOOP("QObject", "OR 或"), QT_TRANSLATE_NOOP("QObject", "按位或"), 0x99, "gate_or"},
    {QT_TRANSLATE_NOOP("QObject", "OR 或（3 输入）"), QT_TRANSLATE_NOOP("QObject", "按位或（插入即带三个输入）"), 0x13E, "gate_or"},
    {QT_TRANSLATE_NOOP("QObject", "XOR 异或"), QT_TRANSLATE_NOOP("QObject", "按位异或"), 0x9a, "gate_xor"},
    {QT_TRANSLATE_NOOP("QObject", "NOT 取反"), QT_TRANSLATE_NOOP("QObject", "逻辑取反（0/1）"), 0x9b, "gate_not"},
};
// 注：查表 LUT 之后的"折线 PWL / 掉电保持 PERSIST / 格式化字符串 / READ_ADC /
// SET_PWM / UART"曾在此列出，但 MainControl::ProcessMenu 无对应 case、也没有
// 编辑对话框（点击无反应，只有旧工程能载入）；且 IEC 61131-3 不要求这些梯形图
// 元件，故从工具箱移除。要重新提供需先补 ProcessMenu 分支 + 对话框 + 运行期语义。
const LdItem kLdData[] = {
    {QT_TRANSLATE_NOOP("QObject", "查表 LUT"), QT_TRANSLATE_NOOP("QObject", "查找表"), 0x3f, "data"},
};
// 数据转换：CODESYS 工具箱的 ConversionBox（框体标题由源/目标类型拼成
// <源>_TO_<目标>）。与 MOVE 同形（EN/IN、ENO/OUT），插入后双击框体选类型。
const LdItem kLdConv[] = {
    {QT_TRANSLATE_NOOP("QObject", "类型转换框"), QT_TRANSLATE_NOOP("QObject", "把 IN 按目标类型转换后写入 OUT"), 0x140, "types"},
};
const LdItem kLdShift[] = {
    {QT_TRANSLATE_NOOP("QObject", "SHL 左移"), QT_TRANSLATE_NOOP("QObject", "位左移"), 0x94, "shift"},
    {QT_TRANSLATE_NOOP("QObject", "SHR 右移"), QT_TRANSLATE_NOOP("QObject", "位右移"), 0x95, "shift"},
    {QT_TRANSLATE_NOOP("QObject", "ROL 循环左移"), QT_TRANSLATE_NOOP("QObject", "循环左移"), 0x96, "shift"},
    {QT_TRANSLATE_NOOP("QObject", "ROR 循环右移"), QT_TRANSLATE_NOOP("QObject", "循环右移"), 0x97, "shift"},
    {QT_TRANSLATE_NOOP("QObject", "移位寄存器"), QT_TRANSLATE_NOOP("QObject", "移位寄存器"), 0x3e, "shift"},
};
const LdItem kLdServo[] = {
    {QT_TRANSLATE_NOOP("QObject", "轴运动 MOVE"), QT_TRANSLATE_NOOP("QObject", "轴运动（绝对/相对）"), 0x4c, "motion"},
    {QT_TRANSLATE_NOOP("QObject", "轴回原 HOME"), QT_TRANSLATE_NOOP("QObject", "轴回原点"), 0x4d, "motion"},
    {QT_TRANSLATE_NOOP("QObject", "轴使能 ENABLE"), QT_TRANSLATE_NOOP("QObject", "轴使能/去使能"), 0x4e, "motion"},
    {QT_TRANSLATE_NOOP("QObject", "轴点动 JOG"), QT_TRANSLATE_NOOP("QObject", "轴点动"), 0x4f, "motion"},
    {QT_TRANSLATE_NOOP("QObject", "轴停止 STOP"), QT_TRANSLATE_NOOP("QObject", "轴停止"), 0x51, "motion"},
};

// FBD 图块（FbdBlockLibrary 的 **type** 字段 + var/const/out 节点）。
// 注意：这里的第二列必须是 FbdBlockInfo::type（"ADD"/"SUB"/…），不是画布显示用的
// title（"+"、"-"、"*"、"/"）。FbdScene::InsertAt 会拿它去 FbdFindBlock 查块库，
// 填 title 的话查不到就静默 return，双击毫无反应。title 已经在 name 里体现了。
struct FbdItem { const char* name; const char* type; const char* icon; };
const FbdItem kFbdBlocks[] = {
    {QT_TRANSLATE_NOOP("QObject", "AND 与"), "AND", "gate_and"}, {QT_TRANSLATE_NOOP("QObject", "OR 或"), "OR", "gate_or"},
    {QT_TRANSLATE_NOOP("QObject", "XOR 异或"), "XOR", "gate_xor"}, {QT_TRANSLATE_NOOP("QObject", "NOT 非"), "NOT", "gate_not"},
    {"ADD +", "ADD", "math_add"}, {"SUB -", "SUB", "math_sub"},
    {"MUL *", "MUL", "math_mul"}, {"DIV /", "DIV", "math_div"},
    {QT_TRANSLATE_NOOP("QObject", "MOD 取模"), "MOD", "math_mod"}, {QT_TRANSLATE_NOOP("QObject", "MOVE 传送"), "MOVE", "math_mov"},
    {"EQ =", "EQ", "cmp_eq"}, {"NE <>", "NE", "cmp_ne"},
    {"GT >", "GT", "cmp_gt"}, {"LT <", "LT", "cmp_lt"},
    {"GE >=", "GE", "cmp_ge"}, {"LE <=", "LE", "cmp_le"},
    {QT_TRANSLATE_NOOP("QObject", "TON 接通延时"), "TON", "timer"}, {QT_TRANSLATE_NOOP("QObject", "TOF 关断延时"), "TOF", "timer"},
    {QT_TRANSLATE_NOOP("QObject", "CTU 加计数"), "CTU", "counter"}, {QT_TRANSLATE_NOOP("QObject", "CTD 减计数"), "CTD", "counter"},
    {QT_TRANSLATE_NOOP("QObject", "R_TRIG 上升沿"), "R_TRIG", "contact_edge_up"}, {QT_TRANSLATE_NOOP("QObject", "F_TRIG 下降沿"), "F_TRIG", "contact_edge_dn"},
};
const FbdItem kFbdNodes[] = {
    {QT_TRANSLATE_NOOP("QObject", "变量节点"), "var", "globals"}, {QT_TRANSLATE_NOOP("QObject", "常量节点"), "const", "fbd_const"},
    {QT_TRANSLATE_NOOP("QObject", "输出节点"), "out", "io_out"},
};

// CFC（连续功能图）元件族。id 后缀与 CfcEditor::InsertAtViewCenter 的种类字符串配对，
// 由 EditorWindow::insertFromToolbox 的 "cfc:" 前缀路由落地（双击 = 当前 CFC 页视图中心）。
// 对侧实机工具箱共 15 项，"指针 / 控制点 / 输入引脚 / 输出引脚"是鼠标工具
// （分别对应 P5 的绕径路由与控制点、拖放加脚），不在这里列；这里收"能落地成元件"的 12 类
// （实机 11 项 + 我方页元件，见 CfcModel.hpp 的 cfc::Kind）。
struct CfcItem { const char* name; const char* id; const char* icon; };
const CfcItem kCfcItems[] = {
    {QT_TRANSLATE_NOOP("QObject", "运算块"), "box", "gate_and"},
    {QT_TRANSLATE_NOOP("QObject", "输入"), "input", "globals"},
    {QT_TRANSLATE_NOOP("QObject", "输出"), "output", "io_out"},
    {QT_TRANSLATE_NOOP("QObject", "连接标记源"), "sourceMark", "symbol"},
    {QT_TRANSLATE_NOOP("QObject", "连接标记-库"), "sinkMark", "symbol"},
    {QT_TRANSLATE_NOOP("QObject", "跳转"), "jump", "fbd"},
    {QT_TRANSLATE_NOOP("QObject", "标签"), "label", "fbd"},
    {QT_TRANSLATE_NOOP("QObject", "返回"), "return", "fbd"},
    {QT_TRANSLATE_NOOP("QObject", "选择器"), "selector", "types"},
    {QT_TRANSLATE_NOOP("QObject", "合成器"), "composer", "types"},
    {QT_TRANSLATE_NOOP("QObject", "注释"), "comment", "fbd_const"},
    {QT_TRANSLATE_NOOP("QObject", "页"), "page", "application"},
};

// CFC 鼠标工具（实机工具箱头三项）。它们不是元件，而是改变"下一次点击"语义的
// 粘性工具：双击选中后，点画布上的复杂元件就给它加一脚（对侧
// AddInputPinToComplexElementCommand / AddOutputPinToComplexElementCommand）。
// id 走 cfc:tool.* 前缀，由 EditorWindow::insertFromToolbox 路由到
// CfcEditor::SetTool；也可拖到盒上直接加脚（CfcView 的 dropEvent）。
struct CfcToolItem { const char* name; const char* id; const char* icon; const char* tip; };
const CfcToolItem kCfcTools[] = {
    {QT_TRANSLATE_NOOP("QObject", "指针"), "tool.select", "cfc_pointer",
     QT_TRANSLATE_NOOP("QObject", "常规选择/拖拽（退出引脚工具）")},
    {QT_TRANSLATE_NOOP("QObject", "输入引脚"), "tool.inpin", "cfc_inpin",
     QT_TRANSLATE_NOOP("QObject", "点复杂元件给它加一个输入脚（或拖到盒上）")},
    {QT_TRANSLATE_NOOP("QObject", "输出引脚"), "tool.outpin", "cfc_outpin",
     QT_TRANSLATE_NOOP("QObject", "点复杂元件给它加一个输出脚（或拖到盒上）")},
};

// ST 片段（插入光标处）
struct StItem { const char* name; const char* code; };
const StItem kStSnippets[] = {
    {"IF",
     "IF <条件> THEN\n    \nEND_IF;\n"},
    {"IF-ELSE",
     "IF <条件> THEN\n    \nELSE\n    \nEND_IF;\n"},
    {"CASE",
     "CASE <选择器> OF\n    1:\n        \n    ELSE\n        \nEND_CASE;\n"},
    {"FOR",
     "FOR i := 0 TO 10 BY 1 DO\n    \nEND_FOR;\n"},
    {"WHILE",
     "WHILE <条件> DO\n    \nEND_WHILE;\n"},
    {"REPEAT",
     "REPEAT\n    \nUNTIL <条件>\nEND_REPEAT;\n"},
    {QT_TRANSLATE_NOOP("QObject", "注释"),
     "(* 注释 *)"},
};

// 扩展指令（IecExtensionLibrary，400+ 条 ST POU）在工具箱里的归组规则。
// 库本身没有分组元数据，这里按名字前后缀做启发式归组 —— 归错组只是"树里换了个
// 抽屉"，搜索框照常能找到；比给 79KB 的库源码逐条加 category 字段划算。
// 顺序即优先级：先命中先归组（如 AryCmp* 归"报警与比较"而不是"数组运算"）。
struct ExtGroupRule {
    const char* title;
    const char* icon;
    bool (*match)(const QString&);
};
const ExtGroupRule kExtGroups[] = {
    // 转换组放最前：ToString/SetBlock 先于其他字面前缀规则命中
    //（如 DateToString 同时含 "Date"，否则会先落进"日期时间"）
    {QT_TRANSLATE_NOOP("QObject", "转换"), "ext_fx", [](const QString& n) {
        return n.endsWith(QLatin1String("ToString")) ||
               n == QLatin1String("SetBlock") ||
               n == QLatin1String("Pad2"); }},
    {QT_TRANSLATE_NOOP("QObject", "时序与脉冲"), "ext_pulse", [](const QString& n) {
        return n == QLatin1String("Up") || n == QLatin1String("Down") ||
               n == QLatin1String("PLS") || n == QLatin1String("PLF") ||
               n == QLatin1String("ALT") || n == QLatin1String("BOUT") ||
               n == QLatin1String("AccumulationTimer") ||
               n == QLatin1String("Timer") || n == QLatin1String("BLINK") ||
               n == QLatin1String("GEN") || n == QLatin1String("FREQ_MEAS"); }},
    {"PID", "ext_pid", [](const QString& n) {
        return n.startsWith(QLatin1String("PID")) || n == QLatin1String("PD"); }},
    {QT_TRANSLATE_NOOP("QObject", "滤波"), "ext_filter", [](const QString& n) {
        return n.endsWith(QLatin1String("Filter")); }},
    {QT_TRANSLATE_NOOP("QObject", "报警与比较"), "ext_alarm", [](const QString& n) {
        return n == QLatin1String("LIMITALARM") || n == QLatin1String("ZoneCmp") ||
               n == QLatin1String("TableCmp") || n.startsWith(QLatin1String("AryCmp")); }},
    {QT_TRANSLATE_NOOP("QObject", "格雷码"), "ext_gray", [](const QString& n) {
        return n.contains(QLatin1String("GRAY")); }},
    {QT_TRANSLATE_NOOP("QObject", "位处理"), "ext_bit", [](const QString& n) {
        return n == QLatin1String("BSET") || n == QLatin1String("BRST") ||
               n == QLatin1String("EXTRACT") || n == QLatin1String("PUTBIT") ||
               n == QLatin1String("PACK") || n == QLatin1String("UNPACK") ||
               n.startsWith(QLatin1String("BIT_AS_")) ||
               n.startsWith(QLatin1String("BYTE_AS_")) ||
               n.startsWith(QLatin1String("WORD_AS_")) ||
               n.startsWith(QLatin1String("DWORD_AS_")); }},
    {QT_TRANSLATE_NOOP("QObject", "数组运算"), "ext_array", [](const QString& n) {
        return n.startsWith(QLatin1String("Ary")); }},
    {QT_TRANSLATE_NOOP("QObject", "表格与记录"), "ext_table", [](const QString& n) {
        return n.endsWith(QLatin1String("_TAB")) ||
               n.startsWith(QLatin1String("Rec")); }},
    {QT_TRANSLATE_NOOP("QObject", "字符串"), "ext_str", [](const QString& n) {
        return n.startsWith(QLatin1String("Str")) ||
               n.startsWith(QLatin1String("TO")) || n == QLatin1String("Trim") ||
               n == QLatin1String("GetChar") || n == QLatin1String("SplitStr") ||
               n == QLatin1String("JoinStr") || n == QLatin1String("ClearString"); }},
    {QT_TRANSLATE_NOOP("QObject", "移位·字节"), "ext_byteshift", [](const QString& n) {
        return n.startsWith(QLatin1String("ROL_")) ||
               n.startsWith(QLatin1String("ROR_")) ||
               n.startsWith(QLatin1String("SHL_")) ||
               n.startsWith(QLatin1String("SHR_")); }},
    {QT_TRANSLATE_NOOP("QObject", "FX 移位与交换"), "ext_byteshift", [](const QString& n) {
        return n.startsWith(QLatin1String("RCR")) ||
               n.startsWith(QLatin1String("RCL")) ||
               n.startsWith(QLatin1String("SWAP")) ||
               n == QLatin1String("XCH"); }},
    {QT_TRANSLATE_NOOP("QObject", "日期时间"), "ext_clock", [](const QString& n) {
        return n.contains(QLatin1String("Date")) || n.contains(QLatin1String("Time")) ||
               n.contains(QLatin1String("Sec")) || n.contains(QLatin1String("Dt")) ||
               n.contains(QLatin1String("Tod")) || n.contains(QLatin1String("Year")) ||
               n.contains(QLatin1String("Month")) || n.contains(QLatin1String("Week")) ||
               n.startsWith(QLatin1String("SysHC")); }},
    {QT_TRANSLATE_NOOP("QObject", "数学·扩展"), "ext_fx", [](const QString& n) {
        return n.contains(QLatin1String("LREAL")) ||
               n.startsWith(QLatin1String("EXPT")) ||
               n.startsWith(QLatin1String("ATAN2")) ||
               n.startsWith(QLatin1String("LOG")) ||
               n.startsWith(QLatin1String("MOD_")); }},
    {QT_TRANSLATE_NOOP("QObject", "FIFO·栈"), "ext_stack", [](const QString& n) {
        return n.contains(QLatin1String("FIFO")) ||
               n.startsWith(QLatin1String("Stack")); }},
};

// ---- 汇川 AutoShop 目录格式的"基本指令"库 POU 归组规则 ----
// 与 kExtGroups 同一手法：按名字前后缀启发式归组，顺序即优先级（先命中先归组）。
// 命中者进基本指令对应组（与 LD 元件表并排），未命中者落"扩展指令"兜底。
// 组名/顺序照抄 AutoShop 工具箱截图：定时器 → 计数器 → … → 数学函数。
const ExtGroupRule kBasicPouGroups[] = {
    {QT_TRANSLATE_NOOP("QObject", "定时器"), "timer", [](const QString& n) {
        return n == QLatin1String("AccumulationTimer") ||
               n == QLatin1String("Timer") || n == QLatin1String("TP") ||
               n == QLatin1String("RTC"); }},
    {QT_TRANSLATE_NOOP("QObject", "计数器"), "counter", [](const QString& n) {
        // CTU/CTD 有原生 LD 元件（代码里跳过），CTUD 没有 —— 它必须落进这一组，
        // 否则库里有实现而工具箱里选不到。
        return n.startsWith(QLatin1String("CT")); }},
    {QT_TRANSLATE_NOOP("QObject", "数据转换"), "data", [](const QString& n) {
        return n.endsWith(QLatin1String("ToString")) ||
               n == QLatin1String("SetBlock"); }},
    {QT_TRANSLATE_NOOP("QObject", "队列"), "ext_stack", [](const QString& n) {
        return n.contains(QLatin1String("FIFO")) ||
               n.startsWith(QLatin1String("Stack")); }},
    {QT_TRANSLATE_NOOP("QObject", "日期和时间"), "ext_clock", [](const QString& n) {
        return n.contains(QLatin1String("Date")) ||
               n.contains(QLatin1String("Time")) ||
               n.contains(QLatin1String("Sec")) ||
               n.contains(QLatin1String("Dt")) ||
               n.contains(QLatin1String("Tod")) ||
               n.contains(QLatin1String("Year")) ||
               n.contains(QLatin1String("Month")) ||
               n.contains(QLatin1String("Week")) ||
               n.contains(QLatin1String("Days")) ||
               n == QLatin1String("SysHC_NTPClient"); }},
    {QT_TRANSLATE_NOOP("QObject", "诊断"), "ext_sys", [](const QString& n) {
        return n.endsWith(QLatin1String("Diagnose")) ||
               n.endsWith(QLatin1String("ModuleInfo")) ||
               n == QLatin1String("DiagnosticMessage") ||
               n == QLatin1String("GET_CPU_IOMODULE_DIAGNOSE") ||
               n.contains(QLatin1String("Persistent")) ||
               n == QLatin1String("SysHC_Appbackup") ||
               n == QLatin1String("SysHC_SaveAllRetains"); }},
    {QT_TRANSLATE_NOOP("QObject", "系统"), "ext_sys", [](const QString& n) {
        return n.startsWith(QLatin1String("SysHC")) ||
               n.startsWith(QLatin1String("Get")); }},
    {QT_TRANSLATE_NOOP("QObject", "PID控制"), "ext_pid", [](const QString& n) {
        return n.startsWith(QLatin1String("PID")) ||
               n == QLatin1String("PD"); }},
    {QT_TRANSLATE_NOOP("QObject", "过程控制"), "ext_process", [](const QString& n) {
        return n == QLatin1String("DERIVATIVE") ||
               n == QLatin1String("INTEGRAL") || n == QLatin1String("RAMP") ||
               n == QLatin1String("SEMA"); }},
    {QT_TRANSLATE_NOOP("QObject", "滤波"), "ext_filter", [](const QString& n) {
        return n.endsWith(QLatin1String("Filter")); }},
    {QT_TRANSLATE_NOOP("QObject", "模拟监视"), "ext_alarm", [](const QString& n) {
        return n == QLatin1String("HYSTERESIS") ||
               n == QLatin1String("LIMITALARM"); }},
    {QT_TRANSLATE_NOOP("QObject", "模拟波形"), "ext_pulse", [](const QString& n) {
        return n == QLatin1String("BLINK") || n == QLatin1String("GEN") ||
               n == QLatin1String("FREQ_MEAS"); }},
    {QT_TRANSLATE_NOOP("QObject", "表格和区间"), "ext_table", [](const QString& n) {
        return n.endsWith(QLatin1String("_TAB")) ||
               n.startsWith(QLatin1String("Rec")); }},
    {QT_TRANSLATE_NOOP("QObject", "文件操作"), "ext_file", [](const QString& n) {
        return n.startsWith(QLatin1String("File")) ||
               n.startsWith(QLatin1String("Dir")); }},
    {QT_TRANSLATE_NOOP("QObject", "格雷码转换"), "ext_gray", [](const QString& n) {
        return n.contains(QLatin1String("GRAY")); }},
    {QT_TRANSLATE_NOOP("QObject", "位逻辑运算"), "bit", [](const QString& n) {
        return n == QLatin1String("Up") || n == QLatin1String("Down") ||
               n == QLatin1String("PLS") || n == QLatin1String("PLF") ||
               n == QLatin1String("ALT") || n == QLatin1String("BOUT") ||
               n == QLatin1String("BSET") || n == QLatin1String("BRST") ||
               n == QLatin1String("EXTRACT") || n == QLatin1String("PUTBIT") ||
               n == QLatin1String("PACK") || n == QLatin1String("UNPACK") ||
               n.startsWith(QLatin1String("BIT_AS_")) ||
               n.startsWith(QLatin1String("BYTE_AS_")) ||
               n.startsWith(QLatin1String("WORD_AS_")) ||
               n.startsWith(QLatin1String("DWORD_AS_")) ||
               n == QLatin1String("AryAnd") || n == QLatin1String("AryOr") ||
               n == QLatin1String("AryXor") || n == QLatin1String("AryOrN"); }},
    {QT_TRANSLATE_NOOP("QObject", "选择"), "data", [](const QString& n) {
        return n == QLatin1String("SEL") || n == QLatin1String("MUX") ||
               n == QLatin1String("MIN") || n == QLatin1String("MAX") ||
               n == QLatin1String("LIMIT") ||
               n == QLatin1String("AryMax") || n == QLatin1String("AryMin") ||
               n == QLatin1String("ArySearch") ||
               n == QLatin1String("ArySearch2"); }},
    {QT_TRANSLATE_NOOP("QObject", "比较器"), "compare", [](const QString& n) {
        return n == QLatin1String("ZoneCmp") ||
               n == QLatin1String("TableCmp") ||
               n.startsWith(QLatin1String("AryCmp")); }},
    {QT_TRANSLATE_NOOP("QObject", "字符串"), "ext_str", [](const QString& n) {
        return n.startsWith(QLatin1String("Str")) ||
               n.startsWith(QLatin1String("TO")) ||
               n == QLatin1String("Trim") || n == QLatin1String("GetChar") ||
               n == QLatin1String("SplitStr") || n == QLatin1String("JoinStr") ||
               n == QLatin1String("ClearString"); }},
    {QT_TRANSLATE_NOOP("QObject", "数据移位"), "shift", [](const QString& n) {
        return n.startsWith(QLatin1String("ROL_")) ||
               n.startsWith(QLatin1String("ROR_")) ||
               n.startsWith(QLatin1String("SHL_")) ||
               n.startsWith(QLatin1String("SHR_")) ||
               n == QLatin1String("RCR") || n == QLatin1String("RCL") ||
               n == QLatin1String("ArySHL") || n == QLatin1String("ArySHR"); }},
    {QT_TRANSLATE_NOOP("QObject", "数据处理"), "data", [](const QString& n) {
        return n == QLatin1String("SWAP16") || n == QLatin1String("SWAP32") ||
               n == QLatin1String("XCH"); }},
    {QT_TRANSLATE_NOOP("QObject", "数学函数"), "math", [](const QString& n) {
        return n.contains(QLatin1String("LREAL")) ||
               n.startsWith(QLatin1String("EXPT")) ||
               n.startsWith(QLatin1String("ATAN2")) ||
               n.startsWith(QLatin1String("LOG")) ||
               n.startsWith(QLatin1String("MOD_")); }},
};

// ---- 汇川目录里以"函数"形态提供、本工程实现为**编译器内建**（stengine
// StParser/StBuiltinCallFormals 名单）的指令 ----
// 它们不是 POU：LD 的 ST_CALL 盒在装载期 ExpandStCalls 按 POU 名展开，内建名
// 查不到会报"未定义的 POU"，所以这条路由**不产盒** —— 走 st: 片段插入 ST 调用
// 文本（位置实参，ST/IL 页可用；形参占位与 StBuiltinCallFormals 一致）。
// 条目名用汇川拼写（大小写不敏感，编译器按 IEquals 认）。
struct BfnItem { const char* name; const char* group; const char* desc; const char* code; };
const BfnItem kBfnSnippets[] = {
    // ---- 字符串 ----
    {"CONCAT", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "字符串连接"), "OUT := CONCAT(IN1, IN2);"},
    {"DELETE", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "字符串删除"), "OUT := DELETE(IN, L, P);"},
    {"FIND", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "字符串查找"), "i := FIND(IN1, IN2);"},
    {"INSERT", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "字符串插入"), "OUT := INSERT(IN1, IN2, P);"},
    {"REPLACE", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "字符串替换"), "OUT := REPLACE(IN1, IN2, L, P);"},
    {"LEFT", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "从左边取字符串"), "OUT := LEFT(IN, L);"},
    {"LEN", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "获取字符串长度"), "i := LEN(IN);"},
    {"MID", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "从中间取字符串"), "OUT := MID(IN, L, P);"},
    {"RIGHT", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "从右边取字符串"), "OUT := RIGHT(IN, L);"},
    {"StringSum", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "计算字符串的和值"), "i := StringSum(IN);"},
    {"AddDelimiter", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "实数带分隔符的字符串写入"), "OUT := AddDelimiter(IN);"},
    {"AddDelimiter_LR", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "长实数带分隔符的字符串写入"), "OUT := AddDelimiter_LR(IN);"},
    {"SubDelimiter", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "实数字符串读取分隔符删除"), "r := SubDelimiter(IN);"},
    {"SubDelimiter_LR", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "长实数字符串读取分隔符删除"), "r := SubDelimiter_LR(IN);"},
    {"GetByteLen", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "字符串·获取字节数"), "i := GetByteLen(IN);"},
    {"TrimL", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "字符串·左侧调整"), "OUT := TrimL(IN);"},
    {"TrimR", QT_TRANSLATE_NOOP("QObject", "字符串"), QT_TRANSLATE_NOOP("QObject", "字符串·右侧调整"), "OUT := TrimR(IN);"},
    // ---- 数据处理 ----
    {"BMOV", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "数据成批传送"), "BMOV(D, S, N);"},
    {"FMOV", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "数据一对多传送"), "FMOV(D, S, N);"},
    {"WTOB", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "字节单位的数据分离"), "WTOB(D, S, N);"},
    {"BTOW", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "字节单位的数据结合"), "BTOW(D, S, N);"},
    {"SWAP", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "高低字节交换（16/32 位随类型）"), "OUT := SWAP(IN);"},
    {"BON", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "ON位判断"), "b := BON(IN, N) <> 0;"},
    {"SUM", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "ON位总数"), "i := SUM(IN);"},
    {"Rand", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "生成随机数"), "i := Rand(N);"},
    {"CheckReal", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "实数检查（异常位宽）"), "i := CheckReal(IN);"},
    {"AryAddV", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "数组元素加法"), "AryAddV(D, S1, S2, N);"},
    {"ArySubV", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "数组元素减法"), "ArySubV(D, S1, S2, N);"},
    {"AryMean", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "数组元素的平均值计算"), "r := AryMean(S, N);"},
    {"BITS_AS_REAL", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "位模式复制·双字复制到实数"), "r := BITS_AS_REAL(IN);"},
    {"REAL_AS_BITS", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "位模式复制·实数复制到双字"), "d := REAL_AS_BITS(IN);"},
    {"BITS_AS_LREAL", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "位模式复制·长字复制到长实数"), "lr := BITS_AS_LREAL(IN);"},
    {"LREAL_AS_BITS", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "位模式复制·长实数复制到长字"), "lw := LREAL_AS_BITS(IN);"},
    {"CopyLwordToLreal", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "位模式复制·长字复制到长实数"), "lr := CopyLwordToLreal(IN);"},
    {"CopyNumToLreal", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "位模式复制·长整型整数复制到长实数"), "lr := CopyNumToLreal(IN);"},
    {"CopyLrealToLword", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "位模式复制·长实数复制到长字"), "lw := CopyLrealToLword(IN);"},
    {"CopyLrealToNum", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "位模式复制·长实数复制到长整型整数"), "li := CopyLrealToNum(IN);"},
    {"Byte_To_HexString", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "BYTE类型转16进制形式字符串"), "OUT := Byte_To_HexString(IN);"},
    {"Word_To_HexString", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "WORD类型转16进制形式字符串"), "OUT := Word_To_HexString(IN);"},
    {"Dword_To_HexString", QT_TRANSLATE_NOOP("QObject", "数据处理"), QT_TRANSLATE_NOOP("QObject", "DWORD类型转16进制形式字符串"), "OUT := Dword_To_HexString(IN);"},
    // ---- 数学函数 ----
    {"RAD", QT_TRANSLATE_NOOP("QObject", "数学函数"), QT_TRANSLATE_NOOP("QObject", "角度转换为弧度"), "r := RAD(IN);"},
    {"DEG", QT_TRANSLATE_NOOP("QObject", "数学函数"), QT_TRANSLATE_NOOP("QObject", "弧度转换为角度"), "r := DEG(IN);"},
    // ---- 数据转换 ----
    {"TRUNCATE", QT_TRANSLATE_NOOP("QObject", "数据转换"), QT_TRANSLATE_NOOP("QObject", "浮点数据截尾取整"), "i := TRUNCATE(IN);"},
    {"NumToHexString", QT_TRANSLATE_NOOP("QObject", "数据转换"), QT_TRANSLATE_NOOP("QObject", "固定长度16进制字符串转换"), "OUT := NumToHexString(IN);"},
    {"HexStringToNum", QT_TRANSLATE_NOOP("QObject", "数据转换"), QT_TRANSLATE_NOOP("QObject", "将16进制字符串格式转换为整数"), "i := HexStringToNum(IN);"},
    // ---- BCD码转换 ----
    {"BCD_TO_BYTE", QT_TRANSLATE_NOOP("QObject", "BCD码转换"), QT_TRANSLATE_NOOP("QObject", "BCD码转字节类型"), "by := BCD_TO_BYTE(IN);"},
    {"BCD_TO_INT", QT_TRANSLATE_NOOP("QObject", "BCD码转换"), QT_TRANSLATE_NOOP("QObject", "BCD码转有符号整数类型"), "i := BCD_TO_INT(IN);"},
    {"BCD_TO_WORD", QT_TRANSLATE_NOOP("QObject", "BCD码转换"), QT_TRANSLATE_NOOP("QObject", "BCD码转字类型"), "w := BCD_TO_WORD(IN);"},
    {"BCD_TO_DWORD", QT_TRANSLATE_NOOP("QObject", "BCD码转换"), QT_TRANSLATE_NOOP("QObject", "BCD码转双字类型"), "dw := BCD_TO_DWORD(IN);"},
    {"BYTE_TO_BCD", QT_TRANSLATE_NOOP("QObject", "BCD码转换"), QT_TRANSLATE_NOOP("QObject", "字节类型转BCD码"), "w := BYTE_TO_BCD(IN);"},
    {"INT_TO_BCD", QT_TRANSLATE_NOOP("QObject", "BCD码转换"), QT_TRANSLATE_NOOP("QObject", "有符号整数类型转BCD码"), "w := INT_TO_BCD(IN);"},
    {"WORD_TO_BCD", QT_TRANSLATE_NOOP("QObject", "BCD码转换"), QT_TRANSLATE_NOOP("QObject", "字类型转BCD码"), "dw := WORD_TO_BCD(IN);"},
    {"DWORD_TO_BCD", QT_TRANSLATE_NOOP("QObject", "BCD码转换"), QT_TRANSLATE_NOOP("QObject", "双字类型转BCD码"), "dw := DWORD_TO_BCD(IN);"},
    // ---- 日期和时间（时间算术；SUB_DT_DT 尚未实现，不列）----
    {"ADD_TOD_TIME", QT_TRANSLATE_NOOP("QObject", "日期和时间"), QT_TRANSLATE_NOOP("QObject", "时刻和时间的加法"), "t := ADD_TOD_TIME(IN1, IN2);"},
    {"ADD_DT_TIME", QT_TRANSLATE_NOOP("QObject", "日期和时间"), QT_TRANSLATE_NOOP("QObject", "日期时刻和时间的加法"), "t := ADD_DT_TIME(IN1, IN2);"},
    {"SUB_TOD_TIME", QT_TRANSLATE_NOOP("QObject", "日期和时间"), QT_TRANSLATE_NOOP("QObject", "时刻和时间的减法"), "t := SUB_TOD_TIME(IN1, IN2);"},
    {"SUB_TOD_TOD", QT_TRANSLATE_NOOP("QObject", "日期和时间"), QT_TRANSLATE_NOOP("QObject", "时刻减法"), "t := SUB_TOD_TOD(IN1, IN2);"},
    {"SUB_DATE_DATE", QT_TRANSLATE_NOOP("QObject", "日期和时间"), QT_TRANSLATE_NOOP("QObject", "日期减法"), "t := SUB_DATE_DATE(IN1, IN2);"},
    {"MULTIME", QT_TRANSLATE_NOOP("QObject", "日期和时间"), QT_TRANSLATE_NOOP("QObject", "时间乘法"), "t := MULTIME(IN1, IN2);"},
    {"DIVTIME", QT_TRANSLATE_NOOP("QObject", "日期和时间"), QT_TRANSLATE_NOOP("QObject", "时间除法"), "t := DIVTIME(IN1, IN2);"},
};

} // namespace

QString ToolboxWidget::StSnippet(const QString& name)
{
    for (const auto& s : kStSnippets)
        if (QLatin1String(s.name) == name)
            return QString::fromUtf8(s.code);
    for (const auto& f : kBfnSnippets)   // 基本指令·内建函数（汇川名）
        if (QLatin1String(f.name) == name)
            return QString::fromUtf8(f.code);
    return QString();
}

ToolboxWidget::ToolboxWidget(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->setSpacing(4);

    m_search = new QLineEdit(this);
    m_search->setPlaceholderText(tr("搜索…"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(AppIcons::Get(QStringLiteral("search")),
                        QLineEdit::LeadingPosition);
    lay->addWidget(m_search);

    // 插入运算框 EN/ENO 选择（CODESYS 式）：勾选后，带 EN/ENO 引脚的*方块*
    // 插入为"无 EN/ENO 版本"（CODESYS 把 EN/ENO 当作方块的修饰符，任何方块都能去掉）。
    // 例外只有"触发源就是梯级能流本身"的几类：去掉引脚等于删掉它们的输入信号。
    auto* noEn = new QCheckBox(tr("插入运算框不带 EN/ENO"), this);
    noEn->setToolTip(tr("勾选后插入的比较/数学/传送/区间/复位/RS/查表 运算框不带 EN/ENO 引脚\n"
                        "（能量线穿过框缘，CODESYS 式）；\n"
                        "定时器/计数器/移位寄存器/伺服/FB 调用不受影响（插入时会提示）"));
    noEn->setChecked(EditorServices::IsInsertWithoutEn());
    connect(noEn, &QCheckBox::toggled, this, [](bool on) {
        EditorServices::SetInsertWithoutEn(on);
    });
    lay->addWidget(noEn);

    m_tree = new ToolboxTree(this);
    // 拖到梯形图画布插入（CODESYS 式）；树内不移动、不重排
    m_tree->setDragEnabled(true);
    m_tree->setDragDropMode(QAbstractItemView::DragOnly);
    m_tree->setColumnCount(2);
    m_tree->setHeaderHidden(true);
    m_tree->setRootIsDecorated(true);
    m_tree->setUniformRowHeights(true);
    m_tree->setFrameShape(QFrame::NoFrame);
    m_tree->setColumnWidth(0, 150);
    lay->addWidget(m_tree, 1);

    buildTree();

    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* it, int) {
        if (it == nullptr) return;
        const QString id = it->data(0, RoleId).toString();
        if (!id.isEmpty()) emit insertRequested(id);
    });
    connect(m_search, &QLineEdit::textChanged, this, &ToolboxWidget::applyFilter);
}

void ToolboxWidget::buildTree()
{
    m_tree->clear();

    // 注：原先这里有一个"收藏夹"分组（星形图标），但全仓库没有任何代码往里加过
    // 东西：唯一子节点是一行 Qt::NoItemFlags 的提示叶，双击不可能发
    // insertRequested，也没有右键/拖拽/持久化。它还是默认折叠的，于是每个用户
    // 都会在工具箱顶上看到一个永远点不出结果的节点；展开后显示的那句
    // "（双击基本指令条目插入当前编辑器）"描述的还是"基本指令"分组，和收藏夹
    // 无关。按本文件下方"自定义…"分组同一条判据处理：功能不存在就不展示入口。

    auto* basic = new QTreeWidgetItem(m_tree, {tr("基本指令")});
    basic->setIcon(0, AppIcons::Get(QStringLiteral("basic")));
    basic->setFirstColumnSpanned(true);
    basic->setData(0, RoleDefaultExpand, true);
    basic->setData(0, RoleLangTag, QStringLiteral("basic"));

    auto addGroup = [this](QTreeWidgetItem* parent, const QString& title,
                           const char* iconKey, bool defaultExpand = false) {
        auto* g = new QTreeWidgetItem(parent, {title});
        g->setIcon(0, AppIcons::Get(QLatin1String(iconKey)));
        g->setFirstColumnSpanned(true);
        g->setData(0, RoleDefaultExpand, defaultExpand);
        return g;
    };
    auto addLd = [](QTreeWidgetItem* parent, const LdItem& it) {
        auto* leaf = new QTreeWidgetItem(
            parent, {QObject::tr(it.name), QObject::tr(it.desc)});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(it.icon)));
        leaf->setData(0, RoleId, QStringLiteral("ld:%1").arg(it.mnu, 2, 16, QChar('0')));
        leaf->setToolTip(0, QObject::tr("梯形图（LD）· %1").arg(QObject::tr(it.desc)));
        return leaf;
    };

    // ---- 基本指令：分组名与顺序对齐汇川 AutoShop 工具箱 ----
    auto* rung = addGroup(basic, tr("梯形图元素"), "ld_rung", true);
    rung->setData(0, RoleLangTag, QStringLiteral("ld"));
    for (const auto& it : kLdRung) addLd(rung, it);
    auto* bit = addGroup(basic, tr("位逻辑运算"), "bit");
    for (const auto& it : kLdBit) addLd(bit, it);
    auto* word = addGroup(basic, tr("字逻辑运算"), "word");
    for (const auto& it : kLdWord) addLd(word, it);
    auto* sel = addGroup(basic, tr("选择"), "data");
    auto* timer = addGroup(basic, tr("定时器"), "timer");
    for (const auto& it : kLdTimer) addLd(timer, it);
    auto* counter = addGroup(basic, tr("计数器"), "counter");
    for (const auto& it : kLdCounter) addLd(counter, it);
    auto* cmp = addGroup(basic, tr("比较器"), "compare");
    for (const auto& it : kLdCompare) addLd(cmp, it);
    auto* math = addGroup(basic, tr("数学函数"), "math");
    for (const auto& it : kLdMath) addLd(math, it);
    auto* data = addGroup(basic, tr("数据处理"), "data");
    for (const auto& it : kLdData) addLd(data, it);
    auto* conv = addGroup(basic, tr("数据转换"), "data");
    for (const auto& it : kLdConv) addLd(conv, it);
    auto* shift = addGroup(basic, tr("数据移位"), "shift");
    for (const auto& it : kLdShift) addLd(shift, it);
    addGroup(basic, tr("日期和时间"), "ext_clock");
    addGroup(basic, tr("字符串"), "ext_str");
    addGroup(basic, tr("诊断"), "ext_sys");
    addGroup(basic, tr("队列"), "ext_stack");
    addGroup(basic, tr("BCD码转换"), "data");
    addGroup(basic, tr("格雷码转换"), "ext_gray");
    addGroup(basic, tr("模拟监视"), "ext_alarm");
    addGroup(basic, tr("模拟波形"), "ext_pulse");
    addGroup(basic, tr("表格和区间"), "ext_table");
    addGroup(basic, tr("文件操作"), "ext_file");
    addGroup(basic, tr("滤波"), "ext_filter");
    addGroup(basic, tr("PID控制"), "ext_pid");
    auto* proc = addGroup(basic, tr("过程控制"), "ext_process");
    addGroup(basic, tr("系统"), "ext_sys");

    // ---- SFC elements (CODESYS' SFCToolBoxItem family: dragged into the sequential function chart) ----
    // Only the three that really land are listed: on a transition = splice into the chain; on a step =
    // insert below it or add a branch leg; blank space = start an isolated step. Jump is NOT an entry
    // -- a jump is a mark on a transition, and without a target step it is an empty transition that
    // cannot compile; an entry that never lands is worse than no entry (tick "jump" in the transition
    // dialog instead).
    auto* sfc = addGroup(basic, tr("SFC 元素"), "basic");
    sfc->setData(0, RoleLangTag, QStringLiteral("sfc"));
    const auto addSfc = [this](QTreeWidgetItem* parent, const QString& name,
                               const QString& role, const QString& tip) {
        auto* leaf = new QTreeWidgetItem(parent, {name});
        leaf->setIcon(0, AppIcons::Get(QStringLiteral("basic")));
        leaf->setData(0, RoleId, role);
        leaf->setToolTip(0, tip);
        return leaf;
    };
    addSfc(sfc, tr("步"), QStringLiteral("sfc:step"),
           tr("顺序功能图（SFC）· 步\n拖到转换上 = 接进这条链；拖到步上 = 插在它下面；"
              "拖到空白 = 在该点放一枚孤立步。双击则落在画布中央。"));
    addSfc(sfc, tr("宏步（含子图）"), QStringLiteral("sfc:macro"),
           tr("顺序功能图（SFC）· 宏步\n落点规则与「步」相同，插入后立刻打开该步的属性框"
              "画子图（宏步没有子图就是编不过的半成品）。"));
    addSfc(sfc, tr("转换（分支腿）"), QStringLiteral("sfc:trans"),
           tr("顺序功能图（SFC）· 给落点那枚步再引一条分支腿（选择分支）。"
              "两条步之间必然已有转换，所以「再插一条」就是加分支；"
              "汇流排由画布自动补。落点没有可分支的步则不动作。"));

    // 标题 → 组节点：kLd* 表预建的组直接复用（同名即同组），其余按需新建。
    // kBasicPouGroups / kBfnSnippets 的组名必须与上面的 tr(...) 完全一致。
    auto groupByTitle = [&](const char* title, const char* icon) -> QTreeWidgetItem* {
        const QString t = QObject::tr(title);
        for (int i = 0; i < basic->childCount(); ++i)
            if (basic->child(i)->text(0) == t)
                return basic->child(i);
        return addGroup(basic, t, icon);
    };
    auto groupFor = [&](const ExtGroupRule& r) -> QTreeWidgetItem* {
        return groupByTitle(r.title, r.icon);
    };
    QSet<QString> placed;   // 静态目录已列过的 POU 名，库循环里跳过防重复

    // ---- 标准库中无专属梯形图元件的条目（insertCmd=0 → 以 ST 调用盒落地）----
    // 数学函数（ABS/SQRT/SIN/CEIL…）并入"数学函数"组，选择（SEL/MIN/MAX/LIMIT/
    // MUX）进"选择"组，过程控制（PID/INTEGRAL/SEMA…标准 FB）进"过程控制"组；
    // RTC 例外 —— 跳过它让下面的规则表归进"定时器"（对齐汇川目录）。
    // 有专属元件的条目（TON/CTU/RS/ADD…insertCmd!=0）已在上面各组，跳过防重复；
    // 登记进 placed，两库统一归组时同名条目不再重复挂树。
    for (const auto& e : StandardLibraryCatalog()) {
        if (e.insertCmd != 0) continue;
        if (e.name == QLatin1String("RTC")) continue;   // 归"定时器"组
        QTreeWidgetItem* g = nullptr;
        if (e.group == QLatin1String("Mathematical Function")) {
            g = math;
        } else if (e.group == QLatin1String("Miscellaneous")) {
            g = sel;
        } else if (e.group == QLatin1String("Process Control")) {
            g = proc;
        }
        if (g == nullptr) continue;   // 未知分组不猜，留给输入助手
        placed.insert(e.name);
        auto* leaf = new QTreeWidgetItem(
            g, {e.name, e.isFunctionBlock ? tr("功能块") : tr("函数")});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(
            e.isFunctionBlock ? "pou_fb" : "pou_fun")));
        leaf->setData(0, RoleId, QStringLiteral("pou:") + e.name);
        leaf->setToolTip(0,
            QObject::tr("标准库 %1 · %2\n双击：LD 页插入调用盒，ST/IL 页插入调用文本")
                .arg(e.isFunctionBlock ? tr("功能块") : tr("函数"), e.doc));
    }

    // ---- 编译器内建函数（kBfnSnippets，st: 片段路由）按汇川组挂树 ----
    // 内建名不是 POU：LD 的 ST_CALL 盒在装载期由 ExpandStCalls 按 POU 名展开，
    // 内建名查不到会报"未定义的 POU"，所以这些条目不产盒 —— 双击在 ST/IL 页签
    // 插入调用文本（LD 页可把同一文本写进执行块的 ST 区，路由见 EditorWindow）。
    for (const auto& f : kBfnSnippets) {
        QTreeWidgetItem* g = groupByTitle(f.group, "data");
        auto* leaf = new QTreeWidgetItem(g, {QObject::tr(f.name), QObject::tr(f.desc)});
        leaf->setIcon(0, AppIcons::Get(QStringLiteral("pou_fun")));
        leaf->setData(0, RoleId, QStringLiteral("st:") + QString::fromUtf8(f.name));
        leaf->setToolTip(0,
            QObject::tr("标准内建函数 · %1\n双击：ST/IL 页插入调用文本（LD 页可写入执行块的 ST 区）")
                .arg(QObject::tr(f.desc)));
    }

    // ---- 两个内置库（标准 + 扩展）统一按汇川基本目录归组 ----
    // 命中 kBasicPouGroups → 基本指令对应组（pou: 路由，LD 页可插调用盒）；
    // 未命中 → 记入 extLeft，由"扩展指令"兜底分组展示。
    const auto& stdLib = ladderapp::IecStandardLibrary();
    const auto& extLib = ladderapp::IecExtensionLibrary();
    QList<QString> extLeft;
    for (const auto* lib : { &stdLib, &extLib }) {
        for (const auto& p : *lib) {
            const QString n = QString::fromStdString(p.name);
            if (n.startsWith(QStringLiteral("__"))) continue;  // 库私有助手不进树
            // 已有专属 LD 元件的基础款跳过，防与上面各组重复。
            // **CTUD 不在其中**：LD 原生计数组只有 CTU/CTD/CTC（CTC 是"到设定值
            // 回 0"的循环计数，不是双向加减计数器），所以库里那个 IEC 标准的
            // CTUD 没有原生替代品。以前跟着 CTU/CTD 一起跳过，结果是"库里有实现、
            // 工具箱里选不到" —— 用户只能靠手打 ST 或输入助手绕。
            if (n == QLatin1String("TON") || n == QLatin1String("TOF") ||
                n == QLatin1String("CTU") || n == QLatin1String("CTD") ||
                n == QLatin1String("MOVE"))
                continue;
            if (placed.contains(n)) continue;
            QTreeWidgetItem* g = nullptr;
            for (const auto& r : kBasicPouGroups)
                if (r.match(n)) { g = groupFor(r); break; }
            if (g == nullptr) { extLeft.append(n); continue; }
            placed.insert(n);
            const bool fb = (p.kind == ladderapp::PouKind::FunctionBlock);
            const QString doc = LeadingCommentToDoc(QString::fromStdString(p.text));
            auto* leaf = new QTreeWidgetItem(g, {n, fb ? tr("功能块") : tr("函数")});
            leaf->setIcon(0, AppIcons::Get(QLatin1String(fb ? "pou_fb" : "pou_fun")));
            leaf->setData(0, RoleId, QStringLiteral("pou:") + n);
            leaf->setToolTip(0,
                QObject::tr("内置库 %1 · %2\n双击：LD 页插入调用盒，ST/IL 页插入调用文本")
                    .arg(fb ? tr("功能块") : tr("函数"), doc.isEmpty() ? n : doc));
        }
    }
    // 规则表没兜住的空组不展示（组名对不上匹配时就地消失，别留空壳）
    for (int i = basic->childCount() - 1; i >= 0; --i)
        if (basic->child(i)->childCount() == 0)
            delete basic->takeChild(i);

    // FBD 图：功能块 + 节点（FbdScene::InsertAt）
    auto* fbd = new QTreeWidgetItem(m_tree, {tr("FBD 图")});
    fbd->setIcon(0, AppIcons::Get(QStringLiteral("fbd")));
    fbd->setFirstColumnSpanned(true);
    fbd->setData(0, RoleDefaultExpand, false);
    fbd->setData(0, RoleLangTag, QStringLiteral("fbd"));
    for (const auto& b : kFbdBlocks) {
        auto* leaf = new QTreeWidgetItem(fbd, {QObject::tr(b.name), QStringLiteral("FBD")});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(b.icon)));
        leaf->setData(0, RoleId, QStringLiteral("fbd:%1").arg(QString::fromLatin1(b.type)));
        leaf->setToolTip(0, QObject::tr("功能块图（FBD）· %1")
                                .arg(QString::fromLatin1(b.type)));
    }
    for (const auto& b : kFbdNodes) {
        auto* leaf = new QTreeWidgetItem(fbd, {QObject::tr(b.name), QStringLiteral("FBD")});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(b.icon)));
        leaf->setData(0, RoleId, QStringLiteral("fbd:%1").arg(QString::fromLatin1(b.type)));
        leaf->setToolTip(0, QObject::tr("功能块图（FBD）节点"));
    }

    // CFC 图：元件族（CfcEditor::InsertAtViewCenter 落点 = 当前 CFC 页视图中心）。
    // 与 FBD 组并列常驻 —— 与 FBD/ST 组同一取舍（不随当前页签显隐，免得工具箱闪烁）。
    auto* cfc = new QTreeWidgetItem(m_tree, {tr("CFC 图")});
    cfc->setIcon(0, AppIcons::Get(QStringLiteral("cfc")));
    cfc->setFirstColumnSpanned(true);
    cfc->setData(0, RoleDefaultExpand, false);
    cfc->setData(0, RoleLangTag, QStringLiteral("cfc"));
    // 鼠标工具三项置顶（对侧实机工具箱头三项也是它们）：指针 / 输入引脚 / 输出引脚。
    // 它们不落元件，只切换画布的"下一次点击"语义（见 CfcEditor::SetTool）。
    for (const auto& t : kCfcTools) {
        auto* leaf = new QTreeWidgetItem(cfc, {QObject::tr(t.name), QStringLiteral("工具")});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(t.icon)));
        leaf->setData(0, RoleId, QStringLiteral("cfc:%1").arg(QString::fromLatin1(t.id)));
        leaf->setToolTip(0, QObject::tr("CFC 工具 · %1").arg(QObject::tr(t.tip)));
    }
    for (const auto& c : kCfcItems) {
        auto* leaf = new QTreeWidgetItem(cfc, {QObject::tr(c.name), QStringLiteral("CFC")});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(c.icon)));
        leaf->setData(0, RoleId, QStringLiteral("cfc:%1").arg(QString::fromLatin1(c.id)));
        leaf->setToolTip(0, QObject::tr("连续功能图（CFC）· 插入当前页视图中心"));
    }

    // ST 片段（ST/IL 页光标处插入文本）
    auto* st = new QTreeWidgetItem(m_tree, {tr("ST 片段")});
    st->setIcon(0, AppIcons::Get(QStringLiteral("st")));
    st->setFirstColumnSpanned(true);
    st->setData(0, RoleDefaultExpand, false);
    st->setData(0, RoleLangTag, QStringLiteral("st"));
    for (const auto& s : kStSnippets) {
        auto* leaf = new QTreeWidgetItem(st, {QObject::tr(s.name), QStringLiteral("ST")});
        leaf->setIcon(0, AppIcons::Get(QStringLiteral("st")));
        leaf->setData(0, RoleId,
                      QStringLiteral("st:%1").arg(QString::fromLatin1(s.name)));
        leaf->setToolTip(0, QObject::tr("ST/IL 文本 · 插入光标处"));
    }

    auto* motion = new QTreeWidgetItem(m_tree, {tr("运动控制指令")});
    motion->setIcon(0, AppIcons::Get(QStringLiteral("motion")));
    motion->setFirstColumnSpanned(true);
    motion->setData(0, RoleDefaultExpand, false);
    for (const auto& it : kLdServo) addLd(motion, it);

    // 扩展指令：两个内置库里没被基本目录规则收编的 POU 兜底（基本指令组按汇川
    // 目录列全后，这里剩下的多是 IEC 标准边沿/双稳态 FB 与未归类项）。
    // 双击发 pou:<名>，由 EditorWindow::insertFromToolbox 落地：LD 页直插配置好
    // 的 ST_CALL 运算块（AddStCallFromInfo，与输入助手同一条路径），ST/IL 页插
    // 入调用文本。形参接口由 refreshStSupport 注入 EditorServices 目录。
    // 没有兜底条目时整个节点不出现 —— 空组不进树。
    if (!extLeft.isEmpty()) {
        constexpr std::size_t kN = sizeof(kExtGroups) / sizeof(kExtGroups[0]);
        auto* ext = new QTreeWidgetItem(m_tree, {tr("扩展指令")});
        ext->setIcon(0, AppIcons::Get(QStringLiteral("ext")));
        ext->setFirstColumnSpanned(true);
        ext->setData(0, RoleDefaultExpand, false);
        // 组节点按规则表先建好；末尾补两个兜底桶 —— 文件 I/O 与系统/诊断各自
        // 有专属图标（ext_file / ext_sys），不再挤在一个"其他"里共用一枚。
        std::vector<QTreeWidgetItem*> nodes;
        for (const auto& r : kExtGroups)
            nodes.push_back(addGroup(ext, QObject::tr(r.title), r.icon));
        nodes.push_back(addGroup(ext, tr("文件"), "ext_file"));
        nodes.push_back(addGroup(ext, tr("系统与诊断"), "ext_sys"));
        for (const QString& n : extLeft) {
            bool fb = false;
            for (const auto* lib : { &stdLib, &extLib })
                for (const auto& p : *lib)
                    if (QString::fromStdString(p.name) == n) {
                        fb = (p.kind == ladderapp::PouKind::FunctionBlock);
                        break;
                    }
            // 规则表全不命中时按名字面落兜底：File*/Dir* = 文件（kN），其余 =
            // 系统与诊断（kN+1）。nodes 的压栈顺序与之一一对应，别再倒过来。
            std::size_t gi = kN + 1;
            if (n.startsWith(QStringLiteral("File")) || n.startsWith(QStringLiteral("Dir")))
                gi = kN;
            for (std::size_t i = 0; i < kN; ++i)
                if (kExtGroups[i].match(n)) { gi = i; break; }
            auto* leaf = new QTreeWidgetItem(
                nodes[gi], {n, fb ? tr("功能块") : tr("函数")});
            leaf->setIcon(0, AppIcons::Get(QLatin1String(fb ? "pou_fb" : "pou_fun")));
            leaf->setData(0, RoleId, QStringLiteral("pou:") + n);
            leaf->setToolTip(0,
                QObject::tr("扩展库 %1 · %2\n双击：LD 页插入运算块，ST/IL 页插入调用文本")
                    .arg(fb ? tr("功能块") : tr("函数"), n));
        }
        std::fprintf(stderr, "[toolbox] 扩展指令兜底 %d 条 / %zu 组\n",
                     static_cast<int>(extLeft.size()), kN + 2);
    }

    // 注："自定义…"分组原先只挂一个"（预留）"提示叶 —— 功能不存在就不展示入口

    // 按存储的默认展开态恢复
    applyFilter(QString());
}

void ToolboxWidget::applyFilter(const QString& text)
{
    const QString needle = text.trimmed();
    const bool searching = !needle.isEmpty();

    // 递归过滤；返回该节点下是否仍有可见（匹配）条目
    std::function<bool(QTreeWidgetItem*)> filter = [&](QTreeWidgetItem* it) -> bool {
        if (it->childCount() == 0) {
            const QString id = it->data(0, RoleId).toString();
            if (id.isEmpty()) return true;  // 提示叶：始终显示
            const bool match =
                !searching || it->text(0).contains(needle, Qt::CaseInsensitive) ||
                it->text(1).contains(needle, Qt::CaseInsensitive);
            it->setHidden(searching && !match);
            return match;
        }
        bool any = false;
        for (int i = 0; i < it->childCount(); ++i)
            if (filter(it->child(i))) any = true;
        it->setHidden(searching && !any && it->parent() != nullptr);
        if (searching) {
            it->setExpanded(true);
        } else if (it->data(0, RoleDefaultExpand).isValid()) {
            it->setExpanded(it->data(0, RoleDefaultExpand).toBool());
        }
        return any;
    };
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i)
        filter(m_tree->topLevelItem(i));
    if (!searching && !m_activeLang.isEmpty())
        applyActiveLanguage();
}

void ToolboxWidget::SetActiveLanguage(const QString& lang)
{
    const QString norm = lang.trimmed().toLower();
    if (norm == m_activeLang) return;
    m_activeLang = norm;
    if (m_search != nullptr && !m_search->text().trimmed().isEmpty()) return;
    applyActiveLanguage();
}

void ToolboxWidget::applyActiveLanguage()
{
    if (m_tree == nullptr || m_activeLang.isEmpty()) return;
    const QString target = (m_activeLang == QLatin1String("il"))
                               ? QStringLiteral("st")
                               : m_activeLang;
    QTreeWidgetItem* focusItem = nullptr;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* top = m_tree->topLevelItem(i);
        const QString tag = top->data(0, RoleLangTag).toString();
        if (tag == QLatin1String("basic")) {
            const bool wantBasic = (target == QLatin1String("ld") ||
                                    target == QLatin1String("sfc"));
            top->setExpanded(wantBasic);
            for (int c = 0; c < top->childCount(); ++c) {
                QTreeWidgetItem* sub = top->child(c);
                const QString stag = sub->data(0, RoleLangTag).toString();
                if (target == QLatin1String("sfc")) {
                    const bool isSfc = (stag == QLatin1String("sfc"));
                    sub->setExpanded(isSfc);
                    if (isSfc) focusItem = sub;
                } else if (target == QLatin1String("ld")) {
                    const bool isLd = (stag == QLatin1String("ld"));
                    sub->setExpanded(isLd);
                    if (isLd) focusItem = sub;
                } else {
                    sub->setExpanded(false);
                }
            }
        } else if (!tag.isEmpty()) {
            const bool match = (tag == target);
            top->setExpanded(match);
            if (match) focusItem = top;
        } else {
            top->setExpanded(false);
        }
    }
    if (focusItem != nullptr)
        m_tree->scrollToItem(focusItem, QAbstractItemView::PositionAtTop);
}

void ToolboxWidget::RetuneIcons()
{
    if (m_tree == nullptr) return;
    const QString curFilter = m_search != nullptr ? m_search->text() : QString();
    m_tree->clear();
    buildTree();
    if (!curFilter.isEmpty()) applyFilter(curFilter);
    else if (!m_activeLang.isEmpty()) applyActiveLanguage();
}
