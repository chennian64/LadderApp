#include "FlowContextProtector.h"

void FlowContextProtector::markFlowContextProtected(QJsonObject& toolResult, const QString& toolName)
{
    if (toolName == "list_models" || toolName == "search_models") {
        toolResult["_prune_protected"] = true;
        toolResult["_protection_priority"] = static_cast<int>(ProtectionPriority::Medium);
        toolResult["_protection_reason"] = "Flow model catalog - needed for subsequent node creation";
    } else if (toolName == "create_node") {
        toolResult["_prune_protected"] = true;
        toolResult["_protection_priority"] = static_cast<int>(ProtectionPriority::High);
        toolResult["_protection_reason"] = "Created node ID - must reference for connections";
    } else if (toolName == "connect_nodes") {
        toolResult["_prune_protected"] = true;
        toolResult["_protection_priority"] = static_cast<int>(ProtectionPriority::Low);
        toolResult["_protection_reason"] = "Connection info - lower priority than node creation";
    } else if (toolName == "load_image") {
        toolResult["_prune_protected"] = true;
        toolResult["_protection_priority"] = static_cast<int>(ProtectionPriority::Medium);
        toolResult["_protection_reason"] = "Image Source node ID - needed for wiring and test runs";
    }
}


