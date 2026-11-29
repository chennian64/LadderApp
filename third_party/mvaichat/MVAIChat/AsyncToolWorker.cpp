#include "AsyncToolWorker.h"
#include "FileToolEngine.h"
#include <QThread>
#include <QApplication>
#include <QAtomicInt>

ToolCallResult AsyncToolWorker::executeInThread(const ToolCallRequest& req,
                                                FileToolEngine* engine,
                                                QSharedPointer<QAtomicInt> cancelFlag,
                                                int watchdogTimeoutMs)
{
    return executeInThreadWithExecutor(req, engine, cancelFlag, watchdogTimeoutMs, nullptr);
}

ToolCallResult AsyncToolWorker::executeInThreadWithExecutor(const ToolCallRequest& req,
                                                  FileToolEngine* engine,
                                                  QSharedPointer<QAtomicInt> cancelFlag,
                                                  int watchdogTimeoutMs,
                                                  const ToolExecutor& executor)
{
    Q_ASSERT_X(QThread::currentThread() != qApp->thread(),
               "AsyncToolWorker", "Must run in worker thread, not main thread");

    ToolCallResult result;
    QAtomicInt* cancelPtr = cancelFlag.data();
    result.toolCallId = req.toolCallId;
    result.toolName = req.toolName;
    result.originalIndex = req.originalIndex;

    if (cancelPtr && cancelPtr->loadRelaxed()) {
        result.error = QStringLiteral("CANCELLED");
        return result;
    }

    // Watchdog thread: enforce maximum execution time to prevent hung operations.
    // watchdogTimeoutMs <= 0 表示不限制(主代理/general);其他子代理默认 5 分钟。
    // Polls every 100ms so it can be stopped promptly when main execution completes.
    QAtomicInt watchdogTriggered{0};
    QThread* watchdog = nullptr;
    if (watchdogTimeoutMs > 0) {
        watchdog = QThread::create([cancelFlag, &watchdogTriggered, watchdogTimeoutMs]() {
            constexpr int kPollIntervalMs = 100;
            int elapsed = 0;
            while (elapsed < watchdogTimeoutMs && watchdogTriggered.loadRelaxed() == 0) {
                QThread::msleep(kPollIntervalMs);
                elapsed += kPollIntervalMs;
            }
            // If we reached the timeout without being cancelled, trigger the cancel flag
            if (elapsed >= watchdogTimeoutMs && watchdogTriggered.loadRelaxed() == 0) {
                watchdogTriggered.storeRelaxed(1);
                if (cancelFlag)
                    cancelFlag->storeRelaxed(1);
            }
        });
        watchdog->start();
    }

    try {
        QString errorOut;
        if (executor) {
            // 自定义执行器（read_session_context 等非 FileToolEngine 工具）
            result.result = executor(req, errorOut);
            result.error = errorOut;
        } else if (!engine) {
            result.error = QStringLiteral("FileToolEngine is null");
        } else {
            result.result = engine->execute(req.toolName, req.args, errorOut, cancelPtr, &result.images);
            result.error = errorOut;
        }
    } catch (...) {
        result.error = QStringLiteral("TOOL CALL FAILED: Internal error");
    }

    // Signal watchdog to stop (no-op if already finished/triggered)
    // 仅当看门狗未触发时置 2,保留 1(看门狗超时)用于下方区分超时与用户取消
    if (watchdogTriggered.loadRelaxed() == 0)
        watchdogTriggered.storeRelaxed(2);
    if (watchdog) {
        watchdog->wait(5000);
        delete watchdog;
    }

    if (cancelPtr && cancelPtr->loadRelaxed()) {
        if (watchdogTriggered.loadRelaxed() == 1)
            result.error = QStringLiteral("Tool timed out after %1 seconds").arg(watchdogTimeoutMs / 1000);
        else
            result.error = QStringLiteral("CANCELLED");
        result.result.clear();
    }

    return result;
}
