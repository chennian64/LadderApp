#pragma once
// Trace curve view: draws sampled points as polylines and owns the two measurement
// cursors. It is a pure display/measurement widget - it never issues a request.
//
// Why it is separate: the other device-manager pages are "table + form"; a curve has to
// compute pixels. It only eats data that was already fetched, and the checks live in
// trace_chart_test / trace_buffer_test.
//
// Normalisation: **each channel is scaled to its own min/max over the visible window**
// (CODESYS traces also scale per channel). With one shared axis a 0/1 boolean would be
// flattened against the bottom by a 0..10000 counter, and "did this bit change" is
// exactly what people look at. Visible-range scaling is what makes a zoomed view useful.
//
// Cursors: two vertical lines A/B, dragged with the mouse. Their x positions snap to
// samples; the readout shows dt and per-channel deltas. Cursors are anchored to a
// **timestamp**, not to an index: polling keeps replacing the window of samples, and an
// index-anchored cursor would silently drift in time while the buffer rolls.
//
// View window: Ctrl+wheel zooms around the pointer, middle-drag (or Shift+left-drag) pans,
// double-click resets. The window is stored as an absolute uptime range, not as fractions
// or indices, so a rolling poll window does not drag a zoomed view around; the page's
// +/−/1:1 buttons call ZoomBy/ResetView.
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <vector>

#include "TraceCursor.h"

class QResizeEvent;
class QWheelEvent;

class TraceChart : public QWidget
{
    Q_OBJECT
public:
    explicit TraceChart(QWidget* parent = nullptr);

    // names / cols / timesUs are one entry per sample, oldest -> newest. Times are
    // microseconds of runtime uptime; cursors label themselves with them. NaN = a gap
    // (the curve is broken there, the readout shows a dash).
    void SetSeries(const QStringList& names, const QVector<QVector<double>>& cols,
                   const QVector<qint64>& timesUs = {});
    // 一次更新序列与触发时刻，合并为单次重绘（避免连续 SetSeries + SetTriggerTime 触发两次 paintEvent）
    void SetSeriesWithTrigger(const QStringList& names, const QVector<QVector<double>>& cols,
                              const QVector<qint64>& timesUs, qint64 triggerUs, bool hasTrigger);
    void Clear();

    // Enabling places A/B at a quarter and three quarters of the data, which is where a
    // first measurement usually wants them. Disabling drops both.
    void SetCursorsEnabled(bool on);
    bool CursorsEnabled() const { return m_cursors; }

    // Programmatic placement (checks, future "jump to trigger"). Indices are clamped;
    // with no data both become -1.
    void SetCursorIndices(int a, int b);

    // Visible time window (device uptime). The range is clamped to the data span; a range
    // covering everything equals ResetView. ZoomBy zooms around the plot centre.
    void SetViewRange(qint64 startUs, qint64 endUs);
    void ResetView();
    void ZoomBy(double factor);
    bool IsZoomed() const { return m_viewValid; }
    qint64 ViewStartUs() const { return m_viewStartUs; }
    qint64 ViewEndUs() const { return m_viewEndUs; }

    // Trigger marker: a dashed line at the sample closest to the device's trigger
    // instant. The chart is time-anchored (polling replaces the window), so SetSeries
    // re-resolves the stored instant against the new samples. present=false hides it.
    void SetTriggerTime(qint64 timeUs, bool present);
    bool HasTrigger() const { return m_hasTrigger; }
    int TriggerIndex() const { return m_triggerIdx; }
    QStringList SeriesNames() const { return m_names; }
    int CursorA() const { return m_idx[0]; }
    int CursorB() const { return m_idx[1]; }
    // Measurement at the current cursor positions; invalid when cursors are off or the
    // widget has no samples.
    ladderapp::editor::TraceMeasure Measure() const;
    QSize sizeHint() const override;

signals:
    // Emitted whenever the user moves a cursor (not on SetSeries: the page refreshes the
    // readout itself after replacing the data).
    void cursorsChanged(int a, int b);
    // Zoom/pan/reset changed the visible window (buttons and gesture handling both emit).
    void viewChanged();

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    QRectF PlotRect() const;
    qreal XForIndex(int index) const;
    int IndexForX(qreal x) const;
    void PlaceCursorsByDefault();
    void MoveCursor(int which, int index);
    void ZoomAt(double factor, qreal x);
    // Effective visible [t0,t1] in uptime; false when there are no timestamps / a single
    // instant (the chart then falls back to index mapping).
    bool ViewRange(qint64* t0, qint64* t1) const;
    qreal XForTime(qint64 tUs) const;
    qint64 TimeForX(qreal x) const;
    void ClampViewToData();
    void ShiftView(qint64 deltaUs);
    // First/last sample index inside the visible window (whole data when not zoomed).
    void VisibleIndices(int* lo, int* hi) const;
    void InvalidateStats();
    void InvalidateLayout();
    void EnsureChannelStats() const;

    struct ChannelStats {
        bool valid{false};
        double lo{0.0};
        double hi{0.0};
        QString text{QStringLiteral("—")};
    };
    mutable QRectF m_cachedPlotRect;
    mutable QSize m_cachedPlotSize;
    mutable bool m_plotRectDirty{true};
    mutable int m_cachedVisLo{0};
    mutable int m_cachedVisHi{-1};
    mutable std::vector<ChannelStats> m_channelStats;
    mutable bool m_statsDirty{true};

    QStringList m_names;
    std::vector<std::vector<double>> m_cols;
    std::vector<long long> m_times;

    bool m_cursors{false};
    int m_idx[2] = {-1, -1};   // sample indices, -1 = not placed
    int m_drag{-1};            // 0 = A, 1 = B, -1 = none

    qint64 m_triggerUs{-1};    // trigger instant (device uptime); kept across polling
    bool m_hasTrigger{false};
    int m_triggerIdx{-1};      // sample nearest m_triggerUs in the current window

    qint64 m_viewStartUs{0};   // visible window; valid only when m_viewValid
    qint64 m_viewEndUs{0};
    bool m_viewValid{false};
    bool m_panning{false};
    qreal m_panLastX{0.0};
};
