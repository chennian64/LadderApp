#include "BashAstParser.h"

extern "C" {
#include "tree_sitter/api.h"
#include "tree_sitter/tree-sitter-bash.h"
}

#include <cstring>
#include <QDebug>

BashAstParser::BashAstParser()
    : m_parser(nullptr)
    , m_language(nullptr)
    , m_initialized(false)
{
}

BashAstParser::~BashAstParser()
{
    if (m_parser)
        ts_parser_delete(static_cast<TSParser *>(m_parser));
}

bool BashAstParser::init()
{
    if (m_initialized)
        return true;

    m_parser = ts_parser_new();
    if (!m_parser)
        return false;

    m_language = const_cast<TSLanguage *>(tree_sitter_bash());
    bool ok = ts_parser_set_language(static_cast<TSParser *>(m_parser),
                                     static_cast<const TSLanguage *>(m_language));
    m_initialized = ok;
    if (!ok)
        qWarning() << "BashAstParser: failed to set language";
    return ok;
}

static QVector<AstPart> collectParts(TSNode node, const char *source)
{
    QVector<AstPart> out;
    uint32_t count = ts_node_child_count(node);
    for (uint32_t i = 0; i < count; ++i) {
        TSNode child = ts_node_child(node, i);
        if (ts_node_is_null(child))
            continue;
        const char *type = ts_node_type(child);

        if (std::strcmp(type, "command_elements") == 0) {
            uint32_t ec = ts_node_child_count(child);
            for (uint32_t j = 0; j < ec; ++j) {
                TSNode item = ts_node_child(child, j);
                if (ts_node_is_null(item))
                    continue;
                const char *itemType = ts_node_type(item);
                if (std::strcmp(itemType, "command_argument_sep") == 0 ||
                    std::strcmp(itemType, "redirection") == 0)
                    continue;
                uint32_t start = ts_node_start_byte(item);
                uint32_t end = ts_node_end_byte(item);
                out.append({QString::fromUtf8(itemType),
                            QString::fromUtf8(source + start, static_cast<int>(end - start))});
            }
            continue;
        }

        if (std::strcmp(type, "command_name") != 0 &&
            std::strcmp(type, "command_name_expr") != 0 &&
            std::strcmp(type, "word") != 0 &&
            std::strcmp(type, "string") != 0 &&
            std::strcmp(type, "raw_string") != 0 &&
            std::strcmp(type, "concatenation") != 0)
            continue;

        uint32_t start = ts_node_start_byte(child);
        uint32_t end = ts_node_end_byte(child);
        out.append({QString::fromUtf8(type),
                    QString::fromUtf8(source + start, static_cast<int>(end - start))});
    }
    return out;
}

static void collectCommands(TSNode node, QVector<TSNode> &out)
{
    uint32_t count = ts_node_child_count(node);
    for (uint32_t i = 0; i < count; ++i) {
        TSNode child = ts_node_child(node, i);
        if (ts_node_is_null(child))
            continue;
        if (std::strcmp(ts_node_type(child), "command") == 0)
            out.append(child);
        collectCommands(child, out);
    }
}

static QString commandSource(TSNode node, const char *source)
{
    TSNode parent = ts_node_parent(node);
    const char *parentType = !ts_node_is_null(parent) ? ts_node_type(parent) : nullptr;
    TSNode srcNode = (parentType && std::strcmp(parentType, "redirected_statement") == 0)
                         ? parent
                         : node;
    uint32_t start = ts_node_start_byte(srcNode);
    uint32_t end = ts_node_end_byte(srcNode);
    return QString::fromUtf8(source + start, static_cast<int>(end - start)).trimmed();
}

QVector<AstCommand> BashAstParser::parseCommands(const QString& command) const
{
    QVector<AstCommand> result;
    if (!m_initialized || !m_parser)
        return result;

    QByteArray utf8 = command.toUtf8();
    const char *src = utf8.constData();

    TSParser *parser = static_cast<TSParser *>(m_parser);
    TSTree *tree = ts_parser_parse_string(parser, nullptr, src, static_cast<uint32_t>(utf8.size()));
    if (!tree)
        return result;

    TSNode root = ts_tree_root_node(tree);

    QVector<TSNode> cmdNodes;
    collectCommands(root, cmdNodes);

    result.reserve(cmdNodes.size());
    for (const TSNode &node : cmdNodes) {
        AstCommand cmd;
        cmd.parts = collectParts(node, src);
        cmd.source = commandSource(node, src);
        result.append(cmd);
    }

    ts_tree_delete(tree);
    return result;
}

QStringList BashAstParser::getPartTexts(const AstCommand& cmd) const
{
    QStringList result;
    result.reserve(cmd.parts.size());
    for (const auto& part : cmd.parts)
        result.append(part.text);
    return result;
}
