#include "TraceChart.h"

#include <QColor>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QResizeEvent>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace {

// Channel colors: eight, cycling. Chosen to stay readable on both light and dark
// backgrounds and independent of the theme palette (if curves followed the theme, two
// screenshots would "look different" just because the theme changed).
const QColor kChannelColors[] = {
    QColor(0x1f, 0x77, 0xb4), QColor(0xd6, 0x27, 0x28), QColor(0x2c, 0xa0, 0x2c),
    QColor(0xff, 0x7f, 0x0e), QColor(0x94, 0x67, 0xbd), QColor(0x17, 0xbe, 0xcf),
    QColor(0x8c, 0x56, 0x4b), QColor(0xe3, 0x77, 0xc2),
};
constexpr int kChannelColorCount =
    static_cast<int>(sizeof(kChannelColors) / sizeof(kChannelColors[0]));

// Cursor colors: deliberately outside the channel palette so a line is never mistaken
// for a sampled signal.
const QColor kCursorColors[2] = {QColor(0xc0, 0x00, 0x60), QColor(0x00, 0x70, 0x70)};

// Trigger marker: amber, chosen outside the channel palette (the orange channel is
// 0xff7f0e) and distinct from both cursor colors; fixed so screenshots stay stable.
const QColor kTriggerColor(0xb8, 0x86, 0x00);

// How close (in pixels) the press has to be to grab a cursor. The lines are 2 px wide;
// 7 px leaves room for a slightly shaky hand without stealing clicks meant for a signal.
constexpr qreal kCursorHitPx = 7.0;

// Shared empty column: a missing channel should not allocate a temporary on every
// legend pass.
const std::vector<double> kEmptyColumn;

QString MinMaxText(const std::vector<double>& v, int first, int last) {
    if (v.empty() || last < first) return QStringLiteral("—");
    first = std::clamp(first, 0, static_cast<int>(v.size()) - 1);
    last = std::clamp(last, 0, static_cast<int>(v.size()) - 1);
    double lo = 0.0, hi = 0.0;
    bool any = false;
    for (int i = first; i <= last; ++i) {
        const double x = v[static_cast<std::size_t>(i)];
        if (std::isnan(x)) continue;
        if (!any) {
            lo = hi = x;
            any = true;
        } else {
            lo = x < lo ? x : lo;
            hi = x > hi ? x : hi;
        }
    }
    if (!any) return QStringLiteral("—");
    // 6 significant digits is enough to read a value and keeps 0.30000000000000004 from
    // eating the whole legend.
    return QStringLiteral("%1 ~ %2")
        .arg(lo, 0, 'g', 6)
        .arg(hi, 0, 'g', 6);
}

}  // namespace

TraceChart::TraceChart(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(140);
    setAutoFillBackground(false);
}

void TraceChart::SetSeriesWithTrigger(const QStringList& names,
                                      const QVector<QVector<double>>& cols,
                                      const QVector<qint64>& timesUs,
                                      qint64 triggerUs, bool hasTrigger) {
    long long anchor[2] = {0, 0};
    bool had[2] = {false, false};
    for (int i = 0; i < 2; ++i) {
        if (m_cursors && m_idx[i] >= 0 && m_idx[i] < static_cast<int>(m_times.size())) {
            anchor[i] = m_times[m_idx[i]];
            had[i] = true;
        }
    }

    m_names = names;
    m_cols.clear();
    m_cols.reserve(static_cast<std::size_t>(cols.size()));
    for (const QVector<double>& c : cols) m_cols.emplace_back(c.begin(), c.end());
    m_times.assign(timesUs.begin(), timesUs.end());

    if (m_cursors) {
        if (had[0] && had[1]) {
            m_idx[0] = ladderapp::editor::NearestTraceSample(m_times, anchor[0]);
            m_idx[1] = ladderapp::editor::NearestTraceSample(m_times, anchor[1]);
        } else {
            PlaceCursorsByDefault();
        }
    } else {
        m_idx[0] = m_idx[1] = -1;
    }

    const bool has = hasTrigger && triggerUs >= 0 && !m_times.empty();
    m_hasTrigger = has;
    m_triggerUs = has ? triggerUs : -1;
    m_triggerIdx = has ? ladderapp::editor::NearestTraceSample(m_times, m_triggerUs) : -1;

    if (m_viewValid) ClampViewToData();
    InvalidateStats();
    update();
}

