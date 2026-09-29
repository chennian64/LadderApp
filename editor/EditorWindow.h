#pragma once
// IEC 61131-3 编辑器主窗口（v3 多语言 POU 工程，InoProShop 风格组织）：
//   左：设备树（Device → PLC 逻辑 → Application → POU/任务配置/全局变量/数据类型
//       + 故障诊断/网络组态/资源使用表/EtherCAT）
//   右：指令工具箱（分类指令树：梯形图元素/位逻辑/定时器/计数器/比较/数学/…
//       + FBD 图块 + ST 片段；双击插入当前编辑器）+ 在线监控（停靠复用右区）
//   中：POU 多页签 —— 全部 POU 按语言打开（LD 为正式 POU 语言，每个梯形图
//       POU 一个内嵌梯形图控件实例，可关闭；新建 POU 可选 LD）
//       ST/IL 文本编辑器、FBD/SFC 图形编辑器（IL/FBD/SFC 页附变量声明表）
//   底：消息面板（F7 检查诊断，双击定位）+ 调试监视（多语言段 irvm 内嵌仿真）
// 工程 v3 打开/保存；UI 与实现分离：模型在 common/ieccore，编辑器只编辑模型。
#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <QLabel>
#include <QMap>
#include <QSet>
#include <map>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"
#include "VarScope.h"   // m_scope 是按值成员，需要完整类型（不能只前置声明）

class QMenuBar;
class QMenu;
class QTabWidget;
class QToolBar;
class QTableWidget;
class QDockWidget;
class QPushButton;
class MainControl;
class GlobalsDialog;
class TasksDialog;
class EtherCatConfigDialog;
class StEditor;
class StDebugger;
class ProjectExplorer;
class MessagePanel;
class PouDeclPane;
class IlEditor;
class FbdEditor;
class SfcEditor;
class DrawWidget;
class EtherCatMonitor;
class DeviceManager;
class ToolboxWidget;
class MemoryPanel;

class EditorWindow : public QMainWindow
{
    Q_OBJECT
public:
    EditorWindow();

    // 程序化加载工程（--shot 演示模式/自动化用；失败弹错误框并返回 false）
    bool loadProjectFile(const QString& path);
    // 打开 POU 页签（已开则选中）
    void openPou(const QString& name);
    // 打开数据类型（TYPE）编辑页签（已开则选中）
    void openTypes();
    // 截图/自动化：启动调试会话并单行步进 steps 次；返回最终暂停文档行（0=无）
    int startDebugAndStep(int steps);
    // 结束调试会话（自动化用）
    void stopDebug();
    // 自动化/截图模式：抑制模态错误框（错误改写 stderr），避免无人值守时阻塞
    static void SetQuietMode(bool quiet) { sQuiet_ = quiet; }
    // 截图/自动化：显示在线监控页并连接模拟会话（需工程已保存）
    void showMonitor();
    // 工具箱条目插入路由（自动化可直调）：ld:<MNUhex> / fbd:<TYPE> / st:<片段名>
    void insertFromToolbox(const QString& id);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    // 打开的 POU 页签（页签与 POU 名对应；编辑器类型由语言决定）
    struct PouTab {
        QWidget* page = nullptr;
        QWidget* editor = nullptr;       // StEditor / IlEditor / FbdEditor /
                                         // SfcEditor / MainControl(LD)
        // 声明区（CODESYS 十列表格 / VAR..END_VAR 源码 双形态）：LD 与
        // IL/FBD/SFC 页挂在上/下方；ST 页的声明区在 StPouEditor 内部，这里为空
        PouDeclPane* decl = nullptr;
        ladderapp::PouLanguage lang = ladderapp::PouLanguage::St;
    };

    // ---- 构建 ----
    void buildDocks();
    void buildDebugPanel();

