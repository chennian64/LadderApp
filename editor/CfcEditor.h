#pragma once
// CFC（连续功能图）画布编辑器。
//
// 架构与 FbdEditor 同一形态（QGraphicsView 图元制），但**模型是唯一真相**：
// CfcScene 持有一份 CfcGraph，图元只投影它的某个元件；任何改动先落模型再重画。
// 这么做的理由是对侧的文档形态 —— CODESYS 的 CFC 文档就是一张扁平 Items 表
// （[CO]CFCItemList + item.OwningList.Owner 上溯），连线的几何另存一张表
// （[CO]CFCRoutingPathTable）。图元里不养第二份状态，就不会出现"画布看着对、
// 存档/编译是另一回事"的老毛病。
//
// 与 CODESYS 观感对齐的点：引脚是元件边框上的小短桩、块名/实例名/引脚标签都是
// 可双击就地编辑的文本项（[CE]CFCSynEdTextCell 的内嵌编辑等价物，这里用 QLineEdit
// 覆盖层）、连接标号画成虚线多边形（[CE]CFCSourceConnectionMarkCell.cs:82-99）。
#ifndef CFCEditorH
#define CFCEditorH

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <QGraphicsObject>
#include <QGraphicsScene>
#include <QHash>
#include <QMap>
#include <QPixmap>
#include <QString>
#include <QWidget>
#include "SnapshotUndoStack.hpp"

#include "ladderapp/iec/CfcModel.hpp"

class CfcView;
class QLineEdit;
class QToolButton;
class QActionGroup;

using ladderapp::CfcElement;
using ladderapp::CfcGraph;

// ---- 画布鼠标工具（工具箱"CFC 图"组的 指针 / 输入引脚 / 输出引脚）----
// 与 CODESYS 同一口径：这些**不是元件**，而是改变下一次点击语义的粘性工具
//（实机工具箱头三项就是它们）。指针 = 常规选择/拖拽；两个引脚工具 = 点谁给谁
// 加一脚（对侧 [CE]AddInputPinToComplexElementCommand /
// AddOutputPinToComplexElementCommand，见 refs/codesys-cfc/cfc-editor）。
// 控制点工具（对侧 RoutingTable 的交互）随 P5 绕径路由一起落，此处先不列。
enum class CfcTool {
    Select = 0,
    AddInputPin,
    AddOutputPin,
};

// ---- 元件图元 ----
class CfcScene;

class CfcElementItem : public QGraphicsObject
{
    Q_OBJECT
public:
    CfcElementItem(CfcScene* scene, long elementId);

    QRectF boundingRect() const override;
    QPainterPath shape() const override;
    void paint(QPainter* p, const QStyleOptionGraphicsItem* opt, QWidget* w) override;

    long elementId() const { return m_id; }

    // 引脚桩的图元内坐标（命中与连线端点共用一处算法，别两边各算一遍）
    QPointF inputPinPos(int i) const;
    QPointF outputPinPos(int j) const;
    int inputPinAt(const QPointF& local) const;   // -1 = 不在任何输入桩上
    int outputPinAt(const QPointF& local) const;

    // 就地编辑的落点：返回该坐标落在哪个文本槽（-1 = 没有）
    // 槽序 = 模型的 texts 下标约定（输入标签｜输出标签｜块名｜实例名）
    int textSlotAt(const QPointF& local) const;
    QRectF textSlotRect(int slot) const;

    // 文本换行后的绘制高度（注释元件按内容长高）
    QSizeF contentSize() const;
    // 元件"身体"的图元内矩形（不含引脚桩/角标留白）—— 路由障碍用这个，
    // 用 boundingRect 会把值芯片也算进去，线会被推得过远。
    QRectF bodyRect() const
    {
        const QSizeF s = contentSize();
        return QRectF(0, 0, s.width(), s.height());
    }
    // 内容变了（块名变长会撑宽边框）：先通知场景几何将变，再重画。
    // prepareGeometryChange 是 protected，图元外部不能直接调，所以留这个口。
    void RefreshGeometry();

    // ---- 在线监视 / 调试角标（纯显示通道，不参与求值、不动模型）----
    // 值芯片：画在元件右侧（与 FBD 的 var/out 芯片同一观感），只对"文本是操作数名"
    // 的元件（输入/输出/源·汇标号）有意义 —— 盒的引脚是形参槽，没有单个可显示的值。
    void setLive(const QString& text);
    QString live() const { return m_live; }
    // 强制 / 准备值：红 F 角标 + 蓝 <值> 徽标（与 LD/FBD 同口径；名字小写匹配）
    void setForceMark(bool forced, const QString& prepared);
    bool forced() const { return m_forced; }
    QString prepared() const { return m_prepared; }
    // 断点角标：0 = 无 / 1 = 启用（实心红点）/ 2 = 禁用（空心圈）
    void setBreakpointState(int state);
    int breakpointState() const { return m_bp; }

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* ev) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* ev) override;

private:
    CfcScene* m_scene;
    long m_id;
    QString m_live;          // 在线值芯片文本（空 = 不画）
    bool m_forced = false;   // 红 F 角标
    QString m_prepared;      // 蓝 <值> 徽标（准备值）
    int m_bp = 0;            // 0 无 / 1 启用 / 2 禁用
};

