#include "compiler.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QMap>
#include <QSaveFile>
#include <QSet>
#include <QUuid>
#include <algorithm>
#include <functional>

namespace {

QString newUuid()
{
    return QUuid::createUuid().toString(QUuid::WithBraces);
}

QString baseTypeName(const QString& id)
{
    QString base = id;
    if (base.endsWith(QLatin1String("Data"), Qt::CaseInsensitive))
        base.chop(4);
    const QString lower = base.toLower();
    if (lower.contains(QLatin1String("roiresult")))
        return QStringLiteral("ROIResult");
    if (lower.contains(QLatin1String("roi")))
        return QStringLiteral("ROI");
    if (lower.contains(QLatin1String("decimal")))
        return QStringLiteral("Decimal");
    if (lower.contains(QLatin1String("boolean")))
        return QStringLiteral("Boolean");
    if (lower.contains(QLatin1String("text")))
        return QStringLiteral("Text");
    if (lower.contains(QLatin1String("mat")))
        return QStringLiteral("Mat");
    if (lower.contains(QLatin1String("display")))
        return QStringLiteral("Display");
    if (lower.contains(QLatin1String("json")))
        return QStringLiteral("Json");
    return base;
}

// 与 MainWindow::registerDataModels 里注册的 TypeConverter 一致
bool typesConvertible(const QString& outType, const QString& inType)
{
    const QString from = baseTypeName(outType);
    const QString to = baseTypeName(inType);
    if (from == to)
        return true;
    static const QSet<QString> pairs = {
        QStringLiteral("Decimal|Text"), QStringLiteral("Text|Decimal"),
        QStringLiteral("Text|Boolean"), QStringLiteral("Boolean|Text"),
        QStringLiteral("Decimal|Boolean"), QStringLiteral("Boolean|Decimal"),
        QStringLiteral("ROI|ROIResult"), QStringLiteral("ROIResult|ROI"),
        QStringLiteral("ROI|Text"), QStringLiteral("Text|ROI"),
    };
    return pairs.contains(from + QLatin1Char('|') + to);
}

struct NodePlan
{
    QString irId;
    QString saveName;
    const NodeSpec* spec = nullptr;
    QJsonObject params;
    QJsonObject position;
    int index = 0;
    int depth = 0;
    int row = 0;
};

struct WirePlan
{
    int from = -1;
    int to = -1;
    QString outName;
    QString inName;
    int outIndex = -1;
    int inIndex = -1;
    bool forcedVirtual = false;
    bool isVirtual = false;
};

const PortSpec* resolvePort(const NodeSpec* spec, bool output, const QString& reference)
{
    if (!spec)
        return nullptr;
    const auto& ports = output ? spec->outputs : spec->inputs;
    bool numeric = false;
    const int number = reference.toInt(&numeric);
    if (numeric) {
        for (const auto& port : ports) {
            if (port.index == number)
                return &port;
        }
        return nullptr;
    }
    for (const auto& port : ports) {
        if (port.name == reference || port.caption == reference)
            return &port;
    }
    for (const auto& port : ports) {
        if (port.name.compare(reference, Qt::CaseInsensitive) == 0)
            return &port;
    }
    return nullptr;
}

QStringList portNames(const NodeSpec* spec, bool output)
{
    QStringList names;
    if (!spec)
        return names;
    for (const auto& port : (output ? spec->outputs : spec->inputs))
        names.append(port.name.isEmpty() ? QStringLiteral("#%1").arg(port.index) : port.name);
    return names;
}

QString sanitizeId(const QString& raw)
{
    QString id;
    for (const QChar c : raw) {
        if (c.isLetterOrNumber())
            id += c.toLower();
        else if (c == QLatin1Char('_') || c == QLatin1Char('-'))
            id += QLatin1Char('_');
    }
    if (id.isEmpty())
        id = QStringLiteral("node");
    if (id.at(0).isDigit())
        id.prepend(QLatin1Char('n'));
    return id;
}

bool coerceStrictParam(const ParamSpec& spec, const QJsonValue& value, QJsonValue& out, QString& error)
{
    if (spec.typeId.contains(QLatin1String("Decimal"), Qt::CaseInsensitive)) {
        double number = 0;
        if (value.isDouble()) {
            number = value.toDouble();
        } else if (value.isBool()) {
            number = value.toBool() ? 1.0 : 0.0;
        } else if (value.isString()) {
            bool ok = false;
            number = value.toString().trimmed().toDouble(&ok);
            if (!ok) {
                error = QStringLiteral("'%1' 不是数字").arg(value.toString());
                return false;
            }
        } else {
            error = QStringLiteral("需要数字");
            return false;
        }
        out = number;
        return true;
    }

    if (spec.typeId.contains(QLatin1String("Boolean"), Qt::CaseInsensitive)) {
        if (value.isBool()) {
            out = value;
            return true;
        }
        if (value.isDouble()) {
            out = value.toDouble() != 0.0;
            return true;
        }
        if (value.isString()) {
            const QString text = value.toString().trimmed().toLower();
            if (text == QLatin1String("true") || text == QLatin1String("1")) {
                out = true;
                return true;
            }
            if (text == QLatin1String("false") || text == QLatin1String("0")) {
                out = false;
                return true;
            }
        }
        error = QStringLiteral("需要 true/false");
        return false;
    }

    if (spec.typeId.contains(QLatin1String("Text"), Qt::CaseInsensitive)) {
        QString text;
        if (value.isString())
            text = value.toString();
        else if (value.isBool())
            text = value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
        else if (value.isDouble())
            text = QString::number(value.toDouble(), 'g', 10);
        else {
            error = QStringLiteral("需要字符串");
            return false;
        }
        if (!spec.options.isEmpty()) {
            if (text.startsWith(QLatin1Char('@'))) {
                bool ok = false;
                const int index = text.mid(1).toInt(&ok);
                if (!ok || index < 0 || index >= spec.options.size()) {
                    error = QStringLiteral("选项序号越界: %1").arg(text);
                    return false;
                }
                text = spec.options.at(index);
            } else if (!spec.options.contains(text)) {
                error = QStringLiteral("不是合法选项: '%1'").arg(text);
                return false;
            }
        }
        out = text;
        return true;
    }

    // ROI / Mat / Json 等结构化参数原样透传, 由节点自己解释
    out = value;
    return true;
}

// "@1" 与选项文本是同一个值的两种写法, 比对前统一成选项文本
QJsonValue canonicalValue(const ParamSpec* spec, const QJsonValue& value)
{
    if (!spec || spec->options.isEmpty() || !value.isString())
        return value;
    const QString text = value.toString();
    if (!text.startsWith(QLatin1Char('@')))
        return value;
    bool ok = false;
    const int index = text.mid(1).toInt(&ok);
    if (!ok || index < 0 || index >= spec->options.size())
        return value;
    return spec->options.at(index);
}

// 宽松包装: 目录里的 type_id 只是提示, 存档里同一参数可能带数组(多值 decimal)、
// 空值或动态选项。转换失败时保留原值并给出警告, 由节点自己的 fromJson 解释。
QString coerceParam(const ParamSpec& spec, const QJsonValue& value, QJsonValue& out)
{
    out = value;
    if (value.isNull() || value.isUndefined() || value.isArray() || value.isObject())
        return QString();
    QJsonValue strict;
    QString error;
    if (coerceStrictParam(spec, value, strict, error)) {
        out = strict;
        return QString();
    }
    return error;
}

QString portReference(const QJsonObject& connection, bool output, const NodeSpec* spec)
{
    const QString name = connection.value(output ? QStringLiteral("out_name")
                                                 : QStringLiteral("in_name")).toString();
    const int index = connection.value(output ? QStringLiteral("out_index")
                                              : QStringLiteral("in_index")).toInt();
    if (!name.isEmpty() && (!spec || resolvePort(spec, output, name) != nullptr))
        return name;
    if (spec) {
        // 旧存档没有端口稳定名: 借目录把序号翻回名字, IR 才好读也好改
        for (const auto& port : (output ? spec->outputs : spec->inputs)) {
            if (port.index == index && !port.name.isEmpty())
                return port.name;
        }
    }
    return QString::number(index);
}

} // namespace

