#include "InteractionWaitManager.h"

InteractionWaitManager::InteractionWaitManager(QObject* parent)
    : QObject(parent)
{
    _timeoutTimer = new QTimer(this);
    _timeoutTimer->setSingleShot(true);
    connect(_timeoutTimer, &QTimer::timeout, this, &InteractionWaitManager::onTimeout);
}

InteractionWaitManager::~InteractionWaitManager()
{
    cancelPending();
}

void InteractionWaitManager::suspend(const PendingInteractionContext& ctx)
{
    if (_hasPendingInteraction) {
        _pendingQueue.enqueue(ctx);
        return;
    }
    _currentContext = ctx;
    _hasPendingInteraction = true;
    if (_timeoutMs > 0)
        _timeoutTimer->start(_timeoutMs);
    Q_EMIT interactionQueued(ctx);
}

void InteractionWaitManager::resume(const QString& interactionId, const QVariant& response)
{
    if (!_hasPendingInteraction) {
        // 正常流程的偶发残留（弹窗已随切换对话被清、用户仍点击）——幂等语义下
        // 静默丢弃即可；保留 qDebug 供排查，避免 qWarning 刷屏
        qDebug() << "[InteractionWaitManager] resume ignored, no pending interaction. id:" << interactionId;
        return;
    }
    if (_currentContext.interactionId != interactionId) {
        qWarning() << "[InteractionWaitManager] resume id mismatch. expected:"
                    << _currentContext.interactionId << "got:" << interactionId;
        return;
    }

    _timeoutTimer->stop();
    _hasPendingInteraction = false;
    Q_EMIT interactionResolved(interactionId, response);
    trySuspendNext();
}

void InteractionWaitManager::cancelPending()
{
    _timeoutTimer->stop();
    _hasPendingInteraction = false;
    _pendingQueue.clear();
}

bool InteractionWaitManager::hasPendingInteraction() const
{
    return _hasPendingInteraction;
}

PendingInteractionContext InteractionWaitManager::currentContext() const
{
    return _currentContext;
}

void InteractionWaitManager::onTimeout()
{
    if (!_hasPendingInteraction)
        return;
    QString id = _currentContext.interactionId;
    _hasPendingInteraction = false;
    Q_EMIT interactionTimedOut(id);
    trySuspendNext();
}

void InteractionWaitManager::trySuspendNext()
{
    if (_pendingQueue.isEmpty())
        return;
    PendingInteractionContext next = _pendingQueue.dequeue();
    _currentContext = next;
    _hasPendingInteraction = true;
    if (_timeoutMs > 0)
        _timeoutTimer->start(_timeoutMs);
    Q_EMIT interactionQueued(next);
}
