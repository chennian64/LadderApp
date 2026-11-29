#pragma once
// EditorPlcToolEngine：把 plctools::PlcToolEngine 适配为 MVAIChat 的 IHostToolEngine，
// 直接绑定到 EditorWindow 的内存态 ProjectDoc 与 UI 刷新回调。

#include <QSet>
#include "IHostToolEngine.h"
#include "ladderapp/plctools/PlcToolEngine.hpp"

class EditorPlcToolEngine : public IHostToolEngine {
public:
    explicit EditorPlcToolEngine(ladderapp::plctools::PlcHostCallbacks callbacks);
    ~EditorPlcToolEngine() override = default;

    QVector<HostToolSpec> hostToolSpecs() const override;
    bool handlesHostTool(const QString& toolName) const override;
    QJsonObject executeHostTool(const QString& toolName, const QJsonObject& args) override;
    QString hostSystemPrompt() const override;

    ladderapp::plctools::PlcToolEngine& core() { return m_engine; }

private:
    ladderapp::plctools::PlcToolEngine m_engine;
    QSet<QString> m_toolNames;
};
