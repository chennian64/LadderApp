#include "VisualizationDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>

#include "DeviceManager.h"

using ladderapp::HmiElement;
using ladderapp::HmiElementType;
using ladderapp::HmiPage;
using ladderapp::VisualizationConfig;

namespace {

QColor PaletteColor(int index)
{
    switch (index) {
        case 1: return QColor(QStringLiteral("#d05050"));
        case 2: return QColor(QStringLiteral("#3c78d8"));
        case 3: return QColor(QStringLiteral("#909090"));
        default: return QColor(QStringLiteral("#3ca03c"));
    }
}

QString NumberText(double v)
{
    if (std::floor(v) == v && std::fabs(v) < 1e15)
        return QString::number(static_cast<qint64>(v));
    return QString::number(v, 'g', 8);
}

QString TypeLabel(HmiElementType t)
{
    switch (t) {
        case HmiElementType::Label:   return QObject::tr("标签");
        case HmiElementType::Lamp:    return QObject::tr("指示灯");
        case HmiElementType::Button:  return QObject::tr("按钮");
        case HmiElementType::Numeric: return QObject::tr("数值");
        case HmiElementType::Bar:     return QObject::tr("棒图");
        case HmiElementType::AlarmTable:  return QObject::tr("报警表");
        case HmiElementType::AlarmBanner: return QObject::tr("报警横幅");
    }
    return QObject::tr("标签");
}

QColor AlarmPriorityColor(int priority)
{
    if (priority <= 10) return QColor(QStringLiteral("#c0392b"));
    if (priority <= 30) return QColor(QStringLiteral("#d68910"));
    return QColor(QStringLiteral("#2e6da4"));
}

QString AlarmStateText(const HmiAlarmItem& a)
{
    if (a.active && a.shadowed) return HmiCanvas::tr("活动·已自动确认");
    if (a.active && a.unacked) return HmiCanvas::tr("活动·未确认");
    if (a.active) return HmiCanvas::tr("活动");
    if (a.unacked) return HmiCanvas::tr("待确认");
    return HmiCanvas::tr("正常");
}

QString AlarmEventText(const QString& event)
{
    if (event == QLatin1String("raised")) return HmiCanvas::tr("报警发生");
    if (event == QLatin1String("cleared")) return HmiCanvas::tr("原因消失");
    if (event == QLatin1String("ack")) return HmiCanvas::tr("已确认");
    if (event == QLatin1String("autoack")) return HmiCanvas::tr("上级自动确认");
    return event;
}

bool IsCurrentAlarm(const HmiAlarmItem& a)
{
    return a.active || a.unacked;
}

bool MatchesFilter(const HmiAlarmItem& a, const QString& filter)
{
    return ladderapp::AlarmGroupFilterMatches(a.group.toStdString(), filter.toStdString());
}

QString AlarmBodyText(const HmiAlarmItem& a)
{
    return a.message.isEmpty() ? a.name : a.message;
}

}  // namespace

bool ParseHmiAlarmData(const QJsonObject& reply, std::vector<HmiAlarmItem>& live,
                       std::vector<HmiAlarmItem>& events, QString* why)
{
    live.clear();
    events.clear();
    const auto parseArray = [](const QJsonValue& value, std::vector<HmiAlarmItem>& out,
                               bool history, QString* err) {
        if (value.isUndefined() || value.isNull()) return true;
        if (!value.isArray()) {
            if (err) *err = history ? QStringLiteral("events 不是数组")
                                    : QStringLiteral("alarms 不是数组");
            return false;
        }
        for (const QJsonValue& v : value.toArray()) {
            if (!v.isObject()) {
                if (err) *err = history ? QStringLiteral("events 里有非对象项")
                                        : QStringLiteral("alarms 里有非对象项");
                return false;
            }
            const QJsonObject o = v.toObject();
            HmiAlarmItem it;
            it.name = o.value(QStringLiteral("name")).toString();
            it.message = o.value(QStringLiteral("message")).toString();
            it.className = o.value(QStringLiteral("class")).toString();
            it.group = o.value(QStringLiteral("group")).toString();
            it.priority = o.value(QStringLiteral("priority")).toInt(100);
            const QJsonValue valueField = o.value(QStringLiteral("value"));
            it.readable = o.value(QStringLiteral("readable")).toBool(false) &&
                          !valueField.isNull();
            it.value = valueField.toDouble(0.0);
            if (history) {
                it.event = o.value(QStringLiteral("event")).toString();
                it.wallClock = o.value(QStringLiteral("wallClock")).toString();
            } else {
                it.active = o.value(QStringLiteral("active")).toBool(false);
                // 协议里 acked = "当前没有未确认记录"；缺省当成已确认（不虚报红点）。
                it.unacked = !o.value(QStringLiteral("acked")).toBool(true);
                it.shadowed = o.value(QStringLiteral("shadowed")).toBool(false);
                it.activeSinceMs = static_cast<qint64>(
                    o.value(QStringLiteral("activeSinceMs")).toDouble(0.0));
            }
            out.push_back(std::move(it));
        }
        return true;
    };
    if (!parseArray(reply.value(QStringLiteral("alarms")), live, false, why)) return false;
    if (!parseArray(reply.value(QStringLiteral("events")), events, true, why)) return false;
    return true;
}

std::vector<HmiAlarmItem> HmiVisibleAlarms(const std::vector<HmiAlarmItem>& live,
                                           const QString& filter)
{
    std::vector<HmiAlarmItem> out;
    for (const auto& a : live)
        if (IsCurrentAlarm(a) && MatchesFilter(a, filter)) out.push_back(a);
    return out;
}

std::vector<HmiAlarmItem> HmiVisibleEvents(const std::vector<HmiAlarmItem>& events,
                                           const QString& filter)
{
    std::vector<HmiAlarmItem> out;
    for (auto it = events.rbegin(); it != events.rend(); ++it)
        if (MatchesFilter(*it, filter)) out.push_back(*it);   // newest first
    return out;
}

