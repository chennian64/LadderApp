#ifndef PROJECTDIFF_H
#define PROJECTDIFF_H

#include <string>
#include <vector>

#include "DiffCore.h"

namespace ladderapp { struct ProjectDoc; }

// Project-level diff (CODESYS "compare two projects"): align the two POU lists
// by name, then, for every name present on both sides, compare the POU content
// and promote the row to Changed when it differs. The per-POU sub diffs are
// handed back so the view can drill down.
//
// Content keys are produced per language:
//   LD      -> lddiff::RungKeys(Program)   (rung level)
//   SFC     -> sfcdiff::ChartKeys(chart)   (element level)
//   FBD     -> one key per graph node and per edge
//   ST/IL/IR-> one key per source line
namespace projectdiff {

struct Entry {
    std::string name;
    std::string lang;               // "ld"/"sfc"/"st"/... (for the label)
    std::vector<std::string> keys;  // content keys (empty for an empty POU)
};

// One entry per POU, in document order.
std::vector<Entry> EntriesOf(const ladderapp::ProjectDoc &doc,
                             bool ignoreComments, bool ignoreWhitespace);

// Row-level compare. `subs` (optional) receives one diffcore::Result per top
// row (an empty result for rows that exist on one side only), so the caller
// can offer "drill into this POU".
diffcore::Result Compare(const ladderapp::ProjectDoc &left,
                         const ladderapp::ProjectDoc &right,
                         bool ignoreComments, bool ignoreWhitespace,
                         std::vector<diffcore::Result> *subs = nullptr);

}  // namespace projectdiff

#endif // PROJECTDIFF_H
