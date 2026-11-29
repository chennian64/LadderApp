#include "FlickerBridge.h"
#include "FlickerProbe.h"

void FlickerBridge::logEvent(const QString& line)
{
    // 前端一次可能回传多行（批量 flush），逐行加时间戳写出去 —— 只有这样才能和 C++ 侧
    // 的事件在同一条时间轴上比较（前端事件本身没有自己的时间戳前缀）。
    //
    // 注意：这里**一次调用只开一次文件**，把多行一起写出去。
    // 逐行 flickerMark 会每次 QFile::open 一次，杀软对每次打开都有扫描开销
    // （实测可达 ~400ms，2026-09-07 踩坑）—— 前端每秒回传几行的话，
    // 探针自己就会把 GUI 线程卡住，制造出"要查的卡顿"。批量写把开文件次数压到 1 次/秒。
    const QStringList lines = line.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    if (lines.isEmpty()) return;
    const QDateTime now = QDateTime::currentDateTime();
    QList<QPair<QDateTime, QString>> rows;
    rows.reserve(lines.size());
    for (const QString& l : lines)
        rows.append({now, QStringLiteral("js ") + l});
    flickerAppendLines(rows);
}
