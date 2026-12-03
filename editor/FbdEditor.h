#pragma once
// FBD 图形编辑器：QGraphicsView 画布 + 功能块/变量/常量/输出图元 + 引脚连线。
// 数据模型为 ieccore::FbdGraph（UI 与实现分离：编辑器只编辑/序列化模型，
// 编译由 ieccore::FbdCompiler 在非 UI 侧完成）。
// 交互：工具栏或组合框插入节点；从输出引脚拖到输入引脚建立连线；
// 节点可拖动（坐标写回模型）；Del 删除选中；双击编辑属性。
#include <QWidget>
#include "SnapshotUndoStack.hpp"
#include <QGraphicsScene>
#include <QGraphicsObject>
#include <QGraphicsView>
#include <QImage>
#include <QMap>
#include <QPixmap>
#include <QGuiApplication>
#include <QPalette>
#include <QSet>
#include <functional>
#include <map>
#include <string>
#include <nlohmann/json.hpp>

#include "ladderapp/iec/FbdModel.hpp"

#include "EditorSettings.h"   // UndeclaredColor 走"未声明变量"角色配色

using ladderapp::FbdEdge;
using ladderapp::FbdPinsFromIface;
using ladderapp::FbdGraph;
using ladderapp::FbdNode;
using ladderapp::FbdBlockInfo;
using ladderapp::FbdBlockLibrary;
using ladderapp::FbdFindBlock;
using ladderapp::FbdInputPins;
using ladderapp::FbdOutputPins;

class QComboBox;
class QLineEdit;
class QToolButton;
class QGraphicsPathItem;
class FbdScene;
struct StCallPouInfo;

// 就地编辑格的身份（CODESYS 的 NWLTextCell 家族：类型名格、实例名格、变量名格…各自
// 有自己的写回路径）。一个图元可以有**好几格**（方块 = 标题带类型名 + 底行实例名），
// 所以判"点在哪一格"必须看落点，不能只问"这个图元可不可编"。
enum class FbdInlineCell {
    None = 0,
    Name,        // var/out 节点的操作数名（过符号闸门）
    Instance,    // 有状态块的实例名（不过闸门：它不是工程变量）
    BlockType,   // 块的类型名（换被调 POU / 换内建块）
    ConstValue,  // 常量值（按 int/real/T# 三种形态解析）
};

// Catalog entries insertable into the FBD canvas as POU blocks (criterion and the RS special
// case: see FbdEditor.cpp's FbdPouCallables). Canvas and self-test share this; don't fork it.
QList<StCallPouInfo> FbdPouCallables(const QList<StCallPouInfo>& cat);

// 未声明变量的红色：走 EditorSettings 的"未声明变量"角色（选项→编辑器页
// 可配；深浅主题各一套，默认即原来的亮红/暗红）
inline QColor UndeclaredColor()
{
    return ladderapp::EditorSettings::TokenColor(ladderapp::TokenRole::Error);
}

// 一个块类型的引脚（编辑器侧的解析结果）
//   isPou = false：24 个内建块之一，引脚名取 FbdInputPins/FbdOutputPins
//   isPou = true ：blockType 是可调用目录里的 FB/FUNCTION 名（POU 块），
//                  引脚数与引脚名按签名推导（与编译器同一条规则，见
//                  FbdModel::FbdPinsFromIface）
// 目录里查不到的 POU 名（工程刚建、还没编出签名）走 ok=false 的兜底：
// 画布仍按 2 进 1 出画，用户至少能看见这个块，而不是节点凭空消失。
struct FbdBlockPins {
    bool isPou = false;
    bool ok = false;                            // 目录里解析到了签名
    std::vector<std::string> in, out;
};

// 按块类型解析引脚。可调用目录由 EditorWindow::refreshStSupport 注入
// （EditorServices::SetStCallCatalog），本函数只读，不持有。
FbdBlockPins FbdResolveBlockPins(const std::string& blockType);

// ---- 节点图元基类 ----
class FbdBaseItem : public QGraphicsObject
{
    Q_OBJECT
public:
    // 自定义 Type：qgraphicsitem_cast 只有靠它才判得准（否则所有 QGraphicsObject
    // 的 type() 相同）。四种节点共用这个基类 Type —— FbdEditor 里就是按它做
    // 命中筛选的，所以派生类**不要**各自再定义 Type，否则基类转换会失效。
    enum { Type = UserType + 11 };
    int type() const override { return Type; }

    FbdBaseItem(FbdScene* scene, const QString& id);

    QString id() const { return m_id; }
    virtual QString kind() const = 0;

    QRectF boundingRect() const override = 0;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override = 0;

    // 引脚场景坐标
    virtual QPointF PinPos(bool output, int idx) const = 0;
    virtual int PinCount(bool output) const = 0;
    // 命中检测（引脚 8px 半径）；返回 pin 序号，未命中 -1。
    // 虚函数：FbdBlockItem 的"隐藏未使用参数"模式要屏蔽被藏起来的引脚。
    virtual int HitPin(const QPointF& scenePos, bool* output) const;

    // 属性对话框（双击）。返回 true 表示有修改。
    virtual bool EditProperties(QWidget* parent) = 0;

    // ---- Inline edit cell (FBD counterpart of CODESYS NWLTextCell) ----
    // Returns the editable cell that **contains scenePos** (false = 这一格不可就地编辑，
    // 调用方回落到对话框), its rect in item-local coordinates, the current text and which
    // cell it was. A block carries two cells (标题带的类型名 + 底行的实例名), so the hit
    // must be positional -- asking only "is this item editable" would open the instance
    // editor when the user clicked the type band. The rect must share its origin with the
    // paint positioning, otherwise "where clicks land" and "where the text is drawn"
    // diverge and the user clicks forever without opening an editor (same pitfall on the
    // LD side: ldmicro.h's BoxTextField/BoxTextCellEditable keep registration, hit-test
    // and write-back on one rule).
    virtual bool InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
                                FbdInlineCell* kind) const;

    // 这个图元上的"操作数名"（要拿去查符号表的就是它）：只有 var/out 节点有，
    // 其它图元返回空串。双击编辑提交后由 FbdScene 拿去问宿主（见 setNameGate）。
    virtual QString operandName() const { return QString(); }

    // F7 诊断标红（描边加粗 + 红框）。基类统一持有：四类图元都要标，
    // 各派生类不必各存一份。setHasError 顺带作废离屏缓存（否则红框不刷新）。
    bool hasError() const { return m_hasError; }
    void setHasError(bool on);
    // 诊断色（红；与未声明波浪线同色系但更醒目）
    static QColor ErrorColor();

    // ---- Canvas breakpoints (CODESYS element breakpoints; F9 toggles tri-state) ----
    // State lives in the model (FbdNode::breakpoint/breakpointOff); items are only its display and edit
    // surface: LoadGraph pushes down, Graph reads back -- breakpoints persist with the project.
    bool hasBreakpoint() const { return m_breakpoint; }
    bool breakpointOff() const { return m_breakpointOff; }
    void setBreakpoint(bool on, bool off);

