#pragma once
// "未声明变量"符号分析器（编辑器层专用，不依赖编译器）。
//
// 用途：边打字边找出源码里**当前 POU 作用域内没有声明**的标识符，用来
//   1) 在编辑器上画红色波浪下划线；
//   2) 用户敲完一个标识符时弹窗，引导把它加进变量声明表（输入输出表）。
//
// 为什么放在编辑器层而不是复用 stengine 的编译诊断：
//   - 编译诊断只在按 F7 时产生，且 stengine 遇到第一个未声明变量就抛异常中止，
//     拿不到一份完整的未声明清单，做不了实时下划线；
//   - 实时反馈要在每次击键后立刻出结果，等不起一轮全工程编译。
//
// 符号表由 EditorWindow::refreshStSupport() 顺带灌入（它已经为了补全词表走过
// 一遍全工程），本类只负责"持有集合 + 扫描源码"，不自己再去编译一遍。
//
// 误报策略：**宁可漏报不可误报**。下面这些一律不判为"未声明变量"：
//   关键字与基本类型、POU/函数/类型名、`.` 之后的结构体或 FB 实例成员、
//   `#` 之后的枚举值、VAR..END_VAR 声明段内的名字、紧跟 `(` 的调用、
//   注释（// 与 (* *)）、字符串字面量、直接地址（%IX1.0）、编译指示 {…}，
//   以及大小写不同的同一名字（IEC 标识符比较不区分大小写）。
#include <QSet>
#include <QString>
#include <QStringList>
#include <map>
#include <string>

// 一处未声明引用的位置。line/col 均为 **0 基**，可直接换算成
// QTextBlock 序号与列偏移（红色波浪线与"跳到该处"都用它）。
struct UndeclaredRef {
    int line = 0;
    int col = 0;
    int len = 0;
    QString text;
};

// 交叉引用侧读法：同一份结构装的是"某个变量的一处引用"，不是"未声明项"。
using VarRef = UndeclaredRef;

class VarScope
{
public:
    VarScope();

    // 灌符号表。EditorWindow 在刷新补全词表时调用。
    void AddDeclared(const QStringList& names);   // 已声明变量（可见作用域内）
    // 带类型的版本（名字 -> IEC 类型）。运行值芯片要按类型挑显示格式
    // （REAL 得带小数，只出整数会让人以为变量没值）。AddDeclared 走这个的
    // 空类型版本，两者共用一张表。
    void AddDeclaredTyped(const std::map<std::string, std::string>& decls);
    // 当前已声明变量的类型表（名字 -> 类型；无类型的是空串）
    const std::map<std::string, std::string>& Declared() const;
    void AddNonVar(const QStringList& names);     // 关键字/类型/POU/函数/成员
    void Clear();

    bool IsDeclared(const QString& name) const;
    bool IsNonVar(const QString& name) const;

    // ---- 各语言的扫描入口 ----
    // ST 源码：返回每一处未声明标识符的位置。
    QList<UndeclaredRef> ScanSt(const QString& text) const;
    // IL 源码：行首 `name:` 是标签，不算变量引用。
    QList<UndeclaredRef> ScanIl(const QString& text) const;
    // 交叉引用：同一套走查与跳过规则，但只留**已声明变量**的出现点（波浪线那条
    // 判据正好相反）。图形语言没有文档行，操作数名由调用方从各自 JSON 里收。
    QList<VarRef> ScanStRefs(const QString& text) const;
    QList<VarRef> ScanIlRefs(const QString& text) const;
    // 图形编辑器（FBD 的 var/out 节点、SFC 的转换条件与动作体）与梯形图操作数：
    // 只需判断"这个名字声明了没有"，位置由各自画布自己掌握。
    bool IsUndeclaredName(const QString& name) const;
    // 一批名字里未声明的那些（保持原顺序、去重）
    QStringList UndeclaredAmong(const QStringList& names) const;

    // 合法标识符判定（弹窗落库前校验；与各编辑器既有 kIdent 规则一致）
    static bool IsIdent(const QString& s);

private:
    // ST/IL 共用的扫描核心。
    //   stopAtParenCall：紧跟 `(` 的标识符按函数调用放过（FOO(x) 里的 FOO）
    //   labelIsIdent   ：行首 `name:` 视为标签放过（IL）
    //   declaredOnly   ：true = 只留已声明变量的出现点（交叉引用），false = 只留
    //                    未声明的那些（画波浪线）
    QList<UndeclaredRef> ScanSource(const QString& text, bool stopAtParenCall,
                                    bool labelIsIdent, bool declaredOnly = false) const;

    QSet<QString> m_declared;   // 小写名
    // 已声明变量的类型（小写名 -> IEC 类型）。m_declared 只记"有没有声明"，
    // 这里额外记"是什么类型"——运行值芯片按它挑显示格式（REAL 要带小数）。
    // 没有类型的名字不进这张表（AddDeclared 走的是空类型版本）。
    std::map<std::string, std::string> m_declTypes;
    QSet<QString> m_nonVar;     // 小写名：关键字/类型/POU/函数/成员
};
