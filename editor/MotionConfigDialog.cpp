#include "MotionConfigDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPolygonF>
#include <QPushButton>
#include <QRegularExpression>
#include <QSizePolicy>
#include <QSplitter>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <limits>

#include "MDialog.h"

using namespace ladderapp;

namespace {

// 成员轴文本切分：逗号/分号/空白都当分隔符（用户从别处粘"AX0, AX1"或"AX0 AX1"都认）
QStringList SplitTokens(const QString& text)
{
    QString normalized = text;
    normalized.replace(QLatin1Char('，'), QLatin1Char(','));
    normalized.replace(QLatin1Char('；'), QLatin1Char(';'));
    return normalized.split(QRegularExpression(QStringLiteral("[\\s,;]+")),
                            Qt::SkipEmptyParts);
}

QString NumText(double v) { return QString::number(v, 'g', 12); }

// 第一个没被占用的 G<n> / C<n>：新对象默认名不该一加进来就报"重名"
QString FreeName(const QString& prefix, const QStringList& used)
{
    for (int n = 0;; ++n) {
        const QString cand = prefix + QString::number(n);
        if (!used.contains(cand, Qt::CaseInsensitive)) return cand;
    }
}

QString CamsFingerprint(const std::vector<CamTableConfig>& cams)
{
    QString s;
    for (const auto& t : cams) {
        s += QString::fromStdString(t.name) + QLatin1Char('|') +
             (t.periodic ? QLatin1String("1|") : QLatin1String("0|"));
        for (const auto& p : t.points)
            s += NumText(p.master) + QLatin1Char(',') + NumText(p.slave) + QLatin1Char(';');
        s += QLatin1Char('\n');
    }
    return s;
}

}  // namespace

// ---------------------------------------------------------------------------
// 凸轮曲线预览
// ---------------------------------------------------------------------------
CamPreview::CamPreview(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(120);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void CamPreview::SetPoints(const std::vector<CamPoint>& points, bool periodic)
{
    m_points = points;
    m_periodic = periodic;
    update();
}

void CamPreview::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF box = rect().adjusted(6, 6, -6, -6);
    p.fillRect(box, palette().base());
    p.setPen(QPen(palette().mid().color(), 1));
    p.drawRect(box);

    // 非有限值（用户刚敲了个非法数）不进曲线：NaN 参与求极值会把整张图画废
    std::vector<CamPoint> pts;
    for (const auto& q : m_points)
        if (std::isfinite(q.master) && std::isfinite(q.slave)) pts.push_back(q);
    if (pts.size() < 2) {
        p.setPen(palette().text().color());
        p.drawText(box, Qt::AlignCenter, tr("至少 2 个有效点才有曲线"));
        return;
    }
    double minM = pts.front().master, maxM = pts.front().master;
    double minS = pts.front().slave, maxS = pts.front().slave;
    for (const auto& q : pts) {
        minM = std::min(minM, q.master);
        maxM = std::max(maxM, q.master);
        minS = std::min(minS, q.slave);
        maxS = std::max(maxS, q.slave);
    }
    if (maxM - minM <= 0) maxM = minM + 1;   // 主轴不单调时也要画出来（能看出是一条竖线）
    if (maxS - minS <= 0) { minS -= 0.5; maxS += 0.5; }
    const double padM = (maxM - minM) * 0.04, padS = (maxS - minS) * 0.06;
    minM -= padM; maxM += padM; minS -= padS; maxS += padS;

    // 坐标轴：横轴 = 主轴位置，纵轴 = 从轴位置
    p.setPen(QPen(palette().mid().color(), 1, Qt::DashLine));
    const double zeroY = box.bottom() - (0.0 - minS) / (maxS - minS) * box.height();
    if (zeroY > box.top() && zeroY < box.bottom())
        p.drawLine(QPointF(box.left(), zeroY), QPointF(box.right(), zeroY));

    QPolygonF poly;
    for (const auto& q : pts) {
        const double x = box.left() + (q.master - minM) / (maxM - minM) * box.width();
        const double y = box.bottom() - (q.slave - minS) / (maxS - minS) * box.height();
        poly << QPointF(x, y);
    }
    const QColor line = palette().highlight().color();
    p.setPen(QPen(line, 1.6));
    p.drawPolyline(poly);
    p.setBrush(line);
    for (const QPointF& pt : poly)
        p.drawEllipse(pt, 2.2, 2.2);

    p.setPen(palette().text().color());
    p.drawText(box.adjusted(4, 2, -4, 0), Qt::AlignLeft | Qt::AlignTop,
               tr("主轴 %1 … %2").arg(NumText(pts.front().master),
                                      NumText(pts.back().master)) +
                   (m_periodic ? tr("  ·  周期") : QString()));
}

