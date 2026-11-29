#ifndef BASHASTPARSER_H
#define BASHASTPARSER_H

#include <QString>
#include <QStringList>
#include <QVector>

struct AstPart {
    QString type;
    QString text;
};

struct AstCommand {
    QVector<AstPart> parts;
    QString source;
};

class BashAstParser
{
public:
    BashAstParser();
    ~BashAstParser();

    bool init();
    bool isInitialized() const { return m_initialized; }

    // Parse and return structured commands (mirrors OpenCode's commands() + parts())
    QVector<AstCommand> parseCommands(const QString& command) const;

    // Get all token texts from parsed commands (for BashArity and path extraction)
    // Mirrors OpenCode's parts(node).map(p → p.text)
    QStringList getPartTexts(const AstCommand& cmd) const;

private:
    void* m_parser;
    void* m_language;
    bool m_initialized;
};

#endif
