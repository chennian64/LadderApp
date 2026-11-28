#include "FindReplaceDialog.h"
#include "Theme.h"

#include "maincontrols.h"   // LD 图形页目标：LdFind / LdReplace*

#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSettings>
#include <QTextBlock>
#include <QVBoxLayout>

namespace {
// 一次"全部替换"最多走这么多处。替换文本里含被替换文本时本不会死循环
//（每次都从插入点之后继续），但正则 + 零宽匹配能造出原地不动的情形，
// 留个上限比让界面冻住好。
constexpr int kReplaceAllLimit = 10000;

// 匹配选项的落盘键：与「工具→选项」页共用
const char kKeyCase[] = "find/caseSensitive";
const char kKeyWord[] = "find/wholeWords";
const char kKeyRegex[] = "find/regex";
}

FindReplaceDialog::FindReplaceDialog(QWidget* parent) : MDialog(parent)
{
    setWindowTitle(tr("查找/替换"));
    setModal(false);
    setAttribute(Qt::WA_DeleteOnClose, false);

    m_find = new QLineEdit(this);
    m_find->setClearButtonEnabled(true);
    m_find->setPlaceholderText(tr("要查找的文本（或正则表达式）"));
    m_repl = new QLineEdit(this);
    m_repl->setClearButtonEnabled(true);
    m_repl->setPlaceholderText(tr("替换为（留空 = 删除匹配文本）"));

    auto mkBtn = [this](const QString& text, const QString& tip) {
        auto* b = new QPushButton(text, this);
        b->setToolTip(tip);
        return b;
    };
    m_prevBtn = mkBtn(tr("上一个"), tr("向上查找（Shift+Return）"));
    m_nextBtn = mkBtn(tr("下一个"), tr("向下查找（Return）"));
    m_replBtn = mkBtn(tr("替换"), tr("替换当前命中项并跳到下一个"));
    m_replAllBtn = mkBtn(tr("全部替换"), tr("在整篇文本里替换所有命中项（一次撤销）"));
    // Stable, text-independent anchors for probes/tests: button captions are
    // translated (en "Next" / "Replace All"), so lookups must not match on text.
    m_nextBtn->setObjectName(QStringLiteral("frNextBtn"));
    m_replAllBtn->setObjectName(QStringLiteral("frReplAllBtn"));

    m_case = new QCheckBox(tr("区分大小写"), this);
    m_word = new QCheckBox(tr("全字匹配"), this);
    m_regex = new QCheckBox(tr("正则表达式"), this);
    const QSettings s;
    m_case->setChecked(s.value(QLatin1String(kKeyCase), false).toBool());
    m_word->setChecked(s.value(QLatin1String(kKeyWord), false).toBool());
    m_regex->setChecked(s.value(QLatin1String(kKeyRegex), false).toBool());
    for (QCheckBox* c : { m_case, m_word, m_regex }) {
        connect(c, &QCheckBox::toggled, this, [this] {
            persistOptions();
            m_result->clear();
        });
    }

    m_result = new QLabel(this);
    m_result->setObjectName(QStringLiteral("hintLabel"));
    m_result->setWordWrap(true);

    auto* grid = new QGridLayout;
    grid->addWidget(new QLabel(tr("查找内容"), this), 0, 0);
    grid->addWidget(m_find, 0, 1);
    grid->addWidget(m_prevBtn, 0, 2);
    grid->addWidget(m_nextBtn, 0, 3);
    grid->addWidget(new QLabel(tr("替换为"), this), 1, 0);
    grid->addWidget(m_repl, 1, 1);
    grid->addWidget(m_replBtn, 1, 2);
    grid->addWidget(m_replAllBtn, 1, 3);

    auto* opts = new QHBoxLayout;
    opts->addWidget(m_case);
    opts->addWidget(m_word);
    opts->addWidget(m_regex);
    opts->addStretch();

    auto* lay = new QVBoxLayout;
    lay->addLayout(grid);
    lay->addLayout(opts);
    lay->addWidget(m_result);
    setContentLayout(lay);

    connect(m_nextBtn, &QPushButton::clicked, this, &FindReplaceDialog::findNext);
    connect(m_prevBtn, &QPushButton::clicked, this, &FindReplaceDialog::findPrev);
    connect(m_replBtn, &QPushButton::clicked, this, &FindReplaceDialog::replaceOne);
    connect(m_replAllBtn, &QPushButton::clicked, this, &FindReplaceDialog::replaceAll);
    // Return = 下一个，Shift+Return = 上一个（在两个输入框里都成立）
    connect(m_find, &QLineEdit::returnPressed, this, &FindReplaceDialog::findNext);
    connect(m_repl, &QLineEdit::returnPressed, this, &FindReplaceDialog::replaceOne);
    m_find->installEventFilter(this);
    m_repl->installEventFilter(this);

    resize(430, 210);
}

