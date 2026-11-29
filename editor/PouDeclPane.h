#pragma once
// POU 声明区（"定义"部分）：CODESYS 声明表 与 VAR..END_VAR 源码 两种形态，
// 右上两个图标按钮互切；解析与生成走 common::StDecl，两向可逆。
// ST 分栏编辑器的上半部、LD 页的声明区、全局变量页共用这一个控件。
//
// 运行模式下**同一张表就是监控表**（CODESYS 口径）：SetMonitorMode(true) 展开
// 「值/准备值」两列、把声明结构转只读、禁用源码视图按钮，标题后缀也从"变量声明"
// 换成"变量监控"。所以不存在另一个"监视表"控件。
#include <QMap>
#include <QWidget>
#include <map>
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
    ~PouDeclPane() override;   // 注销 EditorSettings 监听器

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

    // ---- 监控态（运行模式）：声明与监控合为一个控件（CODESYS 口径）----
    // true：强制切到表格视图并禁用"代码视图"按钮（运行中只能看表格，改声明
    //      结构要走停止 -> 改 -> 重新下载），声明结构转只读；标题后缀由
    //      "变量声明"换成"变量监控"，表里展开「值/准备值」两列。
    // false：回到离线声明态，两个视图按钮都可用，准备值清空。
    void SetMonitorMode(bool on);
    bool MonitorMode() const { return m_monitorMode; }
    // 一帧变量快照灌进表格的「值」列（按变量名匹配，大小写不敏感）
    void SetLiveValues(const std::map<std::string, long long>& numeric,
                       const std::map<std::string, std::string>& text);
    // 监视帧的共用入口（宿主一帧只建一次「小写名 -> 显示文本」的表）
    void SetLiveValuesLowered(const QMap<QString, QString>& lowerVals);
    // 已下发但尚未在「值」列体现的值（用户改值/强制后回显）
    void SetPrepared(const QString& name, const QString& value);
    void ClearPrepared();

signals:
    void contentsChanged();
    // 声明表里给变量改名（旧名, 新名）—— 宿主接这条做跨语言的引用重命名
    void varRenamed(const QString& from, const QString& to);
    // 声明表里删了变量（名字列表）—— 宿主接这条做跨语言的"删变量"重构
    // （CFC：删同名输入/输出元件 + 剪悬空连线）。与 varRenamed 同一时机：
    // 行已经没了，宿主拿到的就是"确定被删"的名单。
    void varsDeleted(const QStringList& names);
    // 用户在表格「值」列改了值：请求把 name 置成 value（宿主转给运行时）
    void forceRequested(const QString& name, const QString& value);

private slots:
    void switchView(int which);

private:
    std::vector<ladderapp::VarDecl> ParseDeclVars(const QString& decl);
    QString GenerateDeclText(const std::vector<ladderapp::VarDecl>& vars);
    // 标题 = SetTitle 传入的基名 + 当前状态后缀（变量声明 / 变量监控）
    void applyTitle();
    // 源码视图只读 = 调试只读 || 运行监控态（两处来源取并集，不互相覆盖）
    void applyEditState();

    QLabel* m_title{nullptr};
    QString m_titleBase;             // SetTitle 传入的原始标题（不含状态后缀）
    QPushButton* m_btnTable{nullptr};   // 表格视图（图标按钮，互斥）
    QPushButton* m_btnText{nullptr};    // 源码视图
    QStackedWidget* m_declStack{nullptr};
    VarTableWidget* m_table{nullptr};
    QPlainTextEdit* m_declText{nullptr};
    StHighlighter* m_hl{nullptr};
    int m_view{1};                    // 默认文本视图
    bool m_loading{false};
    bool m_readOnly{false};          // 调试会话要求的只读
    bool m_monitorMode{false};        // 运行模式：表格转监控态
    // 表格表达不了的原始声明行，由 common::StDecl 维护、生成时回填
    std::vector<std::pair<std::string, std::string>> m_raws;

    int m_envListenerId{-1};   // EditorSettings 监听器（字体/缩进/换行跟随）
};
