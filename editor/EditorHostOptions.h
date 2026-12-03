#pragma once
#include <QString>

namespace ladderapp {

enum class EditorHostMode {
    Standalone = 0, // Independent IDE window with FramelessShell
    Owned      = 1, // Top-level window owned by external host HWND (native frame)
    Embedded   = 2, // Child widget embedded in host panel / Tab / QWidget
};

enum class EditorViewMode {
    FullIde       = 0, // Full IDE (docks, tabs, menus)
    PouEditor     = 1, // Single POU editor (LD / ST / FBD / SFC / CFC / IL)
    DeviceManager = 2, // Device Manager only (status, trace, alarms, diagnostics, logs...)
    VarMonitor    = 3, // POU variable declaration / live monitor table only
    TraceView     = 4, // Device Manager focused on Trace page
    LadderCanvas  = 5, // Pure LD diagram canvas (declaration pane hidden)
};

enum EditorUiFlags : unsigned {
    UiFlagNone            = 0u,
    UiFlagHideMenuBar     = 1u << 0,
    UiFlagHideToolBars    = 1u << 1,
    UiFlagHideStatusBar   = 1u << 2,
    UiFlagHideExplorer    = 1u << 3,
    UiFlagHideToolbox     = 1u << 4,
    UiFlagHideBottomDocks = 1u << 5,
    UiFlagHideRunControl  = 1u << 6,
    UiFlagHideAiDock      = 1u << 7,
    UiFlagReadOnly        = 1u << 8,
};

struct EditorHostOptions {
    EditorHostMode hostMode = EditorHostMode::Standalone;
    EditorViewMode viewMode = EditorViewMode::FullIde;
    unsigned uiFlags = UiFlagNone;
    QString targetPou;
    bool skipLayoutRestore = false;
};

// Initializes editor.qrc resources when editorcore is linked as a static library.
void InitEditorCoreResources();

// Registers ladder.dll dialog/messagebox callbacks for standalone or host processes.
void InstallEditorLadderCallbacks(bool enableDialogChrome);

} // namespace ladderapp
