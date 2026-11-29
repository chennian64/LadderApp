// 后台长程任务演示：直接驱动 BackgroundCommandManager，展示
//   1) start() 立即返回（非阻塞），即便命令要跑很久
//   2) 期间 AI（这里用主线程）可以继续干别的   → 用一个"假 AI 工作"循环模拟
//   3) __bg_status 轮询：未完成给尾部，完成给全文+退出码
// 编译运行（需要 QtCore）：
//   Windows: g++ -std=c++17 -fPIC -DMDLIB_LIBRARY -I<Qt>/include -I<Qt>/include/QtCore \
//            bg_demo.cpp BackgroundCommandManager.cpp -L<Qt>/lib -lQt6Core -o bgdemo && bgdemo
#include "BackgroundCommandManager.h"
#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>
#include <QDateTime>
#include <QThread>
#include <cstdio>

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    BackgroundCommandManager mgr;
    QTemporaryDir tmp;

    std::printf("========== 后台长程任务演示 ==========\n\n");

    // 一个"长程"构建：串行跑 3 个步骤，每步 sleep 2s，共约 6s，带输出
#ifdef Q_OS_WIN
    const QString cmd =
        QStringLiteral("Write-Output '[1/3] compiling...'; Start-Sleep -Seconds 2; "
                       "Write-Output '[2/3] linking...';   Start-Sleep -Seconds 2; "
                       "Write-Output '[3/3] done, exit=0'; Start-Sleep -Seconds 2");
#else
    const QString cmd =
        QStringLiteral("echo '[1/3] compiling...'; sleep 2; "
                       "echo '[2/3] linking...';   sleep 2; "
                       "echo '[3/3] done, exit=0'; sleep 2");
#endif

    std::printf("发起长程后台命令(约 6s)，日志目录: %s\n\n", qPrintable(tmp.path()));

    // 1) 非阻塞启动：start() 应立即返回
    qint64 t0 = QDateTime::currentMSecsSinceEpoch();
    QString err;
    QString id = mgr.start(tmp.path(), cmd, tmp.path(), err);
    qint64 t1 = QDateTime::currentMSecsSinceEpoch();
    std::printf("[1] start() 返回耗时: %lld ms  (ID=%s%s)\n",
                t1 - t0, qPrintable(id), id.isEmpty() ? qPrintable(" err:" + err) : "");
    if (id.isEmpty()) return 1;
    std::printf("    -> 命令%lld ms 就返回了，证明不阻塞 AI\n\n", (t1 - t0));

    // 2) 后台跑着，main 继续"干别的"（模拟 AI 同时做别的任务）
    std::printf("[2] 后台任务运行中，AI 同时做别的事...\n");
    for (int i = 1; i <= 3; ++i) {
        QThread::msleep(800);
        std::printf("    AI 并行工作 %d/3 ...\n", i);
    }
    std::printf("\n");

    // 3) 轮询 __bg_status
    std::printf("[3] 轮询 __bg_status <id>：\n");
    for (int round = 0; round < 6; ++round) {
        QString r = mgr.report(id);
        bool done = r.contains("FINISHED");
        QString status = done ? "FINISHED" : "STILL RUNNING";
        std::printf("    round%d status=%s tail=%s%s\n",
                    round + 1, qPrintable(status),
                    qPrintable(done ? "(full output below)" : r.section('\n', 2).trimmed().left(40).replace('\n', ' ')),
                    qPrintable(done ? "" : ""));
        if (done) {
            std::printf("\n    -------- 完整结果 --------\n%s\n", qPrintable(r));
            break;
        }
        QThread::msleep(1500);
    }

    std::printf("\n========== 演示结束 ==========\n");
    return 0;
}