protected:
    // Breakpoint base plate: drawn below the item's ink (following LD's Below layer -- pins/text must
    // sit on top, the other order smears block text). Enabled = LightCoral fill of the whole block,
    // disabled = outline only ("mark kept, no stop"). Each item calls this at the top of paint.
    void DrawBreakpointPlate(QPainter* p);
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

    FbdScene* m_scene{nullptr};
    QString m_id;
    bool m_hasError{false};
    bool m_breakpoint{false};
    bool m_breakpointOff{false};
};

class FbdBlockItem;  // 前置声明（FbdScene::RenameInstance）

// 就地单元格的输入助手"期望类型"（类型过滤的预选值）：
//   带状态的盒实例名单元格 -> 该块的类型（编辑的是一个 FB 实例，按类型收窄最自然）；
//   其余（变量/输出单元格）-> 空 —— 它们是项目变量，引脚类型在画布上拿不到
//   （POU 块的引脚只存名字，见 FbdBlockPins），给不出可信的期望类型。
// 纯函数（不碰画布状态），BeginInlineEdit 与自检共用同一份口径。
QString FbdInlineTypeHint(const FbdBaseItem* item);

// Box-type icon key for a block, drawn in the title band's left slot (CODESYS
// Options.ShowBoxIcon). Returns an inline glyph key understood by LadderMenuIcon
// (maincontrols.cpp) for the built-in blocks, or an empty string for anything else
// (POU blocks / unknown types have no icon). Pure function: the canvas and the
// gate case read the same table, so they cannot drift apart.
QString FbdBoxIconKey(const QString& blockType);

// ---- 功能块图元 ----
class FbdBlockItem : public FbdBaseItem
{
    Q_OBJECT
public:
    FbdBlockItem(FbdScene* scene, const FbdNode& n);

    QString kind() const override { return QStringLiteral("block"); }
    QString blockType() const { return m_type; }
    QString label() const { return m_label; }
    void setLabel(const QString& l);

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;
    QPointF PinPos(bool output, int idx) const override;
    int PinCount(bool output) const override;
    int HitPin(const QPointF& scenePos, bool* output) const override;
    bool EditProperties(QWidget* parent) override;

    // 是否带跨周期状态（决定要不要实例名）：6 个内建有状态块，或目录里的
    // FUNCTION_BLOCK（FB 的成员按<实例>_<成员>持有状态）。FUNCTION 无状态。
    // 与 FbdCompiler 里那条 hasState 判据同源，见 FbdCompiler.cpp。
    bool HasState() const { return m_hasState; }
    // 类型 -> 引脚/有状态/宽度/提示 的唯一推导处：构造与"改块类型"共用这一份。
    // 抄两遍就会长出"新建的块与改过类型的块行为不同"的差（同一形状的引脚数、
    // 实例名行、扩展输入与 EN/ENO 的取舍都在这里）。
    void ApplyType(const ladderapp::FbdNode& n);
    // 标题带里"类型名"那格的矩形：paint 与就地编辑命中共用一个算式（两处各写一遍就会
    // 长成"点文字点不中、点空白却开编辑"，LD 侧同类坑记在 ldmicro.h 的 BoxTextField）。
    QRectF TitleTextRect() const;
    // The instance name (bottom row of the block) is inline-editable. It does NOT go through the symbol
    // gate: instance names are the block state's namespace, not project variables (consistent with the
    // dialog path and the host's NameGate rules).
    bool InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
               FbdInlineCell* kind) const override;
    bool IsPouBlock() const { return m_pins.isPou; }
    // 目录里解析到了签名（ok=false 时画布按 2 进 1 出兜底画）
    bool PinsOk() const { return m_pins.ok; }

    // ---- 盒类型图标（标题带左槽）----
    // 开关是全局显示属性（EditorSettings::FbdShowBoxIcon，CODESYS 默认开），
    // 图标来源 FbdBoxIconKey。BoxIconRect 在"无图标 / 开关关"时返回空矩形，
    // 画与不画、标题让位都由它一处决定。
    bool HasBoxIcon() const;
    QRectF BoxIconRect() const;

    // ---- "隐藏未使用参数"（默认参数隐藏）----
    // 开关本身只是显示属性，随节点落盘（FbdNode::hideUnused）。
    bool IsHideUnused() const { return m_hideUnused; }
    void SetHideUnused(bool on);
    // 场景在连线变化时下发的"哪些引脚有连线"掩码：隐藏模式下只画掩码里的
    // 引脚。不在掩码里的引脚在 PinPos 里拿不到行号，HitPin 也不再命中。
    void SetConnectedPins(const QSet<int>& inPins, const QSet<int>& outPins);
    // 更新参数：按可调用目录重解析签名（用户改过 FB 接口后让画布上的块跟上）。
    // 返回 true = 引脚数有变，场景要据此清掉越界的连线。
    bool ReloadPins();

    // ---- Extra input pins / EN-ENO (opt-in pin layout, B-5/B-6) ----
    // Inputs layout: [lib pins][extra pins][EN?]; outputs: [lib pins][ENO?].
    // Everything is driven from FbdScene helpers (AddBlockExtraInput /
    // RemoveBlockExtraInput / ToggleBlockEn) so edge remapping and change
    // notifications stay in one place.
    bool CanExtend() const;            // builtin AND/OR/XOR/ADD/MUL (grows pins)
    static int MaxExtraInputs() { return 8; }
    int ExtraInputs() const { return m_extraIn; }
    bool HasEn() const { return m_en; }
    int BaseInputs() const { return m_baseIn; }
    int BaseOutputs() const { return m_baseOut; }
    // EN input pin index (-1 when not loaded) / ENO output pin index (-1).
    int EnPinIndex() const { return m_en ? m_baseIn + m_extraIn : -1; }
    int EnoPinIndex() const { return m_en ? m_baseOut : -1; }
    // Can the last extra pin be removed? A wire on the doomed row blocks it.
    bool CanRemoveExtraInput() const;
    // Apply a new layout. false = nothing changed (over cap / unsupported / same value).
    bool SetExtraInputs(int n);
    bool SetEn(bool on);
    // "+"/"−" hotspot in the title band: 0 = none, 1 = add pin, 2 = remove pin
    int HitExtendButton(const QPointF& scenePos) const;
    // Pin display name (extra pins continue IN3/IN4...; EN/ENO naming; POU falls back to the index)
    QString PinName(bool output, int idx) const;

