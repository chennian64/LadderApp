#include "FlowBuildPromptProvider.h"
#include "INodeToolEngine.h"
#include <QDateTime>

namespace {
// Reference-flow extraction walks the whole project tree and parses up to five .flow files, while
// the system prompt is rebuilt on every send (the Responses API is stateless). Without this cache
// the tree walk happened once per round. Caching the rendered section also keeps the prompt prefix
// byte-identical across rounds, which is what the server-side prefix cache wants, and the TTL keeps
// a freshly saved flow from staying invisible forever.
// Single-threaded by construction: only AIChatDialog::buildSystemPrompt() (GUI thread) calls
// composeFlowBuildPrompt().
constexpr qint64 kRefSectionTtlMs = 60 * 1000;
QString g_refSectionDir;
QString g_refSectionText;
qint64  g_refSectionStampMs = 0;
}

QString FlowBuildPromptProvider::composeFlowBuildPrompt(INodeToolEngine* engine, const QString& projectDir,
                                                       bool flowToolsEnabled)
{
    QString prompt;

    // 章节 1: Flow Building Guidelines（保持原有内容）
    prompt += QString(
        "## Flow Building Guidelines\n"
        "1. ALWAYS call list_models or search_models first before creating any node.\n"
        "2. ALWAYS call get_model_params before setting parameters. The result contains a 'hint' field - follow it to call get_node_doc.\n"
        "3. ALWAYS call get_node_doc(save_name) BEFORE using set_node_param. This returns the detailed documentation with parameter names, types, ranges, default values, and usage examples. You MUST read this doc to know the correct param_name and value to set.\n"
        "4. Use get_connection_rules to verify port type compatibility before connecting nodes.\n"
        "5. One input port can only receive ONE connection. Do not connect multiple outputs to the same input port.\n"
        "6. After building, call validate_flow to check the flow, then auto_layout for arrangement.\n"
        "7. The flow only exists in memory until it is written to disk. When the user asked for a program/program file, "
        "call save_flow at the end (after validate_flow reports no errors) so the work is actually delivered.\n"
        "\n"
    );

    // 章节 2: Mandatory Build Step Sequence（新增）
    prompt += buildStepGuideSection(flowToolsEnabled);
    prompt += QStringLiteral("\n");

    // 章节 3: Node Network Semantics（新增）。The gaps that block a build are never in the
    // per-node docs: how an ROI is obtained, which frame the reported values live in, and how
    // an enum parameter is spelled. Without these the model reads four node docs, cannot
    // finish the design, and starts looking for answers in the source tree instead.
    prompt += QString(
        "## Node Network Semantics (not covered by get_node_doc)\n"
        "1. A runnable flow begins with a Start node - the entry list_models reports for Start (开始). new_flow "
        "places one automatically; if the current scene has none, create it with create_node and connect it to "
        "the acquisition node. validate_flow reports a missing_start error and save_flow refuses to write a "
        "flow without it (escape hatch require_start=false is only for Start-less fragments like a function "
        "block body).\n"
        "2. ROI is a PORT, but a fixed region is a PARAMETER. The RECOMMENDED way to give a measurement/blob "
        "node a fixed working region is to preset its ROI input with set_node_param using ROI JSON - "
        "set_node_param(node_id, \"ROI\", '[{\"shape\":5,\"x\":320,\"y\":240,\"angle\":0,\"width\":200,"
        "\"height\":120,\"color\":\"#ff00ff00\"}]'). shape codes: 5=Rect2 (x/y=center), 6=Circle, 7=Ellipse, "
        "4=Rect1, 1=Line, 15=CircleRing, 16=EllipseRing, 9=Polygon (points=[[x,y],...]). Do NOT build a "
        "GenROIData (生成ROI) node just to feed a fixed region - reserve ROI-generator / InputROI nodes for "
        "regions computed at RUNTIME, and reuse the ROI / region output of an upstream node when one exists. "
        "A preset on an already-connected ROI input is refused.\n"
        "3. The datum (基准) comes from a coordinate-system node, never from your own arithmetic. Build it with "
        "CoordinateSystem2D, or with Position2DLocation in the two-circle mode, then feed its transform output into "
        "the downstream tools' Transform input - reported values are then relative to that datum. Do NOT compute "
        "offsets by hand, and do NOT delegate the math to a script.\n"
        "4. Parameter value syntax: when get_node_doc shows a default like \"@0\" the parameter is an option list - "
        "write \"@N\" where N is the option's index; booleans are true/false; decimals are plain numbers; arrays are "
        "a JSON array or a comma-separated list. A parameter that still equals its default is NOT an error, so leave "
        "it alone.\n"
        "5. Anything the user must see or judge needs a display / result / compare node wired to the measurement "
        "output (DisplayStack, result display, Compare, ...). A graph that measures but never displays or decides "
        "produces nothing for the user.\n"
        "6. Output ports can be individually DISABLED (an OutputDisable flag - the node then produces no data on "
        "that port). connect_nodes re-enables the source port automatically; to toggle it by hand call "
        "set_node_param(node_id, \"<output name>\", \"Output\") or \"OutputDisable\". If a downstream node got "
        "nothing, check this flag first.\n"
        "7. Enable (使能) wires: only connect a boolean result into a node that HAS a boolean input port "
        "(typically Enable). connect_nodes refuses boolean-to-non-boolean wiring - when the target has no "
        "boolean input, skip the enable connection entirely.\n"
        "8. Test the result: when the flow starts from an Image Source (图片载入/ImageLoader) node, load a "
        "picture with load_image(file_path) and run one pass with test_flow, then read the display / result "
        "nodes' values with get_node_params. load_image creates the Image Source node when the scene has none. "
        "For camera-grabber flows, ask the user for a test picture instead of grabbing from hardware.\n"
        "9. The node tools are the ONLY way to build a flow. Do NOT use bash / python / OpenCV to measure or analyse "
        "images in place of node tools, and do NOT drive the GUI with mouse / keyboard / window tools. read_media is "
        "for looking at the input image once (plus at most one crop) to understand what the part looks like - it is "
        "never a substitute for a measurement node, and pixels must not be used to derive the measurement logic.\n"
        "10. Before the first create_node, state the plan in one short message: the node list in order, the connections "
        "with their ports, and where each ROI and datum comes from. If a requirement detail is genuinely ambiguous "
        "(which datum, which features count as terminals, what the pass/fail limit is), ask ONE clarifying question "
        "instead of guessing for many rounds.\n"
        "\n"
    );

    // 章节 4: Port Type Compatibility Matrix（保持原有内容）
    prompt += QString(
        "## Port Type Compatibility Matrix\n"
        "| Output Type    | Compatible Input Types          |\n"
        "|----------------|--------------------------------|\n"
        "| cv::Mat        | cv::Mat, display               |\n"
        "| M2D::ROI       | M2D::ROI, M2D::ROIResult, text |\n"
        "| M2D::ROIResult | M2D::ROIResult, M2D::ROI, display |\n"
        "| boolean        | boolean, text, decimal         |\n"
        "| decimal        | decimal, text, boolean         |\n"
        "| text           | text, decimal, boolean, M2D::ROI |\n"
        "| json           | json                           |\n"
        "Pairs marked via converters (decimal<->text, text<->boolean, decimal<->boolean, ROI<->ROIResult, "
        "ROI<->text) get an automatic type converter - no bridging node is needed; get_connection_rules "
        "reports them under auto_converted_input_types. Any other cross-type pair is refused.\n"
        "\n"
        "Thread rule: every Start node spawns its own execution thread. A connection between nodes under "
        "DIFFERENT Start nodes must be a VIRTUAL (dashed) line - connect_nodes marks it automatically when the "
        "source lies outside the target's thread chain. Never try to couple two thread chains with solid data "
        "lines; within one chain solid lines are the normal data path.\n"
        "\n"
    );

    // 章节 5: Reference Flow Examples（新增，当 projectDir 非空时注入）
    if (!projectDir.isEmpty()) {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (g_refSectionDir != projectDir || (now - g_refSectionStampMs) >= kRefSectionTtlMs) {
            QList<FlowReference> references = engine ? engine->extractReferenceFlows(projectDir) : QList<FlowReference>();
            g_refSectionDir = projectDir;
            g_refSectionText = references.isEmpty()
                ? QString()
                : buildReferenceFlowSection(references) + QStringLiteral("\n");
            g_refSectionStampMs = now;
        }
        prompt += g_refSectionText;
    }

    // 章节 6: Typical Flow Patterns（保持原有内容）
    prompt += QString(
        "## Typical Flow Patterns (use get_flow_template for details)\n"
        "- inspection (标准测量) / measurement: standard dimensional measurement\n"
        "- caliper (卡尺测量): standard length/width caliper measurement\n"
        "- 3d: 3D point cloud measurement\n"
        "- segmentation (分割外观): deep learning segmentation appearance\n"
        "- blob (斑点有无): blob presence detection\n"
        "Use get_flow_template(template_name) for detailed node recommendations.\n"
    );

    return prompt;
}