// ---- 连线图元（正交折线；几何只在有控制点时才进模型） ----
class CfcWireItem : public QGraphicsItem
{
public:
    CfcWireItem(CfcScene* scene, long connectionId, bool rebuildNow = true);
    QRectF boundingRect() const override;
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    long connectionId() const { return m_id; }
    void Rebuild();     // 端点变了就重算折线
    QPainterPath path() const { return m_path; }
    // 落在这条折线上的干线结点（关节）：场景 RefreshJoints 统一算好后按线分发。
    // 画成 4×4 黑点（对侧 [CE]GfxEdAdapter.DrawConnection 的 FillEllipse 口径）。
    void SetJoints(const std::vector<ladderapp::CfcPoint>& onPath)
    {
        m_joints = onPath;
        update();
    }

private:
    CfcScene* m_scene;
    long m_id;
    QPainterPath m_path;
    std::vector<ladderapp::CfcPoint> m_joints;
};

// ---- 场景：模型 + 图元表 ----
class CfcScene : public QGraphicsScene
{
    Q_OBJECT
public:
    explicit CfcScene(QObject* parent = nullptr);

    void LoadGraph(const CfcGraph& g);
    CfcGraph Graph() const;                    // 位置/修饰以图元为准回写

    // 元件与连线的增删（全部先改模型，再同步图元）
    long InsertElement(ladderapp::cfc::Kind kind, const QPointF& at,
                       const QString& initialName = QString());
    // 插入指定接口的 POU 运算块（FB/FUNCTION），返回新元件 id
    long InsertPouBox(const QPointF& at, const QString& pouName,
                      const QStringList& inputNames, const QStringList& outputNames,
                      bool isFunction = false);
    // 修改页幅面与名称/说明（对侧 EditWorkingSheetDialog / EditPageSizeCommand）
    bool SetPageGeometry(long pageId, double w, double h,
                         const QString& name = QString(),
                         const QString& desc = QString());
    void RemoveElements(const QVector<long>& ids);
    bool Connect(long sourcePinId, long destPinId);   // 一个输入脚只允许一条线
    void RemoveConnections(const QVector<long>& ids);
    // 粘贴子图：重新发号 + 按 offset 平移，内部连接照搬（跨选区的线不带过来）。
    // 返回新元件 id 列表（已选中）。
    QVector<long> PasteSubGraph(const CfcGraph& sub, const QPointF& offset);
    void SetText(long elementId, int slot, const QString& text);
    void AddPin(long elementId, bool input);
    void RemovePin(long elementId, bool input, int index);
    void ToggleNegate(long elementId, bool input, int index);
    // 引脚修饰与调用形态的画布入口（此前这些字段只有模型/编译侧，用户点不出来）：
    // S= / R= / REF=（setReset，对侧 AbstractCFCPin 的目标侧修饰）。REF= 我方运行时
    // 不支持，但**要能点得出来** —— 对侧也是"能标出来、编译期点名报错"（CFCOutputElement
    // 的 RefAssignNotSupported），藏起来等于让用户以为没这功能。
    bool SetPinSetReset(long elementId, bool input, int index, int setReset);
    // 调用种类：只放开已实现的 0 运算符 / 1 函数调用 / 3 FB 实例调用 / 7 只调用不取值
    // （其余值是存档兼容位，菜单里不出现）
    bool SetKindOfCall(long elementId, int kind);
    // 可扩展输入（AND/OR/MIN/MAX 这类）：加/删一个输入脚。非可扩展的盒不给加（对侧
    // BoxTreePainter.CanInsertInput 同一判据）。
    bool CanExtendInputs(const CfcElement& e) const;
    bool AddExtensibleInput(long elementId);
    bool RemoveExtensibleInput(long elementId);
    // 删除未用的输入脚（对侧 RemoveUnusedFBParams）：没连线的可扩展脚整批摘掉，返回条数
    int RemoveUnusedPins(long elementId);
    // EN/ENO 门（对侧 SingleEnEnoAction）：开 = 0 号位插 EN 输入脚 + ENO 输出脚，
    // 关 = 摘掉这两枚（规则与引脚表同步在 CfcSetEnEno，别只翻 enEno 标志）。
    // 运算符盒没有调用体，返回 false 并把原因写进 why。
    bool SetEnEno(long elementId, bool on, QString* why);

    const CfcElement* element(long id) const;
    CfcElement* elementMut(long id);
    const ladderapp::CfcConnection* connection(long id) const;
    long pinOwnerElement(long pinId) const;      // -1 = 未知
    CfcElementItem* itemFor(long elementId) const;

    // 引脚的 scene 坐标：连线端点与拖线橡皮筋共用一处算法
    QPointF pinAbsPos(long pinId) const;
    // 反馈显示（纯展示，判据在模型侧的 CfcAnalyzeOrder）：
    // "这个输入脚读上一拍"、"这条线是反馈线"
    bool isFeedbackInput(long elementId, int inputIndex) const;
    bool isFeedbackWire(long connectionId) const;
    // 拖动某个元件时只重算与它相连的线（全选重算在元件一多就会变成拖动卡顿）
    void SyncWiresFor(long elementId);