const HmiAlarmItem* HmiPickBanner(const std::vector<HmiAlarmItem>& live,
                                  const std::vector<HmiAlarmItem>& events,
                                  const ladderapp::HmiElement& element)
{
    const bool history = element.alarmHistory;
    const auto& source = history ? events : live;
    const HmiAlarmItem* best = nullptr;
    for (const auto& a : source) {
        if (!history && !IsCurrentAlarm(a)) continue;
        if (!MatchesFilter(a, QString::fromStdString(element.alarmFilter))) continue;
        if (best == nullptr) {
            best = &a;
            continue;
        }
        if (element.bannerCriterion == ladderapp::HmiAlarmBannerCriterion::Newest) {
            // 历史事件数组是旧→新，后出现的更新；活动行按激活时刻。
            if (history || a.activeSinceMs >= best->activeSinceMs) best = &a;
        } else if (a.priority < best->priority ||
                   (a.priority == best->priority &&
                    (history || a.activeSinceMs >= best->activeSinceMs))) {
            best = &a;
        }
    }
    return best;
}

// ===========================================================================
// HmiCanvas
// ===========================================================================
HmiCanvas::HmiCanvas(QWidget* parent) : QWidget(parent)
{
    setMouseTracking(true);
    setAutoFillBackground(false);
}

QSize HmiCanvas::sizeHint() const
{
    return QSize(m_page.width, m_page.height);
}

void HmiCanvas::setPage(const HmiPage& page)
{
    m_page = page;
    if (m_selected >= static_cast<int>(m_page.elements.size())) m_selected = -1;
    setFixedSize(page.width, page.height);
    update();
}

void HmiCanvas::setEditing(bool editing)
{
    m_editing = editing;
    update();
}

void HmiCanvas::setValues(const QHash<QString, double>& values, const QSet<QString>& missing)
{
    m_values = values;
    m_missing = missing;
    update();
}

void HmiCanvas::setAlarmData(const std::vector<HmiAlarmItem>& live,
                             const std::vector<HmiAlarmItem>& events, bool valid)
{
    m_liveAlarms = live;
    m_events = events;
    m_alarmsValid = valid;
    update();
}

void HmiCanvas::setSelected(int index)
{
    m_selected = index;
    update();
}

QRect HmiCanvas::ElementRect(const HmiElement& e) const
{
    return QRect(e.x, e.y, e.w, e.h);
}

int HmiCanvas::HitTest(const QPoint& pos) const
{
    // Topmost first: elements painted last win, which is what the eye expects.
    for (int i = static_cast<int>(m_page.elements.size()) - 1; i >= 0; --i)
        if (ElementRect(m_page.elements[std::size_t(i)]).contains(pos)) return i;
    return -1;
}

void HmiCanvas::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor base = palette().color(QPalette::Base);
    const QColor ink = palette().color(QPalette::Text);
    p.fillRect(rect(), base);

    // Grid: a light guide for dragging; not part of the saved page.
    QPen grid(palette().color(QPalette::Midlight));
    grid.setWidth(1);
    p.setPen(grid);
    for (int x = 0; x < m_page.width; x += 20)
        p.drawLine(x, 0, x, m_page.height);
    for (int y = 0; y < m_page.height; y += 20)
        p.drawLine(0, y, m_page.width, y);

    for (int i = 0; i < static_cast<int>(m_page.elements.size()); ++i) {
        const HmiElement& e = m_page.elements[std::size_t(i)];
        QRect r = ElementRect(e);
        if (i == m_dragIndex && !m_dragRect.isNull()) r = m_dragRect;
        const QString var = QString::fromStdString(e.var);
        const bool known = !var.isEmpty() && !m_missing.contains(var);
        const double value = m_values.value(var, 0.0);
        const bool on = value > 0.5;

        switch (e.type) {
            case HmiElementType::Label: {
                p.setPen(ink);
                p.drawText(r, Qt::AlignLeft | Qt::AlignVCenter,
                           fontMetrics().elidedText(QString::fromStdString(e.text),
                                                    Qt::ElideRight, r.width()));
                break;
            }
            case HmiElementType::Lamp: {
                const QColor onColor = PaletteColor(e.color);
                const QColor fill = (known && on) ? onColor : QColor(70, 70, 70);
                p.setPen(QPen((known && on) ? onColor.darker(170) : QColor(110, 110, 110), 2));
                p.setBrush(fill);
                const int d = std::min(r.width(), r.height());
                p.drawEllipse(QRect(r.center().x() - d / 2, r.center().y() - d / 2, d, d));
                break;
            }
            case HmiElementType::Button: {
                const QColor c = PaletteColor(e.color);
                p.setPen(QPen(c.darker(160), 2));
                p.setBrush(c);
                p.drawRoundedRect(r, 6, 6);
                p.setPen(Qt::white);
                const QString caption = QString::fromStdString(e.text).isEmpty()
                                            ? var
                                            : QString::fromStdString(e.text);
                p.drawText(r, Qt::AlignCenter,
                           fontMetrics().elidedText(caption, Qt::ElideRight, r.width() - 10));
                break;
            }
            case HmiElementType::Numeric: {
                p.setPen(QPen(palette().color(QPalette::Mid), 1));
                p.setBrush(palette().color(QPalette::AlternateBase));
                p.drawRoundedRect(r, 4, 4);
                p.setPen(ink);
                QString text = known ? NumberText(value) : QStringLiteral("—");
                if (!e.text.empty()) text += QString::fromStdString(e.text);
                p.drawText(r.adjusted(6, 0, -6, 0), Qt::AlignLeft | Qt::AlignVCenter, text);
                break;
            }
            case HmiElementType::Bar: {
                p.setPen(QPen(palette().color(QPalette::Mid), 1));
                p.setBrush(palette().color(QPalette::AlternateBase));
                p.drawRect(r);
                double ratio = 0.0;
                if (known && e.max > e.min)
                    ratio = (value - e.min) / (e.max - e.min);
                ratio = std::clamp(ratio, 0.0, 1.0);
                QRect fill = r.adjusted(2, 2, -2, -2);
                fill.setWidth(static_cast<int>(fill.width() * ratio));
                p.setPen(Qt::NoPen);
                p.setBrush(PaletteColor(e.color));
                p.drawRect(fill);
                p.setPen(ink);
                p.drawText(r.adjusted(4, 0, -4, 0), Qt::AlignLeft | Qt::AlignVCenter,
                           known ? NumberText(value) : QStringLiteral("—"));
                break;
            }
            case HmiElementType::AlarmTable:
                DrawAlarmTable(p, e, r);
                break;
            case HmiElementType::AlarmBanner:
                DrawAlarmBanner(p, e, r);
                break;
        }

        if (m_editing && i == m_selected) {
            QPen sel(palette().color(QPalette::Highlight));
            sel.setStyle(Qt::DashLine);
            p.setPen(sel);
            p.setBrush(Qt::NoBrush);
            p.drawRect(r.adjusted(-2, -2, 2, 2));
        }
    }
}

