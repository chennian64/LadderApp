#pragma once
// POU 声明区（"定义"部分）：CODESYS 十列声明表 与 VAR..END_VAR 源码 两种形态，
// 右上"表格/文本"按钮互切；解析与生成走 common::StDecl，两向可逆。
// ST 分栏编辑器的上半部、以及 LD 页的声明区共用这一个控件。
#include <QWidget>
#include <utility>
#include <vector>
#include "ladderapp/common/ProjectDoc.hpp"

class QLabel;
class QPlainTextEdit;
class QStackedWidget;
class VarTableWidget;

class PouDeclPane : public QWidget
{
    Q_OBJECT
public:
    explicit PouDeclPane(QWidget* parent = nullptr);

    void SetTitle(const QString& text);          // 如 "FUNCTION_BLOCK Motor"
    void LoadDecl(const QString& declText);      // 只吃 VAR..END_VAR 那一段
    QString DeclText() const;                    // 当前定义文本

    // 表格视图时取表格，文本视图时解析文本
    std::vector<ladderapp::VarDecl> Vars();
    VarTableWidget* Table() const { return m_table; }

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
    QStackedWidget* m_declStack{nullptr};
    VarTableWidget* m_table{nullptr};
    QPlainTextEdit* m_declText{nullptr};
    int m_view{1};                    // 默认文本视图
    bool m_loading{false};
    // 表格表达不了的原始声明行，由 common::StDecl 维护、生成时回填
    std::vector<std::pair<std::string, std::string>> m_raws;
};