void TraceChart::SetSeries(const QStringList& names,
                           const QVector<QVector<double>>& cols,
                           const QVector<qint64>& timesUs) {
    // Cursors are anchored to a timestamp. Polling keeps replacing the window of samples,
    // so before the old data goes away remember what instant each cursor was sitting on.
    long long anchor[2] = {0, 0};
    bool had[2] = {false, false};
    for (int i = 0; i < 2; ++i) {
        if (m_cursors && m_idx[i] >= 0 && m_idx[i] < static_cast<int>(m_times.size())) {
            anchor[i] = m_times[m_idx[i]];
            had[i] = true;
        }
    }

    m_names = names;
    m_cols.clear();
    m_cols.reserve(static_cast<std::size_t>(cols.size()));
    for (const QVector<double>& c : cols) m_cols.emplace_back(c.begin(), c.end());
    m_times.assign(timesUs.begin(), timesUs.end());

    if (m_cursors) {
        if (had[0] && had[1]) {
            m_idx[0] = ladderapp::editor::NearestTraceSample(m_times, anchor[0]);
            m_idx[1] = ladderapp::editor::NearestTraceSample(m_times, anchor[1]);
        } else {
            PlaceCursorsByDefault();
        }
    } else {
        m_idx[0] = m_idx[1] = -1;
    }
    // The trigger instant is a timestamp for the same reason the cursors are: the window
    // of samples is replaced on every poll, so an index would drift.
    if (m_hasTrigger)
        m_triggerIdx = ladderapp::editor::NearestTraceSample(m_times, m_triggerUs);
    // A zoomed window is also anchored in absolute time; keep it inside the new data
    // (or fall back to the full window when the data no longer covers it).
    if (m_viewValid) ClampViewToData();
    InvalidateStats();
    update();
}

void TraceChart::Clear() {
    m_names.clear();
    m_cols.clear();
    m_times.clear();
    m_idx[0] = m_idx[1] = -1;
    m_drag = -1;
    m_triggerUs = -1;
    m_hasTrigger = false;
    m_triggerIdx = -1;
    m_viewStartUs = m_viewEndUs = 0;
    m_viewValid = false;
    m_panning = false;
    InvalidateStats();
    update();
}

void TraceChart::SetCursorsEnabled(bool on) {
    if (m_cursors == on) return;
    m_cursors = on;
    m_drag = -1;
    if (on) {
        PlaceCursorsByDefault();
    } else {
        m_idx[0] = m_idx[1] = -1;
    }
    emit cursorsChanged(m_idx[0], m_idx[1]);
    update();
}

void TraceChart::SetCursorIndices(int a, int b) {
    if (!m_cursors) return;
    const int n = static_cast<int>(m_times.size());
    if (n == 0) {
        m_idx[0] = m_idx[1] = -1;
    } else {
        m_idx[0] = std::clamp(a, 0, n - 1);
        m_idx[1] = std::clamp(b, 0, n - 1);
    }
    emit cursorsChanged(m_idx[0], m_idx[1]);
    update();
}

void TraceChart::SetTriggerTime(qint64 timeUs, bool present) {
    const bool has = present && timeUs >= 0 && !m_times.empty();
    m_hasTrigger = has;
    m_triggerUs = has ? timeUs : -1;
    m_triggerIdx = has ? ladderapp::editor::NearestTraceSample(m_times, m_triggerUs) : -1;
    update();
}

