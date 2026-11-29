#pragma once
// ST POU 分栏编辑器（CODESYS 风格）：上半为"定义"（PouDeclPane：CODESYS 十列
// 声明表 / VAR..END_VAR 源码 双形态互切），下半为"实现"（语句体，带断点边栏/
// 补全/暂停行高亮的 StEditor）。
//
// 全文 = 头行（PROGRAM/FUNCTION_BLOCK/FUNCTION/INTERFACE 名）+ 定义部分（VAR...END_VAR）
//      + 实现部分 + END_... 结束部分；Text() 随时重组完整 ST 源码。
// INTERFACE 是例外：没有定义部分，方法签名（METHOD…END_METHOD）整段落在实现区，
// 定义面板收起（见 SplitText 的 kind 分支）。
// 断点/暂停行以全文相对行为准：实现编辑器行号 = 全文相对行 - BodyOffset()。
#include <QWidget>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <functional>
#include <vector>
#include "ladderapp/common/ProjectDoc.hpp"

class PouDeclPane;
class StEditor;
class StHighlighter;

class StPouEditor : public QWidget
{
    Q_OBJECT
public:
    explicit StPouEditor(QWidget* parent = nullptr);

    void Load(const ladderapp::PouDoc& pou);   // kind/name/text -> 两个编辑器
    QString Text();                            // 重组完整 ST 源码（同时刷新定义文本）
    std::vector<ladderapp::VarDecl> Vars();    // 当前定义部分 -> 声明表

    StEditor* Body() const { return m_body; }
    PouDeclPane* Decl() const { return m_decl; }
    // 实现区 / 定义区各自的 ST 高亮器（主窗口灌"未声明变量"名单用，画红色波浪线）
    StHighlighter* BodyHighlighter() const { return m_bodyHl; }
    StHighlighter* DeclHighlighter() const;   // 定义区在 PouDeclPane 里，转发过去

    void SetCompletionWords(const QStringList& words);
    void SetInstanceMembers(const QMap<QString, QStringList>& members);
    void SetSymbolHoverProvider(std::function<QString(const QString&)> provider);

    // 断点（实现编辑器行号已折算为全文相对行，含头行与定义部分偏移）
    QSet<int> Breakpoints() const;
    // 全文相对行 -> 实现编辑器行（行号偏移）
    int BodyOffset() const;
    void SetPauseLine(int relFullLine);        // 0=清除
    void GotoLine(int relFullLine);            // 消息面板定位
    void SetReadOnly(bool on);
    void SetDeclView(int which);               // 0=表格 1=文本（截图/自动化用）

signals:
    void contentsChanged();
    void breakpointsChanged();
    // 定义区表格「值」列改值 -> 请求强制该变量（转给主窗口按运行态分流）
    void forceRequested(const QString& name, const QString& value);

private:
    struct Split {
        bool hasHeader = false;
        QString decl;     // 定义部分（VAR 块区，不含头行）
        QString body;     // 实现部分（语句体）
        QString endPart;  // END_... 及其后内容
    };
    static Split SplitText(const QString& text, ladderapp::PouKind kind);
    static QString StripComments(const QString& line, bool* inComment);

    PouDeclPane* m_decl{nullptr};
    StEditor* m_body{nullptr};
    StHighlighter* m_bodyHl{nullptr};
    ladderapp::PouKind m_kind{ladderapp::PouKind::Program};
    QString m_pouName;
    QString m_endPart;
    bool m_loading{false};
};