    // 名字闸门（与 FBD 同一条：提交那一刻查编译期那张表，不新建就不问）
    void SetNameGate(std::function<bool(const QString& text, QWidget* parent)> gate)
    { m_nameGate = std::move(gate); }
    bool ApproveName(const QString& text, QWidget* parent);

    // ---- 页（P4：对侧页是一等 item，元素靠 pageId 归属）----
    // currentPage() == -1 表示"显示全部页"：没有页的旧图就是这个状态，行为与从前逐字一致。
    long currentPage() const { return m_currentPage; }
    void SetCurrentPage(long pageId);                 // -1 = 全部页
    bool MovePage(long pageId, int delta);            // 页序（不改发射序）；无变化返回 false
    bool SetElementPage(long elementId, long pageId); // 把元件归入某页；无变化返回 false
    bool MoveSelectedToPage(long pageId);
    // 越界判据：这些页上有不属于其幅面的元件（对侧拦在"编辑工作表"对话框，
    // [CE]EditWorkingSheetDialog.cs:91-194；我方先画出来，让画布和对话框共用一份判定）
    bool pageHasOutOfBounds(long pageId) const { return m_outsidePages.count(pageId) > 0; }
    // 执行次序徽标：对侧画在元件右上角的淡绿小方块里（实机参考图里 RS=0、qq=1），
    // 编号就是"产出语句的元件在 items 里的次序"（[CO]FillExecutionOrderTableVisitor.cs:22-33
    // 只给 HasExecutionOrder 的元件编号：盒/构造器/跳转/标签/输出/返回）
    int orderBadge(long elementId) const
    {
        auto it = m_orderBadge.find(elementId);
        return it == m_orderBadge.end() ? -1 : it->second;
    }
    QVector<long> elementsOutsidePage(long pageId) const;
    std::vector<long> pageIds() const;
    // Ctrl+双击网标 → 跳到对端所在的页（对侧 GetNeighborCell：
    // [CE]CFCSourceConnectionMarkCell.cs:41-52、CFCSinkConnectionMarkCell.cs:39-49）
    bool JumpToMarkNeighbor(long elementId, std::string& why);

    // ---- 在线监视 / 调试（P6，纯显示通道：不参与求值、不改模型字节）----
    // 值芯片：键按小写匹配（与 FBD/LD 同口径）。只有"文本是操作数名"的元件
    // （输入/输出/源·汇标号）会命中 —— 盒引脚是形参槽，没有单个值可显示。
    // SetLiveValues 是旧入口（自己建小写表）；宿主每帧走 SetLiveValuesLowered，
    // 一帧只建一张表、所有页签共用。返回 true = 表变了并已摊过。
    void SetLiveValues(const std::map<std::string, std::string>& lowerText);
    bool SetLiveValuesLowered(const QMap<QString, QString>& live);
    // 强制 / 准备值角标（红 F + 蓝 <值>）；LoadGraph 后重放（同 m_undeclared 的理由）。
    void SetForceMarks(const std::map<std::string, std::string>& forced,
                       const std::map<std::string, std::string>& prepared);
    // 这一格现在被强制着没（菜单用它决定"释放强制"可不可点）
    bool IsForced(const QString& name) const;
    // 这一格现在的在线文本（写值对话框拿它当初值；没有值给空串）
    QString LiveTextOf(const QString& name) const;
    // 元素断点（F9 三态）：state 0 无 / 1 启用 / 2 禁用，与 FBD 同口径。
    void SetBreakpoints(const std::map<long, int>& states);
    std::map<long, int> Breakpoints() const { return m_breakpoints; }
    // F9：选中集三态切换。无选中/无可断点元件 -> 返回 false 并给原因（状态栏提示用）
    bool ToggleBreakpointOnSelected(QString* why);
    void ClearBreakpoints();
    // 连线按流量着色（近似）：源元件文本是操作数且其值已知 -> hot。
    // 返回 false = 这条线的值未知（画中性色）。见 SetLiveValues 的说明。
    bool WireLiveHot(long connectionId, bool& hot) const;
    // 元件上能显示值芯片的"操作数名"（非简单标识符 -> 空串）
    static QString OperandNameOf(const CfcElement& e);

