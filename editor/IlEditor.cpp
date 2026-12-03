#include "IlEditor.h"
#include "EditorSettings.h"
#include "IlHighlighter.h"

#include <QInputDialog>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QRegularExpression>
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
    // 标准编辑菜单 + CODESYS NWL IL 命令 + 「运行到光标」
    const QTextCursor clickCursor = cursorForPosition(e->pos());
    if (!textCursor().hasSelection()) {
        QTextCursor move = textCursor();
        move.setPosition(clickCursor.position());
        setTextCursor(move);
    }

    QMenu* menu = createStandardContextMenu();
    const bool editable = !isReadOnly();

    menu->addSeparator();
    QAction* gotoAct = menu->addAction(tr("定位到行或标签…\tCtrl+G"));
    gotoAct->setStatusTip(tr("输入 1 基行号或标签名跳转到对应 IL 行"));

    menu->addSeparator();
    QMenu* insMenu = menu->addMenu(tr("插入 IL 指令"));
    insMenu->setEnabled(editable);
    static const char* const kOps[] = {
        "LD", "LDN", "ST", "STN", "S", "R",
        "AND", "OR", "XOR",
        "ADD", "SUB", "MUL", "DIV",
        "EQ", "GT", "LT",
        "JMP", "JMPC", "CAL", "RET"
    };
    QList<QAction*> opActions;
    for (const char* op : kOps) {
        QAction* a = insMenu->addAction(QString::fromLatin1(op));
        a->setData(QString::fromLatin1(op));
        opActions.append(a);
    }

    QAction* insAfterAct = menu->addAction(tr("在下方插入 IL 行"));
    insAfterAct->setEnabled(editable);
    QAction* insBeforeAct = menu->addAction(tr("在上方插入 IL 行"));
    insBeforeAct->setEnabled(editable);
    QAction* delLineAct = menu->addAction(tr("删除当前 IL 行"));
    delLineAct->setEnabled(editable);

    menu->addSeparator();
    QAction* negAct = menu->addAction(tr("切换取反修饰符 (N)"));
    negAct->setEnabled(editable);
    QAction* cmtAct = menu->addAction(tr("注释 / 取消注释行\tCtrl+/"));
    cmtAct->setEnabled(editable);

    menu->addSeparator();
    QAction* rtc = menu->addAction(tr("运行到光标"));
    rtc->setStatusTip(tr("从当前位置继续，停在光标行（一次性断点，不进断点表）"));

    QAction* chosen = menu->exec(e->globalPos());
    if (chosen == gotoAct) {
        GoToLineOrLabelInteractive();
    } else if (chosen == insAfterAct) {
        InsertLineAfter();
    } else if (chosen == insBeforeAct) {
        InsertLineBefore();
    } else if (chosen == delLineAct) {
        DeleteCurrentLine();
    } else if (chosen == negAct) {
        ToggleNegationOnCurrentLine();
    } else if (chosen == cmtAct) {
        ToggleLineComment();
    } else if (chosen == rtc) {
        QTextCursor move = textCursor();
        move.setPosition(clickCursor.position());
        setTextCursor(move);
        emit runToCursorRequested();
    } else if (chosen && opActions.contains(chosen)) {
        InsertInstructionTemplate(chosen->data().toString());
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

bool IlEditor::GoToLabel(const QString& label)
{
    QString target = label.trimmed();
    if (target.endsWith(QLatin1Char(':')))
        target.chop(1);
    target = target.trimmed();
    if (target.isEmpty()) return false;

    static const QRegularExpression kLblRe(
        QStringLiteral("^\\s*([A-Za-z_][A-Za-z0-9_]*)\\s*:"));
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) {
        const QRegularExpressionMatch m = kLblRe.match(b.text());
        if (m.hasMatch() && m.captured(1).compare(target, Qt::CaseInsensitive) == 0) {
            QTextCursor c(b);
            setTextCursor(c);
            centerCursor();
            setFocus();
            return true;
        }
    }
    return false;
}

void IlEditor::GoToLineOrLabelInteractive()
{
    const int curLine = textCursor().blockNumber() + 1;
    bool ok = false;
    const QString input = QInputDialog::getText(
        this, tr("定位到行或标签"),
        tr("输入 1 基行号（1..%1）或 IL 标签名：").arg(qMax(1, blockCount())),
        QLineEdit::Normal, QString::number(curLine), &ok).trimmed();
    if (!ok || input.isEmpty()) return;

    bool isNum = false;
    const int lineNum = input.toInt(&isNum);
    if (isNum) {
        if (lineNum < 1 || lineNum > blockCount()) {
            QMessageBox::information(this, tr("定位到行或标签"),
                                     tr("行号超出范围（1..%1）。").arg(blockCount()));
            return;
        }
        GotoLine(lineNum);
        return;
    }
    if (!GoToLabel(input)) {
        QMessageBox::information(this, tr("定位到行或标签"),
                                 tr("未找到标签“%1”。").arg(input));
    }
}