void TraceChart::PlaceCursorsByDefault() {
    const int n = static_cast<int>(m_times.size());
    if (!m_cursors || n <= 0) {
        m_idx[0] = m_idx[1] = -1;
        return;
    }
    if (n == 1) {
        m_idx[0] = m_idx[1] = 0;
        return;
    }
    m_idx[0] = (n - 1) / 4;
    m_idx[1] = (3 * (n - 1)) / 4;
    if (m_idx[1] <= m_idx[0]) m_idx[1] = m_idx[0] + 1;   // n == 2
}

ladderapp::editor::TraceMeasure TraceChart::Measure() const {
    if (!m_cursors) return ladderapp::editor::TraceMeasure{};
    return ladderapp::editor::MeasureTraceCursors(m_times, m_cols, m_idx[0], m_idx[1]);
}

QSize TraceChart::sizeHint() const { return QSize(560, 220); }

void TraceChart::InvalidateStats() {
    m_statsDirty = true;
    m_plotRectDirty = true;
}

void TraceChart::InvalidateLayout() {
    m_plotRectDirty = true;
}

void TraceChart::EnsureChannelStats() const {
    if (!m_statsDirty) return;
    m_statsDirty = false;
    m_plotRectDirty = true;
    VisibleIndices(&m_cachedVisLo, &m_cachedVisHi);
    const int count = std::max(static_cast<int>(m_names.size()),
                               static_cast<int>(m_cols.size()));
    m_channelStats.assign(static_cast<std::size_t>(count), ChannelStats{});
    for (int i = 0; i < count; ++i) {
        ChannelStats& st = m_channelStats[static_cast<std::size_t>(i)];
        if (i >= static_cast<int>(m_cols.size())) continue;
        const std::vector<double>& v = m_cols[static_cast<std::size_t>(i)];
        if (v.empty() || m_cachedVisHi < m_cachedVisLo) continue;
        const int first = std::clamp(m_cachedVisLo, 0, static_cast<int>(v.size()) - 1);
        const int last = std::clamp(m_cachedVisHi, 0, static_cast<int>(v.size()) - 1);
        double lo = 0.0, hi = 0.0;
        bool any = false;
        for (int k = first; k <= last; ++k) {
            const double x = v[static_cast<std::size_t>(k)];
            if (std::isnan(x)) continue;
            if (!any) {
                lo = hi = x;
                any = true;
            } else {
                if (x < lo) lo = x;
                if (x > hi) hi = x;
            }
        }
        if (any) {
            st.valid = true;
            st.lo = lo;
            st.hi = hi;
            st.text = QStringLiteral("%1 ~ %2").arg(lo, 0, 'g', 6).arg(hi, 0, 'g', 6);
        }
    }
}

void TraceChart::resizeEvent(QResizeEvent* e) {
    InvalidateLayout();
    QWidget::resizeEvent(e);
}

QRectF TraceChart::PlotRect() const {
    EnsureChannelStats();
    if (!m_plotRectDirty && m_cachedPlotSize == size()) return m_cachedPlotRect;
    const QRectF full = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    const QFontMetrics fm(font());

    qreal legendY = full.top() + 4;
    qreal legendX = full.left() + 8;
    for (int i = 0; i < m_names.size(); ++i) {
        const QString& mm = i < static_cast<int>(m_channelStats.size())
                                ? m_channelStats[static_cast<std::size_t>(i)].text
                                : QStringLiteral("—");
        const QString item = QStringLiteral("%1  %2").arg(m_names[i], mm);
        const int w = fm.horizontalAdvance(item) + 28;
        if (legendX + w > full.right() - 8) {
            legendX = full.left() + 8;
            legendY += fm.height() + 2;
        }
        legendX += w;
    }
    const qreal plotTop = legendY + fm.height() + 6;
    m_cachedPlotRect = QRectF(full.left() + 8, plotTop, full.width() - 16,
                              full.bottom() - plotTop - 6);
    m_cachedPlotSize = size();
    m_plotRectDirty = false;
    return m_cachedPlotRect;
}

