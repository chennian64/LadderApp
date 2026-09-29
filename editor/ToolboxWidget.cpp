#include "ToolboxWidget.h"

#include <QAction>
#include <QCheckBox>
#include <QLineEdit>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <functional>

#include "AppIcons.h"
#include "maincontrols.h"  // EditorServices（插入运算框 EN/ENO 选择）

namespace {

enum Role { RoleId = Qt::UserRole, RoleDefaultExpand = Qt::UserRole + 1 };

// 基本指令 · 梯形图元素/位逻辑/定时器/计数器/比较/数学/字逻辑/数据处理/数据移位
// icon：AppIcons 键
struct LdItem { const char* name; const char* desc; int mnu; const char* icon; };
const LdItem kLdRung[] = {
    {"网络", "插入新的梯级（网络）", 0x15, "rung"},
    {"注释", "插入梯级注释框", 0x20, "comment"},
    {"分支", "并接分支（先选中触点）", 0x106, "branch"},
    {"输入", "可扩展输入触点", 0x21, "input"},
    {"运算块", "插入带 EN/ENO 的 POU/FB 调用（ST_CALL）", 0x52, "block"},
    // 空运算块（CODESYS 的 "Insert Empty Box Operation"）：走输入助手选指令/POU/FB，
    // 落地为不带 EN/ENO 引脚的运算框（首行仅类型名，能量线穿过框缘）
    {"空运算块", "插入不带 EN/ENO 的运算块（空框）", 0x128, "block"},
    {"跳转", "供电时跳转到同名标签处（跳过的梯级本周期不执行）", 0x12e, "jump"},
    {"标签", "跳转目标标记（与 JMP 线圈同名配对）", 0x12f, "label"},
    {"返回", "供电时结束本次扫描（返回到 POU 调用位置）", 0x130, "ret"},
};
const LdItem kLdBit[] = {
    {"常开触点", "位逻辑 · 常开", 0x21, "contact_no"},
    {"常闭触点", "位逻辑 · 常闭", 0x47, "contact_nc"},
    {"上升沿触点", "位逻辑 · 上升沿触点", 0x92, "contact_edge_up"},
    {"下降沿触点", "位逻辑 · 下降沿触点", 0x93, "contact_edge_dn"},
    {"线圈", "输出线圈", 0x22, "coil"},
    {"取反线圈", "取反输出线圈", 0x48, "coil_neg"},
    {"置位线圈 (S)", "置位保持（S）", 0x49, "coil_s"},
    {"复位线圈 (R)", "复位（R）", 0x4a, "coil_r"},
    {"复位 RES", "复位定时器/计数器", 0x26, "res"},
    {"RS 触发器", "置位/复位触发器", 0x54, "rs"},
    {"上升沿检测", "单脉冲上升沿（OSR）", 0x27, "osr"},
    {"下降沿检测", "单脉冲下降沿（OSF）", 0x28, "osf"},
};
const LdItem kLdTimer[] = {
    {"TON 接通延时", "接通延时定时器", 0x23, "timer"},
    {"TOF 关断延时", "关断延时定时器", 0x24, "timer"},
    {"RTO 保持延时", "保持型接通延时定时器", 0x25, "timer"},
};
const LdItem kLdCounter[] = {
    {"CTU 加计数", "递增计数器", 0x29, "counter"},
    {"CTD 减计数", "递减计数器", 0x2a, "counter"},
    {"CTC 循环计数", "循环计数器", 0x2b, "counter"},
};
const LdItem kLdCompare[] = {
    {"EQU =", "比较相等", 0x35, "cmp_eq"},
    {"NEQ <>", "比较不等", 0x36, "cmp_ne"},
    {"GRT >", "大于", 0x37, "cmp_gt"},
    {"GEQ >=", "大于等于", 0x38, "cmp_ge"},
    {"LES <", "小于", 0x39, "cmp_lt"},
    {"LEQ <=", "小于等于", 0x3a, "cmp_le"},
    {"RANGE 区间", "区间判断（下限..上限）", 0x4b, "cmp_range"},
};
const LdItem kLdMath[] = {
    {"ADD 加", "加法", 0x2c, "math_add"},
    {"SUB 减", "减法", 0x2d, "math_sub"},
    {"MUL 乘", "乘法", 0x2e, "math_mul"},
    {"DIV 除", "除法", 0x2f, "math_div"},
    {"MOD 取模", "取模", 0x9d, "math_mod"},
    {"NEG 取负", "算术取负", 0x9c, "math_neg"},
    {"MOV 传送", "赋值传送", 0x30, "math_mov"},
};
const LdItem kLdWord[] = {
    {"AND 与", "按位与", 0x98, "gate_and"},
    {"OR 或", "按位或", 0x99, "gate_or"},
    {"XOR 异或", "按位异或", 0x9a, "gate_xor"},
    {"NOT 取反", "逻辑取反（0/1）", 0x9b, "gate_not"},
};
// 注：查表 LUT 之后的"折线 PWL / 掉电保持 PERSIST / 格式化字符串 / READ_ADC /
// SET_PWM / UART"曾在此列出，但 MainControl::ProcessMenu 无对应 case、也没有
// 编辑对话框（点击无反应，只有旧工程能载入）；且 IEC 61131-3 不要求这些梯形图
// 元件，故从工具箱移除。要重新提供需先补 ProcessMenu 分支 + 对话框 + 运行期语义。
const LdItem kLdData[] = {
    {"查表 LUT", "查找表", 0x3f, "data"},
};
const LdItem kLdShift[] = {
    {"SHL 左移", "位左移", 0x94, "shift"},
    {"SHR 右移", "位右移", 0x95, "shift"},
    {"ROL 循环左移", "循环左移", 0x96, "shift"},
    {"ROR 循环右移", "循环右移", 0x97, "shift"},
    {"移位寄存器", "移位寄存器", 0x3e, "shift"},
};
const LdItem kLdServo[] = {
    {"轴运动 MOVE", "轴运动（绝对/相对）", 0x4c, "motion"},
    {"轴回原 HOME", "轴回原点", 0x4d, "motion"},
    {"轴使能 ENABLE", "轴使能/去使能", 0x4e, "motion"},
    {"轴点动 JOG", "轴点动", 0x4f, "motion"},
    {"轴停止 STOP", "轴停止", 0x51, "motion"},
};

// FBD 图块（FbdBlockLibrary 同名类型 + var/const/out 节点）
struct FbdItem { const char* name; const char* type; const char* icon; };
const FbdItem kFbdBlocks[] = {
    {"AND 与", "AND", "gate_and"}, {"OR 或", "OR", "gate_or"},
    {"XOR 异或", "XOR", "gate_xor"}, {"NOT 非", "NOT", "gate_not"},
    {"ADD +", "+", "math_add"}, {"SUB -", "-", "math_sub"},
    {"MUL *", "*", "math_mul"}, {"DIV /", "/", "math_div"},
    {"MOD 取模", "MOD", "math_mod"}, {"MOVE 传送", "MOVE", "math_mov"},
    {"EQ =", "EQ", "cmp_eq"}, {"NE <>", "NE", "cmp_ne"},
    {"GT >", "GT", "cmp_gt"}, {"LT <", "LT", "cmp_lt"},
    {"GE >=", "GE", "cmp_ge"}, {"LE <=", "LE", "cmp_le"},
    {"TON 接通延时", "TON", "timer"}, {"TOF 关断延时", "TOF", "timer"},
    {"CTU 加计数", "CTU", "counter"}, {"CTD 减计数", "CTD", "counter"},
    {"R_TRIG 上升沿", "R_TRIG", "contact_edge_up"}, {"F_TRIG 下降沿", "F_TRIG", "contact_edge_dn"},
};
const FbdItem kFbdNodes[] = {
    {"变量节点", "var", "globals"}, {"常量节点", "const", "fbd_const"},
    {"输出节点", "out", "io_out"},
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
    {"注释",
     "(* 注释 *)"},
};

} // namespace