    // ---- POU 页签 ----
    void openPouTab(const QString& name);            // 已开则选中，未开则创建
    void closePouTab(const QString& name, bool eraseDoc);
    void syncClosedTabToDoc(const QString& name);    // 关页前的单页回写（非 LD）
    QWidget* createPouPage(const ladderapp::PouDoc& pou, PouTab* out);
    StEditor* stEditorOf(const QString& name) const;
    void connectEditorSignals(const QString& name, QWidget* editor);
    void rebuildTabsFromDoc();                       // 打开/新建工程后重建页签
    void collectBreakpoints();                       // 各 ST 页断点 -> 调试器

    // ---- 工程配置页签（全局变量 / 任务配置 / EtherCAT 组态；与 POU/数据类型
    //      一样开中央页签，不再用一次性弹窗）----
    void openGlobalsTab();
    void openTasksTab();
    void openEtherCatTab();
    void closeGlobalsTab();
    void closeTasksTab();
    void closeEtherCatTab();
    void syncConfigTabs();          // 配置页签 -> 文档（保存/检查/调试前统一拉取）
    void applyEtherCatPage();       // EtherCAT 页签 -> 文档（io 段校验 + IO 登记）

    // ---- 工程文件 ----
    void newProject();
    void openProject();
    bool saveProject();
    bool saveProjectAs();
    bool doSave(const QString& path);
    bool confirmDiscard();                           // dirty 询问；false=放弃操作
    void loadFromDoc();
    void addPou();
    void deletePou(const QString& name);
    void renamePou(const QString& name);
    void editGlobals();
    void editTasks();
    void closeTypesTab();                            // 关闭并丢弃 TYPE 页签（重建工程时）

    // ---- 设备管理器（Device 页签 + 状态栏设备指示）----
    void openDeviceManager();                        // 打开/选中 Device 页签
    void openLibraryManager();                       // 库管理器（导入/删除/更新/创建库）
    void openNetworkConfig();                        // 网络组态（串口/网口协议 + 服务端口）
    void openMemoryConfig();                         // 记忆区（各区容量划分 + 定位变量清单）
    void closeDeviceTab();                           // 关闭 Device 页签
    void onDeviceConnectionChanged(bool up, const QString& text);

    // ---- 编辑器 -> 文档同步（保存/检查/调试前统一拉取）----
    void syncEditorsToDoc();
    QString ldCircuitJson(MainControl* mc) const;    // LD 控件电路 -> 紧凑 JSON 文本

    // ---- EtherCAT 配置 + IO 登记 ----
    void etherCatConfig();
    void applyEtherCat(const ladderapp::EtherCatConfig& cfg);
    void registerEtherCatIo();
    void syncRegisteredIo();

    // ---- 在线监控（右侧停靠， EtherCatMonitor 持有独立 RuntimeEngine）----
    void syncMonitor();

public:
    // ---- 视图缩放（对当前页签的梯形图/SFC 画布生效）----
    void ZoomCurrentView(double factor);   // factor<=0 → 回到 100%
    double CurrentViewZoom() const;

private:
    // ---- 工具栏（CODESYS 风格：标准工具条 + 当前编辑器工具条）----
    QToolBar* m_tbMain{nullptr};      // 新建/打开/保存 · 撤销/重做/剪贴 · 检查 · 调试 · 监控 · 缩放
    QToolBar* m_tbEdit{nullptr};      // 随页签类型切换：梯形图/ FBD / SFC 专用按钮
    QString m_tbEditKind;             // 已建好的编辑器工具条类型（"ld"/"fbd"/"sfc"/空）
    void buildToolBars();
    void rebuildEditorToolBar();
    void refreshToolBarIcons();       // 切主题后重取图标（墨线色随主题变）
    void insertLdElement(int mnuCode);          // 走 MainControl::ProcessMenu
    QString currentPouLanguage() const;         // "ld"/"fbd"/"sfc"/"st"/"il"/空
    // 当前页里的梯形图画布（无则 nullptr）
    DrawWidget* ladderCanvasOf(QWidget* page) const;
    // 变量快照 -> 各 POU 编辑器的运行值显示（LD 方块芯片 / ST 内联芯片）
    void onMonitorVars(const std::map<std::string, long long>& numeric,
                       const std::map<std::string, std::string>& text);