bool TraceChart::ViewRange(qint64* t0, qint64* t1) const {
    if (m_times.empty()) return false;
    if (m_viewValid && m_viewEndUs > m_viewStartUs) {
        *t0 = m_viewStartUs;
        *t1 = m_viewEndUs;
        return true;
    }
    *t0 = m_times.front();
    *t1 = m_times.back();
    return *t1 > *t0;
}

qreal TraceChart::XForTime(qint64 tUs) const {
    const QRectF plot = PlotRect();
    qint64 t0 = 0, t1 = 0;
    if (!ViewRange(&t0, &t1) || t1 <= t0) return plot.left();
    const double f =
        static_cast<double>(tUs - t0) / static_cast<double>(t1 - t0);
    return plot.left() + std::clamp(f, 0.0, 1.0) * plot.width();
}

qint64 TraceChart::TimeForX(qreal x) const {
    const QRectF plot = PlotRect();
    qint64 t0 = 0, t1 = 0;
    if (!ViewRange(&t0, &t1) || t1 <= t0 || plot.width() <= 0.0) return 0;
    const double f = std::clamp((x - plot.left()) / plot.width(), 0.0, 1.0);
    return t0 + static_cast<qint64>(std::llround(f * static_cast<double>(t1 - t0)));
}

void TraceChart::ClampViewToData() {
    if (m_times.empty()) {
        m_viewValid = false;
        return;
    }
    const qint64 first = m_times.front();
    const qint64 last = m_times.back();
    const qint64 dataSpan = last - first;
    qint64 span = m_viewEndUs - m_viewStartUs;
    if (dataSpan <= 0 || span <= 0 || span >= dataSpan) {
        m_viewValid = false;   // data shrank under the window: show everything
        return;
    }
    qint64 start = m_viewStartUs;
    if (start < first) start = first;
    if (start + span > last) start = last - span;
    m_viewStartUs = start;
    m_viewEndUs = start + span;
    m_viewValid = true;
}

void TraceChart::SetViewRange(qint64 startUs, qint64 endUs) {
    if (startUs > endUs) std::swap(startUs, endUs);
    if (m_times.empty()) {
        ResetView();
        return;
    }
    const qint64 first = m_times.front();
    const qint64 last = m_times.back();
    const qint64 dataSpan = last - first;
    if (dataSpan <= 0) {
        ResetView();
        return;
    }
    startUs = std::clamp(startUs, first, last);
    endUs = std::clamp(endUs, first, last);
    const qint64 span = endUs - startUs;
    if (span <= 0 || span >= dataSpan) {
        ResetView();
        return;
    }
    m_viewStartUs = startUs;
    m_viewEndUs = endUs;
    m_viewValid = true;
    InvalidateStats();
    emit viewChanged();
    update();
}

void TraceChart::ResetView() {
    const bool was = m_viewValid;
    m_viewStartUs = m_viewEndUs = 0;
    m_viewValid = false;
    m_panning = false;
    InvalidateStats();
    if (was) emit viewChanged();
    update();
}

void TraceChart::ZoomAt(double factor, qreal x) {
    if (factor <= 0.0 || m_times.empty()) return;
    qint64 t0 = 0, t1 = 0;
    if (!ViewRange(&t0, &t1)) return;
    const qint64 first = m_times.front();
    const qint64 last = m_times.back();
    const qint64 dataSpan = last - first;
    const qint64 span = t1 - t0;
    if (dataSpan <= 0 || span <= 0) return;
    const int n = static_cast<int>(m_times.size());
    // Never zoom below roughly one sample interval: a window with no visible sample
    // would look like an empty chart rather than a zoom.
    const qint64 minSpan =
        std::max<qint64>(1, dataSpan / std::max(1, n - 1));
    qint64 newSpan = static_cast<qint64>(std::llround(static_cast<double>(span) / factor));
    newSpan = std::clamp<qint64>(newSpan, minSpan, dataSpan);
    if (newSpan >= dataSpan) {
        ResetView();
        return;
    }
    const qint64 anchor = TimeForX(x);
    qint64 start = anchor -
        static_cast<qint64>(std::llround(static_cast<double>(anchor - t0) / factor));
    start = std::clamp<qint64>(start, first, last - newSpan);
    m_viewStartUs = start;
    m_viewEndUs = start + newSpan;
    m_viewValid = true;
    InvalidateStats();
    emit viewChanged();
    update();
}

