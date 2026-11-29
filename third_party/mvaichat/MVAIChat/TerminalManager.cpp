#include "TerminalManager.h"
#include <QProcess>

TerminalManager::TerminalManager(QObject* parent) : QObject(parent) {}

TerminalManager::~TerminalManager() { killAll(); }

void TerminalManager::registerProcess(int id, QProcess* proc) {
    if (!proc) return;
    if (_processes.contains(id)) {
        auto* old = _processes.take(id);
        if (old && old != proc) {
            old->kill();
            old->waitForFinished(500);  // 注意：可能在 UI 线程上造成短暂阻塞（最多 500ms）
            delete old;
        } else if (old == proc) {
            // Same pointer already registered — no-op
            _processes[id] = proc;
            return;
        }
    }
    _processes[id] = proc;
}

QProcess* TerminalManager::takeProcess(int id) {
    return _processes.take(id);
}

void TerminalManager::killAll() {
    for (auto* proc : _processes) {
        if (proc) {
            proc->kill();
            proc->waitForFinished(1000);
            delete proc;
        }
    }
    _processes.clear();
}
