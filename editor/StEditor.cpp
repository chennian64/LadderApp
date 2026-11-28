// ST 编辑器组件实现。见 StEditor.h。
#include "StEditor.h"

#include "EditorSettings.h"
#include "StTokens.h"

#include <QKeyEvent>
#include <QMenu>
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

// ST 源码的补全内置词用 StTokens.h 的共享词表（与高亮器同一份）

bool IsWordChar(QChar c)
{
    return c.isLetterOrNumber() || c == '_';
}

}  // namespace

StEditor::StEditor(QWidget* parent)
    : QPlainTextEdit(parent)
{
    // 行号栏取的是 editor_->font()，跟着一起换；字体/缩进/换行由
    // EditorSettings 统一供值，设置变更经监听器即时重刷
    m_envListenerId = ladderapp::EditorSettings::AddListener(
        [this] { ApplyEnvironment(); });
    ApplyEnvironment();

    m_sidebar = new StEditorSidebar(this);
    connect(m_sidebar, &StEditorSidebar::clicked,
            this, &StEditor::onSidebarClicked);
    connect(this, &QPlainTextEdit::blockCountChanged,
            this, &StEditor::updateSidebarViewport);
    connect(this, &QPlainTextEdit::updateRequest, this,
            [this](const QRect& r, int dy) {
        if (dy != 0)
            m_sidebar->scroll(0, dy);
        else
            m_sidebar->update(0, r.y(), m_sidebar->width(), r.height());
        if (r.contains(viewport()->rect()))
            updateSidebarViewport();
    });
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

StEditor::~StEditor()
{
    if (m_envListenerId >= 0)
        ladderapp::EditorSettings::RemoveListener(m_envListenerId);
}

void StEditor::ApplyEnvironment()
{
    // 字体/制表宽/换行由 EditorSettings 供值（此前写死 Consolas 10pt）；
    // 行号栏与在线值芯片都在绘制时现读 editor_->font()，setFont 后自动跟随
    ladderapp::EditorSettings::ApplyTo(this);
    updateSidebarViewport();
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
    if (!m_promptUndeclared || isReadOnly()) return;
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

void StEditor::contextMenuEvent(QContextMenuEvent* e)
{
    // 标准菜单（剪切/复制/粘贴/全选/撤销重做）之外挂常用导航、注释与「运行到光标」：
    // 以右键处的光标位置为准。
    QMenu* menu = createStandardContextMenu();
    const QTextCursor c = cursorForPosition(e->pos());
    const QString ident = identAtCursor(c);

    menu->addSeparator();
    QAction* gotoDef = menu->addAction(tr("转到定义\tF12"));
    gotoDef->setEnabled(!ident.isEmpty());
    QAction* findRefs = menu->addAction(tr("查找交叉引用"));
    findRefs->setEnabled(!ident.isEmpty());
    QAction* toggleCmt = menu->addAction(tr("切换行注释\tCtrl+/"));
    toggleCmt->setEnabled(!isReadOnly());

    menu->addSeparator();
    QAction* rtc = menu->addAction(tr("运行到光标"));
    rtc->setStatusTip(tr("从当前位置继续，停在光标行（一次性断点，不进断点表）"));

    QAction* chosen = menu->exec(e->globalPos());
    if (chosen == gotoDef && !ident.isEmpty()) {
        emit goToDefinitionRequested(ident);
    } else if (chosen == findRefs && !ident.isEmpty()) {
        emit findReferencesRequested(ident);
    } else if (chosen == toggleCmt) {
        if (!textCursor().hasSelection()) {
            QTextCursor move = textCursor();
            move.setPosition(c.position());
            setTextCursor(move);
        }
        toggleLineComment();
    } else if (chosen == rtc) {
        QTextCursor move = textCursor();
        move.setPosition(c.position());
        setTextCursor(move);
        emit runToCursorRequested();
    }
    delete menu;
}

QString StEditor::identAtCursor(const QTextCursor& cursor) const
{
    const QString text = toPlainText();
    const int n = text.size();
    int pos = qBound(0, cursor.position(), n);
    if (pos == n && pos > 0 && IsWordChar(text[pos - 1])) --pos;
    if (pos < n && !IsWordChar(text[pos]) && pos > 0 && IsWordChar(text[pos - 1])) --pos;
    if (pos < 0 || pos >= n || !IsWordChar(text[pos])) return QString();
    int start = pos;
    while (start > 0 && IsWordChar(text[start - 1])) --start;
    int end = pos;
    while (end < n && IsWordChar(text[end])) ++end;
    const QString id = text.mid(start, end - start);
    if (id.isEmpty() || id.at(0).isDigit()) return QString();
    return id;
}

bool StEditor::isInsideCommentOrString(int pos) const
{
    const QTextBlock block = document()->findBlock(pos);
    if (!block.isValid()) return false;
    const QString line = block.text();
    const int col = qBound(0, pos - block.position(), line.size());
    bool inSingle = false;
    bool inDouble = false;
    int blockDepth = (block.previous().isValid() && block.previous().userState() > 0)
                         ? block.previous().userState()
                         : 0;
    for (int i = 0; i < col; ++i) {
        const QChar ch = line[i];
        const QChar next = (i + 1 < col) ? line[i + 1] : QChar();
        if (blockDepth > 0) {
            if (ch == '(' && next == '*') { ++blockDepth; ++i; }
            else if (ch == '*' && next == ')') { --blockDepth; ++i; }
            continue;
        }
        if (inSingle) {
            if (ch == '$' && next != QChar()) { ++i; continue; }
            if (ch == '\'') inSingle = false;
            continue;
        }
        if (inDouble) {
            if (ch == '$' && next != QChar()) { ++i; continue; }
            if (ch == '"') inDouble = false;
            continue;
        }
        if (ch == '/' && next == '/') return true;
        if (ch == '(' && next == '*') { ++blockDepth; ++i; continue; }
        if (ch == '\'') { inSingle = true; continue; }
        if (ch == '"') { inDouble = true; continue; }
    }
    return inSingle || inDouble || blockDepth > 0;
}

void StEditor::toggleLineComment()
{
    if (isReadOnly()) return;
    QTextCursor tc = textCursor();
    const int startPos = tc.selectionStart();
    int endPos = tc.selectionEnd();
    QTextBlock first = document()->findBlock(startPos);
    QTextBlock last = document()->findBlock(endPos);
    if (tc.hasSelection() && endPos > startPos && last.position() == endPos &&
        last.previous().isValid()) {
        last = last.previous();
    }
    if (!first.isValid() || !last.isValid()) return;

    // 全部非空行均已 // 开头 -> 取消注释；否则统一加 //
    bool allCommented = true;
    bool anyNonEmpty = false;
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const QString t = b.text().trimmed();
        if (!t.isEmpty()) {
            anyNonEmpty = true;
            if (!t.startsWith(QLatin1String("//"))) {
                allCommented = false;
                break;
            }
        }
        if (b == last) break;
    }
    if (!anyNonEmpty) allCommented = false;

    tc.beginEditBlock();
    for (QTextBlock b = first; b.isValid(); b = b.next()) {
        const QString line = b.text();
        int indent = 0;
        while (indent < line.size() && line[indent].isSpace()) ++indent;
        QTextCursor lc(b);
        if (allCommented) {
            if (line.mid(indent, 2) == QLatin1String("//")) {
                const int rm = (indent + 2 < line.size() && line[indent + 2] == QLatin1Char(' ')) ? 3 : 2;
                lc.setPosition(b.position() + indent);
                lc.setPosition(b.position() + indent + rm, QTextCursor::KeepAnchor);
                lc.removeSelectedText();
            }
        } else {
            const int ins = line.trimmed().isEmpty() ? 0 : indent;
            lc.setPosition(b.position() + ins);
            lc.insertText(QStringLiteral("// "));
        }
        if (b == last) break;
    }
    tc.endEditBlock();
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

// 运行值芯片（非破坏式纯视觉覆盖层）：绝不改写 QTextDocument，100% 保留撤销栈、
// 光标位置与断点映射；只扫描视口可见行，在代码行末绘制现代圆角药丸芯片 `name = val`。
void StEditor::SetLiveValues(const QMap<QString, QString>& values)
{
    QMap<QString, QString> lowered;
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        lowered.insert(it.key().toLower(), it.value());
    if (lowered == m_liveValues)
        return;
    m_liveValues = std::move(lowered);
    viewport()->update();
}

void StEditor::paintEvent(QPaintEvent* e)
{
    QPlainTextEdit::paintEvent(e);
    if (m_liveValues.isEmpty())
        return;

    static const QRegularExpression idre(
        QStringLiteral("[A-Za-z_][A-Za-z0-9_]*"));

    const QColor bg = ladderapp::EditorSettings::Canvas::Color(
        ladderapp::EditorSettings::Canvas::Sidebar,
        ladderapp::EditorSettings::Canvas::SbChipBg);
    const QColor fg = ladderapp::EditorSettings::Canvas::Color(
        ladderapp::EditorSettings::Canvas::Sidebar,
        ladderapp::EditorSettings::Canvas::SbChipText);
    QColor border = fg;
    border.setAlpha(70);

    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing, true);
    QFont chipFont = font();
    chipFont.setPointSizeF(qMax(7.5, chipFont.pointSizeF() - 1.0));
    p.setFont(chipFont);
    const QFontMetricsF chipFm(chipFont);
    const QFontMetricsF codeFm(font());

    QTextBlock block = firstVisibleBlock();
    const qreal vpW = viewport()->width();
    const qreal vpH = viewport()->height();
    while (block.isValid()) {
        const QRectF geom = blockBoundingGeometry(block).translated(contentOffset());
        if (geom.top() > vpH)
            break;
        if (block.isVisible() && geom.bottom() >= 0) {
            const QString lineText = block.text();
            // 去掉单行注释尾段，避免把注释里的词当成变量画芯片
            const int slComment = lineText.indexOf(QLatin1String("//"));
            const QString codePart = (slComment >= 0) ? lineText.left(slComment) : lineText;

            QSet<QString> seen;
            QStringList chips;
            auto it = idre.globalMatch(codePart);
            while (it.hasNext()) {
                const QString id = it.next().captured(0);
                const QString low = id.toLower();
                if (seen.contains(low))
                    continue;
                const auto vit = m_liveValues.constFind(low);
                if (vit == m_liveValues.constEnd())
                    continue;
                seen.insert(low);
                chips.append(id + QStringLiteral(" = ") + *vit);
                if (chips.size() >= 6)
                    break;
            }
            if (!chips.isEmpty()) {
                QTextCursor endCur(block);
                endCur.movePosition(QTextCursor::EndOfBlock);
                const QRect endRect = cursorRect(endCur);
                qreal x = qMax<qreal>(endRect.right() + 14.0,
                                      contentOffset().x() + codeFm.horizontalAdvance(lineText) + 18.0);
                const qreal h = qMin<qreal>(endRect.height() - 2.0, chipFm.height() + 4.0);
                const qreal y = endRect.top() + (endRect.height() - h) * 0.5;
                for (const QString& label : chips) {
                    const qreal w = chipFm.horizontalAdvance(label) + 12.0;
                    if (x + w > vpW - 6.0)
                        break;
                    const QRectF chip(x, y, w, h);
                    p.setPen(QPen(border, 1.0));
                    p.setBrush(bg);
                    p.drawRoundedRect(chip, h * 0.42, h * 0.42);
                    p.setPen(fg);
                    p.drawText(chip, Qt::AlignCenter, label);
                    x += w + 6.0;
                }
            }
        }
        block = block.next();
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
    // 现代 IDE 当前行微高亮（不抢断点/暂停行视觉）
    if (!isReadOnly()) {
        QTextEdit::ExtraSelection curSel;
        const bool dark = palette().color(QPalette::Base).lightness() < 128;
        curSel.format.setBackground(dark ? QColor(255, 255, 255, 11)
                                         : QColor(9, 105, 218, 12));
        curSel.format.setProperty(QTextFormat::FullWidthSelection, true);
        curSel.cursor = textCursor();
        curSel.cursor.clearSelection();
        sels.append(curSel);
    }
    if (m_pauseLine > 0) {
        QTextBlock b = document()->findBlockByNumber(m_pauseLine - 1);
        if (b.isValid()) {
            QTextEdit::ExtraSelection sel;
            // 暂停行：琥珀色全行（颜色随"行号栏与调试"组）
            sel.format.setBackground(ladderapp::EditorSettings::Canvas::Color(
                ladderapp::EditorSettings::Canvas::Sidebar,
                ladderapp::EditorSettings::Canvas::SbPause));
            sel.format.setProperty(QTextFormat::FullWidthSelection, true);
            sel.cursor = QTextCursor(b);
            sels.append(sel);
        }
    }
    setExtraSelections(sels);
}

void StEditor::insertCompletion(const QString& completion)
{
    if (isReadOnly() || m_completer->widget() != this) return;
    const QString prefix = m_completer->completionPrefix();
    QTextCursor tc = textCursor();
    if (!prefix.isEmpty())
        tc.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor, prefix.length());
    tc.insertText(completion);
    setTextCursor(tc);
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

void StEditor::updateCompleter(bool dotTriggered, bool autoTriggered)
{
    if (isReadOnly()) {
        if (m_completer != nullptr) m_completer->popup()->hide();
        return;
    }
    QString word;
    int instStart = -1;
    lineBeforeCursor(&word, &instStart);

    auto findMembers = [this](const QString& inst) -> const QStringList* {
        const auto exact = m_instanceMembers.constFind(inst);
        if (exact != m_instanceMembers.constEnd()) return &exact.value();
        for (auto it = m_instanceMembers.constBegin(); it != m_instanceMembers.constEnd(); ++it) {
            if (it.key().compare(inst, Qt::CaseInsensitive) == 0) return &it.value();
        }
        return nullptr;
    };

    if (dotTriggered) {
        // 刚输入 '.'：取点前实例名，弹出其成员表（空前缀）
        if (instStart < 0) { m_completer->popup()->hide(); return; }
        const QString text = toPlainText();
        const int pos = textCursor().position();
        int d = pos - 1;                    // '.' 位置
        int j = d;
        while (j > 0 && IsWordChar(text[j - 1])) --j;
        const QString inst = text.mid(j, d - j);
        const QStringList* members = findMembers(inst);
        if (members == nullptr || members->isEmpty()) {
            m_completer->popup()->hide();
            return;
        }
        m_model->setStringList(*members);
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
        const QStringList* members = findMembers(inst);
        if (members != nullptr) {
            m_model->setStringList(*members);
            m_completer->setCompletionPrefix(word);
            if (m_completer->completionCount() > 0) m_completer->complete();
            else m_completer->popup()->hide();
            return;
        }
    }
    // 普通词补全：内置关键字/类型 + 工程词，前缀过滤
    QStringList pool = StKeywords() + StTypes() + m_words;
    QStringList hits;
    bool exactMatch = false;
    for (const QString& w : pool) {
        if (w.compare(word, Qt::CaseInsensitive) == 0) {
            exactMatch = true;
        } else if (w.startsWith(word, Qt::CaseInsensitive)) {
            hits << w;
        }
    }
    hits.removeDuplicates();
    // 自动触发时若已完整敲出某个关键字/类型/已声明词，则收起弹窗，避免回车被补全劫持
    // （如敲完 INT / END_IF 直接回车）；手动 Ctrl+Space 仍可展开全部前缀项。
    if (hits.isEmpty() || (autoTriggered && exactMatch)) {
        m_completer->popup()->hide();
        return;
    }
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

    // Ctrl+/ 切换行注释
    if ((e->modifiers() & Qt::ControlModifier) && e->key() == Qt::Key_Slash) {
        toggleLineComment();
        e->accept();
        return;
    }
    // F12 转到定义
    if (e->key() == Qt::Key_F12 && e->modifiers() == Qt::NoModifier) {
        const QString id = identAtCursor(textCursor());
        if (!id.isEmpty()) {
            emit goToDefinitionRequested(id);
            e->accept();
            return;
        }
    }

    const bool isDot = (e->text() == ".");
    QPlainTextEdit::keyPressEvent(e);

    if (isReadOnly()) {
        if (m_completer != nullptr && m_completer->popup()->isVisible())
            m_completer->popup()->hide();
        return;
    }

    // Ctrl+Space 强制补全
    if (e->modifiers() & Qt::ControlModifier && e->key() == Qt::Key_Space) {
        QString word;
        int instStart = -1;
        lineBeforeCursor(&word, &instStart);
        if (instStart >= 0) {
            updateCompleter(word.isEmpty(), false);
            return;
        }
        QStringList pool = StKeywords() + StTypes() + m_words;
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
        updateCompleter(false, false);
        return;
    }

    // 补全触发：'.'、已弹窗时的词内编辑、或普通输入满 2 字符（不在注释/字符串内）自动弹出
    if (isDot) {
        if (!isInsideCommentOrString(textCursor().position()))
            updateCompleter(true, true);
    } else if (!e->text().isEmpty() &&
               (e->key() == Qt::Key_Backspace || IsWordChar(e->text().right(1).at(0)))) {
        if (m_completer->popup()->isVisible()) {
            updateCompleter(false, true);
        } else if (e->key() != Qt::Key_Backspace &&
                   !isInsideCommentOrString(textCursor().position())) {
            QString word;
            int instStart = -1;
            lineBeforeCursor(&word, &instStart);
            if ((instStart >= 0 && !word.isEmpty()) ||
                (word.size() >= 2 && !word.at(0).isDigit())) {
                updateCompleter(false, true);
            }
        }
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
    using namespace ladderapp::EditorSettings;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const int bpColW = 18;
    // 行号栏底色（EditorSettings"行号栏与调试"组）
    p.fillRect(rect(), Canvas::Color(Canvas::Sidebar, Canvas::SbLineBg));
    // 右侧微细分割线，增强编辑区层次感
    QColor sep = Canvas::Color(Canvas::Sidebar, Canvas::SbLineText);
    sep.setAlpha(45);
    p.setPen(QPen(sep, 1.0));
    p.drawLine(width() - 1, 0, width() - 1, height());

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
                p.setBrush(Canvas::Color(Canvas::Sidebar, Canvas::SbBreakpoint));
                p.setPen(Qt::NoPen);
                p.drawEllipse(4, y + (fm.height() - 10) / 2, 10, 10);
            }
            // 暂停行：右向箭头（与正文暂停行高亮同一角色色）
            if (line == pauseLine) {
                const int cy = y + fm.height() / 2;
                QPainterPath path;
                path.moveTo(2, cy - 6); path.lineTo(12, cy); path.lineTo(2, cy + 6);
                p.setBrush(Canvas::Color(Canvas::Sidebar, Canvas::SbPause));
                p.setPen(Qt::NoPen);
                p.drawPath(path);
            }
            // 行号（暂停行/断点行之外的行）
            p.setPen(Canvas::Color(Canvas::Sidebar, Canvas::SbLineText));
            p.drawText(bpColW + 2, y, width() - bpColW - 6, fm.height(),
                       Qt::AlignRight, QString::number(line));
        }
        y += static_cast<int>(editor_->BlockBoundingRect(block).height());
        block = block.next();
    }
}

void StEditorSidebar::mousePressEvent(QMouseEvent* e)
{
    // 命中块 -> 1 基行号；断点列 x<18 触发切换
    QTextCursor c = editor_->cursorForPosition(
        QPoint(0, static_cast<int>(e->position().y())));
    emit clicked(c.blockNumber() + 1, e->position().x() < 18);
}
