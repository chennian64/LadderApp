// ST 编辑器组件实现。见 StEditor.h。
#include "StEditor.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextLine>
#include <QAbstractItemView>
#include <QScrollBar>

#include <cctype>

namespace {

// ST 关键字 + 类型（补全内置词，大小写原样给出；匹配不区分大小写）
const QStringList kStKeywords = {
    "PROGRAM", "END_PROGRAM", "FUNCTION_BLOCK", "END_FUNCTION_BLOCK",
    "FUNCTION", "END_FUNCTION", "VAR", "END_VAR", "VAR_INPUT", "END_VAR",
    "VAR_OUTPUT", "END_VAR", "IF", "THEN", "ELSIF", "ELSE", "END_IF",
    "FOR", "TO", "BY", "DO", "END_FOR", "WHILE", "END_WHILE", "REPEAT",
    "UNTIL", "END_REPEAT", "CASE", "OF", "END_CASE", "RETURN", "AND", "OR",
    "XOR", "NOT", "MOD", "TRUE", "FALSE",
};
const QStringList kStTypes = {"BOOL", "INT", "DINT", "SINT", "UINT", "UDINT",
                              "USINT", "LINT", "ULINT", "BYTE", "WORD", "DWORD",
                              "TIME", "REAL"};

bool IsWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == '_';
}

}  // namespace

QFont StEditorFont()
{
    QFont f(QStringLiteral("Consolas"));
    f.setStyleHint(QFont::Monospace);
    f.setPointSize(10);
    return f;
}

StEditor::StEditor(QWidget* parent)
    : QPlainTextEdit(parent)
{
    // 行号栏取的是 editor_->font()，跟着一起换
    setFont(StEditorFont());

    m_sidebar = new StEditorSidebar(this);
    connect(m_sidebar, &StEditorSidebar::clicked,
            this, &StEditor::onSidebarClicked);
    connect(this, &QPlainTextEdit::blockCountChanged,
            this, &StEditor::updateSidebarViewport);
    connect(this, &QPlainTextEdit::updateRequest,
            this, &StEditor::updateSidebarViewport);
    connect(this, &QPlainTextEdit::cursorPositionChanged,
            this, &StEditor::updatePauseHighlight);

    // 补全器：词表动态更新；成员点补全用空前缀
    m_model = new QStringListModel(this);
    m_completer = new QCompleter(m_model, this);
    m_completer->setWidget(this);
    m_completer->setCaseSensitivity(Qt::CaseInsensitive);
    m_completer->setCompletionMode(QCompleter::PopupCompletion);
    connect(m_completer, qOverload<const QString&>(&QCompleter::activated),
            this, &StEditor::insertCompletion);
}

void StEditor::SetBreakpoint(int line, bool on)
{
    if (on) m_breakpoints.insert(line);
    else m_breakpoints.remove(line);
    m_sidebar->update();
    emit breakpointsChanged();
}

void StEditor::ClearBreakpoints()
{
    if (m_breakpoints.isEmpty()) return;
    m_breakpoints.clear();
    m_sidebar->update();
    emit breakpointsChanged();
}

void StEditor::SetBreakpointsEnabled(bool on)
{
    m_breakpointsEnabled = on;
    if (!on) ClearBreakpoints();
}

void StEditor::SetPauseLine(int line)
{
    m_pauseLine = line;
    updatePauseHighlight();
    m_sidebar->update();
    emit pauseLineChanged(line);
}

void StEditor::SetCompletionWords(const QStringList& words)
{
    m_words = words;
}

void StEditor::SetInstanceMembers(const QMap<QString, QStringList>& members)
{
    m_instanceMembers = members;
}

void StEditor::SetUndeclaredPromptEnabled(bool on)
{
    m_promptUndeclared = on;
}

void StEditor::CheckUndeclaredAtCursor()
{
    if (m_promptUndeclared) notifyWordCommitted(QString());
}