    // ---- 工具箱（右侧停靠）----
    void showDiagnostics();                          // 设备树"故障诊断" -> 运行检查并置前消息面板
    void showResourceUsage();                        // 设备树"资源使用表" -> 资源页签

    // ---- 编辑菜单（作用于当前页签编辑器：文本走内建命令，LD 走 MainControl）----
    void editUndo();
    void editRedo();
    void editCut();
    void editCopy();
    void editPaste();
    void editDelete();
    void updateEditMenuState();                      // 菜单展开前刷新可用性
    QWidget* activePageEditor() const;               // 当前页签的编辑器（无则 nullptr）
    MainControl* activeLdControl() const;
    QWidget* editTextTarget() const;                 // 文本编辑命令的目标控件（可空）

    // ---- 帮助 ----
    void showAbout();

    // ---- 检查 / ST 支持 ----
    void checkSyntax();                              // F7：全工程多语言检查
    void refreshStSupport();                         // 补全词表 + ST_CALL 目录（debounce）

    // ---- 未声明变量（红色波浪下划线 + 添加变量弹窗）----
    // 符号集由 refreshStSupport 顺带产出；标注刷新与弹窗判定见下面两个函数
    void markUndeclared();                           // 重算并下发各编辑器/画布的标注
    void markUndeclaredForTab(const QString& pouName);
    // 用户在某个编辑器里"敲完"一个标识符：判定是否未声明，是则弹添加弹窗
    void onWordCommitted(const QString& pouName, QWidget* editor,
                         const QString& word);
    // 弹窗确认后把变量写进该 POU 的声明区（ST 走分栏编辑器的定义区，
    // 其余语言走页签自带的 PouDeclPane），然后重算标注
    bool declareVar(const QString& pouName, const ladderapp::VarDecl& v);
    // 当前页签 POU 的声明区（ST 在 StPouEditor 内部，其余在 PouTab::decl）
    PouDeclPane* declPaneOf(const QString& pouName) const;

    // ---- 调试（多语言段 irvm 内嵌仿真）----
    void startDebug();
    void debugContinue();
    void debugStepCycle();
    void debugStepLine();
    void onDebugPaused(int docLine);
    void onDebugCycleFinished();
    void refreshDebugVars();
    void updateDebugUi();
    void clearPauseHighlights();

    // ---- 状态 ----
    void setDirty(bool dirty);
    void updateTitleBar();
    void pollLadder();                               // 定时对比梯形图内容置 dirty
    void ShowCritical(const QString& title, const QString& msg);  // quiet 模式写 stderr

    static bool sQuiet_;

    // ---- 主控件 ----
    QTabWidget* m_tabs{nullptr};
    QMenuBar* m_menuBar{nullptr};                    // 独立菜单栏（无边框壳内嵌）
    QMenu* m_toolMenu{nullptr};                      // 工具菜单（在线监控开关挂此处）
    QMenu* m_viewMenu{nullptr};                      // 视图菜单（各停靠面板开关）
    QAction* m_actUndo{nullptr};                     // 编辑菜单命令
    QAction* m_actRedo{nullptr};
    QAction* m_actCut{nullptr};
    QAction* m_actCopy{nullptr};
    QAction* m_actPaste{nullptr};
    QAction* m_actDelete{nullptr};
    QPointer<QWidget> m_lastTextTarget;              // 最近聚焦的文本控件（编辑菜单用）
    ProjectExplorer* m_explorer{nullptr};
    MessagePanel* m_msgs{nullptr};
    QLabel* m_pathLabel{nullptr};
    QLabel* m_stateLabel{nullptr};

    // 在线监控停靠页
    QDockWidget* m_monDock{nullptr};
    EtherCatMonitor* m_monitor{nullptr};