void HmiCanvas::DrawAlarmTable(QPainter& p, const HmiElement& e, const QRect& r) const
{
    const QColor ink = palette().color(QPalette::Text);
    const QColor mid = palette().color(QPalette::Mid);
    const QColor alt = palette().color(QPalette::AlternateBase);
    const QColor disabled = palette().color(QPalette::Disabled, QPalette::Text);
    const bool history = e.alarmHistory;
    const QString filter = QString::fromStdString(e.alarmFilter);
    const std::vector<HmiAlarmItem> rows =
        history ? HmiVisibleEvents(m_events, filter) : HmiVisibleAlarms(m_liveAlarms, filter);

    constexpr int kTitleH = 24;
    constexpr int kHeaderH = 20;
    constexpr int kRowH = 20;
    QString title = QString::fromStdString(e.text);
    if (title.isEmpty()) title = tr("报警");
    p.setPen(ink);
    p.drawText(QRect(r.x() + 6, r.y() + 2, std::max(1, r.width() - 12), kTitleH - 2),
               Qt::AlignLeft | Qt::AlignVCenter,
               fontMetrics().elidedText(title, Qt::ElideRight, std::max(1, r.width() - 12)));
    p.setPen(QPen(mid, 1));
    p.setBrush(Qt::NoBrush);
    p.drawRect(r);

    QStringList headers;
    std::array<double, 5> weights{};
    int cols = 0;
    if (history) {
        headers << tr("时间") << tr("事件") << tr("名称") << tr("消息");
        weights = {1.6, 0.8, 1.1, 2.5};
        cols = 4;
    } else {
        headers << tr("状态") << tr("名称") << tr("消息") << tr("等级") << tr("组");
        weights = {0.9, 1.1, 2.4, 0.9, 0.9};
        cols = 5;
    }
    const int contentW = std::max(1, r.width() - 2);
    std::vector<int> colW(std::size_t(cols), 0);
    if (contentW >= 340) {
        // 状态/等级/组都有固定含义，按文字宽带给足；剩下的全给消息列。
        if (history) {
            const int timeW = std::min(190, std::max(120, contentW * 32 / 100));
            const int eventW = std::min(100, std::max(60, contentW * 16 / 100));
            const int nameW = std::min(120, std::max(70, contentW * 18 / 100));
            colW = {timeW, eventW, nameW, std::max(20, contentW - timeW - eventW - nameW)};
        } else {
            const int stateW = std::min(110, std::max(88, contentW * 19 / 100));
            const int nameW = std::min(120, std::max(70, contentW * 18 / 100));
            const int classW = std::min(120, std::max(88, contentW * 21 / 100));
            const int groupW = std::min(90, std::max(60, contentW * 15 / 100));
            colW = {stateW, nameW, std::max(20, contentW - stateW - nameW - classW - groupW),
                    classW, groupW};
        }
    } else {
        double totalWeight = 0.0;
        for (int c = 0; c < cols; ++c) totalWeight += weights[std::size_t(c)];
        int used = 0;
        for (int c = 0; c + 1 < cols; ++c) {
            colW[std::size_t(c)] =
                std::max(16, static_cast<int>(contentW * weights[std::size_t(c)] /
                                              totalWeight));
            used += colW[std::size_t(c)];
        }
        colW[std::size_t(cols - 1)] = std::max(16, contentW - used);
    }
    const int headerTop = r.y() + kTitleH;
    p.fillRect(QRect(r.x() + 1, headerTop, contentW, kHeaderH), alt);
    const auto cellRect = [&](int col, int top) {
        int x = r.x() + 1;
        for (int c = 0; c < col; ++c) x += colW[std::size_t(c)];
        return QRect(x, top, colW[std::size_t(col)], kRowH);
    };
    for (int c = 0; c < cols; ++c) {
        QRect cell = cellRect(c, headerTop);
        cell.setHeight(kHeaderH);
        p.setPen(ink);
        p.drawText(cell.adjusted(4, 0, -2, 0), Qt::AlignLeft | Qt::AlignVCenter,
                   fontMetrics().elidedText(headers[c], Qt::ElideRight,
                                            std::max(1, cell.width() - 6)));
    }
    const int rowsTop = headerTop + kHeaderH;
    p.setPen(QPen(mid, 1));
    p.drawLine(r.x() + 1, rowsTop, r.right() - 1, rowsTop);

    const int maxRows = std::max(0, (r.y() + r.height() - rowsTop - 2) / kRowH);
    const int shown = std::min<int>(static_cast<int>(rows.size()), maxRows);
    if (!m_alarmsValid) {
        p.setPen(disabled);
        p.drawText(QRect(r.x() + 4, rowsTop, contentW - 8,
                         std::max(1, r.bottom() - rowsTop - 2)),
                   Qt::AlignCenter | Qt::TextWordWrap,
                   tr("无报警数据（在线预览未连接）"));
        return;
    }
    if (shown == 0) {
        p.setPen(disabled);
        p.drawText(QRect(r.x() + 4, rowsTop, contentW - 8,
                         std::max(1, r.bottom() - rowsTop - 2)),
                   Qt::AlignCenter,
                   history ? tr("无报警事件") : tr("无活动报警"));
        return;
    }
    for (int i = 0; i < shown; ++i) {
        const HmiAlarmItem& a = rows[std::size_t(i)];
        const int top = rowsTop + i * kRowH;
        if (i % 2 != 0) p.fillRect(QRect(r.x() + 1, top, contentW, kRowH), alt);
        QStringList cells;
        QColor stateColor = ink;
        if (history) {
            cells << a.wallClock << AlarmEventText(a.event) << a.name << AlarmBodyText(a);
            if (a.event == QLatin1String("raised") || a.event == QLatin1String("autoack"))
                stateColor = AlarmPriorityColor(a.priority);
        } else {
            cells << AlarmStateText(a) << a.name << AlarmBodyText(a)
                  << QStringLiteral("%1 (%2)").arg(a.className).arg(a.priority) << a.group;
            if (a.unacked) stateColor = AlarmPriorityColor(a.priority);
            if (a.shadowed) stateColor = disabled;
        }
        for (int c = 0; c < cols; ++c) {
            const QRect cell = cellRect(c, top);
            p.setPen(c == 0 ? stateColor : ink);
            p.drawText(cell.adjusted(4, 0, -2, 0), Qt::AlignLeft | Qt::AlignVCenter,
                       fontMetrics().elidedText(
                           c < cells.size() ? cells[c] : QString(), Qt::ElideRight,
                           std::max(1, cell.width() - 6)));
        }
    }
}