// 标识符"敲完"的判据：光标左侧紧邻的那个词，前后都不是词字符。
// separator 非空表示"用户刚敲了这个分隔符"（此时不看前一个字符是不是词字符
// ——分隔符本身就已经把词断开了）；为空表示"失焦"这类被动检查。
void StEditor::notifyWordCommitted(const QString& separator)
{
    if (!m_promptUndeclared) return;
    const int pos = textCursor().position();
    if (pos <= 0) return;
    const QString text = toPlainText();

    int end = pos;
    // 刚敲了分隔符：先把光标退回分隔符之前，词就在它左边
    if (!separator.isEmpty()) {
        if (!separator.at(0).isSpace() && !IsWordChar(separator.at(0)))
            end = pos - separator.size();
    }
    if (end <= 0) return;
    int start = end;
    while (start > 0 && IsWordChar(text[start - 1])) --start;
    if (start >= end) return;   // 光标左边不是词（分隔符连着分隔符）
    if (start > 0 && IsWordChar(text[start - 1])) return;   // 词还在中间，不算敲完

    const QString word = text.mid(start, end - start);
    if (word.isEmpty()) return;
    // 同一个词连着敲两次不重复抛（用户敲完一次弹了窗，敲第二个同名变量还会
    // 再弹一次——那是必要的；但同一次编辑里不该抖）
    if (word == m_lastCommittedWord && separator.isEmpty()) return;
    m_lastCommittedWord = word;

    // 文档行/列：按 QTextBlock 的口径算（\r 计入列），与红色波浪线同一坐标系
    int line = 0;
    int lineStart = 0;
    for (int i = 0; i < start && i < text.size(); ++i) {
        if (text[i] == QLatin1Char('\n')) { ++line; lineStart = i + 1; }
    }
    emit wordCommitted(word, line, start - lineStart);
}

void StEditor::focusOutEvent(QFocusEvent* e)
{
    // 失焦也算"敲完"：用户敲完标识符直接切去别的控件时同样该弹窗
    notifyWordCommitted(QString());
    QPlainTextEdit::focusOutEvent(e);
}

int StEditor::SidebarWidth() const
{
    int digits = 1;
    for (int max = qMax(1, blockCount()); max >= 10; max /= 10) ++digits;
    return 18 + 4 + fontMetrics().horizontalAdvance('9') * digits + 8;
}

void StEditor::updateSidebarViewport()
{
    setViewportMargins(SidebarWidth(), 0, 0, 0);
}

void StEditor::resizeEvent(QResizeEvent* e)
{
    QPlainTextEdit::resizeEvent(e);
    QRect cr = contentsRect();
    m_sidebar->setGeometry(cr.left(), cr.top(), SidebarWidth(), cr.height());
    setViewportMargins(SidebarWidth(), 0, 0, 0);
}

void StEditor::SetLiveValues(const QMap<QString, QString>& values)
{
    m_liveValues = values;
    viewport()->update();
}

// 内联运行值芯片：正文文本中每个与快照同名的标识符后画一枚黑底白字小芯片
//（CODESYS 在线式）。在 QPlainTextEdit::paintEvent 之后叠加绘制。
void StEditor::paintEvent(QPaintEvent* e)
{
    QPlainTextEdit::paintEvent(e);
    drawLiveValues();
}

void StEditor::drawLiveValues()
{
    if (m_liveValues.isEmpty()) return;
    QPainter p(viewport());
    QFont chipFont = font();
    chipFont.setPointSizeF(qMax(7.0, chipFont.pointSizeF() - 1.0));
    p.setFont(chipFont);
    const QFontMetrics fm(chipFont);

    static const QRegularExpression idre(
        QStringLiteral("[A-Za-z_][A-Za-z0-9_]*"));
    const qreal viewH = viewport()->height();

    for (QTextBlock block = FirstVisibleBlock(); block.isValid();
         block = block.next()) {
        const QRectF geom =
            BlockBoundingGeometry(block).translated(ContentOffset());
        if (geom.top() > viewH) break;
        if (!block.isVisible()) continue;
        const QString text = block.text();
        if (text.isEmpty()) continue;

        auto it = idre.globalMatch(text);
        while (it.hasNext()) {
            const auto m = it.next();
            const QString id = m.captured(0);
            const auto vit = m_liveValues.constFind(id);
            if (vit == m_liveValues.constEnd()) continue;

            const QString vtext = *vit;
            // Qt6 无 QTextLayout::cursorToX：经行对象取光标 x（块为单行）
            const QTextLine line = block.layout()->lineForTextPosition(m.capturedStart());
            int ps = m.capturedStart(), pe = m.capturedEnd();
            const qreal x1 = geom.left() + line.cursorToX(&ps);
            const qreal x2 = geom.left() + line.cursorToX(&pe);
            QRectF chip(x2 + 4,
                        geom.top() + (geom.height() - fm.height()) / 2.0,
                        fm.horizontalAdvance(vtext) + 10.0, fm.height() + 3.0);
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0x20, 0x20, 0x20));
            p.drawRoundedRect(chip, 3, 3);
            p.setPen(Qt::white);
            p.drawText(chip, Qt::AlignCenter, vtext);
        }
    }
}

