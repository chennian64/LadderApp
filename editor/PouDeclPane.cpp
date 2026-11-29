#include "PouDeclPane.h"
#include "AppIcons.h"
#include "EditorSettings.h"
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
    m_btnTable->setToolTip(tr("表格视图：声明表 + 运行期的值/准备值两列"));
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
    // 否则 表格/文本 两个视图间一切换字宽就跳。字体/缩进/换行走 EditorSettings
    // 并注册监听，设置变更即时跟随。
    m_envListenerId = ladderapp::EditorSettings::AddListener([this] {
        ladderapp::EditorSettings::ApplyTo(m_declText);
    });
    ladderapp::EditorSettings::ApplyTo(m_declText);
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
        if (m_view == 0) {
            // 表格 -> 文本的往返是确定性排版：生成出来跟现在一样就别动 —— 既不发
            // contentsChanged（宿主接的是 setDirty(true)），也不 setPlainText
            //（那会顺手清掉光标与撤销栈）。只有真的会变才改。
            const QString want = GenerateDeclText(m_table->Vars());
            if (m_declText->toPlainText() == want) return;
            m_declText->setPlainText(want);
        }
        emit contentsChanged();
    });
    connect(m_declText, &QPlainTextEdit::textChanged, this, [this] {
        if (!m_loading) emit contentsChanged();
    });
    // 表格「值」列改动 = 请求下装/强制该变量，转出给宿主（转给哪个运行时由
    // 宿主按当前运行态决定：在线引擎 / 本地调试器）。
    connect(m_table, &VarTableWidget::forceRequested, this,
            &PouDeclPane::forceRequested);
    // 名称列改名 -> 转给宿主做"顺带改引用"的重命名重构（本类只管声明文本，
    // 引用分布在别的 POU 的正文/图形里，够不着）。
    connect(m_table, &VarTableWidget::nameRenamed, this, &PouDeclPane::varRenamed);
    // 删行 -> 转给宿主做"删变量"重构（与改名同一时机：行已没、名单已定）。
    // 不改走 changed()：那条在改名路径上先于 nameRenamed 发，分不清"删了"与
    // "改名中途的旧名"（对齐文档 §6.2 的第一个坑）。
    connect(m_table, &VarTableWidget::variablesDeleted, this, &PouDeclPane::varsDeleted);
}

PouDeclPane::~PouDeclPane()
{
    if (m_envListenerId >= 0)
        ladderapp::EditorSettings::RemoveListener(m_envListenerId);
}

void PouDeclPane::SetTitle(const QString& text)
{
    // 只存基名，" 变量声明 / 变量监控"后缀由 applyTitle 按当前状态补 —— 切监控态
    // 时不必让调用方再设一次标题（原来后缀拼在调用点，切状态就无从改）。
    m_titleBase = text;
    applyTitle();
}

void PouDeclPane::applyTitle()
{
    if (m_title == nullptr) return;
    m_title->setText(m_titleBase
                     + (m_monitorMode ? tr(" 变量监控") : tr(" 变量声明")));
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
    m_readOnly = on;
    applyEditState();
}

// 源码视图的只读是两个来源的**并集**：调试会话（SetReadOnly）与运行监控态。
// 分开记、各自直接 setReadOnly 会互相踩：调试一停就把监控态的锁解了，
// 或者监控态一退就把调试的锁解了。
void PouDeclPane::applyEditState()
{
    m_declText->setReadOnly(m_readOnly || m_monitorMode);
    // 监控态下声明列已由 VarTableWidget::SetMonitorMode(true) 逐列只读，
    // 表格本体必须保持启用以便在「值」列输入强制值（ST 页签同时走 SetReadOnly(true)
    // 与 SetMonitorMode(true)，原实现 !m_readOnly 会把整个 ST 声明表禁掉）。
    m_table->setEnabled(!m_readOnly || m_monitorMode);
}

void PouDeclPane::SetMonitorMode(bool on)
{
    if (m_monitorMode == on) return;
    m_monitorMode = on;
    m_table->SetMonitorMode(on);
    applyTitle();
    // 运行中只能看表格：代码视图按钮禁用 + 强制切到表格。声明文本是权威存储，
    // 若不切过去，用户会在运行中改到 VAR..END_VAR 源码，改动既不落在表格、
    // 又和"运行中不改声明"的口径冲突（声明变更要停止->改->重新下载才生效）。
    if (on) {
        switchView(0);
    }
    applyEditState();
    m_btnText->setEnabled(!on);
    if (on)
        m_btnText->setToolTip(tr("运行模式下只能使用表格视图"));
    else
        m_btnText->setToolTip(tr("代码视图：VAR .. END_VAR 源码"));
}

void PouDeclPane::SetLiveValues(const std::map<std::string, long long>& numeric,
                                const std::map<std::string, std::string>& text)
{
    m_table->SetLiveValues(numeric, text);
}

void PouDeclPane::SetLiveValuesLowered(const QMap<QString, QString>& lowerVals)
{
    m_table->SetLiveValuesLowered(lowerVals);
}

void PouDeclPane::SetPrepared(const QString& name, const QString& value)
{
    m_table->SetPrepared(name, value);
}

void PouDeclPane::ClearPrepared()
{
    m_table->ClearPrepared();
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
    // 运行模式只能看表格：代码视图按钮已禁用，这里再兜一道，防止程序化
    // SetDeclView(1)（GotoDeclLine 之类）把源码视图顶到运行中的声明区上。
    if (which != 0 && m_monitorMode) return;
    if (which == m_view) return;
    // 原来无条件 emit contentsChanged()，而外部接的是 setDirty(true) —— 于是**点一下
    // 表格/代码视图切换按钮就把工程标脏**，哪怕一个字都没改，用户白白多一次保存。
    // 声明文本 <-> 声明表的往返（common::StDecl 的 Parse/Generate）是确定性的：
    //   · 切到代码视图(1)：表格 -> 文本，文本可能被重新排版，真的变了才标脏；
    //   · 切回表格视图(0)：文本 -> 表格，文本原样未动，表格只是文本的一个视图
    //     （未声明名检测读的也是 decl->Vars()，那里跟着变），不需要标脏。
    const QString before = m_declText->toPlainText();
    if (which == 0)
        m_table->SetVars(ParseDeclVars(m_declText->toPlainText()));
    else
        m_declText->setPlainText(GenerateDeclText(m_table->Vars()));
    m_view = which;
    m_declStack->setCurrentIndex(which);
    // 互斥按钮的选中态跟视图走（程序化切换 SetDeclView 也要同步）
    if (m_btnTable != nullptr) m_btnTable->setChecked(which == 0);
    if (m_btnText != nullptr) m_btnText->setChecked(which == 1);
    if (which == 1 && m_declText->toPlainText() != before)
        emit contentsChanged();   // 只有声明文本真的变了才通知外部标脏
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