// ---------------------------------------------------------------------------
// 轴组 + 凸轮表
// ---------------------------------------------------------------------------
MotionConfigDialog::MotionConfigDialog(const EtherCatConfig& cfg, QWidget* parent,
                                       bool embedded)
    : QDialog(parent), m_cfg(cfg), m_embedded(embedded)
{
    if (!embedded) {
        setWindowTitle(tr("运动组态（轴组 / 凸轮表）"));
        setMinimumSize(760, 560);
    }
    m_cams = cfg.camTables;

    auto* main = new QVBoxLayout(this);

    // ---- 轴组 ----
    main->addWidget(new QLabel(tr("轴组（MC_Power / MC_Move* 的组句柄）"), this));
    m_groups = new QTableWidget(0, 2, this);
    m_groups->setHorizontalHeaderLabels({tr("名称"), tr("成员轴（逗号分隔轴名）")});
    m_groups->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_groups->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_groups->setColumnWidth(0, 140);
    m_groups->verticalHeader()->setVisible(false);
    m_groups->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_groups->setSelectionMode(QAbstractItemView::SingleSelection);
    m_groups->setMaximumHeight(150);
    for (const auto& g : cfg.groups)
        addGroupRow(g);
    main->addWidget(m_groups);

    auto addBtn = [this](QHBoxLayout* row, const QString& text, auto slot) {
        auto* b = new QPushButton(text, this);
        connect(b, &QPushButton::clicked, this, slot);
        row->addWidget(b);
        return b;
    };
    auto* gRow = new QHBoxLayout;
    addBtn(gRow, tr("添加轴组"), [this] { addGroup(); })->setObjectName(
        QStringLiteral("mcAddAxis"));   // stable probe/test anchor (text varies by language)
    addBtn(gRow, tr("删除轴组"), [this] { removeGroup(); });
    addBtn(gRow, tr("上移"), [this] { moveGroup(-1); });
    addBtn(gRow, tr("下移"), [this] { moveGroup(1); });
    gRow->addStretch();
    main->addLayout(gRow);
    m_groupHint = new QLabel(
        tr("成员轴填轴名（%1），也可填 0 基轴号；1..8 个且不重复。组名与轴名、凸轮表名不能重名。")
            .arg([this] {
                QStringList names;
                for (const auto& a : m_cfg.axes) names << QString::fromStdString(a.name);
                return names.isEmpty() ? tr("（当前没有轴，先配 EtherCAT 轴表）")
                                       : names.join(QStringLiteral(", "));
            }()),
        this);
    m_groupHint->setWordWrap(true);
    m_groupHint->setObjectName(QStringLiteral("hintLabel"));
    main->addWidget(m_groupHint);

    // ---- 凸轮表 ----
    main->addWidget(new QLabel(tr("凸轮表（MC_CamTableSelect / MC_CamIn 的 TableId 来源）"),
                               this));
    auto* split = new QSplitter(Qt::Horizontal, this);
    m_camList = new QListWidget(split);
    m_camList->setMinimumWidth(150);
    m_camList->setMaximumWidth(240);
    split->addWidget(m_camList);

    auto* detail = new QWidget(split);
    auto* dlay = new QVBoxLayout(detail);
    dlay->setContentsMargins(2, 0, 0, 0);
    auto* nameRow = new QHBoxLayout;
    nameRow->addWidget(new QLabel(tr("名称："), detail));
    m_camName = new QLineEdit(detail);
    m_camName->setMaximumWidth(200);
    nameRow->addWidget(m_camName);
    m_camPeriodic = new QCheckBox(tr("周期（主轴过一整圈后回到起点）"), detail);
    nameRow->addWidget(m_camPeriodic);
    nameRow->addStretch();
    dlay->addLayout(nameRow);

    auto* body = new QHBoxLayout;
    m_points = new QTableWidget(0, 2, detail);
    m_points->setHorizontalHeaderLabels({tr("主轴位置"), tr("从轴位置")});
    m_points->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_points->verticalHeader()->setVisible(false);
    m_points->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_points->setSelectionMode(QAbstractItemView::SingleSelection);
    body->addWidget(m_points, 3);
    m_preview = new CamPreview(detail);
    body->addWidget(m_preview, 2);
    dlay->addLayout(body);

    auto* pRow = new QHBoxLayout;
    m_addPointBtn = addBtn(pRow, tr("添加点"), [this] { addPoint(); });
    m_delPointBtn = addBtn(pRow, tr("删除点"), [this] { removePoint(); });
    m_upPointBtn = addBtn(pRow, tr("点上移"), [this] { movePoint(-1); });
    m_downPointBtn = addBtn(pRow, tr("点下移"), [this] { movePoint(1); });
    pRow->addStretch();
    dlay->addLayout(pRow);
    split->addWidget(detail);
    split->setStretchFactor(1, 1);
    main->addWidget(split, 1);

    auto* cRow = new QHBoxLayout;
    addBtn(cRow, tr("添加凸轮表"), [this] { addCam(); });
    addBtn(cRow, tr("删除凸轮表"), [this] { removeCam(); });
    cRow->addStretch();
    main->addLayout(cRow);

    // ---- 表格/控件 -> 模型 ----
    connect(m_groups, &QTableWidget::cellChanged, this, [this](int, int) {
        notifyChanged();
    });
    connect(m_camList, &QListWidget::currentRowChanged, this, [this](int row) {
        if (m_loading) return;
        m_curCam = (row >= 0 && row < int(m_cams.size())) ? row : -1;
        loadCamDetail();
    });
    connect(m_camName, &QLineEdit::textEdited, this, [this](const QString& text) {
        if (m_loading || m_curCam < 0 || m_curCam >= int(m_cams.size())) return;
        m_cams[size_t(m_curCam)].name = text.trimmed().toStdString();
        if (QListWidgetItem* it = m_camList->item(m_curCam))
            it->setText(CamNameText(m_curCam));
        notifyChanged();
    });
    connect(m_camPeriodic, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading || m_curCam < 0 || m_curCam >= int(m_cams.size())) return;
        m_cams[size_t(m_curCam)].periodic = on;
        updatePreview();
        notifyChanged();
    });
    connect(m_points, &QTableWidget::cellChanged, this, [this](int row, int col) {
        if (m_loading || m_curCam < 0 || m_curCam >= int(m_cams.size())) return;
        auto& t = m_cams[size_t(m_curCam)];
        if (row < 0 || row >= int(t.points.size())) return;
        const QTableWidgetItem* it = m_points->item(row, col);
        bool ok = false;
        const double v = it ? it->text().trimmed().toDouble(&ok) : 0.0;
        // 非法文本不静默改成 0，也不保留旧值（保留旧值会让校验通过、界面却是坏数据）：
        // 记成 NaN，装载期同一个校验函数会报"主/从位置必须是有限数"，指名到点号。
        const double keep = ok ? v : std::numeric_limits<double>::quiet_NaN();
        if (col == 0) t.points[size_t(row)].master = keep;
        else t.points[size_t(row)].slave = keep;
        updatePreview();
        notifyChanged();
    });
    connect(m_points, &QTableWidget::currentCellChanged, this,
            [this](int, int, int, int) { refreshCamButtons(); });

    // ---- 页签模式：应用到工程 ----
    if (embedded) {
        m_hint = new QLabel(tr("页内编辑立即记录；点\"应用到工程\"立即生效，"
                               "保存工程 / 运行检查前也会自动应用。"),
                            this);
        m_hint->setObjectName(QStringLiteral("hintLabel"));
        m_hint->setWordWrap(true);
        main->addWidget(m_hint);
        auto* row = new QHBoxLayout;
        auto* apply = new QPushButton(tr("应用到工程"), this);
        apply->setObjectName(QStringLiteral("mcApply"));   // stable probe/test anchor (text varies by language)
        connect(apply, &QPushButton::clicked, this, [this] {
            QString why;
            if (!Validate(&why)) {
                m_hint->setText(tr("⚠ %1").arg(why));
                m_hint->setStyleSheet(QStringLiteral("color:#e06c6c;"));
                return;
            }
            m_hint->setText(tr("页内编辑立即记录；点\"应用到工程\"立即生效，"
                               "保存工程 / 运行检查前也会自动应用。"));
            m_hint->setStyleSheet(QString());
            emit applyRequested();
        });
        row->addWidget(apply);
        row->addStretch();
        main->addLayout(row);
        m_lastFp = Fingerprint();
    } else {
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                             this);
        buttons->button(QDialogButtonBox::Ok)->setText(tr("确定"));
        buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
        connect(buttons, &QDialogButtonBox::accepted, this, [this] {
            QString why;
            if (!Validate(&why)) return;   // 弹窗模式：校验失败就留在对话框里改
            accept();
        });
        connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
        main->addWidget(buttons);
        MDialog::ApplyChrome(this);
    }

    if (!m_cams.empty())
        rebuildCamList(0);
    else
        rebuildCamList(-1);   // 空态：列表里给一句提示，明细区按无选中画
}

