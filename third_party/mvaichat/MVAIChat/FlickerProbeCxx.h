#pragma once
// 全屏/WebView 周期性闪烁探针 —— C++ 侧主体（2026-10-23，v4 多窗口采样）。
//
// 与 FlickerProbe.h 的分工：
//   FlickerProbe.h  —— 轻量落盘函数（flickerMark / flickerMarkAt / flickerAppendLines）。
//   本文件          —— 全局事件监听器 + 屏幕采样器。
//
// 设计约束：
//   * eventFilter 里**绝不碰文件系统**（见 FlickerProbe.h 注释）：只做内存计数 / 取时间戳，
//     由 1s 定时器批量写盘。杀软对每次文件写的扫描反而会制造假卡顿。
//   * 计数器是静态的（不进 AIChatDialog）—— AIChatDialog 布局冻结，加成员会破坏
//     旧 exe + 新 DLL 的堆布局。
//
// v3 -> v4 的改动（为什么必须多窗口采样）：
//   2026-10-23 那轮实测，同一台机器上**同时开着两个实例**（已安装版暗色 + build 版亮色），
//   采样器只认了 topLevelWidgets() 里第一个含 WebView 的窗口，用户实际盯着的是另一个
//   —— 于是"自然的闪烁"在采样指标上一个痕迹都没有（亮度尖峰 218 秒里只有 10 个，
//   且全都能对应到显式操作）。现在改成**所有含 WebView 的可见顶层窗口都采**，
//   每条采样带上窗口标题，日志里能分清是哪个窗口。
//
// v3 的闪段（episode）模型保留：一次界面状态切换会让亮度持续偏离基线若干帧，
// 逐帧报警会刷屏并淹没真正的"闪一下"。用闪段模型后：
//   * 闪段时长 < ~0.5s  → 用户看到的就是"闪了一下"
//   * 闪段时长 ~2s 且不回落 → 是界面状态变化，不是闪烁
//
// 三个统计量分别对应三种"闪"：
//   L  平均亮度   —— 白闪/黑闪时突变
//   D  平均绝对偏差（画面结构量）—— 白闪抹掉文字边缘时塌陷
//   df 帧间差（8x8 灰度签名与上一帧的平均差）—— 内容整体跳变/滚动时突变
#include "FlickerProbe.h"

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QKeyEvent>
#include <QList>
#include <QObject>
#include <QPixmap>
#include <QPointer>
#include <QScreen>
#include <QTimer>
#include <QWebEnginePage>
#include <QWebEngineView>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace flicker {

/// 一个候选事件的名字 + 计数 + 最近一次发生的时刻。
struct Bucket {
    int count = 0;
    qint64 lastMs = 0;
};

/// 一帧的统计量。
struct FrameStat {
    double L = 0.0;    ///< 平均亮度 0~255
    double D = 0.0;    ///< 平均绝对偏差（结构量），纯色时接近 0
    double df = 0.0;   ///< 与上一帧的 8x8 签名平均差（内容跳变量）
};

/// 一次屏幕采样。
struct Sample {
    QDateTime ts;
    FrameStat st;
    bool active = false;
    QString win;       ///< 窗口标识（标题 + 类名），区分多实例
};

/// 一个"闪段"：从偏离基线开始，到回到基线为止。
struct Episode {
    QDateTime start;
    QDateTime end;
    double maxdL = 0.0;
    double maxdD = 0.0;
    double maxdf = 0.0;
    bool hadActive = false;
};

/// 每个被采样窗口各自的基线/闪段状态（多窗口并行，不能共用）。
struct WinState {
    QPointer<QWidget> w;
    QString tag;
    QList<FrameStat> hist;
    QByteArray sig;
    bool epActive = false;
    Episode ep;
    QImage worst;
};

/// 全局探针：一个 qApp 级 eventFilter + 一个 1s 落盘定时器 + 一个屏幕采样定时器。
class Probe : public QObject {
public:
    static Probe* instance()
    {
        static Probe p;
        return &p;
    }

    void install(QObject* app)
    {
        if (!flickerProbeEnabled()) return;
        if (_installed) return;
        _installed = true;
        app->installEventFilter(this);
        auto* t = new QTimer(this);
        t->setInterval(1000);
        connect(t, &QTimer::timeout, this, &Probe::flush);
        t->start();
        flickerMark(QStringLiteral("probe.install app=%1").arg(QString::fromLatin1(app->metaObject()->className())));
        startSampler();
    }

