#ifndef FLOWVALIDATIONLOOP_H
#define FLOWVALIDATIONLOOP_H

#ifndef STANDALONE_AI

#include <QObject>

class INodeToolEngine;

class FlowValidationLoop : public QObject
{
    Q_OBJECT
public:
    explicit FlowValidationLoop(INodeToolEngine* nodeToolEngine, QObject* parent = nullptr);

    QString validateAndFormatErrors();

Q_SIGNALS:
    void validationComplete(bool isValid, const QString& errorReport);

private:
    INodeToolEngine* _nodeToolEngine{nullptr};
};

#endif // STANDALONE_AI
#endif