private:
    QString m_type, m_label;
    int m_in{2}, m_out{1};
    int m_baseIn{2}, m_baseOut{1};        // counts from library/signature (no extras, no EN/ENO)
    int m_extraIn{0};                     // extra input pins (extensible built-ins only)
    bool m_en{false};                     // EN/ENO loaded (built-in blocks only)
    qreal m_w{120};
    FbdBlockPins m_pins;      // POU 块的引脚（内建块为空）
    bool m_hasState{false};
    bool m_hideUnused{false};             // 隐藏未使用（未连线）参数
    QSet<int> m_connIn, m_connOut;        // 有连线的引脚号（场景下发）
    // 隐藏模式下的可见引脚号（未隐藏时恒等于全量 0..n-1，见 .cpp）
    std::vector<int> VisiblePins(bool output) const;
    // 引脚号 -> 显示行号；被隐藏的引脚返回 -1
    int VisibleRow(bool output, int idx) const;
    // Item-local rects of the "+"/"−" squares (add/remove extra pin) in the title band
    QRectF PlusButtonRect() const;
    QRectF MinusButtonRect() const;
};

// ---- 变量 / 常量 / 输出图元 ----
class FbdVarItem : public FbdBaseItem
{
    Q_OBJECT
public:
    FbdVarItem(FbdScene* scene, const FbdNode& n) : FbdBaseItem(scene, QString::fromStdString(n.id))
    {
        m_name = QString::fromStdString(n.label);
        setPos(n.x, n.y);
    }
    QString kind() const override { return QStringLiteral("var"); }
    QString name() const { return m_name; }
    // 双击提交后要拿去查符号表的名字（宿主注入的闸门用，见 FbdScene::setNameGate）
    QString operandName() const override { return m_name; }
    bool InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
               FbdInlineCell* kind) const override;
    void setName(const QString& n) { m_name = n; update(); }
    void setUndeclared(bool on) { m_undeclared = on; update(); }
    // 红波浪线现值：--uitest 取证要能读到"提交后是否立刻重算到位"
    bool isUndeclared() const { return m_undeclared; }
    // 运行值芯片（空 = 不画）。芯片画在名字下方，节点高度随之变 —— 所以
    // boundingRect 依赖 m_live，摆放连线时要重新算（bumpGeometry 由 setLive 做）。
    // 返回 true = 文本真的变了：调用方据此决定要不要动缓存/重算连线。
    bool setLive(const QString& text);
    bool hasLive() const { return !m_live.isEmpty(); }
    // ---- CODESYS force / prepared-value badges (LD parity; see FbdScene::setForceMarks) ----
    // Display-only state (never feeds evaluation): forced draws the red "F" square, a non-empty
    // prepared text draws the blue "<v>" badge next to it. Right-aligned inside the name row.
    void setForceMark(bool forced, const QString& prepared);
    bool isForced() const { return m_forced; }
    QString preparedText() const { return m_prepared; }
    qreal Height() const;
    QRectF boundingRect() const override;
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    QPointF PinPos(bool output, int) const override;
    int PinCount(bool output) const override { return output ? 1 : 0; }
    bool EditProperties(QWidget* parent) override;
private:
    QString m_name;
    QString m_live;
    bool m_undeclared{false};
    bool m_forced{false};
    QString m_prepared;
};

class FbdConstItem : public FbdBaseItem
{
    Q_OBJECT
public:
    FbdConstItem(FbdScene* scene, const FbdNode& n) : FbdBaseItem(scene, QString::fromStdString(n.id))
    {
        m_value = n.value;
        m_realValue = n.realValue;
        m_isReal = n.isReal;
        m_litText = QString::fromStdString(n.litText);
        setPos(n.x, n.y);
    }
    QString kind() const override { return QStringLiteral("const"); }
    long long value() const { return m_value; }
    // 实型字面量（REAL/LREAL）：REAL 通道的常量源头。isReal 为真是 realValue
    // 生效，value 不参与（JSON 往返见 FbdModel.cpp 的 "value" 形态分流）。
    bool isReal() const { return m_isReal; }
    double realValue() const { return m_realValue; }
    // 时长字面量原文（"T#2s"），空 = 普通数值常量。画布按它显示、编译按它换算
    //（FbdNode::litText / FbdCompiler 的 ConstLitMs）
    QString litText() const { return m_litText; }
    QRectF boundingRect() const override
    {
        // 时长字面量（T#1s500ms 这类）比纯数字长：框按它加宽，免得文字压到引脚上
        //（引脚位置取自 boundingRect，连线会跟着走）
        return QRectF(0, 0, m_litText.isEmpty() ? 64 : 90, 28);
    }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    QPointF PinPos(bool output, int) const override;
    int PinCount(bool output) const override { return output ? 1 : 0; }
    bool EditProperties(QWidget* parent) override;
    // 常量值现在也是就地编辑格（CODESYS 把常量文字也做成 NWLTextCell）。它过的不是标识符
    // 闸门而是**字面量**解析（int / real / T# 三种形态），所以写回走 ApplyConstText。
    bool InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
                        FbdInlineCell* kind) const override;
    // 解析并落地一个字面量文本；非法就点名并保持原值。对话框与就地提交共用这一份判据
    //（两条路各写一遍就会"双击能改、就地改不了"或反之）。
    bool ApplyConstText(const QString& raw, QWidget* parent);
private:
    long long m_value{0};
    double m_realValue{0.0};
    bool m_isReal{false};
    QString m_litText;
};

class FbdOutItem : public FbdBaseItem
{
    Q_OBJECT
public:
    FbdOutItem(FbdScene* scene, const FbdNode& n) : FbdBaseItem(scene, QString::fromStdString(n.id))
    {
        m_name = QString::fromStdString(n.label);
        setPos(n.x, n.y);
    }
    QString kind() const override { return QStringLiteral("out"); }
    QString name() const { return m_name; }
    // 双击提交后要拿去查符号表的名字（与 FbdVarItem 同一条闸门）
    QString operandName() const override { return m_name; }
    bool InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
               FbdInlineCell* kind) const override;
    void setName(const QString& n) { m_name = n; update(); }
    void setUndeclared(bool on) { m_undeclared = on; update(); }
    // 运行值芯片（空 = 不画），见 FbdVarItem::setLive
    bool setLive(const QString& text);
    bool hasLive() const { return !m_live.isEmpty(); }
    // 强制/准备值标记，见 FbdVarItem::setForceMark
    void setForceMark(bool forced, const QString& prepared);
    bool isForced() const { return m_forced; }
    QString preparedText() const { return m_prepared; }
    qreal Height() const;
    QRectF boundingRect() const override;
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    QPointF PinPos(bool output, int) const override;
    int PinCount(bool output) const override { return !output ? 1 : 0; }
    bool EditProperties(QWidget* parent) override;