bool FindReplaceDialog::eventFilter(QObject* watched, QEvent* ev)
{
    // QLineEdit 自己吃掉 Return，拿不到 Shift 修饰位；这里在按键阶段拦下
    // Shift+Return 改走"上一个"。
    if (ev->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(ev);
        if (ke->key() == Qt::Key_Return &&
            (ke->modifiers() & Qt::ShiftModifier) != 0 &&
            (watched == m_find || watched == m_repl)) {
            findPrev();
            return true;
        }
        if (ke->key() == Qt::Key_Escape) {
            hide();
            return true;
        }
    }
    return MDialog::eventFilter(watched, ev);
}

void FindReplaceDialog::SetTarget(QPlainTextEdit* edit)
{
    m_edit = edit;
    m_ld.clear();   // 文本/LD 两类目标互斥
}

void FindReplaceDialog::SetLdTarget(MainControl* ld)
{
    m_ld = ld;
    m_edit.clear();
}

bool FindReplaceDialog::Open(bool replaceMode)
{
    if (m_edit == nullptr && m_ld == nullptr) return false;
    const bool readOnly =
        (m_edit != nullptr && m_edit->isReadOnly()) ||
        (m_ld != nullptr && (m_ld->IsMonitor() || m_ld->IsSimulate()));
    const bool allowReplace = replaceMode && !readOnly;
    m_replaceMode = allowReplace;
    m_repl->setEnabled(allowReplace);
    m_replBtn->setEnabled(allowReplace);
    m_replAllBtn->setEnabled(allowReplace);
    m_result->clear();
    if (replaceMode && readOnly)
        say(tr("当前页面处于只读/运行态，仅支持查找，不可替换"), true);
    // 选中了文本就拿它当查找词：在代码里选中一个变量名再按 Ctrl+F，
    // 期望是"找这个名字"，而不是弹出一个空框让人重打一遍。
    // LD 目标没有文本选区可读，跳过预填。
    if (m_edit != nullptr) {
        const QString sel = m_edit->textCursor().selectedText();
        if (!sel.isEmpty() && !sel.contains(QChar(QLatin1Char('\n'))) && sel.size() <= 128)
            m_find->setText(sel);
    }
    show();
    raise();
    m_find->setFocus();
    m_find->selectAll();
    return true;
}

bool FindReplaceDialog::CaseSensitive() const { return m_case->isChecked(); }
bool FindReplaceDialog::WholeWords() const { return m_word->isChecked(); }
bool FindReplaceDialog::Regex() const { return m_regex->isChecked(); }

void FindReplaceDialog::SetMatchOptions(bool cs, bool word, bool rx)
{
    m_case->setChecked(cs);
    m_word->setChecked(word);
    m_regex->setChecked(rx);
}

void FindReplaceDialog::persistOptions()
{
    QSettings s;
    s.setValue(QLatin1String(kKeyCase), m_case->isChecked());
    s.setValue(QLatin1String(kKeyWord), m_word->isChecked());
    s.setValue(QLatin1String(kKeyRegex), m_regex->isChecked());
}