    /// 登记 WebView：可见性 / 几何 / 页面装载事件。
    void watch(QWebEngineView* wv)
    {
        if (!flickerProbeEnabled() || !wv) return;
        auto* w = new QPointer<QWebEngineView>(wv);
        connect(wv, &QWebEngineView::loadStarted, this, [this, w]() {
            flickerMark(QStringLiteral("webview.loadStarted url=%1").arg(w && *w ? (*w)->url().toString() : QStringLiteral("-")));
        });
        connect(wv, &QWebEngineView::loadFinished, this, [this, w](bool ok) {
            flickerMark(QStringLiteral("webview.loadFinished ok=%1").arg(ok ? 1 : 0));
        });
        if (auto* page = wv->page()) {
            // 渲染进程崩溃 → CustomWebView::forceReRender() 整页 Reload → 白闪。
            connect(page, &QWebEnginePage::renderProcessTerminated, this,
                    [this](QWebEnginePage::RenderProcessTerminationStatus status) {
                        flickerMark(QStringLiteral("webview.renderProcessTerminated status=%1").arg(int(status)));
                    });
        }
    }

    /// 记一条「非 eventFilter」的显式事件（applyThemeSheet / setVisible 等）。
    static void note(const QString& what)
    {
        if (!flickerProbeEnabled()) return;
        flickerMark(what);
    }

protected:
    bool eventFilter(QObject* watched, QEvent* ev) override
    {
        switch (ev->type()) {
        case QEvent::UpdateRequest: {
            // 谁要求重绘。按类名计数：同一帧里大量不同类名 = 整窗 repolish/repaint
            // （applyThemeSheet 走的就是这条路）；单个类名成百上千 = 局部高频重绘。
            auto* w = qobject_cast<QWidget*>(watched);
            if (!w) break;
            const QByteArray key = w->metaObject()->className();
            Bucket& b = _updateRequests[key];
            ++b.count;
            b.lastMs = QDateTime::currentMSecsSinceEpoch();
            break;
        }
        case QEvent::Paint: {
            // UpdateRequest 只说明"有人要重绘"，Paint 才说明"真的画了"。
            // 对闪帧定位来说，后者才是关键：它能指出是 WebView 的绘制代理被重画，
            // 还是普通 Qt 控件被重画。
            auto* w = qobject_cast<QWidget*>(watched);
            if (!w) break;
            const QByteArray key = w->metaObject()->className();
            Bucket& b = _paints[key];
            ++b.count;
            b.lastMs = QDateTime::currentMSecsSinceEpoch();
            // QQuickWidget 不在本仓库源码里（来自预编译 MV SDK）。它每秒被重绘
            // 20~30 次，次数与 updateRequest MDialog 一一对应 —— 说明它是那个
            // 持续触发整窗重绘的源头。记下它的身份，下一轮才能定位到具体控件。
            if (key == "QQuickWidget")
                _quickWidget = w;
            break;
        }
        case QEvent::PolishRequest:
            // repolish = 重新套一遍样式表。整窗 repolish 是"整窗闪"的头号嫌疑
            // （applyThemeSheet 会给所有 widget 发 PolishRequest）。
            ++_polishRequests;
            _polishLastMs = QDateTime::currentMSecsSinceEpoch();
            break;
        case QEvent::KeyPress: {
            // 手动打点：用户在看到闪的瞬间按 Ctrl+Alt+M（或 F8），时间戳立刻取，
            // 写盘延后到定时器 —— 这样"闪"的时间点由用户指定，精确到毫秒。
            auto* ke = static_cast<QKeyEvent*>(ev);
            const bool combo = (ke->modifiers() & Qt::ControlModifier)
                               && (ke->modifiers() & Qt::AltModifier)
                               && ke->key() == Qt::Key_M;
            const bool f8 = ke->key() == Qt::Key_F8 && ke->modifiers() == Qt::NoModifier;
            if (combo || f8) {
                _pendingMarks.append({QDateTime::currentDateTime(),
                                       QStringLiteral("MARK manual.flicker key=%1").arg(combo ? QStringLiteral("Ctrl+Alt+M") : QStringLiteral("F8"))});
                _forceShot = true;   // 下一拍立刻抓一张图存下来
            }
            break;
        }
        case QEvent::Show:
        case QEvent::Hide: {
            auto* w = qobject_cast<QWidget*>(watched);
            if (!w) break;
            // 只关心 WebView 及其容器：它们的显隐直接决定「用户看到的是不是空白」。
            if (!w->inherits("QWebEngineView") && !w->objectName().contains(QStringLiteral("webView"))) break;
            _pendingMarks.append({QDateTime::currentDateTime(),
                                   QStringLiteral("webview.%1 class=%2 size=%3x%4")
                                       .arg(ev->type() == QEvent::Show ? QStringLiteral("show") : QStringLiteral("hide"),
                                            QString::fromLatin1(w->metaObject()->className()))
                                       .arg(w->width()).arg(w->height())});
            break;
        }
        case QEvent::Resize: {
            auto* w = qobject_cast<QWidget*>(watched);
            if (!w) break;
            if (!w->inherits("QWebEngineView")) break;
            // 尺寸变了 = Chromium 要按新视口重新光栅化整个页面。
            auto* re = static_cast<QResizeEvent*>(ev);
            _pendingMarks.append({QDateTime::currentDateTime(),
                                   QStringLiteral("webview.resize %1x%2 -> %3x%4")
                                       .arg(re->oldSize().width()).arg(re->oldSize().height())
                                       .arg(re->size().width()).arg(re->size().height())});
            break;
        }
        case QEvent::WindowStateChange: {
            auto* w = qobject_cast<QWidget*>(watched);
            if (!w || !w->isWindow()) break;
            // 最小化/还原：Chromium 会在恢复时重画整个视口 —— 用户极可能把它
            // 记成"闪了一下"。单独标出来，避免误判成无来由的整窗重绘。
            // 注意：QWindowStateChangeEvent 只有 oldState()（Qt 6 没有 newState()），
            // 新状态从 widget 当前窗口状态读。
            auto* we = static_cast<QWindowStateChangeEvent*>(ev);
            _pendingMarks.append({QDateTime::currentDateTime(),
                                   QStringLiteral("window.stateChange old=%1 new=%2 minimized=%3")
                                       .arg(int(we->oldState()))
                                       .arg(int(w->windowState()))
                                       .arg((w->windowState() & Qt::WindowMinimized) ? 1 : 0)});
            break;
        }
        case QEvent::WindowActivate:
        case QEvent::WindowDeactivate: {
            auto* w = qobject_cast<QWidget*>(watched);
            if (!w || !w->isWindow()) break;
            _pendingMarks.append({QDateTime::currentDateTime(),
                                   QStringLiteral("window.%1")
                                       .arg(ev->type() == QEvent::WindowActivate
                                                ? QStringLiteral("activate")
                                                : QStringLiteral("deactivate"))});
            break;
        }
        case QEvent::ApplicationDeactivate:
        case QEvent::ApplicationActivate: {
            _pendingMarks.append({QDateTime::currentDateTime(),
                                   QStringLiteral("app.%1")
                                       .arg(ev->type() == QEvent::ApplicationActivate
                                                ? QStringLiteral("activate")
                                                : QStringLiteral("deactivate"))});
            break;
        }
        default:
            break;
        }
        return QObject::eventFilter(watched, ev);
    }

private:
    Probe() = default;

