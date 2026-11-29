#ifndef BASH_ARITY_H
#define BASH_ARITY_H

#include <QString>
#include <QStringList>

namespace BashArity {

// Longest matching prefix wins. Returns how many tokens define the command.
// e.g. "npm run dev" → 3, "git checkout main" → 2
QStringList prefix(const QStringList& tokens);

} // namespace BashArity

#endif