void IlEditor::InsertLineAfter()
{
    if (isReadOnly()) return;
    QTextCursor c = textCursor();
    const QString lineText = c.block().text();
    int indentLen = 0;
    while (indentLen < lineText.size() &&
           (lineText[indentLen] == QLatin1Char(' ') || lineText[indentLen] == QLatin1Char('\t')))
        ++indentLen;
    const QString indent = lineText.left(indentLen);

    c.beginEditBlock();
    c.movePosition(QTextCursor::EndOfBlock);
    c.insertText(QLatin1Char('\n') + indent);
    c.endEditBlock();
    setTextCursor(c);
}

void IlEditor::InsertLineBefore()
{
    if (isReadOnly()) return;
    QTextCursor c = textCursor();
    const QString lineText = c.block().text();
    int indentLen = 0;
    while (indentLen < lineText.size() &&
           (lineText[indentLen] == QLatin1Char(' ') || lineText[indentLen] == QLatin1Char('\t')))
        ++indentLen;
    const QString indent = lineText.left(indentLen);

    c.beginEditBlock();
    c.movePosition(QTextCursor::StartOfBlock);
    c.insertText(indent + QLatin1Char('\n'));
    c.movePosition(QTextCursor::PreviousBlock);
    c.movePosition(QTextCursor::EndOfBlock);
    c.endEditBlock();
    setTextCursor(c);
}

void IlEditor::DeleteCurrentLine()
{
    if (isReadOnly()) return;
    QTextCursor c = textCursor();
    const int startBlk = document()->findBlock(c.selectionStart()).blockNumber();
    int endPos = c.selectionEnd();
    if (c.hasSelection() && endPos > c.selectionStart()) {
        QTextBlock eb = document()->findBlock(endPos);
        if (eb.position() == endPos && eb.blockNumber() > startBlk)
            endPos -= 1;
    }
    const int endBlk = document()->findBlock(endPos).blockNumber();

    const QTextBlock first = document()->findBlockByNumber(startBlk);
    const QTextBlock last = document()->findBlockByNumber(endBlk);
    if (!first.isValid() || !last.isValid()) return;

    c.beginEditBlock();
    c.setPosition(first.position());
    if (last.next().isValid()) {
        c.setPosition(last.next().position(), QTextCursor::KeepAnchor);
        c.removeSelectedText();
    } else if (first.previous().isValid()) {
        c.setPosition(first.previous().position() + first.previous().length() - 1);
        c.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
        c.removeSelectedText();
    } else {
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        c.removeSelectedText();
    }
    c.endEditBlock();
    setTextCursor(c);
}

void IlEditor::ToggleLineComment()
{
    if (isReadOnly()) return;
    QTextCursor c = textCursor();
    const int startBlk = document()->findBlock(c.selectionStart()).blockNumber();
    int endPos = c.selectionEnd();
    if (c.hasSelection() && endPos > c.selectionStart()) {
        QTextBlock eb = document()->findBlock(endPos);
        if (eb.position() == endPos && eb.blockNumber() > startBlk)
            endPos -= 1;
    }
    const int endBlk = document()->findBlock(endPos).blockNumber();

    auto isWholeLineComment = [](const QString& t) -> bool {
        if (!(t.startsWith(QStringLiteral("(*")) && t.endsWith(QStringLiteral("*)")) && t.size() >= 4))
            return false;
        // 确保开头的 (* 一直闭合到行尾（避免把 "(* a *) (* b *)" 误判为整行单注释）
        const int closeIdx = t.indexOf(QStringLiteral("*)"), 2);
        return closeIdx == t.size() - 2;
    };
    bool allCommented = true;
    bool hasNonEmpty = false;
    for (int i = startBlk; i <= endBlk; ++i) {
        const QString t = document()->findBlockByNumber(i).text().trimmed();
        if (t.isEmpty()) continue;
        hasNonEmpty = true;
        if (!isWholeLineComment(t)) {
            allCommented = false;
            break;
        }
    }
    if (!hasNonEmpty) return;

    c.beginEditBlock();
    for (int i = startBlk; i <= endBlk; ++i) {
        const QTextBlock blk = document()->findBlockByNumber(i);
        const QString raw = blk.text();
        const QString trimmed = raw.trimmed();
        if (trimmed.isEmpty()) continue;

        int indentLen = 0;
        while (indentLen < raw.size() && raw[indentLen].isSpace()) ++indentLen;
        const QString indent = raw.left(indentLen);

        QString replacement;
        if (allCommented) {
            QString inner = trimmed.mid(2, trimmed.size() - 4);
            if (inner.startsWith(QLatin1Char(' ')) && inner.endsWith(QLatin1Char(' ')) && inner.size() >= 2)
                inner = inner.mid(1, inner.size() - 2);
            replacement = indent + inner;
        } else {
            replacement = indent + QStringLiteral("(* ") + trimmed + QStringLiteral(" *)");
        }

        QTextCursor bc(blk);
        bc.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        bc.insertText(replacement);
    }
    c.endEditBlock();
}