void HmiCanvas::DrawAlarmBanner(QPainter& p, const HmiElement& e, const QRect& r) const
{
    const QString prefix = QString::fromStdString(e.text);
    const bool history = e.alarmHistory;
    const HmiAlarmItem* pick =
        m_alarmsValid ? HmiPickBanner(m_liveAlarms, m_events, e) : nullptr;
    QString text;
    QColor fill(QStringLiteral("#707070"));
    if (!m_alarmsValid) {
        text = prefix + tr("无报警数据（在线预览未连接）");
    } else if (pick == nullptr) {
        text = prefix + (history ? tr("无报警事件") : tr("无活动报警"));
    } else {
        const QString state = history ? AlarmEventText(pick->event) : AlarmStateText(*pick);
        text = prefix + state + QStringLiteral(" · ") + AlarmBodyText(*pick);
        if (!pick->className.isEmpty())
            text += QStringLiteral(" [") + pick->className + QLatin1Char(']');
        fill = AlarmPriorityColor(pick->priority);
        if (!history && pick->unacked) fill = fill.darker(110);
    }
    p.setPen(QPen(fill.darker(160), 2));
    p.setBrush(fill);
    p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 4, 4);
    p.setPen(Qt::white);
    p.drawText(r.adjusted(10, 0, -10, 0), Qt::AlignLeft | Qt::AlignVCenter,
               fontMetrics().elidedText(text, Qt::ElideRight,
                                        std::max(1, r.width() - 20)));
}

void HmiCanvas::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    const int hit = HitTest(event->pos());
    m_selected = hit;
    emit elementSelected(hit);
    if (hit < 0) {
        update();
        return;
    }
    const HmiElement& e = m_page.elements[std::size_t(hit)];
    if (!m_editing && e.type == HmiElementType::Button && !e.var.empty()) {
        const QString var = QString::fromStdString(e.var);
        const bool on = m_values.value(var, 0.0) > 0.5;
        emit buttonClicked(var, !on);
    }
    m_dragIndex = hit;
    m_dragRect = ElementRect(e);
    m_dragOffset = event->pos() - m_dragRect.topLeft();
    update();
}

void HmiCanvas::mouseMoveEvent(QMouseEvent* event)
{
    if (m_dragIndex < 0 || !m_editing) {
        QWidget::mouseMoveEvent(event);
        return;
    }
    const HmiElement& e = m_page.elements[std::size_t(m_dragIndex)];
    QPoint topLeft = event->pos() - m_dragOffset;
    // Snap to a 4px grid: hand-placed panels look aligned without a snap toggle.
    topLeft.setX((topLeft.x() / 4) * 4);
    topLeft.setY((topLeft.y() / 4) * 4);
    topLeft.setX(std::clamp(topLeft.x(), 0, std::max(0, m_page.width - e.w)));
    topLeft.setY(std::clamp(topLeft.y(), 0, std::max(0, m_page.height - e.h)));
    m_dragRect = QRect(topLeft, QSize(e.w, e.h));
    update();
}

void HmiCanvas::mouseReleaseEvent(QMouseEvent* event)
{
    if (m_dragIndex >= 0 && event->button() == Qt::LeftButton) {
        const int index = m_dragIndex;
        const QRect r = m_dragRect;
        m_dragIndex = -1;
        m_dragRect = QRect();
        if (index >= 0 && index < static_cast<int>(m_page.elements.size())) {
            const HmiElement& e = m_page.elements[std::size_t(index)];
            if (r.topLeft() != QPoint(e.x, e.y)) emit elementMoved(index, r);
        }
        update();
    }
    QWidget::mouseReleaseEvent(event);
}

