#include "FlowSourceTools.h"

#include "catalog.h"
#include "compiler.h"
#include "flowsrcparser.h"
#include "../FlowCLI/flowtoolddefs.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>

namespace {

QJsonObject failure(const QString& error)
{
    QJsonObject result;
    result[QStringLiteral("ok")] = false;
    result[QStringLiteral("error")] = error;
    return result;
}

// catalog.json 由 `MVisionFlowSystem.exe --dump-catalog` 导出, 是节点能力的唯一真相源。
// 部署环境它就在 exe 旁边; 开发环境在源码树的 Bin/ 下, 所以向上找几层。
QString findCatalogFile()
{
    const QString fromEnvironment = qEnvironmentVariable("FLOWC_CATALOG");
    if (!fromEnvironment.isEmpty() && QFileInfo::exists(fromEnvironment))
        return fromEnvironment;

    QDir dir(QCoreApplication::applicationDirPath());
    for (int depth = 0; depth < 6; ++depth) {
        const QString besideExe = dir.filePath(QStringLiteral("catalog.json"));
        if (QFileInfo::exists(besideExe))
            return besideExe;
        const QString inBin = dir.filePath(QStringLiteral("Bin/catalog.json"));
        if (QFileInfo::exists(inBin))
            return inBin;
        if (!dir.cdUp())
            break;
    }
    return QString();
}

bool loadCatalog(Catalog& catalog, QString& error)
{
    const QString path = findCatalogFile();
    if (path.isEmpty()) {
        error = QStringLiteral("找不到 catalog.json: 环境变量 FLOWC_CATALOG 未设置, "
                               "程序目录及其上级也没有该文件。用 "
                               "`MVisionFlowSystem.exe --dump-catalog <path>` 重新导出。");
        return false;
    }
    return catalog.load(path, error);
}

bool readTextFile(const QString& path, QString& text, QString& error)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("无法读取 %1").arg(path);
        return false;
    }
    text = QString::fromUtf8(file.readAll());
    return true;
}

// source / path 二选一: 模型短流程直接内联写, 长流程先 flow_read 再改文件
bool obtainSource(const QJsonObject& args, QString& text, QString& error)
{
    const QString inlineSource = args.value(QStringLiteral("source")).toString();
    if (!inlineSource.trimmed().isEmpty()) {
        text = inlineSource;
        return true;
    }
    const QString path = args.value(QStringLiteral("path")).toString();
    if (path.isEmpty()) {
        error = QStringLiteral("缺少 source 或 path: 传内联的 .flowsrc 文本, 或已存在文件的路径");
        return false;
    }
    return readTextFile(path, text, error);
}

bool parseSource(const QString& text, QJsonObject& ir, QString& error)
{
    QJsonValue parsed;
    if (!FlowSrcParser::parse(text, parsed, error))
        return false;
    if (!parsed.isObject()) {
        error = QStringLiteral("顶层必须是一个映射 { nodes: {...}, wires: [...] }");
        return false;
    }
    ir = parsed.toObject();
    return true;
}

QJsonArray diagnosticsToJson(const QVector<Diagnostic>& diagnostics)
{
    QJsonArray array;
    for (const auto& diagnostic : diagnostics)
        array.append(diagnostic.toJson());
    return array;
}

int countWarnings(const QVector<Diagnostic>& diagnostics)
{
    int count = 0;
    for (const auto& diagnostic : diagnostics) {
        if (diagnostic.isWarning)
            ++count;
    }
    return count;
}

} // namespace

