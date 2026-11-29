#ifndef FLOWTOOLDEFS_H
#define FLOWTOOLDEFS_H

// The four file-level IR tools (flow_catalog / flow_read / flow_check / flow_build).
// They touch only files and the in-process compiler, never the scene, so both hosts expose
// the very same definitions from here: the node-editor engine (MVToolBase/NodeToolEngine) and
// the standalone assistant (MVAIChat/FlowSourceTools), which has no node engine at all.
// flow_run is NOT here on purpose: it runs the scene and only makes sense in the node editor.

#include <QVector>
#include "FileToolEngine.h"   // ToolDef / ParamDef

inline QVector<ToolDef> flowSourceToolDefinitions()
{
    return {
        {
            "flow_catalog",
            "Look up node types in the static node catalog (catalog.json, independent of the current scene). "
            "Use it BEFORE building anything: it tells you the exact type key, the stable port names to wire, "
            "and the real parameter names/defaults/enum options - do not guess them from memory. "
            "Call with 'type' to get one node in full detail, or without it to search by keyword.",
            {
                {"type", "string", false, "Node type key (save_name, e.g. 'ThresholdBlob', 'MeasureLine', 'ContrastFilter'). Returns ports and parameters of that node."},
                {"keyword", "string", false, "Ignored when 'type' is given. Case-insensitive match on save_name / caption / category."},
                {"include_params", "boolean", false, "In keyword mode, also list port names of every matched node (default: false - names only)."},
            }
        },
        {
            "flow_read",
            "Decompile an existing .flow file into .flowsrc source text (the editable IR: node types, explicit "
            "parameters, named wires). This is how you inspect a saved flow WITHOUT loading it into the scene. "
            "Edit the returned text, then pass it to flow_check / flow_build.",
            {
                {"path", "string", true, "Path of the .flow file to decompile."},
            }
        },
        {
            "flow_check",
            "Compile a .flowsrc document in-process and return diagnostics only (nothing is written). "
            "Same code path as flow_build, so a clean check means the build will succeed. Each diagnostic has "
            "a path (JSON pointer into your IR), a code (UNKNOWN_TYPE / UNKNOWN_PORT / INPUT_ALREADY_CONNECTED / "
            "MISSING_START / ...), a message and, where relevant, the allowed alternatives. "
            "Errors must be fixed; warnings do not block the build.",
            {
                {"source", "string", false, "Inline .flowsrc text: { nodes: {...}, wires: [...] }. Prefer this for new flows."},
                {"path", "string", false, "Path of a .flowsrc file on disk. Ignored when 'source' is given."},
            }
        },
        {
            "flow_build",
            "Compile a .flowsrc document into a .flow file the editor can open. UUIDs, node positions, "
            "localized names, default values and cross-thread (dashed) wires are filled in by the compiler, so "
            "your IR only needs types, the parameters you actually change, and the wires. Refuses to run when "
            "the document has errors, and refuses to overwrite an existing file unless overwrite=true.",
            {
                {"source", "string", false, "Inline .flowsrc text. Prefer this for new flows."},
                {"path", "string", false, "Path of a .flowsrc file on disk. Ignored when 'source' is given."},
                {"out_path", "string", false, "Target .flow path. Required for inline source; defaults to the input file with a .flow extension."},
                {"overwrite", "boolean", false, "Allow replacing an existing out_path (default: false)."},
            }
        },
    };
}

#endif // FLOWTOOLDEFS_H