QJsonObject Diagnostic::toJson() const
{
    QJsonObject object;
    object[QStringLiteral("path")] = path;
    object[QStringLiteral("code")] = code;
    object[QStringLiteral("message")] = message;
    if (!allowed.isEmpty()) {
        QJsonArray array;
        for (const auto& item : allowed)
            array.append(item);
        object[QStringLiteral("allowed")] = array;
    }
    if (isWarning)
        object[QStringLiteral("warning")] = true;
    return object;
}

BuildResult FlowCompiler::build(const QJsonObject& ir)
{
    BuildResult result;
    auto& diagnostics = result.diagnostics;
    const auto addError = [&diagnostics](const QString& path, const QString& code,
                                         const QString& message,
                                         const QStringList& allowed = QStringList()) {
        Diagnostic diagnostic;
        diagnostic.path = path;
        diagnostic.code = code;
        diagnostic.message = message;
        diagnostic.allowed = allowed;
        diagnostics.append(diagnostic);
    };
    const auto addWarning = [&diagnostics](const QString& path, const QString& code,
                                           const QString& message) {
        Diagnostic diagnostic;
        diagnostic.path = path;
        diagnostic.code = code;
        diagnostic.message = message;
        diagnostic.isWarning = true;
        diagnostics.append(diagnostic);
    };

    const QJsonObject nodesObject = ir.value(QStringLiteral("nodes")).toObject();
    if (nodesObject.isEmpty()) {
        addError(QStringLiteral("/nodes"), QStringLiteral("MISSING_NODES"),
                 QStringLiteral("nodes 为空: 流程至少需要一个 Start 和一个处理节点"));
        result.hasErrors = true;
        return result;
    }

    QVector<NodePlan> plans;
    QHash<QString, int> planIndex;
    QMap<QString, int> typeCounter;

    for (auto it = nodesObject.constBegin(); it != nodesObject.constEnd(); ++it) {
        const QString irId = it.key();
        const QString path = QStringLiteral("/nodes/%1").arg(irId);
        if (!it.value().isObject()) {
            addError(path, QStringLiteral("INVALID_NODE"),
                     QStringLiteral("节点必须写成 {type: ..., params: {...}}"));
            continue;
        }
        const QJsonObject nodeObject = it.value().toObject();
        const QString type = nodeObject.value(QStringLiteral("type")).toString();
        if (type.isEmpty()) {
            addError(path + QStringLiteral("/type"), QStringLiteral("MISSING_TYPE"),
                     QStringLiteral("节点缺少 type"));
            continue;
        }
        const NodeSpec* spec = _catalog.byType(type);
        if (!spec) {
            QStringList suggestions;
            for (const auto* candidate : _catalog.all()) {
                if (candidate->saveName.contains(type, Qt::CaseInsensitive) ||
                    type.contains(candidate->saveName, Qt::CaseInsensitive))
                    suggestions.append(candidate->saveName);
            }
            if (suggestions.size() > 20)
                suggestions = suggestions.mid(0, 20);
            addError(path + QStringLiteral("/type"), QStringLiteral("UNKNOWN_TYPE"),
                     QStringLiteral("未知节点类型 '%1'").arg(type), suggestions);
            continue;
        }

        NodePlan plan;
        plan.irId = irId;
        plan.saveName = spec->saveName;
        plan.spec = spec;
        plan.index = typeCounter[spec->saveName]++;

        const QJsonObject params = nodeObject.value(QStringLiteral("params")).toObject();
        for (auto pit = params.constBegin(); pit != params.constEnd(); ++pit) {
            const QString paramPath = path + QStringLiteral("/params/") + pit.key();
            const ParamSpec* paramSpec = spec->param(pit.key());
            if (!paramSpec) {
                // Function/FunctionBlock 等节点的端口与参数由 FunctionFormat 运行时展开,
                // 目录里的静态实例看不到, 原值保留
                addWarning(paramPath, QStringLiteral("DYNAMIC_PARAM"),
                           QStringLiteral("%1 的 '%2' 不在静态目录中, 按原值保留(可能是动态参数)").
                           arg(spec->saveName, pit.key()));
                plan.params.insert(pit.key(), pit.value());
                continue;
            }
            QJsonValue coerced;
            const QString coercionWarning = coerceParam(*paramSpec, pit.value(), coerced);
            if (!coercionWarning.isEmpty()) {
                addWarning(paramPath, QStringLiteral("VALUE_NOT_COERCED"),
                           QStringLiteral("%1: %2, 按原值保留").
                           arg(paramSpec->name, coercionWarning));
            }
            plan.params.insert(paramSpec->name, coerced);
        }

        const QJsonValue positionValue = nodeObject.value(QStringLiteral("position"));
        if (positionValue.isObject()) {
            const auto position = positionValue.toObject();
            if (position.contains(QStringLiteral("x")) && position.contains(QStringLiteral("y")))
                plan.position = position;
        }

        planIndex.insert(irId, plans.size());
        plans.append(plan);
    }

    bool hasStart = false;
    for (const auto& plan : plans)
        hasStart = hasStart || plan.saveName == QLatin1String("Start");
    if (!hasStart)
        addError(QStringLiteral("/nodes"), QStringLiteral("MISSING_START"),
                 QStringLiteral("流程必须包含一个 Start 节点"));

    // ---------------- 连线 ----------------
    QVector<WirePlan> wires;
    QSet<QString> usedInputs;
    const QJsonValue wiresValue = ir.value(QStringLiteral("wires"));
    if (!wiresValue.isUndefined() && !wiresValue.isArray()) {
        addError(QStringLiteral("/wires"), QStringLiteral("INVALID_WIRES"),
                 QStringLiteral("wires 必须是数组: [\"a.Out -> b.In\", ...]"));
    }
    const QJsonArray wiresArray = wiresValue.toArray();
    for (int i = 0; i < wiresArray.size(); ++i) {
        const QString path = QStringLiteral("/wires/%1").arg(i);
        const QJsonValue item = wiresArray.at(i);
        QString fromReference;
        QString toReference;
        bool forcedVirtual = false;
        if (item.isString()) {
            const QString text = item.toString();
            const int arrow = text.indexOf(QStringLiteral("->"));
            if (arrow < 0) {
                addError(path, QStringLiteral("INVALID_WIRE"),
                         QStringLiteral("连线要写成 '来源.端口 -> 目标.端口'"));
                continue;
            }
            fromReference = text.left(arrow).trimmed();
            toReference = text.mid(arrow + 2).trimmed();
        } else if (item.isObject()) {
            const auto object = item.toObject();
            fromReference = object.value(QStringLiteral("from")).toString().trimmed();
            toReference = object.value(QStringLiteral("to")).toString().trimmed();
            forcedVirtual = object.value(QStringLiteral("virtual")).toBool(false);
        } else {
            addError(path, QStringLiteral("INVALID_WIRE"),
                     QStringLiteral("连线只能是字符串或 {from, to, virtual}"));
            continue;
        }

        const int fromDot = fromReference.lastIndexOf(QLatin1Char('.'));
        const int toDot = toReference.lastIndexOf(QLatin1Char('.'));
        if (fromDot <= 0 || toDot <= 0) {
            addError(path, QStringLiteral("INVALID_WIRE"),
                     QStringLiteral("端口引用缺少节点或端口: '%1' / '%2'").
                     arg(fromReference, toReference));
            continue;
        }
        const QString fromId = fromReference.left(fromDot);
        const QString toId = toReference.left(toDot);
        if (!planIndex.contains(fromId)) {
            addError(path + QStringLiteral("/from"), QStringLiteral("UNKNOWN_NODE"),
                     QStringLiteral("连线引用了不存在的节点 '%1'").arg(fromId));
            continue;
        }
        if (!planIndex.contains(toId)) {
            addError(path + QStringLiteral("/to"), QStringLiteral("UNKNOWN_NODE"),
                     QStringLiteral("连线引用了不存在的节点 '%1'").arg(toId));
            continue;
        }

        const NodePlan& fromPlan = plans.at(planIndex.value(fromId));
        const NodePlan& toPlan = plans.at(planIndex.value(toId));
        const QString fromPortRef = fromReference.mid(fromDot + 1);
        const QString toPortRef = toReference.mid(toDot + 1);
        bool fromNumeric = false;
        bool toNumeric = false;
        const int fromNumber = fromPortRef.toInt(&fromNumeric);
        const int toNumber = toPortRef.toInt(&toNumeric);

        const PortSpec* outPort = resolvePort(fromPlan.spec, true, fromPortRef);
        const PortSpec* inPort = resolvePort(toPlan.spec, false, toPortRef);

        WirePlan wire;
        if (outPort) {
            wire.outName = outPort->name;
            wire.outIndex = outPort->index;
        } else if (fromNumeric) {
            // 动态端口节点(Function/FunctionBlock/Compose 等)的端口由参数决定,
            // 目录里的静态实例看不到, 按序号原样透传
            wire.outIndex = fromNumber;
            addWarning(path + QStringLiteral("/from"), QStringLiteral("DYNAMIC_PORT"),
                       QStringLiteral("%1 的端口 '%2' 不在目录中, 按序号保留(动态端口)").
                       arg(fromPlan.saveName, fromPortRef));
        } else {
            addError(path + QStringLiteral("/from"), QStringLiteral("UNKNOWN_PORT"),
                     QStringLiteral("%1 没有输出端口 '%2'").arg(fromPlan.saveName, fromPortRef),
                     portNames(fromPlan.spec, true));
            continue;
        }

        if (inPort) {
            wire.inName = inPort->name;
            wire.inIndex = inPort->index;
        } else if (toNumeric) {
            wire.inIndex = toNumber;
            addWarning(path + QStringLiteral("/to"), QStringLiteral("DYNAMIC_PORT"),
                       QStringLiteral("%1 的端口 '%2' 不在目录中, 按序号保留(动态端口)").
                       arg(toPlan.saveName, toPortRef));
        } else {
            addError(path + QStringLiteral("/to"), QStringLiteral("UNKNOWN_PORT"),
                     QStringLiteral("%1 没有输入端口 '%2'").arg(toPlan.saveName, toPortRef),
                     portNames(toPlan.spec, false));
            continue;
        }

        if (outPort && inPort && !typesConvertible(outPort->type, inPort->type)) {
            // 类型不匹配只报警告: 存档里已存在的连线由 validate_flow 做最终判定
            addWarning(path, QStringLiteral("TYPE_MISMATCH"),
                       QStringLiteral("%1.%2(%3) 连到 %4.%5(%6), 类型不直接兼容").
                       arg(fromPlan.saveName, outPort->name, outPort->type,
                           toPlan.saveName, inPort->name, inPort->type));
        }

        const QString inputKey = QStringLiteral("%1/%2").arg(toId).arg(wire.inIndex);
        if (usedInputs.contains(inputKey)) {
            addError(path + QStringLiteral("/to"), QStringLiteral("INPUT_ALREADY_CONNECTED"),
                     QStringLiteral("%1 的输入端口 #%2 已经有一条连线(一个输入口只允许一条)").
                     arg(toPlan.saveName).arg(wire.inIndex));
            continue;
        }
        usedInputs.insert(inputKey);

        wire.from = planIndex.value(fromId);
        wire.to = planIndex.value(toId);
        wire.forcedVirtual = forcedVirtual;
        wires.append(wire);
    }

    result.hasErrors = std::any_of(diagnostics.cbegin(), diagnostics.cend(),
                                   [](const Diagnostic& diagnostic) {
                                       return !diagnostic.isWarning;
                                   });
    if (result.hasErrors)
        return result;

    // ---------------- 布局与线程 ----------------
    QVector<int> depth(plans.size(), 0);
    QVector<int> state(plans.size(), 0);
    std::function<int(int)> computeDepth = [&](int index) -> int {
        if (state.at(index) == 2)
            return depth.at(index);
        if (state.at(index) == 1)
            return 0;
        state[index] = 1;
        int value = 0;
        for (const auto& wire : wires) {
            if (wire.to == index)
                value = std::max(value, computeDepth(wire.from) + 1);
        }
        state[index] = 2;
        depth[index] = value;
        return value;
    };
    for (int i = 0; i < plans.size(); ++i)
        computeDepth(i);

    QMap<int, int> rowsInColumn;
    for (int i = 0; i < plans.size(); ++i) {
        plans[i].depth = depth.at(i);
        plans[i].row = rowsInColumn[depth.at(i)]++;
    }

    QVector<int> threadOf(plans.size(), -1);
    for (int i = 0; i < plans.size(); ++i) {
        if (plans.at(i).saveName != QLatin1String("Start"))
            continue;
        threadOf[i] = i;
        QVector<int> stack{i};
        while (!stack.isEmpty()) {
            const int current = stack.takeLast();
            for (const auto& wire : wires) {
                if (wire.from != current)
                    continue;
                if (threadOf.at(wire.to) == -1) {
                    threadOf[wire.to] = i;
                    stack.append(wire.to);
                }
            }
        }
    }

    for (auto& wire : wires) {
        wire.isVirtual = wire.forcedVirtual;
        if (wire.isVirtual)
            continue;
        const int fromThread = threadOf.at(wire.from);
        const int toThread = threadOf.at(wire.to);
        if (fromThread < 0 || toThread < 0 || fromThread == toThread)
            continue;
        if (plans.at(wire.from).saveName == QLatin1String("Start")) {
            // Start 出边必须是实线, 否则该线程根本不会执行
            addWarning(QStringLiteral("/wires"),
                       QStringLiteral("CROSS_THREAD_START"),
                       QStringLiteral("%1 的 Start 出边指向已归属另一线程的节点 %2, 请拆分流程").
                       arg(plans.at(wire.from).irId, plans.at(wire.to).irId));
        } else {
            wire.isVirtual = true;
        }
    }

    // ---------------- 生成 .flow ----------------
    QVector<QString> nodeUuids;
    nodeUuids.reserve(plans.size());
    for (int i = 0; i < plans.size(); ++i)
        nodeUuids.append(newUuid());

    QJsonArray nodeArray;
    for (int i = 0; i < plans.size(); ++i) {
        const auto& plan = plans.at(i);

        QJsonArray inputs;
        for (auto it = plan.params.constBegin(); it != plan.params.constEnd(); ++it) {
            const ParamSpec* paramSpec = plan.spec->param(it.key());
            QJsonObject param;
            if (paramSpec) {
                param = paramSpec->raw;
                param.remove(QStringLiteral("options"));
                param.remove(QStringLiteral("is_input"));
            } else {
                param[QStringLiteral("name")] = it.key();
                param[QStringLiteral("flag")] = 0;
                param[QStringLiteral("visible")] = true;
            }
            param[QStringLiteral("data")] = it.value();
            inputs.append(param);
        }

        QJsonObject information;
        information[QStringLiteral("save_name")] = plan.saveName;
        information[QStringLiteral("name")] = plan.saveName;
        information[QStringLiteral("caption")] = plan.spec->caption;
        information[QStringLiteral("description")] = plan.spec->description;
        information[QStringLiteral("comment")] = QString();
        information[QStringLiteral("execute_flag")] = 1;
        information[QStringLiteral("node_level")] = 0;
        information[QStringLiteral("inputs")] = inputs;
        information[QStringLiteral("outputs")] = QJsonArray();

        QJsonObject model;
        model[QStringLiteral("name")] = plan.saveName;
        model[QStringLiteral("index")] = plan.index;
        model[QStringLiteral("information")] = information;

        QJsonObject position;
        if (!plan.position.isEmpty()) {
            position = plan.position;
        } else {
            position[QStringLiteral("x")] = 60.0 + plan.depth * 240.0;
            position[QStringLiteral("y")] = 120.0 + plan.row * 160.0;
        }

        QJsonObject node;
        node[QStringLiteral("id")] = nodeUuids.at(i);
        node[QStringLiteral("model")] = model;
        node[QStringLiteral("position")] = position;
        nodeArray.append(node);
    }

    QJsonArray connectionArray;
    for (const auto& wire : wires) {
        QJsonObject connection;
        connection[QStringLiteral("id")] = newUuid();
        connection[QStringLiteral("is_virtual")] = wire.isVirtual;
        connection[QStringLiteral("in_id")] = nodeUuids.at(wire.to);
        connection[QStringLiteral("in_index")] = wire.inIndex;
        if (!wire.inName.isEmpty())
            connection[QStringLiteral("in_name")] = wire.inName;
        connection[QStringLiteral("out_id")] = nodeUuids.at(wire.from);
        connection[QStringLiteral("out_index")] = wire.outIndex;
        if (!wire.outName.isEmpty())
            connection[QStringLiteral("out_name")] = wire.outName;
        connectionArray.append(connection);
    }

    QJsonObject flow;
    flow[QStringLiteral("version")] = _catalog.version().isEmpty()
                                          ? QStringLiteral("6.2.4.0506")
                                          : _catalog.version();
    flow[QStringLiteral("clients")] = QJsonObject();
    flow[QStringLiteral("nodes")] = nodeArray;
    flow[QStringLiteral("connections")] = connectionArray;
    result.flow = flow;
    return result;
}

