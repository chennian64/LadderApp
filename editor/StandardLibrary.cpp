#include "StandardLibrary.h"

#include <initializer_list>

#include "maincontrols.h"   // StCallPouInfo / StCallParamInfo + MNU_* 命令码
#include "ladderapp/common/IecLib.hpp"     // FindLibraryPou：这条名字真能链接吗
#include "ladderapp/common/IecExtLib.hpp"  // 扩展库同一问题（与 FbdPouCallables 同口径）

namespace {

const char* const kVendor = "LadderApp";
const char* const kStdVer = "1.0.0";

QString Origin(const char* lib)
{
    return QStringLiteral("%1, %2 (%3 - %4)")
        .arg(QString::fromLatin1(lib), QString::fromLatin1(kStdVer),
             QString::fromLatin1(kVendor), QObject::tr("built in"));
}

// 静态目录里的条目有两种：有专属梯形图元件的（insertCmd != 0）和以 ST 调用盒
// 落地的（insertCmd == 0）。前者未必能作为 POU 调用 —— ADD/MOVE/CONV/RE/FE 只在
// 画布/产码里有实现，运行时没有同名 POU。只有内置库（标准/扩展/运动）里的同名
// 条目才是真能链接的（RS/SR/TON/TP…）。这个判据同时被 FBD 插入目录与 ST_CALL
// 对话框使用，写在目录源头一次，避免两处各判一套。
bool NameIsCompilablePou(const char* name)
{
    if(ladderapp::FindLibraryPou(name) != nullptr) return true;
    for(const auto& p : ladderapp::IecExtensionLibrary())
        if(p.name == name) return true;
    return false;
}

StCallPouInfo entry(const char* lib, const char* group, const char* name,
                    bool fb, int cmd, const QString& doc,
                    std::initializer_list<StCallParamInfo> params)
{
    StCallPouInfo e;
    e.library = QString::fromUtf8(lib);
    e.group = QString::fromUtf8(group);
    e.name = QString::fromLatin1(name);
    e.isFunctionBlock = fb;
    e.insertCmd = cmd;
    e.callable = (cmd == 0) || NameIsCompilablePou(name);
    e.doc = doc;
    e.version = Origin(lib);
    for(const StCallParamInfo& p : params) {
        e.params << p;
        if(p.dir == QLatin1String("VAR_INPUT")) e.inputs << p.name;
        else if(p.dir == QLatin1String("VAR_OUTPUT")) e.outputs << p.name;
        else e.inOuts << p.name;
    }
    return e;
}

// 便捷形参构造
StCallParamInfo In(const char* n, const char* t = "BOOL", const char* c = "")
{
    return StCallParamInfo{QString::fromLatin1(n), QString::fromLatin1(t),
                           QStringLiteral("VAR_INPUT"), QString::fromUtf8(c)};
}
StCallParamInfo Out(const char* n, const char* t = "BOOL", const char* c = "")
{
    return StCallParamInfo{QString::fromLatin1(n), QString::fromLatin1(t),
                           QStringLiteral("VAR_OUTPUT"), QString::fromUtf8(c)};
}
StCallParamInfo InOut(const char* n, const char* t = "BOOL", const char* c = "")
{
    return StCallParamInfo{QString::fromLatin1(n), QString::fromLatin1(t),
                           QStringLiteral("VAR_IN_OUT"), QString::fromUtf8(c)};
}

} // namespace

QString LeadingCommentToDoc(const QString& stSource)
{
    const QStringList lines = stSource.split(QLatin1Char('\n'));
    QString out;
    for(const QString& raw : lines) {
        const QString t = raw.trimmed();
        if(t.isEmpty()) { if(!out.isEmpty()) break; continue; }
        // 关键字行到此为止：PROGRAM/FUNCTION_BLOCK/VAR/END_*
        if(t.startsWith(QLatin1String("PROGRAM"), Qt::CaseInsensitive) ||
           t.startsWith(QLatin1String("FUNCTION"), Qt::CaseInsensitive) ||
           t.startsWith(QLatin1String("VAR"), Qt::CaseInsensitive) ||
           t.startsWith(QLatin1String("END_"), Qt::CaseInsensitive))
            break;
        QString c = t;
        if(c.startsWith(QStringLiteral("(*"))) c.remove(0, 2);
        if(c.endsWith(QStringLiteral("*)"))) c.chop(2);
        if(c.startsWith(QStringLiteral("//"))) c.remove(0, 2);
        c = c.trimmed();
        if(c.isEmpty()) continue;
        out += (out.isEmpty() ? QString() : QStringLiteral("\n")) + c;
    }
    return out;
}