QJsonObject FlowSourceTools::catalog(const QJsonObject& args)
{
    Catalog catalog;
    QString error;
    if (!loadCatalog(catalog, error))
        return failure(error);

    const QString type = args.value(QStringLiteral("type")).toString().trimmed();
    if (!type.isEmpty()) {
        const NodeSpec* spec = catalog.byType(type);
        if (!spec) {
            QJsonObject result = failure(QStringLiteral("未知节点类型 '%1'").arg(type));
            QStringList known;
            for (const auto* candidate : catalog.all())
                known.append(candidate->saveName);
            known.sort();
            result[QStringLiteral("allowed")] = QJsonArray::fromStringList(known);
            return result;
        }
        QJsonObject node;
        node[QStringLiteral("save_name")] = spec->saveName;
        node[QStringLiteral("caption")] = spec->caption;
        node[QStringLiteral("category")] = spec->category;
        node[QStringLiteral("description")] = spec->description;
        QJsonArray inputs;
        for (const auto& port : spec->inputs) {
            QJsonObject object;
            object[QStringLiteral("name")] = port.name;
            object[QStringLiteral("caption")] = port.caption;
            object[QStringLiteral("type")] = port.type;
            inputs.append(object);
        }
        QJsonArray outputs;
        for (const auto& port : spec->outputs) {
            QJsonObject object;
            object[QStringLiteral("name")] = port.name;
            object[QStringLiteral("caption")] = port.caption;
            object[QStringLiteral("type")] = port.type;
            outputs.append(object);
        }
        QJsonArray params;
        for (const auto& param : spec->params) {
            if (!param.isInput)
                continue;
            QJsonObject object;
            object[QStringLiteral("name")] = param.name;
            object[QStringLiteral("display_name")] = param.displayName;
            object[QStringLiteral("type")] = param.typeId;
            object[QStringLiteral("default")] = param.data;
            if (!param.options.isEmpty())
                object[QStringLiteral("options")] = QJsonArray::fromStringList(param.options);
            params.append(object);
        }
        node[QStringLiteral("inputs")] = inputs;
        node[QStringLiteral("outputs")] = outputs;
        node[QStringLiteral("params")] = params;

        QJsonObject result;
        result[QStringLiteral("ok")] = true;
        result[QStringLiteral("node")] = node;
        return result;
    }

    const QString keyword = args.value(QStringLiteral("keyword")).toString().trimmed();
    const bool includeParams = args.value(QStringLiteral("include_params")).toBool(false);
    QJsonArray nodes;
    for (const auto* spec : catalog.all()) {
        if (!keyword.isEmpty()
            && !spec->saveName.contains(keyword, Qt::CaseInsensitive)
            && !spec->caption.contains(keyword, Qt::CaseInsensitive)
            && !spec->category.contains(keyword, Qt::CaseInsensitive)) {
            continue;
        }
        QJsonObject node;
        node[QStringLiteral("save_name")] = spec->saveName;
        node[QStringLiteral("caption")] = spec->caption;
        node[QStringLiteral("category")] = spec->category;
        if (includeParams) {
            QStringList inputNames;
            for (const auto& port : spec->inputs)
                inputNames.append(port.name);
            QStringList outputNames;
            for (const auto& port : spec->outputs)
                outputNames.append(port.name);
            node[QStringLiteral("inputs")] = QJsonArray::fromStringList(inputNames);
            node[QStringLiteral("outputs")] = QJsonArray::fromStringList(outputNames);
        }
        nodes.append(node);
    }

    QJsonObject result;
    result[QStringLiteral("ok")] = true;
    result[QStringLiteral("count")] = nodes.size();
    result[QStringLiteral("nodes")] = nodes;
    return result;
}

QJsonObject FlowSourceTools::read(const QJsonObject& args)
{
    const QString path = args.value(QStringLiteral("path")).toString();
    if (path.isEmpty())
        return failure(QStringLiteral("缺少 path: 要反编译的 .flow 文件路径"));

    Catalog catalog;
    QString error;
    if (!loadCatalog(catalog, error))
        return failure(error);

    QJsonObject flow;
    if (!FlowCompiler::readJsonFile(path, flow, error))
        return failure(error);

    FlowCompiler compiler(catalog);
    QJsonObject ir;
    if (!compiler.toIr(flow, QFileInfo(path).completeBaseName(), ir, error))
        return failure(error);

    QString source = FlowSrcParser::write(ir);
    // 大流程反编译后可能几万字, 直接整段塞回上下文会挤掉真正要改的部分
    constexpr int kMaxSourceChars = 400000;
    bool truncated = false;
    if (source.size() > kMaxSourceChars) {
        source.truncate(kMaxSourceChars);
        truncated = true;
    }

    QJsonObject result;
    result[QStringLiteral("ok")] = true;
    result[QStringLiteral("path")] = path;
    result[QStringLiteral("nodes")] = ir.value(QStringLiteral("nodes")).toObject().size();
    result[QStringLiteral("source")] = source;
    if (truncated)
        result[QStringLiteral("truncated")] = true;
    return result;
}

