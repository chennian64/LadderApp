#include "catalog.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

namespace {
QString normalized(const QString& key)
{
    return key.trimmed().toLower();
}
}

const PortSpec* NodeSpec::inputPort(const QString& key) const
{
    for (const auto& port : inputs) {
        if (port.name == key || port.caption == key)
            return &port;
    }
    for (const auto& port : inputs) {
        if (port.name.compare(key, Qt::CaseInsensitive) == 0)
            return &port;
    }
    return nullptr;
}

const PortSpec* NodeSpec::outputPort(const QString& key) const
{
    for (const auto& port : outputs) {
        if (port.name == key || port.caption == key)
            return &port;
    }
    for (const auto& port : outputs) {
        if (port.name.compare(key, Qt::CaseInsensitive) == 0)
            return &port;
    }
    return nullptr;
}

const ParamSpec* NodeSpec::param(const QString& key) const
{
    for (const auto& spec : params) {
        if (spec.name == key && spec.isInput)
            return &spec;
    }
    for (const auto& spec : params) {
        if (spec.name.compare(key, Qt::CaseInsensitive) == 0 && spec.isInput)
            return &spec;
    }
    return nullptr;
}

bool Catalog::load(const QString& path, QString& error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("无法打开 catalog: %1").arg(path);
        return false;
    }
    QJsonParseError parseError{};
    const auto doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QStringLiteral("catalog 不是合法 JSON: %1 (offset %2)").
                arg(parseError.errorString()).arg(parseError.offset);
        return false;
    }
    const auto root = doc.object();
    _version = root.value("version").toString();

    for (const auto& value : root.value("nodes").toArray()) {
        const auto obj = value.toObject();
        NodeSpec spec;
        spec.saveName = obj.value("save_name").toString();
        if (spec.saveName.isEmpty())
            continue;
        spec.registryName = obj.value("registry_name").toString();
        spec.caption = obj.value("caption").toString();
        spec.category = obj.value("category").toString();
        spec.description = obj.value("description").toString();

        const auto readPorts = [](const QJsonArray& array, QVector<PortSpec>& out) {
            for (const auto& item : array) {
                const auto port = item.toObject();
                PortSpec ps;
                ps.index = port.value("index").toInt();
                ps.name = port.value("name").toString();
                ps.caption = port.value("caption").toString();
                ps.type = port.value("type").toString();
                out.append(ps);
            }
        };
        readPorts(obj.value("inputs").toArray(), spec.inputs);
        readPorts(obj.value("outputs").toArray(), spec.outputs);

        for (const auto& item : obj.value("params").toArray()) {
            const auto param = item.toObject();
            ParamSpec ps;
            ps.name = param.value("name").toString();
            if (ps.name.isEmpty())
                continue;
            ps.displayName = param.value("display_name").toString();
            ps.typeId = param.value("type_id").toString();
            ps.defaultValue = param.value("default_value").toString();
            ps.data = param.value("data");
            ps.isInput = param.value("is_input").toBool();
            ps.visible = param.value("visible").toBool(true);
            ps.flag = param.value("flag").toInt(1);
            ps.raw = param;
            for (const auto& option : param.value("options").toArray())
                ps.options.append(option.toString());
            spec.params.append(ps);
        }

        _bySave.insert(spec.saveName, spec);
        _aliasToSave.insert(normalized(spec.saveName), spec.saveName);
        if (!spec.registryName.isEmpty())
            _aliasToSave.insert(normalized(spec.registryName), spec.saveName);
        if (!spec.caption.isEmpty())
            _aliasToSave.insert(normalized(spec.caption), spec.saveName);
    }

    if (_bySave.isEmpty()) {
        error = QStringLiteral("catalog 中没有节点: %1").arg(path);
        return false;
    }
    return true;
}

const NodeSpec* Catalog::byType(const QString& key) const
{
    const auto saveName = _aliasToSave.value(normalized(key));
    if (saveName.isEmpty())
        return nullptr;
    const auto it = _bySave.constFind(saveName);
    return it == _bySave.constEnd() ? nullptr : &it.value();
}

QVector<const NodeSpec*> Catalog::all() const
{
    QVector<const NodeSpec*> result;
    result.reserve(_bySave.size());
    for (auto it = _bySave.constBegin(); it != _bySave.constEnd(); ++it)
        result.append(&it.value());
    return result;
}