    // ---- 绕径路由与控制点（P5）----
    // 元件包围盒（scene 坐标）当路由障碍；excludeA/excludeB 是两端宿主元件（不挡自己）。
    std::vector<ladderapp::CfcRect> ObstacleRects(long excludeA, long excludeB) const;
    // 一条连线的当前折线：有存盘路径用存盘，否则按 CfcRouteOrthogonal 现算（避障）。
    std::vector<ladderapp::CfcPoint> RouteFor(long connectionId) const;
    // 绕行失败（碰撞提示，对侧 RoutingTable._unroutableConnections 口径）：
    // 这条线最后是不是"回退候选"撑着的（true = 警示态：画虚线橙红 + 状态栏提示）。
    bool RouteConflict(long connectionId) const;
    int RouteConflictCount() const;
    // 控制点编辑（改模型 paths 后重建那条线）。返回新控制点下标，-1 = 失败。
    // 干线结点（joint）处**不允许**下控制点（对侧 GfxEdAdapter 双击连线判据：
    // connectionIds>0 && !IsJoint 才 CreateControlpoint）—— joint 是共享干路的分叉点，
    // 在那里下控制点会把别人的干路掰弯。拒绝时 why 带原因。
    int AddControlPointOn(long connectionId, const QPointF& at, QString* why = nullptr);
    bool MoveControlPointOn(long connectionId, int index, const QPointF& at);
    bool RemoveControlPointOn(long connectionId, int index);
    void ClearRoutingOn(long connectionId);
    void SetRoutingLocked(long connectionId, bool locked);
    bool RoutingLocked(long connectionId) const;
    // 命中测试：离 scenePt 最近的控制点（<=tol 才返回），-1 = 没有。
    int ControlPointAt(long connectionId, const QPointF& scenePt, double tol) const;
    // 命中测试：落在哪条连线的折线上（<=tol），-1 = 没有。
    long WireAt(const QPointF& scenePt, double tol) const;
    // 线段拖动（对侧 MoveConnectionLineAction）：命中线段（<=tol），-1 = 没有。
    int SegmentAt(long connectionId, const QPointF& scenePt, double tol) const;
    // 该线段能否拖动：两端都不是 joint，且不碰首尾引脚点（拖引脚等于挪块）。
    // 对侧把"任一端点是 joint 的段"判为不可拖（共享干路掰不动），这里对称收紧。
    bool CanDragSegment(long connectionId, int segIndex) const;
    bool MoveSegmentOn(long connectionId, int segIndex, int delta);
    QGraphicsItem* itemForWire(long connectionId) const;   // 纯点击选中用

    // ---- 干线结点（关节，P5 收尾）----
    // 全图 joint 点列（场景在每次几何变化后重算，派生属性不进模型）。
    std::vector<ladderapp::CfcPoint> JointPoints() const { return m_jointPoints; }
    // scenePt 是否落在某个 joint 上（tol 内）—— 双击下控制点要先问它。
    bool IsJointPoint(const QPointF& scenePt, double tol = 6.0) const;

    // ---- 分组（[CE]AbstractElementGroupAction；纯组织信息，不改发射序/不改存档语义）----
    // 组号就是模型的 CfcElement::groupId（JSON 稀疏键已往返）。画布做两件事：
    // 给选中集盖号 / 取消它们所在的组，并把组画成虚线框（见 drawForeground）。
    long GroupSelection();           // 返回新组号，0 = 无选中或没有可分组元件
    int UngroupSelection();          // 取消选中元件所在的组（整组一起取消，对侧口径），返回复位条数
    bool SelectionHasGroup() const;  // 选中集里有没有已分组的元件（菜单置灰用）
    // 全图分组（组号升序，每组按文档序给成员 id）—— 画框与"拖一个动整组"共用一份数据。
    std::vector<std::pair<long, std::vector<long>>> Groups() const;
    // 选中集里的元件 id（excludePages=true 时滤掉页 —— 页是容器，不参与分组/叠放/自动连）
    QVector<long> SelectedElementIds(bool excludePages = true) const;

    // ---- 叠放序（**改发射序**，菜单必须先向用户确认再调）----
    bool SendSelectionToFront();
    bool SendSelectionToBack();
    // 执行次序三命令里的另两条（对侧 [CE]OrderByTopologyCommand 是选中域整理、
    // SetExecutionOrderCommand 是手动钉第 N 位；整图那条 = OrderByTopology 已有）
    bool OrderTopologySelection();          // 只挪选中的元件，未选中的一格不动
    bool SetPinnedOrder(long id, int ordinal);
    bool StepExecutionOrder(long id, int delta);   // 执行次序上移(-1)/下移(+1)
    int OrdinalOf(long id) const;           // 当前发射名次（-1 = 不产出语句）
    int EmitterCount() const;

    // ---- 对侧 CFC 画布对齐命令（SelectConnected / ConnectSelected / ResetPins / RerouteAll / Wire<->Mark）----
    int SelectConnectedElements(const QVector<long>& seedIds);
    int ConnectSelectedElements();
    int ResetPins(long elementId);
    int RerouteAllConnections();
    bool ConvertWireToMarks(long connectionId, QString* markNameOut = nullptr);
    bool ConvertMarksToWire(long markElementId);

    // 网格吸附开关（缺省开启）
    bool SnapToGrid() const { return m_snapToGrid; }
    void SetSnapToGrid(bool on) { m_snapToGrid = on; }

    // ---- 自动连线（拖动落点贴合，对侧"拖动时贴合引脚自动连"）----
    // 对刚移动过的元件，把它的空闲输入脚与附近空闲输出脚对接（两个方向都试），
    // 落点距离 <= snapRadius 才接；一个输入脚仍只留一条线（Connect 已有该口径）。
    // 返回新建连线数。纯交互糖，不改语义。
    int AutoConnectOnDrop(const QVector<long>& movedIds, double snapRadius = 12.0);
    // 拖动贴合自动连线的开关（右键菜单可切；缺省开 —— 与对侧"贴合的引脚自动连"同旨）。
    // 半径取半个栅格步（12 = Step/2），只有**刻意对齐**的引脚才会触发，不误连。
    bool AutoConnectEnabled() const { return m_autoConnect; }
    void SetAutoConnectEnabled(bool on) { m_autoConnect = on; }
    // 拖动落点自动连线的记账：itemChange 报"动过谁"，松手时 TakeMovedIds 取走。
    void BeginMoveTracking();
    bool MoveTracking() const { return m_trackMoves; }
    void NoteElementMoved(long elementId);
    QVector<long> TakeMovedIds();
    void FinishMoveDrag();                         // 松手后补齐合并的 RefreshJoints + graphChanged
    // 拖一个动整组：组内其它成员跟着平移（itemChange 里调；闸门防递归）。
    bool GroupDragGuard() const;
    void ShiftGroupSiblings(long movedId, const QPointF& delta);

