#pragma once
// 查找/替换（CODESYS 的 编辑→查找 / 编辑→替换）：非模态小窗，作用于当前页签的
// 文本编辑器 —— ST 正文、IL 正文、声明区的源码视图都是 QPlainTextEdit，
// 图形页（LD/FBD/SFC）没有文本缓冲，故入口按当前页置灰。
//
// 目标编辑器由宿主在每次打开时 SetTarget 指定：对话框自己不跟踪焦点，
// 免得切页签时悄悄改到另一个 POU 的文本上。
//
// 三个匹配选项（区分大小写 / 全字匹配 / 正则）落 QSettings 的 find/* 键，
// 与「工具→选项」页共用同一份设置。
#include "MDialog.h"

#include <QPointer>
#include <QTextCursor>
#include <QTextDocument>

class QCheckBox;
class QEvent;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;

class FindReplaceDialog : public MDialog
{
    Q_OBJECT
public:
    explicit FindReplaceDialog(QWidget* parent = nullptr);

    // 换目标编辑器（宿主在每次显示对话框前调用）
    void SetTarget(QPlainTextEdit* edit);
    // 显示并把焦点交给"查找内容"。replaceMode=true 时连替换那一行一起启用。
    // 目标为空时不进对话框，直接回 false（入口本就该是灰的）。
    bool Open(bool replaceMode);

    // 三个匹配选项的当前值（「工具→选项」页据此回填）
    bool CaseSensitive() const;
    bool WholeWords() const;
    bool Regex() const;
    // 「工具→选项」改了默认值：对话框开着时同步过去
    void SetMatchOptions(bool cs, bool word, bool rx);

protected:
    // Shift+Return 走"上一个"（QLineEdit 的 returnPressed 拿不到修饰键）
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void findNext();
    void findPrev();
    void doFind(bool backward);
    void replaceOne();
    void replaceAll();
    // 按当前匹配选项在 doc 里从 from 起找一处；未命中返回 null 光标。
    // badRegex 非空时报告"查找内容不是合法正则" —— 这种情况也返回 null，但提示
    // 必须区分开，否则用户以为"没有这个串"，其实是表达式写错了。
    QTextCursor FindOne(QTextDocument* doc, const QString& term,
                        const QTextCursor& from, bool backward, bool* badRegex) const;
    void persistOptions();
    void say(const QString& text, bool warn = false);

    QLineEdit* m_find{nullptr};
    QLineEdit* m_repl{nullptr};
    QCheckBox* m_case{nullptr};
    QCheckBox* m_word{nullptr};
    QCheckBox* m_regex{nullptr};
    QPushButton* m_prevBtn{nullptr};
    QPushButton* m_nextBtn{nullptr};
    QPushButton* m_replBtn{nullptr};
    QPushButton* m_replAllBtn{nullptr};
    QLabel* m_result{nullptr};

    QPointer<QPlainTextEdit> m_edit;
    bool m_replaceMode{false};
};
