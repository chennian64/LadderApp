#include "PouDeclPane.h"
#include "AppIcons.h"
#include "StEditor.h"
#include "StHighlighter.h"
#include "VarTableWidget.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "ladderapp/common/StDecl.hpp"

PouDeclPane::PouDeclPane(QWidget* parent, bool global) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 2, 4, 0);
    lay->setSpacing(2);

    auto* headRow = new QHBoxLayout;
    m_title = new QLabel(this);
    m_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
    headRow->addWidget(m_title);
    headRow->addStretch(1);
    // 表格/源码两种形态的图标按钮（互斥，CODESYS 式小图标）；中文名放工具提示
    auto* viewGroup = new QButtonGroup(this);
    viewGroup->setExclusive(true);
    m_btnTable = new QPushButton(this);
    m_btnText = new QPushButton(this);
    m_btnTable->setIcon(AppIcons::Get(QStringLiteral("decl_table")));
    m_btnText->setIcon(AppIcons::Get(QStringLiteral("decl_text")));
    m_btnTable->setToolTip(tr("表格视图：十列声明表"));
    m_btnText->setToolTip(tr("代码视图：VAR .. END_VAR 源码"));
    for (QPushButton* b : {m_btnTable, m_btnText}) {
        b->setCheckable(true);
        b->setIconSize(QSize(16, 16));
        b->setFixedSize(30, 24);
        b->setAutoDefault(false);   // 在对话框里不抢回车
        viewGroup->addButton(b);
    }
    m_btnText->setChecked(true);
    headRow->addWidget(m_btnTable);
    headRow->addWidget(m_btnText);
    lay->addLayout(headRow);

    m_declStack = new QStackedWidget(this);
    m_table = new VarTableWidget(global, this, /*stMode=*/true);
    m_declText = new QPlainTextEdit(this);
    m_declText->setFrameShape(QFrame::NoFrame);
    // 这块也是 ST 源码（挂了 StHighlighter），字体得和 StEditor 正文一致，
    // 否则 表格/文本 两个视图间一切换字宽就跳
    m_declText->setFont(StEditorFont());
    m_hl = new StHighlighter(m_declText->document());
    m_declStack->addWidget(m_table);     // 0=表格
    m_declStack->addWidget(m_declText);  // 1=文本
    m_declStack->setCurrentIndex(1);
    m_declStack->setMinimumHeight(80);
    lay->addWidget(m_declStack, 1);

    connect(m_btnTable, &QPushButton::clicked, this, [this] { switchView(0); });
    connect(m_btnText, &QPushButton::clicked, this, [this] { switchView(1); });

    // 表格编辑即时回写定义文本（文本始终是权威存储，切回表格时再解析回来）
    connect(m_table, &VarTableWidget::changed, this, [this] {
        if (m_loading) return;
        if (m_view == 0)
            m_declText->setPlainText(GenerateDeclText(m_table->Vars()));
        emit contentsChanged();
    });
    connect(m_declText, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_loading) emit contentsChanged();
    });
}

void PouDeclPane::SetTitle(const QString& text)
{
    m_title->setText(text);
}

void PouDeclPane::LoadDecl(const QString& declText)
{
    m_loading = true;
    m_declText->setPlainText(declText);
    m_table->SetVars(ParseDeclVars(declText));
    m_loading = false;
}

QString PouDeclPane::DeclText() const
{
    return m_declText->toPlainText();
}

std::vector<ladderapp::VarDecl> PouDeclPane::Vars()
{
    if (m_view == 0) return m_table->Vars();
    return ParseDeclVars(m_declText->toPlainText());
}

bool PouDeclPane::HasVar(const QString& name) const
{
    const QString want = name.trimmed().toLower();
    if (want.isEmpty()) return false;
    if (m_view == 0) {
        const QStringList names = m_table->Names();
        for (const QString& n : names)
            if (n.trimmed().toLower() == want) return true;
        return false;
    }
    // ParseDeclVars 会顺手刷新 m_raws（生成定义文本时要回填），所以只能走
    // 非 const 路径：这里直接解析而不调它，避免 const 方法里留下状态变更
    for (const auto& v : ladderapp::ParseStDecls(m_declText->toPlainText().toStdString()).vars)
        if (QString::fromStdString(v.name).trimmed().toLower() == want) return true;
    return false;
}

// 类别关键字（单独成行的那种）。用于源码视图里定位"该插到哪个 VAR 块"。
static bool IsVarBlockKeyword(const QString& trimmedUpper)
{
    static const char* const kKw[] = {
        "VAR", "VAR_INPUT", "VAR_OUTPUT", "VAR_IN_OUT", "VAR_TEMP",
        "VAR_GLOBAL", "VAR_EXTERNAL", "VAR_STAT"};
    for (const char* k : kKw)
        if (trimmedUpper == QLatin1String(k)) return true;
    return false;
}

