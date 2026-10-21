#include "MessagePanel.h"

#include "DiagI18n.h"

#include <QComboBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
const int kRolePou = Qt::UserRole;
const int kRoleLine = Qt::UserRole + 1;
const int kRoleElement = Qt::UserRole + 2;   // SFC 画布元素 id
const int kRoleSev = Qt::UserRole + 3;       // Severity（统计条数用，不靠图标字符认）
const int kRoleCat = Qt::UserRole + 4;       // Category（编译 / 预检）

// 严重性圆徽章配色：取自对侧实机截图（2026-10-17 E8）。CriticalError 一档
// 底账只给了画布底色（Red），图标色比 Error 更深一档以区分，形状同为 ✕。
QColor SeverityFill(int sev)
{
    switch (sev) {
    case MessagePanel::Warning: return QColor(0xFF, 0xC5, 0x00);        // 黄
    case MessagePanel::Error: return QColor(0xE8, 0x11, 0x23);          // 红
    case MessagePanel::CriticalError: return QColor(0x8E, 0x00, 0x08);  // 暗红
    default: return QColor(0x00, 0x78, 0xD7);                           // 蓝
    }
}

// 画一枚实心圆 + 居中白色（黄底用黑字，保证对比）字形的徽章。
// scale=1 画 16px、scale=2 画 32px，两枚都挂进 QIcon，HiDPI 下不糊。
QPixmap DrawBadge(int sev, int scale)
{
    const int side = 16 * scale;
    QPixmap px(side, side);
    px.fill(Qt::transparent);
    QPainter p(&px);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(SeverityFill(sev));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QRectF(1.0 * scale, 1.0 * scale, 14.0 * scale, 14.0 * scale));
    p.setPen(sev == MessagePanel::Warning ? QColor(0x1A, 0x1A, 0x1A) : Qt::white);
    QFont f = p.font();
    f.setPixelSize(9 * scale);
    f.setBold(true);
    p.setFont(f);
    const QChar glyph = sev == MessagePanel::Warning  ? QChar('!')
                      : (sev == MessagePanel::Info) ? QChar('i')
                                                    : QChar(0x2715);  // ✕
    p.drawText(QRectF(0, -0.5 * scale, side, side), Qt::AlignCenter, QString(glyph));
    p.end();
    return px;
}
}  // namespace

MessagePanel::MessagePanel(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(2, 2, 2, 2);
    lay->setSpacing(2);

    buildFilterBar();
    lay->addLayout(m_filterLayout);

    m_tree = new QTreeWidget(this);
    // 列：描述｜工程｜对象｜位置（对侧实机截图的列头原文）。严重性图标嵌在
    // 「描述」单元格左缘，不单设图标列。
    m_tree->setColumnCount(4);
    m_tree->setHeaderLabels(QStringList() << tr("描述") << tr("工程") << tr("对象")
                                          << tr("位置"));
    m_tree->setRootIsDecorated(false);
    m_tree->setUniformRowHeights(true);
    m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tree->setFrameShape(QFrame::NoFrame);
    // 消息列自适应；工程/对象/位置固定（否则长消息会把定位信息挤出可视区）
    m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int c = 1; c < 4; ++c) {
        m_tree->header()->setSectionResizeMode(c, QHeaderView::Fixed);
        m_tree->setColumnWidth(c, c == 3 ? 64 : 96);
    }
    m_tree->setIndentation(0);   // 图标紧贴单元格左缘，与对侧截图一致
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem* it, int) {
        if (it == nullptr) return;
        const QString pou = it->data(0, kRolePou).toString();
        const int line = it->data(0, kRoleLine).toInt();
        const QString element = it->data(0, kRoleElement).toString();
        // SFC 的诊断行号恒 0，靠 element 定位到画布图元
        if (!pou.isEmpty() && (line > 0 || !element.isEmpty()))
            emit jumpRequested(pou, line, element);
    });
    lay->addWidget(m_tree, 1);
}

