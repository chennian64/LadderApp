#pragma once
// POU 声明区（"定义"部分）：CODESYS 十列声明表 与 VAR..END_VAR 源码 两种形态，
// 右上两个图标按钮互切；解析与生成走 common::StDecl，两向可逆。
// ST 分栏编辑器的上半部、LD 页的声明区、全局变量页共用这一个控件。
#include <QWidget>
#include <utility>
#include <vector>
#include "ladderapp/common/ProjectDoc.hpp"

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class VarTableWidget;
class StHighlighter;

class PouDeclPane : public QWidget
{
    Q_OBJECT
public:
    // global=true：全局变量（类别列恒为 GLOBAL，表格里隐藏该列）
    explicit PouDeclPane(QWidget* parent = nullptr, bool global = false);

    void SetTitle(const QString& text);          // 如 "FUNCTION_BLOCK Motor"
    void LoadDecl(const QString& declText);      // 只吃 VAR..END_VAR 那一段
    QString DeclText() const;                    // 当前定义文本

    // 表格视图时取表格，文本视图时解析文本
    std::vector<ladderapp::VarDecl> Vars();
    VarTableWidget* Table() const { return m_table; }
    // 定义文本视图的 ST 高亮器（主窗口灌"未声明变量"名单，画红色波浪下划线）
    StHighlighter* Highlighter() const { return m_hl; }
    // 在当前定义的末尾追加一条声明（"未声明变量"弹窗确认后走这里）。
    // 走 Vars() -> GenerateDeclText -> LoadDecl 的既有往返，与视图切换同一条
    // 路径：表格里补出来的一行在文本视图里也就落在规范格式的位置上。
    // 返回 false 表示同名变量已存在（不重复添加）。
    bool AppendVar(const ladderapp::VarDecl& v);
    // 当前定义里是否已有这个名字（大小写不敏感）
    bool HasVar(const QString& name) const;

    void SetReadOnly(bool on);
    void SetDeclView(int which);                 // 0=表格 1=文本
    int View() const { return m_view; }
    int LineCount() const;                       // 定义部分行数（正文行号偏移用）
    // 把光标移到定义文本的某一行（0 基）；切到文本视图后定位
    void GotoDeclLine(int line);

signals:
    void contentsChanged();

private slots:
    void switchView(int which);

private:
    std::vector<ladderapp::VarDecl> ParseDeclVars(const QString& decl);
    QString GenerateDeclText(const std::vector<ladderapp::VarDecl>& vars);

    QLabel* m_title{nullptr};
    QPushButton* m_btnTable{nullptr};   // 表格视图（图标按钮，互斥）
    QPushButton* m_btnText{nullptr};    // 源码视图
    QStackedWidget* m_declStack{nullptr};
    VarTableWidget* m_table{nullptr};
    QPlainTextEdit* m_declText{nullptr};
    StHighlighter* m_hl{nullptr};
    int m_view{1};                    // 默认文本视图
    bool m_loading{false};
    // 表格表达不了的原始声明行，由 common::StDecl 维护、生成时回填
    std::vector<std::pair<std::string, std::string>> m_raws;
};
