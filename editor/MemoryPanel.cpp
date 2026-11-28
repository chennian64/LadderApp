#include "MemoryPanel.h"

#include <QCheckBox>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStyle>
#include <QTabBar>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

#include "ladderapp/common/DirectAddr.hpp"

using namespace ladderapp;

namespace {

// 与 RuntimeEngine::ApplyMemoryConfig 同一套算法：IEC 宽度计量（给出"这区能放
// 多少个 INT"的直觉，而不是解释器内部 int64 槽的真实占用）。
long long IecBytes(const std::string& t) {
    std::string s;
    for (char c : t) s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (s == "BOOL" || s == "BIT" || s == "BYTE" || s == "SINT" || s == "USINT") return 1;
    if (s == "WORD" || s == "INT" || s == "UINT" || s == "TIME") return 2;
    if (s == "DWORD" || s == "DINT" || s == "UDINT" || s == "REAL" || s == "DATE") return 4;
    if (s == "LWORD" || s == "LINT" || s == "ULINT" || s == "LREAL" || s == "LDT") return 8;
    return 8;   // STRING / WSTRING / 自定义结构：按槽计
}

int AreaOf(const DirectAddr& d) {
    if (d.area == DirectArea::Input) return MemoryConfig::Input;
    if (d.area == DirectArea::Output) return MemoryConfig::Output;
    return MemoryConfig::Mem;
}

void SortAllocs(std::vector<MemAllocation>& v) {
    std::stable_sort(v.begin(), v.end(), [](const MemAllocation& a, const MemAllocation& b) {
        auto areaOf = [](const std::string& addr) -> int {
            const DirectAddr d = ParseDirectAddr(addr);
            if (!d.ok) return 99;
            return AreaOf(d);
        };
        const int aa = areaOf(a.address), ba = areaOf(b.address);
        if (aa != ba) return aa < ba;
        if (a.firstByte != b.firstByte) return a.firstByte < b.firstByte;
        return a.var < b.var;
    });
}

// 离线清单：按工程声明与 memory 容量算（口径与 runtime 一致）
std::vector<MemAllocation> AllocsFromDoc(const ProjectDoc& doc, bool* overflow) {
    std::vector<MemAllocation> out;
    if (overflow) *overflow = false;
    auto note = [&](const std::string& pou, const VarDecl& v) {
        if (v.address.empty()) return;   // 无地址：不进清单，只进数据/掉电保持区用量
        MemAllocation a;
        a.pou = pou;
        a.var = v.name;
        a.type = v.type;
        a.address = v.address;
        const DirectAddr d = ParseDirectAddr(v.address);
        if (!d.ok) { a.status = QStringLiteral("未定位").toStdString(); out.push_back(a); return; }
        a.firstByte = d.firstByte();
        a.lastByte = d.lastByte();
        a.address = d.text.empty() ? v.address : d.text;
        const long long cap = doc.memory.Bytes(static_cast<MemoryConfig::Area>(AreaOf(d)));
        if (d.lastByte() >= cap) {
            a.status = "越界";
            if (overflow) *overflow = true;
        } else {
            a.status = "已用";
        }
        out.push_back(a);
    };
    for (const auto& g : doc.globals) note(std::string(), g);
    for (const auto& p : doc.pous)
        for (const auto& v : p.vars) note(p.name, v);
    SortAllocs(out);
    return out;
}

// 数据/掉电保持区的离线用量：全部**无地址**变量按 IEC 宽度累计（RETAIN 归
// 掉电保持区）—— 与 runtime::ApplyMemoryConfig 对无地址声明的处理一一对应。
void DataRetainUsed(const ProjectDoc& doc, long long* data, long long* retain) {
    long long d = 0, r = 0;
    auto note = [&](const VarDecl& v) {
        if (!v.address.empty()) return;   // 有地址的走 %区清单，不重复计
        *(v.retain ? &r : &d) += IecBytes(v.type);
    };
    for (const auto& g : doc.globals) note(g);
    for (const auto& p : doc.pous)
        for (const auto& v : p.vars) note(v);
    if (data) *data = d;
    if (retain) *retain = r;
}

// CODESYS 风格的占段地址：%MB15960-%MB15985（位地址保持 %MX0.1 原样）
QString SegText(const DirectAddr& d, const QString& sep) {
    if (!d.ok) return QString::fromStdString(d.text);
    if (d.isBit()) return QString::fromStdString(d.text);
    if (d.firstByte() == d.lastByte())
        return QStringLiteral("%MB%1").arg(d.firstByte());
    return QStringLiteral("%MB%1%2%MB%3").arg(d.firstByte()).arg(sep).arg(d.lastByte());
}

QString B(long long v) { return QString::number(v) + QStringLiteral(" B"); }

}  // namespace

