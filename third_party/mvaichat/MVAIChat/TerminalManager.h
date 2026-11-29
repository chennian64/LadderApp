#ifndef TERMINALMANAGER_H
#define TERMINALMANAGER_H

#include <QObject>
#include <QMap>
#include "MVAIChat_global.h"

class QProcess;

/// 管理 AI 工具调用的后台终端进程。
class MVAICHAT_EXPORT TerminalManager : public QObject
{
    Q_OBJECT
public:
    explicit TerminalManager(QObject* parent = nullptr);
    ~TerminalManager() override;

    int allocateId() { return _nextId++; }
    void registerProcess(int id, QProcess* proc);
    QProcess* takeProcess(int id);
    QProcess* process(int id) const { return _processes.value(id, nullptr); }
    int count() const { return _processes.size(); }

    void killAll();

private:
    QMap<int, QProcess*> _processes;
    int _nextId{1};
};

#endif // TERMINALMANAGER_H
