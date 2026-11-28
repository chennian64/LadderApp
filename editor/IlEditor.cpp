#include "IlEditor.h"
#include "EditorSettings.h"
#include "IlHighlighter.h"

#include <QKeyEvent>
#include <QMenu>
#include <QPainter>
#include <QTextBlock>

namespace {
constexpr int kMargin = 6;
}

IlEditor::IlEditor(QWidget* parent) : QPlainTextEdit(parent)
{
    // 字体/制表宽与 ST 编辑器同源（EditorSettings）；换行保持固定不折行
    m_envListenerId = ladderapp::EditorSettings::AddListener(
        [this] {
            ladderapp::EditorSettings::ApplyTo(this);
            setLineWrapMode(QPlainTextEdit::NoWrap);
            updateSidebarViewport();
        });
    ladderapp::EditorSettings::ApplyTo(this);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setFrameShape(QFrame::NoFrame);

    m_sidebar = new IlEditorSidebar(this);
    m_highlighter = new IlHighlighter(document());

    connect(this, &QPlainTextEdit::blockCountChanged, this,
            [this](int) { updateSidebarViewport(); });
    connect(this, &QPlainTextEdit::updateRequest, this,
            [this](const QRect& r, int dy) {
        if (dy != 0)
            m_sidebar->scroll(0, dy);
        else
            m_sidebar->update(0, r.y(), m_sidebar->width(), r.height());
        if (r.contains(viewport()->rect()))
            updateSidebarViewport();
    });
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        // 当前行高亮
        QList<QTextEdit::ExtraSelection> sels;
        QTextEdit::ExtraSelection sel;
        sel.format.setBackground(palette().alternateBase());
        sel.format.setProperty(QTextFormat::FullWidthSelection, true);
        sel.cursor = textCursor();
        sel.cursor.clearSelection();
        sels.append(sel);
        setExtraSelections(sels);
    });
    updateSidebarViewport();
}

IlEditor::~IlEditor()
{
    if (m_envListenerId >= 0)
        ladderapp::EditorSettings::RemoveListener(m_envListenerId);
}

void IlEditor::contextMenuEvent(QContextMenuEvent* e)
{
    // 与 ST 编辑器同一条：标准菜单 + 「运行到光标」，以右键处光标行为准
    // （一次性断点 + 继续，逻辑在宿主）。
    QMenu* menu = createStandardContextMenu();
    menu->addSeparator();
    QAction* rtc = menu->addAction(tr("运行到光标"));
    rtc->setStatusTip(tr("从当前位置继续，停在光标行（一次性断点，不进断点表）"));
    const QTextCursor c = cursorForPosition(e->pos());
    QAction* chosen = menu->exec(e->globalPos());
    if (chosen == rtc) {
        QTextCursor move = textCursor();
        move.setPosition(c.position());
        setTextCursor(move);
        emit runToCursorRequested();
    }
    delete menu;
}

int IlEditor::SidebarWidth() const
{
    int digits = 1;
    for (int max = qMax(1, blockCount()); max >= 10; max /= 10)
        ++digits;
    return kMargin * 2 + fontMetrics().horizontalAdvance(QLatin1Char('9')) * digits;
}

void IlEditor::resizeEvent(QResizeEvent* e)
{
    QPlainTextEdit::resizeEvent(e);
    const QRect cr = contentsRect();
    m_sidebar->setGeometry(cr.left(), cr.top(), SidebarWidth(), cr.height());
    updateSidebarViewport();
}

void IlEditor::updateSidebarViewport()
{
    setViewportMargins(SidebarWidth(), 0, 0, 0);
}

void IlEditor::GotoLine(int line)
{
    if (line < 1) return;
    const QTextBlock block = document()->findBlockByNumber(line - 1);
    if (!block.isValid()) return;
    QTextCursor c(block);
    setTextCursor(c);
    centerCursor();
    setFocus();
}

void IlEditor::SetUndeclaredPromptEnabled(bool on)
{
    m_promptUndeclared = on;
}

void IlEditor::CheckUndeclaredAtCursor()
{
    if (m_promptUndeclared) notifyWordCommitted(QString());
}