// NOTE: no longer called by the flow-build gate - AIChatDialog::buildSystemPrompt() now latches
// flow mode for every WithNodeEditor window instead of matching keywords on the first user
// message. The tables below are kept because they were tuned against real requests and remain a
// usable fallback for entry points not tied to the window mode.
bool FlowBuildPromptProvider::isFlowBuildIntent(const QString& userMessage)
{
    // Tier 1 - canonical "build a flow/program" phrasings.
    static const QStringList flowKeywords = {
        "create flow", "build flow", "new flow", "add flow", "make a flow",
        "create process", "build process", "inspection flow",
        "measurement flow", "classification flow", "detect flow",
        "create node", "add node", "connect node",
        "创建流程", "构建流程", "新建流程", "检测流程",
        "测量流程", "分类流程", "添加节点", "连接节点",
        "创建节点", "搭建流程", "流程图",
        // Real-world variants that used to fall through the crack
        "做一个流程", "做个流程", "写个流程", "生成流程", "搭一个流程",
        "创建程序", "新建程序", "生成程序", "做个程序", "做一个程序", "写个程序",
        "做一个检测", "做个检测", "做检测", "搭一个", "搭建一个",
        "make a program", "create program", "build a program", "write a program",
        "build an inspection", "create an inspection"
    };
    QString lower = userMessage.toLower();
    for (int i = 0; i < flowKeywords.size(); ++i) {
        if (lower.contains(flowKeywords.at(i))) return true;
    }

    // Tier 2 - a vision task verb plus a deliverable cue. Covers requests like
    // "帮我做个端子歪针检测的程序" or "客户要求检测划痕并输出结果", which match none of the
    // canonical phrases above yet clearly ask for a flow. The caller already gates this on
    // the node-editor window, so a false positive only means the build discipline stays on.
    static const QStringList taskVerbs = {
        "检测", "测量", "定位", "识别", "判断", "分割", "标定", "抓取", "组装", "分拣",
        "detect", "measure", "locate", "inspect", "classify", "segment"
    };
    static const QStringList deliverableCues = {
        "程序", "流程", "方案", "怎么实现", "如何实现", "帮我做", "帮我写", "帮我搭",
        "客户", "需求", "project", "requirement"
    };
    bool hasVerb = false, hasCue = false;
    for (const QString& v : taskVerbs) {
        if (lower.contains(v)) { hasVerb = true; break; }
    }
    for (const QString& c : deliverableCues) {
        if (lower.contains(c)) { hasCue = true; break; }
    }
    return hasVerb && hasCue;
}

