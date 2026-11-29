#pragma once
// 全屏/WebView 周期性闪烁探针（2026-10-23）。
//
// 现象：AIChat 启动完成后，整个窗口每隔一段时间「闪一下」（用户确认是 WebView 在闪）。
// 目标：在**不改行为**的前提下，把「闪」那一刻到底发生了什么抓下来。
//
// 为什么需要它：
//   上一轮排查把可疑面清点到「整窗 repaint / 整页重光栅 / WebView 重载」三类，但纯静态
//   分析无法区分它们 —— 三者在用户眼里都是「闪一下」。唯一的办法是**在运行时把候选
//   事件全部打上时间戳落盘**，事后用时间轴对齐：闪烁发生的时刻，哪条记录最贴近。
//
// 抓什么（全部只读、零行为改变）：
//   1. 整窗失效：QEvent::UpdateRequest 按 widget 类名计数（谁要求重绘、一次多少个）。
//      —— 「整窗闪」若是 Qt 侧整窗 repolish/repaint，这里会成簇出现。
//   2. WebView 可见性/几何：setVisible / resize / show / hide。
//      —— 尺寸变化会让 Chromium 重新光栅化整个视口。
//   3. WebView 页面装载：loadStarted / loadFinished / renderProcessTerminated。
//      —— 整页 Reload 会白闪；渲染进程崩溃也走这条。
//   4. 全局 QSS 重放：applyThemeSheet() 每次调用 = qApp->setStyleSheet + 全部 widget
//      repolish + 全量图标重刷 = 整窗重绘。
//   5. 前端整页 DOM 重建：由前端探针经 perfLog 通道回传（同一条时间轴）。
//
// 落盘：复用 AIChatRender::perfLog 的通道（perf_probe.log），那边已有"缓冲 + 批量写盘"
// 的机制，且行首自带时间戳 —— 本文件与前端探针写进同一个文件，两侧时间戳可直接对齐。
//
// 开关：默认开启（2026-10-30 卡顿分析期间常开），设 MV_FLICKER_PROBE=0 关闭。
//   注意 qEnvironmentVariableIntValue 在变量未设置时返回 0 —— 直接拿它判 "==1" 会把
//   默认状态变成关闭（samplerEnabled 踩过同一个坑）。诊断完把默认值改回 false。
//   不开时本探针的所有入口都是一次静态布尔判断后的早退，零开销。
//
// 注意（踩过的坑，别重复）：
//   * 不要在 eventFilter 里碰文件系统 —— 每次 QFile::open 会被杀软拦 ~400ms，
//     反而制造出探针要查的卡顿（2026-09-07 实测）。只做内存计数，交给定时器批量落盘。
//   * AIChatDialog 的布局是冻结的（加数据成员会让旧 exe + 新 DLL 堆损坏），
//     所以本探针**不持有任何 AIChatDialog 成员**，全部走全局单例 + 静态状态。
#include <QString>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QList>
#include <QPair>
#include <QStandardPaths>
#include <QtGlobal>

/// 探针是否开启（进程启动时判定一次，之后不变）。
/// 默认关：MV_FLICKER_PROBE=1 显式开启。
/// 2026-10-30 由"默认开"改回"默认关"：实测该探针本身是 10-30 那轮 125 条卡顿里的 47 条
/// （Probe::sample 36 / flickerAppendLines 4 / flickerMark 3 / signature8 3 / saveShot 1），
/// 且前端帧计数用了常驻 rAF 自循环 ⇒ 页面空闲也持续产帧、整窗重绘 53 次/秒。
/// 前端那条已改成"按需窗口"（flickerProbe.ts installFrameWatcher），但抓屏采样仍是真开销，
/// 所以默认不背这份成本；要查"闪"再显式打开。
inline bool flickerProbeEnabled()
{
    static const bool on = qEnvironmentVariableIntValue("MV_FLICKER_PROBE") == 1;
    return on;
}

/// 往闪烁探针日志写一行。直接落盘（不经 perfLog 缓冲），因为它要跟用户肉眼看到的
/// 「闪」严格对齐 —— 走 30s 批量缓冲会把因果关系抹平。
/// 代价是每行一次文件写：这是诊断开关，平时不开。
inline void flickerMark(const QString& line)
{
    if (!flickerProbeEnabled()) return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dir.isEmpty()) return;
    QFile f(dir + QStringLiteral("/flicker_probe.log"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    f.write(QDateTime::currentDateTime().toString(QStringLiteral("MM-dd HH:mm:ss.zzz ")).toUtf8());
    f.write(line.toUtf8());
    f.write("\n");
}

inline void flickerMark(const char* line)
{
    flickerMark(QString::fromLatin1(line));
}

/// 带**指定**时间戳写一行。
/// 为什么需要单独一个入口：eventFilter 里抓到的事件必须立刻取时间戳（那是事实发生
/// 的时刻），但写盘动作要推迟到定时器批量写 —— 杀软对每次 QFile::open 有扫描开销
/// （实测 ~400ms），在 eventFilter 里写会把探针自己变成卡顿源。
/// 于是「取时间戳」和「写盘」分离：这里负责前者，定时器负责后者。
inline void flickerMarkAt(const QDateTime& ts, const QString& line)
{
    if (!flickerProbeEnabled()) return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dir.isEmpty()) return;
    QFile f(dir + QStringLiteral("/flicker_probe.log"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    f.write(ts.toString(QStringLiteral("MM-dd HH:mm:ss.zzz ")).toUtf8());
    f.write(line.toUtf8());
    f.write("\n");
}

/// 批量落盘：一次打开文件写多行，每行保留自己的时间戳。
/// 用于探针的高频通道（UpdateRequest 计数、屏幕采样），把「开文件」次数从
/// 每秒几十次压到每秒一次 —— 否则探针自身的 IO 就会改变被观测的行为。
inline void flickerAppendLines(const QList<QPair<QDateTime, QString>>& lines)
{
    if (!flickerProbeEnabled() || lines.isEmpty()) return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dir.isEmpty()) return;
    QFile f(dir + QStringLiteral("/flicker_probe.log"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    for (const auto& l : lines) {
        f.write(l.first.toString(QStringLiteral("MM-dd HH:mm:ss.zzz ")).toUtf8());
        f.write(l.second.toUtf8());
        f.write("\n");
    }
}

/// 探针的附属文件目录（截图等），不存在则创建。
inline QString flickerProbeDir(const QString& sub)
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dir.isEmpty()) return QString();
    const QString path = dir + QLatin1Char('/') + sub;
    QDir().mkpath(path);
    return path;
}