void TraceChart::ZoomBy(double factor) {
    ZoomAt(factor, PlotRect().center().x());
}

void TraceChart::ShiftView(qint64 deltaUs) {
    if (!m_viewValid || m_times.empty() || deltaUs == 0) return;
    const qint64 first = m_times.front();
    const qint64 last = m_times.back();
    const qint64 span = m_viewEndUs - m_viewStartUs;
    if (span <= 0 || span >= last - first) return;
    qint64 start = m_viewStartUs + deltaUs;
    start = std::clamp<qint64>(start, first, last - span);
    if (start == m_viewStartUs) return;
    m_viewStartUs = start;
    m_viewEndUs = start + span;
    InvalidateStats();
    emit viewChanged();
    update();
}

void TraceChart::VisibleIndices(int* lo, int* hi) const {
    const int n = static_cast<int>(m_times.size());
    if (n == 0) {
        // Fallback for callers that set columns without timestamps.
        *lo = 0;
        *hi = m_cols.empty() ? -1 : static_cast<int>(m_cols[0].size()) - 1;
        return;
    }
    qint64 t0 = 0, t1 = 0;
    if (!m_viewValid || !ViewRange(&t0, &t1)) {
        *lo = 0;
        *hi = n - 1;
        return;
    }
    const auto a = std::lower_bound(m_times.begin(), m_times.end(), t0);
    const auto b = std::upper_bound(m_times.begin(), m_times.end(), t1);
    const int l = static_cast<int>(a - m_times.begin());
    const int h = static_cast<int>(b - m_times.begin()) - 1;
    if (l > h) {
        *lo = 0;
        *hi = -1;   // window between samples: no visible values
        return;
    }
    *lo = l;
    *hi = h;
}

qreal TraceChart::XForIndex(int index) const {
    const QRectF plot = PlotRect();
    const int n = static_cast<int>(m_times.size());
    if (n <= 0) return plot.left();
    index = std::clamp(index, 0, n - 1);
    return XForTime(m_times[static_cast<std::size_t>(index)]);
}

int TraceChart::IndexForX(qreal x) const {
    const int n = static_cast<int>(m_times.size());
    if (n <= 0) return -1;
    if (n == 1) return 0;
    return ladderapp::editor::NearestTraceSample(m_times, TimeForX(x));
}

void TraceChart::MoveCursor(int which, int index) {
    if (which < 0 || which > 1) return;
    const int n = static_cast<int>(m_times.size());
    if (n == 0) return;
    index = std::clamp(index, 0, n - 1);
    if (m_idx[which] == index) return;
    m_idx[which] = index;
    emit cursorsChanged(m_idx[0], m_idx[1]);
    update();
}