    // ---- 连线按数据类型着色（P8；纯显示，不改模型字节）----
    // 宿主下发"操作数名(小写) -> 类型文本"表；画布按源元件的操作数名查类型，
    // 再经 CfcTypeColorSlot 得颜色档。**缺省关闭**：关闭时渲染与从前逐像素一致。
    void SetWireTypeMap(std::map<std::string, std::string> lowerNameToType);
    void SetWireColorEnabled(bool on);
    bool WireColorEnabled() const { return m_wireColor; }
    int WireColorSlot(long connectionId) const;   // 0 = 默认（不着色）
    QColor ResolveWireSlotColor(int slot) const;
    void SetCustomWireColors(const std::map<int, QColor>& colors);
    std::map<int, QColor> CustomWireColors() const { return m_customWireColors; }

    // ---- 影子图元（P9 合并 diff；纯显示通道，不进模型）----
    void SetShadows(std::vector<ladderapp::CfcShadow> shadows);
    void ClearShadows();

    // 拖线状态（起点引脚 id，-1 = 没在拖）
    long dragSourcePin() const { return m_dragPin; }
    void BeginPinDrag(long pinId) { m_dragPin = pinId; m_dragTo = pinAbsPos(pinId); update(); }
    void EndPinDrag() { m_dragPin = -1; update(); }
    QPointF dragCursor() const { return m_dragTo; }
    void SetDragCursor(const QPointF& p) { m_dragTo = p; update(); }
    void drawForeground(QPainter* p, const QRectF& rect) override;

    // 在线/调试态只读锁：禁用图元拖动与拖线，保留点击选中
    void SetLocked(bool on);
    bool Locked() const { return m_locked; }

    // 鼠标工具（见 CfcTool 的说明）。粘性：由宿主（工具箱）切换，点完不复位。
    void SetTool(CfcTool t) { m_tool = t; }
    CfcTool Tool() const { return m_tool; }
    // 复杂元件（盒/选择器/合成器）才可加脚；给视图与拖放共用一份判据
    static bool CanAddPin(const ladderapp::CfcElement& e);

