#include "ToolStream.h"

void ToolStream::start(int key, const QString& id, const QString& name, const QString& initialInput) {
    m_tools[key] = {id, name, initialInput};
}

void ToolStream::appendOrStart(int key, const QString& id, const QString& name, const QString& text) {
    auto it = m_tools.find(key);
    if (it == m_tools.end()) {
        m_tools[key] = {id, name, text};
    } else {
        if (it.value().id.isEmpty() && !id.isEmpty()) it.value().id = id;
        if (it.value().name.isEmpty() && !name.isEmpty()) it.value().name = name;
        it.value().input += text;
    }
}

void ToolStream::appendExisting(int key, const QString& text) {
    auto it = m_tools.find(key);
    if (it != m_tools.end())
        it.value().input += text;
}

QString ToolStream::accumulatedInput(int key) const {
    auto it = m_tools.find(key);
    return it != m_tools.end() ? it.value().input : QString();
}

QJsonObject ToolStream::finish(int key) {
    auto it = m_tools.find(key);
    if (it == m_tools.end()) return {};
    auto tool = it.value();
    m_tools.erase(it);
    QJsonObject tc;
    tc["id"] = tool.id;
    tc["type"] = QStringLiteral("function");
    QJsonObject func;
    func["name"] = tool.name;
    func["arguments"] = tool.input;
    tc["function"] = func;
    tc["index"] = key;
    return tc;
}

QJsonArray ToolStream::finishAll() {
    QJsonArray result;
    auto keys = m_tools.keys();
    std::sort(keys.begin(), keys.end());
    for (int key : keys) {
        auto tc = finish(key);
        if (!tc.isEmpty()) result.append(tc);
    }
    return result;
}

bool ToolStream::has(int key) const {
    return m_tools.contains(key);
}

int ToolStream::size() const {
    return m_tools.size();
}

void ToolStream::clear() {
    m_tools.clear();
}