void TraceChart::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);

    const QRectF full = rect().adjusted(0.5, 0.5, -0.5, -0.5);
    // Background and text follow the theme (light theme must be light background, dark text)
    p.fillRect(full, palette().base());
    p.setPen(QPen(palette().mid().color(), 1));
    p.drawRect(full);

    const QFontMetrics fm(font());
    const int sampleCount = static_cast<int>(m_times.size());
    EnsureChannelStats();
    const int visLo = m_cachedVisLo;
    const int visHi = m_cachedVisHi;

    // ---- Legend (top row, wraps as needed; min/max follow cached visible-window stats) ----
    qreal legendY = full.top() + 4;
    qreal legendX = full.left() + 8;
    for (int i = 0; i < m_names.size(); ++i) {
        const QString& mm = i < static_cast<int>(m_channelStats.size())
                                ? m_channelStats[static_cast<std::size_t>(i)].text
                                : QStringLiteral("—");
        const QString item = QStringLiteral("%1  %2").arg(m_names[i], mm);
        const int w = fm.horizontalAdvance(item) + 28;
        if (legendX + w > full.right() - 8) {
            legendX = full.left() + 8;
            legendY += fm.height() + 2;
        }
        const QColor c = kChannelColors[i % kChannelColorCount];
        p.fillRect(QRectF(legendX, legendY + fm.height() / 2.0 - 4, 12, 8), c);
        p.setPen(palette().text().color());
        p.drawText(QPointF(legendX + 18, legendY + fm.ascent()), item);
        legendX += w;
    }

    const QRectF plot = PlotRect();
    if (plot.height() < 20 || m_cols.empty() ||
        (sampleCount == 0 && m_cols[0].empty())) {
        p.setPen(palette().placeholderText().color());
        p.drawText(full.adjusted(8, 0, -8, 0), Qt::AlignCenter,
                   tr("还没有采样点（配好变量后按“开始记录”）"));
        return;
    }

    // ---- Grid: four horizontal lines, no values (each channel is scaled on its own, so a
    // shared axis would be misleading) ----
    p.setPen(QPen(palette().mid().color(), 1, Qt::DotLine));
    for (int i = 0; i <= 4; ++i) {
        const qreal y = plot.top() + plot.height() * i / 4.0;
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    }

    const int n = sampleCount > 0
                      ? sampleCount
                      : static_cast<int>(m_cols[0].size());
    qint64 t0 = 0;
    qint64 t1 = 0;
    const bool timeAxis = sampleCount > 0 && ViewRange(&t0, &t1);
    // Time -> x when timestamps exist; index fallback for callers that only set columns.
    auto xFor = [&](int i) -> qreal {
        if (!timeAxis) return plot.left() + (n > 1 ? plot.width() * i / (n - 1) : 0.0);
        const double f = static_cast<double>(m_times[static_cast<std::size_t>(i)] - t0) /
                         static_cast<double>(t1 - t0);
        return plot.left() + std::clamp(f, 0.0, 1.0) * plot.width();
    };

    const int plotPxW = std::max(1, static_cast<int>(std::ceil(plot.width())));
    const int visCount = visHi >= visLo ? (visHi - visLo + 1) : 0;
    const bool downsample = visCount > 2 * plotPxW;

    for (int ch = 0; ch < static_cast<int>(m_cols.size()); ++ch) {
        if (ch >= static_cast<int>(m_channelStats.size())) continue;
        const ChannelStats& st = m_channelStats[static_cast<std::size_t>(ch)];
        if (!st.valid) continue;
        const std::vector<double>& v = m_cols[static_cast<std::size_t>(ch)];
        const double lo = st.lo;
        const double span = st.hi - st.lo;
        auto yFor = [&](double val) -> qreal {
            const qreal norm = span == 0.0 ? 0.5 : (val - lo) / span;
            return plot.bottom() - norm * plot.height();
        };

        QPainterPath path;
        bool penDown = false;
        const int endIdx = std::min(visHi, static_cast<int>(v.size()) - 1);
        if (!downsample) {
            for (int i = visLo; i <= endIdx; ++i) {
                const double val = v[static_cast<std::size_t>(i)];
                if (std::isnan(val)) {
                    penDown = false;   // gap: break the curve instead of drawing a fake line
                    continue;
                }
                const QPointF pt(xFor(i), yFor(val));
                if (!penDown) {
                    path.moveTo(pt);
                    penDown = true;
                } else {
                    path.lineTo(pt);
                }
            }
        } else {
            // 可见样本数 > 2 * plot.width()：按像素列做 Min-Max 包络降采样，保留峰谷与 NaN 断点
            int curCol = -1;
            double bFirst = 0.0, bMin = 0.0, bMax = 0.0, bLast = 0.0;
            int bMinIdx = -1, bMaxIdx = -1, bCount = 0;
            auto emitPt = [&](qreal px, double val) {
                const QPointF pt(px, yFor(val));
                if (!penDown) {
                    path.moveTo(pt);
                    penDown = true;
                } else {
                    path.lineTo(pt);
                }
            };
            auto flushBucket = [&]() {
                if (bCount <= 0) return;
                const qreal px = std::clamp(plot.left() + curCol + 0.5, plot.left(), plot.right());
                if (bCount == 1) {
                    emitPt(px, bFirst);
                } else {
                    emitPt(px, bFirst);
                    if (bMinIdx <= bMaxIdx) {
                        if (bMin != bFirst) emitPt(px, bMin);
                        if (bMax != bMin) emitPt(px, bMax);
                    } else {
                        if (bMax != bFirst) emitPt(px, bMax);
                        if (bMin != bMax) emitPt(px, bMin);
                    }
                    if (bLast != (bMinIdx <= bMaxIdx ? bMax : bMin))
                        emitPt(px, bLast);
                }
                bCount = 0;
                curCol = -1;
            };
            for (int i = visLo; i <= endIdx; ++i) {
                const double val = v[static_cast<std::size_t>(i)];
                if (std::isnan(val)) {
                    flushBucket();
                    penDown = false;
                    continue;
                }
                const int col = std::clamp(
                    static_cast<int>(std::floor(xFor(i) - plot.left())), 0, plotPxW - 1);
                if (col != curCol) {
                    flushBucket();
                    curCol = col;
                    bFirst = bMin = bMax = bLast = val;
                    bMinIdx = bMaxIdx = i;
                    bCount = 1;
                } else {
                    if (val < bMin) { bMin = val; bMinIdx = i; }
                    if (val > bMax) { bMax = val; bMaxIdx = i; }
                    bLast = val;
                    ++bCount;
                }
            }
            flushBucket();
        }
        p.setPen(QPen(kChannelColors[ch % kChannelColorCount], 1.6));
        p.setBrush(Qt::NoBrush);
        p.drawPath(path);
    }

    // ---- Trigger marker: amber dashed line + a small triangle at the top edge ----
    // Drawn even when cursors are off (it answers "where did the recording start?",
    // which is independent of measurement).
    if (m_hasTrigger && m_triggerIdx >= 0 && m_triggerIdx < n &&
        m_triggerIdx < static_cast<int>(m_times.size())) {
        const bool inView = !timeAxis ||
            (m_times[static_cast<std::size_t>(m_triggerIdx)] >= t0 &&
             m_times[static_cast<std::size_t>(m_triggerIdx)] <= t1);
        if (inView) {
            const qreal x = xFor(m_triggerIdx);
            p.setPen(QPen(kTriggerColor, 1.4, Qt::DashLine));
            p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
            QPolygonF tri;
            tri << QPointF(x - 5, plot.top()) << QPointF(x + 5, plot.top())
                << QPointF(x, plot.top() + 7);
            p.setPen(Qt::NoPen);
            p.setBrush(kTriggerColor);
            p.drawPolygon(tri);
            p.setBrush(Qt::NoBrush);
        }
    }

    // ---- Cursors: two vertical lines with a time tag, drawn on top of the curves ----
    if (!m_cursors || n <= 0) return;
    for (int c = 0; c < 2; ++c) {
        const int idx = m_idx[c];
        if (idx < 0 || idx >= n || idx >= static_cast<int>(m_times.size())) continue;
        // A cursor outside the zoomed window still exists (and still measures); it is
        // just not on screen.
        if (timeAxis && (m_times[static_cast<std::size_t>(idx)] < t0 ||
                         m_times[static_cast<std::size_t>(idx)] > t1))
            continue;
        const qreal x = xFor(idx);
        const QColor col = kCursorColors[c];

        p.setPen(QPen(col, 2));
        p.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));

        // Tag: A to the right of its line, B to the left, so two close cursors stay
        // readable. Clamped inside the plot so it never gets clipped at the edges.
        const QString tag = QStringLiteral("%1 %2 ms")
                                .arg(c == 0 ? QStringLiteral("A") : QStringLiteral("B"))
                                .arg(m_times[static_cast<std::size_t>(idx)] / 1000.0,
                                     0, 'f', 1);
        const int tw = fm.horizontalAdvance(tag) + 8;
        qreal tx = (c == 0) ? x + 4 : x - tw - 4;
        tx = std::clamp(tx, plot.left() + 1.0, std::max(plot.left() + 1.0,
                                                       plot.right() - tw - 1.0));
        const QRectF box(tx, plot.top() + 2, tw, fm.height() + 2);
        QColor bg = palette().base().color();
        bg.setAlpha(220);
        p.setPen(Qt::NoPen);
        p.setBrush(bg);
        p.drawRoundedRect(box, 3, 3);
        p.setPen(col);
        p.setBrush(Qt::NoBrush);
        p.drawText(box.adjusted(4, 0, -4, 0), Qt::AlignVCenter | Qt::AlignLeft, tag);
    }
}