private:
    QString m_name;
    QString m_live;
    bool m_undeclared{false};
    bool m_forced{false};
    QString m_prepared;
};

// ---- 连线 ----
class FbdEdgeItem : public QGraphicsPathItem
{
public:
    FbdEdgeItem(const FbdEdge& e) : m_edge(e) {}
    const FbdEdge& edge() const { return m_edge; }
    void UpdatePath(FbdScene* scene);
    // 把连线改接到别的输入引脚（CODESYS 式"抓住端点拖到另一引脚"）
    void SetTarget(const QString& to, int toPin);
    // Pin modifier ("" | N | S | R | P | F). Callers validate through
    // ladderapp::FbdValidMod first (the context menu only offers valid ones).
    // Notifies the scene about the geometry change: the marker sits outside the
    // plain path bounds and must repaint.
    void SetMod(const QString& mod);

    // 连线要"点得中、删得掉"：细线本身只有 1.6px，命中区按 9px 描边算；
    // 选中时画橙色粗线高亮（CODESYS 式），所以包围盒要留出余量。
    QPainterPath shape() const override;
    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

private:
    // Marker anchor: on the wire, ~16px before the target pin (the curve is
    // horizontal there, so the marker sits on a clean run of the line).
    QPointF ModifierCenter() const;
    FbdEdge m_edge;
};

// ---- 场景 ----
class FbdScene : public QGraphicsScene
{
    Q_OBJECT
public:
    explicit FbdScene(QObject* parent = nullptr);

    void LoadGraph(const FbdGraph& g);
    // 从图元重建模型（坐标/名称/结构均以图元为准）
    FbdGraph Graph() const;

    // 视图中心插入（stagger=true 时按已有节点数错开，拖放插入传 false 保持精确落点）
    void InsertAt(const QPointF& scenePos, const QString& what, bool stagger = false);  // 块类型 / var / const / out
    // 插入一个 POU 块（blockType = 可调用目录里的 FB/FUNCTION 名）。
    // 返回插入的图元（取消或目录为空时 nullptr）。instanceName 为空表示让
    // 状态块用自动生成的实例名。
    FbdBlockItem* InsertPouBlock(const QPointF& scenePos, const QString& pouName,
                                 const QString& instanceName = QString(),
                                 bool stagger = false);
    void DeleteSelected();
    // 在线监视/调试态的编辑锁（CODESYS 口径：一旦登录，画布只读，值照样刷新）。
    // 锁的是**改图**：右键菜单、双击改属性、拖引脚连线、拖动图元全部停摆，
    // 选中与滚动照旧（要让人看得动）。由 FbdEditor::SetEditLocked 统一驱动。
    void SetLocked(bool on);
    bool Locked() const { return m_locked; }
    // 状态块实例重命名。返回 false = 与别的块重名（**未改动**），调用方要
    // 如实告诉用户，别让"改了名却没生效"静默过去。
    bool RenameInstance(FbdBlockItem* item, const QString& label);
    // 改块类型（无状态块的属性框此前只能看信息、换不了类型 —— 选错被调 POU 只能删了
    // 重插）。重导引脚 + 清掉越界连线；返回 false = 名字没变或非法。
    bool ChangeBlockType(FbdBlockItem* item, const QString& type);
    // Inline-edit commit entry point (used by the canvas overlay). The criteria are fully shared with
    // the dialog path: validate the charset first, then the host-injected symbol gate (an undeclared
    // name pops "add variable" on the spot); if blocked, the text is left alone. blockedBySymbol tells
    // the caller "the symbol gate blocked this", so it can pull the edit field back and let the user
    // keep the typed string instead of silently dropping it as an ordinary failure.
    // Instance names (FbdBlockItem) skip the gate: not project variables (see RenameInstance).
    // `kind` says **which cell** was open: a block carries two of them (type / instance) and a
    // const's value is not an identifier at all -- committing without the kind would rename the
    // block type when the user meant the instance, and run a literal through the identifier gate.
    bool CommitInlineText(FbdBaseItem* item, const QString& text, FbdInlineCell kind,
                          bool* blockedBySymbol = nullptr);
    // 生成一个未被占用的实例名（<类型><序号>）
    QString MakeUniqueInstanceName(const QString& base) const;

    FbdBaseItem* itemById(const QString& id) const;
    // ---- 整图复制/粘贴的内部实现 ----
    // 取出选中节点与它们之间的连线（子图，id 重编号到临时空间）。返回 false = 无选中。
    bool CollectSelection(FbdGraph* out, QPointF* minPos) const;
    // 把一个子图落到画布：节点 id 全部重新分配（避开现有 id），坐标按 minPos
    // 对齐到给定的落点，并新建选中项。
    void PasteSubGraph(const FbdGraph& sub, const QPointF& dropAt);
    void RebuildEdges(bool pinsChanged = true);
    void ScheduleRebuildEdges(bool pinsChanged = true);
    // 主题/DPI 变化：作废网格瓦片与所有图元的离屏缓存（下次绘制重建）
    void InvalidateItemCaches();
    // 配色/主题变更后重设所有连线的 pen（连线 pen 是创建时设置一次的，
    // 不会像节点那样每次 paint 现取色）
    void RetuneEdgePens();
    // 未声明变量名单（小写）-> 给 var/out 图元打标，画红色波浪下划线
    void setUndeclaredNames(const QSet<QString>& lowerNames);
    // This POU's declaration table (lowercase name -> IEC type text). The edge
    // context menu disables modifier entries that clash with the compiler based
    // on it (no N/P/F on reals, no S/R onto real targets); the test is shared
    // with FbdCompiler, so anything clickable compiles.
    void setDeclTypes(const std::map<std::string, std::string>& lower);
    // ---- 属性提交时的"就地校验"闸门（宿主注入）----
    // var/out 节点的名字是 QInputDialog 收的，收完就落图 —— 拼错的名字过去静默
    // 通过，红线要等主窗口的防抖重算。宿主（EditorWindow）把闸门塞进来后，
    // 双击提交时先拿名字去查**编译期那一张表**：未声明就提示 + 就地"添加变量"，
    // 用户选"回去改名"则返回 false，画布重新弹属性框。
    // 签名：(名字, 父窗口) -> true 放行 / false 拦住。空函数 = 不校验。
    using NameGate = std::function<bool(const QString& name, QWidget* parent)>;
    void setNameGate(NameGate gate) { m_nameGate = std::move(gate); }
    const NameGate& nameGate() const { return m_nameGate; }

