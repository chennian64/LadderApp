#include "SfcFlagPanel.h"

#include <cstring>

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
// 列布局：标志名/类型按内容，值列与操作列按内容，POU 行跨列。
constexpr int kColFlag = 0;
constexpr int kColType = 1;
constexpr int kColValue = 2;
constexpr int kColAct = 3;
constexpr int kColTotal = 4;

// 输入标志（有「置 1 / 清 0」按钮）：对侧生成式 ST 里这些是纯输入（机制只读
// 不写），用户/HMI 置位即生效。其余（SFCError/SFCTrans/错误三元组/
// SFCCurrentStep）由机制写，面板只读显示。
bool IsInputFlag(ladderapp::SfcFlag f)
{
    switch (f) {
    case ladderapp::SfcFlag::EnableLimit:
    case ladderapp::SfcFlag::Init:
    case ladderapp::SfcFlag::Reset:
    case ladderapp::SfcFlag::QuitError:
    case ladderapp::SfcFlag::Pause:
    case ladderapp::SfcFlag::Tip:
    case ladderapp::SfcFlag::TipMode:
        return true;
    default:
        return false;
    }
}
}  // namespace

SfcFlagPanel::SfcFlagPanel(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void SfcFlagPanel::buildUi()
{
    // ---- 顶栏：POU 名 + 回显（写入被拒原因/成功回执）----
    auto* top = new QHBoxLayout;
    m_pouLabel = new QLabel(this);
    m_pouLabel->setObjectName(QStringLiteral("sfcFlagPou"));
    m_noteLabel = new QLabel(this);
    m_noteLabel->setObjectName(QStringLiteral("sfcFlagNote"));
    top->addWidget(m_pouLabel);
    top->addSpacing(12);
    top->addWidget(m_noteLabel, 1);

    // ---- 标志表：标志 | 类型 | 值 | 操作 ----
    m_flags = ladderapp::SfcImplementedFlags();
    m_table = new QTableWidget(static_cast<int>(m_flags.size()), kColTotal,
                               this);
    m_table->setObjectName(QStringLiteral("sfcFlagTable"));
    m_table->setHorizontalHeaderLabels({tr("标志"), tr("类型"), tr("值"),
                                        tr("操作")});
    m_table->horizontalHeader()->setSectionResizeMode(kColFlag,
                                                      QHeaderView::Stretch);
    for (int c : {kColType, kColValue, kColAct})
        m_table->horizontalHeader()->setSectionResizeMode(
            c, QHeaderView::ResizeToContents);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::NoSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    m_cells.assign(m_flags.size(), nullptr);
    m_setBtns.assign(m_flags.size(), nullptr);
    m_clrBtns.assign(m_flags.size(), nullptr);
    for (size_t i = 0; i < m_flags.size(); ++i) {
        const ladderapp::SfcFlag f = m_flags[i];
        const int row = static_cast<int>(i);
        const QString name = QString::fromUtf8(ladderapp::SfcFlagName(f));

        auto* flagItem = new QTableWidgetItem(name);
        flagItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(row, kColFlag, flagItem);
        auto* typeItem = new QTableWidgetItem(
            QString::fromUtf8(ladderapp::SfcFlagType(f)));
        typeItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(row, kColType, typeItem);
        auto* valItem = new QTableWidgetItem(QStringLiteral("—"));
        valItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(row, kColValue, valItem);
        m_cells[i] = valItem;

        if (!IsInputFlag(f)) continue;
        // 输入行：置 1 / 清 0 两枚小钮。objectName 带标志名（uitest 锚；
        // 判据不按可见文本找控件）。
        auto* box = new QWidget(this);
        auto* hl = new QHBoxLayout(box);
        hl->setContentsMargins(2, 0, 2, 0);
        hl->setSpacing(4);
        auto* setBtn = new QPushButton(tr("置 1"), box);
        setBtn->setObjectName(QStringLiteral("sfcFlagSet_") + name);
        auto* clrBtn = new QPushButton(tr("清 0"), box);
        clrBtn->setObjectName(QStringLiteral("sfcFlagClr_") + name);
        hl->addWidget(setBtn);
        hl->addWidget(clrBtn);
        m_table->setCellWidget(row, kColAct, box);
        m_setBtns[i] = setBtn;
        m_clrBtns[i] = clrBtn;
        // on=true 置 1 / false 清 0；POU 名取当前喂帧的那一个（按钮在手、
        // 目标是当前页的 POU）。
        connect(setBtn, &QPushButton::clicked, this,
                [this, f] { emit flagWriteRequested(m_pou, f, true); });
        connect(clrBtn, &QPushButton::clicked, this,
                [this, f] { emit flagWriteRequested(m_pou, f, false); });
    }

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->addLayout(top);
    lay->addWidget(m_table, 1);

    m_pouLabel->setText(tr("SFC POU：—（当前页不是 SFC）"));
}

void SfcFlagPanel::setSlotResolver(
    std::function<QString(const QString&, ladderapp::SfcFlag, QString*)> r)
{
    m_slotResolver = std::move(r);
    m_slotPou.clear();
    m_slots.clear();
    m_slotNote.clear();
}

// 有效槽名表：POU 变了才重算（每帧扫全工程声明表太贵）。没装解析器时退回内部槽拼法，
// 那条路只给离线/自检用。
void SfcFlagPanel::RefillSlots()
{
    if (m_slotPou == m_pou) return;
    m_slotPou = m_pou;
    m_slots.clear();
    m_slotNote.clear();
    if (m_pou.isEmpty()) return;
    for (const ladderapp::SfcFlag f : m_flags) {
        const QString name = QString::fromLatin1(ladderapp::SfcFlagName(f));
        QString why;
        QString slot;
        if (m_slotResolver) slot = m_slotResolver(m_pou, f, &why);
        else slot = QString::fromStdString(
            ladderapp::SfcFlagVarName(m_pou.toStdString(), f));   // 离线/自检兜底
        if (slot.isEmpty()) {
            if (m_slotNote.isEmpty() && !why.isEmpty()) m_slotNote = why;
            continue;   // 解析失败：这一行没有可读的键，值列保持 "—"
        }
        m_slots.insert({name.toLower(), slot});
    }
    if (!m_slotNote.isEmpty()) m_pouLabel->setToolTip(m_slotNote);   // 类型不符要说出来
}

QString SfcFlagPanel::SlotOf(ladderapp::SfcFlag f) const
{
    const auto it = m_slots.find(QString::fromLatin1(ladderapp::SfcFlagName(f)).toLower());
    return it == m_slots.end() ? QString() : it->second;
}

QString SfcFlagPanel::SlotNameOf(const QString& flagName) const
{
    const auto it = m_slots.find(flagName.toLower());
    return it == m_slots.end() ? QString() : it->second;
}

void SfcFlagPanel::SetUnusedFlags(const QSet<QString>& names)
{
    m_unused.clear();
    for (const QString& n : names) m_unused.insert(n.trimmed().toLower());
    for (size_t i = 0; i < m_flags.size(); ++i) {
        const bool unused =
            m_unused.contains(QString::fromLatin1(ladderapp::SfcFlagName(m_flags[i]))
                                  .toLower());
        if (m_setBtns[i] != nullptr) m_setBtns[i]->setEnabled(!unused);
        if (m_clrBtns[i] != nullptr) m_clrBtns[i]->setEnabled(!unused);
        if (unused && m_cells[i] != nullptr)
            m_cells[i]->setText(tr("未启用"));
    }
}

void SfcFlagPanel::FeedFrame(const QString& pouName,
                             const std::map<std::string, long long>& values,
                             const std::map<std::string, std::string>& text)
{
    m_pou = pouName.trimmed();
    RefillSlots();          // POU 变了才真算；算完这一帧就能按有效槽名读
    // 键归一（快照键的写法与发射时一致，但显示通路一律小写比对 —— 与
    // onMonitorVars 里 _x_ 点灯的 prefix 口径相同）。
    std::map<std::string, long long> low;
    for (const auto& kv : values)
        low.emplace(LowerAscii(kv.first), kv.second);
    std::map<std::string, std::string> lowText;
    for (const auto& kv : text)
        lowText.emplace(LowerAscii(kv.first), kv.second);

    for (size_t i = 0; i < m_flags.size(); ++i) {
        const ladderapp::SfcFlag f = m_flags[i];
        // Use=false：机制根本不发射，值列写「未启用」而不是一个永远不动的槽
        //（空 POU 的 "—" 是另一回事：那是没有当前页）。
        if (m_unused.contains(
                QString::fromLatin1(ladderapp::SfcFlagName(f)).toLower())) {
            m_cells[i]->setText(tr("未启用"));
            continue;
        }
        QString show = QStringLiteral("—");
        if (!m_pou.isEmpty()) {
            const QString eff = SlotOf(f);
            if (eff.isEmpty()) { m_cells[i]->setText(show); continue; }   // 没解析出来 = 不猜
            const std::string slot = LowerAscii(eff.toStdString());
            if (IsBool(f)) {
                const auto it = low.find(slot);
                if (it != low.end())
                    show = it->second != 0 ? QStringLiteral("TRUE")
                                           : QStringLiteral("FALSE");
            } else {
                const auto it = lowText.find(slot);
                if (it != lowText.end())
                    show = it->second.empty()
                               ? QStringLiteral("—")
                               : QString::fromStdString(it->second);
            }
        }
        m_cells[i]->setText(show);
    }
    m_pouLabel->setText(m_pou.isEmpty()
                            ? tr("SFC POU：—（当前页不是 SFC）")
                            : tr("SFC POU：%1").arg(m_pou));
}

void SfcFlagPanel::ShowNote(const QString& text)
{
    if (m_noteLabel != nullptr) m_noteLabel->setText(text);
}

int SfcFlagPanel::FlagCount() const
{
    return static_cast<int>(m_flags.size());
}

QString SfcFlagPanel::FlagNameAt(int row) const
{
    if (row < 0 || row >= static_cast<int>(m_flags.size())) return QString();
    return QString::fromUtf8(ladderapp::SfcFlagName(m_flags[row]));
}

QString SfcFlagPanel::FlagTypeAt(int row) const
{
    if (row < 0 || row >= static_cast<int>(m_flags.size())) return QString();
    return QString::fromUtf8(ladderapp::SfcFlagType(m_flags[row]));
}

bool SfcFlagPanel::FlagIsInputAt(int row) const
{
    if (row < 0 || row >= static_cast<int>(m_flags.size())) return false;
    return IsInputFlag(m_flags[row]);
}

QString SfcFlagPanel::ValueTextOf(const QString& flagName) const
{
    const int row = RowOf(flagName);
    if (row < 0 || m_cells[row] == nullptr) return QString();
    return m_cells[row]->text();
}

QPushButton* SfcFlagPanel::SetButtonOf(const QString& flagName) const
{
    const int row = RowOf(flagName);
    if (row < 0) return nullptr;
    return m_setBtns[row];
}

QPushButton* SfcFlagPanel::ClearButtonOf(const QString& flagName) const
{
    const int row = RowOf(flagName);
    if (row < 0) return nullptr;
    return m_clrBtns[row];
}

bool SfcFlagPanel::IsBool(ladderapp::SfcFlag f)
{
    return std::strcmp(ladderapp::SfcFlagType(f), "BOOL") == 0;
}

std::string SfcFlagPanel::LowerAscii(const std::string& s)
{
    std::string out = s;
    for (char& c : out)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return out;
}

int SfcFlagPanel::RowOf(const QString& flagName) const
{
    const QString want = flagName.trimmed();
    for (size_t i = 0; i < m_flags.size(); ++i)
        if (want.compare(QString::fromUtf8(ladderapp::SfcFlagName(m_flags[i])),
                         Qt::CaseInsensitive) == 0)
            return static_cast<int>(i);
    return -1;
}