    // ---------------------------------------------------------------- 屏幕采样

    static bool samplerEnabled()
    {
        // 默认开启：抓屏是这轮定位"闪"的关键手段。MV_FLICKER_SAMPLE=0 可关闭。
        // 注意 qEnvironmentVariableIntValue 在**变量未设置**时返回 0 —— 直接拿它判
        // "!= 0" 会把默认状态变成关闭（实测踩过：采样器根本没起来）。
        if (!qEnvironmentVariableIsSet("MV_FLICKER_SAMPLE")) return true;
        return qEnvironmentVariableIntValue("MV_FLICKER_SAMPLE") != 0;
    }

    static int samplerIntervalMs()
    {
        static const int v = qEnvironmentVariableIntValue("MV_FLICKER_SAMPLE_MS");
        return v > 0 ? v : 250;
    }

    void startSampler()
    {
        if (!samplerEnabled()) return;
        _sampleTimer = new QTimer(this);
        _sampleTimer->setInterval(samplerIntervalMs());
        connect(_sampleTimer, &QTimer::timeout, this, &Probe::sample);
        _sampleTimer->start();
        flickerMark(QStringLiteral("probe.sampler on intervalMs=%1").arg(samplerIntervalMs()));
    }

    /// 找出**所有**要采样的窗口：含 WebView 的可见顶层窗口。
    /// 之所以要"所有"：同机可能同时跑着已安装版和 build 版两个实例，
    /// 只采第一个就会采错窗口（2026-10-23 那轮就是这样漏掉了用户盯着的那个）。
    /// 都没有 WebView 时退化为活动窗口。
    QList<QWidget*> targetWindows()
    {
        QList<QWidget*> out;
        for (QWidget* w : QApplication::topLevelWidgets()) {
            if (!w->isVisible() || w->isMinimized()) continue;
            if (w->findChild<QWebEngineView*>()) out.append(w);
        }
        if (out.isEmpty()) {
            if (auto* a = QApplication::activeWindow()) {
                if (a->isVisible() && !a->isMinimized()) out.append(a);
            }
        }
        return out;
    }