QString ToolboxWidget::StSnippet(const QString& name)
{
    for (const auto& s : kStSnippets)
        if (QLatin1String(s.name) == name)
            return QString::fromUtf8(s.code);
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

    // 插入运算框 EN/ENO 选择（CODESYS 式）：勾选后，比较/数学/传送指令
    // 插入为"无 EN/ENO 版本"；功能块（定时器/计数器/RS）恒带 EN/ENO
    auto* noEn = new QCheckBox(tr("插入运算框不带 EN/ENO"), this);
    noEn->setToolTip(tr("勾选后插入的比较/数学/传送运算框不带 EN/ENO 引脚\n"
                        "（能量线穿过框缘，CODESYS 式）；定时器/计数器/RS 不受影响"));
    noEn->setChecked(EditorServices::IsInsertWithoutEn());
    connect(noEn, &QCheckBox::toggled, this, [](bool on) {
        EditorServices::SetInsertWithoutEn(on);
    });
    lay->addWidget(noEn);

    m_tree = new QTreeWidget(this);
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

    auto* fav = new QTreeWidgetItem(m_tree, {tr("收藏夹")});
    fav->setIcon(0, AppIcons::Get(QStringLiteral("fav")));
    fav->setFirstColumnSpanned(true);
    auto* favTip = new QTreeWidgetItem(fav, {tr("（双击基本指令条目插入当前编辑器）")});
    favTip->setFlags(Qt::NoItemFlags);
    fav->setData(0, RoleDefaultExpand, false);

    auto* basic = new QTreeWidgetItem(m_tree, {tr("基本指令")});
    basic->setIcon(0, AppIcons::Get(QStringLiteral("basic")));
    basic->setFirstColumnSpanned(true);
    basic->setData(0, RoleDefaultExpand, true);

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
        leaf->setToolTip(0, QStringLiteral("梯形图（LD）· %1").arg(QObject::tr(it.desc)));
        return leaf;
    };

    auto* rung = addGroup(basic, tr("梯形图元素"), "ld_rung", true);
    for (const auto& it : kLdRung) addLd(rung, it);
    auto* bit = addGroup(basic, tr("位逻辑运算"), "bit");
    for (const auto& it : kLdBit) addLd(bit, it);
    auto* timer = addGroup(basic, tr("定时器"), "timer");
    for (const auto& it : kLdTimer) addLd(timer, it);
    auto* counter = addGroup(basic, tr("计数器"), "counter");
    for (const auto& it : kLdCounter) addLd(counter, it);
    auto* cmp = addGroup(basic, tr("比较"), "compare");
    for (const auto& it : kLdCompare) addLd(cmp, it);
    auto* math = addGroup(basic, tr("数学函数"), "math");
    for (const auto& it : kLdMath) addLd(math, it);
    auto* word = addGroup(basic, tr("字逻辑运算"), "word");
    for (const auto& it : kLdWord) addLd(word, it);
    auto* data = addGroup(basic, tr("数据处理"), "data");
    for (const auto& it : kLdData) addLd(data, it);
    auto* shift = addGroup(basic, tr("数据移位"), "shift");
    for (const auto& it : kLdShift) addLd(shift, it);

    // FBD 图：功能块 + 节点（FbdScene::InsertAt）
    auto* fbd = new QTreeWidgetItem(m_tree, {tr("FBD 图")});
    fbd->setIcon(0, AppIcons::Get(QStringLiteral("fbd")));
    fbd->setFirstColumnSpanned(true);
    fbd->setData(0, RoleDefaultExpand, false);
    for (const auto& b : kFbdBlocks) {
        auto* leaf = new QTreeWidgetItem(fbd, {QObject::tr(b.name), QStringLiteral("FBD")});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(b.icon)));
        leaf->setData(0, RoleId, QStringLiteral("fbd:%1").arg(QString::fromLatin1(b.type)));
        leaf->setToolTip(0, QStringLiteral("功能块图（FBD）· %1")
                                .arg(QString::fromLatin1(b.type)));
    }
    for (const auto& b : kFbdNodes) {
        auto* leaf = new QTreeWidgetItem(fbd, {QObject::tr(b.name), QStringLiteral("FBD")});
        leaf->setIcon(0, AppIcons::Get(QLatin1String(b.icon)));
        leaf->setData(0, RoleId, QStringLiteral("fbd:%1").arg(QString::fromLatin1(b.type)));
        leaf->setToolTip(0, QStringLiteral("功能块图（FBD）节点"));
    }

    // ST 片段（ST/IL 页光标处插入文本）
    auto* st = new QTreeWidgetItem(m_tree, {tr("ST 片段")});
    st->setIcon(0, AppIcons::Get(QStringLiteral("st")));
    st->setFirstColumnSpanned(true);
    st->setData(0, RoleDefaultExpand, false);
    for (const auto& s : kStSnippets) {
        auto* leaf = new QTreeWidgetItem(st, {QObject::tr(s.name), QStringLiteral("ST")});
        leaf->setIcon(0, AppIcons::Get(QStringLiteral("st")));
        leaf->setData(0, RoleId,
                      QStringLiteral("st:%1").arg(QString::fromLatin1(s.name)));
        leaf->setToolTip(0, QStringLiteral("ST/IL 文本 · 插入光标处"));
    }

    auto* motion = new QTreeWidgetItem(m_tree, {tr("运动控制指令")});
    motion->setIcon(0, AppIcons::Get(QStringLiteral("motion")));
    motion->setFirstColumnSpanned(true);
    motion->setData(0, RoleDefaultExpand, false);
    for (const auto& it : kLdServo) addLd(motion, it);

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
}
