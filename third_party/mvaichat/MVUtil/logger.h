#ifndef LOGGER_H
#define LOGGER_H
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <QList>
#include <memory>
#include <QFile>
#include <QObject>
#include <atomic>
#include "MVUtilGlobal.hpp"
class LogWriteWorker;
class QTimer;

class MVUTIL_EXPORT LogManager:public QObject
{
    Q_OBJECT
public:
    static LogManager& instance();
    
    void initialize();
    void shutdown();
    
    bool writeUserLog(const QString& content);
    bool writeErrorLog(const QString& content);
    
    std::shared_ptr<QFile> userLogFile() const { return _userLogFile; }
    std::shared_ptr<QFile> errorLogFile() const { return _errorLogFile; }
    bool isUserLogOpened() const { return _userLogOpened; }
    bool isErrorLogOpened() const { return _errorLogOpened; }
    bool isAsyncEnabled() const { return _asyncEnabled; }
    void setAsyncEnabled(bool enabled);
    void reset();
    // 同步模式只在关闭/退出时 flush；进程被结束或退出链被打断时那部分缓冲就丢了。
    // 由应用的退出编排显式调用一次，不依赖静态析构的时机。
    void flush();
    
signals:
    void writeLogRequested(std::shared_ptr<QFile> file,QMutex* mutex,QString content);
    void flushAllRequested();
    
private:
    LogManager();
    ~LogManager();
    
    LogManager(const LogManager&)=delete;
    LogManager& operator=(const LogManager&)=delete;
    
    bool openUserLog();
    bool openErrorLog();
    void closeUserLog();
    void closeErrorLog();
    void startAsyncWorker();
    void stopAsyncWorker();
    void rotateIfNeeded();
    
private:
    std::shared_ptr<QFile> _userLogFile;
    std::shared_ptr<QFile> _errorLogFile;
    bool _userLogOpened{false};
    bool _errorLogOpened{false};
    bool _initialized{false};
    mutable QMutex _userLogMutex;
    mutable QMutex _errorLogMutex;
    std::atomic<bool> _asyncEnabled{true};
    // 异步模式下写线程的定时 flush 间隔(ms)。
    // 注意 QFile::flush() 只是 fflush(用户态缓冲→内核页缓存)，**不是**
    // FlushFileBuffers，没有磁盘屏障开销；定时做是为了让日志能被 tail/文件监视
    // 及时看到。反过来说它也不提供断电保护，别把它当持久化保障。
    int _flushIntervalMs{1000};
    // 按天切文件：跨天时重开当天的文件。否则连续运行（工业现场常态）会把
    // 所有日志堆在启动那天的文件里，单文件无上限增长，排查时反而更难翻。
    // 日期检查按 _lastRotateCheckMs 节流，不落在每行日志上。
    std::atomic<qint64> _lastRotateCheckMs{0};
    int _userLogDay{0};    // QDate::toJulianDay()，0 = 未打开
    int _errorLogDay{0};
    QThread* _workerThread{nullptr};
    LogWriteWorker* _worker{nullptr};
};

class MVUTIL_EXPORT Logger:public QObject
{
    Q_OBJECT
public:
    // 单例：magic static（C++11 起局部静态的初始化是线程安全的）。
    // 原实现每次调用都要加一次全局 QMutex、再拷贝一份 shared_ptr（两次原子操作），
    // 而日志是每行都会走这里的路径 —— 高频写入时这把锁把全部线程串在一起。
    // 返回裸指针，调用点 `Logger::self()->log(...)` 写法不变。
    // 故意不析构：QObject 的静态析构发生在 QCoreApplication 之后，那时
    // LogManager 的文件对象已关闭，退出期再写日志会踩空。
    //
    // 定义放在 logger.cpp 而不是类体内：这个类带 MVUTIL_EXPORT，在别的模块里它
    // 展开成 __declspec(dllimport)，MSVC 会忽略内联体、改生成一个"导入自 dll"的
    // 外部引用。那样的头文件只能在本模块内链接成功，其它模块一旦真的重新编译
    // 就会报 LNK2019（MVToolBase 就是这么暴露出来的）。导出成普通符号后，谁都能用。
    static Logger* self();
    Logger(const Logger&)=delete;
    Logger& operator=(const Logger&)=delete;
    bool isOpened() const;
    bool log(const QString& content);    
private:
    explicit Logger();
    QString formatLog(const QString& content) const;
};

class MVUTIL_EXPORT ErrorLogger:public QObject
{
    Q_OBJECT
public:
    // 同 Logger：magic static + 裸指针，省掉每行日志一次的全局锁与 shared_ptr 拷贝。
    // 定义同样放在 logger.cpp，理由见 Logger::self() 上方。
    static ErrorLogger* self();
    ErrorLogger(const ErrorLogger&)=delete;
    ErrorLogger& operator=(const ErrorLogger&)=delete;
    bool isOpened() const;
    bool log(const QString& content);
private:
    explicit ErrorLogger();
};

class MVUTIL_EXPORT LogWriteWorker : public QObject
{
    Q_OBJECT
public:
    explicit LogWriteWorker(int flushIntervalMs,QObject* parent=nullptr);
    ~LogWriteWorker();
public slots:
    void writeLog(std::shared_ptr<QFile> file,QMutex* mutex,QString content);
    void startFlushTimer();
    void flushAll();
private:
    int _flushIntervalMs;
    QTimer* _flushTimer{nullptr};
    QList<std::shared_ptr<QFile>> _files;
};

#endif // LOGGER_H