    /// 窗口标识：标题 + 类名。多实例时靠它区分。
    static QString tagOf(QWidget* w)
    {
        QString t = w->windowTitle().simplified();
        if (t.isEmpty()) t = QStringLiteral("untitled");
        return t.left(40) + QStringLiteral(" [") + QString::fromLatin1(w->metaObject()->className()) + QStringLiteral("]");
    }

    WinState& stateFor(QWidget* w)
    {
        for (auto& s : _winStates)
            if (s.w == w) return s;
        WinState s;
        s.w = w;
        s.tag = tagOf(w);
        _winStates.append(s);
        return _winStates.last();
    }

    /// 取一帧，算 L / D / df，并和最近若干帧的中位数比较判定闪段。
    void sample()
    {
        const QList<QWidget*> wins = targetWindows();
        for (QWidget* w : wins) {
            QScreen* scr = QGuiApplication::screenAt(w->frameGeometry().center());
            if (!scr) scr = QGuiApplication::primaryScreen();
            if (!scr) continue;
            const QRect g = w->frameGeometry().intersected(scr->geometry());
            if (g.width() < 16 || g.height() < 16) continue;

            const QPixmap pm = scr->grabWindow(0, g.x(), g.y(), g.width(), g.height());
            if (pm.isNull()) continue;

            WinState& st = stateFor(w);
            const QImage gray = pm.toImage().convertToFormat(QImage::Format_Grayscale8)
                                    .scaled(64, 64, Qt::IgnoreAspectRatio, Qt::FastTransformation);
            FrameStat fs = analyze(gray);
            fs.df = frameDiff(gray, st.sig);
            st.sig = signature8(gray);

            const bool active = (QApplication::activeWindow() == w);
            const QDateTime now = QDateTime::currentDateTime();
            _samples.append({now, fs, active, st.tag});

            bool anomaly = false;
            double dL = 0.0, dD = 0.0;
            if (st.hist.size() >= 8) {
                dL = std::abs(fs.L - medianOf(st.hist, 0));
                dD = std::abs(fs.D - medianOf(st.hist, 1));
                const double medDf = medianOf(st.hist, 2);
                anomaly = (dL > 20.0)                                        // 亮度突变（白/黑闪）
                       || (dD > std::max(6.0, medianOf(st.hist, 1) * 0.4))   // 结构塌陷/暴涨
                       || (fs.df > std::max(10.0, medDf * 3.0));            // 内容整体跳变
            }

            if (anomaly) {
                if (!st.epActive) {
                    st.epActive = true;
                    st.ep = Episode();
                    st.ep.start = now;
                    st.ep.maxdL = dL;
                    st.ep.maxdD = dD;
                    st.ep.maxdf = fs.df;
                    st.ep.hadActive = active;
                    st.worst = pm.toImage();
                } else {
                    st.ep.maxdL = std::max(st.ep.maxdL, dL);
                    st.ep.maxdD = std::max(st.ep.maxdD, dD);
                    st.ep.maxdf = std::max(st.ep.maxdf, fs.df);
                    st.ep.hadActive = st.ep.hadActive || active;
                }
                st.ep.end = now;
                _pendingMarks.append({now,
                                       QStringLiteral("flash.frame win=%1 L=%2 D=%3 df=%4 dL=%5 dD=%6 active=%7")
                                           .arg(st.tag)
                                           .arg(fs.L, 0, 'f', 1).arg(fs.D, 0, 'f', 1).arg(fs.df, 0, 'f', 1)
                                           .arg(dL, 0, 'f', 1).arg(dD, 0, 'f', 1)
                                           .arg(active ? 1 : 0)});
            } else if (st.epActive) {
                // 回到基线 → 闪段结束，落一条汇总。
                st.epActive = false;
                const double dur = st.ep.start.msecsTo(st.ep.end) / 1000.0;
                _pendingMarks.append({st.ep.end,
                                       QStringLiteral("flash.episode win=%1 dur=%2s maxdL=%3 maxdD=%4 maxdf=%5 active=%6")
                                           .arg(st.tag)
                                           .arg(dur, 0, 'f', 2)
                                           .arg(st.ep.maxdL, 0, 'f', 1)
                                           .arg(st.ep.maxdD, 0, 'f', 1)
                                           .arg(st.ep.maxdf, 0, 'f', 1)
                                           .arg(st.ep.hadActive ? 1 : 0)});
                if (st.ep.hadActive)
                    saveShot(st.worst, st.ep.start);
            }

            st.hist.append(fs);
            while (st.hist.size() > 15) st.hist.removeFirst();

            if (_forceShot) {
                _forceShot = false;
                saveShot(pm.toImage(), now);
            }
        }
        logQuickWidgetOnce();
    }