    // ---- Online/debug "write value / force value" (CODESYS edits the cell on the canvas) ----
    // The canvas only answers "which variable sits on this node" and "write or force"; which channel
    // the value reaches (local-sim force table / local runtime / device ForceVars) is decided by the
    // host's single writeOrForceVar -- no second set of dispatch rules here (the three channels would
    // drift apart).
    // Signature: (variable name, value text, force?, reason out) -> true if it landed.
    using ValueWriteHook =
        std::function<bool(const QString& name, const QString& text, bool force,
                           QString* why)>;
    void setValueWriteHook(ValueWriteHook hook) { m_valueWrite = std::move(hook); }
    bool HasValueWriteHook() const { return static_cast<bool>(m_valueWrite); }
    // 画布右键「单步到此」：交出右键落点那枚图元的本地 id（与断点表同一把钥匙），
    // POU 归属、落点校验与"一次性断点 + 继续"全在宿主（EditorWindow::stepToCanvasElement）。
    // 子图/独立窗口不注入这条钩子，菜单里也就不出现这一项 —— 比摆一个必然被拒的条目诚实。
    using ElementStepHook = std::function<void(const QString& elementId)>;
    void setElementStepHook(ElementStepHook hook) { m_elementStep = std::move(hook); }
    bool HasElementStepHook() const { return static_cast<bool>(m_elementStep); }
    // 释放强制（在线/调试态右键的第三条）：撤掉这一格的冻结，让它回到被程序回写。
    // 出口是宿主那一份 releaseOneForce（与监视表右键、调试菜单「释放值」同一个），
    // 画布不复算第二套分流。
    using ValueReleaseHook = std::function<bool(const QString& name, QString* why)>;
    void setValueReleaseHook(ValueReleaseHook hook) { m_valueRelease = std::move(hook); }
    bool HasValueReleaseHook() const { return static_cast<bool>(m_valueRelease); }
    // 这一格现在是不是被强制着：菜单用它决定"释放强制"可不可点（对侧也是按现值给态）
    bool IsOperandForced(const QString& name) const;
    bool releaseOperandValue(FbdBaseItem* item, QString* why);
    // Perform one write/force: the name comes from the item's operand (var/out are project variables;
    // block pins are parameter slots and constants cannot be written there -- that path is the watch
    // table). A missing name or a host without the hook returns false and writes the reason into why --
    // the menu path pops it, the self-test asserts it against the host's arguments.
    bool writeOperandValue(FbdBaseItem* item, const QString& text, bool force,
                           QString* why);
    // 运行值芯片：名字（小写）-> 显示文本。给 var/out 图元下发，离屏缓存要作废
    // （芯片每拍都在变，不能缓存）。空表 = 没有值（不画芯片）。
    // setLiveValues 是自检/旧入口（自己建小写表）；宿主每帧走 setLiveValuesLowered，
    // 直接吃 EditorWindow 那份共享表，画布不再逐帧重建/整表拷贝。
    void setLiveValues(const std::map<std::string, std::string>& lowerText);
    // 返回 true = 表内容变了、真的摊过一次；同帧重推返回 false（QMap 判等，不分配）。
    bool setLiveValuesLowered(const QMap<QString, QString>& live);
    // ---- 强制 / 准备值标记（CODESYS 口径，与 LD 的 Simulate::SetForceMarks 同一用途）----
    // forced = 已被强制的"名字 -> 值文本"，prepared = 已下发但尚未生效的"名字 -> 准备值文本"。
    // 两条都是**纯显示**通道：不参与求值（值仍只走 setLiveValues），所以不影响任何执行结果。
    // 名字按小写匹配（与 m_live 同一口径，LD 侧那张表是大小写敏感的，画布这边统一小写）。
    // 与 m_live 一样在 LoadGraph 之后重放：切页/撤销回放不该把 F 角标弄丢。
    void setForceMarks(const std::map<std::string, std::string>& forced,
                       const std::map<std::string, std::string>& prepared);
    // F7 诊断标红：出错节点 id 集合 -> 画红框。空集合 = 全部清掉。
    void setNodeErrors(const QStringList& elementIds);
    // F7 诊断双击定位：选中该节点并滚到视野中央（与 SFC 的 HighlightElement 同口径）
    void HighlightElement(const QString& elementId);
    // 对侧 NWL GoToCommand：按名称/类型搜索并定位到画布节点
    bool GoToElementInteractive(QWidget* parent = nullptr);
    // F9 tri-state toggle (none -> breakpoint -> disabled -> none) on the selected nodes.
    // var/const are pure sources: they emit no op, so a breakpoint on them would never stop (CODESYS
    // element breakpoints only exist on blocks and outputs), hence refused with the reason in why.
    // Returns true = at least one changed (caller dirties the project and re-pushes the breakpoint table).
    bool ToggleBreakpointOnSelected(QString* why);
    // Drop every breakpoint mark on this canvas (enabled or disabled ones alike). True = something
    // changed; the caller then re-pushes the breakpoint table (same exit as F9).
    bool ClearBreakpoints();
    // 网格吸附开关（插入/拖动时取整到 FbdEditor::SnapStep 的整数倍）
    void setSnap(bool on) { m_snap = on; }
    bool snap() const { return m_snap; }
    // 全选 / 自动整理（见 FbdEditor 同名接口的说明）
    void SelectAll();
    void AutoLayout();
    // 按吸附开关把一个场景坐标取整（吸附关时原样返回）
    QPointF SnapPos(const QPointF& p) const;
    // "更新参数"：按可调用目录重解析一个 POU 块的引脚，并清掉越界连线
    void RefreshPouBlockPins(FbdBlockItem* item);
    // 目录注入/变更后的全量重解析：把所有 POU 块拉回真签名（装载早于目录注入
    // 时块会停在"2 进 1 出按序号画"的兜底形态，见实现处注释）
    void RefreshPouBlockPinsAll();
    // ---- Scene-level extra-input / EN-ENO ops (B-5/B-6) ----
    // A pin-layout change also remaps the affected edges (EN sits after the extra
    // pins, so adding/removing one shifts its row) and records an undo snapshot --
    // all in one place, shared by the menu and the title-band hotspots.
    void AddBlockExtraInput(FbdBlockItem* item);
    void RemoveBlockExtraInput(FbdBlockItem* item);
    void ToggleBlockEn(FbdBlockItem* item);
    // Is anything wired to EN/ENO? Unloading is blocked while yes (dropping pins strands wires).
    bool BlockEnWired(const FbdBlockItem* item) const;
    // 拖拽图元合并撤销：拖动期间每像素不刷 graphChanged，松手统一记一次快照
    bool isDraggingNodes() const { return m_draggingNodes; }
    void markDragNodeMoved() { m_dragNodesMoved = true; }