// ---- 轴组 ----

int MotionConfigDialog::AxisIndexByName(const QString& name) const
{
    for (size_t i = 0; i < m_cfg.axes.size(); ++i) {
        const QString n = QString::fromStdString(m_cfg.axes[i].name);
        if (n.compare(name, Qt::CaseInsensitive) == 0) return int(i);
    }
    return -1;
}

std::vector<int> MotionConfigDialog::ParseMembers(const QString& text) const
{
    std::vector<int> out;
    for (const QString& tok : SplitTokens(text)) {
        int idx = AxisIndexByName(tok);
        if (idx < 0) {
            // 也接受纯 0 基轴号（工程文件里就是这么存的，导出/回填不会因此丢成员）
            bool ok = false;
            const int v = tok.toInt(&ok);
            if (ok && v >= 0 && v < int(m_cfg.axes.size())) idx = v;
        }
        if (idx >= 0) out.push_back(idx);
    }
    return out;
}

QString MotionConfigDialog::MembersText(const AxisGroupConfig& g) const
{
    QStringList names;
    for (int id : g.axes) {
        if (id >= 0 && id < int(m_cfg.axes.size()))
            names << QString::fromStdString(m_cfg.axes[size_t(id)].name);
        else
            names << QString::number(id);   // 轴已删：原样显示，校验会报"超出轴范围"
    }
    return names.join(QStringLiteral(", "));
}

