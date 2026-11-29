#ifndef ASYNC_TOOL_WORKER_H
#define ASYNC_TOOL_WORKER_H

#include <QObject>
#include <QThread>
#include <QApplication>
#include <QSharedPointer>
#include <QAtomicInt>
#include <functional>
#include "ToolExecutionTypes.h"

class FileToolEngine;

class AsyncToolWorker
{
public:
    // 工具看门狗超时:主代理/general 用 kInfiniteWatchdogMs(不限制),其他子代理用 kDefaultWatchdogMs(5分钟)
    // 主代理 bash 保持不限制：编译等长任务可能远超 10 分钟，UI 侧的可见性
    // 由"会话流状态 per-session 记录 + 切换补推"保证（见 pushRunningStateAfterSwitch）
    static constexpr int kInfiniteWatchdogMs{0};
    static constexpr int kDefaultWatchdogMs{300000};
    /// 非 FileToolEngine 工具的自定义执行器（如 read_session_context）：拿到结果文本，
    /// 错误写入 errOut。为空时按旧路径走 FileToolEngine::execute。
    using ToolExecutor = std::function<QString(const ToolCallRequest&, QString&)>;
    static ToolCallResult executeInThread(const ToolCallRequest& req,
                                          FileToolEngine* engine,
                                          QSharedPointer<QAtomicInt> cancelFlag,
                                          int watchdogTimeoutMs = kDefaultWatchdogMs);
    /// 带自定义执行器的变体。独立命名而非重载：QtConcurrent::run 传函数指针时对
    /// 同名重载集取地址会歧义（模板推导无从挑重载），且默认形参不参与 invoke 推导。
    static ToolCallResult executeInThreadWithExecutor(const ToolCallRequest& req,
                                                      FileToolEngine* engine,
                                                      QSharedPointer<QAtomicInt> cancelFlag,
                                                      int watchdogTimeoutMs,
                                                      const ToolExecutor& executor);
};

#endif