    // ---- Ortho routing (H-V-H polyline) ----
    // View-only switch: every wire re-routes immediately (the drag preview shares
    // the same shape, see BuildFbdEdgePath)
    void SetOrthoRouting(bool on);
    bool OrthoRouting() const { return m_ortho; }

signals:
    void graphChanged();
    // 连线手势"没落地"的原因（落在已连接的输入脚等）。场景不弹框：宿主接到后走
    // 状态栏（与 SFC 的 hintMessage 同一出口），别让用户以为拖拽坏了。
    void noteMessage(const QString& text);
    // Double-click landed on an inline-editable cell: the scene cannot create widgets (QGraphicsScene),
    // so the editor opens an overlay on the cell's scene rect. Non-editable items still use the dialog.
    void inlineEditRequested(FbdBaseItem* item, const QPointF& scenePos);
    // 双击/右键 POU 块要求打开被调 POU 的源码编辑页（宿主决定能不能开：
    // 工程/源码级库 POU 开页签，IR 级库给提示，内建库不做声）
    void pouSourceRequested(const QString& pouName);
    // 右键菜单里的整图编辑命令 —— 剪贴板在 FbdEditor 上，场景只发请求
    void copyRequested();
    void cutRequested();
    void pasteRequested(const QPointF& scenePos);

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    // 双击图元 = 编辑属性（此前无入口，"双击节点编辑属性"的提示是空承诺）
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;
    // 右键连线 = 删除连线（断开的第二种入口，第一种是点中后按 Del）
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;

private:
    void addEdgeItem(const FbdEdge& e);
    // Online-state context-menu "write value / force value": collect -> writeOperandValue -> pop the
    // reason on failure. The default comes from the chip's current text (writes usually tweak what is
    // there; typing from scratch invites format errors).
    void AskAndWriteValue(FbdBaseItem* hit, bool force);
    // 清掉一个块的越界连线（引脚号超出当前签名范围）；有删减则发 graphChanged
    void PruneStaleBlockEdges(FbdBlockItem* item, bool emitChange = true);
    void updateEdgePaths(bool updatePins = true);
    void flushEdgeRebuild();
    void emitChanged() { emit graphChanged(); }
    // 编辑一个图元的属性（双击 / 右键"属性…"共用，含 var/out 的就地校验闸门）
    bool EditItemProperties(FbdBaseItem* hit);
    // Is name a scalar real in this POU's declaration table? (reads m_declTypes,
    // shares FbdIsRealTypeText; unknown = false, never guess)
    bool IsRealDecl(const QString& name) const;
    // Move edges attached to one pin of a block from fromPin to toPin (remap
    // after a pin-layout shift; only input pins ever move today)
    void RemapBlockPinEdges(const QString& blockId, int fromPin, int toPin);

    QImage m_gridTile;                  // 网格瓦片（平铺成背景，见 drawBackground）
    qreal  m_gridTileDpr{0};
    qreal  GridDpr() const;             // 瓦片用的像素比（跟随视图）

    QList<FbdBaseItem*> m_items;
    QList<FbdEdgeItem*> m_edges;
    bool m_edgesDirty{false};
    bool m_pinsDirty{false};
    bool m_edgesFlushScheduled{false};
    unsigned long long m_lastCatalogGen{0};
    bool m_hasCatalogGen{false};
    QSet<QString> m_undeclared;   // 未声明变量名（小写）
    // This POU's declaration table (lowercase name -> type text), see setDeclTypes
    std::map<std::string, std::string> m_declTypes;
    // 属性提交时的校验闸门（宿主注入；空 = 不校验，见 setNameGate）
    NameGate m_nameGate;
    // Online/debug write/force exit (host-injected; null = the canvas offers neither)
    ValueWriteHook m_valueWrite;
    // 画布右键「单步到此」的出口（宿主注入；空 = 菜单里不出现这一项）
    ElementStepHook m_elementStep;
    // 释放强制的出口（宿主注入；与写值同为"一条出口"，画布不自己分流）
    ValueReleaseHook m_valueRelease;
    // 在线运行值芯片：变量名（小写）-> 显示文本。为空 = 当前没有值。
    // QMap 与宿主共享同一份帧表：赋值 O(1)，同帧判等不重建。
    QMap<QString, QString> m_live;
    // 强制 / 准备值标记（名字小写 -> 值文本），见 setForceMarks；LoadGraph 后重放
    std::map<std::string, std::string> m_forced;
    std::map<std::string, std::string> m_prepared;
    // 把 m_forced/m_prepared 摊到 var/out 图元（setForceMarks 与 LoadGraph 共用）
    void applyForceMarks();
    // 把 m_live 摊到 var/out 图元（setLiveValuesLowered 与 LoadGraph 共用）
    void ApplyLiveValues();
    // F7 诊断标红的节点 id（LoadGraph 后需重放，同 m_undeclared 的理由）
    QStringList m_errorIds;
    // 网格吸附（默认关，见 FbdEditor::ToggleSnap 的说明）
    bool m_snap{false};
    // Ortho routing (H-V-H polyline; default off = cubic bezier)
    bool m_ortho{false};
    // 编辑锁（在线监视/调试态）：见 SetLocked
    bool m_locked{false};

    // 连线拖拽状态
    FbdBaseItem* m_dragItem{nullptr};
    int m_dragPin{-1};
    bool m_dragOut{false};
    QGraphicsPathItem* m_dragLine{nullptr};
    // 正在被"拖着端点走"的既有连线（CODESYS 式：抓输入引脚上的端点拖开）。
    // 拖到别的输入引脚＝改接，拖到空白松手＝断开；只是点一下没拖动就原样放回。
    FbdEdgeItem* m_dragEdge{nullptr};
    // 节点拖拽合并撤销状态（见 isDraggingNodes / markDragNodeMoved）
    bool m_draggingNodes{false};
    bool m_dragNodesMoved{false};
};