void MotionConfigDialog::addGroupRow(const AxisGroupConfig& g)
{
    m_loading = true;
    const int row = m_groups->rowCount();
    m_groups->insertRow(row);
    m_groups->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(g.name)));
    m_groups->setItem(row, 1, new QTableWidgetItem(MembersText(g)));
    m_loading = false;
}

void MotionConfigDialog::addGroup()
{
    // 默认名取第一个没被占用的 G<n>（轴/组/凸轮表名共享一个命名空间，见装载期校验）
    QStringList used;
    for (const auto& a : m_cfg.axes)
        used << QString::fromStdString(a.name);
    for (const auto& e : Groups())
        used << QString::fromStdString(e.name);
    for (const auto& t : m_cams)
        used << QString::fromStdString(t.name);

    AxisGroupConfig g;
    g.name = FreeName(QStringLiteral("G"), used).toStdString();
    addGroupRow(g);
    // 只有一个轴时顺手把成员填上：最常见的"单轴组"不用再敲一遍名字
    if (m_cfg.axes.size() == 1)
        m_groups->item(m_groups->rowCount() - 1, 1)
            ->setText(QString::fromStdString(m_cfg.axes.front().name));
    m_groups->setCurrentCell(m_groups->rowCount() - 1, 1);
    notifyChanged();
}

