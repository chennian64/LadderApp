#pragma once
// IEC 61131-3 编辑器主窗口（v3 多语言 POU 工程，InoProShop 风格组织）：
//   左：设备树（Device → PLC 逻辑 → Application → POU/任务配置/全局变量/掉电保持变量/
//       数据类型/符号配置 + 故障诊断/网络组态/资源使用表/EtherCAT（轴·IO 位·轴组·凸轮表））
//   右：指令工具箱（分类指令树：梯形图元素/位逻辑/定时器/计数器/比较/数学/…
//       + FBD 图块 + ST 片段；双击插入当前编辑器）+ 指令测试面板
//   中：POU 多页签 —— 全部 POU 按语言打开（LD 为正式 POU 语言，每个梯形图
//       POU 一个内嵌梯形图控件实例，可关闭；新建 POU 可选 LD）
//       ST/IL 文本编辑器、FBD/SFC 图形编辑器（IL/FBD/SFC 页附变量声明表）
//   底：消息面板（F8 检查诊断，双击定位）+ 调试监视（多语言段 irvm 内嵌仿真）
//   状态栏：运行控制（网卡/模拟模式/连接/运行/暂停/停止/在线修改 + 运行状态）
//
// 声明与监控是**同一个控件**（CODESYS 口径）：每个 POU 页上方那张变量声明表，
// 离线时是纯声明表，运行模式下同一张表展开「值/准备值」两列转成监控视图。
// 因此没有独立的"监视表/在线监控面板"——变量的运行值一律回声明表看
// （runtimeActive/updateMonitorState/applyLiveValues）。
//
// 工程 v3 打开/保存；UI 与实现分离：模型在 common/ieccore，编辑器只编辑模型。
#include <QElapsedTimer>
#include <QMainWindow>
#include <QPointer>
#include <QTimer>
#include <QLabel>
#include <QMap>
#include <QSet>
#include <map>
#include <memory>
#include <utility>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/IrModel.hpp"   // feedEdgeMonitorFromDebug / refreshDebugVarsFrom 的快照形参
#include "EditorHostOptions.h"
#include "PlcTestManager.h"
#include "Theme.h"    // ladderapp::Theme（applyTheme 的参数）
#include "VarScope.h"   // m_scope 是按值成员，需要完整类型（不能只前置声明）
#include "export.h"     // LD_OPER_HINT_*（图形语言就地校验的槽类型提示，B-2）

// 调试会话期的本地高速IO 仿真器（m_hsioSim 只持指针，前置声明足够）
namespace ladderapp { class LocalHsioSim; }

// 差异回写的入参（diffcore::Result 只在 .cpp 里才被真正读取，这里一个引用足够）
namespace diffcore { struct Result; }

// virtual-PLC child process (m_vplc is a bare pointer; the full type lives in RuntimeExe.h, included in the cpp)
class RuntimeLauncher;

class QMenuBar;
class QMenu;
class QTabWidget;
class QToolBar;
class QToolButton;
class QTableWidget;
class QDockWidget;
class QPushButton;
class QComboBox;
class QJsonObject;
class QPixmap;
class MainControl;
class GlobalsDialog;
class TasksDialog;
class EtherCatConfigDialog;
class MotionConfigDialog;
class NetTopologyDialog;
class RetainVarsDialog;
class SymbolConfigDialog;
class AlarmConfigDialog;
class RecipeDialog;
class VisualizationDialog;
class StEditor;
class StDebugger;
class ProjectExplorer;
class MessagePanel;
class PouDeclPane;
class IlEditor;
class FbdEditor;
class SfcEditor;
class CfcEditor;
class DrawWidget;
class EtherCatMonitor;
class EdgeMonitorPanel;
class DebugFlowPanel;
class LocalHsioPanel;
class DeviceManager;
class BasicInstrPanel;
class ToolboxWidget;
class MemoryPanel;
class CrossRefPane;
class MVAIChatPanelHost;
class EditorPlcToolEngine;

class EditorWindow : public QMainWindow
{
    Q_OBJECT
public:
    EditorWindow();
    explicit EditorWindow(const ladderapp::EditorHostOptions& hostOpts,
                          QWidget* parent = nullptr);
    // 析构里要先断开"运行值"通路（子控件析构时会 emit varsUpdated 回来），
    // 见 .cpp 里析构函数的注释
    ~EditorWindow() override;

    // ---- 外部宿主嵌入式/可编程控制 API ----
    const ladderapp::EditorHostOptions& hostOptions() const { return m_hostOpts; }
    // 宿主关闭否决钩子：返回 true 表示由宿主拦截关闭（在 confirmDiscard 与资源释放之前触发）
    void setHostCloseVetoCallback(std::function<bool()> cb) { m_hostCloseVeto = std::move(cb); }
    void setHostViewMode(ladderapp::EditorViewMode mode,
                         const QString& targetPou = QString());
    void setHostUiFlags(unsigned flags);
    void setScopedTheme(bool scoped) { m_scopedTheme = scoped; }
    void applyHostTheme(ladderapp::Theme t);
    void setSkipClosePrompt(bool skip) { m_skipClosePrompt = skip; }

    bool loadProjectFromString(const QString& text, QString* why = nullptr);
    QString saveProjectToString(QString* why = nullptr);
    bool connectDeviceHost(const QString& host, quint16 port);
    void disconnectDeviceHost();
    bool downloadToDeviceHost(bool onlineChange, QString* why = nullptr);
    QJsonObject compileCheckCurrent();

signals:
    void projectLoaded();
    void projectDirtyChanged(bool dirty);
    void deviceConnectionChanged(bool connected);
    void hostCloseRequested();

public:

    // 程序化加载工程（--shot 演示模式/自动化用；失败弹错误框并返回 false）
    bool loadProjectFile(const QString& path);
    // 当前工程文件路径（换工程前后要能复位的那条路：无人值守闸门会临时载入
    // 一份合成工程，跑完得把它换回去，否则后面的用例看到的是别人的工程）
    QString projectFilePath() const { return m_filePath; }
    // 差异回写的落地（对侧 *EmbeddedDiffViewer.Finish(bCommit)：整表重建左 POU）。
    // 公开出来是为了让无人值守闸门能真跑这条路 —— 比较对话框是模态的，点不动。
    bool applyPouDiff(const QString& leftName, const QString& rightName,
                      const diffcore::Result& res, QString* why);
    // 只读查询：某个 POU 的正文 JSON（按语言取 ladder / sfc / cfc 里的那一份）。
    // 上面那条回写同样是"写进文档"的，无人值守要核对"文档里真变成了什么"就靠它
    //（与 SfcScene::operandAssistantGroups 同一手法：留查询口，不留第二份实现）。
    nlohmann::json pouBodyOf(const QString& name) const;
    // 打开 POU 页签（已开则选中）
    void openPou(const QString& name);
    // 打开 POU 成员页签（--shot 自动化用；转发私有的 openMemberTab）
    void openMemberTabByName(const QString& owner, const QString& member);
    // 变量改名 + **全工程引用重写**（声明表里改了名就调它；公开出来也给自检/夹具用）。
    // scopePou = 改名的那个声明表属于哪个 POU（空 = 全工程里找第一个声明它的 POU；
    // 同名局部变量在不同 POU 里是不同变量，作用域必须问清楚）。why 给人话原因。
    bool renameVariable(const QString& from, const QString& to,
                        const QString& scopePou = QString(), QString* why = nullptr);
    // 删变量 + **CFC 侧联动清理**（声明表里删了行就调它；公开出来也给自检/夹具用）。
    // scopePou = 删行的那个声明表属于哪个 POU（局部变量只在自己 POU 里可见，别越界）。
    // 落点只有 CFC：按变量名删"名字槽正好是它"的输入/输出元件 + CfcPruneConnections
    // 剪悬空线；复合表达式里的残留引用按对侧保守口径不删元件，只在消息面板报数。
    // why 只给人话的**失败**原因；"删完了但还有残留引用"这类走消息面板（返回 true）。
    bool dropVariable(const QString& name, const QString& scopePou, QString* why = nullptr);
    // Export the current graphic page (full-canvas PNG / PDF): LD canvas grab
    // / SFC, FBD whole-scene render (one page-type dispatch in
    // currentGraphPixmap). exportLadderTo writes to disk only (no dialog) for
    // self-tests/fixtures; exportLadderImage is the menu entry (asks for a file
    // name and echoes the result).
    bool exportLadderTo(const QString& path, QString* why = nullptr);
    void exportLadderImage();
    // Print the current graphic page (lightweight take on CODESYS File > Print):
    // same render path as export, with the sink being a QPrinter - scaled to the
    // page width, paged vertically; non-graphic pages are named in the status bar.
    void printLadder();
    void printCfcPages();   // CFC 逐页打印（P6）：每页一张纸 + 跨页续接标记
    // Full-canvas render of the current graphic page: LD canvas widget / SFC /
    // FBD scene. Export and print share this one page-type dispatch.
    // Non-graphic pages and empty diagrams return a null pixmap; why explains.
    // keepOut：这次出图的内容保留区（源图像素坐标），打印分幅按坐标避让切线用
    //（SceneKeepOut.h / DrawWidget::ContentKeepOutRects / PaginateGraph 的 keepOut
    // 参数）。空表 = 退回像素探针判据。
    QPixmap currentGraphPixmap(QString* why = nullptr,
                               QVector<QRect>* keepOut = nullptr) const;
    // 自动化/截图用：工程的 POU 名录（名字 + 语言名 "ld"/"st"/"fbd"/"sfc"/"il"）。
    // --uitest 的巡览按它走，换一份夹具不必改 main.cpp 里写死的名单。
    std::vector<std::pair<QString, QString>> pouRoster() const;
    // 自动化/截图用：按"保存"同一条收集路径（syncConfigTabs + syncEditorsToDoc +
    // LD 重编）写盘，但不改窗口的当前路径与未保存标记 —— 探针要验的是存盘内容，
    // 不是"窗口记得住路径"。失败返回 false（原因打到 stderr，不弹框）。
    bool saveProjectSnapshot(const QString& path);