    // 工具箱停靠页（右区，与在线监控共用）
    QDockWidget* m_toolDock{nullptr};
    ToolboxWidget* m_toolbox{nullptr};

    // POU 页签表（键 = POU 名）
    std::map<QString, PouTab> m_pouTabs;

    // 数据类型（TYPE）页签（不属于 POU，独立管理）
    QWidget* m_typesPage{nullptr};
    StEditor* m_typesEditor{nullptr};

    // 资源使用表页签（不属于 POU，独立管理）：CODESYS"资源使用表"形态的
    // 记忆区视图（六区卡片 + 定位清单），与 MemoryDialog 共用 MemoryPanel
    QWidget* m_resPage{nullptr};
    MemoryPanel* m_resPanel{nullptr};
    void openResourceTab();
    void closeResourceTab();
    void refreshResourceTab();

    // 工程配置页签（全局变量 / 任务配置 / EtherCAT 组态）
    QWidget* m_globalsPage{nullptr};
    GlobalsDialog* m_globalsW{nullptr};
    QWidget* m_tasksPage{nullptr};
    TasksDialog* m_tasksW{nullptr};
    QWidget* m_ecPage{nullptr};
    EtherCatConfigDialog* m_ecW{nullptr};
    bool m_ecDirty{false};      // EtherCAT 页签有未应用的编辑
    QTimer m_cfgTimer;          // 配置页签变更合并（节流；编辑直接触发 changed）

    // 设备管理器页签（LA1 协议连 runtime；不属于 POU，独立管理）
    DeviceManager* m_devicePage{nullptr};
    QLabel* m_devLabel{nullptr};                     // 状态栏设备指示

    // 调试 UI
    QDockWidget* m_dbgDock{nullptr};
    QWidget* m_dbgPanelWidget{nullptr};
    QTableWidget* m_dbgVars{nullptr};
    QLabel* m_dbgState{nullptr};
    QAction* m_actStart{nullptr};
    QAction* m_actContinue{nullptr};
    QAction* m_actStep{nullptr};
    QAction* m_actStepLine{nullptr};
    QAction* m_actStop{nullptr};
    QPushButton* m_btnStart{nullptr};    // 调试面板按钮（与菜单 action 同步置灰）
    QPushButton* m_btnContinue{nullptr};
    QPushButton* m_btnStep{nullptr};
    QPushButton* m_btnStepLine{nullptr};
    QPushButton* m_btnStop{nullptr};
    StDebugger* m_dbg{nullptr};
    long long m_dbgCycle{0};
    bool m_dbgVarUpdating{false};
    std::map<std::string, int> m_dbgBase;            // POU 名 -> 文档行基（1 基）
    struct DbgRange { std::string pou; int base; int count; };
    std::vector<DbgRange> m_dbgRanges;               // 暂停行反查（POU，行）

    ladderapp::ProjectDoc m_doc;
    QString m_filePath;
    bool m_dirty{false};
    bool m_ladderReleased{false};
    std::map<QString, QString> m_ldSnapshots;        // LD POU 名 -> 电路 JSON（置 dirty 轮询）
    QTimer m_pollTimer;
    QTimer m_stRefreshTimer;                         // ST 支持刷新 debounce（300ms 单发）

    // 已登记的 IO（名字 + ladder IO 类型），EtherCAT 确认后注入梯形图 IO 列表
    std::vector<std::pair<std::string, int>> m_registeredIo;

    // 未声明变量检测：符号表（refreshStSupport 顺带产出）+ 弹窗重入闸
    VarScope m_scope;
    bool m_scopeReady{false};        // 符号表至少算过一次（空表会把一切都判成未声明）
    bool m_askingUndeclared{false};  // 添加变量弹窗正开着，不再重入
    // 梯形图 POU 名 -> 该 POU 里未声明的操作数名（小写），画布按名字判定
    QMap<QString, QSet<QString>> m_ldUndeclared;
};
