// ST 编辑器组件实现。见 StEditor.h。
#include "StEditor.h"

#include "EditorSettings.h"
#include "StTokens.h"

#include <QHelpEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextLine>
#include <QToolTip>
#include <QTransform>
#include <QAbstractItemView>
#include <QScrollBar>
#include <QVector>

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
    connect(this, &QPlainTextEdit::selectionChanged,
            this, &StEditor::updatePauseHighlight);
    connect(this, &QPlainTextEdit::textChanged, this, [this]() {
        m_identCacheDirty = true;
        updatePauseHighlight();
    });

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

QString StEditor::qualifiedIdentAtCursor(const QTextCursor& cursor) const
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
    // 若紧邻左侧为 "inst."，返回 "inst.member" 供成员级悬停查询
    if (start >= 2 && text[start - 1] == QLatin1Char('.')) {
        int qStart = start - 1;
        while (qStart > 0 && IsWordChar(text[qStart - 1])) --qStart;
        if (qStart < start - 1 && !text[qStart].isDigit()) {
            const QString qid = text.mid(qStart, end - qStart);
            if (!qid.isEmpty()) return qid;
        }
    }
    const QString id = text.mid(start, end - start);
    if (id.isEmpty() || id.at(0).isDigit()) return QString();
    return id;
}

void StEditor::SetSymbolHoverProvider(SymbolHoverProvider provider)
{
    m_hoverProvider = std::move(provider);
}

QString StEditor::SymbolTooltipFor(const QString& ident) const
{
    const QString id = ident.trimmed();
    if (id.isEmpty()) return QString();
    QString tip;
    if (m_hoverProvider)
        tip = m_hoverProvider(id);
    if (tip.isEmpty() && id.contains(QLatin1Char('.'))) {
        const QString tail = id.section(QLatin1Char('.'), -1);
        if (m_hoverProvider && !tail.isEmpty())
            tip = m_hoverProvider(tail);
    }
    // 叠加在线实时值（同时匹配原名与 FB 展平名 inst_member）
    QString live;
    if (!m_liveValues.isEmpty()) {
        const QString low = id.toLower();
        auto it = m_liveValues.constFind(low);
        if (it == m_liveValues.constEnd() && low.contains(QLatin1Char('.'))) {
            QString flat = low;
            flat.replace(QLatin1Char('.'), QLatin1Char('_'));
            it = m_liveValues.constFind(flat);
        }
        if (it != m_liveValues.constEnd())
            live = it.value();
    }
    if (!live.isEmpty()) {
        if (tip.isEmpty())
            tip = QStringLiteral("%1 = %2").arg(id, live);
        else
            tip += QStringLiteral("\n") + tr("当前值: %1").arg(live);
    }
    return tip;
}

bool StEditor::viewportEvent(QEvent* e)
{
    if (e->type() == QEvent::ToolTip) {
        auto* he = static_cast<QHelpEvent*>(e);
        const QTextCursor tc = cursorForPosition(he->pos());
        const QRect cr = cursorRect(tc);
        const int maxGap = fontMetrics().horizontalAdvance(QLatin1Char('M')) * 2;
        if (he->pos().x() <= cr.right() + maxGap &&
            he->pos().y() >= cr.top() - 2 && he->pos().y() <= cr.bottom() + 2 &&
            !isInsideCommentOrString(tc.position())) {
            const QString qid = qualifiedIdentAtCursor(tc);
            QString tip = SymbolTooltipFor(qid);
            if (tip.isEmpty()) {
                const QString simple = identAtCursor(tc);
                if (simple != qid) tip = SymbolTooltipFor(simple);
            }
            if (!tip.isEmpty()) {
                QToolTip::showText(he->globalPos(), tip, viewport());
                return true;
            }
        }
        QToolTip::hideText();
        e->ignore();
        return true;
    }
    return QPlainTextEdit::viewportEvent(e);
}

bool StEditor::isInsideCommentOrString(int pos) const
{
    if (pos < 0) return false;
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
    SetLiveValuesLowered(lowered);
}