void MessagePanel::buildFilterBar()
{
    m_filterLayout = new QHBoxLayout();
    m_filterLayout->setSpacing(4);

    // 类别下拉：对侧这个位置是个下拉框（截图里当前值"编译"），不是列
    m_catFilter = new QComboBox(this);
    m_catFilter->addItem(tr("全部"), -1);
    m_catFilter->addItem(CategoryName(Compile), int(Compile));
    m_catFilter->addItem(CategoryName(Precompile), int(Precompile));
    m_catFilter->setToolTip(tr("按消息类别筛选：编译 / 预检（F7 检查）"));
    m_catFilter->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_catFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { applyFilters(); });
    m_filterLayout->addWidget(m_catFilter);

    // 三个带条数的严重性按钮：图标与行内徽章同款，文案「N 个错误」等
    auto mkSeverityButton = [this](Severity sev, const QString& what) {
        auto* b = new QToolButton(this);
        b->setCheckable(true);
        b->setChecked(true);
        b->setAutoRaise(false);
        b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
        b->setIcon(severityIcon(sev));
        b->setToolTip(tr("显示/隐藏「%1」类消息").arg(what));
        b->setProperty("sev", int(sev));
        connect(b, &QToolButton::toggled, this, [this, sev](bool on) {
            if (sev == Warning) m_showWarning = on;
            else if (sev == Info) m_showInfo = on;
            else m_showError = on;
            applyFilters();
        });
        return b;
    };
    m_btnError = mkSeverityButton(Error, tr("错误"));
    m_btnWarning = mkSeverityButton(Warning, tr("警告"));
    m_btnInfo = mkSeverityButton(Info, tr("消息"));
    m_filterLayout->addWidget(m_btnError);
    m_filterLayout->addWidget(m_btnWarning);
    m_filterLayout->addWidget(m_btnInfo);

    m_filterLayout->addStretch(1);

    // 对侧筛选条右端两颗 ✕：第一颗清空消息；第二颗（带斜刺）单张截图定不了
    // 确切语义，按"重置筛选"实现（类别回全部 + 三档全点亮）
    m_btnClear = new QToolButton(this);
    m_btnClear->setText(QString(QChar(0x2715)));
    m_btnClear->setAutoRaise(true);
    m_btnClear->setToolTip(tr("清空消息列表"));
    connect(m_btnClear, &QToolButton::clicked, this, &MessagePanel::Clear);
    m_filterLayout->addWidget(m_btnClear);

    m_btnReset = new QToolButton(this);
    m_btnReset->setText(QString(QChar(0x2715)));
    m_btnReset->setAutoRaise(true);
    m_btnReset->setToolTip(tr("重置筛选：显示全部类别与严重度"));
    connect(m_btnReset, &QToolButton::clicked, this, [this] {
        m_showError = m_showWarning = m_showInfo = true;
        m_btnError->setChecked(true);
        m_btnWarning->setChecked(true);
        m_btnInfo->setChecked(true);
        m_catFilter->setCurrentIndex(0);
        applyFilters();
    });
    m_filterLayout->addWidget(m_btnReset);
}

QIcon MessagePanel::severityIcon(Severity sev)
{
    if (m_icons[sev].isNull()) {
        QIcon ic;
        ic.addPixmap(DrawBadge(sev, 1));
        ic.addPixmap(DrawBadge(sev, 2));
        m_icons[sev] = ic;
    }
    return m_icons[sev];
}

bool MessagePanel::navigable(QTreeWidgetItem* it) const
{
    if (it == nullptr) return false;
    const QString pou = it->data(0, kRolePou).toString();
    // 判据与双击跳转保持一致：没有 POU 归属的消息（"运行已停止"这类
    // 全局提示）F4 走到它身上只会原地不动，所以直接跳过
    return !pou.isEmpty() &&
           (it->data(0, kRoleLine).toInt() > 0 ||
            !it->data(0, kRoleElement).toString().isEmpty());
}