MemoryPanel::MemoryPanel(QWidget* parent) : QWidget(parent) {
    buildUi();
    reload(ProjectDoc());   // 空工程先画一版，宿主随后 reload 真数据
}

void MemoryPanel::reload(const ProjectDoc& doc, const MemUsageReport* liveReport) {
    m_mem = doc.memory;
    m_live = liveReport;
    if (liveReport != nullptr && !liveReport->allocations.empty()) {
        m_allocs = liveReport->allocations;
        m_overflow = liveReport->overflow;
        // 区用量整份抄 runtime 报告（含程序区实值）
        m_dataUsed = 0;
        m_retainUsed = 0;
        for (const auto& u : liveReport->areas) {
            if (u.area == MemoryConfig::Data) m_dataUsed = u.usedBytes;
            if (u.area == MemoryConfig::Retain) m_retainUsed = u.usedBytes;
        }
    } else {
        m_allocs = AllocsFromDoc(doc, &m_overflow);
        DataRetainUsed(doc, &m_dataUsed, &m_retainUsed);
    }
    recompute();
}

int MemoryPanel::currentArea() const {
    // 页签 0 = 全部，1..3 = %M/%I/%Q（有地址的定位变量只可能落在这三区）
    const int idx = m_areaTabs != nullptr ? m_areaTabs->currentIndex() : 0;
    if (idx <= 0) return -1;
    static const int kOrder[] = {MemoryConfig::Mem, MemoryConfig::Input, MemoryConfig::Output};
    return kOrder[std::min(idx - 1, 2)];
}

void MemoryPanel::onCapacityChanged(int area, long long bytes) {
    if (m_loading) return;
    if (area < 0 || area >= MemoryConfig::kAreaCount) return;
    m_mem.Mutable(static_cast<MemoryConfig::Area>(area)) = bytes;
    // 容量变了，同一份清单里可能有项变成越界 —— 状态要跟着改，否则表里那列
    // 还停在改之前的判定上，看着像没生效。
    for (auto& a : m_allocs) {
        const DirectAddr d = ParseDirectAddr(a.address);
        if (!d.ok) continue;
        if (AreaOf(d) != area) continue;
        a.status = d.lastByte() >= m_mem.Bytes(static_cast<MemoryConfig::Area>(area))
                       ? "越界" : "已用";
    }
    recompute();
    emit capacityChanged();
}