bool IlEditor::ToggleNegationOnCurrentLine()
{
    if (isReadOnly()) return false;
    QTextCursor c = textCursor();
    const QTextBlock blk = c.block();
    const QString line = blk.text();

    // 匹配可选前导标签 + IL 操作码（忽略整行注释）
    static const QRegularExpression kOpRe(
        QStringLiteral("^(\\s*(?:[A-Za-z_][A-Za-z0-9_]*\\s*:\\s*)?)([A-Za-z]+)([\\s(]|$)"));
    const QRegularExpressionMatch m = kOpRe.match(line);
    if (!m.hasMatch()) return false;

    const QString op = m.captured(2);
    const QString up = op.toUpper();
    QString toggled;
    if (up == QLatin1String("LD")) toggled = QStringLiteral("LDN");
    else if (up == QLatin1String("LDN")) toggled = QStringLiteral("LD");
    else if (up == QLatin1String("ST")) toggled = QStringLiteral("STN");
    else if (up == QLatin1String("STN")) toggled = QStringLiteral("ST");
    else if (up == QLatin1String("AND")) toggled = QStringLiteral("ANDN");
    else if (up == QLatin1String("ANDN")) toggled = QStringLiteral("AND");
    else if (up == QLatin1String("OR")) toggled = QStringLiteral("ORN");
    else if (up == QLatin1String("ORN")) toggled = QStringLiteral("OR");
    else if (up == QLatin1String("XOR")) toggled = QStringLiteral("XORN");
    else if (up == QLatin1String("XORN")) toggled = QStringLiteral("XOR");
    // 仅对条件跳转/调用/返回成对切换取反修饰符；无条件 JMP/CAL/RET 拒绝改写，避免静默改变语义
    else if (up == QLatin1String("JMPC")) toggled = QStringLiteral("JMPCN");
    else if (up == QLatin1String("JMPCN")) toggled = QStringLiteral("JMPC");
    else if (up == QLatin1String("CALC")) toggled = QStringLiteral("CALCN");
    else if (up == QLatin1String("CALCN")) toggled = QStringLiteral("CALC");
    else if (up == QLatin1String("RETC")) toggled = QStringLiteral("RETCN");
    else if (up == QLatin1String("RETCN")) toggled = QStringLiteral("RETC");
    else return false;

    const int opStart = blk.position() + m.capturedStart(2);
    const int opLen = m.capturedLength(2);
    c.beginEditBlock();
    c.setPosition(opStart);
    c.setPosition(opStart + opLen, QTextCursor::KeepAnchor);
    c.insertText(toggled);
    c.endEditBlock();
    setTextCursor(c);
    return true;
}

void IlEditor::InsertInstructionTemplate(const QString& op)
{
    if (isReadOnly() || op.trimmed().isEmpty()) return;
    const QString cleanOp = op.trimmed().toUpper();
    const QString snippet = (cleanOp == QLatin1String("RET") || cleanOp == QLatin1String("RETC") ||
                             cleanOp == QLatin1String("RETCN"))
                                ? cleanOp
                                : (cleanOp + QLatin1Char(' '));

    QTextCursor c = textCursor();
    const QString curText = c.block().text();
    int indentLen = 0;
    while (indentLen < curText.size() &&
           (curText[indentLen] == QLatin1Char(' ') || curText[indentLen] == QLatin1Char('\t')))
        ++indentLen;
    const QString indent = curText.left(indentLen);

    c.beginEditBlock();
    if (curText.trimmed().isEmpty()) {
        c.movePosition(QTextCursor::StartOfBlock);
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        c.insertText(indent + snippet);
    } else {
        c.movePosition(QTextCursor::EndOfBlock);
        c.insertText(QLatin1Char('\n') + indent + snippet);
    }
    c.endEditBlock();
    setTextCursor(c);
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
    if (e->modifiers() == Qt::ControlModifier) {
        if (e->key() == Qt::Key_G) {
            GoToLineOrLabelInteractive();
            return;
        }
        if (e->key() == Qt::Key_Slash && !isReadOnly()) {
            ToggleLineComment();
            return;
        }
    }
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