void MotionConfigDialog::removeGroup()
{
    const int r = m_groups->currentRow();
    if (r < 0) return;
    m_groups->removeRow(r);
    notifyChanged();
}

void MotionConfigDialog::moveGroup(int delta)
{
    const int r = m_groups->currentRow();
    const int other = r + delta;
    if (r < 0 || other < 0 || other >= m_groups->rowCount()) return;
    for (int c = 0; c < m_groups->columnCount(); ++c) {
        QTableWidgetItem* a = m_groups->takeItem(r, c);
        QTableWidgetItem* b = m_groups->takeItem(other, c);
        m_groups->setItem(r, c, b);
        m_groups->setItem(other, c, a);
    }
    m_groups->setCurrentCell(other, 1);
    notifyChanged();
}

// ---- 凸轮表 ----

QString MotionConfigDialog::CamNameText(int row) const
{
    if (row < 0 || row >= int(m_cams.size())) return {};
    const auto& t = m_cams[size_t(row)];
    return QString::fromStdString(t.name) + tr("  ·  %1 点").arg(t.points.size()) +
           (t.periodic ? tr("  ·  周期") : QString());
}

void MotionConfigDialog::rebuildCamList(int selectRow)
{
    m_loading = true;
    m_camList->clear();
    if (m_cams.empty()) {
        // 空态给一句话：否则左边一片空白、右边控件全灰，看不出该怎么开始
        auto* item = new QListWidgetItem(tr("（无凸轮表，点下方「添加凸轮表」）"), m_camList);
        item->setFlags(Qt::NoItemFlags);
        m_curCam = -1;
    } else {
        for (size_t i = 0; i < m_cams.size(); ++i)
            m_camList->addItem(CamNameText(int(i)));
        if (selectRow >= 0 && selectRow < int(m_cams.size()))
            m_camList->setCurrentRow(selectRow);
        m_curCam = m_camList->currentRow();
        // 列表为空时 currentRow 会是 -1；越界一律收敛成"没有选中"，明细区按空态画
        if (m_curCam < 0 || m_curCam >= int(m_cams.size())) m_curCam = -1;
    }
    m_loading = false;
    loadCamDetail();
}

void MotionConfigDialog::loadCamDetail()
{
    m_loading = true;
    const bool has = m_curCam >= 0 && m_curCam < int(m_cams.size());
    m_camName->setEnabled(has);
    m_camPeriodic->setEnabled(has);
    m_points->setEnabled(has);
    if (!has) {
        m_camName->clear();
        m_camPeriodic->setChecked(false);
        m_points->setRowCount(0);
        m_preview->SetPoints({}, false);
    } else {
        const auto& t = m_cams[size_t(m_curCam)];
        m_camName->setText(QString::fromStdString(t.name));
        m_camPeriodic->setChecked(t.periodic);
        rebuildCamPoints();
    }
    m_loading = false;
    refreshCamButtons();
    updatePreview();
}

void MotionConfigDialog::rebuildCamPoints()
{
    const bool wasLoading = m_loading;
    m_loading = true;
    m_points->setRowCount(0);
    if (m_curCam >= 0 && m_curCam < int(m_cams.size())) {
        const auto& t = m_cams[size_t(m_curCam)];
        for (const auto& p : t.points) {
            const int r = m_points->rowCount();
            m_points->insertRow(r);
            m_points->setItem(r, 0, new QTableWidgetItem(NumText(p.master)));
            m_points->setItem(r, 1, new QTableWidgetItem(NumText(p.slave)));
        }
    }
    m_loading = wasLoading;
}

