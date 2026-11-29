#ifndef INTERACTION_WAIT_MANAGER_H
#define INTERACTION_WAIT_MANAGER_H

#include <QObject>
#include <QTimer>
#include <QQueue>
#include <QVariant>
#include "ToolExecutionTypes.h"

class InteractionWaitManager : public QObject
{
    Q_OBJECT
public:
    explicit InteractionWaitManager(QObject* parent = nullptr);
    ~InteractionWaitManager();

    void suspend(const PendingInteractionContext& ctx);
    void resume(const QString& interactionId, const QVariant& response);
    void cancelPending();
    bool hasPendingInteraction() const;
    PendingInteractionContext currentContext() const;

Q_SIGNALS:
    void interactionResolved(const QString& interactionId, const QVariant& response);
    void interactionTimedOut(const QString& interactionId);
    void interactionQueued(const PendingInteractionContext& ctx);

private:
    void onTimeout();
    void trySuspendNext();

    PendingInteractionContext _currentContext;
    bool _hasPendingInteraction{false};
    QTimer* _timeoutTimer{nullptr};
    QQueue<PendingInteractionContext> _pendingQueue;
    static constexpr int _timeoutMs{0};   // 0=主代理询问/权限弹窗不设超时,永远等待
};

#endif