void IlEditor::notifyWordCommitted(const QString& separator)
{
    if (!m_promptUndeclared || isReadOnly()) return;
    const int pos = textCursor().position();
    if (pos <= 0) return;
    const QString text = toPlainText();

    auto isWordChar = [](QChar c) { return c.isLetterOrNumber() || c == QChar('_'); };

    int end = pos;
    if (!separator.isEmpty()) {
        if (!separator.at(0).isSpace() && !isWordChar(separator.at(0)))
            end = pos - separator.size();
    }
    if (end <= 0) return;
    int start = end;
    while (start > 0 && isWordChar(text[start - 1])) --start;
    if (start >= end) return;
    if (start > 0 && isWordChar(text[start - 1])) return;

    const QString word = text.mid(start, end - start);
    if (word.isEmpty()) return;
    if (word == m_lastCommittedWord && separator.isEmpty()) return;
    m_lastCommittedWord = word;

    int line = 0, lineStart = 0;
    for (int i = 0; i < start && i < text.size(); ++i) {
        if (text[i] == QLatin1Char('\n')) { ++line; lineStart = i + 1; }
    }
    emit wordCommitted(word, line, start - lineStart);
}

void IlEditor::keyPressEvent(QKeyEvent* e)
{
    QPlainTextEdit::keyPressEvent(e);
    if (!m_promptUndeclared || e->key() == Qt::Key_Backspace) return;
    const QString t = e->text();
    const bool isSeparator =
        (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) ||
        (!t.isEmpty() && !t.at(0).isLetterOrNumber() && t.at(0) != QChar('_') &&
         t.at(0) != QChar('.') && t.at(0) != QChar('#'));
    if (isSeparator) notifyWordCommitted(t);
}

void IlEditor::focusOutEvent(QFocusEvent* e)
{
    notifyWordCommitted(QString());
    QPlainTextEdit::focusOutEvent(e);
}

IlEditorSidebar::IlEditorSidebar(IlEditor* editor)
    : QWidget(editor), editor_(editor)
{
    setObjectName(QStringLiteral("codeSidebar"));
}

void IlEditorSidebar::paintEvent(QPaintEvent*)
{
    using namespace ladderapp::EditorSettings;
    QPainter p(this);
    // 行号栏配色走 EditorSettings"行号栏与调试"组（与 ST 侧边栏同一套：
    // 原 IL 底色 0x18/0xf0 统一为 ST 的 37/240；右缘分隔线是 1px 细节，仍内定）
    p.fillRect(rect(), Canvas::Color(Canvas::Sidebar, Canvas::SbLineBg));
    // 右缘分隔线是 1px 细节，未开放配置，仍按主题内定
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    p.setPen(dark ? QColor(0x55, 0x55, 0x55) : QColor(0xc8, 0xc8, 0xc8));
    p.drawLine(rect().topRight(), rect().bottomRight());

    QTextBlock block = editor_->FirstVisibleBlock();
    int blockNumber = block.blockNumber();
    const QFont f = editor_->font();
    const int lineH = QFontMetrics(f).height();
    p.setFont(f);
    int top = static_cast<int>(
        editor_->BlockBoundingGeometry(block).translated(editor_->ContentOffset()).top());
    int bottom = top + static_cast<int>(editor_->BlockBoundingRect(block).height());
    const int curLine = editor_->textCursor().blockNumber() + 1;
    while (block.isValid() && top <= height()) {
        if (block.isVisible() && bottom >= 0) {
            const int line = blockNumber + 1;
            p.setPen(Canvas::Color(Canvas::Sidebar, line == curLine
                                                      ? Canvas::SbCurText
                                                      : Canvas::SbLineText));
            p.drawText(0, top, width() - 2 * kMargin, lineH,
                       Qt::AlignRight, QString::number(line));
        }
        block = block.next();
        top = static_cast<int>(
            editor_->BlockBoundingGeometry(block).translated(editor_->ContentOffset()).top());
        bottom = top + static_cast<int>(editor_->BlockBoundingRect(block).height());
        ++blockNumber;
    }
}
