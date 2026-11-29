#include "EditorPlcToolEngine.h"

#include <QJsonDocument>

namespace {

QJsonObject NlohmannToQJson(const nlohmann::json& j) {
    const std::string dumped = j.dump();
    QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(dumped));
    return doc.isObject() ? doc.object() : QJsonObject{};
}

nlohmann::json QJsonToNlohmann(const QJsonObject& obj) {
    const QByteArray bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
    try {
        return nlohmann::json::parse(bytes.constData(), bytes.constData() + bytes.size());
    } catch (...) {
        return nlohmann::json::object();
    }
}

}  // namespace

EditorPlcToolEngine::EditorPlcToolEngine(ladderapp::plctools::PlcHostCallbacks callbacks) {
    m_engine.SetHostCallbacks(std::move(callbacks));
    for (const auto& def : ladderapp::plctools::PlcToolEngine::ToolDefinitions()) {
        m_toolNames.insert(QString::fromStdString(def.name));
    }
}

QVector<HostToolSpec> EditorPlcToolEngine::hostToolSpecs() const {
    QVector<HostToolSpec> out;
    const auto defs = ladderapp::plctools::PlcToolEngine::ToolDefinitions();
    out.reserve(static_cast<int>(defs.size()));
    for (const auto& d : defs) {
        HostToolSpec spec;
        spec.name = QString::fromStdString(d.name);
        spec.description = QString::fromStdString(d.description);
        spec.inputSchema = NlohmannToQJson(d.inputSchema);
        spec.readOnly = d.readOnly;
        out.append(std::move(spec));
    }
    return out;
}

bool EditorPlcToolEngine::handlesHostTool(const QString& toolName) const {
    return m_toolNames.contains(toolName);
}

QJsonObject EditorPlcToolEngine::executeHostTool(const QString& toolName, const QJsonObject& args) {
    const nlohmann::json res = m_engine.Execute(toolName.toStdString(), QJsonToNlohmann(args));
    return NlohmannToQJson(res);
}

QString EditorPlcToolEngine::hostSystemPrompt() const {
    return QString::fromStdString(m_engine.BuildSystemPrompt());
}