QVector<Diagnostic> FlowCompiler::check(const QJsonObject& ir)
{
    return build(ir).diagnostics;
}

bool FlowCompiler::toIr(const QJsonObject& flow, const QString& flowName, QJsonObject& ir,
                        QString& error) const
{
    const QJsonArray nodesArray = flow.value(QStringLiteral("nodes")).toArray();
    if (nodesArray.isEmpty()) {
        error = QStringLiteral(".flow 中没有节点");
        return false;
    }

    QHash<QString, QString> irIdByNodeId;
    QHash<QString, QString> saveNameByIrId;
    QSet<QString> used;
    QJsonObject irNodes;

    for (const auto& value : nodesArray) {
        const auto node = value.toObject();
        const QString nodeId = node.value(QStringLiteral("id")).toString();
        const auto model = node.value(QStringLiteral("model")).toObject();
        const auto information = model.value(QStringLiteral("information")).toObject();

        QString saveName = information.value(QStringLiteral("save_name")).toString();
        if (saveName.isEmpty())
            saveName = model.value(QStringLiteral("save_name")).toString();
        if (saveName.isEmpty())
            saveName = model.value(QStringLiteral("name")).toString();
        if (saveName.isEmpty()) {
            error = QStringLiteral("节点 %1 没有节点类型").arg(nodeId);
            return false;
        }

        // 存档里可能是本地化名(中文界面保存的节点), 统一归一化成 save_name
        const NodeSpec* spec = _catalog.byType(saveName);
        if (spec)
            saveName = spec->saveName;

        const QString base = sanitizeId(saveName);
        QString irId = base;
        int suffix = 2;
        // 补零: IR 键在 QJsonObject 里按字典序排列, 不补零会让 function_10 排到 function_2 前面,
        // 重建后的节点顺序与存档不一致, 同类型节点的连线会被张冠李戴
        while (used.contains(irId))
            irId = base + QStringLiteral("_") + QStringLiteral("%1").arg(suffix++, 3, 10, QLatin1Char('0'));
        used.insert(irId);
        irIdByNodeId.insert(nodeId, irId);
        saveNameByIrId.insert(irId, saveName);

        QJsonObject nodeIr;
        nodeIr[QStringLiteral("type")] = saveName;

        QJsonObject params;
        const auto inputs = information.value(QStringLiteral("inputs")).toArray();
        for (const auto& inputValue : inputs) {
            const auto param = inputValue.toObject();
            if (!param.contains(QStringLiteral("data")))
                continue;
            const QString name = param.value(QStringLiteral("name")).toString();
            if (name.isEmpty())
                continue;
            if (spec) {
                const ParamSpec* paramSpec = spec->param(name);
                if (paramSpec && paramSpec->data == param.value(QStringLiteral("data")))
                    continue;
            }
            params[name] = param.value(QStringLiteral("data"));
        }
        if (!params.isEmpty())
            nodeIr[QStringLiteral("params")] = params;
        irNodes[irId] = nodeIr;
    }

    QJsonArray wires;
    for (const auto& value : flow.value(QStringLiteral("connections")).toArray()) {
        const auto connection = value.toObject();
        const QString fromId = irIdByNodeId.value(connection.value(QStringLiteral("out_id")).toString());
        const QString toId = irIdByNodeId.value(connection.value(QStringLiteral("in_id")).toString());
        if (fromId.isEmpty() || toId.isEmpty())
            continue;
        const NodeSpec* fromSpec = _catalog.byType(saveNameByIrId.value(fromId));
        const NodeSpec* toSpec = _catalog.byType(saveNameByIrId.value(toId));
        const QString fromPort = portReference(connection, true, fromSpec);
        const QString toPort = portReference(connection, false, toSpec);
        const QString text = QStringLiteral("%1.%2 -> %3.%4").arg(fromId, fromPort, toId, toPort);
        if (connection.value(QStringLiteral("is_virtual")).toBool(false)) {
            QJsonObject wire;
            wire[QStringLiteral("from")] = QStringLiteral("%1.%2").arg(fromId, fromPort);
            wire[QStringLiteral("to")] = QStringLiteral("%1.%2").arg(toId, toPort);
            wire[QStringLiteral("virtual")] = true;
            wires.append(wire);
        } else {
            wires.append(text);
        }
    }

    QJsonObject document;
    document[QStringLiteral("version")] = 1;
    document[QStringLiteral("flow")] = flowName;
    document[QStringLiteral("nodes")] = irNodes;
    document[QStringLiteral("wires")] = wires;
    ir = document;
    return true;
}

