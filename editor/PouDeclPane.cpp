#include "PouDeclPane.h"
#include "StEditor.h"
#include "StHighlighter.h"
#include "VarTableWidget.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "ladderapp/common/StDecl.hpp"

PouDeclPane::PouDeclPane(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 2, 4, 0);
    lay->setSpacing(2);

    auto* headRow = new QHBoxLayout;
    m_title = new QLabel(this);
    m_title->setStyleSheet(QStringLiteral("font-weight: bold;"));
    headRow->addWidget(m_title);
    headRow->addStretch(1);
    auto* btnTable = new QPushButton(tr("表格"), this);
    auto* btnText = new QPushButton(tr("文本"), this);
    btnTable->setCheckable(true);
    btnText->setCheckable(true);
    btnText->setChecked(true);
    btnTable->setToolTip(tr("声明表视图"));
    btnText->setToolTip(tr("声明源码视图"));
    btnTable->setFixedWidth(56);
    btnText->setFixedWidth(56);
    headRow->addWidget(btnTable);
    headRow->addWidget(btnText);
    lay->addLayout(headRow);

    m_declStack = new QStackedWidget(this);
    m_table = new VarTableWidget(false, this, /*stMode=*/true);
    m_declText = new QPlainTextEdit(this);
    m_declText->setFrameShape(QFrame::NoFrame);
    // 这块也是 ST 源码（挂了 StHighlighter），字体得和 StEditor 正文一致，
    // 否则 表格/文本 两个视图间一切换字宽就跳
    m_declText->setFont(StEditorFont());
    new StHighlighter(m_declText->document());
    m_declStack->addWidget(m_table);     // 0=表格
    m_declStack->addWidget(m_declText);  // 1=文本
    m_declStack->setCurrentIndex(1);
    m_declStack->setMinimumHeight(80);
    lay->addWidget(m_declStack, 1);

    connect(btnTable, &QPushButton::clicked, this, [this] { switchView(0); });
    connect(btnText, &QPushButton::clicked, this, [this] { switchView(1); });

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