void MemoryPanel::recompute() {
    long long used[MemoryConfig::kAreaCount] = {0, 0, 0, 0, 0, 0};
    bool over = false;

    for (const auto& a : m_allocs) {
        if (a.status == "未定位") continue;   // 地址写错：标出来，但不计任何区用量
        const DirectAddr d = ParseDirectAddr(a.address);
        if (!d.ok) continue;
        if (a.status == "越界") over = true;
        const int ar = AreaOf(d);
        if (d.lastByte() >= m_mem.Bytes(static_cast<MemoryConfig::Area>(ar))) over = true;
    }
    m_overflow = over;

    if (m_live != nullptr && !m_live->areas.empty()) {
        // runtime 报告可信优先：程序区实值、Data/Retain 全量口径都是离线拿不到的
        for (const auto& u : m_live->areas)
            if (u.area >= 0 && u.area < MemoryConfig::kAreaCount) used[u.area] = u.usedBytes;
    } else {
        used[MemoryConfig::Data] = m_dataUsed;
        used[MemoryConfig::Retain] = m_retainUsed;
        // 程序区离线为 0：IR 编译产物只有装载后才知道（提示条里说明）
        // %M/%I/%Q：已用 = 最大触及地址 + 1（重叠视图 %MW0/%MB0 指同一格，不能算两遍）
        for (int a : {MemoryConfig::Mem, MemoryConfig::Input, MemoryConfig::Output}) {
            long long hi = 0;
            for (const auto& m : m_allocs) {
                const DirectAddr d = ParseDirectAddr(m.address);
                if (!d.ok || AreaOf(d) != a) continue;
                const long long cap = m_mem.Bytes(static_cast<MemoryConfig::Area>(a));
                hi = std::max(hi, m.status == "越界" ? cap : m.lastByte + 1);
            }
            used[a] = hi;
        }
    }

    m_areas.clear();
    for (int a = 0; a < MemoryConfig::kAreaCount; ++a) {
        MemAreaUsage u;
        u.area = a;
        u.totalBytes = m_mem.Bytes(static_cast<MemoryConfig::Area>(a));
        u.usedBytes = std::min(used[a], u.totalBytes);
        if (u.usedBytes < 0) u.usedBytes = 0;
        u.freeBytes = u.totalBytes > u.usedBytes ? u.totalBytes - u.usedBytes : 0;
        u.percent = u.totalBytes > 0 ? static_cast<int>((u.usedBytes * 100) / u.totalBytes) : 0;
        m_areas.push_back(u);
    }
    refreshCards();
    refreshTable();
}

