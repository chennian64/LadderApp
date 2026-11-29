#pragma once
// 闪烁探针的前端回传通道（2026-10-23）。
//
// 为什么不用现成的 AIChatRender::perfLog：
//   那条通道把行写进 AIChatRender 的内存缓冲，落盘由 _perfFlushTimer 驱动，而该定时器
//   的创建在 #ifdef MV_PERF_PROBE 里（AIChatRender.cpp:142-149），两个 .pro 里该宏都是
//   注释掉的。实测后果：perf_probe.log 停在 "perfFlush took=7ms lines=500"（缓冲满 500
//   行冲了最后一次）之后再无新数据 —— 缓冲既不增长到阈值，也没人按时冲刷。
//   诊断期不能依赖一个已知半瘫的通道。
//
// 本对象直接写 flicker_probe.log（与 C++ 侧探针同一个文件），因此两侧事件天然共享
// 一条时间轴：闪烁那一刻前后 1 秒内出现什么，一眼可辨。
//
// 通道是**单向的、只写日志的**，不做任何业务动作；诊断完连同 .pro 里的开关一起移除。
#include <QObject>
#include <QString>

class FlickerBridge : public QObject {
    Q_OBJECT
public:
    explicit FlickerBridge(QObject* parent = nullptr) : QObject(parent) {}

    /// 前端回传一行探针事件。必须是 public（QWebChannel 只枚举 public 的 invokable）。
    /// Q_INVOKABLE 不能省：QWebChannel 靠 metaobject 调用，不靠虚表。
    Q_INVOKABLE void logEvent(const QString& line);
};