// ===========================================================================
// VisualizationDialog
// ===========================================================================
VisualizationDialog::VisualizationDialog(const ladderapp::ProjectDoc& doc,
                                         DeviceManager* device, QWidget* parent,
                                         bool embedded)
    : QDialog(parent), m_device(device)
{
    if (m_device != nullptr)
        connect(m_device, &QObject::destroyed, this, [this] { m_device = nullptr; });
    if (!embedded) {
        setWindowTitle(tr("可视化"));
        setMinimumSize(1100, 620);
    }
    auto* main = new QHBoxLayout(this);

    // ---- left: page selector + canvas ----
    auto* left = new QVBoxLayout;
    auto* pageRow = new QHBoxLayout;
    pageRow->addWidget(new QLabel(tr("画面："), this));
    m_pages = new QComboBox(this);
    m_pages->setObjectName(QStringLiteral("visuPages"));
    m_pages->setMinimumWidth(180);
    pageRow->addWidget(m_pages);
    auto* addPageBtn = new QPushButton(tr("新建画面"), this);
    auto* renamePageBtn = new QPushButton(tr("重命名…"), this);
    auto* delPageBtn = new QPushButton(tr("删除画面"), this);
    addPageBtn->setObjectName(QStringLiteral("visuPageAdd"));
    renamePageBtn->setObjectName(QStringLiteral("visuPageRename"));
    delPageBtn->setObjectName(QStringLiteral("visuPageRemove"));
    pageRow->addWidget(addPageBtn);
    pageRow->addWidget(renamePageBtn);
    pageRow->addWidget(delPageBtn);
    pageRow->addStretch(1);
    left->addLayout(pageRow);

    auto* bar = new QHBoxLayout;
    bar->addWidget(new QLabel(tr("添加元素："), this));
    m_type = new QComboBox(this);
    m_type->setObjectName(QStringLiteral("visuType"));
    m_type->addItem(tr("标签"), int(HmiElementType::Label));
    m_type->addItem(tr("指示灯"), int(HmiElementType::Lamp));
    m_type->addItem(tr("按钮"), int(HmiElementType::Button));
    m_type->addItem(tr("数值"), int(HmiElementType::Numeric));
    m_type->addItem(tr("棒图"), int(HmiElementType::Bar));
    m_type->addItem(tr("报警表"), int(HmiElementType::AlarmTable));
    m_type->addItem(tr("报警横幅"), int(HmiElementType::AlarmBanner));
    bar->addWidget(m_type);
    auto* addBtn = new QPushButton(tr("添加"), this);
    auto* delBtn = new QPushButton(tr("删除选中"), this);
    addBtn->setObjectName(QStringLiteral("visuAdd"));
    delBtn->setObjectName(QStringLiteral("visuRemove"));
    bar->addWidget(addBtn);
    bar->addWidget(delBtn);
    bar->addStretch(1);
    m_live = new QCheckBox(tr("在线预览"), this);
    m_live->setObjectName(QStringLiteral("visuLive"));
    bar->addWidget(m_live);
    left->addLayout(bar);

    m_canvas = new HmiCanvas(this);
    m_canvas->setObjectName(QStringLiteral("visuCanvas"));
    auto* scroll = new QScrollArea(this);
    scroll->setWidget(m_canvas);
    scroll->setWidgetResizable(false);
    scroll->setAlignment(Qt::AlignCenter);
    left->addWidget(scroll, 1);
    m_pageHint = new QLabel(this);
    m_pageHint->setObjectName(QStringLiteral("hintLabel"));
    m_pageHint->setWordWrap(true);
    left->addWidget(m_pageHint);
    main->addLayout(left, 1);

    // ---- right: properties ----
    auto* box = new QGroupBox(tr("元素属性"), this);
    box->setFixedWidth(300);
    auto* form = new QFormLayout(box);
    m_form = form;
    m_text = new QLineEdit(box);
    m_var = new QLineEdit(box);
    m_var->setObjectName(QStringLiteral("visuVar"));
    m_x = new QSpinBox(box);
    m_y = new QSpinBox(box);
    m_w = new QSpinBox(box);
    m_h = new QSpinBox(box);
    for (QSpinBox* s : {m_x, m_y}) s->setRange(0, 4000);
    for (QSpinBox* s : {m_w, m_h}) s->setRange(8, 4000);
    m_min = new QDoubleSpinBox(box);
    m_max = new QDoubleSpinBox(box);
    for (QDoubleSpinBox* s : {m_min, m_max}) {
        s->setRange(-1e9, 1e9);
        s->setDecimals(2);
    }
    m_color = new QComboBox(box);
    m_color->addItem(tr("绿色"), 0);
    m_color->addItem(tr("红色"), 1);
    m_color->addItem(tr("蓝色"), 2);
    m_color->addItem(tr("灰色"), 3);
    m_alarmFilter = new QLineEdit(box);
    m_alarmFilter->setObjectName(QStringLiteral("visuAlarmFilter"));
    m_alarmFilter->setPlaceholderText(QStringLiteral("__All / Group1,Group2 / __none"));
    m_alarmFilter->setToolTip(
        tr("逗号分隔的组名，或 __All（全部）/ __none（未分组）；空串不允许。"));
    m_alarmMode = new QComboBox(box);
    m_alarmMode->setObjectName(QStringLiteral("visuAlarmMode"));
    m_alarmMode->addItem(tr("活动报警"), 0);
    m_alarmMode->addItem(tr("历史事件"), 1);
    m_alarmMode->setToolTip(tr("活动报警 = 当前活动/待确认；历史事件 = 设备的报警历史。"));
    m_bannerCriterion = new QComboBox(box);
    m_bannerCriterion->setObjectName(QStringLiteral("visuBannerCriterion"));
    m_bannerCriterion->addItem(tr("最新一条"), int(ladderapp::HmiAlarmBannerCriterion::Newest));
    m_bannerCriterion->addItem(tr("最重要一条"),
                               int(ladderapp::HmiAlarmBannerCriterion::MostImportant));
    m_bannerCriterion->setToolTip(
        tr("最新 = 最近激活/最近事件；最重要 = 优先级数值最小（同级取更新的）。"));
    m_text->setToolTip(tr("报警表/横幅里作为标题或前缀。"));
    form->addRow(tr("文字 / 单位"), m_text);
    form->addRow(tr("绑定变量"), m_var);
    form->addRow(tr("报警组过滤"), m_alarmFilter);
    form->addRow(tr("报警数据"), m_alarmMode);
    form->addRow(tr("横幅筛选"), m_bannerCriterion);
    form->addRow(tr("X"), m_x);
    form->addRow(tr("Y"), m_y);
    form->addRow(tr("宽"), m_w);
    form->addRow(tr("高"), m_h);
    form->addRow(tr("量程下限"), m_min);
    form->addRow(tr("量程上限"), m_max);
    form->addRow(tr("颜色"), m_color);
    main->addWidget(box);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("hintLabel"));
    m_status->setWordWrap(true);
    left->addWidget(m_status);

    m_poll = new QTimer(this);
    m_poll->setInterval(500);
    connect(m_poll, &QTimer::timeout, this, [this] { pollValues(); });

    connect(addBtn, &QPushButton::clicked, this, [this] { addElement(); });
    connect(delBtn, &QPushButton::clicked, this, [this] { removeElement(); });
    connect(addPageBtn, &QPushButton::clicked, this, [this] { addPage(); });
    connect(renamePageBtn, &QPushButton::clicked, this, [this] { renamePage(); });
    connect(delPageBtn, &QPushButton::clicked, this, [this] { removePage(); });
    connect(m_pages, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (m_loading) return;
                if (index < 0 || index >= static_cast<int>(m_cfg.pages.size())) return;
                m_page = index;
                m_selected = -1;
                m_canvas->setPage(Page());
                m_canvas->setSelected(-1);
                refreshProperties();
                updatePageHint();
                setStatus(tr("画面「%1」· %2 个元素")
                              .arg(QString::fromStdString(Page().name))
                              .arg(Page().elements.size()),
                          false);
            });
    connect(m_live, &QCheckBox::toggled, this, [this](bool on) {
        if (on) {
            m_poll->start();
            pollValues();
        } else {
            m_poll->stop();
            m_canvas->setValues(QHash<QString, double>{}, QSet<QString>{});
            m_canvas->setAlarmData({}, {}, false);
            setStatus(tr("已退出在线预览"), false);
        }
    });
    connect(m_canvas, &HmiCanvas::elementSelected, this, [this](int index) {
        m_selected = index;
        refreshProperties();
    });
    connect(m_canvas, &HmiCanvas::elementMoved, this, [this](int index, const QRect& r) {
        if (index < 0 || index >= static_cast<int>(Page().elements.size())) return;
        HmiElement& e = Page().elements[std::size_t(index)];
        e.x = r.x();
        e.y = r.y();
        m_canvas->setPage(Page());
        refreshProperties();
        commit();
    });
    connect(m_canvas, &HmiCanvas::buttonClicked, this,
            [this](const QString& var, bool nextValue) {
                if (m_device == nullptr || !m_device->IsConnected()) {
                    setStatus(tr("按钮写值需要在线设备（勾了在线预览也不等于连上了设备）"), true);
                    return;
                }
                QPointer<VisualizationDialog> self(this);
                m_device->RequestSetVars(QJsonObject{{var, nextValue}},
                                         [self](bool ok, const QString& note) {
                                             if (self == nullptr) return;
                                             self->setStatus(note, !ok);
                                         });
            });

    // Property edits apply immediately; the guard keeps rebuild() from echoing.
    const auto onChange = [this] {
        if (!m_loading) applyProperties();
    };
    connect(m_text, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_var, &QLineEdit::textChanged, this, [onChange](const QString&) { onChange(); });
    connect(m_x, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_y, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_w, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_h, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onChange](int) { onChange(); });
    connect(m_min, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [onChange](double) { onChange(); });
    connect(m_max, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [onChange](double) { onChange(); });
    connect(m_color, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_alarmFilter, &QLineEdit::textChanged, this,
            [onChange](const QString&) { onChange(); });
    connect(m_alarmMode, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });
    connect(m_bannerCriterion, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onChange](int) { onChange(); });

    rebuild(doc);
}