void StEditor::onSidebarClicked(int line, bool onBreakpointColumn)
{
    if (!onBreakpointColumn || !m_breakpointsEnabled || line <= 0) return;
    SetBreakpoint(line, !m_breakpoints.contains(line));
}

void StEditor::updatePauseHighlight()
{
    QList<QTextEdit::ExtraSelection> sels;
    if (m_pauseLine > 0) {
        QTextBlock b = document()->findBlockByNumber(m_pauseLine - 1);
        if (b.isValid()) {
            QTextEdit::ExtraSelection sel;
            sel.format.setBackground(QColor(255, 213, 79));  // 暂停行：琥珀色全行
            sel.format.setProperty(QTextFormat::FullWidthSelection, true);
            sel.cursor = QTextCursor(b);
            sels.append(sel);
        }
    }
    setExtraSelections(sels);
}

void StEditor::insertCompletion(const QString& completion)
{
    if (m_completer->widget() != this) return;
    const QString prefix = m_completer->completionPrefix();
    const int extra = completion.length() - prefix.length();
    if (extra <= 0) return;
    // 光标停在词尾/点后：仅插入未键入的剩余部分
    textCursor().insertText(completion.right(extra));
}

void StEditor::lineBeforeCursor(QString* word, int* dotPos) const
{
    *word = QString();
    *dotPos = -1;
    const int pos = textCursor().position();
    const QString text = toPlainText();
    int i = pos;
    while (i > 0 && IsWordChar(text[i - 1])) --i;
    *word = text.mid(i, pos - i);
    // 点补全："实例." 模式（点紧邻词前）
    if (i > 0 && text[i - 1] == '.') {
        int j = i - 1;
        while (j > 0 && IsWordChar(text[j - 1])) --j;
        if (j < i - 1) *dotPos = j;  // 实例名起始（供调用方取成员表键）
    }
}

void StEditor::updateCompleter(bool dotTriggered)
{
    QString word;
    int instStart = -1;
    lineBeforeCursor(&word, &instStart);

    if (dotTriggered) {
        // 刚输入 '.'：取点前实例名，弹出其成员表（空前缀）
        if (instStart < 0) { m_completer->popup()->hide(); return; }
        const QString text = toPlainText();
        const int pos = textCursor().position();
        int d = pos - 1;                    // '.' 位置
        int j = d;
        while (j > 0 && IsWordChar(text[j - 1])) --j;
        const QString inst = text.mid(j, d - j);
        const auto it = m_instanceMembers.constFind(inst);
        if (it == m_instanceMembers.constEnd() || it->isEmpty()) {
            m_completer->popup()->hide();
            return;
        }
        m_model->setStringList(*it);
        m_completer->setCompletionPrefix(QString());
        m_completer->complete();
        return;
    }

    if (word.isEmpty()) { m_completer->popup()->hide(); return; }
    // "实例." 后继续键入：仍处于成员补全上下文
    if (instStart >= 0) {
        const QString text = toPlainText();
        const int pos = textCursor().position();
        int d = text.lastIndexOf('.', pos - word.length() - 1);
        int j = d;
        while (j > 0 && IsWordChar(text[j - 1])) --j;
        const QString inst = text.mid(j, d - j);
        const auto it = m_instanceMembers.constFind(inst);
        if (it != m_instanceMembers.constEnd()) {
            m_model->setStringList(*it);
            m_completer->setCompletionPrefix(word);
            if (m_completer->completionCount() > 0) m_completer->complete();
            else m_completer->popup()->hide();
            return;
        }
    }
    // 普通词补全：内置关键字/类型 + 工程词，前缀过滤
    QStringList pool = kStKeywords + kStTypes + m_words;
    QStringList hits;
    for (const QString& w : pool) {
        if (w.compare(word, Qt::CaseInsensitive) == 0 ||
            w.startsWith(word, Qt::CaseInsensitive)) {
            if (w.compare(word, Qt::CaseInsensitive) != 0) hits << w;
        }
    }
    hits.removeDuplicates();
    if (hits.isEmpty()) { m_completer->popup()->hide(); return; }
    m_model->setStringList(hits);
    m_completer->setCompletionPrefix(word);
    m_completer->complete();
}

