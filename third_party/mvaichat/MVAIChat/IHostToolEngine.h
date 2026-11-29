#pragma once

#include <QJsonObject>
#include <QString>
#include <QVector>

struct HostToolSpec {
    QString name;
    QString description;
    QJsonObject inputSchema;
    bool readOnly = false;
};

// 通用宿主领域工具引擎接口（对标 MVisionFlow 的 INodeToolEngine，但不依赖任何视觉/节点头）。
// 宿主（如 LadderApp 的 EditorPlcToolEngine）实现此接口并注入 MVAIChatPanelHost，
// MVAIChat 即可自动把工具定义下发给模型、把系统提示注入 PromptComposer，并在 GUI 线程派发工具调用。
class IHostToolEngine {
public:
    virtual ~IHostToolEngine() = default;

    virtual QVector<HostToolSpec> hostToolSpecs() const = 0;
    virtual bool handlesHostTool(const QString& toolName) const = 0;
    virtual QJsonObject executeHostTool(const QString& toolName, const QJsonObject& args) = 0;
    virtual QString hostSystemPrompt() const { return QString(); }
};