QTextCursor FindReplaceDialog::FindOne(QTextDocument* doc, const QString& term,
                                       const QTextCursor& from, bool backward,
                                       bool* badRegex) const
{
    if (badRegex != nullptr) *badRegex = false;
    QTextDocument::FindFlags f;
    if (m_case->isChecked()) f |= QTextDocument::FindCaseSensitively;
    if (m_word->isChecked()) f |= QTextDocument::FindWholeWords;
    if (backward) f |= QTextDocument::FindBackward;
    if (!m_regex->isChecked()) return doc->find(term, from, f);
    // 正则走另一个重载：Qt 的 RegExpOption 里只有"关掉大小写敏感"这一侧的开关，
    // 所以不区分大小写时才置 CaseInsensitiveOption
    const auto opt = m_case->isChecked() ? QRegularExpression::NoPatternOption
                                         : QRegularExpression::CaseInsensitiveOption;
    const QRegularExpression re(term, opt);
    if (!re.isValid()) {
        if (badRegex != nullptr) *badRegex = true;
        return QTextCursor();
    }
    return doc->find(re, from, f);
}

void FindReplaceDialog::say(const QString& text, bool warn)
{
    m_result->setText(text);
    m_result->setStyleSheet(
        warn ? QStringLiteral("color:%1; font-weight:600;")
                   .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Warning))
             : QString());
}

void FindReplaceDialog::findNext() { doFind(false); }
void FindReplaceDialog::findPrev() { doFind(true); }

void FindReplaceDialog::doFind(bool backward)
{
    const QString term = m_find->text();
    if (term.isEmpty()) { say(tr("查找内容为空")); return; }

    // LD 图形页目标：命中即选中该元件并滚到可见（对话框自己不滚画布，
    // MainControl::LdFind 已处理），绕回语义一致
    if (MainControl* ld = m_ld.data()) {
        if (ld->LdFind(term, m_case->isChecked(), m_regex->isChecked(),
                       m_word->isChecked(), !backward))
            say(tr("已定位到“%1”").arg(term));
        else
            say(tr("未找到“%1”").arg(term));
        return;
    }

    QPlainTextEdit* ed = m_edit.data();
    if (ed == nullptr) { say(tr("当前页没有可查找的文本"), true); return; }

    QTextDocument* doc = ed->document();
    const QTextCursor cur = ed->textCursor();
    // 从选区**外沿**起算：命中项正是当前选区时，原地再找一次返回的还是同一处，
    // 于是"按下一个没反应"。
    const int from = backward ? cur.selectionStart() : cur.selectionEnd();
    bool badRegex = false;
    QTextCursor start(doc);
    start.setPosition(from);   // QTextCursor 没有 (doc, pos) 的公有构造，只能后设
    QTextCursor hit = FindOne(doc, term, start, backward, &badRegex);
    if (badRegex) { say(tr("查找内容不是合法正则表达式"), true); return; }
    bool wrapped = false;
    if (hit.isNull()) {
        // 绕回：正向回到篇首、反向回到篇尾（CODESYS/VS 都是这个口径）
        QTextCursor wrap(doc);
        wrap.movePosition(backward ? QTextCursor::End : QTextCursor::Start);
        hit = FindOne(doc, term, wrap, backward, nullptr);
        wrapped = true;
    }
    if (hit.isNull()) {
        say(tr("未找到“%1”").arg(term));
        return;
    }
    ed->setTextCursor(hit);
    ed->centerCursor();
    ed->setFocus();
    say(wrapped ? tr("已绕到文末继续，定位到“%1”").arg(term)
                : tr("已定位到“%1”").arg(term));
}