void StEditor::rebuildIdentCache() const
{
    m_identCacheDirty = false;
    m_blockIdents.clear();
    m_docIdentsLower.clear();
    if (!document())
        return;
    m_blockIdents.reserve(document()->blockCount());
    QSet<QString> lineSeen;
    for (QTextBlock b = document()->begin(); b.isValid(); b = b.next()) {
        QVector<QPair<QString, QString>> idents;
        const QString lineText = b.text();
        const int slComment = lineText.indexOf(QLatin1String("//"));
        const int len = (slComment >= 0) ? slComment : lineText.size();
        lineSeen.clear();
        int i = 0;
        while (i < len) {
            const ushort uc = lineText[i].unicode();
            const bool isStart = (uc >= 'A' && uc <= 'Z') ||
                                 (uc >= 'a' && uc <= 'z') || uc == '_';
            if (!isStart) {
                ++i;
                continue;
            }
            const int start = i;
            ++i;
            while (i < len) {
                const ushort c = lineText[i].unicode();
                if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '_') {
                    ++i;
                } else {
                    break;
                }
            }
            const QString id = lineText.mid(start, i - start);
            const QString low = id.toLower();
            if (!lineSeen.contains(low)) {
                lineSeen.insert(low);
                idents.append(qMakePair(id, low));
                m_docIdentsLower.insert(low);
            }
        }
        m_blockIdents.append(std::move(idents));
    }
}

void StEditor::SetLiveValuesLowered(const QMap<QString, QString>& values)
{
    if (values.isEmpty() && m_liveValues.isEmpty())
        return;
    if (values.isEmpty() != m_liveValues.isEmpty()) {
        m_liveValues = values;
        viewport()->update();
        return;
    }
    if (m_identCacheDirty)
        rebuildIdentCache();
    bool relevantChanged = false;
    for (const QString& low : m_docIdentsLower) {
        const auto oldIt = m_liveValues.constFind(low);
        const auto newIt = values.constFind(low);
        const bool hasOld = (oldIt != m_liveValues.constEnd());
        const bool hasNew = (newIt != values.constEnd());
        if (hasOld != hasNew || (hasOld && *oldIt != *newIt)) {
            relevantChanged = true;
            break;
        }
    }
    m_liveValues = values;
    if (relevantChanged)
        viewport()->update();
}

void StEditor::paintEvent(QPaintEvent* e)
{
    QPlainTextEdit::paintEvent(e);
    if (m_liveValues.isEmpty())
        return;
    if (m_identCacheDirty)
        rebuildIdentCache();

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
            const int bnum = block.blockNumber();
            if (bnum >= 0 && bnum < m_blockIdents.size()) {
                QStringList chips;
                for (const auto& pair : m_blockIdents[bnum]) {
                    const auto vit = m_liveValues.constFind(pair.second);
                    if (vit == m_liveValues.constEnd())
                        continue;
                    chips.append(pair.first + QStringLiteral(" = ") + *vit);
                    if (chips.size() >= 6)
                        break;
                }
                if (!chips.isEmpty()) {
                    const QString lineText = block.text();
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
        }
        block = block.next();
    }
}

void StEditor::onSidebarClicked(int line, bool onBreakpointColumn)
{
    if (!onBreakpointColumn || !m_breakpointsEnabled || line <= 0) return;
    SetBreakpoint(line, !m_breakpoints.contains(line));
}

void StEditor::appendBracketHighlights(QList<QTextEdit::ExtraSelection>& sels,
                                       bool dark) const
{
    const QTextCursor tc = textCursor();
    if (tc.isNull() || tc.hasSelection()) return;
    const QString text = toPlainText();
    const int n = text.size();
    if (n == 0 || n > 65536) return;

    auto isBracket = [](QChar c) {
        return c == '(' || c == ')' || c == '[' || c == ']';
    };
    const int cur = tc.position();
    if (cur < 0 || cur > n) return;
    int target = -1;
    if (cur < n && isBracket(text[cur])) target = cur;
    else if (cur > 0 && isBracket(text[cur - 1])) target = cur - 1;
    if (target < 0) return;

    // 单遍前向词法扫描：严格跳过 //、嵌套 (* ... *) 与单/双引号字符串
    bool inSingle = false;
    bool inDouble = false;
    bool inLineCmt = false;
    int blockDepth = 0;
    bool targetInCode = false;
    int matchPos = -1;
    QVector<QPair<QChar, int>> stack;
    for (int i = 0; i < n; ++i) {
        const QChar ch = text[i];
        const QChar next = (i + 1 < n) ? text[i + 1] : QChar();
        if (inLineCmt) {
            if (ch == '\n') inLineCmt = false;
            continue;
        }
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
        if (ch == '/' && next == '/') { inLineCmt = true; ++i; continue; }
        if (ch == '(' && next == '*') { ++blockDepth; ++i; continue; }
        if (ch == '\'') { inSingle = true; continue; }
        if (ch == '"') { inDouble = true; continue; }

        if (i == target) targetInCode = true;
        if (ch == '(' || ch == '[') {
            stack.push_back({ch, i});
        } else if (ch == ')' || ch == ']') {
            const QChar want = (ch == ')') ? QLatin1Char('(') : QLatin1Char('[');
            if (!stack.isEmpty() && stack.last().first == want) {
                const int openPos = stack.last().second;
                stack.pop_back();
                if (openPos == target) matchPos = i;
                else if (i == target) matchPos = openPos;
            }
        }
    }
    if (!targetInCode) return;

    auto addCharSel = [&](int pos, const QColor& bg) {
        QTextEdit::ExtraSelection es;
        es.format.setBackground(bg);
        es.format.setFontWeight(QFont::Bold);
        QTextCursor c(document());
        c.setPosition(pos);
        c.setPosition(pos + 1, QTextCursor::KeepAnchor);
        es.cursor = c;
        sels.append(es);
    };
    if (matchPos >= 0) {
        const QColor bg = dark ? QColor(86, 156, 214, 80) : QColor(9, 105, 218, 58);
        addCharSel(target, bg);
        addCharSel(matchPos, bg);
    } else {
        const QColor errBg = dark ? QColor(244, 71, 71, 85) : QColor(207, 34, 46, 58);
        addCharSel(target, errBg);
    }
}