    static constexpr double Step() { return 24.0; }   // 与 FBD 同一吸附粒度

signals:
    void aboutToRebuild();                             // RebuildAll 销毁旧图元前通知关闭浮层
    void graphChanged();
    void pouSourceRequested(const QString& pouName);   // 双击 POU 块名 -> 打开源码
    void inlineEditRequested(CfcElementItem* item, int slot);
    void pageJumpRequested(long pageId);               // Ctrl+双击网标 -> 跳到对端所在页

private:
    void RebuildAll();
    void SyncWires();
    void InvalidateGraphIndex();                   // 拓扑变更时标脏，延迟重建常驻哈希索引
    void EnsureGraphIndex() const;
    void RefreshJoints(bool invalidateCache = true);     // 全图折线 -> CfcMarkJoints -> 按线分发（派生显示属性）
    // 共享起点的整组路由（对侧 RouteAllConnections 的 joint 语义）：RouteFor 懒建
    // 缓存；图/几何一变就置脏。分组只按 sourcePinId，存盘路径原样作固定干路。
    void InvalidateRouteCache();
    void EnsureRouteCache() const;
    std::vector<ladderapp::CfcRect> RouteObstaclesFor(
        const ladderapp::CfcConnection& c) const;
    std::vector<ladderapp::CfcPoint> RouteSingle(
        long connectionId, ladderapp::CfcRouteReport* report) const;
    void RefreshFeedback();
    void RefreshPages();          // 当前页可见性 + 越界页集合（模型是唯一真相，这里只算投影）
    void RefreshDerived();        // 执行次序徽标（发射序里"产出语句"的元件编号）
    std::map<long, int> m_orderBadge;
    void ApplyPageVisibility();
    long m_currentPage = -1;      // -1 = 显示全部页
    std::set<long> m_outsidePages;
    CfcGraph m_graph;
    std::set<long> m_feedbackWires;
    std::set<std::pair<long, int>> m_feedbackInputs;
    std::map<long, CfcElementItem*> m_items;
    std::map<long, CfcWireItem*> m_wires;
    struct PinIndexEntry {
        long elementId = -1;
        int pinIndex = -1;
        bool input = false;
    };
    mutable QHash<long, PinIndexEntry> m_pinIndex;     // pinId -> 宿主元件与引脚位
    mutable QHash<long, size_t> m_elemIndex;           // elementId -> m_graph.items 下标
    mutable QHash<long, size_t> m_connIndex;           // connectionId -> m_graph.connections 下标
    mutable bool m_graphIndexDirty = true;
    std::vector<ladderapp::CfcPoint> m_jointPoints;   // 全图干线结点（重算而来，不进模型）
    // 每条线最后一次路由的报告（RouteFor 是 const：画布/命中测试到处在问几何，
    // 缓存写在这里，mutable 兜住"只读接口顺手记一笔"）
    mutable std::map<long, ladderapp::CfcRouteReport> m_routeReport;
    // 分组路由缓存：同起点的一组线一次算完（短路共享 + T 形并入）。mutable 理由
    // 同 m_routeReport；m_routeCacheDirty 在图/元件位置变化时置脏（见各 Sync/Rebuild）。
    mutable std::map<long, std::vector<ladderapp::CfcPoint>> m_routeCache;
    mutable bool m_routeCacheDirty = true;
    std::vector<ladderapp::CfcShadow> m_shadows;   // 合并 diff 的影子图元（不落模型）
    std::map<std::string, std::string> m_typeMap;  // 操作数名(小写) -> 类型文本（连线着色用）
    bool m_wireColor = false;                      // 连线按类型着色开关（缺省关＝渲染不变）
    std::map<int, QColor> m_customWireColors;      // 用户自定义的连线类型配色表
    bool m_snapToGrid = true;                      // 网格吸附开关（缺省开）
    std::set<long> m_moved;                        // 拖动期间动过的元件（自动连线用）
    bool m_trackMoves = false;                     // 只在鼠标按下到松手之间记账
    bool m_dragDeferredFlush = false;              // 拖动期间延迟 RefreshJoints / graphChanged
    bool m_autoConnect = true;                     // 拖动贴合自动连线（右键菜单可关）
    bool m_groupDragGuard = false;                 // 整组平移的重入闸（防递归）
    long m_dragPin = -1;
    QPointF m_dragTo;
    bool m_locked = false;
    CfcTool m_tool = CfcTool::Select;
    std::function<bool(const QString&, QWidget*)> m_nameGate;
    // ---- 在线监视态（纯显示；LoadGraph 后由 ApplyOnlineMarks 重放）----
    QMap<QString, QString> m_liveText;                  // 小写名 -> 值文本（与宿主共享帧表）
    QHash<long, int> m_wireLiveState;                   // connectionId -> -1未知/0冷/1热（用于增量刷线）
    std::map<std::string, std::string> m_forced;        // 小写名 -> 强制值文本
    std::map<std::string, std::string> m_prepared;      // 小写名 -> 准备值文本
    std::map<long, int> m_breakpoints;                  // 元件 id -> 断点态（0/1/2）
    void ApplyOnlineMarks();                            // 把上面三张表摊到图元
};

// ---- 编辑器部件（宿主只认这一层） ----
class CfcEditor : public QWidget
{
    Q_OBJECT
public:
    explicit CfcEditor(QWidget* parent = nullptr);
    ~CfcEditor() override;

    void LoadFrom(const CfcGraph& g);
    CfcGraph Graph() const;

    // 整幅渲染（打印/导出与 LD、FBD 同一口径：抓全图再分页）
    // keepOut：导出位图像素坐标下的内容保留区（打印分幅按坐标避让切线用，
    // 见 SceneKeepOut.h）。给 nullptr 时行为与既有一致。
    QPixmap RenderFullCanvas(QVector<QRect>* keepOut = nullptr) const;
    // 逐页渲染（P6）：页名当标题，跨页网标的续接页画在标记旁。
    // 没有页的旧图返回空图（调用方据此回退到 RenderFullCanvas）。
    std::vector<long> PageIds() const;
    QPixmap RenderPage(long pageId);

    // 在线/调试态整块只读（宿主 applyMonitorStateToTabs 下发）
    void SetEditLocked(bool on);
    bool EditLocked() const { return m_editLocked; }

    // 连线按数据类型着色（P8）：宿主下发"操作数名(小写) -> 类型文本"表。
    // 开关在 CFC 右键菜单里切（"连线按类型着色"），缺省关 = 渲染不变。
    void SetWireTypeMap(std::map<std::string, std::string> lowerNameToType);

    // 插入入口：工具箱/右键菜单都走这里
    void InsertAtViewCenter(const QString& what);
    // 拖放落点版：与 InsertAtViewCenter 同一套 kind 映射，只是落点由调用方给
    void InsertAt(const QPointF& scenePos, const QString& what);

    // 鼠标工具（工具箱"指针/输入引脚/输出引脚"）。粘性，直到再次切换。
    void SetTool(CfcTool t);
    CfcTool CurrentTool() const { return m_scene->Tool(); }
    // 在落点元件上加一脚（拖放"输入/输出引脚"工具到盒上）；返回 false = 落点没有可加脚的元件
    bool AddPinAt(const QPointF& scenePos, bool input);
    bool CanUndo() const { return m_undoStack.CanUndo(); }
    bool CanRedo() const { return m_undoStack.CanRedo(); }
    void Undo();
    void Redo();
    void DeleteSelected();
    void SelectAll();