HmiPage& VisualizationDialog::Page()
{
    if (m_cfg.pages.empty()) {
        HmiPage p;
        m_cfg.pages.push_back(p);
    }
    if (m_page < 0 || m_page >= static_cast<int>(m_cfg.pages.size())) m_page = 0;
    return m_cfg.pages[static_cast<std::size_t>(m_page)];
}

void VisualizationDialog::Reload(const ladderapp::ProjectDoc& doc)
{
    rebuild(doc);
}

int VisualizationDialog::ElementCount() const
{
    if (m_page < 0 || m_page >= static_cast<int>(m_cfg.pages.size())) return 0;
    return static_cast<int>(m_cfg.pages[static_cast<std::size_t>(m_page)].elements.size());
}

void VisualizationDialog::rebuild(const ladderapp::ProjectDoc& doc)
{
    m_candidates.clear();
    for (const auto& [name, type] : ladderapp::VisibleVarDecls(doc)) {
        Q_UNUSED(type);
        const QString n = QString::fromStdString(name);
        if (!m_candidates.contains(n)) m_candidates << n;
    }
    m_cfg = doc.visualizations;
    if (m_cfg.pages.empty()) m_cfg.pages.push_back(HmiPage{});  // blank page in memory only
    if (m_page < 0 || m_page >= static_cast<int>(m_cfg.pages.size())) m_page = 0;
    refreshPages(m_page);
    m_canvas->setEditing(true);
    m_canvas->setAlarmData({}, {}, false);
    setStatus(tr("%1 个元素（修改即写入工程）").arg(Page().elements.size()), false);
}

void VisualizationDialog::refreshPages(int select)
{
    m_loading = true;
    m_pages->clear();
    for (const auto& p : m_cfg.pages)
        m_pages->addItem(QString::fromStdString(p.name));
    if (select >= 0 && select < m_pages->count()) m_pages->setCurrentIndex(select);
    m_loading = false;
    m_page = m_pages->currentIndex() >= 0 ? m_pages->currentIndex() : 0;
    m_selected = -1;
    m_canvas->setPage(Page());
    m_canvas->setSelected(-1);
    refreshProperties();
    updatePageHint();
}

void VisualizationDialog::updatePageHint()
{
    m_pageHint->setText(
        tr("画面「%1」· %2×%3，共 %4 个画面。拖动元素调整位置；尺寸/变量/文字在右侧改。")
            .arg(QString::fromStdString(Page().name))
            .arg(Page().width)
            .arg(Page().height)
            .arg(m_cfg.pages.size()));
}