void StEditor::appendSameWordHighlights(QList<QTextEdit::ExtraSelection>& sels,
                                        bool dark) const
{
    const QTextCursor tc = textCursor();
    if (tc.isNull()) return;
    QString word;
    if (tc.hasSelection()) {
        const QString sel = tc.selectedText();
        if (sel.size() < 2 || sel.size() > 80 || sel.at(0).isDigit()) return;
        for (QChar c : sel)
            if (!IsWordChar(c)) return;
        word = sel;
    } else {
        if (isInsideCommentOrString(tc.position())) return;
        word = identAtCursor(tc);
        if (word.size() < 2) return;
        static const QSet<QString> kSkipKw = [] {
            QSet<QString> s;
            for (const QString& kw : StKeywords()) s.insert(kw.toUpper());
            return s;
        }();
        if (kSkipKw.contains(word.toUpper())) return;
    }

    const QString text = toPlainText();
    const int n = text.size();
    if (n == 0 || n > 65536) return;

    bool inSingle = false;
    bool inDouble = false;
    bool inLineCmt = false;
    int blockDepth = 0;
    QVector<QPair<int, int>> hits;
    hits.reserve(16);
    for (int i = 0; i < n; ++i) {
        const QChar ch = text[i];
        const QChar next = (i + 1 < n) ? text[i + 1] : QChar();
        if (inLineCmt) {
            if (ch == '\n') inLineCmt = false;
            continue;
        }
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
        if (ch == '/' && next == '/') { inLineCmt = true; ++i; continue; }
        if (ch == '(' && next == '*') { ++blockDepth; ++i; continue; }
        if (ch == '\'') { inSingle = true; continue; }
        if (ch == '"') { inDouble = true; continue; }

        if (IsWordChar(ch)) {
            int j = i + 1;
            while (j < n && IsWordChar(text[j])) ++j;
            if (j - i == word.size() &&
                QStringView(text).mid(i, j - i).compare(word, Qt::CaseInsensitive) == 0) {
                hits.push_back({i, j});
                if (hits.size() >= 200) break;
            }
            i = j - 1;
        }
    }
    if (hits.size() < 2) return;

    const QColor bg = dark ? QColor(90, 180, 250, 38) : QColor(9, 105, 218, 28);
    for (const auto& h : hits) {
        QTextEdit::ExtraSelection es;
        es.format.setBackground(bg);
        QTextCursor c(document());
        c.setPosition(h.first);
        c.setPosition(h.second, QTextCursor::KeepAnchor);
        es.cursor = c;
        sels.append(es);
    }
}