    // 拖动松手后的收尾（CfcView 调）：若拖动跟踪开着且动过元件，就按"贴合引脚自动连"
    // 补线。返回新建连线数（>0 才落一步撤销）。开关关 / 没动过 -> 0，不做任何事。
    int AutoConnectAfterDrag(const QVector<long>& movedIds);

    // 画布拖线松手（CfcView 调）。连线是改图，必须能 Ctrl+Z —— 以前这里直接调
    // CfcScene::Connect，撤销栈一步都不留。顺序与 AutoConnectAfterDrag 相同：
    // 先算能不能连上（连不上不留空步），连上了才把改动前的图压进撤销栈。
    bool ConnectPins(long sourcePinId, long destPinId);

    // F7 诊断 / 断点暂停定位（P6）：选中该元件并滚到视野中央。
    // elementId 是诊断里的元件 id 文本（CFC 的键就是元件 id，与 FBD 的 [n3] 同一套）。
    void HighlightElement(const QString& elementId);

    // 编辑工艺参数（P7）：对话框改选中盒的 parameters 表。返回 false = 没有可编辑的盒。
    bool EditParameters();

    // ---- 重构两操作的画布入口（P8；模型层早已落，只差入口）----
    // 入口刻意放在**画布右键**而不是变量表：变量表的 changed() 会在 nameRenamed() 之前发
    // （见文档 §6.2），在那里做"名字没人认了就删元件"会把改名中途那一闪的旧名误判成删除。
    // 按接口次序重排引脚：宿主下发 POU 的声明变量次序（SetInterfaceVars），
    // 菜单对盒/选择器/合成器给"按接口次序重排引脚"（标签与次序无交集时提示、不落图）。
    void SetInterfaceVars(std::vector<std::string> names);
    void DropVariableByName(const QString& name);
    void ReorderPinsByInterface(long elementId);
    void ZOrderSelection(bool front);   // 置前/置后（带"改发射序"确认框）
    // 执行次序另外两条命令（都改发射序，都带确认；见实现处对侧出处）
    void OrderTopologySelectionInteractive();   // 选中域整理
    void OrderByDataFlow();                     // 按数据流整理（网络连续化 + 页归位）
    void OrderByTopology();                     // 整图按拓扑整理
    void PinExecutionOrderInteractive();        // 钉到第 N 位（写 executionOrder）
    void StepExecutionOrderInteractive(int delta); // 执行次序上移(-1)/下移(+1)
    void EditLineColorsInteractive();           // 用户自定义连线类型配色对话框
    bool EditPageSizeInteractive(long pageId = -1); // 编辑工作表 / 页幅面

    // ---- 输入助手与插入功能块/函数（宿主注入，保持 CfcEditor 与 ladder 零耦合）----
    using InlineAssistantHook = std::function<bool(const QString& currentText,
                                                   bool isBoxType,
                                                   QString* picked,
                                                   QWidget* parent)>;
    void SetInlineAssistantHook(InlineAssistantHook hook) { m_inlineAssist = std::move(hook); }

    struct PouBlockSpec {
        QString name;
        QStringList inputs;
        QStringList outputs;
        bool isFunction = false;
    };
    using PouPickerHook = std::function<bool(PouBlockSpec* picked, QWidget* parent)>;
    void SetPouPickerHook(PouPickerHook hook) { m_pouPicker = std::move(hook); }
    void InsertPouBlockInteractive();
    long InsertPouBlockAtViewCenter(const PouBlockSpec& spec);

    // 影子图元（P9）：把 other 侧独有、当前侧没有的元件叠成灰色虚线幽灵画在画布上，
    // 让"另一侧多了什么"在原位可见。宿主级的 diff 入口（文件对比/工程比较）不在本
    // 包里 —— 这里只提供画布那一侧的显示通道。
    void SetShadowDiff(const CfcGraph& other) { m_scene->SetShadows(
        ladderapp::CfcShadowItems(m_scene->Graph(), other)); }
    void ClearShadowDiff() { m_scene->ClearShadows(); }

    // ---- 画布剪贴板（进程内，不上系统剪贴板 —— 与 FBD/SFC 同一条路；
    // 一个子图带引脚 id/文本 id，扔到系统剪贴板只会让别的实例粘出悬空引用）----
    void CopySelection();      // 无选中时清空缓冲（语义同"复制空内容"）
    void CutSelection();
    void PasteSelection();                       // 落到视图中心
    void PasteSelectionAt(const QPointF& scenePos);  // 右键菜单指定落点
    bool HasClipboard() const;