void MemoryPanel::buildUi() {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(4);

    // ---- 状态条（对齐 CODESYS 顶部"编译状态"条：这里是统计口径说明 + 重算入口）----
    auto* hintRow = new QHBoxLayout;
    m_hint = new QLabel(
        tr("清单按工程 AT 定位统计，与装载期校验同口径；程序区为编译产物，"
           "装载设备后才有实值。"), this);
    m_hint->setWordWrap(true);
    auto* refreshBtn = new QPushButton(tr("重新统计"), this);
    connect(refreshBtn, &QPushButton::clicked, this, &MemoryPanel::refreshRequested);
    hintRow->addWidget(m_hint, 1);
    hintRow->addWidget(refreshBtn);
    root->addLayout(hintRow);

    // ---- 主体：左卡片列 + 右（页签 + 工具行 + 表格）----
    // 卡片列放进滚动区：六张卡的固有高度约 640px，宿主窗口矮于它时 Qt 会**压缩**
    // 行高，把总容量旋钮里的数字裁掉（数字右对齐，先裁高位）——滚动而非压缩。
    auto* cardsScroll = new QScrollArea(this);
    cardsScroll->setObjectName(QStringLiteral("areaCardsScroll"));
    cardsScroll->setWidgetResizable(true);
    cardsScroll->setFrameShape(QFrame::NoFrame);
    cardsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* cardsHost = new QWidget(cardsScroll);
    auto* cards = new QVBoxLayout(cardsHost);
    cards->setContentsMargins(0, 0, 0, 0);
    cards->setSpacing(6);
    for (int a = 0; a < MemoryConfig::kAreaCount; ++a) {
        const QString name = MemoryConfig::AreaName(static_cast<MemoryConfig::Area>(a));
        auto* g = new QGroupBox(QStringLiteral("%1(%2)").arg(name, MemoryConfig::AreaUnit()),
                                cardsHost);
        g->setObjectName(QStringLiteral("areaCard_%1").arg(a));
        auto* hl = new QHBoxLayout(g);
        hl->setContentsMargins(8, 6, 8, 6);
        hl->setSpacing(8);

        // 竖向进度条贴左侧（CODESYS 卡片形态）
        auto* bar = new QProgressBar(g);
        bar->setObjectName(QStringLiteral("areaBar_%1").arg(a));
        bar->setOrientation(Qt::Vertical);
        bar->setRange(0, 100);
        bar->setTextVisible(false);
        bar->setFixedWidth(12);
        bar->setMinimumHeight(56);
        hl->addWidget(bar, 0);

        auto* col = new QVBoxLayout;
        col->setSpacing(2);
        auto* capRow = new QHBoxLayout;
        capRow->addWidget(new QLabel(tr("总容量"), g));
        auto* cap = new QSpinBox;
        cap->setObjectName(QStringLiteral("areaCap_%1").arg(a));   // 测试/自动化按区取旋钮
        cap->setRange(0, static_cast<int>(MemoryConfig::kBytesMax));
        cap->setSingleStep(1024);
        cap->setSuffix(QStringLiteral(" B"));
        // 数字右对齐：宽度不够会从左边裁掉高位（262144 显示成 …2144）——
        // 连同箭头按钮一起算，至少留 130px 才放得下 8 位数 + 后缀
        cap->setMinimumWidth(130);
        cap->setToolTip(tr("本区总容量（字节）—— 改它就是改划分，装载期按它校验越界"));
        cap->setValue(static_cast<int>(m_mem.Bytes(static_cast<MemoryConfig::Area>(a))));
        capRow->addWidget(cap, 1);
        col->addLayout(capRow);

        auto* used = new QLabel(QStringLiteral("--"), g);
        used->setObjectName(QStringLiteral("areaUsed_%1").arg(a));
        auto* free = new QLabel(QStringLiteral("--"), g);
        free->setObjectName(QStringLiteral("areaFree_%1").arg(a));
        auto* pct = new QLabel(QStringLiteral("--"), g);
        pct->setObjectName(QStringLiteral("areaPct_%1").arg(a));
        col->addWidget(used);
        col->addWidget(free);
        col->addWidget(pct);
        col->addStretch(1);
        hl->addLayout(col, 1);

        const int idx = a;
        connect(cap, &QSpinBox::valueChanged, this, [this, idx](int val) {
            onCapacityChanged(idx, static_cast<long long>(val));
        });
        m_cards[a] = Card{g, cap, used, free, pct, bar};
        cards->addWidget(g);
    }
    cards->addStretch(1);

    auto* right = new QVBoxLayout;
    right->setSpacing(4);

    // 区页签（CODESYS 表顶那排：%M 区 / %I 区 / %Q 区…；有地址的定位只落这三区）
    m_areaTabs = new QTabBar(this);
    m_areaTabs->setObjectName(QStringLiteral("areaTabs"));
    m_areaTabs->addTab(tr("全部"));
    m_areaTabs->addTab(MemoryConfig::AreaName(MemoryConfig::Mem));
    m_areaTabs->addTab(MemoryConfig::AreaName(MemoryConfig::Input));
    m_areaTabs->addTab(MemoryConfig::AreaName(MemoryConfig::Output));
    right->addWidget(m_areaTabs);

    // ---- 工具行（显示 / 查找 / 显示范围）----
    auto* bar = new QHBoxLayout;
    m_usedOnly = new QCheckBox(tr("只看已用"), this);
    // 默认显示全部：越界行恰恰是最该一眼看见的，藏起来就本末倒置了
    m_usedOnly->setChecked(false);
    bar->addWidget(m_usedOnly);

    m_find = new QLineEdit;
    m_find->setObjectName(QStringLiteral("findEdit"));
    m_find->setPlaceholderText(tr("查找 变量 / 地址 / POU"));
    m_find->setClearButtonEnabled(true);
    bar->addWidget(new QLabel(tr("查找"), this));
    bar->addWidget(m_find, 1);

    m_rangeFrom = new QSpinBox;
    m_rangeFrom->setRange(0, static_cast<int>(MemoryConfig::kBytesMax));
    m_rangeTo = new QSpinBox;
    m_rangeTo->setRange(0, static_cast<int>(MemoryConfig::kBytesMax));
    m_rangeTo->setValue(static_cast<int>(MemoryConfig::kBytesMax));
    bar->addWidget(new QLabel(tr("显示范围"), this));
    bar->addWidget(m_rangeFrom);
    bar->addWidget(new QLabel(QStringLiteral("—"), this));
    bar->addWidget(m_rangeTo);
    right->addLayout(bar);

    m_table = new QTableWidget(0, 6, this);
    m_table->setObjectName(QStringLiteral("allocTable"));
    m_table->setHorizontalHeaderLabels(
        {tr("地址"), tr("POU"), tr("变量"), tr("类型"), tr("地址范围"), tr("状态")});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    // 原来除"类型"外全部用默认的 Interactive，"地址/POU/变量/地址范围"四列既没有
    // setColumnWidth 也没有 Stretch/ResizeToContents：宽地址（例如 %MB1048575-%MB1048582）
    // 会被省略号截掉，POU 名/变量名一长就看不见，而拉宽对话框只增长最后一列
    // （stretchLastSection），最后挤出横向滚动条。四列改成按内容自适应。
    for (int c : {0, 1, 2, 4})
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    // 卡片列在 QScrollArea 里（高约 660px，竖向可滚），所以对话框被拖矮时全部高度
    // 收缩量都由表格吸收，表格能被压到几行且不出现滚动条。给个下限，至少留 6 行。
    m_table->setMinimumHeight(6 * m_table->horizontalHeader()->height() + 40);
    right->addWidget(m_table, 1);

    m_countLabel = new QLabel(this);
    right->addWidget(m_countLabel);

    auto* body = new QHBoxLayout;
    cardsScroll->setWidget(cardsHost);
    body->addWidget(cardsScroll, 0);
    body->addLayout(right, 1);
    root->addLayout(body, 1);

    // 筛选条件任一变化只重画表格（卡片是六个区的全局事实，不受"查找"影响）
    connect(m_areaTabs, &QTabBar::currentChanged, this, [this] { refreshTable(); });
    connect(m_usedOnly, &QCheckBox::toggled, this, [this] { refreshTable(); });
    connect(m_find, &QLineEdit::textChanged, this, [this] { refreshTable(); });
    connect(m_rangeFrom, &QSpinBox::valueChanged, this, [this] { refreshTable(); });
    connect(m_rangeTo, &QSpinBox::valueChanged, this, [this] { refreshTable(); });
}