void VisualizationDialog::addPage()
{
    // Suggest the first free "Page N" so the dialog opens with a usable name.
    int n = static_cast<int>(m_cfg.pages.size()) + 1;
    QString suggestion;
    for (;; ++n) {
        suggestion = tr("Page %1").arg(n);
        bool used = false;
        for (const auto& p : m_cfg.pages) {
            if (QString::fromStdString(p.name).compare(suggestion,
                                                       Qt::CaseInsensitive) == 0) {
                used = true;
                break;
            }
        }
        if (!used) break;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("新建画面"), tr("画面名："),
                                               QLineEdit::Normal, suggestion, &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    for (const auto& p : m_cfg.pages) {
        if (QString::fromStdString(p.name).compare(name, Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, tr("新建画面"),
                                 tr("画面「%1」已存在").arg(name));
            return;
        }
    }
    HmiPage page;
    page.name = name.toStdString();
    m_cfg.pages.push_back(page);
    m_page = static_cast<int>(m_cfg.pages.size()) - 1;
    refreshPages(m_page);
    commit();
}

void VisualizationDialog::renamePage()
{
    if (m_cfg.pages.empty()) return;
    HmiPage& page = Page();
    const QString oldName = QString::fromStdString(page.name);
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("重命名画面"), tr("画面名："),
                                               QLineEdit::Normal, oldName, &ok)
                             .trimmed();
    if (!ok || name.isEmpty() || name == oldName) return;
    for (const auto& other : m_cfg.pages) {
        if (&other == &page) continue;
        if (QString::fromStdString(other.name).compare(name, Qt::CaseInsensitive) == 0) {
            QMessageBox::warning(this, tr("重命名画面"),
                                 tr("画面「%1」已存在").arg(name));
            return;
        }
    }
    page.name = name.toStdString();
    refreshPages(m_page);
    commit();
}

void VisualizationDialog::removePage()
{
    if (m_cfg.pages.size() <= 1) {
        setStatus(tr("至少保留一个画面（空表 = 没有可视化）"), true);
        return;
    }
    const QString name = QString::fromStdString(Page().name);
    if (QMessageBox::question(this, tr("删除画面"),
                              tr("删除画面「%1」及其 %2 个元素？")
                                  .arg(name)
                                  .arg(Page().elements.size())) != QMessageBox::Yes)
        return;
    m_cfg.pages.erase(m_cfg.pages.begin() + m_page);
    if (m_page >= static_cast<int>(m_cfg.pages.size()))
        m_page = static_cast<int>(m_cfg.pages.size()) - 1;
    refreshPages(m_page);
    commit();
}

void VisualizationDialog::refreshProperties()
{
    m_loading = true;
    const bool has = m_selected >= 0 &&
                     m_selected < static_cast<int>(Page().elements.size());
    const HmiElementType type =
        has ? Page().elements[std::size_t(m_selected)].type : HmiElementType::Label;
    const bool alarm = has && IsAlarmHmiElement(type);
    const bool bar = has && type == HmiElementType::Bar;
    const bool usesVar = has && !alarm && type != HmiElementType::Label;
    const bool usesColor = has && (type == HmiElementType::Lamp ||
                                   type == HmiElementType::Button || bar);
    for (QWidget* w : {static_cast<QWidget*>(m_text), static_cast<QWidget*>(m_x),
                       static_cast<QWidget*>(m_y), static_cast<QWidget*>(m_w),
                       static_cast<QWidget*>(m_h)})
        w->setEnabled(has);
    m_var->setEnabled(usesVar);
    m_min->setEnabled(bar);
    m_max->setEnabled(bar);
    m_color->setEnabled(usesColor);
    m_alarmFilter->setEnabled(alarm);
    m_alarmMode->setEnabled(alarm);
    m_bannerCriterion->setEnabled(has && type == HmiElementType::AlarmBanner);
    if (m_form != nullptr) {
        // 行级隐藏：不把"这条元素用不上"的字段留成可编辑，免得用户以为填了会生效。
        m_form->setRowVisible(m_var, usesVar);
        m_form->setRowVisible(m_min, bar);
        m_form->setRowVisible(m_max, bar);
        m_form->setRowVisible(m_color, usesColor);
        m_form->setRowVisible(m_alarmFilter, alarm);
        m_form->setRowVisible(m_alarmMode, alarm);
        m_form->setRowVisible(m_bannerCriterion, has && type == HmiElementType::AlarmBanner);
    }
    if (has) {
        const HmiElement& e = Page().elements[std::size_t(m_selected)];
        m_text->setText(QString::fromStdString(e.text));
        m_var->setText(QString::fromStdString(e.var));
        m_x->setValue(e.x);
        m_y->setValue(e.y);
        m_w->setValue(e.w);
        m_h->setValue(e.h);
        m_min->setValue(e.min);
        m_max->setValue(e.max);
        m_color->setCurrentIndex(std::clamp(e.color, 0, 3));
        if (alarm) {
            m_alarmFilter->setText(QString::fromStdString(e.alarmFilter));
            const int mode = m_alarmMode->findData(e.alarmHistory ? 1 : 0);
            m_alarmMode->setCurrentIndex(mode < 0 ? 0 : mode);
            const int criterion =
                m_bannerCriterion->findData(int(e.bannerCriterion));
            m_bannerCriterion->setCurrentIndex(criterion < 0 ? 0 : criterion);
        }
    }
    m_loading = false;
}

void VisualizationDialog::applyProperties()
{
    if (m_selected < 0 || m_selected >= static_cast<int>(Page().elements.size())) return;
    HmiElement& e = Page().elements[std::size_t(m_selected)];
    e.text = m_text->text().toStdString();
    e.x = m_x->value();
    e.y = m_y->value();
    e.w = m_w->value();
    e.h = m_h->value();
    if (IsAlarmHmiElement(e.type)) {
        e.alarmFilter = m_alarmFilter->text().trimmed().toStdString();
        e.alarmHistory = m_alarmMode->currentData().toInt() == 1;
        e.bannerCriterion = static_cast<ladderapp::HmiAlarmBannerCriterion>(
            m_bannerCriterion->currentData().toInt());
    } else {
        e.var = m_var->text().trimmed().toStdString();
        e.min = m_min->value();
        e.max = m_max->value();
        e.color = m_color->currentData().toInt();
    }
    m_canvas->setPage(Page());
    m_canvas->setSelected(m_selected);
    commit();
}