// ---- 编辑器部件 ----
class FbdEditor : public QWidget
{
    Q_OBJECT
public:
    explicit FbdEditor(QWidget* parent = nullptr);
    ~FbdEditor() override;   // 注销 EditorSettings 监听器

    void LoadFrom(const ladderapp::FbdGraph& g);
    ladderapp::FbdGraph Graph() const;

    // ---- Whole-canvas render (file -> export / print) ----
    // Renders the full scene content (not just the viewport) into one pixmap so
    // EditorWindow can treat every graphical page uniformly: grab full image,
    // page it. Empty pixmap on an empty graph.
    // keepOut：导出位图像素坐标下的内容保留区（打印分幅按坐标避让切线用，
    // 见 SceneKeepOut.h）。给 nullptr 时行为与既有一致。
    QPixmap RenderFullCanvas(QVector<QRect>* keepOut = nullptr) const;

    // 在线监视/调试态：整块画布转只读（宿主在 applyMonitorStateToTabs 里下发，
    // 与 LD 的 MainControl::SetMonitorMode、ST/IL 正文的 setReadOnly 同一口径）。
    // 除了改图的命令，其余（取值、缩放、吸附开关、诊断标红、值芯片）都照常工作。
    void SetEditLocked(bool on);
    bool EditLocked() const { return m_editLocked; }

    // ---- 剪切/复制/粘贴（整图范围）----
    // 画布不是文本控件，编辑器的内建 Ctrl+X/C/V 到不了画布上，必须由主窗口的
    // 编辑菜单显式转发（与 LD 的 CopySelected 同一条路）。
    // 复制的是**选中节点 + 它们之间的连线**：只复制节点会得到一堆悬空线，
    // 粘上去才发现没连线，比不复制更难收拾。剪贴板是进程内的（见 .cpp 的说明），
    // 所以不跨应用；跨 POU 页签的复制/粘贴照常可用。
    void CopySelection();      // 无选中时清空剪贴板（语义同"复制空内容"）
    void CutSelection();       // 复制后删除选中
    void PasteSelection();     // 无剪贴板内容时什么都不做
    void PasteSelectionAt(const QPointF& scenePos);   // 右键菜单指定落点
    bool HasClipboard() const; // 菜单启用判断用

    // 视图中心插入节点（块类型 / var / const / out）—— 工具箱调用入口
    void InsertAtViewCenter(const QString& what);
    // ---- Inline text cell editing (CODESYS NWLTextCell equivalent, same rules as the LD canvas) ----
    // Overlay = QLineEdit + "…" button on the right, mounted on the view (not a scene item): Qt input
    // widgets are not QGraphicsItems, and CODESYS does the same.
    void BeginInlineEdit(FbdBaseItem* item, const QPointF& scenePos);
    void CommitInlineEdit();      // Enter/focus-out: goes through FbdScene::CommitInlineText
    void AbortInlineEdit();       // Esc: original text kept, panel closed
    void EndInlineEdit();         // closes the panel only (clears edit state, hands focus back to the canvas)
    bool InlineEditing() const { return m_inlineItem != nullptr; }
    // 就地单元格的期望类型（输入助手的类型过滤预选值）。只读探针：--uitest 要能读到
    // "编辑盒实例名时宿主真的把块类型交给了助手"这一跳（规则本身见 FbdInlineTypeHint）。
    QString inlineTypeHint() const { return m_inlineTypeHint; }
    // 现在开着的是哪一格（--uitest 取证用：判据按枚举比，不按可见文本）
    FbdInlineCell inlineCell() const { return m_inlineCell; }
    // 插入 POU 块：弹出"输入助手"挑一个 FB/FUNCTION，落到视图中心。
    // 这是 FBD 唯一能拿到 POU 块的入口（工具箱的 pou: 条目走同一条）。
    void InsertPouBlockInteractive();
    // 插到视图中心的 POU 块（工具箱 pou:<名> 直接落地，不再弹对话框）
    FbdBlockItem* InsertPouBlockAtViewCenter(const QString& pouName);
    // 可调用目录刷新后的全量引脚重同步（宿主 refreshStSupport 末尾调用；
    // 覆盖"装载早于目录注入"与"被调 POU 接口改过"两种失配，见场景侧说明）
    void RefreshPouBlocks() { m_scene->RefreshPouBlockPinsAll(); }

    // 撤销/重做（快照式：内容每次变化压栈，最多 50 步）
    void Undo();
    void Redo();
    bool CanUndo() const { return m_undoStack.CanUndo(); }
    bool CanRedo() const { return m_undoStack.CanRedo(); }
    void DeleteSelected();   // 主窗口"编辑→删除"与 Del 键共用

    // ---- 布局（网格吸附 / 全选 / 自动整理）----
    // 网格吸附：关时插入与拖动都落在原始坐标（原样保留，不做隐式取整 ——
    // 用户手摆的位置被偷偷挪到别的点，比不吸附更烦）；开时按 SnapStep() 取整。
    bool SnapEnabled() const { return m_snap; }
    // 下发到场景：SetSnap 是唯一的开关入口（工具条勾选态、程序调用都走它），
    // 所以"吸附开没开"只存在一份，不会出现编辑器和画布各持一份而不同步
    void SetSnap(bool on);
    void ToggleSnap();
    // Ortho routing (H-V-H polyline; default off = cubic bezier). View-only --
    // the routing form is a reading habit, not graph content, so it is never saved
    // or undone. This is the single entry (toolbar and programmatic calls); the
    // scene only re-routes (FbdScene::SetOrthoRouting).
    void SetOrthoRouting(bool on);
    bool OrthoRouting() const { return m_ortho; }
    void SelectAll();      // 全选节点（Ctrl+A）
    // 自动整理：按数据流重排成列（上游在左、同列对齐），连线尽量短。
    // 只改坐标，不动图与连线 —— 语义不变，随时可撤销。
    void AutoLayout();
    // 吸附粒度（与 drawBackground 的网格步长保持一致）
    static constexpr double SnapStep() { return 24.0; }

    // ---- 视图缩放（25% ~ 400%）----
    // QGraphicsView 自带变换：图元/命中/滚动条都由 Qt 处理，鼠标坐标无需换算
    static constexpr double kZoomMin = 0.25;
    static constexpr double kZoomMax = 4.0;
    void SetZoom(double z);
    double Zoom() const { return m_zoom; }
    void ZoomBy(double factor);          // 相对缩放（菜单/快捷键/滚轮用）