void MemoryPanel::refreshCards() {
    m_loading = true;
    for (int a = 0; a < MemoryConfig::kAreaCount; ++a) {
        if (a >= static_cast<int>(m_areas.size())) break;
        const MemAreaUsage& u = m_areas[a];
        if (m_cards[a].cap != nullptr &&
            m_cards[a].cap->value() != static_cast<int>(u.totalBytes))
            m_cards[a].cap->setValue(static_cast<int>(u.totalBytes));
        // 使用率一位小数（CODESYS 0.2% / 0.0% 的读法：大分区整数百分比全是 0）
        const double pct =
            u.totalBytes > 0 ? (100.0 * u.usedBytes) / u.totalBytes : 0.0;
        m_cards[a].percent->setText(
            tr("使用率 %1%").arg(QString::number(pct, 'f', 1)));
        m_cards[a].used->setText(tr("已用 %1").arg(B(u.usedBytes)));
        m_cards[a].free->setText(tr("可用 %1").arg(B(u.freeBytes)));
        m_cards[a].bar->setValue(u.percent);
        // 使用率越高越显眼：保留柔和底轨，仅高亮进度块，深浅主题下均保证文字与进度边界清晰
        const bool dark = palette().color(QPalette::Window).lightness() < 128;
        if (u.percent >= 90) {
            m_cards[a].bar->setStyleSheet(QString::fromLatin1(
                dark ? "QProgressBar{background:#3a2222;border-radius:3px;}QProgressBar::chunk{background:#e74c3c;border-radius:3px;}"
                     : "QProgressBar{background:#f5d5d2;border-radius:3px;}QProgressBar::chunk{background:#d93025;border-radius:3px;}"));
            m_cards[a].percent->setStyleSheet(QString::fromLatin1(
                dark ? "color:#f28b82;font-weight:600;" : "color:#c5221f;font-weight:600;"));
        } else if (u.percent >= 70) {
            m_cards[a].bar->setStyleSheet(QString::fromLatin1(
                dark ? "QProgressBar{background:#3a2e1d;border-radius:3px;}QProgressBar::chunk{background:#f39c12;border-radius:3px;}"
                     : "QProgressBar{background:#f7e4c4;border-radius:3px;}QProgressBar::chunk{background:#d97706;border-radius:3px;}"));
            m_cards[a].percent->setStyleSheet(QString::fromLatin1(
                dark ? "color:#f7c04a;font-weight:600;" : "color:#b45309;font-weight:600;"));
        } else {
            m_cards[a].bar->setStyleSheet(QString());
            m_cards[a].percent->setStyleSheet(QString());
        }
    }
    m_loading = false;
}