bool MessagePanel::StepToNext(bool backward)
{
    const int n = m_tree->topLevelItemCount();
    int step = backward ? -1 : 1;
    // 从"游标之后"开始找；游标无效时正向从首条、反向从末条起
    int i = m_navRow < 0 || m_navRow >= n ? (backward ? n : -1) : m_navRow;
    for (int k = 0; k < n; ++k) {
        i += step;
        if (i < 0) i = n - 1;
        else if (i >= n) i = 0;
        QTreeWidgetItem* it = m_tree->topLevelItem(i);
        if (it == nullptr || it->isHidden() || !navigable(it)) continue;
        m_navRow = i;
        m_tree->setCurrentItem(it);
        m_tree->scrollToItem(it, QAbstractItemView::PositionAtCenter);
        emit jumpRequested(it->data(0, kRolePou).toString(),
                           it->data(0, kRoleLine).toInt(),
                           it->data(0, kRoleElement).toString());
        return true;
    }
    return false;
}

void MessagePanel::AddMessage(Severity sev, const QString& text, const QString& pou,
                              int line, const QString& element, Category category)
{
    // Display-side English (i18n plan B): concatenated CJK diagnostics without a Qt base are replaced
    // here; en mode substitutes phrase by phrase, zh mode passes DiagI18n's empty table through
    // (identity, zero impact).
    const QString shown = DiagI18n::Translate(text);
    auto* it = new QTreeWidgetItem(m_tree);
    it->setText(0, shown);
    // 分级色按当前主题取：暗色用粉彩亮色，浅色用加深的对比色。
    // 两档错误的**底色**用对侧画布口径（Attrs.cs:118-122）：Error = LightPink 底黑字、
    // CriticalError = Red 底黑字 —— 严重度档数与配色都来自底账，不是自造的。
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    const bool critical = (sev == CriticalError);
    const bool error = (sev == Error || critical);
    QColor fg;
    if (critical) fg = QColor(dark ? 0xff : 0x00, dark ? 0xd9 : 0x00, dark ? 0xd9 : 0x00);
    else if (error) fg = QColor(dark ? 0xf1 : 0xc4, dark ? 0x6b : 0x31, dark ? 0x6b : 0x4b);
    else if (sev == Warning) fg = QColor(dark ? 0xe5 : 0xb0, dark ? 0xc0 : 0x6e, dark ? 0x7b : 0x00);
    else fg = QColor(dark ? 0x7b : 0x00, dark ? 0xc8 : 0x5a, dark ? 0x9e : 0xe5);
    if (error) {
        // 底账里的画布配色：LightPink / Red。列表行同样按这套上底色，黑字保持可读
        const QBrush bg(critical ? QColor(0xF4, 0x4B, 0x4B) : QColor(0xF3, 0xC8, 0xC8));
        for (int c = 0; c < 4; ++c) it->setBackground(c, bg);
        for (int c = 0; c < 4; ++c) it->setForeground(c, QBrush(QColor(0x1A, 0x1A, 0x1A)));
    } else {
        it->setForeground(0, fg);
    }
    // 严重性徽章嵌在「描述」单元格左缘（对侧实机截图口径），不再单设图标列
    it->setIcon(0, severityIcon(sev));
    // 位置列：ST/IL 给行号；SFC 没有源码行，把画布元素 id 放进来
    it->setText(1, m_projectName);
    it->setText(2, pou);
    it->setText(3, line > 0 ? QString::number(line) : element);
    it->setForeground(2, QColor(dark ? 0x9a : 0x77, dark ? 0xa0 : 0x7d, dark ? 0xa8 : 0x83));
    it->setData(0, kRolePou, pou);
    it->setData(0, kRoleLine, line);
    it->setData(0, kRoleElement, element);
    it->setData(0, kRoleSev, int(sev));
    it->setData(0, kRoleCat, int(category));
    applyFilters();
    m_tree->scrollToBottom();
}