QString FlowBuildPromptProvider::buildReferenceFlowSection(const QList<FlowReference>& references)
{
    QString section = QStringLiteral(
        "## Reference Flow Examples\n"
        "The following are extracted from existing .flow files in your project. "
        "Use these as patterns for building similar flows.\n\n"
    );

    int idx = 1;
    for (const FlowReference& ref : references) {
        section += QStringLiteral("### %1\n").arg(ref._fileName);

        // 节点序列
        QStringList nodeNames;
        for (const QJsonValue& val : ref._nodeSequence) {
            QJsonObject obj = val.toObject();
            QString saveName = obj[QStringLiteral("save_name")].toString();
            nodeNames.append(saveName);
        }
        if (!nodeNames.isEmpty()) {
            section += QStringLiteral("**Node Sequence:** %1\n").arg(nodeNames.join(" → "));
        }

        // FunctionDataModel 表达式值（AI 需要知道函数的运行逻辑）
        for (const QJsonValue& val : ref._nodeSequence) {
            QJsonObject obj = val.toObject();
            if (obj.contains(QStringLiteral("expression"))) {
                section += QStringLiteral("- **%1** expression: `%2`\n")
                    .arg(obj[QStringLiteral("save_name")].toString(),
                         obj[QStringLiteral("expression")].toString());
            }
        }

        // 连接模式
        if (!ref._connectionPatterns.isEmpty()) {
            section += QStringLiteral("**Connection Pattern:**\n");
            for (const QJsonValue& val : ref._connectionPatterns) {
                QJsonObject obj = val.toObject();
                QString pattern = obj[QStringLiteral("pattern")].toString();
                if (!pattern.isEmpty()) {
                    section += QStringLiteral("- %1\n").arg(pattern);
                }
            }
        }

        section += QStringLiteral("\n");
        idx++;
    }

    return section;
}