    /// 每秒记一次 QQuickWidget 的身份：它不在本仓库源码里（预编译 MV SDK），
    /// 却每秒被重绘 20~30 次，且次数与 updateRequest MDialog 一一对应。
    /// 没有这条就没法知道那个"持续触发整窗重绘"的控件到底是谁。
    void logQuickWidgetOnce()
    {
        if (!_quickWidget) return;
        auto* w = _quickWidget.data();
        if (!w) { _quickWidget = nullptr; return; }
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - _quickWidgetLastMs < 1000) return;
        _quickWidgetLastMs = now;
        QString parentInfo = QStringLiteral("-");
        if (auto* p = w->parentWidget())
            parentInfo = QString::fromLatin1(p->metaObject()->className()) + QStringLiteral("/") + p->objectName();
        flickerMark(QStringLiteral("quickWidget class=%1 obj=%2 geom=%3x%4 at=%5x%6 parent=%7 visible=%8")
                        .arg(QString::fromLatin1(w->metaObject()->className()))
                        .arg(w->objectName())
                        .arg(w->width()).arg(w->height())
                        .arg(w->mapToGlobal(QPoint(0, 0)).x()).arg(w->mapToGlobal(QPoint(0, 0)).y())
                        .arg(parentInfo)
                        .arg(w->isVisible() ? 1 : 0));
    }

    /// 统计一帧的平均亮度 L 与平均绝对偏差 D。
    static FrameStat analyze(const QImage& gray)
    {
        FrameStat st;
        const int w = gray.width(), h = gray.height();
        if (w <= 0 || h <= 0) return st;
        double sum = 0.0;
        for (int y = 0; y < h; ++y) {
            const uchar* line = gray.constScanLine(y);
            for (int x = 0; x < w; ++x) sum += line[x];
        }
        st.L = sum / double(w * h);
        double dev = 0.0;
        for (int y = 0; y < h; ++y) {
            const uchar* line = gray.constScanLine(y);
            for (int x = 0; x < w; ++x) dev += std::abs(double(line[x]) - st.L);
        }
        st.D = dev / double(w * h);
        return st;
    }

    /// 8x8 灰度签名：用来算"内容整体变没变"。
    static QByteArray signature8(const QImage& gray)
    {
        const QImage s = gray.scaled(8, 8, Qt::IgnoreAspectRatio, Qt::FastTransformation);
        QByteArray out;
        out.resize(64);
        for (int y = 0; y < 8; ++y) {
            const uchar* line = s.constScanLine(y);
            std::memcpy(out.data() + y * 8, line, 8);
        }
        return out;
    }

    /// 与上一帧签名的平均差。
    static double frameDiff(const QImage& gray, const QByteArray& prev)
    {
        if (prev.size() != 64) return 0.0;
        const QByteArray cur = signature8(gray);
        double s = 0.0;
        for (int i = 0; i < 64; ++i)
            s += std::abs(double(quint8(cur.at(i))) - double(quint8(prev.at(i))));
        return s / 64.0;
    }

    /// 中位数（which: 0=L, 1=D, 2=df）。
    static double medianOf(const QList<FrameStat>& list, int which)
    {
        QList<double> v;
        v.reserve(list.size());
        for (const auto& s : list) {
            v.append(which == 0 ? s.L : (which == 1 ? s.D : s.df));
        }
        if (v.isEmpty()) return 0.0;
        std::sort(v.begin(), v.end());
        return v.at(v.size() / 2);
    }

    /// 存一张闪段峰值帧 PNG（人工复核用）。限流：2 秒一张、最多 60 张。
    void saveShot(const QImage& img, const QDateTime& ts)
    {
        if (img.isNull()) return;
        const qint64 ms = ts.toMSecsSinceEpoch();
        if (ms - _lastShotMs < 2000) return;
        if (_shotCount >= 60) return;
        const QString dir = flickerProbeDir(QStringLiteral("flicker_shots"));
        if (dir.isEmpty()) return;
        _lastShotMs = ms;
        ++_shotCount;
        // 注意：QDateTime::toString 的格式串里**每一个字母都是格式码**（'f'/'l'/'a'/'h'
        // 都有含义），所以不能用 "flash_HHMMSS_zzz" 这种带裸字母的写法 —— 实测会输出
        // "flam3610_1010SS_087" 这种乱码文件名。这里只用确定的格式码 + 下划线分隔。
        const QString name = QStringLiteral("flash_%1.png").arg(
            ts.toString(QStringLiteral("yyyyMMdd_HHmmss_zzz")));
        img.save(dir + QLatin1Char('/') + name);
        _pendingMarks.append({ts, QStringLiteral("flash.shot saved=%1").arg(name)});
    }

    // ---------------------------------------------------------------- 落盘

    void flush()
    {
        if (!flickerProbeEnabled()) return;

        // 1) 主时间轴：UpdateRequest / Paint / Polish / 手动标记 / 闪帧。
        //    全部攒到一次文件打开里写完（每行保留自己的时间戳）。
        QList<QPair<QDateTime, QString>> rows;
        rows.reserve(_updateRequests.size() + _paints.size() + _pendingMarks.size() + 4);

        for (auto it = _updateRequests.constBegin(); it != _updateRequests.constEnd(); ++it) {
            rows.append({QDateTime::fromMSecsSinceEpoch(it->lastMs),
                         QStringLiteral("updateRequest %1 x%2").arg(QString::fromLatin1(it.key())).arg(it->count)});
        }
        for (auto it = _paints.constBegin(); it != _paints.constEnd(); ++it) {
            rows.append({QDateTime::fromMSecsSinceEpoch(it->lastMs),
                         QStringLiteral("paintEvent %1 x%2").arg(QString::fromLatin1(it.key())).arg(it->count)});
        }
        if (_polishRequests > 0) {
            rows.append({QDateTime::fromMSecsSinceEpoch(_polishLastMs),
                         QStringLiteral("polishRequest x%1").arg(_polishRequests)});
        }
        rows.append(_pendingMarks);
        _updateRequests.clear();
        _paints.clear();
        _polishRequests = 0;
        _pendingMarks.clear();

        // 按时间戳排序：读者直接顺着文件往下看就是一条严格递增的时间轴。
        std::sort(rows.begin(), rows.end(),
                  [](const QPair<QDateTime, QString>& a, const QPair<QDateTime, QString>& b) {
                      return a.first < b.first;
                  });
        flickerAppendLines(rows);

        // 2) 采样序列单独一个文件（每 250ms 一行，量大但结构单一），供离线画曲线。
        if (!_samples.isEmpty()) {
            const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
            if (!dir.isEmpty()) {
                QFile f(dir + QStringLiteral("/flicker_samples.log"));
                if (f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
                    for (const auto& s : _samples) {
                        f.write(s.ts.toString(QStringLiteral("MM-dd HH:mm:ss.zzz ")).toUtf8());
                        f.write(QStringLiteral("sample win=%1 L=%2 D=%3 df=%4 active=%5\n")
                                    .arg(s.win)
                                    .arg(s.st.L, 0, 'f', 1).arg(s.st.D, 0, 'f', 1)
                                    .arg(s.st.df, 0, 'f', 1)
                                    .arg(s.active ? 1 : 0).toUtf8());
                    }
                }
            }
            _samples.clear();
        }
    }

    bool _installed = false;
    QHash<QByteArray, Bucket> _updateRequests;
    QHash<QByteArray, Bucket> _paints;
    int _polishRequests = 0;
    qint64 _polishLastMs = 0;
    QList<QPair<QDateTime, QString>> _pendingMarks;

    QTimer* _sampleTimer = nullptr;
    QList<WinState> _winStates;
    QList<Sample> _samples;
    QPointer<QWidget> _quickWidget;
    qint64 _quickWidgetLastMs = 0;
    qint64 _lastShotMs = 0;
    int _shotCount = 0;
    bool _forceShot = false;
};

} // namespace flicker