void StEditor::updatePauseHighlight()
{
    QList<QTextEdit::ExtraSelection> sels;
    const bool dark = palette().color(QPalette::Base).lightness() < 128;
    // 现代 IDE 当前行微高亮（不抢断点/暂停行视觉）
    if (!isReadOnly() && !textCursor().isNull()) {
        QTextEdit::ExtraSelection curSel;
        curSel.format.setBackground(dark ? QColor(255, 255, 255, 11)
                                         : QColor(9, 105, 218, 12));
        curSel.format.setProperty(QTextFormat::FullWidthSelection, true);
        curSel.cursor = textCursor();
        curSel.cursor.clearSelection();
        sels.append(curSel);
    }
    // 同词出现高亮 + 配对括号高亮
    appendSameWordHighlights(sels, dark);
    appendBracketHighlights(sels, dark);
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
    const QString text = toPlainText();
    const int pos = qBound(0, textCursor().position(), int(text.size()));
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
        // 先清前缀再换词表：避免 setStringList 触发 modelReset 时仍用上一次的旧前缀过滤出 0 项，
        // 导致 Qt QCompleter 隐藏/失效随后弹出的成员补全窗口。
        m_completer->setCompletionPrefix(QString());
        m_model->setStringList(*members);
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
            m_completer->setCompletionPrefix(QString());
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
    m_completer->setCompletionPrefix(QString());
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
                m_completer->setCompletionPrefix(QString());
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

// 暂停行箭头：形制照 VS Code 调试器的"当前栈帧"标记（codicon debug-stackframe）
// —— 平背、右指的描边箭头。设计稿 0..16 单位，外轮廓是"标签"形，内轮廓
// 内缩 1 单位，靠奇偶填充规则挖空成描边。整份路径与绘图无关，静态建一次。
static const QPainterPath& VsCodeStackFrameArrow()
{
    static const QPainterPath path = [] {
        QPainterPath p;
        p.setFillRule(Qt::OddEvenFill);
        // 外轮廓
        p.moveTo(8.879, 14.0);
        p.lineTo(5.0, 14.0);
        p.cubicTo(3.897, 14.0, 3.0, 13.103, 3.0, 12.0);
        p.lineTo(3.0, 4.0);
        p.cubicTo(3.0, 2.897, 3.897, 2.0, 5.0, 2.0);
        p.lineTo(8.879, 2.0);
        p.cubicTo(9.405, 2.0, 9.921, 2.213, 10.293, 2.586);
        p.lineTo(14.505, 6.798);
        p.cubicTo(14.826, 7.119, 15.003, 7.546, 15.003, 8.0);
        p.cubicTo(15.003, 8.454, 14.826, 8.881, 14.505, 9.202);
        p.lineTo(10.293, 13.414);
        p.cubicTo(9.921, 13.787, 9.405, 14.0, 8.879, 14.0);
        p.closeSubpath();
        // 内轮廓（挖空 -> 描边）
        p.moveTo(5.0, 3.0);
        p.cubicTo(4.449, 3.0, 4.0, 3.449, 4.0, 4.0);
        p.lineTo(4.0, 12.0);
        p.cubicTo(4.0, 12.551, 4.449, 13.0, 5.0, 13.0);
        p.lineTo(8.879, 13.0);
        p.cubicTo(9.142, 13.0, 9.4, 12.893, 9.586, 12.707);
        p.lineTo(13.798, 8.495);
        p.cubicTo(13.93, 8.363, 14.003, 8.187, 14.003, 8.0);
        p.cubicTo(14.003, 7.813, 13.93, 7.637, 13.798, 7.505);
        p.lineTo(9.586, 3.293);
        p.cubicTo(9.4, 3.107, 9.142, 3.0, 8.879, 3.0);
        p.lineTo(5.0, 3.0);
        p.closeSubpath();
        return p;
    }();
    return path;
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
            // 断点：红色实心圆。暂停行不画 —— 箭头与圆点共用这 18px 标记列，
            // 描边箭头的空心处套着实心圆会糊成一团；暂停行的黄底已足以说明
            // "停在这里"，圆点等继续执行后自然回来。
            if (line == pauseLine) {
                // 暂停行：VS Code 调试器的"当前栈帧"箭头（平背 + 右指的描边
                // 标签形）。16 单位设计稿按行高等比缩放、水平居中于标记列；
                // 视觉盒 3..15 / 2..14，描边靠路径奇偶填充挖空。
                const qreal scale = fm.height() / 16.0;
                const qreal cy = y + fm.height() / 2.0;
                QTransform tr;
                tr.translate(0.0, cy - 8.0 * scale);
                tr.scale(scale, scale);
                p.setPen(Qt::NoPen);
                p.setBrush(Canvas::Color(Canvas::Sidebar, Canvas::SbPause));
                p.drawPath(tr.map(VsCodeStackFrameArrow()));
            } else if (editor_->HasBreakpoint(line)) {
                p.setBrush(Canvas::Color(Canvas::Sidebar, Canvas::SbBreakpoint));
                p.setPen(Qt::NoPen);
                p.drawEllipse(4, y + (fm.height() - 10) / 2, 10, 10);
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
