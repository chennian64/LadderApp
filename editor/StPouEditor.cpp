#include "StPouEditor.h"
#include "StEditor.h"
#include "StHighlighter.h"
#include "PouDeclPane.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSplitter>
#include <QStackedWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QVBoxLayout>

#include "ladderapp/common/StDecl.hpp"

namespace {

// 定义块关键字（含同一行直接 END_VAR 的单行块）
const QRegularExpression kVarOpen(
    "^\\s*VAR(_INPUT|_OUTPUT|_IN_OUT|_TEMP|_EXTERNAL|_GLOBAL)?\\b",
    QRegularExpression::CaseInsensitiveOption);
// 非行首锚定的 END_VAR（单行块 "VAR_INPUT x : BOOL; END_VAR" 同行闭合用）
const QRegularExpression kVarEndAny("\\bEND_VAR\\b",
                                    QRegularExpression::CaseInsensitiveOption);
const QRegularExpression kEndKeyword(
    "^\\s*END_(FUNCTION_BLOCK|PROGRAM|FUNCTION|INTERFACE)\\b",
    QRegularExpression::CaseInsensitiveOption);

} // namespace

StPouEditor::StPouEditor(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    // ---- 定义区：CODESYS 十列声明表 / VAR..END_VAR 源码 双形态 ----
    m_decl = new PouDeclPane(this);

    // ---- 实现区 ----
    m_body = new StEditor(this);
    m_bodyHl = new StHighlighter(m_body->document());

    // 上下分栏：定义 1 : 实现 3，可拖动
    auto* splitter = new QSplitter(Qt::Vertical, this);
    splitter->addWidget(m_decl);
    splitter->addWidget(m_body);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 3);
    splitter->setChildrenCollapsible(false);
    lay->addWidget(splitter);

    // ---- 内部同步 ----
    connect(m_decl, &PouDeclPane::contentsChanged, this, [this] {
        if (!m_loading) emit contentsChanged();
    });
    // 定义区在监控态改「值」列 = 强制该变量，转出给主窗口
    connect(m_decl, &PouDeclPane::forceRequested, this,
            &StPouEditor::forceRequested);
    connect(m_body, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_loading) emit contentsChanged();
    });
    connect(m_body, &StEditor::breakpointsChanged, this,
            [this] { emit breakpointsChanged(); });
}

//-----------------------------------------------------------------------------
// 全文拆分：头行 + 定义部分（VAR 块区）+ 实现部分 + END_... 结束部分
//-----------------------------------------------------------------------------
QString StPouEditor::StripComments(const QString& line, bool* inComment)
{
    QString out;
    const int n = line.size();
    for (int i = 0; i < n; ++i) {
        const QChar c = line[i];
        if (!*inComment && c == QLatin1Char('(') && i + 1 < n &&
            line[i + 1] == QLatin1Char('*')) {
            *inComment = true;
            ++i;
            continue;
        }
        if (*inComment && c == QLatin1Char('*') && i + 1 < n &&
            line[i + 1] == QLatin1Char(')')) {
            *inComment = false;
            ++i;
            continue;
        }
        if (!*inComment && c == QLatin1Char('/') && i + 1 < n &&
            line[i + 1] == QLatin1Char('/'))
            break;  // 行注释
        if (!*inComment)
            out += c;
    }
    return out;
}

StPouEditor::Split StPouEditor::SplitText(const QString& text, ladderapp::PouKind kind)
{
    const QStringList lines = text.split(QLatin1Char('\n'));
    Split sp;

    // 头行：首个非空行且以 PROGRAM/FUNCTION_BLOCK/FUNCTION/INTERFACE 开头
    const QRegularExpression hdr(
        "^\\s*(PROGRAM|FUNCTION_BLOCK|FUNCTION|INTERFACE)\\b",
        QRegularExpression::CaseInsensitiveOption);
    int h = -1;
    for (int i = 0; i < lines.size(); ++i) {
        if (lines[i].trimmed().isEmpty()) continue;
        if (hdr.match(lines[i]).hasMatch()) h = i;
        break;
    }
    sp.hasHeader = (h >= 0);

    // 定义部分：从头行后扫到首条语句（VAR 块与期间空行/注释归定义）
    int bodyStart = lines.size();
    if (sp.hasHeader) {
        if (kind == ladderapp::PouKind::Interface) {
            // INTERFACE 没有变量定义段：整段（含方法签名）都进实现区，定义区恒空。
            // 不加这一支也能"凑巧"对（下面那圈扫描碰到首行 METHOD 就 break，decl 只剩
            // 头行与 METHOD 之间的空行/注释），但那会把接口的**前导注释**塞进定义面板，
            // 而且 BodyOffset() 会跟着漂 —— 方法体内设的断点映射到全文行号时就差这几行。
            // 这里显式定死"接口没有定义段"这条不变量，别依赖扫描的巧合。
            bodyStart = h + 1;
        } else {
            bool inComment = false;
            bool inVar = false;
            for (int i = h + 1; i < lines.size(); ++i) {
                const QString code = StripComments(lines[i], &inComment);
                const QString t = code.trimmed();
                if (inVar) {
                    if (kVarEndAny.match(t).hasMatch()) inVar = false;
                    continue;  // 块内行恒属定义
                }
                if (t.isEmpty()) continue;  // 空行/纯注释：留待归属判定
                if (kVarOpen.match(t).hasMatch()) {
                    inVar = !kVarEndAny.match(t).hasMatch();  // 单行块同行闭合
                    continue;
                }
                bodyStart = i;  // 首条语句
                break;
            }
        }
        sp.decl = lines.mid(h + 1, bodyStart - (h + 1)).join(QLatin1Char('\n'));
    }
    if (bodyStart < lines.size())
        sp.body = lines.mid(bodyStart).join(QLatin1Char('\n'));

    // 从实现部分剥离 END_... 及其后内容（按代码内容匹配，跳过注释）
    QStringList bl = sp.body.split(QLatin1Char('\n'));
    bool inComment = false;
    for (int i = 0; i < bl.size(); ++i) {
        const QString code = StripComments(bl[i], &inComment);
        if (kEndKeyword.match(code.trimmed()).hasMatch()) {
            sp.endPart = bl.mid(i).join(QLatin1Char('\n'));
            bl = bl.mid(0, i);
            break;
        }
    }
    sp.body = bl.join(QLatin1Char('\n'));
    return sp;
}