    // ---- 在线监视 / 调试（P6，与 FBD 同一条宿主下发口径）----
    void SetLiveValues(const std::map<std::string, std::string>& lowerText);
    // 宿主一帧建一次的小写表（与 FBD/ST/声明表共用），场景判等后整轮早退
    bool SetLiveValuesLowered(const QMap<QString, QString>& live);
    void SetForceMarks(const std::map<std::string, std::string>& forced,
                       const std::map<std::string, std::string>& prepared);
    // 在线/调试态的写值 / 强制 / 释放强制（此前 CFC 只有角标显示，没有下发入口）。
    // 与 FBD/SFC 同一立场：画布只交出"变量名 + 值文本 + 要不要冻结"，落到哪条通路
    //（本机仿真强制表 / 本机运行时 / 设备 LA1）全由宿主一份 writeOrForceVar /
    // releaseOneForce 判，这里不复算第二套分流。
    using ValueHook =
        std::function<bool(const QString& name, const QString& text, bool force,
                           QString* why)>;
    using ReleaseHook = std::function<bool(const QString& name, QString* why)>;
    void SetValueHooks(ValueHook w, ReleaseHook r);
    // 画布右键「单步到此」（一次性断点 + 继续，见 EditorWindow::stepToCanvasElement）：
    // 交出右键落点元件的 id（十进制串，与 CfcCompiler::CfcElementSpan::element 同一套钥匙），
    // POU 归属与落点校验在宿主。宿主没注入 = 菜单里不出现这一项。
    using ElementStepHook = std::function<void(const QString& elementId)>;
    void SetElementStepHook(ElementStepHook hook) { m_elementStep = std::move(hook); }
    bool HasElementStepHook() const { return static_cast<bool>(m_elementStep); }
    // 判据锚点：宿主真注入了没（两条都要，缺一条就是"菜单摆出来点了没反应"）
    bool HasValueHooks() const { return static_cast<bool>(m_valueWrite) &&
                                       static_cast<bool>(m_valueRelease); }
    // 这一格现在被强制着没（菜单用它决定"释放强制"可不可点）
    bool IsForcedName(const QString& name) const;
    // 能写的那个名字：输入/输出元件的文本就是一段 ST 表达式，只有**单个标识符**才
    // 指得着一个工程变量（`a + b`、`T#5s`、`rec.in` 这些没有"这一格的变量"可写）。
    // 纯函数，判据直接打在这里。
    static QString WritableOperandName(const QString& text);
    // F9 三态切换（选中元件）；真变了才发 breakpointsChanged（宿主据此重推断点表）
    bool ToggleBreakpoint(QString* why = nullptr);
    bool ClearBreakpoints();   // 调试面板"清除全部"入口
    std::map<long, int> Breakpoints() const { return m_scene->Breakpoints(); }

    // 就地编辑面板（QLineEdit 覆盖层，挂在视图上而不是场景里 ——
    // Qt 的输入控件不是 QGraphicsItem，对侧也是同一个做法）
    void BeginInlineEdit(CfcElementItem* item, int slot);
    void CommitInlineEdit();
    void AbortInlineEdit();
    bool InlineEditing() const;

    void SetNameGate(std::function<bool(const QString& text, QWidget* parent)> gate);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void pouSourceRequested(const QString& pouName);
    // 图变了（插入/删除/连线/改名/粘贴…）：宿主据此置脏并刷新未声明名。
    // 注意 LoadFrom/LoadGraph 不发（否则一打开工程就"有未保存改动"）。
    void contentChanged();
    void clipboardChanged();   // 缓冲变了：宿主据此刷新"粘贴"菜单的置亮态
    // F9 改了断点：宿主重新收集断点表（与 ST/FBD/SFC 同一出口）
    void breakpointsChanged();
    // 被拒的画布动作（如无选中按 F9）：宿主在状态栏短暂提示，不弹模态框
    void hintMessage(const QString& text);

private slots:
    void onInlineCommitted();

private:
    // 视图要能在右键位置回调菜单（菜单内容只有编辑器知道）
    friend class CfcView;
    void PushUndoSnapshot();
    void CacheMoveSnapshot();
    void CommitMoveUndoSnapshot();
    void ClearMoveSnapshot();
    void showContextMenu(const QPoint& viewportPos);
    // 收值 -> 交宿主下发 -> 失败时点名。收值放在画布侧：只有它知道这一格现在显示什么
    //（REAL 小数、T# 时长、带引号的 STRING 都是从现值上改一两个字符，从零敲最容易错）
    void AskAndWriteCfcValue(const QString& operand, bool force);

    CfcScene* m_scene = nullptr;
    CfcView* m_view = nullptr;
    QLineEdit* m_inline = nullptr;
    QToolButton* m_inlineBtn = nullptr;
    bool m_inlineAsstBusy = false;
    CfcElementItem* m_inlineItem = nullptr;
    int m_inlineSlot = -1;
    bool m_editLocked = false;
    InlineAssistantHook m_inlineAssist;
    PouPickerHook m_pouPicker;
    ladderapp::SnapshotUndoStack<QByteArray> m_undoStack;  // U1：统一快照撤销栈（最多 50 步）
    QByteArray m_preMoveSnap;         // 拖动节点开始前缓存的快照，松手确实移动时才压栈
    int m_lastRouteConflicts = 0;     // 上次广播过的绕行失败条数（只在变化时提示）
    CfcGraph m_clipboard;             // 进程内剪贴板（子图，坐标已归一化到最小角）
    std::vector<std::string> m_ifaceOrder;   // 宿主下发的接口变量次序（重排引脚用）
    // 在线/调试态的写值与释放强制出口（宿主注入；两条都在才摆菜单，见 HasValueHooks）
    ValueHook m_valueWrite;
    ReleaseHook m_valueRelease;
    // 画布右键「单步到此」出口（宿主注入；空 = 菜单里不出现这一项）
    ElementStepHook m_elementStep;
};

#endif // CFCEditorH
