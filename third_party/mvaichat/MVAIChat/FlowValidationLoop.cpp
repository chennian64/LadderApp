#include "FlowValidationLoop.h"
#include "INodeToolEngine.h"
#include <QJsonDocument>

FlowValidationLoop::FlowValidationLoop(INodeToolEngine* nodeToolEngine, QObject* parent)
    : QObject(parent)
    , _nodeToolEngine(nodeToolEngine)
{
}

QString FlowValidationLoop::validateAndFormatErrors()
{
    if (!_nodeToolEngine) {
        // No engine means there is nothing to validate against. Returning an empty report
        // (instead of a message) lets the caller finish the turn normally: a non-empty text
        // here would be injected as a "user" repair request the model can never act on.
        Q_EMIT validationComplete(false, QStringLiteral("Node tool engine not available"));
        return QString();
    }

    auto result = _nodeToolEngine->validateFlow();
    bool isValid = result["is_valid"].toBool();

    if (isValid) {
        Q_EMIT validationComplete(true, QString());
        return QString();
    }

    auto errors = result["errors"].toArray();
    auto warnings = result["warnings"].toArray();

    // Nothing actionable to report. validateFlow() answers is_valid=false WITHOUT any error list
    // when no scene is loaded at all ("No flow scene available"), and a non-empty text here would
    // be appended as a "user" repair request that the model can only answer in prose - burning up
    // to _maxRepairIterations extra rounds every time the assistant replies without calling a
    // tool. Since every node-editor window now runs in flow-building mode, that would fire on
    // ordinary questions too. An empty report lets the caller end the turn normally.
    if (errors.isEmpty() && warnings.isEmpty()) {
        Q_EMIT validationComplete(false, QString());
        return QString();
    }

    QString report;
    report += "Flow validation found errors:\n";

    for (int i = 0; i < errors.size(); ++i) {
        auto e = errors[i].toObject();
        report += QString("  - [%1] %2\n").arg(e["error_type"].toString(), e["detail"].toString());
    }

    for (int i = 0; i < warnings.size(); ++i) {
        auto w = warnings[i].toObject();
        report += QString("  - [WARNING] %1\n").arg(w["detail"].toString());
    }

    report += "\nPlease fix these errors using set_node_param, connect_nodes, or create_node.";

    Q_EMIT validationComplete(false, report);
    return report;
}
