// BackgroundCommandManager 最小自检（ponytail: 非平凡逻辑留一个可运行检查）。
// 编译运行（需要 QtCore）：
//   Windows:  g++ -std=c++17 -fPIC BackgroundCommandManagerSelfTest.cpp BackgroundCommandManager.cpp \
//             -I<Qt>/include -I<Qt>/include/QtCore -L<Qt>/lib -lQt6Core -o bgtest && ./bgtest
//   Unix:     同上，加 -fPIC，链接 -lQt6Core
// 若 sentinel 检测/轮询逻辑被破坏，此程序会断言失败并返回非 0。
#include "BackgroundCommandManager.h"
#include "ShellResolver.h"   // shellIsGitBash()：kill 用例的命令是 POSIX 语法
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QThread>
#include <QDebug>
#include <cstdio>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    BackgroundCommandManager mgr;

    QTemporaryDir tmp;
    if (!tmp.isValid()) { std::printf("FAIL: no temp dir\n"); return 1; }

    // 执行层是 Git Bash（Windows 默认档），所以 Windows 分支也不能写 PowerShell 语法：
    // Write-Output / Start-Sleep 在 bash 里是 command not found，脚本会以 127 退出，
    // 断言 output missing 直接失败。`echo` 与 `sleep` 两档都认，一份命令通吃。
    const QString cmd = QStringLiteral("echo hello; sleep 1; echo world");

    QString err;
    const QString id = mgr.start(tmp.path(), cmd, tmp.path(), err);
    std::printf("start id=%s err=%s logdir=%s\n", id.toUtf8().constData(), err.toUtf8().constData(), tmp.path().toUtf8().constData());
    if (id.isEmpty()) { std::printf("FAIL: start failed\n"); return 1; }
    if (!id.startsWith(QLatin1String("bg_"))) { std::printf("FAIL: bad id [%s]\n", id.toUtf8().constData()); return 1; }

    // 首次查询：应尚未完成
    const QString early = mgr.report(id);
    std::printf("early=[%s]\n", early.toUtf8().constData());
    if (early.contains(QLatin1String("FINISHED"))) {
        std::printf("FAIL: reported finished before completion\n");
        return 1;
    }

    // 等待命令完成后再查
    QThread::sleep(3);
    const QString late = mgr.report(id);
    std::printf("late=[%s]\n", late.toUtf8().constData());
    if (!late.contains(QLatin1String("FINISHED"))) {
        std::printf("FAIL: not finished after wait\n");
        return 1;
    }
    if (!late.contains(QLatin1String("hello")) || !late.contains(QLatin1String("world"))) {
        std::printf("FAIL: output missing\n");
        return 1;
    }

    // 未知 id 应报 not found
    const QString missing = mgr.report(QStringLiteral("bg_nonexistent"));
    std::printf("missing=[%s]\n", missing.toUtf8().constData());
    if (!missing.contains(QLatin1String("not found"))) {
        std::printf("FAIL: unknown id handling broken\n");
        return 1;
    }

    // tasksJson：应包含已完成任务且 running=false、exitCode 可解析
    const QJsonArray tasks = mgr.tasksJson();
    bool foundDone = false;
    for (const QJsonValue& v : tasks) {
        const QJsonObject o = v.toObject();
        if (o.value("id").toString() == id && o.value("running").toBool() == false) {
            foundDone = true;
            if (o.value("exitCode").toInt() != 0) {
                std::printf("FAIL: tasksJson exitCode wrong\n");
                return 1;
            }
        }
    }
    if (!foundDone) {
        std::printf("FAIL: tasksJson missing completed task\n");
        return 1;
    }

    // ── kill 必须收掉整棵进程树 ──
    // 判据是"输出还在不在增长"，不依赖进程枚举：命令在后台死循环追加 tick 文件，内层
    // bash 每轮都要 fork 一个 sleep（真有孙进程）。kill 之后文件必须停止增长 —— 只杀到
    // 外层 bash 时内层循环还在写，正是 du.exe 超时后跑满 17 分钟那类残留。
    // 只在 Git Bash 档跑：命令是 POSIX 语法，PowerShell 回退档理解不了。
    if (shellIsGitBash()) {
        const QString tick = tmp.path() + QStringLiteral("/tick.txt");
        QString err2;
        const QString kid = mgr.start(
            tmp.path(),
            QStringLiteral("while true; do echo tick >> '%1'; sleep 0.2; done").arg(tick),
            tmp.path(), err2);
        if (kid.isEmpty()) {
            std::printf("FAIL: kill-case start failed: %s\n", err2.toUtf8().constData());
            return 1;
        }
        QThread::msleep(1200);
        mgr.kill(kid);
        QThread::msleep(300);   // 给内核一点时间把进程停干净
        const qint64 size1 = QFileInfo(tick).size();
        QThread::msleep(1200);
        const qint64 size2 = QFileInfo(tick).size();
        std::printf("kill 后 tick 文件: %lld -> %lld 字节\n",
                    static_cast<long long>(size1), static_cast<long long>(size2));
        if (size1 <= 0 || size2 != size1) {
            std::printf("FAIL: process tree still writing after kill\n");
            return 1;
        }
    }

    std::printf("BackgroundCommandManager SELF-TEST PASSED (id=%s)\n", id.toUtf8().constData());
    return 0;
}