QString MessagePanel::CategoryName(Category cat)
{
    return cat == Precompile ? QObject::tr("预检") : QObject::tr("编译");
}

int MessagePanel::CountBySeverity(Severity sev) const
{
    int n = 0;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* it = m_tree->topLevelItem(i);
        if (it != nullptr && it->data(0, kRoleSev).toInt() == int(sev)) ++n;
    }
    return n;
}

int MessagePanel::CountByCategory(Category cat) const
{
    int n = 0;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* it = m_tree->topLevelItem(i);
        if (it != nullptr && it->data(0, kRoleCat).toInt() == int(cat)) ++n;
    }
    return n;
}

int MessagePanel::MessageCount() const
{
    return m_tree->topLevelItemCount();
}

QString MessagePanel::MessageTextAt(int i) const
{
    QTreeWidgetItem* it = m_tree->topLevelItem(i);
    return it == nullptr ? QString() : it->text(0);
}

QString MessagePanel::SummaryText() const
{
    const int errN = CountBySeverity(Error) + CountBySeverity(CriticalError);
    const int warnN = CountBySeverity(Warning);
    const int infoN = CountBySeverity(Info);
    return QObject::tr("消息 - %1个错误，%2警告，%3条消息")
        .arg(errN).arg(warnN).arg(infoN);
}

void MessagePanel::SetProjectName(const QString& name)
{
    m_projectName = name;
    // 已入列的行要跟着改（工程名是装载时设的，之前可能已有消息）
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* it = m_tree->topLevelItem(i);
        if (it != nullptr) it->setText(1, m_projectName);
    }
}

void MessagePanel::applyFilters()
{
    const int cat = m_catFilter->currentData().toInt();   // -1 = 全部
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* it = m_tree->topLevelItem(i);
        if (it == nullptr) continue;
        const int sev = it->data(0, kRoleSev).toInt();
        const int icat = it->data(0, kRoleCat).toInt();
        // CriticalError 归"错误"那颗按钮管（对侧筛选条也只有错误/警告/消息三颗）
        const bool sevOn = sev >= int(Error) ? m_showError
                          : (sev == int(Warning) ? m_showWarning : m_showInfo);
        const bool catOn = (cat < 0 || icat == cat);
        it->setHidden(!(sevOn && catOn));
    }
    refreshFilterButtons();
    emitSummary();
}

void MessagePanel::refreshFilterButtons()
{
    // 条数按**当前类别筛选后的集合**算：对侧截图里切换"编译/预检"下拉时，
    // 三颗按钮上的数字跟着变
    const int cat = m_catFilter->currentData().toInt();
    int nErr = 0, nWarn = 0, nInfo = 0;
    for (int i = 0; i < m_tree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* it = m_tree->topLevelItem(i);
        if (it == nullptr || it->isHidden()) continue;
        const int sev = it->data(0, kRoleSev).toInt();
        const int icat = it->data(0, kRoleCat).toInt();
        if (cat >= 0 && icat != cat) continue;
        if (sev >= int(Error)) ++nErr;
        else if (sev == int(Warning)) ++nWarn;
        else ++nInfo;
    }
    m_btnError->setText(QObject::tr("%1 个错误").arg(nErr));
    m_btnWarning->setText(QObject::tr("%1 个警告").arg(nWarn));
    m_btnInfo->setText(QObject::tr("%1 个消息").arg(nInfo));
}

void MessagePanel::emitSummary()
{
    emit summaryChanged(SummaryText());
}

void MessagePanel::Clear()
{
    m_tree->clear();
    m_navRow = -1;   // 列表空了，F4 游标必须回零，否则下次从旧行号起走
    // 筛选状态保留（对侧清空消息不动筛选）；条数与摘要有变，刷一遍
    applyFilters();
}
