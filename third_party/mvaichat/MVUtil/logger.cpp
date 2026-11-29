#include "logger.h"
#include "Config.hpp"
#include "ICustomResourceManager.hpp"
#include <QDate>
#include <QDateTime>
#include <QDir>
#include <QMetaType>
#include <QTimer>
#include <cstdio>
#include "Util.hpp"
Q_DECLARE_METATYPE(std::shared_ptr<QFile>)
Q_DECLARE_METATYPE(QMutex*)

LogManager& LogManager::instance()
{
    static LogManager _instance;
    return _instance;
}

LogManager::LogManager()
{
    qRegisterMetaType<std::shared_ptr<QFile>>("std::shared_ptr<QFile>");
    qRegisterMetaType<QMutex*>("QMutex*");
}

LogManager::~LogManager()
{
    stopAsyncWorker();
    closeUserLog();
    closeErrorLog();
}

void LogManager::initialize()
{
    if(_initialized)
        return;
    _initialized=true;
    openUserLog();
    openErrorLog();
    
    Configuration config;
    // 缺省走异步：write与定时flush都在写线程执行，不阻塞调用线程(UI)；
    // 显式配置为 false 时在调用线程直接写(不flush)，仅关闭时落盘
    _asyncEnabled=config.getBoolean("isLogAsync",true);
    if(_asyncEnabled)
        startAsyncWorker();
}

void LogManager::shutdown()
{
    stopAsyncWorker();
    closeUserLog();
    closeErrorLog();
    _initialized=false;
}

void LogManager::reset()
{
    shutdown();
    initialize();
}

void LogManager::flush()
{
    {
        QMutexLocker locker(&_userLogMutex);
        if(_userLogFile&&_userLogFile->isOpen())
            _userLogFile->flush();
    }
    {
        QMutexLocker locker(&_errorLogMutex);
        if(_errorLogFile&&_errorLogFile->isOpen())
            _errorLogFile->flush();
    }
}

bool LogManager::openUserLog()
{
    _userLogOpened=false;
    _userLogFile.reset();
    Configuration config;
    auto isEnabled=config.getBoolean("isUserLog");
    if(!isEnabled)
        return false;
    auto logPath=config.getString("loggerPath");
    if(logPath.isEmpty())
        return false;
    logPath=PathCombine::pathAppend(logPath,"FlowUserLogger");
    QDir dir(logPath);
    if(!dir.exists())
        dir.mkpath(logPath);
    auto date=QDate::currentDate();
    auto dateDir=date.toString("yyyy_MM_dd")+".txt";
    logPath=PathCombine::pathAppend(logPath,dateDir);
    _userLogFile=std::make_shared<QFile>(logPath);
    if(!_userLogFile->open(QIODevice::Append|QIODevice::Text)){
        _userLogFile.reset();
        return false;
    } 
    _userLogOpened = true;
    _userLogDay = date.toJulianDay();
    return true;
}

bool LogManager::openErrorLog()
{
    _errorLogOpened=false;
    _errorLogFile.reset();
    Configuration config;
    auto isEnabled=config.getBoolean("isErrorLog");
    if(!isEnabled)
        return false;
    auto logPath=config.getString("loggerPath");
    if(logPath.isEmpty())
        return false;
    logPath=PathCombine::pathAppend(logPath,"FlowLogger");
    QDir dir(logPath);
    if(!dir.exists())
        dir.mkpath(logPath);
    auto date=QDate::currentDate();
    auto dateDir=date.toString("yyyy_MM_dd")+".txt";
    logPath=PathCombine::pathAppend(logPath,dateDir);
    _errorLogFile=std::make_shared<QFile>(logPath);
    if(!_errorLogFile->open(QIODevice::Append|QIODevice::Text)){
        _errorLogFile.reset();
        return false;
    }
    _errorLogOpened=true;
    _errorLogDay=date.toJulianDay();
    return true;
}

