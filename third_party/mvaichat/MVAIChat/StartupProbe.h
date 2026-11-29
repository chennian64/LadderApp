#pragma once
// 启动耗时探针（进程启动时设 MV_STARTUP_PROBE=1 才生效）。
// 「启动到登录页慢」的定位用：启动链路各阶段打绝对时间戳到
// <AppLocalData>/startup_probe.log，配合进程创建时间与 QtWebEngineProcess 子进程
// 创建时间，即可看出时间花在哪一段。不开开关时只有一次 getenv，零成本。
#include <QDateTime>
#include <QFile>
#include <QStandardPaths>
#include <QString>
#include <QtGlobal>

inline void startupMark(const QString& tag)
{
    static const bool probeOn = qEnvironmentVariableIntValue("MV_STARTUP_PROBE") == 1;
    if (!probeOn) return;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dir.isEmpty()) return;
    QFile f(dir + QStringLiteral("/startup_probe.log"));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) return;
    f.write(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz ")).toUtf8());
    f.write(tag.toUtf8());
    f.write("\n");
}

inline void startupMark(const char* tag)
{
    startupMark(QString::fromLatin1(tag));
}