    // 自动化用：取那个被内嵌进无边框标题栏的菜单栏。
    // **不要用 QMainWindow::menuBar()** —— 本窗口的菜单栏是外部新建、经
    // setMenuWidget 挂上去的；menuBar() 发现"没有官方菜单栏"时会另建一个并抢占
    // 菜单区，把标题栏连同内嵌的菜单栏一起顶掉（标题栏被移出窗口树并隐藏）。
    // --uitest 就踩过：第 1 帧还有标题栏，调用之后所有帧都没有了，菜单也点不到。
    QMenuBar* menuBarWidget() const { return m_menuBar; }
    // 打开数据类型（TYPE）编辑页签（已开则选中）
    void openTypes();
    void openConfig();                             // CONFIGURATION 源页签
    // 打开本地高速IO 配置页签（设备树节点双击 / 截图夹具共用）
    void openLocalHsioTab();
    // 截图/自动化：启动调试会话并单行步进 steps 次；返回最终暂停文档行（0=无）
    int startDebugAndStep(int steps);
    // 结束调试会话（自动化用）
    void stopDebug();
    // 自动化/截图模式：抑制模态错误框（错误改写 stderr），避免无人值守时阻塞
    static void SetQuietMode(bool quiet) { sQuiet_ = quiet; }
    // 反过来也要能问：EtherCatMonitor 等子控件自己有裸 QMessageBox 的失败分支，
    // 它们得知道现在有没有人按键（判据与 ShowCritical 同一条，见 .cpp）
    static bool QuietMode() { return sQuiet_; }
    // 截图/自动化：显示在线监控页并连接模拟会话（需工程已保存）
    void showMonitor();
    // 切换数值显示进制（视图菜单"显示模式" / 各面板右键菜单）：落设置并重排各处显示
    void applyDisplayRadix(int radix);
    // 工具箱条目插入路由（自动化可直调）：ld:<MNUhex> / fbd:<TYPE> / st:<片段名>
    void insertFromToolbox(const QString& id);

protected:
    void closeEvent(QCloseEvent* event) override;
    // 画布页的 Ctrl+Z/X/C/V：只在"当前页是画布且焦点不在文本控件里"时接管，
    // 其余一律放行（文本页与输入框的内建命令照旧）。
    bool eventFilter(QObject* watched, QEvent* event) override;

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
        // POU 子对象页（键 owner::member；属性另有 owner::member::Get/Set 内层条目）
        bool isMember = false;
        QString ownerName;
        std::uint64_t lastForceGen = 0;  // S2：该页签已同步的强制/准备表代次
    };

    // ---- 构建 ----
    void buildDocks();
    void buildDebugPanel();

    // ---- POU 页签 ----
    void openPouTab(const QString& name);            // 已开则选中，未开则创建
    void closePouTab(const QString& name, bool eraseDoc);
    void syncClosedTabToDoc(const QString& name);    // 关页前的单页回写（非 LD）
    void reloadPouPage(const QString& name);         // 文档 -> 已开的页签（反方向）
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
    void openMotionTab();           // 运动组态（轴组 / 凸轮表）
    void openNetTopologyTab(int slave = -1);   // 网络组态（从站拓扑 + 设备目录）
    void openRetainTab();           // 掉电保持变量（RETAIN / PERSISTENT 总览）
    void openSymbolsTab();          // 符号配置（对外导出符号清单）
    void openAlarmsTab();           // 报警配置（工程侧定义）
    void openRecipesTab();          // 配方（读当前值 / 写设备）
    void openVisualizationTab();    // 可视化（画面 + 在线预览）
    void closeGlobalsTab();
    void closeTasksTab();
    void closeEtherCatTab();
    void closeMotionTab();
    void closeNetTopologyTab();
    void closeRetainTab();
    void closeSymbolsTab();
    void closeAlarmsTab();
    void closeRecipesTab();
    void closeVisualizationTab();
    void closeHsioTab();
    void syncConfigTabs();          // 配置页签 -> 文档（保存/检查/调试前统一拉取）
    void applyEtherCatPage();       // EtherCAT 页签 -> 文档（io 段校验 + IO 登记）
    void applyMotionPage();         // 运动组态页 -> 文档（校验通过才落笔）
    void applyNetTopologyPage();    // 网络组态页 -> 文档（从站链路，落库前重编站号）
    // 网络组态页的联动：从站 -> 轴 / IO 位（页内算好条目，这里落库并挡命名冲突）
    void addAxisFromNetTopo(const ladderapp::AxisConfig& axis);
    void addBitsFromNetTopo(const std::vector<ladderapp::IoBitConfig>& bits);
    void clearDevicePersistent();   // 保持变量页的"清除设备保持数据" -> 设备管理器

    // ---- 工程文件 ----
    void newProject();
    void openProject();
    bool saveProject();
    bool saveProjectAs();
    bool doSave(const QString& path);
    // IEC 61131-10（PLCopen TC6）交换：导出用磁盘上的当前工程（先保存再导，
    // 避免内存态与导出走两条收集路径）；导入落成 .ldproj 后走完整装载路径。
    void exportPlcOpenXml();
    void importPlcOpenXml();
    bool confirmDiscard();                           // dirty 询问；false=放弃操作
    void loadFromDoc();
    void addPou();
    // POU 分组（文件夹）：新建 POU 时可指定落点；文件夹本身能建/改名/删/拖。
    // 分组只是组织信息（PouDoc::group + ProjectDoc::pouFolders），POU 名不受影响。
    void addPouInFolder(const QString& folder);
    void addPouFolder(const QString& parent);
    void renamePouFolder(const QString& path);
    void deletePouFolder(const QString& path);
    void movePouToFolder(const QString& pou, const QString& folder);
    void movePouFolder(const QString& folder, const QString& target);
    void deletePou(const QString& name);
    void renamePou(const QString& name);
    // POU 子对象
    void addMember(const QString& owner, int kind);
    void renameMember(const QString& owner, const QString& member);
    void deleteMember(const QString& owner, const QString& member);
    void openMemberTab(const QString& owner, const QString& member);
    void closeMemberTab(const QString& owner, const QString& member);
    void syncMemberTab(const QString& key, const PouTab& tab);
    void editGlobals();
    void editTasks();
    void closeTypesTab();                            // 关闭并丢弃 TYPE 页签（重建工程时）

    // ---- 设备管理器（Device 页签 + 状态栏设备指示）----
    void openDeviceManager();                        // 打开/选中 Device 页签
    // Create the device manager (with all its signal wiring) without opening its
    // tab. The recipe and visualization pages need the LA1 client while staying
    // on their own tabs; the manager lives until its tab is closed.
    DeviceManager* ensureDeviceManager();
    // 设备对象（设备树右键）：名字进工程文件 devices 段，改完立即重建树并标脏
    void renameDevice(int index);
    void showDeviceProperties(int index);
    // Replace a device: keeps its name and address, swaps the description (a shorter
    // process image or a dropped parameter is named in the dialog, never silent).
    void replaceDevice(int index);
    // Device-tree object operations: several devices / applications / device repository
    // (see the device section in ProjectDoc.hpp).
    void addDevice();
    void removeDevice(int index);
    void setActiveDevice(int index);
    void showDeviceRepository();
    // Scan the LAN for runtimes answering the LA1 Hello (protocol unchanged). The result
    // dialog can fill the address or add the found controller as a device.
    void scanDevices();
    void addApplication();
    void removeApplication(int index);
    void renameApplication(int index);
    void setActiveApplication(int index);
    // Guard before switching the loaded context (active device / active application):
    // refuse while debugging or while a device is connected -- otherwise the program in the
    // tabs, the connection in the device manager and the download target drift apart.
    bool confirmSwitchLoadedContext();
    void openLibraryManager();                       // 库管理器（导入/删除/更新/创建库）
    void openNetworkConfig();                        // 网络组态（串口/网口协议 + 服务端口）
    void openMemoryConfig();                         // 记忆区（各区容量划分 + 定位变量清单）
    void closeDeviceTab();                           // 关闭 Device 页签
    void onDeviceConnectionChanged(bool up, const QString& text);

    // 诊断定位的**唯一**出口：消息面板双击 / F4、设备诊断页双击都走这里。
    // pou = POU 名（或类型页/配置页的保留名），line = 源码行（SFC/FBD 无行号，
    // 元素定位看 element）。语言分流：ST/IL 走行号，SFC/FBD/CFC/LD 走图元 id。
    void locateDiagnostic(const QString& pou, int line, const QString& element);

    // ---- 编辑器 -> 文档同步（保存/检查/调试前统一拉取）----
    void syncEditorsToDoc(bool activeTabOnly = false);
    QString ldCircuitJson(MainControl* mc, bool withBreakpoints = true) const;

    // ---- EtherCAT 配置 + IO 登记 ----
    void etherCatConfig();
    void applyEtherCat(const ladderapp::EtherCatConfig& cfg);
    void registerEtherCatIo();
    void syncRegisteredIo();

    // ---- 在线运行控制（无独立面板：控制行进状态栏，轴/IO 状态按需弹窗，
    //      EtherCatMonitor 持有独立 RuntimeEngine）----
    void syncMonitor();
    // 在线动作（连接/应用工程改动）前的收口：同步画布 + 保证 LD IR 是新的。
    // forConnect=true 时还负责"脏了征询保存"（连接下载的是磁盘文件）。
    bool prepareOnlineDoc(bool forConnect);
    // 全部 LD POU 重编 IR（两阶段：全部成功才回写 m_doc）；dialogs=false 只
    // 进消息面板不弹窗。false = 有 POU 编不过，m_doc 保持原 IR 不动。
    bool recompileLdIr(bool dialogs);

    // ---- 声明与监控合一（CODESYS 口径：声明表就是监控表）----
    // 运行态 = 在线引擎在跑 || 本地梯形图仿真在跑 || 调试会话在跑。三者任一
    // 为真，各 POU 的声明区就切到监控态：展开「值/准备值」两列、声明结构只读、
    // 代码视图按钮禁用（运行中只能看表格）。
    bool runtimeActive() const;
    // 判定运行态并下发到各声明区（状态没变就不动，避免每帧刷标题/列宽）
    void updateMonitorState();
    // 把当前监控态下发到各声明区（运行中才新开的页签也要跟着进来）
    void applyMonitorStateToTabs();
    // 把 POU **正文**的只读态按 runtimeActive() 下发（ST/IL 文本、FBD/SFC 画布）。
    // 这件事以前散在 startDebug/stopDebug 里各写一遍 setReadOnly，与监视态是两套
    // 独立写入同一个标志（于是 FBD/SFC 在线照改、设备调试退出后再也没人解锁正文），
    // 现在只有一个派生判据：runtimeActive()。
    void applyBodyReadOnly();
    // 快照下发到各声明区的「值」列（与 LD/ST 芯片同帧）。liveQ = 本帧唯一一份
    // 「小写名 -> 显示文本」（onMonitorVars 建一次），各声明表共用，不再各建一张。
    // 只刷当前可见页；隐藏页在切回时由 currentChanged 补推最后一帧（空帧例外）。
    void applyLiveValues(const QMap<QString, QString>& liveQ);
    // 单个页签的声明表下发（在线监测帧 / 切页补推 / 本机仿真共用这一处）。
    void applyLiveValuesToTab(PouTab& tab, const QMap<QString, QString>& liveQ);
    // 声明表「值」列改值：按当前运行态转给在线引擎或调试器（强制）
    void onDeclForce(const QString& pouName, const QString& name,
                     const QString& value);

    // ---- CODESYS 式"准备值"（LD 画布在线监视态）----
    // 双击画布上的一个值 -> BOOL 直接切换准备值（不弹窗），其余弹"准备值"对话框
    // （本函数即 EditorServices 钩子的落点，由 LD 画布在监视态双击时回调）。
    // 名字按画布上的原样（大小写敏感）。
    void openPrepareValueDialog(const QString& name);
    // 监视态就地声明判据：与图形语言属性提交那条（gateGraphNames）完全同一张表
    // （m_scope + 当前 POU 实时声明表）。只查裸标识符；m_scope 未就绪时不判。
    bool monitorNameUndeclared(const QString& name) const;
    // 调试菜单「写入值」/「强制值」：把 m_ldPrepared 里的准备值下发。
    // asForce=false 走一次性写值（无 F 标记），true 走强制（带 F 标记）。
    void applyLdPrepared(bool asForce);
    // 调试菜单「释放值」：释放当前运行时的全部强制（F 标记随之消失）
    void releaseLdForces();
    // 在线对照（F7 四色外圈）的收口：accept=true 认作新基线，false 退回基线。
    void applyOnlineDiffChoice(bool accept);
    // 把当前运行时的强制表 + 本窗口的准备值表推给各图形画布（LD 的 F/p 标记、
    // FBD 芯片旁的 F 角标与 <值> 徽标 —— 两者同一份表、同一口径）。
    // 监视帧（onMonitorVars / refreshDebugVars）与每次下发动作后各调一次。
    void pushForceMarks();
    void refreshSfcFlagsForCurrentTab();
    // 单条写值/强制：按当前运行态分流（在线引擎 / 设备 / 调试会话）。force=false
    // 是一次性写值。失败时 why 给出可直接展示的原因。
    bool writeOrForceVar(const QString& name, const QString& value, bool force,
                         QString* why);
    // 单条释放强制（同上分流）。设备侧是异步请求，返回 true 表示"已发出"。
    bool releaseOneForce(const QString& name, QString* why);
    // 当前运行时的强制表（名字 -> 值文本）。没在线/没调试时为空。
    std::map<std::string, std::string> currentForceTexts();
    // 画布双击回调的 C 入口（EditorServices::SetMonitorValueHook）
    static void ldMonitorValueHook(const char* name, void* ctx);
    // 批BO：LD 画布右键「单步到此」（画布只交出断点 key，落点校验走共用的
    // onCanvasStepToElement，与 FBD/CFC/SFC 同一个出口）。
    static void ldElementStepTo(const char* key, void* ctx);
    // 批DJ：LD 在线画布右键「写入值/强制值/释放强制」（action: 0=写, 1=强制, 2=释放）
    static void ldElementOnlineAction(const char* varName, int action, void* ctx);
    // 批DN：跨 POU 剪贴板同步钩子 & LD 画布元件右键符号级操作
    static void ldClipboardPushHook(MainControl* mc, void* ctx);
    static bool ldClipboardHasHook(void* ctx);
    static bool ldClipboardPullHook(MainControl* mc, void* ctx);
    static void ldElementSymbolAction(const char* name, int action, void* ctx);
    // 批BR：LD 画布断点集变更（EditorServices::SetBreakpointChangedHook）。LD 的断点
    // 不落工程文件（身份就是"元件地址"那条下标链），宿主只能靠这一次通知——与
    // FBD/SFC/CFC 的 breakpointsChanged 信号同一职责。
    static void ldBreakpointsChanged(void* ctx);
    // 最近一帧快照里该变量的显示文本（"当前值"列用）；查不到返回空串
    QString lastValueText(const QString& name) const;
    // 该变量在工程声明表里的 IEC 类型（"值/类型"列与 BOOL 判定用）；未知返回空串
    QString ldVarType(const QString& name) const;
    // 该变量当前是否被强制；forcedTextOut 回带强制值文本（准备值对话框用）
    bool ldIsForced(const QString& name, QString* forcedTextOut) const;
    // 微分监视器：把调试会话当前变量快照（IrValue -> 0/1）喂给面板。
    // 重载给"同一拍还要刷变量表"的收口用：两处共用一份快照，不各取一次 Vars()。
    void feedEdgeMonitorFromDebug();
    void feedEdgeMonitorFromDebug(const std::map<std::string, ladderapp::IrValue>& snap);

    // ---- 本地高速IO 运行期仿真（调试会话期间驱动 LocalHsioSim）----
    // 调试会话每次 Build 后重建仿真器并挂到状态页；会话结束摘下。
    // HSC 当前值以 HSC*_CVNT/RISE/FALL 写进变量快照（监视表可见），
    // PWM 波形写虚拟通道输出位（%QX 对应位），X 拨钮写虚拟通道输入位。
    void hsioStartSimulation(bool on);
    // 按当前节拍推进仿真并返回本帧的通道变量（HSC*_CVNT/RISE/FALL）。
    // 周期收口（onDebugCycleFinished/onDebugPaused）调用一次：一次调试周期
    // 就是仿真的一拍（周期 1ms 档，高速沿按周期头电平采样）。
    std::map<std::string, long long> hsioTickFrame();
    // hsioTickFrame 的收口包装：帧存 m_hsioFrame（进调试监视表）并刷新状态页
    void refreshHsioFrame();
    // 仿真器当前 Y 电平 -> 虚拟通道输出位（PWM 波形 / 停机预设落地点）
    void hsioPushOutputs();
    ladderapp::LocalHsioSim* m_hsioSim{nullptr};   // 调试会话期有效；owns
    std::map<std::string, long long> m_hsioFrame;  // 最近一拍的通道变量（监视表附加行）