QJsonObject FlowSourceTools::check(const QJsonObject& args)
{
    QString text;
    QString error;
    if (!obtainSource(args, text, error))
        return failure(error);

    Catalog catalog;
    if (!loadCatalog(catalog, error))
        return failure(error);

    QJsonObject ir;
    if (!parseSource(text, ir, error))
        return failure(error);

    FlowCompiler compiler(catalog);
    const BuildResult built = compiler.build(ir);

    QJsonObject result;
    result[QStringLiteral("ok")] = !built.hasErrors;
    result[QStringLiteral("error_count")] = static_cast<int>(built.diagnostics.size()) - countWarnings(built.diagnostics);
    result[QStringLiteral("warning_count")] = countWarnings(built.diagnostics);
    result[QStringLiteral("diagnostics")] = diagnosticsToJson(built.diagnostics);
    return result;
}

QJsonObject FlowSourceTools::build(const QJsonObject& args)
{
    QString text;
    QString error;
    if (!obtainSource(args, text, error))
        return failure(error);

    Catalog catalog;
    if (!loadCatalog(catalog, error))
        return failure(error);

    QJsonObject ir;
    if (!parseSource(text, ir, error))
        return failure(error);

    FlowCompiler compiler(catalog);
    const BuildResult built = compiler.build(ir);
    if (built.hasErrors) {
        QJsonObject result = failure(QStringLiteral("流程有错误, 未生成文件"));
        result[QStringLiteral("diagnostics")] = diagnosticsToJson(built.diagnostics);
        return result;
    }

    QString target = args.value(QStringLiteral("out_path")).toString();
    if (target.isEmpty()) {
        target = args.value(QStringLiteral("path")).toString();
        if (target.isEmpty())
            return failure(QStringLiteral("缺少 out_path: 生成文件的路径"));
        if (target.endsWith(QLatin1String(".flowsrc"), Qt::CaseInsensitive))
            target.chop(8);
        target += QStringLiteral(".flow");
    }

    if (QFileInfo::exists(target) && !args.value(QStringLiteral("overwrite")).toBool(false)) {
        QJsonObject result = failure(QStringLiteral("%1 已存在。确认要覆盖时传 overwrite=true, 或换一个 out_path")
                                         .arg(target));
        result[QStringLiteral("path")] = target;
        return result;
    }

    if (!FlowCompiler::writeJsonFile(built.flow, target, error))
        return failure(error);

    QJsonObject result;
    result[QStringLiteral("ok")] = true;
    result[QStringLiteral("path")] = QDir::toNativeSeparators(QFileInfo(target).absoluteFilePath());
    result[QStringLiteral("bytes")] = QFileInfo(target).size();
    result[QStringLiteral("nodes")] = built.flow.value(QStringLiteral("nodes")).toArray().size();
    result[QStringLiteral("connections")] = built.flow.value(QStringLiteral("connections")).toArray().size();
    result[QStringLiteral("warning_count")] = countWarnings(built.diagnostics);
    if (!built.diagnostics.isEmpty())
        result[QStringLiteral("diagnostics")] = diagnosticsToJson(built.diagnostics);
    return result;
}

QVector<ToolDef> FlowSourceTools::toolDefinitions()
{
    return flowSourceToolDefinitions();
}

QString FlowSourceTools::irGuide()
{
    return QStringLiteral(
        "## Building a flow file (.flowsrc -> .flow)\n"
        "There is no node editor here, so flows are authored as text and compiled. Use the four flow tools:\n"
        "1. **flow_catalog** with type=<save_name> for every node you plan to use. It returns the real port "
        "names to wire and the real parameter names/defaults/enum options - never guess these.\n"
        "2. Write the document: { flow: <name>, nodes: { <id>: {type: <save_name>, params: {...}}, ... }, "
        "wires: [ a.OutPort -> b.InPort, ...] }. List only the parameters you actually change; the compiler "
        "fills in UUIDs, positions, defaults, localized names and dashed cross-thread wires.\n"
        "3. **flow_check** with source=<document>. Fix every error: each diagnostic carries a path, a code "
        "and, when applicable, the allowed values/ports. Warnings do not block the build.\n"
        "4. **flow_build** with source=<document>, out_path=<file.flow>. Report the path back to the user.\n"
        "Use **flow_read** on an existing .flow to see a working example of the format before writing a new one. "
        "The file can be opened and run in the editor afterwards; a run is not possible from here.");
}
