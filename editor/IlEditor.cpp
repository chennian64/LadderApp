#include "IlEditor.h"
#include "IlHighlighter.h"

#include <QKeyEvent>
#include <QPainter>
#include <QTextBlock>

namespace {
constexpr int kMargin = 6;
}

IlEditor::IlEditor(QWidget* parent) : QPlainTextEdit(parent)
{
    QFont f(QStringLiteral("Consolas"));
    f.setStyleHint(QFont::Monospace);
    f.setPointSize(10);
    setFont(f);
    setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * 4);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setFrameShape(QFrame::NoFrame);

    m_sidebar = new IlEditorSidebar(this);
    m_highlighter = new IlHighlighter(document());

    connect(this, &QPlainTextEdit::blockCountChanged, this,
            [this](int) { updateSidebarViewport(); });
    connect(this, &QPlainTextEdit::updateRequest, this,
            [this](const QRect&, int dy) {
        if (dy != 0)
            m_sidebar->scroll(0, dy);
        else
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
    if (!m_promptUndeclared) return;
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
    QPainter p(this);
    // 行号栏配色跟随主题（与代码区背景白/黑对应）
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    p.fillRect(rect(), dark ? QColor(0x18, 0x18, 0x18) : QColor(0xf0, 0xf0, 0xf0));
    p.setPen(dark ? QColor(0x55, 0x55, 0x55) : QColor(0xc8, 0xc8, 0xc8));
    p.drawLine(rect().topRight(), rect().bottomRight());

    QTextBlock block = editor_->FirstVisibleBlock();
    int blockNumber = block.blockNumber();
    const QFont f = editor_->font();
    p.setFont(f);
    int top = static_cast<int>(
        editor_->BlockBoundingGeometry(block).translated(editor_->ContentOffset()).top());
    int bottom = top + static_cast<int>(editor_->BlockBoundingRect(block).height());
    const int curLine = editor_->textCursor().blockNumber() + 1;
    while (block.isValid() && top <= height()) {
        if (block.isVisible() && bottom >= 0) {
            const int line = blockNumber + 1;
            p.setPen(line == curLine ? (dark ? QColor(0xE8, 0xE8, 0xE8)
                                             : QColor(0x1f, 0x1f, 0x1f))
                                     : (dark ? QColor(0x6a, 0x6a, 0x6a)
                                             : QColor(0x9a, 0x9a, 0x9a)));
            p.drawText(0, top, width() - 2 * kMargin, fontMetrics().height(),
                       Qt::AlignRight, QString::number(line));
        }
        block = block.next();
        top = static_cast<int>(
            editor_->BlockBoundingGeometry(block).translated(editor_->ContentOffset()).top());
        bottom = top + static_cast<int>(editor_->BlockBoundingRect(block).height());
        ++blockNumber;
    }
}