void TraceChart::mousePressEvent(QMouseEvent* e) {
    const bool panButton =
        e->button() == Qt::MiddleButton ||
        (e->button() == Qt::LeftButton && (e->modifiers() & Qt::ShiftModifier));
    if (panButton) {
        // Pan only a zoomed view; middle-drag on the full view has nothing to move.
        if (m_viewValid) {
            m_panning = true;
            m_panLastX = e->position().x();
        }
        e->accept();
        return;
    }
    if (!m_cursors || e->button() != Qt::LeftButton || m_idx[0] < 0) {
        QWidget::mousePressEvent(e);
        return;
    }
    const qreal x = e->position().x();
    const qreal da = std::abs(x - XForIndex(m_idx[0]));
    const qreal db = std::abs(x - XForIndex(m_idx[1]));
    if (da > kCursorHitPx && db > kCursorHitPx) {
        // A click far from both cursors does not move anything: accidental drags would
        // otherwise destroy a carefully placed measurement.
        QWidget::mousePressEvent(e);
        return;
    }
    m_drag = (da <= db) ? 0 : 1;
    MoveCursor(m_drag, IndexForX(x));
}

void TraceChart::mouseMoveEvent(QMouseEvent* e) {
    if (m_panning) {
        if (!(e->buttons() & (Qt::MiddleButton | Qt::LeftButton))) {
            m_panning = false;
            return;
        }
        const qreal x = e->position().x();
        const qreal dx = x - m_panLastX;
        m_panLastX = x;
        const qreal w = PlotRect().width();
        if (w > 0.0 && dx != 0.0 && m_viewValid) {
            const qint64 span = m_viewEndUs - m_viewStartUs;
            // Drag the content right -> show earlier data.
            ShiftView(-static_cast<qint64>(
                std::llround(dx / w * static_cast<double>(span))));
        }
        return;
    }
    if (m_drag < 0 || !(e->buttons() & Qt::LeftButton)) {
        QWidget::mouseMoveEvent(e);
        return;
    }
    MoveCursor(m_drag, IndexForX(e->position().x()));
}

void TraceChart::mouseReleaseEvent(QMouseEvent* e) {
    if (m_panning && (e->button() == Qt::MiddleButton || e->button() == Qt::LeftButton)) {
        m_panning = false;
        return;
    }
    if (m_drag >= 0 && e->button() == Qt::LeftButton) {
        m_drag = -1;
        return;
    }
    QWidget::mouseReleaseEvent(e);
}

void TraceChart::mouseDoubleClickEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && m_viewValid) {
        ResetView();
        e->accept();
        return;
    }
    QWidget::mouseDoubleClickEvent(e);
}

void TraceChart::wheelEvent(QWheelEvent* e) {
    if ((e->modifiers() & Qt::ControlModifier) && !m_times.empty()) {
        const int delta = e->angleDelta().y();
        if (delta != 0) {
            ZoomAt(delta > 0 ? 1.25 : 0.8, e->position().x());
            e->accept();
            return;
        }
    }
    QWidget::wheelEvent(e);
}