QList<StCallPouInfo> StandardLibraryCatalog()
{
    const QString std = QObject::tr("Standard");
    QList<StCallPouInfo> c;

    // ---- 位逻辑 ----
    // SR / RS 的引脚名按 IEC 61131-3 第 3 版（SR: SET1/RESET，RS: SET/RESET1）。
    // 第 2 版拼法（S1/R、S/R1）由 StLink 的别名通道继续接受，但**目录里必须写
    // 库里真实声明的名字** —— 目录与实现不一致时，照目录插入会得到对不上的实参名
    //（历史上 RS 就出现过这个错位）。
    c << entry("Standard", "Bistable Function Blocks", "SR", true, 0,
               QObject::tr("双稳态功能块（置位优先）：SET1 置位 Q1，RESET 复位 Q1，"
                           "两者同时有效时 Q1 为 TRUE。"),
               {In("SET1"), In("RESET"), Out("Q1")});
    c << entry("Standard", "Bistable Function Blocks", "RS", true, MNU_INSERT_RS,
               QObject::tr("双稳态功能块（复位优先）：SET 置位 Q1，RESET1 复位 Q1，"
                           "两者同时有效时 Q1 为 FALSE。"),
               {In("SET"), In("RESET1"), Out("Q1")});
    // RE/FE 是梯形图的**原生边沿元件**（不是库 POU），语义与标准 FB
    // R_TRIG/F_TRIG 等价；库里的两个 FB 由 EditorWindow 从 IecStandardLibrary()
    // 补进目录，所以这里保留元件名、在文档里点名对应关系。
    c << entry("Standard", "Edge Detection", "RE", false, MNU_INSERT_OSR,
               QObject::tr("上升沿检测（LD 元件，等价于标准 FB R_TRIG）："
                           "CLK 由 FALSE 变 TRUE 的那一个周期输出 TRUE。"),
               {In("CLK", "BOOL", "trig")});
    c << entry("Standard", "Edge Detection", "FE", false, MNU_INSERT_OSF,
               QObject::tr("下降沿检测（LD 元件，等价于标准 FB F_TRIG）："
                           "CLK 由 TRUE 变 FALSE 的那一个周期输出 TRUE。"),
               {In("CLK", "BOOL", "trig")});

    // ---- 定时器 ----
    const auto timerDoc = [](const char* kind) {
        return QObject::tr("%1：IN 为 TRUE 时计时，PT 到时按 %2 输出 Q；ET 为已计时间。")
            .arg(QString::fromLatin1(kind),
                 QString::fromLatin1(kind) == QLatin1String("TON")
                     ? QObject::tr("置位 Q")
                     : (QString::fromLatin1(kind) == QLatin1String("TOF")
                            ? QObject::tr("在 IN 落沿后延时断开 Q")
                            : QObject::tr("输出一个定宽脉冲 Q")));
    };
    c << entry("Standard", "Timer", "TON", true, MNU_INSERT_TON,
               timerDoc("TON"),
               {In("IN"), In("PT", "TIME"), Out("Q"), Out("ET", "TIME")});
    c << entry("Standard", "Timer", "TOF", true, MNU_INSERT_TOF,
               timerDoc("TOF"),
               {In("IN"), In("PT", "TIME"), Out("Q"), Out("ET", "TIME")});
    c << entry("Standard", "Timer", "RTO", true, MNU_INSERT_RTO,
               timerDoc("RTO"),
               {In("IN"), In("PT", "TIME"), Out("Q"), Out("ET", "TIME")});

    // ---- 计数器 ----
    // 引脚名按 IEC 61131-3 第 3 版：RESET / LOAD（第 2 版的 R / LD 由 StLink
    // 的别名通道继续接受）。CTUD 的 LOAD 以前在目录里整个漏了 —— 照目录插入
    // 的 CTUD 没法装载计数初值，而库里的形参一直在那儿。
    c << entry("Standard", "Counter", "CTU", true, MNU_INSERT_CTU,
               QObject::tr("加计数：CU 上升沿计数 +1，达到 PV 时 Q 置 TRUE；RESET 清零。"),
               {In("CU"), In("RESET"), In("PV", "INT"), Out("Q"), Out("CV", "INT")});
    c << entry("Standard", "Counter", "CTD", true, MNU_INSERT_CTD,
               QObject::tr("减计数：LOAD 装载 PV，CD 上升沿计数 -1，减到 0 时 Q 置 TRUE。"),
               {In("CD"), In("LOAD"), In("PV", "INT"), Out("Q"), Out("CV", "INT")});
    c << entry("Standard", "Counter", "CTUD", true, MNU_INSERT_CTC,
               QObject::tr("加减计数：CU 加、CD 减，RESET 清零、LOAD 装载 PV，"
                           "计数达 PV 时 QU 置 TRUE，减到 0 时 QD 置 TRUE。"),
               {In("CU"), In("CD"), In("RESET"), In("LOAD"), In("PV", "INT"),
                Out("QU"), Out("QD"), Out("CV", "INT")});

    // ---- 比较 ----
    struct CmpRow { const char* n; int cmd; const char* zh; };
    const CmpRow cmps[] = {
        {"GT", MNU_INSERT_GRT, "IN1 > IN2"},  {"GE", MNU_INSERT_GEQ, "IN1 >= IN2"},
        {"EQ", MNU_INSERT_EQU, "IN1 = IN2"},  {"NE", MNU_INSERT_NEQ, "IN1 <> IN2"},
        {"LT", MNU_INSERT_LES, "IN1 < IN2"},  {"LE", MNU_INSERT_LEQ, "IN1 <= IN2"},
    };
    for(const CmpRow& r : cmps)
        c << entry("Standard", "Comparator", r.n, false, r.cmd,
                   QObject::tr("比较运算，结果为 BOOL：OUT 为 TRUE 当且仅当 %1。")
                       .arg(QString::fromUtf8(r.zh)),
                   {In("IN1", "INT"), In("IN2", "INT"), Out("OUT")});
    c << entry("Standard", "Comparator", "LIMIT", false, MNU_INSERT_RANGE,
               QObject::tr("区间判断：MIN <= IN <= MAX 时 OUT 为 TRUE。"),
               {In("MIN", "INT"), In("IN", "INT"), In("MAX", "INT"), Out("OUT")});

    // ---- 数学 ----
    struct MathRow { const char* n; int cmd; };
    const MathRow maths[] = {
        {"ADD", MNU_INSERT_ADD}, {"SUB", MNU_INSERT_SUB},
        {"MUL", MNU_INSERT_MUL}, {"DIV", MNU_INSERT_DIV},
        {"MOD", MNU_INSERT_MOD}, {"NEG", MNU_INSERT_NEG},
    };
    for(const MathRow& m : maths)
        c << entry("Standard", "Mathematical Function", m.n, false, m.cmd,
                   QObject::tr("算术运算：%1，操作数与结果类型一致。")
                       .arg(QString::fromLatin1(m.n)),
                   {In("IN1", "INT"), In("IN2", "INT"), Out("OUT", "INT")});

    // ---- 位运算 / 移位 ----
    struct BitRow { const char* n; int cmd; };
    const BitRow bits[] = {
        {"AND", MNU_INSERT_AND}, {"OR", MNU_INSERT_OR}, {"XOR", MNU_INSERT_XOR},
        {"NOT", MNU_INSERT_NOT}, {"SHL", MNU_INSERT_SHL}, {"SHR", MNU_INSERT_SHR},
        {"ROL", MNU_INSERT_ROL}, {"ROR", MNU_INSERT_ROR},
    };
    for(const BitRow& b : bits)
        c << entry("Standard", "Bit Logic Operation", b.n, false, b.cmd,
                   QObject::tr("位运算/移位：%1。").arg(QString::fromLatin1(b.n)),
                   {In("IN", "WORD"), In("N", "INT"), Out("OUT", "WORD")});

    // ---- 数据 ----
    c << entry("Standard", "Miscellaneous", "MOVE", false, MNU_INSERT_MOV,
               QObject::tr("把 IN 拷到 OUT（并返回 OUT）。"),
               {In("IN", "INT"), Out("OUT", "INT")});
    // CODESYS 的 ConversionBox：源/目标类型在插入后双击框体选，所以目录里只给
    // "类型转换"这一条，引脚名与落地后的框体一致（EN/IN、ENO/OUT）。
    c << entry("Standard", "Conversion", "CONV", false, MNU_INSERT_CONV,
               QObject::tr("类型转换框：把 IN 按目标类型转换后写入 OUT"
                           "（插入后双击框体选择源/目标类型）。"),
               {In("IN", "ANY"), Out("OUT", "ANY")});

    // ---- stengine 认识、但没有专属梯形图元件的内建函数：落地为 ST_CALL 盒 ----
    struct FnRow { const char* n; const char* group; const char* doc; };
    const FnRow fns[] = {
        {"ABS",   "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "绝对值")},
        {"SQRT",  "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "平方根")},
        {"EXP",   "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "e 的 N 次幂")},
        {"LN",    "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "自然对数")},
        {"LOG",   "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "常用对数")},
        {"SIN",   "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "正弦")},
        {"COS",   "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "余弦")},
        {"TAN",   "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "正切")},
        {"ASIN",  "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "反正弦")},
        {"ACOS",  "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "反余弦")},
        {"ATAN",  "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "反正切")},
        {"MIN",   "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "取较小值")},
        {"MAX",   "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "取较大值")},
        {"TRUNC", "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "截断取整")},
        {"ROUND", "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "四舍五入")},
        {"CEIL",  "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "向上取整")},
        {"FLOOR", "Mathematical Function", QT_TRANSLATE_NOOP("QObject", "向下取整")},
        {"SEL",   "Miscellaneous",         QT_TRANSLATE_NOOP("QObject", "按 G 在 IN0/IN1 之间选择")},
        {"MUX",   "Miscellaneous",         QT_TRANSLATE_NOOP("QObject", "按 K 从 IN0..IN7 里选一个")},
    };
    for(const FnRow& f : fns)
        c << entry("Standard", f.group, f.n, false, 0,
                   QObject::tr("%1（stengine 内建函数，插入为 ST 调用盒）")
                       .arg(QObject::tr(f.doc)),
                   {In("IN1", "REAL"), In("IN2", "REAL"), Out("OUT", "REAL")});

    // ---- 过程控制（无专属梯形图元件，插入为 ST 调用盒；与库 IecLib.cpp 同名同参）----
    struct PidRow { const char* n; const char* doc;
                    std::initializer_list<StCallParamInfo> ps; };
    const PidRow pids[] = {
        {"DERIVATIVE", QT_TRANSLATE_NOOP("QObject", "微分：XOUT 为 XIN 对时间的微分（CYCLE 为采样周期，s）"),
         {In("RUN"), In("XIN", "REAL"), In("CYCLE", "TIME"), Out("XOUT", "REAL")}},
        {"INTEGRAL", QT_TRANSLATE_NOOP("QObject", "积分：RUN 时累加 XIN，R1 复位到 X0"),
         {In("RUN"), In("R1"), In("XIN", "REAL"), In("X0", "REAL"),
          In("CYCLE", "TIME"), Out("Q"), Out("XOUT", "REAL")}},
        {"PID", QT_TRANSLATE_NOOP("QObject", "PID 调节：AUTO 时按 KP/TR/TD 闭环输出，手动时跟踪 X0"),
         {In("AUTO"), In("PV", "REAL"), In("SP", "REAL"), In("X0", "REAL"),
          In("KP", "REAL"), In("TR", "REAL"), In("TD", "REAL"),
          In("CYCLE", "TIME"), Out("XOUT", "REAL")}},
        {"RAMP", QT_TRANSLATE_NOOP("QObject", "斜坡：RUN 时经 TR 时长从当前值匀变到 X1，BUSY 指示进行中"),
         {In("RUN"), In("X0", "REAL"), In("X1", "REAL"),
          In("TR", "TIME"), In("CYCLE", "TIME"), Out("BUSY"), Out("XOUT", "REAL")}},
        {"HYSTERESIS", QT_TRANSLATE_NOOP("QObject", "滞回：XIN1 与 XIN2 的差超 EPS 才翻转，防抖动的 BOOL 输出"),
         {In("XIN1", "REAL"), In("XIN2", "REAL"), In("EPS", "REAL"), Out("Q")}},
        {"RTC", QT_TRANSLATE_NOOP("QObject", "实时时钟：IN 上升沿装载 PDT，CDT = PDT + 其后流逝的时间；"
                "IN=FALSE 时 CDT 跟随当前时间（引脚名刻意用 IEC 第 2 版的 IN，"
                "避免与隐式使能门 EN 撞名）"),
         {In("IN"), In("PDT", "DT"), Out("Q"), Out("CDT", "DT")}},
        {"SEMA", QT_TRANSLATE_NOOP("QObject", "信号量：CLAIM 抢占，RELEASE 释放，BUSY 指示已被占用"),
         {In("CLAIM"), In("RELEASE"), Out("BUSY")}},
    };
    for(const PidRow& p : pids)
        c << entry("Standard", "Process Control", p.n, true, 0,
                   QObject::tr("%1（IEC 61131-3 标准功能块，插入为 ST 调用盒）")
                       .arg(QObject::tr(p.doc)),
                   p.ps);

    // ---- 触点/线圈：CODESYS 里不是"库条目"，但输入助手里给个入口更顺手 ----
    c << entry("Standard", "Ladder Contacts", "NO Contact", false,
               MNU_INSERT_CONTACTS, QObject::tr("常开触点。"), {});
    c << entry("Standard", "Ladder Contacts", "NC Contact", false,
               MNU_INSERT_CONTACTS_N, QObject::tr("常闭触点。"), {});
    c << entry("Standard", "Ladder Coils", "Coil", false,
               MNU_INSERT_COIL, QObject::tr("普通线圈。"), {});
    c << entry("Standard", "Ladder Coils", "Set Coil", false,
               MNU_INSERT_COIL_S, QObject::tr("置位线圈 (S)。"), {});
    c << entry("Standard", "Ladder Coils", "Reset Coil", false,
               MNU_INSERT_COIL_R, QObject::tr("复位线圈 (R)。"), {});

    return c;
}
