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

void StEditor::contextMenuEvent(QContextMenuEvent* e)
{
    // 标准菜单（剪切/复制/粘贴/全选/撤销重做）之外挂一条「运行到光标」：
    // 以右键处的光标行为准。先落光标再开菜单 —— 用户右键的那一行就是他心里
    // "跑到这儿"的那一行，沿用旧光标会停到别处去。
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

// 运行值芯片（CODESYS 在线式）：把值以"占真实宽度的正文"形式插到对应标识符
// 后面，后面的源码字符整体右移 —— 值有自己的位置，绝不覆盖任何源码字符。
// 帧内更新从基线源码整文重建（行数不变，断点/暂停行的文档行号保持有效）。

void StEditor::SetLiveValues(const QMap<QString, QString>& values)
{
    // 监控结束（空帧）：把正文还原成"没插过芯片"的原始源码
    if (values.isEmpty()) {
        if (m_monitoring) {
            // 芯片还原是视图层改写：block 掉 textChanged —— StPouEditor 把它转成
            // contentsChanged → setDirty(true)，于是每次退出监视都把工程莫名标脏
            // （远程调试还会因此作废下载镜像）。文档对象自身的信号不拦，高亮照常。
            const QSignalBlocker blockText(this);
            const QSignalBlocker blockScroll(verticalScrollBar());
            const int scroll = verticalScrollBar()->value();
            setPlainText(m_sourceText);
            verticalScrollBar()->setValue(scroll);
            m_monitoring = false;
            m_chipSpans.clear();
        }
        m_liveValues.clear();
        return;
    }

    // 首次进入监控：把当前正文存成基线（之后每帧都从基线重建）
    if (!m_monitoring) {
        m_sourceText = toPlainText();
        m_monitoring = true;
    }
    m_liveValues = values;

    // 从基线源码重建：在每个"有实时值"的标识符后面插入一段芯片正文
    QString rebuilt;
    QVector<QPair<int, int>> spans;
    BuildLiveText(m_sourceText, values, &rebuilt, &spans);
    if (rebuilt == toPlainText()) return;   // 值没变，不重写（省一次高亮重排）

    const QSignalBlocker blockText(this);   // 芯片插入不是源码改动，别发 textChanged
    const QSignalBlocker blockScroll(verticalScrollBar());
    const int scroll = verticalScrollBar()->value();

    QTextCursor cur(document());
    cur.beginEditBlock();
    cur.select(QTextCursor::Document);
    cur.insertText(rebuilt);                // 基线行数不变（芯片是行内的）
    cur.endEditBlock();

    m_chipSpans = spans;
    verticalScrollBar()->setValue(scroll);
    viewport()->update();                   // 芯片外观由 paintEvent 叠加绘制
}

// 从基线源码生成"插好芯片"的正文，并回填每段芯片在结果串里的 [start,end) 区间。
// 芯片文字只是普通正文（两侧各留一个空格做内边距），所以后面的源码字符被整体
// 右移，不存在"覆盖"——这正是"值单独占空间"的落点。芯片的外观（圆角底 + 字色）
// 由 paintEvent 叠画在这段正文之上，避开语法高亮器对字符格式的重写。
void StEditor::BuildLiveText(const QString& source,
                             const QMap<QString, QString>& values,
                             QString* out, QVector<QPair<int, int>>* spans)
{
    static const QRegularExpression idre(
        QStringLiteral("[A-Za-z_][A-Za-z0-9_]*"));
    out->clear();
    spans->clear();
    out->reserve(source.size() + values.size() * 8);

    int last = 0;
    auto it = idre.globalMatch(source);
    while (it.hasNext()) {
        const auto m = it.next();
        const QString id = m.captured(0);
        const auto vit = values.constFind(id);
        if (vit == values.constEnd()) continue;   // 没有值：原样保留

        out->append(source.mid(last, m.capturedEnd() - last));
        out->append(QLatin1Char(' '));
        const int start = out->size();
        out->append(*vit);
        const int end = out->size();
        out->append(QLatin1Char(' '));
        spans->append(qMakePair(start, end));
        last = m.capturedEnd();
    }
    out->append(source.mid(last));
}

// 芯片叠加绘制：把每段芯片正文的像素矩形找出来，画圆角底 + 值文字。
// 之所以用叠画而不是给字符套底色：正文里的语法高亮器（QSyntaxHighlighter）
// 每次变更都会整块重设字符格式，会把套上去的底色冲掉、并把值当数字着色
// —— 那是"颜色不对"的根因。叠画不受高亮器影响，配色只认 EditorSettings。
void StEditor::paintEvent(QPaintEvent* e)
{
    QPlainTextEdit::paintEvent(e);
    if (m_chipSpans.isEmpty()) return;

    const QColor bg = ladderapp::EditorSettings::Canvas::Color(
        ladderapp::EditorSettings::Canvas::Sidebar,
        ladderapp::EditorSettings::Canvas::SbChipBg);
    const QColor fg = ladderapp::EditorSettings::Canvas::Color(
        ladderapp::EditorSettings::Canvas::Sidebar,
        ladderapp::EditorSettings::Canvas::SbChipText);

    QPainter p(viewport());
    p.setRenderHint(QPainter::Antialiasing, true);
    QFont chipFont = font();
    chipFont.setPointSizeF(qMax(7.0, chipFont.pointSizeF() - 1.0));
    const QString text = toPlainText();   // 取一次，别在循环里反复整篇取词

    for (const auto& sp : m_chipSpans) {
        const int start = sp.first;
        const int end = sp.second;
        if (start >= end) continue;
        // 只画视口内可见的那几段：两端光标矩形都算出来（同段内即同行）
        QTextCursor cs(document());
        cs.setPosition(start);
        QTextCursor ce(document());
        ce.setPosition(end);
        const QRect rs = cursorRect(cs);
        const QRect re = cursorRect(ce);
        if (rs.top() != re.top()) continue;         // 跨行（理论不会）：跳过
        if (rs.top() > viewport()->height() || re.bottom() < 0) continue;  // 视口外

        QRectF chip(rs.left(), rs.top(),
                    qMax(0, re.left() - rs.left()), rs.height());
        chip.adjust(-3.0, -1.0, 3.0, 1.0);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(chip, 3, 3);

        p.setFont(chipFont);
        p.setPen(QPen(fg));
        p.drawText(chip, Qt::AlignCenter, text.mid(start, end - start));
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
    QStringList pool = StKeywords() + StTypes() + m_words;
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
    using namespace ladderapp::EditorSettings;
    QPainter p(this);
    const int bpColW = 18;
    // 行号栏底色（EditorSettings"行号栏与调试"组；断点列与行号列同底色，
    // 原来断点列略浅一档的区分取消了——少一个配置项，视觉差异本就极小）
    p.fillRect(rect(), Canvas::Color(Canvas::Sidebar, Canvas::SbLineBg));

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