void MotionConfigDialog::commitCamDetail()
{
    if (m_curCam < 0 || m_curCam >= int(m_cams.size())) return;
    auto& t = m_cams[size_t(m_curCam)];
    t.name = m_camName->text().trimmed().toStdString();
    t.periodic = m_camPeriodic->isChecked();
    if (QListWidgetItem* it = m_camList->item(m_curCam))
        it->setText(CamNameText(m_curCam));
}

void MotionConfigDialog::addCam()
{
    QStringList used;
    for (const auto& a : m_cfg.axes)
        used << QString::fromStdString(a.name);
    for (const auto& e : Groups())
        used << QString::fromStdString(e.name);
    for (const auto& t : m_cams)
        used << QString::fromStdString(t.name);

    CamTableConfig t;
    t.name = FreeName(QStringLiteral("C"), used).toStdString();
    // 默认给一条合法的最小曲线：两点、主轴单调。空表必然是"至少需要 2 个点"的错，
    // 让用户先看到能通过校验的形状，再改数。
    t.points.push_back({0.0, 0.0});
    t.points.push_back({360.0, 360.0});
    m_cams.push_back(t);
    rebuildCamList(int(m_cams.size()) - 1);
    notifyChanged();
}

void MotionConfigDialog::removeCam()
{
    if (m_curCam < 0 || m_curCam >= int(m_cams.size())) return;
    m_cams.erase(m_cams.begin() + m_curCam);
    rebuildCamList(std::min(m_curCam, int(m_cams.size()) - 1));
    notifyChanged();
}

void MotionConfigDialog::addPoint()
{
    if (m_curCam < 0 || m_curCam >= int(m_cams.size())) return;
    auto& t = m_cams[size_t(m_curCam)];
    CamPoint p{0.0, 0.0};
    if (!t.points.empty()) {
        // 往下续 1 个主轴单位、从轴持平：新点的主轴必然大于上一点，加出来不会立刻非法
        p.master = t.points.back().master + 1.0;
        p.slave = t.points.back().slave;
    }
    t.points.push_back(p);
    rebuildCamPoints();
    const int row = int(t.points.size()) - 1;
    m_points->setCurrentCell(row, 0);
    if (QListWidgetItem* it = m_camList->item(m_curCam))
        it->setText(CamNameText(m_curCam));
    updatePreview();
    notifyChanged();
}

void MotionConfigDialog::removePoint()
{
    if (m_curCam < 0 || m_curCam >= int(m_cams.size())) return;
    auto& t = m_cams[size_t(m_curCam)];
    const int r = m_points->currentRow();
    if (r < 0 || r >= int(t.points.size())) return;
    t.points.erase(t.points.begin() + r);
    rebuildCamPoints();
    if (!t.points.empty())
        m_points->setCurrentCell(std::min(r, int(t.points.size()) - 1), 0);
    if (QListWidgetItem* it = m_camList->item(m_curCam))
        it->setText(CamNameText(m_curCam));
    updatePreview();
    notifyChanged();
}

void MotionConfigDialog::movePoint(int delta)
{
    if (m_curCam < 0 || m_curCam >= int(m_cams.size())) return;
    auto& t = m_cams[size_t(m_curCam)];
    const int r = m_points->currentRow();
    const int other = r + delta;
    if (r < 0 || other < 0 || other >= int(t.points.size())) return;
    std::swap(t.points[size_t(r)], t.points[size_t(other)]);
    rebuildCamPoints();
    m_points->setCurrentCell(other, 0);
    updatePreview();
    notifyChanged();
}

void MotionConfigDialog::refreshCamButtons()
{
    const bool hasCam = m_curCam >= 0 && m_curCam < int(m_cams.size());
    const int r = m_points->currentRow();
    const int n = hasCam ? int(m_cams[size_t(m_curCam)].points.size()) : 0;
    m_addPointBtn->setEnabled(hasCam);
    m_delPointBtn->setEnabled(hasCam && r >= 0 && r < n);
    m_upPointBtn->setEnabled(hasCam && r > 0);
    m_downPointBtn->setEnabled(hasCam && r >= 0 && r + 1 < n);
}