void LogManager::closeUserLog()
{
    if(!_userLogOpened)
        return; 
    if(_userLogFile&&_userLogFile->isOpen()){
        _userLogFile->flush();
        _userLogFile->close();
    }
    _userLogFile.reset();
    _userLogOpened=false;
}

void LogManager::closeErrorLog()
{
    if(!_errorLogOpened)
        return;
    if(_errorLogFile&&_errorLogFile->isOpen()){
        _errorLogFile->flush();
        _errorLogFile->close();
    }
    _errorLogFile.reset();
    _errorLogOpened=false;
}
void LogManager::startAsyncWorker()
{
    if(_workerThread)
        return;
    _workerThread=new QThread(this);
    _worker=new LogWriteWorker(_flushIntervalMs);
    _worker->moveToThread(_workerThread);
    connect(_workerThread, &QThread::finished,_worker,&QObject::deleteLater);
    connect(_workerThread, &QThread::started,_worker,&LogWriteWorker::startFlushTimer);
    connect(this,&LogManager::writeLogRequested,_worker,&LogWriteWorker::writeLog);
    connect(this,&LogManager::flushAllRequested,_worker,&LogWriteWorker::flushAll);
    _workerThread->start();
}

void LogManager::stopAsyncWorker()
{
    if(!_workerThread)
        return;
    Q_EMIT flushAllRequested();
    _workerThread->quit();
    if(!_workerThread->wait(3000)){
        fprintf(stderr,"[LogManager] Worker thread did not exit within 3s,"
                       " waiting indefinitely...\n");
        _workerThread->wait();  // 不使用 terminate（避免死锁和内存泄漏）
    }
    _workerThread=nullptr;
    _worker=nullptr;
}

void LogManager::rotateIfNeeded()
{
    // 日志是每行都要走的路径，日期检查必须节流：QDate::currentDate() 在 Windows 上
    // 要取一次本地时间，每行调用等于给每条日志加一笔固定税。
    const qint64 now=QDateTime::currentMSecsSinceEpoch();
    qint64 prev=_lastRotateCheckMs.load(std::memory_order_relaxed);
    if(now-prev<60000)
        return;
    // 抢到本次检查权的线程才继续，其余线程直接放过，避免同时重开同一路文件
    if(!_lastRotateCheckMs.compare_exchange_strong(prev,now))
        return;

    const int today=QDate::currentDate().toJulianDay();
    // 只处理"已启用且日期对不上"的那一路：未启用的 _xxxLogOpened=false，
    // 若不加这个条件，_xxxLogDay 恒为 0，会每 60s 白跑一次打开流程。
    // 重开失败（磁盘满/权限）时该路日志停止写入 —— 那种情况下本来也写不进去。
    if(_userLogOpened&&_userLogDay!=today){
        QMutexLocker locker(&_userLogMutex);
        closeUserLog();
        openUserLog();
    }
    if(_errorLogOpened&&_errorLogDay!=today){
        QMutexLocker locker(&_errorLogMutex);
        closeErrorLog();
        openErrorLog();
    }
}

void LogManager::setAsyncEnabled(bool enabled)
{
    if(_asyncEnabled==enabled)
        return;
    if(enabled){
        _asyncEnabled=true;
        startAsyncWorker();
    }else{
        stopAsyncWorker();
        _asyncEnabled=false;
    }
}

bool LogManager::writeUserLog(const QString& content)
{
    // 先做跨天检查：它可能把 _userLogFile 换成当天的文件（也可能因失败而关闭），
    // 所以下面的可用性判断必须放在它后面。
    rotateIfNeeded();
    if(!_userLogOpened||!_userLogFile)
        return false;
    // 用户日志一行一落盘，不跟随 isLogAsync：异步模式那 1 秒窗口、同步模式的
    // “退出才 flush”，都会让现场排查时看到一个空文件。QFile::flush 只是
    // FlushFileBuffers，而用户日志的写入频率(节点增删/参数修改/保存)撑得住。
    QMutexLocker locker(&_userLogMutex);
    if(_userLogFile->write(content.toLocal8Bit())<0)
        return false;
    _userLogFile->flush();
    return true;
}