void StEditor::keyPressEvent(QKeyEvent* e)
{
    // 补全弹出时：导航/确认键交给 completer
    if (m_completer && m_completer->popup()->isVisible()) {
        switch (e->key()) {
        case Qt::Key_Enter:
        case Qt::Key_Return:
        case Qt::Key_Tab:
        case Qt::Key_Backtab:
        case Qt::Key_Escape:
        case Qt::Key_Up:
        case Qt::Key_Down:
        case Qt::Key_PageUp:
        case Qt::Key_PageDown:
        case Qt::Key_Home:
        case Qt::Key_End:
            e->ignore();
            return;
        default:
            break;
        }
    }

    const bool isDot = (e->text() == ".");
    QPlainTextEdit::keyPressEvent(e);

    // Ctrl+Space 强制补全
    if (e->modifiers() & Qt::ControlModifier && e->key() == Qt::Key_Space) {
        QString word;
        int instStart;
        lineBeforeCursor(&word, &instStart);
        QStringList pool = kStKeywords + kStTypes + m_words;
        if (!word.isEmpty()) {
            QStringList hits;
            for (const QString& w : pool)
                if (w.startsWith(word, Qt::CaseInsensitive)) hits << w;
            hits.removeDuplicates();
            if (!hits.isEmpty()) {
                m_model->setStringList(hits);
                m_completer->setCompletionPrefix(word);
                m_completer->complete();
                return;
            }
        }
        updateCompleter(false);
        return;
    }

    // 补全触发：'.' 或词字符/退格（词内删除后重估）
    if (isDot) {
        updateCompleter(true);
    } else if (!e->text().isEmpty() &&
               (e->key() == Qt::Key_Backspace || IsWordChar(e->text().right(1).at(0)))) {
        // 补全弹着才跟随更新（普通输入不主动打扰）
        if (m_completer->popup()->isVisible()) updateCompleter(false);
    } else if (m_completer->popup()->isVisible()) {
        m_completer->popup()->hide();
    }

    // 未声明变量引导：敲了分隔符/回车时把光标左侧那个词抛给主窗口判定。
    // 补全弹窗还开着时不抛——用户多半正在从候选里挑，弹窗会把它顶掉。
    if (m_promptUndeclared &&
        (m_completer == nullptr || !m_completer->popup()->isVisible()) &&
        e->key() != Qt::Key_Backspace) {
        const QString t = e->text();
        const bool isSeparator =
            (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter) ||
            (!t.isEmpty() && !IsWordChar(t.at(0)) && t.at(0) != QChar('.') &&
             t.at(0) != QChar('#'));
        if (isSeparator) notifyWordCommitted(t);
    }
}

//-----------------------------------------------------------------------------

StEditorSidebar::StEditorSidebar(StEditor* editor)
    : QWidget(editor), editor_(editor)
{
    setMouseTracking(true);
}

void StEditorSidebar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    const int bpColW = 18;
    // 断点列底色（跟随主题：暗色深灰 / 浅色浅灰）
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    p.fillRect(rect(), dark ? QColor(45, 45, 45) : QColor(226, 226, 226));
    p.fillRect(bpColW, 0, width() - bpColW, height(),
               dark ? QColor(37, 37, 37) : QColor(240, 240, 240));

    QFont f = editor_->font();
    p.setFont(f);
    const QFontMetrics fm(f);
    QTextBlock block = editor_->FirstVisibleBlock();
    int y = static_cast<int>(editor_->BlockBoundingGeometry(block)
                                 .translated(editor_->ContentOffset()).top());
    const int pauseLine = editor_->PauseLine();
    while (block.isValid() && y <= height()) {
        if (block.isVisible()) {
            const int line = block.blockNumber() + 1;  // 1 基
            // 断点：红色实心圆
            if (editor_->HasBreakpoint(line)) {
                p.setBrush(QColor(229, 57, 53));
                p.setPen(Qt::NoPen);
                p.drawEllipse(4, y + (fm.height() - 10) / 2, 10, 10);
            }
            // 暂停行：琥珀色右向箭头
            if (line == pauseLine) {
                const int cy = y + fm.height() / 2;
                QPainterPath path;
                path.moveTo(2, cy - 6); path.lineTo(12, cy); path.lineTo(2, cy + 6);
                p.setBrush(QColor(255, 179, 0));
                p.setPen(Qt::NoPen);
                p.drawPath(path);
            }
            // 行号
            p.setPen(dark ? QColor(150, 150, 150) : QColor(110, 110, 110));
            p.drawText(bpColW + 2, y, width() - bpColW - 6, fm.height(),
                       Qt::AlignRight, QString::number(line));
        }
        block = block.next();
        y += static_cast<int>(editor_->BlockBoundingRect(block).height());
    }
}

void StEditorSidebar::mousePressEvent(QMouseEvent* e)
{
    // 命中块 -> 1 基行号；断点列 x<18 触发切换
    QTextCursor c = editor_->cursorForPosition(
        QPoint(0, static_cast<int>(e->position().y())));
    emit clicked(c.blockNumber() + 1, e->position().x() < 18);
}
