#ifndef PROJECTDIFF_H
#define PROJECTDIFF_H

#include <string>
#include <vector>

#include "DiffCore.h"

namespace ladderapp { struct ProjectDoc; }

// Project-level diff (CODESYS "compare two projects"): align all project objects
// (POUs, GVL, DUT, Configuration, Tasks, Libraries, Symbol Configuration, Devices,
// Alarm Configuration [Classes / Groups / Storages / TextLists], Visualizations,
// Recipes, Traces, and Hardware/IO/Network/Memory configs) by identity, then for
// every entry present on both sides, compare its content keys and promote the row
// to Changed when it differs. The per-entry sub diffs are handed back so the view
// can drill down.
//
// Content keys are produced per object kind:
//   LD      -> lddiff::RungKeys(Program)   (rung level)
//   SFC     -> sfcdiff::ChartKeys(chart)   (element level)
//   FBD     -> one key per graph node and per edge
//   CFC     -> one key per element and per connection
//   ST/IL/IR-> one key per source line
//   Alarm*  -> CODESYS AlarmConfigurationEditors/Compare-aligned property tree
//   Other   -> structured property / JSON keys (emitted sparsely when non-default)
namespace projectdiff {

struct Entry {
    std::string name;
    std::string lang;               // "ld"/"sfc"/"st"/"alarm_class"/"task"/... (for the label)
    std::vector<std::string> keys;  // content keys (empty for an empty object)
};

// Entries for all POUs and non-default project-level objects, in deterministic order.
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