bool LogManager::writeErrorLog(const QString& content)
{
    rotateIfNeeded();
    if(!_errorLogOpened||!_errorLogFile)
        return false;
    if(_asyncEnabled&&_worker){
        Q_EMIT writeLogRequested(_errorLogFile,&_errorLogMutex,content);
        return true;
    }
    //同步模式：只写入内核页缓存，不做fsync
    QMutexLocker locker(&_errorLogMutex);
    return _errorLogFile->write(content.toLocal8Bit())>=0;
}

LogWriteWorker::LogWriteWorker(int flushIntervalMs,QObject* parent)
    : QObject(parent)
    , _flushIntervalMs(flushIntervalMs>0?flushIntervalMs:1000)
{
}

LogWriteWorker::~LogWriteWorker()
{
    flushAll();
}

void LogWriteWorker::writeLog(std::shared_ptr<QFile> file,QMutex* mutex,QString content)
{
    if(!file||!file->isOpen())
        return;
    {
        QMutexLocker locker(mutex);
        file->write(content.toLocal8Bit());
    }
    if(!_files.contains(file))
        _files.append(file);
}

void LogWriteWorker::startFlushTimer()
{
    if(_flushTimer!=nullptr)
        return;
    _flushTimer=new QTimer(this);
    connect(_flushTimer,&QTimer::timeout,this,&LogWriteWorker::flushAll);
    _flushTimer->start(_flushIntervalMs);
}

void LogWriteWorker::flushAll()
{
    for(auto it=_files.begin();it!=_files.end();){
        auto file=*it;
        if(!file||!file->isOpen()){
            it=_files.erase(it);
            continue;
        }
        file->flush();
        ++it;
    }
}

Logger::Logger()
{
    LogManager::instance().initialize();
}

// 见 logger.h：这两处必须是普通导出符号，不能留在类体内联。
Logger* Logger::self()
{
    static Logger* inst=new Logger();
    return inst;
}

ErrorLogger* ErrorLogger::self()
{
    static ErrorLogger* inst=new ErrorLogger();
    return inst;
}

bool Logger::isOpened() const
{
    return LogManager::instance().isUserLogOpened();
}

bool Logger::log(const QString& content)
{
    if(!isOpened())
        return false;
    QString formattedLog=formatLog(content);
    return LogManager::instance().writeUserLog(formattedLog);
}

QString Logger::formatLog(const QString& content) const
{
    // 格式串不能走 tr()：它描述的是 QDateTime 的语法，被翻译后（"ap"/"yyyy" 被
    // 本地化）toString() 输出的是非法格式。而日志是高频路径，每行三次翻译查找
    // （QCoreApplication::translate 要取读锁并遍历 translator 链）纯属白付。
    const auto current=QDateTime::currentDateTime()
            .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss ap"));
    auto re=ICustomResourceManager::instance();
    if(re!=nullptr){
        auto userName=re->getUserName();
        return content+QStringLiteral("--User:")+userName
                +QStringLiteral("--DateTime:")+current+QLatin1Char('\n');
    }
    return content+QStringLiteral("--DateTime:")+current+QLatin1Char('\n');
}

ErrorLogger::ErrorLogger()
{
    LogManager::instance().initialize();
}

bool ErrorLogger::isOpened() const
{
    return LogManager::instance().isErrorLogOpened();
}

bool ErrorLogger::log(const QString& content)
{
    if(!isOpened())
        return false;
    auto current=QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
    QString formattedLog=content+QLatin1String("--DateTime:")+current+QLatin1Char('\n');
    return LogManager::instance().writeErrorLog(formattedLog);
}