QString FlowBuildPromptProvider::buildStepGuideSection(bool flowToolsEnabled)
{
    QString text = QStringLiteral(
        "## Mandatory Build Step Sequence\n"
        "You MUST follow these steps strictly in order. NEVER skip steps 1-3 before creating nodes:\n"
        "1. **search_models** or **list_models**: Find the target node type. NEVER use hardcoded model names.\n"
        "2. **get_model_params**: Get parameter schema for the target model.\n"
        "3. **get_node_doc(save_name)**: Read detailed documentation BEFORE setting parameters.\n"
        "4. **create_node**: Create the node using the EXACT name from step 1's result.\n"
        "5. **get_connection_rules**: Verify port compatibility before connecting.\n"
        "6. **connect_nodes**: Connect ports based on compatibility rules.\n"
        "7. **set_node_param**: Set parameters using param_name from step 2/3.\n"
        "8. **validate_flow**: Check the complete flow for errors.\n"
        "9. **auto_layout**: Arrange the final flow.\n"
        "10. **save_flow**: Write the result to disk. Omit file_path to overwrite the flow currently loaded, or pass an "
        "absolute file_path for a new file; ask the user which folder to use when you do not know it. Only call it after "
        "validate_flow reports no errors, and report the saved path back to the user.\n"
        "\n"
        "**new_flow** is NOT a build step: it discards the whole scene and needs confirm=true. Use it only when the user "
        "asks to start over, and save the current work first if it still matters.\n"
        "\n"
        "**CRITICAL RULE**: NEVER call create_node with a model_name that was NOT returned by "
        "list_models or search_models. If unsure, call search_models first.\n"
        "\n"
    );
    // IR 工具关掉时不能在这里宣传它们: 模型会照着提示去调一个工具表里根本没有的名字
    if (flowToolsEnabled)
        text += QStringLiteral(
        "## Two ways to build - pick by task\n"
        "**A. New flow from scratch** (the user asks for a program/file; it is also the only option when the "
        "scene is empty or you cannot see it): write a .flowsrc document and compile it. No per-node round "
        "trips, and the compiler fills in UUIDs, positions, defaults, localized names and dashed cross-thread "
        "wires. Do NOT use create_node/connect_nodes in this mode.\n"
        "  1. **flow_catalog** with type=<save_name> for every node you plan to use. It returns the real port "
        "names to wire and the real parameter names/defaults/enum options - never guess these.\n"
        "  2. Write the document: { flow: <name>, nodes: { <id>: {type: <save_name>, params: {...}}, ... }, "
        "wires: [ a.OutPort -> b.InPort, ... ] }. List only the parameters you actually change.\n"
        "  3. **flow_check** with source=<document>. Fix every error: each diagnostic carries a path, a code "
        "and, when applicable, the allowed values/ports. Warnings do not block the build.\n"
        "  4. **flow_build** with source=<document>, out_path=<file.flow>. Report the path back to the user.\n"
        "  5. **flow_run** with path=<file.flow>, confirm=true to actually run it. It opens the file and reports "
        "every node's output plus failed_nodes. Fix the IR and rebuild while a node errors - do not declare "
        "success on a flow that has never run.\n"
        "**B. Editing the scene the user has open**: keep using the step sequence above. The IR tools never "
        "touch the live scene - flow_build writes a file, it does not change what is on screen. To edit a "
        "saved .flow without opening it, use **flow_read** (decompile to text), change the text, then "
        "flow_check / flow_build with overwrite=true.\n"
    );
    text += QStringLiteral(
        "\n"
        "## Reusable Scripts (function blocks and functions)\n"
        "Besides the built-in tools, the library holds user scripts that appear in the tool tree with a '#' prefix:\n"
        "- **list_scripts**: enumerate them. Prefer REUSING an existing script over rebuilding equivalent logic; each "
        "entry tells you the exact model_name to pass to create_node (the '#name' form).\n"
        "- **get_script_detail**: read a script's interface (pin names and types, plus the JavaScript body of a .func) "
        "before wiring it, so you connect the right pins.\n"
        "- **create_function**: author a NEW .func when the built-in tools cannot express the logic. Supply the "
        "JavaScript body plus its pin types (or a full 'function:name|X:...|Y:...' signature). Inputs are read as "
        "X1[0], X2[0], ... and outputs written as Y1, Y2, ... . It is registered immediately, so create_node with "
        "'#name' can use it right away.\n"
        "- **create_function_block**: package nodes you already built and verified into a reusable .fb. It REPLACES "
        "those nodes in the scene with one FunctionBlock node and rewires the surrounding connections, exactly like "
        "the editor's GenerateSubProgram. Do it only when the group is finished and should become a reusable block.\n"
    );
    return text;
}