void FindReplaceDialog::replaceOne()
{
    const QString term = m_find->text();
    if (term.isEmpty()) { say(tr("查找内容为空")); return; }

    if (MainControl* ld = m_ld.data()) {
        if (ld->IsMonitor() || ld->IsSimulate()) {
            say(tr("运行/监视态下不可替换梯形图操作数"), true);
            return;
        }
        // LD："替换" = 推进游标到下一处命中并当场改写（图形页没有文本选区，
        // "看到才换"的口径落不了地）；-1 = 没有命中，0 = 命中但不可写
        const int r = ld->LdReplaceOne(term, m_repl->text(),
                                       m_case->isChecked(), m_word->isChecked());
        if (r < 0)
            say(tr("未找到“%1”").arg(term));
        else if (r == 0)
            say(tr("该命中项当前不可替换（元件被折叠），已定位"));
        else
            say(tr("已替换 1 处"));
        return;
    }

    QPlainTextEdit* ed = m_edit.data();
    if (ed == nullptr) { say(tr("当前页没有可替换的文本"), true); return; }
    if (ed->isReadOnly()) { say(tr("当前文档处于只读状态，不可替换"), true); return; }

    const QTextCursor cur = ed->textCursor();
    // 当前选区按当前匹配选项（大小写/全字/正则）恰好是命中项 -> 就地替换；
    // 否则只定位不替换（免得把用户没看到的一处悄悄改掉）
    if (cur.hasSelection()) {
        QTextCursor probe(ed->document());
        probe.setPosition(cur.selectionStart());
        bool badRegex = false;
        const QTextCursor hit = FindOne(ed->document(), term, probe, false, &badRegex);
        if (badRegex) { say(tr("查找内容不是合法正则表达式"), true); return; }
        if (!hit.isNull() &&
            hit.selectionStart() == cur.selectionStart() &&
            hit.selectionEnd() == cur.selectionEnd()) {
            QTextCursor c = cur;
            c.insertText(m_repl->text());
            ed->setTextCursor(c);
            say(tr("已替换 1 处"));
        }
    }
    doFind(false);
}

void FindReplaceDialog::replaceAll()
{
    const QString term = m_find->text();
    if (term.isEmpty()) { say(tr("查找内容为空")); return; }

    if (MainControl* ld = m_ld.data()) {
        if (ld->IsMonitor() || ld->IsSimulate()) {
            say(tr("运行/监视态下不可替换梯形图操作数"), true);
            return;
        }
        // LD 的全替换走实参表遍历（不支持正则——字段文本改写是字面替换）；
        // 勾着正则时明说，别让人以为正则生效了
        if (m_regex->isChecked()) {
            say(tr("LD 页的替换暂不支持正则表达式"), true);
            return;
        }
        const int n = ld->LdReplaceAll(term, m_repl->text(),
                                       m_case->isChecked(), m_word->isChecked());
        if (n == 0)
            say(tr("未找到“%1”，没有替换").arg(term));
        else
            say(tr("已替换 %1 处（Ctrl+Z 一次撤销全部）").arg(n));
        return;
    }

    QPlainTextEdit* ed = m_edit.data();
    if (ed == nullptr) { say(tr("当前页没有可替换的文本"), true); return; }
    if (ed->isReadOnly()) { say(tr("当前文档处于只读状态，不可替换"), true); return; }

    QTextDocument* doc = ed->document();
    const QString repl = m_repl->text();
    {
        // 先验一次正则合法性：非法就别开撤销块（开了又中途 return 会留下一段
        // 没有结尾的编辑块）
        bool bad = false;
        FindOne(doc, term, QTextCursor(doc), false, &bad);
        if (bad) { say(tr("查找内容不是合法正则表达式"), true); return; }
    }
    // 整篇替换从篇首起算，与用户当前选区无关
    QTextCursor cursor(doc);
    cursor.beginEditBlock();
    int n = 0;
    while (n < kReplaceAllLimit) {
        QTextCursor hit = FindOne(doc, term, cursor, false, nullptr);
        if (hit.isNull()) break;
        hit.insertText(repl);
        cursor = hit;   // 从替换文本末尾继续：替换词含被替换词时也不会原地打转
        ++n;
    }
    cursor.endEditBlock();
    if (n == 0)
        say(tr("未找到“%1”，没有替换").arg(term));
    else
        say(tr("已替换 %1 处（Ctrl+Z 一次撤销全部）").arg(n));
    ed->setFocus();
}