void MotionConfigDialog::updatePreview()
{
    if (m_curCam >= 0 && m_curCam < int(m_cams.size()))
        m_preview->SetPoints(m_cams[size_t(m_curCam)].points,
                             m_cams[size_t(m_curCam)].periodic);
    else
        m_preview->SetPoints({}, false);
}

// ---- 结果与校验 ----

std::vector<AxisGroupConfig> MotionConfigDialog::Groups() const
{
    std::vector<AxisGroupConfig> out;
    for (int r = 0; r < m_groups->rowCount(); ++r) {
        const QTableWidgetItem* nameIt = m_groups->item(r, 0);
        const QTableWidgetItem* memIt = m_groups->item(r, 1);
        const QString name = nameIt ? nameIt->text().trimmed() : QString();
        if (name.isEmpty()) continue;   // 整行留空 = 顺手加的空行，不当组
        AxisGroupConfig g;
        g.name = name.toStdString();
        if (memIt != nullptr) g.axes = ParseMembers(memIt->text());
        out.push_back(std::move(g));
    }
    return out;
}

std::vector<CamTableConfig> MotionConfigDialog::CamTables() const
{
    auto out = m_cams;
    for (auto& t : out) {
        if (t.name.empty()) continue;
        // 明细里的名字/周期以控件为准（用户可能正在编辑、还没触发 textEdited）
        if (m_curCam >= 0 && m_curCam < int(out.size()) &&
            &t == &out[size_t(m_curCam)]) {
            t.name = m_camName->text().trimmed().toStdString();
            t.periodic = m_camPeriodic->isChecked();
        }
        // 空名的表直接丢掉（同 EtherCAT 轴表口径：空名行不算对象）
    }
    out.erase(std::remove_if(out.begin(), out.end(),
                             [](const CamTableConfig& t) { return t.name.empty(); }),
              out.end());
    return out;
}

bool MotionConfigDialog::Validate(QString* why) const
{
    if (why != nullptr) why->clear();
    // 1) 成员轴名解析：不认识的名字先点名，别让它变成"组里少了一个成员"
    for (int r = 0; r < m_groups->rowCount(); ++r) {
        const QTableWidgetItem* nameIt = m_groups->item(r, 0);
        const QTableWidgetItem* memIt = m_groups->item(r, 1);
        const QString gname = nameIt ? nameIt->text().trimmed() : QString();
        if (gname.isEmpty()) continue;
        const QString text = memIt ? memIt->text() : QString();
        for (const QString& tok : SplitTokens(text)) {
            bool numeric = false;
            const int v = tok.toInt(&numeric);
            const bool known =
                AxisIndexByName(tok) >= 0 ||
                (numeric && v >= 0 && v < int(m_cfg.axes.size()));
            if (!known) {
                if (why != nullptr)
                    *why = tr("轴组「%1」的成员「%2」不是已配置的轴名，也不是合法的 0 基轴号")
                               .arg(gname, tok);
                return false;
            }
        }
    }
    // 2) 其余规则（成员数/重复、名字全局唯一、凸轮表点数与主轴单调）走装载期同一函数
    ladderapp::EtherCatConfig probe = m_cfg;
    probe.groups = Groups();
    probe.camTables = CamTables();
    std::string err;
    if (!ladderapp::ValidateEtherCatConfig(probe, err)) {
        if (why != nullptr) *why = QString::fromStdString(err);
        return false;
    }
    return true;
}

QString MotionConfigDialog::Fingerprint() const
{
    QString s;
    for (int r = 0; r < m_groups->rowCount(); ++r) {
        const QTableWidgetItem* a = m_groups->item(r, 0);
        const QTableWidgetItem* b = m_groups->item(r, 1);
        s += (a ? a->text() : QString()) + QLatin1Char('|') +
             (b ? b->text() : QString()) + QLatin1Char('\n');
    }
    return s + CamsFingerprint(m_cams);
}

void MotionConfigDialog::notifyChanged()
{
    if (m_loading) return;
    const QString fp = Fingerprint();
    if (fp == m_lastFp) return;
    m_lastFp = fp;
    emit changed();
}