bool MemoryPanel::matches(const MemAllocation& a) const {
    if (m_usedOnly->isChecked() && a.status != "已用") return false;
    const int cur = currentArea();
    if (cur >= 0) {
        const DirectAddr d = ParseDirectAddr(a.address);
        if (!d.ok || AreaOf(d) != cur) return false;
    }
    const int from = m_rangeFrom->value(), to = m_rangeTo->value();
    if (a.firstByte > to || a.lastByte < from) return false;
    const QString key = m_find->text().trimmed();
    if (!key.isEmpty()) {
        const QString hay = QString::fromStdString(a.var) + QLatin1Char(' ') +
                            QString::fromStdString(a.address) + QLatin1Char(' ') +
                            QString::fromStdString(a.pou);
        if (!hay.contains(key, Qt::CaseInsensitive)) return false;
    }
    return true;
}

void MemoryPanel::refreshTable() {
    m_table->setRowCount(0);
    int shown = 0;
    for (const auto& a : m_allocs) {
        if (!matches(a)) continue;
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        const DirectAddr d = ParseDirectAddr(a.address);
        // 地址列给 CODESYS 风格的占段（%MB15960-%MB15985），范围列给带空格的同款；
        // 地址写错（未定位）时无从分段，两列都显示声明原文。
        const QString addrCell = d.ok ? SegText(d, QStringLiteral("-"))
                                      : QString::fromStdString(a.address);
        const QString rangeCell = d.ok ? SegText(d, QStringLiteral(" - "))
                                       : QStringLiteral("—");
        const QStringList cells = {
            addrCell,
            a.pou.empty() ? tr("（全局）") : QString::fromStdString(a.pou),
            QString::fromStdString(a.var),
            QString::fromStdString(a.type),
            rangeCell,
            QString::fromStdString(a.status),
        };
        for (int c = 0; c < cells.size(); ++c) {
            auto* item = new QTableWidgetItem(cells[c]);
            if (c == 4) item->setData(Qt::TextAlignmentRole, int(Qt::AlignCenter));
            m_table->setItem(row, c, item);
        }
        // 状态图标（CODESYS 的绿勾/红叉），文字保留给测试与读屏
        QIcon icon;
        if (a.status == "越界") {
            icon = style()->standardIcon(QStyle::SP_MessageBoxCritical);
        } else if (a.status == "未定位") {
            icon = style()->standardIcon(QStyle::SP_MessageBoxWarning);
        } else {
            icon = style()->standardIcon(QStyle::SP_DialogApplyButton);
        }
        m_table->item(row, 5)->setIcon(icon);
        // 越界行标红：这是装载期会被拒绝的那类，不该和正常行长得一样
        if (a.status == "越界") {
            QBrush red(QColor(QStringLiteral("#e74c3c")));
            for (int c = 0; c < cells.size(); ++c) m_table->item(row, c)->setForeground(red);
        }
        ++shown;
    }
    QString txt = tr("共 %1 条定位变量，显示 %2 条").arg(m_allocs.size()).arg(shown);
    if (m_overflow) txt += tr("　⚠ 有声明落在区外，装载会被拒绝");
    m_countLabel->setText(txt);
}