bool PouDeclPane::AppendVar(const ladderapp::VarDecl& v)
{
    if (v.name.empty()) return false;
    if (HasVar(QString::fromStdString(v.name))) return false;

    std::vector<ladderapp::VarDecl> vars = Vars();
    vars.push_back(v);
    if (m_view != 0) {
        // 源码视图：**就地插一行**，不整段重新生成。
        // 整段生成会把用户手写 VAR 块的对齐、注释位置、pragma 顺序按规范格式
        // 重排一遍——用户只是加了个变量却看到整段声明被改写，手感很差且难撤销。
        // 声明行的拼法仍取 StDecl 的单一事实源：生成"只有这一条变量"的块，
        // 再掐掉首尾的块关键字与 END_VAR，取中间的声明行。
        const QString wantCls =
            QString::fromStdString(ladderapp::StClassKeyword(v.cls));
        QStringList blockLines = QString::fromStdString(
            ladderapp::GenerateStDeclText({v})).split(QLatin1Char('\n'));
        if (blockLines.size() >= 3) {
            blockLines.removeFirst();
            blockLines.removeLast();
            QStringList lines = m_declText->toPlainText().split(QLatin1Char('\n'));
            int blockHead = -1, insertAt = -1;
            for (int i = 0; i < lines.size(); ++i) {
                const QString t = lines[i].trimmed().toUpper();
                if (t == QLatin1String("END_VAR")) {
                    if (blockHead >= 0 && lines[blockHead].trimmed().compare(
                            wantCls, Qt::CaseInsensitive) == 0) {
                        insertAt = i;   // 插进同类别的块
                        break;
                    }
                    blockHead = -1;
                } else if (IsVarBlockKeyword(t)) {
                    blockHead = i;
                }
            }
            m_loading = true;
            if (insertAt >= 0) {
                for (int k = blockLines.size() - 1; k >= 0; --k)
                    lines.insert(insertAt, blockLines[k]);
            } else {   // 末尾新起一块
                if (!lines.isEmpty() && !lines.last().trimmed().isEmpty())
                    lines.append(QString());
                lines.append(wantCls);
                for (const QString& l : blockLines) lines.append(l);
                lines.append(QStringLiteral("END_VAR"));
            }
            m_declText->setPlainText(lines.join(QLatin1Char('\n')));
            // 表格视图随之刷新，两个视图不会分叉
            m_table->SetVars(ParseDeclVars(m_declText->toPlainText()));
            m_loading = false;
            emit contentsChanged();
            return true;
        }
    }
    // 表格视图 / 兜底：走既有往返
    LoadDecl(QString::fromStdString(ladderapp::GenerateStDeclText(vars)));
    emit contentsChanged();
    return true;
}

void PouDeclPane::SetReadOnly(bool on)
{
    m_declText->setReadOnly(on);
    m_table->setEnabled(!on);
}

void PouDeclPane::SetDeclView(int which)
{
    switchView(which);
}

int PouDeclPane::LineCount() const
{
    const QString d = m_declText->toPlainText();
    if (d.isEmpty()) return 0;
    return d.count(QLatin1Char('\n')) + (d.endsWith(QLatin1Char('\n')) ? 0 : 1);
}

void PouDeclPane::GotoDeclLine(int line)
{
    if (m_view != 1) switchView(1);
    const QTextBlock b = m_declText->document()->findBlockByNumber(line);
    if (!b.isValid()) return;
    m_declText->setTextCursor(QTextCursor(b));
    m_declText->centerCursor();
    m_declText->setFocus();
}

void PouDeclPane::switchView(int which)
{
    if (which == m_view) return;
    if (which == 0)
        m_table->SetVars(ParseDeclVars(m_declText->toPlainText()));
    else
        m_declText->setPlainText(GenerateDeclText(m_table->Vars()));
    m_view = which;
    m_declStack->setCurrentIndex(which);
    // 互斥按钮的选中态跟视图走（程序化切换 SetDeclView 也要同步）
    if (m_btnTable != nullptr) m_btnTable->setChecked(which == 0);
    if (m_btnText != nullptr) m_btnText->setChecked(which == 1);
    emit contentsChanged();   // 往返可能重排版，允许外部标脏
}

//-----------------------------------------------------------------------------
// 声明文本 <-> 声明表：解析与生成都住在 common::StDecl（纯 C++、可单测），
// 这里只做 QString 适配。表格表达不了的行收进 m_raws，生成时按类别回填，
// 保证往返不丢内容。
//-----------------------------------------------------------------------------
std::vector<ladderapp::VarDecl> PouDeclPane::ParseDeclVars(const QString& decl)
{
    const auto r = ladderapp::ParseStDecls(decl.toStdString());
    m_raws = r.unparsed;
    return r.vars;
}

QString PouDeclPane::GenerateDeclText(const std::vector<ladderapp::VarDecl>& vars)
{
    return QString::fromStdString(ladderapp::GenerateStDeclText(vars, m_raws));
}