QJsonObject FlowCompiler::normalize(const QJsonObject& flow) const
{
    struct Record
    {
        QString id;
        QString saveName;
        QJsonObject params;
    };

    QVector<Record> records;
    for (const auto& value : flow.value(QStringLiteral("nodes")).toArray()) {
        const auto node = value.toObject();
        const auto model = node.value(QStringLiteral("model")).toObject();
        const auto information = model.value(QStringLiteral("information")).toObject();
        Record record;
        record.id = node.value(QStringLiteral("id")).toString();
        record.saveName = information.value(QStringLiteral("save_name")).toString();
        if (record.saveName.isEmpty())
            record.saveName = model.value(QStringLiteral("save_name")).toString();
        if (record.saveName.isEmpty())
            record.saveName = model.value(QStringLiteral("name")).toString();

        const NodeSpec* spec = _catalog.byType(record.saveName);
        if (spec)
            record.saveName = spec->saveName;
        for (const auto& inputValue : information.value(QStringLiteral("inputs")).toArray()) {
            const auto param = inputValue.toObject();
            if (!param.contains(QStringLiteral("data")))
                continue;
            const QString name = param.value(QStringLiteral("name")).toString();
            const ParamSpec* paramSpec = spec ? spec->param(name) : nullptr;
            const QJsonValue value = canonicalValue(paramSpec, param.value(QStringLiteral("data")));
            if (paramSpec && canonicalValue(paramSpec, paramSpec->data) == value)
                continue;
            record.params[name] = value;
        }
        records.append(record);
    }

    QJsonObject nodes;
    QMap<QString, int> occurrences;
    QHash<QString, QString> keyByNodeId;
    for (const auto& record : records) {
        const QString key = QStringLiteral("%1#%2")
                                .arg(record.saveName)
                                .arg(occurrences[record.saveName]++);
        keyByNodeId.insert(record.id, key);
        nodes[key] = record.params;
    }

    QStringList wires;
    for (const auto& value : flow.value(QStringLiteral("connections")).toArray()) {
        const auto connection = value.toObject();
        const QString fromKey = keyByNodeId.value(connection.value(QStringLiteral("out_id")).toString());
        const QString toKey = keyByNodeId.value(connection.value(QStringLiteral("in_id")).toString());
        if (fromKey.isEmpty() || toKey.isEmpty())
            continue;
        wires.append(QStringLiteral("%1.#%2 -> %3.#%4")
                     .arg(fromKey)
                     .arg(connection.value(QStringLiteral("out_index")).toInt())
                     .arg(toKey)
                     .arg(connection.value(QStringLiteral("in_index")).toInt()));
    }
    wires.sort();

    QJsonArray wireArray;
    for (const auto& wire : wires)
        wireArray.append(wire);

    QJsonObject normalized;
    normalized[QStringLiteral("nodes")] = nodes;
    normalized[QStringLiteral("wires")] = wireArray;
    return normalized;
}

bool FlowCompiler::readJsonFile(const QString& path, QJsonObject& object, QString& error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("无法读取 %1").arg(path);
        return false;
    }
    QJsonParseError parseError{};
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        error = QStringLiteral("%1 不是合法 JSON: %2 (offset %3)")
                    .arg(path, parseError.errorString())
                    .arg(parseError.offset);
        return false;
    }
    object = document.object();
    return true;
}

bool FlowCompiler::writeJsonFile(const QJsonObject& object, const QString& path, QString& error)
{
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        error = QStringLiteral("无法写入 %1").arg(path);
        return false;
    }
    const QByteArray payload = QJsonDocument(object).toJson(QJsonDocument::Indented);
    if (file.write(payload) != payload.size() || !file.commit()) {
        error = QStringLiteral("写入失败 %1").arg(path);
        return false;
    }
    return true;
}