void VisualizationDialog::addElement()
{
    const auto type = static_cast<HmiElementType>(m_type->currentData().toInt());
    const bool alarm = IsAlarmHmiElement(type);
    const bool needsVar = type != HmiElementType::Label && !alarm;
    if (needsVar && m_candidates.isEmpty()) {
        setStatus(tr("工程里还没有可绑定的变量：先声明变量，再加指示灯/按钮/数值/棒图"),
                  true);
        return;
    }
    HmiElement e;
    e.type = type;
    const int count = static_cast<int>(Page().elements.size());
    e.x = 20 + (count % 6) * 24;
    e.y = 20 + (count / 6) * 24;
    switch (type) {
        case HmiElementType::Label:   e.w = 140; e.h = 32; break;
        case HmiElementType::Lamp:    e.w = 48;  e.h = 48; break;
        case HmiElementType::Button:  e.w = 120; e.h = 40; break;
        case HmiElementType::Numeric: e.w = 140; e.h = 36; break;
        case HmiElementType::Bar:     e.w = 200; e.h = 32; break;
        case HmiElementType::AlarmTable:  e.w = 520; e.h = 150; break;
        case HmiElementType::AlarmBanner: e.w = 520; e.h = 40; break;
    }
    e.text = TypeLabel(type).toStdString();
    if (needsVar) e.var = m_candidates.first().toStdString();
    // Keep it inside the page even if the grid position ran off the edge.
    e.x = std::min(e.x, std::max(0, Page().width - e.w));
    e.y = std::min(e.y, std::max(0, Page().height - e.h));
    Page().elements.push_back(e);
    m_selected = static_cast<int>(Page().elements.size()) - 1;
    m_canvas->setPage(Page());
    m_canvas->setSelected(m_selected);
    refreshProperties();
    commit();
}

void VisualizationDialog::removeElement()
{
    if (m_selected < 0 || m_selected >= static_cast<int>(Page().elements.size())) {
        setStatus(tr("先在画布上选中一个元素"), true);
        return;
    }
    Page().elements.erase(Page().elements.begin() + m_selected);
    m_selected = -1;
    m_canvas->setPage(Page());
    m_canvas->setSelected(-1);
    refreshProperties();
    commit();
}

void VisualizationDialog::commit()
{
    std::string why;
    if (!ladderapp::ValidateVisualization(m_cfg, why)) {
        m_invalid = true;
        setStatus(tr("未写入工程：%1").arg(QString::fromStdString(why)), true);
        return;
    }
    m_invalid = false;
    setStatus(tr("已写入工程（画面「%1」%2 个元素，共 %3 个画面）")
                  .arg(QString::fromStdString(Page().name))
                  .arg(Page().elements.size())
                  .arg(m_cfg.pages.size()),
              false);
    emit visualizationChanged(m_cfg);
}

void VisualizationDialog::pollValues()
{
    if (!m_live->isChecked() || !isVisible()) return;
    if (m_device == nullptr || !m_device->IsConnected()) {
        setStatus(tr("在线预览：未连接设备"), true);
        m_canvas->setAlarmData({}, {}, false);
        return;
    }
    QStringList names;
    bool needAlarms = false;
    for (const auto& e : Page().elements) {
        if (IsAlarmHmiElement(e.type)) {
            needAlarms = true;   // 报警元素不绑变量，数据来自 GetAlarms
            continue;
        }
        if (e.type == HmiElementType::Label || e.var.empty()) continue;
        const QString n = QString::fromStdString(e.var);
        if (!names.contains(n)) names << n;
    }
    if (names.isEmpty()) {
        m_canvas->setValues(QHash<QString, double>{}, QSet<QString>{});
    } else {
        QPointer<VisualizationDialog> self(this);
        m_device->RequestVars(
            names, [self](bool ok, const QJsonObject& vars, const QString& why) {
                if (self == nullptr) return;
                if (!ok) {
                    self->setStatus(tr("在线预览读取失败：%1").arg(why), true);
                    return;
                }
                QHash<QString, double> values;
                QSet<QString> missing;
                for (auto it = vars.begin(); it != vars.end(); ++it) {
                    if (it.value().isDouble())
                        values.insert(it.key(), it.value().toDouble());
                    else if (it.value().isBool())
                        values.insert(it.key(), it.value().toBool() ? 1.0 : 0.0);
                    else
                        missing.insert(it.key());
                }
                self->m_canvas->setValues(values, missing);
                self->setStatus(tr("在线预览：%1 个变量，%2 个读不到")
                                    .arg(values.size())
                                    .arg(missing.size()),
                                !missing.isEmpty());
            });
    }
    if (needAlarms)
        pollAlarms();
    else
        m_canvas->setAlarmData({}, {}, false);
}

void VisualizationDialog::pollAlarms()
{
    if (m_device == nullptr || !m_device->IsConnected()) {
        m_canvas->setAlarmData({}, {}, false);
        return;
    }
    QPointer<VisualizationDialog> self(this);
    m_device->RequestAlarms(
        200, QString(),
        [self](bool ok, const QJsonObject& reply, const QString& why) {
            if (self == nullptr) return;
            if (!ok) {
                self->m_canvas->setAlarmData({}, {}, false);
                self->setStatus(tr("在线预览报警读取失败：%1").arg(why), true);
                return;
            }
            std::vector<HmiAlarmItem> live;
            std::vector<HmiAlarmItem> events;
            QString parseWhy;
            if (!ParseHmiAlarmData(reply, live, events, &parseWhy)) {
                self->m_canvas->setAlarmData({}, {}, false);
                self->setStatus(tr("在线预览报警数据无法解析：%1").arg(parseWhy), true);
                return;
            }
            self->m_canvas->setAlarmData(live, events, true);
            self->setStatus(
                tr("在线预览：%1 条活动报警，%2 条历史事件")
                    .arg(static_cast<int>(
                        HmiVisibleAlarms(live, QStringLiteral("__All")).size()))
                    .arg(static_cast<int>(events.size())),
                false);
        });
}

void VisualizationDialog::setStatus(const QString& text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color:#e06c6c;")
                                  : QStringLiteral("color:#6aa86a;"));
}