    // ---- 未声明变量标注（红色波浪下划线）----
    // var/out 节点的名字若不在当前 POU 的可见变量表里，节点名底下画波浪线
    void SetUndeclaredNames(const QStringList& names);
    // 属性提交的"就地校验"闸门（宿主注入，转交画布，见 FbdScene::setNameGate）
    void SetNameGate(FbdScene::NameGate gate);
    // Online/debug write/force exit (host-injected, forwarded to the canvas; see FbdScene::setValueWriteHook)
    void SetValueWriteHook(FbdScene::ValueWriteHook hook) {
        m_scene->setValueWriteHook(std::move(hook));
    }
    // 画布右键「单步到此」的出口（转交画布；宿主没注入 = 菜单里没有这一项）
    void SetElementStepHook(FbdScene::ElementStepHook hook) {
        m_scene->setElementStepHook(std::move(hook));
    }
    // 释放强制的出口（同上，转交画布；判据用 HasValueHooks 读"宿主真注入了没"）
    void SetValueReleaseHook(FbdScene::ValueReleaseHook hook) {
        m_scene->setValueReleaseHook(std::move(hook));
    }
    bool HasValueHooks() const {
        return m_scene != nullptr && m_scene->HasValueWriteHook() &&
               m_scene->HasValueReleaseHook();
    }

    // ---- 在线监视：var/out 节点上的当前值芯片 ----
    // 空表 = 停机/断开，清掉所有芯片。表由宿主一帧建一次（EditorWindow::BuildLiveQ），
    // 所有页签共用同一份 —— 画布不再逐帧小写化重建、也不再整表深拷贝。
    void SetLiveValues(const QMap<QString, QString>& liveQ);
    // 画布上的强制 / 准备值标记（F 角标与 <值> 徽标，与 LD 画布同口径；见 FbdScene::setForceMarks）。
    // 由宿主每帧随在线快照一起推（强制可能来自本帧之外的其他入口），纯显示、不影响求值。
    void SetForceMarks(const std::map<std::string, std::string>& forced,
                       const std::map<std::string, std::string>& prepared);
    // 该 POU 的变量声明（名字 -> IEC 类型），用于给芯片挑格式
    void SetDeclTypes(const std::map<std::string, std::string>& declTypes);

    // ---- F7 诊断在画布上的定位 ----
    // 画布没有"源码行"，编译器报的是节点 id（FbdError::nodeId）。这两条配套用：
    //  · HighlightElement：双击消息面板那一行 -> 选中该节点并滚到视野中央
    //  · SetNodeErrors：把所有出错节点的 id 标红（改动后自动清空 —— 错的是
    //    旧图，改完还挂着红框会误导）
    void HighlightElement(const QString& elementId);
    void SetNodeErrors(const QStringList& elementIds);

    // ---- Canvas breakpoints (F9) ----
    // Toggle tri-state on the selected nodes (criteria: FbdScene::ToggleBreakpointOnSelected).
    // Emit breakpointsChanged only when something really changed: the table must be re-pushed, but no
    // selection / a refusal must not disturb the host.
    bool ToggleBreakpoint(QString* why = nullptr);
    // "Clear all" entry for the debug panel button: drop every breakpoint on this canvas.
    // Emits breakpointsChanged only on a real change (same contract as ToggleBreakpoint).
    bool ClearBreakpoints();

signals:
    void contentChanged();
    void zoomChanged(double zoom);
    // 剪贴板有无内容（主窗口据此启用/禁用"粘贴"）
    void clipboardChanged();
    // 画布上的 POU 块要求打开被调 POU 的源码（双击/右键，见 FbdScene 同名信号）
    void pouSourceRequested(const QString& pouName);
    // F9 toggled breakpoint marks: the host re-pushes the breakpoint table from the latest document and
    // refreshes the summary (the same exit as the ST page's breakpointsChanged).
    void breakpointsChanged();
    // Non-blocking hint for a refused canvas action (e.g. F9 with nothing to toggle): the host shows
    // it transiently in the status bar -- a modal box would block editing, silence would look broken.
    void hintMessage(const QString& text);

protected:
    // 主题切换（调色板 PaletteChange）：画布底色/网格按新主题重绘
    void changeEvent(QEvent* ev) override;
    bool eventFilter(QObject* watched, QEvent* event) override;   // 画布 Del 键

private:
    void RecordSnapshot();
    void ApplySnapshot(const nlohmann::json& snap);
    nlohmann::json Snapshot() const;
    // 配色设置/主题变更后的画布换装：背景刷、连线 pen、缓存作废、整幅重绘
    void ApplyCanvasSettings();

    FbdScene* m_scene{nullptr};
    QGraphicsView* m_view{nullptr};
    double m_zoom{1.0};
    QSet<QString> m_undeclared;   // 未声明变量名（小写），LoadFrom 时重放
    // F7 诊断出错的节点 id（LoadFrom 时重放；改动后清空）
    QStringList m_errorIds;
    // 进程内剪贴板（见 CopySelection 的说明：不上 QClipboard）
    FbdGraph m_clipboard;
    QPointF m_clipMinPos;
    QComboBox* m_insert{nullptr};
    // Inline-edit overlay: the item being edited + its original text on entry (Esc and the "unchanged"
    // check both use it). Beyond that the pointers own nothing -- parented to the view, they die with it.
    QLineEdit* m_inline{nullptr};
    QToolButton* m_inlineBtn{nullptr};
    FbdBaseItem* m_inlineItem{nullptr};
    QString m_inlineOrig;
    // 就地单元格的期望类型（输入助手的类型过滤预选值；空 = 不预选）。编辑点算一次、
    // 点 "..." 时用 —— 目前只有"盒实例名"单元格给得出（= 块类型），见 BeginInlineEdit。
    QString m_inlineTypeHint;
    FbdInlineCell m_inlineCell{FbdInlineCell::None};
    QPointF m_inlinePos;   // 重开面板（闸门拦下改名）要回到同一格
    bool m_inlineAsstBusy{false};   // 模态输入助手开启期间抑制 FocusOut 提前提交
    ladderapp::SnapshotUndoStack<nlohmann::json> m_undoStack;  // U1：统一快照撤销栈
    bool m_loadingSnap{false};      // 装载/撤销回放期间抑制快照记录
    bool m_snap{false};             // 网格吸附（默认关：见 ToggleSnap 的说明）
    bool m_ortho{false};            // ortho routing (default off; see SetOrthoRouting)
    bool m_editLocked{false};       // 在线监视/调试态只读（见 SetEditLocked）
    int m_envListenerId{-1};        // EditorSettings 监听器（析构时注销）
};