void StPouEditor::Load(const ladderapp::PouDoc& pou)
{
    m_loading = true;
    m_kind = pou.kind;
    m_pouName = QString::fromStdString(pou.name);
    m_decl->SetTitle(QStringLiteral("%1 %2")
                         .arg(QLatin1String(ladderapp::PouKindName(m_kind)),
                              m_pouName));

    const Split sp = SplitText(QString::fromStdString(pou.text), pou.kind);
    m_decl->LoadDecl(sp.decl);
    m_body->setPlainText(sp.body);
    m_endPart = sp.endPart;
    // 接口没有变量定义段（定义区恒空），把上半面板收起来：留着空表会让用户以为
    // 能在接口里声明变量，而接口的成员只能是方法签名。
    m_decl->setVisible(pou.kind != ladderapp::PouKind::Interface);
    m_loading = false;
}

//-----------------------------------------------------------------------------
// 重组完整 ST 源码：头行 + 定义部分 + 实现部分 + END_...（缺失时按 POU 类型补）
//-----------------------------------------------------------------------------
QString StPouEditor::Text()
{
    QString out = QStringLiteral("%1 %2\n")
                      .arg(QLatin1String(ladderapp::PouKindName(m_kind)),
                           m_pouName);
    const QString decl = m_decl->DeclText();
    if (!decl.isEmpty()) {
        out += decl;
        if (!decl.endsWith(QLatin1Char('\n')))
            out += QLatin1Char('\n');
    }
    out += m_body->toPlainText();

    QString end = m_endPart;
    if (end.trimmed().isEmpty()) {
        // PROGRAM/FUNCTION_BLOCK/FUNCTION -> END_PROGRAM/END_FUNCTION_BLOCK/...
        end = QStringLiteral("END_%1")
                  .arg(QLatin1String(ladderapp::PouKindName(m_kind)));
    }
    // 实现与结束关键字之间只留一个换行
    while (out.endsWith(QLatin1Char('\n')))
        out.chop(1);
    out += QLatin1Char('\n') + end;
    if (!out.endsWith(QLatin1Char('\n')))
        out += QLatin1Char('\n');
    return out;
}

std::vector<ladderapp::VarDecl> StPouEditor::Vars()
{
    return m_decl->Vars();
}

void StPouEditor::SetCompletionWords(const QStringList& words)
{
    m_body->SetCompletionWords(words);
}

void StPouEditor::SetInstanceMembers(const QMap<QString, QStringList>& members)
{
    m_body->SetInstanceMembers(members);
}

void StPouEditor::SetSymbolHoverProvider(std::function<QString(const QString&)> provider)
{
    m_body->SetSymbolHoverProvider(std::move(provider));
}

StHighlighter* StPouEditor::DeclHighlighter() const
{
    return m_decl->Highlighter();
}

int StPouEditor::BodyOffset() const
{
    // 全文相对行 = 头行(1) + 定义部分行数 + 实现行号
    return 1 + m_decl->LineCount();
}

QSet<int> StPouEditor::Breakpoints() const
{
    const int off = BodyOffset();
    QSet<int> out;
    for (int line : m_body->Breakpoints())
        out.insert(line + off);
    return out;
}

void StPouEditor::SetPauseLine(int relFullLine)
{
    const int off = BodyOffset();
    m_body->SetPauseLine(relFullLine > off ? relFullLine - off : 0);
}

void StPouEditor::GotoLine(int relFullLine)
{
    const int off = BodyOffset();
    if (relFullLine <= off) {
        // 定位在定义部分：切到文本视图并移动光标
        m_decl->GotoDeclLine(relFullLine - 2);
        return;
    }
    const int bodyLine = relFullLine - off;
    const QTextBlock b = m_body->document()->findBlockByNumber(bodyLine - 1);
    if (b.isValid()) {
        m_body->setTextCursor(QTextCursor(b));
        m_body->centerCursor();
        m_body->setFocus();
    }
}

void StPouEditor::SetReadOnly(bool on)
{
    m_decl->SetReadOnly(on);
    m_body->setReadOnly(on);
}

void StPouEditor::SetDeclView(int which)
{
    m_decl->SetDeclView(which);
}