public:
    // ---- 视图缩放（对当前页签的梯形图/FBD/SFC 画布生效）----
    void ZoomCurrentView(double factor);   // factor<=0 → 回到 100%
    void SetCurrentViewZoom(double zoom);  // 直接设定绝对缩放比例（如 0.5 / 1.0 / 1.5）
    double CurrentViewZoom() const;

private:
    // ---- 工具栏（CODESYS 风格：标准工具条 + 当前编辑器工具条）----
    QToolBar* m_tbMain{nullptr};      // 新建/打开/保存 · 撤销/重做/剪贴 · 检查 · 调试 · 监控 · 缩放
    QToolBar* m_tbEdit{nullptr};      // 随页签类型切换：梯形图/ FBD / SFC 专用按钮
    QString m_tbEditKind;             // 已建好的编辑器工具条类型（"ld"/"fbd"/"sfc"/空）
    void buildToolBars();
    void rebuildEditorToolBar();
    // LD 页在前台时把该页 LD 控件自带的 "LD/FBD" 菜单挂进主窗口菜单栏（切走摘掉）。
    // 内嵌模式下控件自带菜单栏整体隐藏，不挂这条菜单就等于没有入口。
    void syncLdFbdMenu();
    QAction* m_ldFbdMenuAct{nullptr};   // 菜单栏上挂着的 LD/FBD 菜单动作（没挂=空）
    void refreshToolBarIcons();       // 切主题后重取图标（墨线色随主题变）
    void insertLdElement(int mnuCode);          // 走 MainControl::ProcessMenu
    QString currentPouLanguage() const;         // "ld"/"fbd"/"sfc"/"st"/"il"/空
    QString currentPouName() const;             // 当前页签的 POU 名（无页签为空）
    // 当前页里的梯形图画布（无则 nullptr）
    DrawWidget* ladderCanvasOf(QWidget* page) const;
    // 变量快照 -> 各 POU 编辑器的运行值显示（LD 方块芯片 / ST 内联芯片）
    void onMonitorVars(const std::map<std::string, long long>& numeric,
                       const std::map<std::string, std::string>& text);

    // ---- 工具箱（右侧停靠）----
    void showDiagnostics();                          // 设备树"故障诊断" -> 设备管理器诊断缓冲区页（GetDiag）
    void showTrace();                                // 设备树"Trace" -> 设备管理器 Trace 页
    void showResourceUsage();                        // 设备树"资源使用表" -> 资源页签
    void openCrossRef(const QString& focusName = QString());  // 工程菜单"交叉引用表…"
    void openStaticAnalysis();                                // 工程菜单"静态分析与代码度量…"
    void openPlcTestManager();                                // 工程菜单"PLC 单元测试管理器…"
    void openRenameVariable(const QString& initialName = QString());  // 工程菜单"重构：重命名变量…"
    void configureProjectProtection();                        // 文件菜单"工程保护（口令加密）…"
    void openHelpManual();                                    // 帮助菜单"帮助手册与指令参考… (F1)"
    void openGitControl();                                    // 工程菜单"版本控制 (Git)…"

    // ---- 编辑菜单（作用于当前页签编辑器：文本走内建命令，LD 走 MainControl）----
    void editUndo();
    void editRedo();
    // ---- LD 的系统剪贴板（跨工程/跨实例粘贴）----
    // 载荷 = 库侧两个 JSON 缓冲的文本打包（Circuit::ClipboardPayload），走私有
    // MIME + 纯文本兜底。见 .cpp 里三个函数的注释。
    void pushLdClipboard(MainControl* mc);
    bool pullLdClipboard(MainControl* mc);
    bool ldClipboardAvailable() const;
    void editCut();
    void editCopy();
    void editPaste();
    void editDelete();
    void updateEditMenuState();                      // 菜单展开前刷新可用性
    QWidget* activePageEditor() const;               // 当前页签的编辑器（无则 nullptr）
    MainControl* activeLdControl() const;
    // FBD 画布（编辑→剪切/复制/粘贴的转发目标；与 activeLdControl 同口径）
    FbdEditor* activeFbdEditor() const;
    SfcEditor* activeSfcEditor() const;              // SFC canvas (same contract as the FBD one above)
    CfcEditor* activeCfcEditor() const;              // CFC canvas (toolbox insert + print/PDF render source)
    QWidget* editTextTarget() const;                 // 文本编辑命令的目标控件（可空）
    // 查找/替换（Ctrl+F / Ctrl+H）：非模态对话框，目标 = 当前页的文本编辑器。
    // 图形页没有文本缓冲，入口按当前页置灰。
    void showFindReplace(bool replaceMode);
    // 后一个消息 F4 / 前一个消息 Shift+F4：消息面板的循环游标 + 定位
    void stepMessage(bool backward);

    // ---- 编译菜单 ----
    // rebuild=true 先把各 LD POU 已有的 ir 产物丢掉，逼它整篇重编 ——
    // 本工程没有增量缓存，"重新编译"若不等于此，就不该摆两个菜单项骗人。
    void compileProject(bool rebuild);
    // 清除 = 清空消息面板；清除全部 = 再连带清掉各 ST 页的断点
    void clearMessages(bool all);

    // ---- 在线菜单 ----
    void onlineLogin();                              // 登录到运行时（F9）
    void onlineLogout();                             // 退出在线（Ctrl+F8）
    void onlineDownload(bool onlineChange);          // 下载 / 在线修改（LA1 设备）
    void onlineApplyChanges();                       // 应用工程改动（本机运行时）
    void onlineReset(int kind);                      // 0 热 / 1 冷 / 2 初始值
    void toggleSimulation();                         // 仿真（勾选态 = 模拟模式）
    void toggleVirtualPlc();                         // virtual PLC (current project, LA1)
    void stopVirtualPlc(bool waitSync = false);      // stop the virtual-PLC child (async by default, sync short fallback on close)
    void pollVplcStop();
    void vplcConnectTick();                          // LA1 connect retry after the process starts
    void updateOnlineMenuState();                    // 菜单展开前刷新可用性

    // ---- 窗口菜单 + 布局持久化 ----
    void nextEditor(bool backward);                  // Ctrl+F6 / Ctrl+Shift+F6
    void closeAllEditors();
    void closeTabAt(int index);                      // 页签关闭按钮与"全部关闭"共用
    void rebuildWindowMenu();                        // aboutToShow：编辑器列表
    void applyDefaultLayout();                       // 默认停靠排布（也是"重置布局"）
    void saveWindowLayout();                         // closeEvent 里存
    bool restoreWindowLayout();                      // 构造末尾恢复；false = 没有可恢复的

    // ---- 工具菜单 ----
    void showOptions();                              // 工具→选项…
    void showLdDiff();                               // 工具→比较 POU…（LD 梯级级 / SFC 元素级 diff）
    void showProjectDiff();                          // 工具→比较工程…（两个 .ldproj 逐 POU 对照）
    void showCfcGeneratedSt();                       // 工具→查看生成的 ST（CFC）…（P9 语言模型查看器）
    void refreshSettingMenuChecks();                 // 选项页改过设置后回勾菜单项
    // 换主题的全部连带动作（调色板由 SwitchTheme 落定，这里补语法高亮 / 图标墨线 /
    // 工具条图标）。菜单与选项页共用这一条，别各写一遍。
    void applyTheme(ladderapp::Theme t);
    // LD 画布配色推送：按 EditorSettings 的"梯形图"组构建完整配色方案，
    // 设为 ladder 库的默认方案（新建画布继承）并热更新所有已存在的画布
    void ApplyLdCanvasSettings(ladderapp::Theme t);
    // LD 编辑风格（CODESYS 式/经典）推送：与配色同一条监听链
    void ApplyLdCursorStyle();
    // "操作数尺寸"改过（工具→选项→编辑器）：库侧已落盘 + 改内存态，
    // 这里作废所有 LD 画布的布局缓存（度量不在 RungFingerprint 里，
    // 只 MarkContentDirty 不够 —— 要整幅重算才会按新格子排版）
    void ApplyLdOperandSizes();

    // ---- 帮助 ----
    void showAbout();

    // ---- 检查 / ST 支持 ----
    void checkSyntax();                              // F8：全工程多语言检查
    void refreshStSupport();                         // 补全词表 + ST_CALL 目录（debounce）

    // IR 级库导出的编译回调：CompilePouIrBodiesFor（EditorWindow.cpp 文件内自由
    // 函数，openLibraryManager 注入给库管理器）—— 与 checkSyntax 同一条编译路径，
    // 保证"导出的编译产物"与检查/装载期看到的一致。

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
    // 某 POU 自己的声明名（输入助手"局部变量"那一组）。来源与符号表同源：ST 取源码
    // 声明段、其余语言取声明表；声明面板是实时编辑的，可能比文档新，所以并进去
    //（与 LD 未声明检测那条路同一优先级）。全局侧见 m_globalWords。
    QStringList localVarNamesOf(const QString& pouName) const;

    // ---- 图形语言（LD/FBD/SFC）属性提交的"就地校验" ----
    // 判据、弹窗、落库路径与 ST 的 onWordCommitted 完全同一条（同一张 m_scope +
    // 本 POU 实时声明表 + 同一个 AddVarDialog），三套语言不能各判各的。
    // asWord=true ：text 整体就是一个标识符（LD 操作数框、FBD var/out 节点名）
    //           false：text 是一段表达式（SFC 转换条件、动作体），先扫出其中的名字
    // typeHint ：槽的类型提示（LD_OPER_HINT_*，B-2）：自动声明与 AddVarDialog 的
    //           预选类型用它决定；FBD/SFC 与看不出槽语义的调用点给 ANY。
    // isIl     ：which scanner table an expression is scanned with - IL mnemonics
    //           (LD/STN/...) are not ST keywords, so scanning an IL condition
    //            with the ST table reports every mnemonic as undeclared.
    // 返回 true=放行（可以落库），false=拦住（属性框保持打开，用户改名）
    bool gateGraphNames(const QString& pouName, const QString& text,
                        QWidget* parent, bool asWord,
                        int typeHint = LD_OPER_HINT_ANY, bool isIl = false);
    // 自动声明开（键 ld/autoDeclare，**默认关**）时跳过弹窗：直接按 typeHint 落声明。
    // 关掉（默认）走三选一：就地添加变量 / 仍使用这个名字 / 回去改名。
    bool askDeclareName(const QString& pouName, const QString& name, QWidget* parent,
                        int typeHint = LD_OPER_HINT_ANY);
    // 工具→选项→常规→智能编码 的"自动声明未声明的变量"（键与 OptionsDialog
    // kKeyAutoDeclare in OptionsDialog must match). Default off = undeclared names prompt first, added only on confirmation.
    bool autoDeclareEnabled() const;
    // 静默自动声明一条（B-2）：类别照 AddVarDialog 的默认（VAR_INPUT），
    // 类型按槽提示（NUM=INT，其余=BOOL）。落库失败（没有声明表/同名）返回 false，
    // 不弹任何窗 —— 调用方决定是继续放行还是提示。
    bool autoDeclareName(const QString& pouName, const QString& name, int typeHint);
    // 属性提交后**同步**刷一次该 POU 的未声明红线（LD 只编这一个 POU 的 IR，
    // FBD/SFC 只是重扫名字）。全工程重编仍由 m_stRefreshTimer 兜底。
    void refreshGraphUndeclaredNow(const QString& pouName);
    // LD 那条路径：单 POU 的 IR 符号 -> 未声明名单 -> 直接下发画布（不等防抖）
    void refreshLdUndeclaredNow(const QString& pouName);
    // 运行期快照核对：这一帧里有没有"本 POU 用到了却没在变量表声明"的变量。
    // 运行期（IrInterpreter / 仿真器）对未声明名一律自动建槽照常执行，画布因此
    // 照样点亮、值也照样显示 —— 这里只把名单喊出来，不拦运行。
    void reportUndeclaredLive(const QString& pouName,
                              const std::map<std::string, long long>& values);
    // 梯形图库（ladder.dll）跨 DLL 钩子的落地函数，签名见 export.h 的
    // OperandCheckCallback；注册在 buildUi 里做一次性动作
    static int ldOperandCheck(int stage, const char* name, int typeHint, void* ctx);
    // 同一个跨 DLL 钩子族的第二个：LD 属性框的操作数输入框要补全，来取候选词
    //（SetOperandWordsCallback 的落地；词表与 ST 补全同一份，见 refreshStSupport）
    static char* ldOperandWords(void* ctx);
    // The third member of the same cross-DLL hook family: the structured candidate
    // table (the landing of SetOperandTableCallback). The input assistant's
    // "显示地址列" (address column) / "局部/全局分离" (separate scopes) switches
    // consume it; entries carry type/address/scope (1 = local / 0 = global /
    // 2 = keyword / -1 = unknown). The returned pointer targets the storage members
    // below and is valid **only during the synchronous call** (the library copies
    // it on the spot - same lifetime contract as LdVarTypeTable in export.h).
    static const LdOperandTable* ldOperandTable(void* ctx);
    // 当前内嵌梯形图控件所属的 POU 名（钩子只在 LD 页上才有上下文）
    QString currentLdPouName() const;
    // 当前页签的 POU 名（LD/SFC 都可比；不在可编辑页上时为空）
    QString currentComparablePouName() const;

    // ---- 双击/右键 POU 块（FBD 画布）与 ST_CALL 盒（LD 画布）进源码 ----
    // LD 侧经 EditorServices::SetOpenPouSourceHook 注册的落地函数（返回 1=已处理）
    static int ldOpenPouSource(const char* pou, void* ctx);
    // 打开被调 POU 的源码编辑页：工程/源码级库 POU 开页签（openPouTab）；IR 级
    // 库 POU 弹"无源码"提示；内建库（Standard/Extension）查无此名返回 false，
    // LD 侧据此退回参数映射对话框。FBD 侧的 pouSourceRequested 信号也走这里。
    bool openPouSourceFromCanvas(const QString& pouName);

    // ---- 调试（多语言段 irvm 内嵌仿真 + LA1 设备远程调试）----
    // 暂停行反查用的一条 POU 行区间（文档行 = base + 相对行 - 1）
    struct DbgRange { std::string pou; int base; int count; };
    // 调试镜像：一次编译产出的"可下载段 + (seg,pc)↔文档行 映射"。
    // 本机仿真与设备远程调试**共用同一份产物**：段的划分、Op 顺序、行号映射必须
    // 是同一个，否则暂停回显与断点位置会各说各话。构建过程不碰任何成员，由调用方
    // 决定把镜像交给谁 —— 内嵌解释器，或下载期缓存起来供 LA1 断点换算。
    struct DebugImage {
        std::vector<std::vector<ladderapp::IrOp>> segments;
        std::vector<std::vector<int>> opDocLines;   // [seg][pc] = 全局文档行（1 基；-1=无源行）
        // [seg][pc] = canvas element id of this segment (FBD node id / SFC step or transition id /
        // LD 元件地址 key; empty = no owner).
        // the third side table next to opDocLines: graphic languages have no source lines, so breakpoints and pause echo
        // must key on elements. **Runtime** indices splatted during expansion (compile-time spans are scattered by ExpandStCalls);
        // ops of inlined FB bodies and synthetic copies stay empty - a pause inside a body walks down to the nearest non-empty owner
        // and reports the element that called it in. ST/IL segments leave the table empty;
        // LD 段不再另编一份：段与表都直接取工程里那份 pou.ir（设备装载的就是它），
        // 见 buildDebugImage 的 LD 分支。
        std::vector<std::vector<std::string>> opElements;
        std::vector<std::string> segPous;           // 段序 -> POU 名（暂停回显用）
        // LD POU 里有指令却没有归属表（产物来自没有这张表的旧版本）：断点折不出 pc，
        // 断点面板要能点名是哪一个 POU，而不是让人对着"发了却不停"猜。
        std::vector<std::string> ldNoOwners;
        std::vector<std::pair<std::string, std::string>> addrBindings;
        std::map<std::string, int> base;            // POU 名 -> 文档行基（1 基）
        std::vector<DbgRange> ranges;               // POU 行区间（暂停行反查）
        std::map<std::string, int> typeBits;        // 变量名 -> 声明位宽（本机解释器用）
    };
    // 按给定工程文本编译出调试镜像（不下载、不建会话）。doc/projDir 分开传参是为了
    // 远程调试能编"磁盘上那一份、也就是真正下发给设备的那一份"文本，而不是内存里
    // 可能已经改过的文档 —— 映射只有与设备里跑的程序同源时才成立。
    bool buildDebugImage(const ladderapp::ProjectDoc& doc, const std::string& projDir,
                         DebugImage* out, QString* why);
    // 文档行基：按声明顺序为 ST/IL POU 分配互不重叠的行号区间（断点与暂停回显的
    // 坐标系）。同一份文档算出的结果恒定 —— 会话内的镜像、设备镜像、空闲时的断点
    // 列表都走这一处，免得三份实现各差一行。任一输出指针可空。
    static void computeDocLineBase(const ladderapp::ProjectDoc& doc,
                                   std::map<std::string, int>* base,
                                   std::vector<DbgRange>* ranges);
    void startDebug();
    // "启动"按钮/菜单的统一入口：按调试面板里的"目标"分流到本机仿真或设备远程调试
    void startDebugFromTarget();
    void debugContinue();
    void debugStepCycle();
    void debugStepLine();
    // 运行到光标（ST/IL 光标行）与画布单步到此（FBD/SFC/CFC 右键落点）：一次性断点
    // + 继续，命中暂停或停止调试即撤。不进 gutter 与断点表 —— 用户没有"打一个点"
    // 的动作，落了还得记得撤。本机与设备两条路同一套一次性表，各自折叠进自己的
    // 断点下发（collectBreakpoints / sendBreakpointsToDevice）。
    void runToCursorText();
    void runToCursorAtLine(const QString& pou, int relLine);   // 1 基 POU 内相对行
    bool stepToCanvasElement(const QString& pou, const QString& key, QString* why);
    // 三张画布右键「单步到此」的共用落点（画布只交本地 id；被拒时原因进状态栏）
    void onCanvasStepToElement(const QString& pou, const QString& key);
    void clearOneShotRun();   // 撤一次性断点并按当前路重折（命中暂停/会话收尾）
    bool oneShotRunActive() const
    {
        return !m_oneShotLines.isEmpty() || !m_oneShotElements.isEmpty();
    }
    // free run for local simulation (CODESYS "start/continue" semantics): cyclic scan, stops only on a breakpoint hit
    void startDebugFreeRun();
    void stopDebugFreeRun();
    void debugRunTick();
    void onDebugPaused(int docLine);
    void onDebugCycleFinished();
    void refreshDebugVars();
    // 同一拍的收口（暂停 / 非 free-run 周期结束）：边沿监视与变量表共用一份快照。
    // 两次 Vars() 之间没有执行，两份快照必然逐字相同 —— 取一次，两处传引用。
    void refreshDebugVarsFrom(const std::map<std::string, ladderapp::IrValue>& snap);
    // 声明类型查表：值文本按类型分流 BOOL/REAL/STRING 的排版；FB 实例的状态槽叫
    // "实例名_形参名"，所以查名时除精确匹配还要按后缀回退一次。本机仿真与设备
    // 两条路查的是同一张表、同一套回退规则 —— 两处各写一份迟早会显示成两种样子。
    static std::map<std::string, std::string> DeclTypeMapOf(const ladderapp::ProjectDoc& doc);
    const std::map<std::string, std::string>& cachedDeclTypeMap() const;
    void pushLiveValuesToTab(const QString& pouName,
                             const std::map<std::string, long long>& numeric,
                             const std::map<std::string, std::string>& text);
    // 一帧快照 -> 一个页签画布（LD/ST/SFC/FBD/CFC 的五套分发只在这里写一遍）。
    // skipHiddenCanvas：隐藏页不刷画布（与 LD 的 G12 同口径）—— 空帧例外，断开时
    // 仍逐页清，否则切回隐藏页会看到过期值且再没有人来清。
    void pushLiveCanvasToTab(const QString& pouName, PouTab& tab,
                             const std::map<std::string, long long>& numeric,
                             const std::map<std::string, std::string>& text,
                             const QMap<QString, QString>& liveQ,
                             bool skipHiddenCanvas);
    // 本帧一份「小写名 -> 显示文本」：先整数视图兜底、再被值形态覆盖（与
    // VarTableWidget 旧口径逐字一致），供声明表/ST 芯片共用。
    static QMap<QString, QString> BuildLiveQ(const std::map<std::string, long long>& numeric,
                                             const std::map<std::string, std::string>& text);
    static std::string DeclTypeLookup(const std::map<std::string, std::string>& types,
                                      const std::string& name);
    void updateDebugUi();
    void clearPauseHighlights();

    // ---- 设备远程调试（LA1 0x0090-0x0092：断点 / 单步 / 暂停位置回显）----
    // 目标设备由调试面板的"目标"下拉决定；镜像来自最近一次成功下载（见
    // onlineDownload），工程一改即作废 —— 用旧映射下发断点会落到别的指令上，
    // 是静默错误，比"不能用"更坏。
    // 前置条件汇总（连接/能力/镜像/native）；false 时 why 直接可展示 ——
    // 启动失败与"启动按钮该不该亮"用的是同一套判据，不写两遍
    bool remoteDebugReady(QString* why) const;
    void startRemoteDebug();                   // 进入设备调试：校验镜像 + 下发断点 + 起轮询
    void stopRemoteDebug();                    // 退出：清设备断点 + 停轮询 + 收面板
    void devDebugControl(const QString& cmd);  // continue / step / cycle（LA1 0x0091）
    void pollDeviceDebugStatus();              // GetDebugStatus 轮询（只在调试态跑）
    void applyRemoteDebugStatus(const QJsonObject& reply);   // 轮询/控制应答 -> 面板与高亮
    // 设备变量快照刷了（DeviceManager 的 GetVars 轮询）：只在设备调试态生效 ——
    // 非调试态这条显示通路属于内嵌解释器（见 refreshDebugVars/onMonitorVars）。
    void onDeviceVarsSnapshot();
    // GetVars 快照 -> 编辑器显示用的两份视图（整数视图 / 文本视图）；文本口径与
    // 内嵌解释器那条路完全一致（FormatIecValueText + 同一张声明类型表），否则同一个
    // 变量在"本机调试"和"设备调试"下会显示成两种样子。
    void buildDeviceVarsViews(const QJsonObject& snapshot,
                              std::map<std::string, long long>* numeric,
                              std::map<std::string, std::string>* text) const;
    // 快照 -> 调试面板变量表（名字 | 值；强制列留空，设备侧的强制在强制页）
    void fillDeviceVarsTable(const std::map<std::string, std::string>& text,
                             const std::map<std::string, long long>& numeric);
    // editor breakpoints -> (seg,pc) -> LA1 0x0090. Two sources fold into one batch: ST/IL line
    // breakpoints through opDocLines, FBD/SFC canvas element breakpoints through opElements (the
    // fold shares its rule with the local session, see ElementBreakpointOps). LD rung breakpoints
    // have no element table to fold through, so they are not sent.
    void sendBreakpointsToDevice();
    void clearAllBreakpoints();                // 统一清空全部语言页签的断点并同步调试会话/设备
    QSet<int> breakpointDocLines() const;      // 各 ST/IL 页断点 -> 全局文档行
    // enabled breakpoints of the graphic pages (FBD nodes / SFC steps and transitions) -> POU name : element key table.
    // reads the **live items on the tabs**, not m_doc: breakpoints are set via F9 right now, and at that instant syncEditorsToDoc
    // may not have run yet - same rule as breakpointDocLines reading the ST page's live breakpoint set.
    QHash<QString, QStringList> elementBreakpoints() const;
    // a pause landed on one element of a graphic segment: switch tabs and highlight it (FbdEditor/SfcEditor::HighlightElement
    // shares the exit with diagnostic jumps, so "where it paused" and "where the error is" mark the canvas the same way).
    bool highlightPauseElement(const QString& pou, const QString& element);
    void refreshBreakpointList();              // 断点汇总表（跨 POU，含未下发原因）
    // 断点在编辑器里改了：刷新汇总表；正在设备调试时立刻重新下发（断点是"点上就要
    // 生效"的交互，攒到下次启动会话会让人以为没点上）
    void onBreakpointsEdited();
    void invalidateRemoteImage(const QString& why);   // 工程一改即作废镜像（setDirty 里调）
    // 文档行 -> 切页签并高亮；返回是否找到了落点。本机与远程两条路共用。
    bool highlightDocLine(int docLine, QString* where);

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
    QMenu* m_recentMenu{nullptr};                    // 文件→最近打开的工程（MRU）
    QMenu* m_compileMenu{nullptr};                   // 编译菜单（检查/编译/清除）
    QMenu* m_onlineMenu{nullptr};                    // 在线菜单（登录/下载/复位/仿真）
    QMenu* m_windowMenu{nullptr};                    // 窗口菜单（编辑器列表在此重建）
    // 窗口菜单里"编辑器列表"那一段的锚点：aboutToShow 时删掉锚点之后的所有项重建
    QAction* m_windowListSep{nullptr};
    // 在线菜单里随连接态换启用/文案的三条
    QAction* m_actLogin{nullptr};
    QAction* m_actLogout{nullptr};
    QAction* m_actApplyChanges{nullptr};
    QAction* m_actSim{nullptr};
    QAction* m_actVplc{nullptr};                     // Online > Virtual PLC (current project)
    // virtual-PLC child + connect retry: it runs the current project (passed via --project); devport starts
    // listening only after the project is loaded/compiled, so the LA1 connect retries as BasicInstrPanel does
    std::unique_ptr<RuntimeLauncher> m_vplc;
    QString m_vplcLog;                               // child stdout/stderr persisted to disk
    quint16 m_vplcPort{0};
    bool m_vplcAutoDl{false};      // auto re-download after the LA1 handshake (aligns the breakpoint map)
    QTimer* m_vplcRetry{nullptr};
    qint64 m_vplcDeadline{0};
    QTimer* m_vplcStopTimer{nullptr};
    qint64 m_vplcStopDeadline{0};
    QAction* m_actDownload{nullptr};
    QAction* m_actOnlineChange{nullptr};
    QList<QAction*> m_actResets;                     // 热/冷/初始值复位三条（未登录时置灰）
    QPointer<QAction> m_actFind;                     // 编辑→查找（随当前页置灰）
    QPointer<QAction> m_actReplace;
    QPointer<class FindReplaceDialog> m_finder;      // 非模态，只建一次
    QPointer<class OptionsDialog> m_options;         // 同上
    int m_ldListenerId{-1};   // EditorSettings 监听器（LD 画布配色推送，析构注销）
    // 编辑菜单命令。用 QPointer 而不是裸指针：这几条 action 同时被"编辑"菜单和
    // 工具条引用，工具条重建/菜单栏换装时它们可能先于本窗口析构，
    // updateEditMenuState 每次切页签都要摸一遍，裸指针就是悬垂读。
    QPointer<QAction> m_actUndo;
    QPointer<QAction> m_actRedo;
    QPointer<QAction> m_actCut;
    QPointer<QAction> m_actCopy;
    QPointer<QAction> m_actPaste;
    QPointer<QAction> m_actDelete;
    QPointer<QWidget> m_lastTextTarget;              // 最近聚焦的文本控件（编辑菜单用）
    ProjectExplorer* m_explorer{nullptr};
    MessagePanel* m_msgs{nullptr};
    QLabel* m_pathLabel{nullptr};
    QLabel* m_posLabel{nullptr};
    QToolButton* m_zoomBtn{nullptr};
    QLabel* m_stateLabel{nullptr};
    void updateStatusIndicators();
    QString formatSymbolHoverTip(const QString& pouContext, const QString& ident) const;

    // 在线运行控制（控制行已并入状态栏；m_monitor 本身不在界面里）
    EtherCatMonitor* m_monitor{nullptr};
    bool m_monitorState{false};               // 缓存：声明区当前是否处于监控态
    QString m_lastForceMsg;                   // 强制提示去重（同句连敲不刷屏）
    // ---- CODESYS 式准备值（LD 画布）----
    // 画布双击 -> 对话框设准备值，调试菜单 写入值/强制值 把它下发。名字按画布原样
    // （大小写敏感），与 Simulate::SetForceMarks 同一口径。
    QMap<QString, QString> m_ldPrepared;
    // 最近一帧变量快照的显示文本（"准备值"对话框的"当前值"列用它）。两条监视
    // 通路（在线 onMonitorVars / 本机仿真 refreshDebugVars）都往这里写。
    std::map<std::string, std::string> m_lastValueText;
    // 在线监视最后一帧：隐藏页不逐帧刷，切回时用这一帧补推（空帧不记，见 onMonitorVars）。
    std::map<std::string, long long> m_lastMonNumeric;
    std::map<std::string, std::string> m_lastMonText;
    QAction* m_actWriteVal{nullptr};     // 调试→写入值（Ctrl+F7）
    QAction* m_actForceVal{nullptr};     // 调试→强制值（F7）
    QAction* m_actReleaseVal{nullptr};   // 调试→释放值（Alt+F7）
    QAction* m_actAcceptOnline{nullptr};  // 调试→接受在线更改为新基线
    QAction* m_actRejectOnline{nullptr};  // 调试→回退到在线基线
    // 调试菜单三条"值"命令的启用态（进入运行态才可用）
    void updateValueCmdState();

    // 工具箱停靠页（右区，与在线监控共用）
    QDockWidget* m_toolDock{nullptr};
    ToolboxWidget* m_toolbox{nullptr};

    // 基础指令测试面板停靠页（右区，默认隐藏；--uitest 靠 objectName 找它）
    QDockWidget* m_biDock{nullptr};
    BasicInstrPanel* m_biPanel{nullptr};

    // AI 助手嵌入式停靠页（右区，默认隐藏；首次展开时按需懒加载 WebEngine/MVAIChat）
    QDockWidget* m_aiDock{nullptr};
    MVAIChatPanelHost* m_aiHost{nullptr};
    std::unique_ptr<EditorPlcToolEngine> m_aiPlcEngine;
    void ensureAiAssistantInitialized();
    void refreshPouFromDoc(const QString& pouName);

    ladderapp::EditorHostOptions m_hostOpts;
    std::function<bool()> m_hostCloseVeto;
    QToolBar* m_runToolBar{nullptr};
    bool m_scopedTheme{false};
    bool m_skipClosePrompt{false};
    void applyHostViewConfig();

    // POU 页签表（键 = POU 名）
    std::map<QString, PouTab> m_pouTabs;

    // 数据类型（TYPE）页签（不属于 POU，独立管理）
    QWidget* m_typesPage{nullptr};
    StEditor* m_typesEditor{nullptr};
    // 配置（CONFIGURATION...END_CONFIGURATION）源码页签：装载期按它实例化 PROGRAM、
    // 并配置级/资源级 VAR_GLOBAL、派生 TASK 调度表（RuntimeEngine 那条链）
    QWidget* m_configPage{nullptr};
    StEditor* m_configEditor{nullptr};
    void closeConfigTab();

    // 资源使用表页签（不属于 POU，独立管理）：CODESYS"资源使用表"形态的
    // 记忆区视图（六区卡片 + 定位清单），与 MemoryDialog 共用 MemoryPanel
    QWidget* m_resPage{nullptr};
    MemoryPanel* m_resPanel{nullptr};
    void openResourceTab();
    void closeResourceTab();
    void refreshResourceTab();

    // 交叉引用表页签（不属于 POU，独立管理）：变量 -> 全工程引用点
    QWidget* m_crossRefPage{nullptr};
    CrossRefPane* m_crossRef{nullptr};
    void openCrossRefTab();
    void closeCrossRefTab();
    void gotoDefinition(const QString& pouContext, const QString& ident);
    void showTabContextMenu(const QPoint& pos);
    void addRecentProject(const QString& path);
    void rebuildRecentMenu();

    // 工程配置页签（全局变量 / 任务配置 / EtherCAT 组态）
    QWidget* m_globalsPage{nullptr};
    GlobalsDialog* m_globalsW{nullptr};
    QWidget* m_tasksPage{nullptr};
    TasksDialog* m_tasksW{nullptr};
    QWidget* m_ecPage{nullptr};
    EtherCatConfigDialog* m_ecW{nullptr};
    bool m_ecDirty{false};      // EtherCAT 页签有未应用的编辑
    // 运动组态页签（轴组 / 凸轮表）：与 EtherCAT 同为 ethercat 段，但由它独占
    // groups/camTables 两段（EtherCAT 页应用时从文档带过来，不覆盖）
    QWidget* m_motionPage{nullptr};
    MotionConfigDialog* m_motionW{nullptr};
    bool m_motionDirty{false};
    // 网络组态页签（EtherCAT 从站拓扑 + 设备目录）：草稿 = 从站链路
    QWidget* m_netTopoPage{nullptr};
    NetTopologyDialog* m_netTopoW{nullptr};
    bool m_netTopoDirty{false};
    // 掉电保持变量页签：勾选即时回写 VarDecl::retain / persistent
    QWidget* m_retainPage{nullptr};
    RetainVarsDialog* m_retainW{nullptr};
    // 符号配置页签（只读视图：每次打开/刷新按当前文档重算）
    QWidget* m_symbolsPage{nullptr};
    SymbolConfigDialog* m_symbolsW{nullptr};
    // 产品面三件（配置随工程保存；状态/预览在设备管理器或在线轮询）
    QWidget* m_alarmsPage{nullptr};
    AlarmConfigDialog* m_alarmsW{nullptr};
    QWidget* m_recipesPage{nullptr};
    RecipeDialog* m_recipesW{nullptr};
    QWidget* m_visuPage{nullptr};
    VisualizationDialog* m_visuW{nullptr};
    // 本地高速IO 页签（勾选即时改控件，保存时随 syncEditorsToDoc 汇总落盘）
    QWidget* m_hsioPage{nullptr};
    LocalHsioPanel* m_hsioW{nullptr};
    QTimer m_cfgTimer;          // 配置页签变更合并（节流；编辑直接触发 changed）

    // 设备管理器页签（LA1 协议连 runtime；不属于 POU，独立管理）
    DeviceManager* m_devicePage{nullptr};
    QLabel* m_devLabel{nullptr};                     // 状态栏设备指示

    // 调试 UI
    QDockWidget* m_dbgDock{nullptr};
    // 设备树 / 消息 两个停靠（buildDocks 里建，applyDefaultLayout 要按名字归位）
    QDockWidget* m_explorerDock{nullptr};
    QDockWidget* m_msgDock{nullptr};
    // 微分监视器（底区停靠，与消息/调试同区堆叠；登记 BOOL 变量按快照帧计沿）
    QDockWidget* m_edgeDock{nullptr};
    EdgeMonitorPanel* m_edgeMon{nullptr};
    // SFC 运行期标志面板（底区停靠，与微分监视器同区堆叠）：12 个已实现标志
    // 随当前 SFC 页显示（喂帧见 onMonitorVars / feedEdgeMonitorFromDebug），
    // 输入标志（Init/Reset/Pause/单步…）经 flagWriteRequested 交回本窗口走
    // writeOrForceVar（与画布置步同一出口）。
    QDockWidget* m_sfcFlagDock{nullptr};
    QDockWidget* m_flowDock{nullptr};
    DebugFlowPanel* m_flowPanel{nullptr};
    class SfcFlagPanel* m_sfcFlags{nullptr};
    QWidget* m_dbgPanelWidget{nullptr};
    QTableWidget* m_dbgVars{nullptr};
    // 监视表达式（CODESYS 监视窗口 Watch 1..4 的对应物）：任意只读表达式，
    // 排在监视表最上面。只在本会话内保存，不进工程文件 —— 它是"看一眼"的工具，
    // 不是程序的一部分（进工程会变成又一份要维护的清单）。
    class QLineEdit* m_watchExprInput{nullptr};
    QStringList m_watchExprs;
    QLabel* m_dbgState{nullptr};
    QAction* m_actStart{nullptr};
    QAction* m_actContinue{nullptr};
    QAction* m_actStep{nullptr};
    QAction* m_actStepLine{nullptr};
    QAction* m_actStop{nullptr};
    // 运行到光标（一次性断点 + 继续；ST/IL 光标行，画布上等价物是各画布右键的"单步到此"）
    QAction* m_actRunToCursor{nullptr};
    // 断点（转发给 LD 页 ProcessMenu，本窗口不持有断点模型）
    QAction* m_actBpToggle{nullptr};
    QAction* m_actBpDisable{nullptr};
    QPushButton* m_btnStart{nullptr};    // 调试面板按钮（与菜单 action 同步置灰）
    QPushButton* m_btnContinue{nullptr};
    QPushButton* m_btnStep{nullptr};
    QPushButton* m_btnStepLine{nullptr};
    QPushButton* m_btnStop{nullptr};
    StDebugger* m_dbg{nullptr};
    // 一次性断点（运行到光标 / 画布单步到此）：文档行与画布元素两把钥匙，命中暂停或
    // 停止调试即撤。故意不做成"真断点"——gutter 与断点表里出现一个用户没打过的点，
    // 下次会话它还在，而"运行到光标"从来都是一次性的。
    QSet<int> m_oneShotLines;
    QHash<QString, QStringList> m_oneShotElements;
    long long m_dbgCycle{0};
    QTimer m_dbgRunTimer;                          // free-run driver (the beat only paces UI refresh)
    QElapsedTimer m_dbgRunClock;                   // wall clock aligned to the interpreter clock (1ms/tick)
    bool m_dbgVarUpdating{false};
    std::map<std::string, int> m_dbgBase;            // POU 名 -> 文档行基（1 基）
    std::vector<DbgRange> m_dbgRanges;               // 暂停行反查（POU，行）
    std::vector<std::string> m_dbgSegPous;           // 段序 -> POU 名（当前会话的镜像）
    // 调试目标（面板下拉）：本机仿真用内嵌 irvm，设备走 LA1。两者互斥 ——
    // 同时跑两套会话会让"暂停位置"和"断点"各指一份程序。
    enum class DbgMode { None, Sim, Remote };
    DbgMode m_dbgMode{DbgMode::None};
    QComboBox* m_dbgTarget{nullptr};
    // 设备调试（LA1）：镜像在**下载成功那一刻**固化，连接时不重编（见 onlineDownload）
    DebugImage m_devDbgImage;
    bool m_devDbgValid{false};        // 镜像可用且没被编辑作废
    QString m_devDbgWhy;              // 不可用/作废的原因（UI 直接展示，不静默置灰）
    QTimer* m_devDbgPoll{nullptr};    // GetDebugStatus 轮询（只在远程调试态跑）
    bool m_devDbgPollBusy{false};     // 上一次轮询还没回来，不叠请求
    bool m_devDbgPaused{false};
    bool m_devDbgNative{false};       // 原生后端：断点/单步无处可挂，UI 要禁用
    int m_devDbgSeg{-1};
    int m_devDbgPc{-1};
    int m_devDbgBreakCount{0};
    bool m_devDbgSent{false};         // 本次会话是否已把断点下发过去
    // size of the last push (lines + element keys after the (seg,pc) fold): the summary label
    // shows it next to the device-side count, so a mismatch (an unmappable breakpoint) is visible
    int m_devDbgSentCount{0};
    // 批BR：折不出 (seg,pc) 的元素断点枚数（LD 产物没有归属表、元件在段里查无此 key）。
    // 这一处以前只是"少了几个落点"没人知道 —— 现象正是"设了断点、发了、却永远不停"。
    int m_devDbgUnfolded{0};
    // 断点汇总（跨 POU）+ 下发状态
    QTableWidget* m_dbgBpTable{nullptr};
    QLabel* m_dbgBpState{nullptr};
    QPushButton* m_btnBpSend{nullptr};
    QPushButton* m_btnBpClear{nullptr};

    ladderapp::ProjectDoc m_doc;
    QString m_filePath;
    QVector<PlcTestCase> m_plcTestCases;
    QString m_projectPassword;                                // 非空 = 保存时启用工程口令加密
    // S2：强制/准备表内容缓存与单调代次（未变且当前页已同步时 O(1) 早退）
    std::map<std::string, std::string> m_lastForceMap;
    std::map<std::string, std::string> m_lastPrepMap;
    std::uint64_t m_forceMarksGen{1};
    bool m_dirty{false};
    bool m_ladderReleased{false};
    struct LdPollSnapshot {
        uint64_t editGen{0};
        QString json;
    };
    std::map<QString, LdPollSnapshot> m_ldSnapshots; // LD POU 名 -> 修改版本号 + 电路 JSON（空闲 O(1) 短路）
    QTimer m_pollTimer;
    QTimer m_stRefreshTimer;                         // ST 支持刷新 debounce（300ms 单发）
    quint64 m_docVersion{1};                         // 文档变更版本号（驱动声明类型表缓存失效）
    mutable quint64 m_declTypeCacheVersion{0};
    mutable std::map<std::string, std::string> m_declTypeCache;
    bool m_stSupportSyncedAll{false};
    std::map<std::string, long long> m_lastDbgNumeric;
    std::map<std::string, std::string> m_lastDbgText;

    // 已登记的 IO（名字 + ladder IO 类型），EtherCAT 确认后注入梯形图 IO 列表
    std::vector<std::pair<std::string, int>> m_registeredIo;

    // 未声明变量检测：符号表（refreshStSupport 顺带产出）+ 弹窗重入闸
    VarScope m_scope;
    bool m_scopeReady{false};        // 符号表至少算过一次（空表会把一切都判成未声明）
    // refreshStSupport 算出的补全词表（声明表 + 类型 + POU 名 + 符号）：ST/IL 页
    // 直接推过去，LD 属性框经 ldOperandWords 钩子来取同一份
    QStringList m_stWords;
    // 同一遍算出的**全局侧**词表（全局表 + EtherCAT I/O + 轴/组状态 + 库全局），与各 POU
    // 自己的局部名一起喂给输入助手的"局部/全局"两组（见 localVarNamesOf）。
    QStringList m_globalWords;
    // Storage behind the structured candidate table (the ldOperandTable hook
    // returns pointers into it): an entry's const char* points at the constData
    // of a QByteArray inside m_operandTableBytes - a QString::toUtf8() temporary
    // must not be referenced (it dies when the call ends). Synchronous-call
    // semantics: rebuilt as a whole on every hook entry, and the library copies
    // the table on the spot.
    std::vector<LdOperandEntry> m_operandTableStore;
    std::vector<QByteArray> m_operandTableBytes;
    LdOperandTable m_operandTableHdr;
    bool m_askingUndeclared{false};  // 添加变量弹窗正开着，不再重入
    // 已经排进事件队列、等着同步重算红线的那个 POU（同一次属性提交里
    // "提交前校验"与"提交后通知"都会要求各刷一次，去重成一次）
    QSet<QString> m_graphRefreshPending;
    // 梯形图 POU 名 -> 该 POU 里未声明的操作数名（小写），画布按名字判定
    QMap<QString, QSet<QString>> m_ldUndeclared;
    // POU 名 -> 已经向用户喊过的那组未声明名（排序后拼接）。在线帧 200ms 一帧，
    // 同一组名字只报一次；名单变了（新加了未声明变量 / 补齐了声明）才再报
    QMap<QString, QString> m_undeclaredLiveReported;
};
