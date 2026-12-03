#pragma once
// SFC 顺序功能图编辑器：步（含动作块）+ 转换（条件）+ 连线。
// 数据模型为 ieccore::SfcChart（UI 与实现分离：编辑器只编辑/序列化模型，
// 编译由 ieccore::SfcCompiler 完成；转换条件是 ST 表达式，动作体是 ST 或 IL
// 语句序列，可以是共享的动作定义、也可以写在步旁的内联体）。
// 交互：添加步（选中步下方自动带转换）/ 连接到… / 动作定义 / 删除；
// 双击步编辑（名称/初始步/终止步/动作块含内联体），双击转换编辑条件与端点。
#include <QWidget>
#include "SnapshotUndoStack.hpp"
#include <QGraphicsScene>
#include <QGraphicsObject>
#include <QPixmap>
#include <QHash>
#include <QMap>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <QGuiApplication>
#include <QPalette>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>

#include "ladderapp/iec/SfcModel.hpp"

#include "EditorSettings.h"   // SfcUndeclaredColor 走"未声明变量"角色配色

using ladderapp::SfcAction;
using ladderapp::SfcActionAssoc;
using ladderapp::SfcChart;
using ladderapp::SfcStep;
using ladderapp::SfcTransition;

class SfcScene;

// 转换条件输入助手的一行类别（标题 + 候选词）。对话框侧把它铺成树的一级节点；
// 单独抽出来是为了让"符号按作用域拆成哪几组"这条规则可被自检直接读（模态框点不了）。
struct SfcAssistGroup {
    QString title;
    QStringList words;
};

// 动作挂接的插入位次 —— 对侧 [CE]SFCEditor.cs:2178-2231 的那一条算术，抄成可判据的
// 纯函数（步对话框是模态的，无人值守驱动不了，规则就得单独留出来）：
//   * 焦点不在动作行上 ⇒ 「之前」= 表头 0，「之后」= 表尾 rowCount；
//   * 焦点是第 focusRow 行 ⇒ 「之前」= focusRow，「之后」= focusRow + 1。
// 对侧**只有**"贴着焦点插"这一种，没有上移/下移、也没有拖拽重排（它的 AcceptDropAt
// 只认 ActionBlockBefore/After 两个位置、且只接受工具箱里**新**的动作，
// [E]SFCActionCell.cs:191-206）—— 列表次序就是存盘次序，改次序靠删了重插。
// 所以这里不做"移动一行"那种对侧没有的命令。
int SfcActionInsertIndex(int rowCount, int focusRow, bool after);

// ---- 在线"置步 / 复位步"（CODESYS 的 activate step）----
// SFC 的图元上没有"一个可写变量"（转换条件是一段表达式、步是一个状态），所以它的
// 对等入口是把该步的**编译产物状态槽** `$SFC_<pou>_X_<步名>` 当强制目标下发
// （见 ieccore 的 SfcStepActivationVarName）：运行期强制表会吞掉步状态方程的写入，
// 该步就停在被置的状态上，撤强制后恢复自然演化。
// 画布只交出"步名 + 想要的状态"，具体落到哪条通路（本机仿真强制表 / 本机运行时 /
// 设备 LA1 的 ForceVars）由宿主那一份 writeOrForceVar 判 —— 与 FBD 的写值/强制同一
// 口径，画布不复算第二套。
enum class SfcStepActivate {
    Activate,     // 置步（激活）：X 强制 TRUE，保持激活
    Deactivate,   // 复位步（失活）：X 强制 FALSE，保持失活
    Release,      // 释放置步：撤强制，回到自然演化
};
using SfcStepActivateHook =
    std::function<bool(const QString& stepName, SfcStepActivate what, QString* why)>;

// 未声明变量的红色：走 EditorSettings 的"未声明变量"角色（选项→编辑器页可配；
// 深浅主题各一套，默认即原来的亮红/暗红），与 ST/IL/FBD/LD 同一来源
inline QColor SfcUndeclaredColor()
{
    return ladderapp::EditorSettings::TokenColor(ladderapp::TokenRole::Error);
}

// 一条连线（步底边 -> 转换横杠、横杠 -> 目标步顶边）。
// 折线 + 末端箭头：SFC 的边是**有向**的，原来一根等宽直线看不出谁指向谁，
// 并行分叉（一进多出）时尤其分不清。
class SfcLinkItem : public QGraphicsPathItem
{
public:
    SfcLinkItem() = default;
    void paint(QPainter* p, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

private:
    void drawArrowHead(QPainter* p) const;
};

class SfcStepItem : public QGraphicsObject
{
    Q_OBJECT
public:
    // 自定义 Type：否则 qgraphicsitem_cast 对所有 QGraphicsObject 都判为同一类，
    // 把步当成转换 static_cast 出去（读错成员直接崩）
    enum { Type = UserType + 1 };
    int type() const override { return Type; }

    SfcStepItem(SfcScene* scene, const SfcStep& s);

    QString id() const { return m_id; }
    QString stepName() const { return m_name; }
    bool isInitial() const { return m_initial; }
    bool isFinal() const { return m_final; }         // 终止步（IEC 的 final step）
    // 宏步（含子图）：子图在宿主步激活期间运行、失活即整体复位（见 SfcModel.hpp）
    bool isMacro() const { return !m_subchart.steps.empty(); }
    const SfcChart& subchart() const { return m_subchart; }
    QString timeout() const { return m_timeout; }        // 步超时（TIME 或变量名）
    QString timeoutFlag() const { return m_timeoutFlag; } // 超时监视位（工程变量）
    QString minTime() const { return m_minTime; }         // MinTime (TIME or variable name)
    // Entry/exit action cells (CODESYS E/X): names from the action table
    QString entryAction() const { return m_entryAction; }
    QString exitAction() const { return m_exitAction; }
    // Element comment (CODESYS' per-element "Comment" attribute): descriptive only,
    // shown in the tooltip. Never read by the compiler.
    QString comment() const { return m_comment; }
    const std::vector<SfcActionAssoc>& actions() const { return m_actions; }

    // 步本体 + 动作块的高度（不含选中态虚线框的外扩）—— 摆位/间距用它，
    // 不能用 boundingRect().height()（那个含外扩边距，会把步间距越摆越开）
    qreal ItemHeight() const;
    // 属性列（对侧 property text cell）：当前应显示的文本，已按 Show.Value
    // （主开关）与 Show.Name（是否加 "属性名: " 前缀）组合；空 = 不占列。
    std::vector<QString> propertyTexts() const;
    qreal propertyColumnHeight() const;   // 按当前字体/属性宽度换行后的整列高

    void setName(const QString& n);
    void setInitial(bool on);
    void setFinal(bool on);
    void setActions(const std::vector<SfcActionAssoc>& a);
    void setSubchart(const SfcChart& c);
    void setTimeout(const QString& t, const QString& f);
    void setMinTime(const QString& t);
    void setEdgeActions(const QString& entry, const QString& exit);
    void setComment(const QString& c);   // element comment (tooltip only; see comment())
    void SyncFromChart(const SfcStep& s);
    // 几何选项变了（步宽/步高/动作行高）：boundingRect 是新算的，但 Qt 只在图元
    // **自己**调 prepareGeometryChange() 时才更新场景里那份旧边界 —— 外面的场景
    // 替它调不到（protected）。少这一步就是"改了选项数字在动、画布一动不动"。
    void RefreshMetrics() { prepareGeometryChange(); update(); }
    // 在线监视：该步当前激活（画布点亮）
    // 判等再 update：在线刷新 30ms 一拍，值不变时不该把整个图元重画一遍。
    // 返回 true = 真的变了（判据直接用返回值盯这个约定）。
    bool setLive(bool on) { if (m_live == on) return false; m_live = on; update(); return true; }
    bool isLive() const { return m_live; }
    // Online cumulative active time (IEC literal text like "T#1234ms"; empty = hidden). The duration
    // only means something while the step is alive, so the host pushes text only for active steps.
    bool setLiveTime(const QString& text)
    {
        if (m_liveTime == text) return false;
        m_liveTime = text;
        update();
        return true;
    }
    QString liveTime() const { return m_liveTime; }
    // Diagnostic attachment (CODESYS MessageIndication): this step has a compile/link error -> red dot
    // at the lower-right (macro and E/X badges own the upper-right; message badges are not mixed in).
    void setMarked(bool on) { if (m_marked == on) return; prepareGeometryChange(); m_marked = on; RefreshToolTip(); update(); }
    bool isMarked() const { return m_marked; }
    // Canvas breakpoint (F9 tri-state; state in the model as SfcStep::breakpoint): a full base plate
    // below the step box, taking no badge slot (macro/E/X top-right, diagnostic dot bottom-right are
    // all taken). Disabled = outline only.
    void setBreakpoint(bool on, bool off);
    bool hasBreakpoint() const { return m_breakpoint; }
    bool breakpointOff() const { return m_breakpointOff; }
    // 动作块独立断点：按局部坐标命中的动作块下标（未命中 = -1），及三态切换/清除。
    int actionIndexAt(const QPointF& localPos) const;
    bool toggleActionBreakpoint(int idx);
    bool clearActionBreakpoints();
    // 在线"置步/复位步"：该步的编译产物状态槽被强制表压住 -> 红底反白 "F" 角标
    // （与 FBD 画布 / LD 的 DrawForceBadge 同色同形）。纯显示，不改任何执行结果。
    void setForced(bool on) { if (m_forced == on) return; m_forced = on; update(); }
    bool isForced() const { return m_forced; }

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

    // 底/顶边中点（场景坐标）：连线的起止点。底边含动作块 —— 否则线会从
    // 动作块中间穿出来压在块上
    QPointF BottomPoint() const;
    QPointF TopPoint() const;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;

private:
    void RefreshToolTip();
    SfcScene* m_scene{nullptr};
    QString m_id, m_name;
    bool m_initial{false};
    bool m_final{false};
    bool m_live{false};       // 在线监视：当前激活
    QString m_liveTime;       // online cumulative active-time text (empty = hidden; see setLiveTime)
    bool m_marked{false};     // diagnostic attachment: this step has an error (red dot lower-right; see setMarked)
    bool m_breakpoint{false};       // canvas breakpoint (see setBreakpoint)
    bool m_breakpointOff{false};    // disabled: mark kept, no stop
    bool m_forced{false};           // 在线置步/复位步：状态槽在强制表里（见 setForced）
    // 这次按下到底挪没挪（挪了才发 chartChanged：单击选中不该把文件标脏）
    bool m_dragMoved{false};
    std::vector<SfcActionAssoc> m_actions;
    QString m_timeout, m_timeoutFlag;   // 步超时（编译期校验成对给出）
    QString m_minTime, m_entryAction, m_exitAction;   // MinTime + entry/exit cells
    QString m_comment;                                // element comment (tooltip only)
    SfcChart m_subchart;                // 宏步的子图（空 = 普通步）
};

class SfcTransitionItem : public QGraphicsObject
{
    Q_OBJECT
public:
    enum { Type = UserType + 2 };   // 见 SfcStepItem 注释：qgraphicsitem_cast 要它
    int type() const override { return Type; }

    SfcTransitionItem(SfcScene* scene, const SfcTransition& t, QPointF pos);

    QString id() const { return m_id; }
    QStringList fromIds() const { return m_from; }
    QStringList toIds() const { return m_to; }
    QString condition() const { return m_condition; }
    // Element comment (CODESYS' per-element "Comment" attribute): descriptive only,
    // shown in the tooltip. Never read by the compiler.
    QString comment() const { return m_comment; }
    int priority() const { return m_priority; }   // 0 = 未指定（按图形顺序）
    void setCondition(const QString& c);
    void setComment(const QString& c);   // element comment (tooltip only; see comment())
    void setPriority(int p);
    // Condition language (IEC 61131-3 6.5): empty or "ST" = ST expression,
    // "IL" = IL instruction list (model field SfcTransition::language). The
    // editor used to drop this field, silently downgrading an IL condition to
    // ST on the next save - storing it and writing it back in Chart() /
    // CollectSelection closes that gap.
    QString conditionLanguage() const { return m_language; }   // ""/ST | "IL"
    void setConditionLanguage(const QString& l) { m_language = l; }
    // 并行分支：多源（汇合）/ 多目标（分叉）
    void SetEndpoints(const QStringList& froms, const QStringList& tos);

    // jump 跳转（CODESYS 跳转图元）：纯视图标记 —— 编译语义与普通转换相同，
    // 唯一目标步存在 toIds()[0]。画布在横杠下方画折线 + 右向箭头 + 目标步名，
    // updateLinks 不再生成 to 侧链接（箭头本身就是"跳到那边"的视觉）
    bool isJump() const { return m_jump; }
    void setJump(bool on);

    // 在线监视：该转换条件当前为真（横杠刷主题强调色，tooltip 标注）
    void setLive(bool on);
    bool isLive() const { return m_live; }
    // Diagnostic attachment (CODESYS MessageIndication): this element has an error -> red dot at the
    // bar's left end. Unlike the "undeclared" wavy line on conditions, this is the compile/link error
    // anchor, replayed on every compile.
    void setMarked(bool on) { if (m_marked == on) return; prepareGeometryChange(); m_marked = on; UpdateToolTip(); update(); }
    bool isMarked() const { return m_marked; }
    // Canvas breakpoint (same tri-state as steps; state in the model as SfcTransition::breakpoint):
    // the base plate sits below the bar and its condition annotation (disabled = outline only).
    void setBreakpoint(bool on, bool off);
    bool hasBreakpoint() const { return m_breakpoint; }
    bool breakpointOff() const { return m_breakpointOff; }

    void SyncFromChart(const SfcTransition& t);
    // 同 SfcStepItem::RefreshMetrics：转换宽/高也是选项里的数，边界得由图元自己重报
    void RefreshMetrics() { prepareGeometryChange(); update(); }
    // 条件文本里引用了未声明变量 -> 文本底下画红色波浪线
    void setUndeclared(bool on) { m_undeclared = on; update(); }

    // 位置是否继续自动跟随端点中点。用户手动拖过之后置 false（手摆的位置是
    // 有意的，不能被下一次拖步又冲掉）；"吸附转换"按钮可一键恢复跟随。
    bool follows() const { return m_follow; }
    void setFollow(bool on) { m_follow = on; }
    // 正被用户拖着（拖动期间 updateLinks 不能做自动吸附，否则每一像素都被
    // 拽回端点中点，表现为"按住拖不动"）
    bool isDragging() const { return m_dragging; }

    // 条件标注文本（含 [Pn] 前缀）—— boundingRect 按它量宽，paint 用同一份
    QString label() const;
    // 条件文本的颜色：整段条件恰为 TRUE/FALSE 时用选项里的布尔字面量前景色
    // （对侧 [E]SFCCellLayouter.cs:499-503 的同一判据），其余用次要文字色。
    QColor conditionColor() const;
    // 属性列（转换的 Comment；CalcActiveTransOnly 开启且在线时追加源步激活态，
    // 对应对侧的 <转换>__ 监视格）。
    std::vector<QString> propertyTexts() const;
    qreal propertyColumnHeight() const;
    // 在线且所有源步都激活（对侧 CalcActiveTransOnly 的 StepCondition 口径）。
    bool activeNow() const;

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;

private:
    void UpdateToolTip();   // 转换的判定顺序提示（同源互斥规则）
    qreal labelTextWidth() const;   // 右侧条件标注的实际宽（elide 到 260 以内）
    qreal jumpNameWidth() const;    // jump 目标名实际宽（elide 到 160 以内；非 jump 为 0）
    SfcScene* m_scene{nullptr};
    QString m_id, m_condition;
    QString m_comment;         // element comment (tooltip only)
    QString m_language;        // condition language (""/ST | "IL", see above)
    QStringList m_from, m_to;
    int m_priority{0};
    bool m_undeclared{false};
    bool m_jump{false};        // 跳转图元（见 isJump()，纯视图标记）
    bool m_live{false};        // 在线：条件当前为真
    bool m_marked{false};      // diagnostic attachment: this transition has an error (red dot at the bar's left end)
    bool m_breakpoint{false};  // canvas breakpoint (see setBreakpoint)
    bool m_breakpointOff{false};
    bool m_follow{true};
    bool m_dragging{false};   // 见 isDragging()
    QPointF m_pressPos;     // 拖动起点（判断"这次按下到底挪没挪"）
};

// 汇流排（CODESYS：并行=双横线、选择=单横线，横跨整组分支）。
// updateLinks 每次全量重建：纯视觉图元，z 低于步/转换、高于连线，
// 不参与选择/命中（鼠标穿透给底下的图元）。颜色在 paint 时现取，主题切换
// 随场景 update() 自动换装。
class SfcBusItem : public QGraphicsObject
{
public:
    // 一根横线占 2px；parallel 画上下两根（间距 3px）
    SfcBusItem(qreal x1, qreal x2, qreal y, bool parallel)
        : m_rect(QRectF(qMin(x1, x2), parallel ? y - 3.0 : y,
                        qAbs(x2 - x1), parallel ? 5.0 : 2.0)),
          m_parallel(parallel)
    {
        setZValue(-0.5);
        setAcceptedMouseButtons(Qt::NoButton);
        setFlag(ItemIsSelectable, false);
    }

    QRectF boundingRect() const override { return m_rect; }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;

private:
    QRectF m_rect;
    bool m_parallel;
};

class SfcScene : public QGraphicsScene
{
    Q_OBJECT
public:
    explicit SfcScene(QObject* parent = nullptr);

    void LoadChart(const SfcChart& c);
    SfcChart Chart() const;  // 从图元重建（坐标/名称/条件以图元为准，动作定义取自 m_actions）
    // 转换 id 顺序（与 Chart().transitions 同序），只取 id —— 在线点灯每帧都要它，
    // 而 Chart() 会把每个步/转换的全部字段重建一遍（见 .cpp 实现处说明）。
    QStringList TransitionIds() const;
    // ---- 运行期标志的 per-POU 配置（见 SfcChart::flags）----
    // 空表 = 旧工程全开；对话框按 EffectiveFlagOptions 展示"当前生效值"。
    std::map<std::string, SfcChart::FlagOption> FlagOptions() const { return m_flags; }
    void SetFlagOptions(const std::map<std::string, SfcChart::FlagOption>& f);
    // 生成码选项（CODESYS SFCProperty.CalcActiveTransOnly）：随图走，编译器与
    // 在线监视格读同一份值（见 SfcChart::calcActiveTransOnly）。
    bool calcActiveTransOnly() const { return m_calcActiveTransOnly; }
    void SetCalcActiveTransOnly(bool on);
    // 标志表 + 生成码选项一次性提交（对话框一次"确定"只压一条撤销快照）
    void SetPouOptions(const std::map<std::string, SfcChart::FlagOption>& f,
                       bool calcActive);
    // 未启用的运行期标志名（小写；Use=false。空表 = 全部启用）。标志面板据此
    // 显示「未启用」并禁用置/清按钮。
    QSet<QString> DisabledFlagNames() const;
    // Load-time self-heal (CODESYS SetFirst semantics): when the chart has steps
    // but none of them is initial, promote the first step. The compiler demands
    // exactly one initial step (SfcCompiler validation) and old files or
    // hand-edited JSON often lack the flag - fix it on open instead of leaving
    // the user to guess. Returns true when a step was promoted. Undo/redo replay
    // does NOT call this (a snapshot must be restored verbatim).
    bool EnsureInitialStep();

    // ---- Canvas clipboard (SfcEditor owns the buffer; these two are the
    // collection / drop points) ----
    // Collect selected steps plus every transition whose endpoints all lie in
    // that set (half-selected transitions stay behind - copying steps without
    // their transitions would paste dangling bars). actions are not copied (the
    // action table lives on the root chart, references stay valid).
    // minPos = top-left corner of the selected steps, used to align the drop.
    // Returns false when nothing is selected.
    bool CollectSelection(SfcChart* out, QPointF* minPos) const;
    // Drop a sub-graph: step/transition ids are re-numbered (reusing the old ids
    // would collide with the items already on the canvas), copies whose names
    // clash are renamed to <name>_1/_2... ("step names unique per layer" is a
    // compile-time check), the initial flag is stripped when the chart already
    // has an initial step (that flag must stay unique), and coordinates are
    // offset to dropAt. Pasted items end up selected; updateLinks + chartChanged
    // run afterwards (undo snapshot + dirty flag).
    void PasteSubGraph(const SfcChart& sub, const QPointF& dropAt);

    // returns the new step item (so a drop can open its dialog right away); null = canvas read-only or refused
    SfcStepItem* AddStepBelow(SfcStepItem* above);  // above 可空（放视图中心）
    // Insert "transition + step" ABOVE the given step (mirror of AddStepBelow). Only when the step
    // has exactly one single-source incoming edge: inserting a plain step at a merge would rewrite
    // the merge as "one leg grew a step" -- a different graph, not guessed here; callers (context
    // menu) grey out accordingly.
    // same as above; returns the new step item (drops open its dialog right away), null = refused
    SfcStepItem* AddStepAbove(SfcStepItem* below);
    // 设为初始步（对侧 SetInitStepCommand）：置这一个、清其余 —— 图里因此永远不会
    // 被点成 0 个初始步（步对话框那一侧的 Contains 护栏说的是同一件事）。
    // 返回假 = 没改动（它本来就是初始步）或在线只读态。
    bool MakeInitialStep(SfcStepItem* step);
    // 设为/取消终止步（Final Step，与初始步互斥）
    bool ToggleFinalStep(SfcStepItem* step);
    // 右键步快捷编辑入口/出口动作（对侧 AddEntryActionCommand / AddExitActionCommand）
    bool EditStepEdgeAction(SfcStepItem* step, bool isExit);
    // 右键步快捷添加一条动作关联（对侧 InsertActionAssociationCommand）
    bool AddActionAssocQuick(SfcStepItem* step);
    // 右键步直接进入宏步子图编辑（对侧 ZoomMacroCommand）与在下方插入宏步（InsertMacroAfterCommand）
    bool EditStepSubchart(SfcStepItem* step);
    bool InsertMacroBelow(SfcStepItem* above);
    // ---- 插入跳转（对侧 [CE]InsertJumpCommand / InsertJumpAfterCommand）----
    // 我方模型的跳转不是另一种图元，而是**一条恰好一个目标的转换带 jump 标记**
    // （画布把到目标的连线换成右向箭头 + 目标步名），编译语义与普通转换相同。
    // 焦点=步 ⇒ 从这一步起跳；焦点=转换 ⇒ "在前"从它的源步起跳、"在后"从它的目标
    // 步起跳（对侧那两条命令的守卫就是"焦点/前一个 sibling 是转换"）。目标步从弹出
    // 的名字清单里选：对侧是跳转名输入格的完成列表，候选只有步与并行分支
    //（[O]SFCLabelItemCollector.cs:19-46，转换/动作/跳转都不给），我方按这个口径
    // 只列步。
    // **"跳转只能在分支末端"这条校验在编译器**（对侧 [CO]SFCErrorCollector.cs:228-237
    // Error.JumpOnlyAtEndOfBranch 也是报在编译期）：画得出来、编不过，与 CFC 的 REF=
    // 同一口径 —— 编辑器不偷偷拦，拦了用户就看不见自己画错了什么。
    // 返回假 = 在线只读 / 没有可当起点的步 / 没有可选目标步（原因写进 why）。
    bool InsertJumpStep(SfcStepItem* from, QString* why);
    // 纯建图那半段（起跳点与目标都给死）：清单版弹完步名清单就转给它。
    // 判据走这条 —— 菜单是模态的，无人值守点不动。
    bool InsertJumpTo(SfcStepItem* from, SfcStepItem* target, QString* why);
    // 从一条转换的某一端起跳：before = 源步（"在前插入跳转"），否则 = 目标步
    //（"在后插入跳转"）。要求该转换恰一源一目标，否则回绝并给原因。
    bool InsertJumpFrom(SfcTransitionItem* anchor, bool before, QString* why);
    // ---- 单插一个转换 / 插一对"转换 + 步"（对侧 InsertTrans(+After)、InsertTransStep）----
    // 对侧的守卫表（[CE]SFCEditor.cs:1760-1970）：插单个转换**不挑焦点类型**（任何
    // 段内元素前后都能插，插完就是个还没接线的横杠，等用户去接）；只有"转换 + 步"
    // 那一对才看焦点：焦点是宏步/步/跳转/并行分叉 ⇒ 先转换后步，焦点是普通转换或
    // 非并行分支 ⇒ 先步后转换，其余直接回绝。我方照这张表办。
    bool InsertBareTransition(SfcStepItem* anchor, bool after, QString* why,
                              QString* note = nullptr);
    // anchor 可以是步也可以是转换（用 QGraphicsItem* 收，内部按 dynamic_cast 分派）
    bool InsertTransStepPair(QGraphicsItem* anchor, bool after, QString* why);
    // ---- 一键切「选择分支 ↔ 并行分支」（对侧 ToggleAlternative / ToggleSimultaneous）----
    // 对侧翻的是 SFCBranch 上的一个 Parallel 布尔（[CE]SFCEditor.cs:2446-2470），
    // 因为它一个分支元素同时代表分叉与汇合、两边的支路本来就挂在分支里。我方模型
    // 没有分支元素：选择 = 同一源步的多条单目标转换（互斥，同真取排序最前的一条），
    // 并行 = 一条多目标的转换（分叉）或一条多源的转换（汇合，IEC 双横线）。所以这里
    // 是**按图形改写**，不是翻标志位，两条纪律要写明白：
    //   * 并行→选择：把那一条多端横杠拆成 N 条单源单汇转换，条件文本**逐条沿用**同
    //     一份（用户之后各改各的）；
    //   * 选择→并行：把同一源（或同一汇）的 N 条转换并成一条多端横杠，条件不同时
    //     用 AND 串起来 —— 这正是要"全部条件都满足才同时走"的意思，不是猜的。
    // 只改被点的那一侧（分叉改了，汇合还是老形状）：对侧一个元素管两侧，我方两侧
    // 是两个图形，所以改完在提示里说清"另一侧没动"，让人自己决定。
    // 返回假 = 不该切的形状（跳转、已经单端）或在线只读，原因写进 why。
    bool ToggleBranchParallel(QGraphicsItem* anchor, bool toParallel, QString* why);
    // Insert another "transition + step" on the transition's source side = a new choice-branch leg
    // (CODESYS' Insert Branch Left/Right). Bus lines need no manual drawing: rebuildBuses groups
    // "multiple single-target transitions out of one source step" and the bar appears by itself.
    // Again only for plain single-source/single-sink transitions.
    bool AddBranchLeg(SfcTransitionItem* anchor, bool toRight);
    // Toolbox drags "step" onto the canvas (CODESYS' AbstractSFCToolBoxItem + hanging drop):
    // drop on a transition = splice into that chain (source step -> new step -> original target,
    // i.e. "insert step above" on the transition's target); on/near a step = insert below it;
    // neither = start an isolated step at the point (isolated steps are named at compile time,
    // not silently waved through).
    // macro=true opens the step's property dialog right away -- a macro step without a sub-diagram
    // is half done; let the user draw it on the spot instead of leaving a block that "looks like a
    // macro step but won't compile".
    bool DropStep(const QPointF& at, bool macro);
    // Toolbox drags "transition" into the canvas = adds another branch leg to the step at the drop
    // point (two steps in this model always already have a transition between them, so "insert
    // another" really means adding a choice leg; left/right depends on the drop side).
    bool DropBranch(const QPointF& at);
    // 拖放预览与落点共用同一判据（§69.5）：DragMove 期就问"这一放会不会落地"，
    // 不能等松手才说不行（光标说能放、结果什么都不发生，比直接拒绝更糟）。
    // 实现与 DropStep/DropBranch 共用下面的命中函数，不另写一份几何规则。
    bool CanDropStep(const QPointF& at) const;
    bool CanDropBranch(const QPointF& at) const;
    void ConnectTo(SfcStepItem* from);              // 弹出目标选择
    void DeleteSelected();
    // 在线监视/调试态只读（与 FbdScene::SetLocked、LD 的 SetMonitorMode 同一口径）：
    // 双击改步/改转换、加步、接线、删除、整理全部停摆；选中、滚动、激活步点亮照旧。
    void SetLocked(bool on);
    bool Locked() const { return m_locked; }
    void EditActionsDialog();                       // 动作定义表
    void Relayout();
    SfcStepItem* SelectedStep() const;              // 当前选中步（工具栏用）
    // 主题/DPI 变化：作废网格瓦片与所有图元的离屏缓存（下次绘制重建）
    void InvalidateItemCaches();
    // 几何选项变了（选项→顺序功能图那六个数）：boundingRect 变了却不 prepareGeometryChange
    // 的话，旧矩形会留在场景里 —— 表现为选中框、命中区和连线端点都按老尺寸走。
    // 所以这里是"逐个报边界 → 重画 → 重算连线 → 扩场景矩形"，不是简单 update()。
    void RefreshGeometry();
    // 配色/主题变更后重设所有连线的 pen（pen 创建时设置一次，不随 paint 取色）
    void RetuneLinkPens();
    void EditStepDialog(SfcStepItem* item);         // 步编辑对话框（双击 / --shot 截图）
    void EditTransitionDialog(SfcTransitionItem* item);  // 转换编辑对话框（双击 / --shot）
    // 动作体文本编辑框：ST/IL 语法高亮 + 未声明实时波浪线（扫描器由宿主灌入）。
    // 返回 false = 用户取消。lang 允许为空（按 ST）
    bool EditBodyText(const QString& title, QString* body, QString* lang);
    // 未声明变量名单（小写）-> 转换条件画红色波浪下划线
    void setUndeclaredNames(const QSet<QString>& lowerNames);
    // 祖先步名（宏步子图窗口用）：编译器里子图可见祖先步（继承 parent->visible），
    // 子图文本引用祖先步名是合法布尔引用 —— 滤除/挖空名单不算上它就是误报红线
    void setAncestorStepNames(const QStringList& names);
    // ---- 转换条件输入助手的符号作用域（CODESYS 的 Variables 类别里"局部/全局"是两个开关）----
    // 宿主按页签下发：local = 本 POU 自己声明的名字，global = 全项目可见名（全局表 +
    // EtherCAT I/O + 轴/组状态 + 库全局）。两份都空 = 宿主没下发，助手退回原来那份
    // 平表（EditorServices::OperandWords()，拆分前的行为），老调用点一个字不用改。
    void setScopedOperandWords(const QStringList& local, const QStringList& global);
    // 助手要展示的符号分组（只读）：宿主下发过任一份作用域 -> 「局部变量」/「全局变量」
    // 两组；都没下发 -> 单组平表。对话框本身要点鼠标，所以把这条规则单独留成查询口，
    // 自检据此钉住拆分口径而不必驱动模态框。
    QList<SfcAssistGroup> operandAssistantGroups() const;
    // 滤掉步名：步名在条件/动作体里是合法布尔引用（编译成步状态变量），但工程
    // 符号表里没有它们 —— 不滤就会被画成"未声明"的红线（误报比漏报烦人）
    QSet<QString> filterStepNames(const QSet<QString>& lowerNames) const;
    // 同一件事在**文本**这一侧的做法：把整词的步名原地挖成空格，其余字符不动。
    // 提交前的闸门只能拿一段文本去问宿主（宿主不认识这张图上的步），不挖就会
    // 拿步名去弹"未声明的变量"（画布红线那条路已经由 filterStepNames 滤过了）。
    QString maskStepNames(const QString& text) const;

    // ---- 动作体（对话框里编辑的 ST/IL 文本）的未声明标注 ----
    // 宿主把 VarScope 扫描器塞进来，动作体/内联体的编辑框就能像 ST 页那样
    // 边打字边画红线。签名带 isIl：IL 助记符与 ST 关键字不同表，扫错了会把
    // LD/ST 这类指令名误判成变量。
    using BodyScanner = std::function<QSet<QString>(const QString& text, bool isIl)>;
    void setBodyScanner(BodyScanner scan);
    QSet<QString> scanBody(const QString& text, bool isIl) const;

    // ---- 属性提交的"就地校验"闸门（宿主注入）----
    // 转换条件、动作名、动作体/内联体都是在对话框里敲的，提交后只等主窗口的
    // 防抖重算出红线 —— 拼错的名字当场是静默通过的。宿主（EditorWindow）把闸门
    // 塞进来后，点"确定"时先去查**编译期那一张表**：未声明就提示 + 就地"添加变量"，
    // The gate may reject ("go back and fix the name"): the dialog stays open,
    // the typed text is preserved. Signature: (text, parent, isIl) -> true lets
    // it through / false blocks. The text is either a single name or a whole
    // expression (the host splits it by scanning identifiers).
    // isIl tells the host which scanner table to use: IL mnemonics (LD/STN/...)
    // are not ST keywords, so scanning an IL condition with the ST table reports
    // every mnemonic as an undeclared variable.
    using NameGate = std::function<bool(const QString& text, QWidget* parent, bool isIl)>;
    void setNameGate(NameGate gate) { m_nameGate = std::move(gate); }
    // 空闸门 = 不校验（独立跑画布/单测时）。步名在这里统一挖掉，两个调用点
    // （转换条件 / 动作体）就不必各写一遍
    bool gateNames(const QString& text, QWidget* parent, bool isIl = false) const
    { return !m_nameGate || m_nameGate(maskStepNames(text), parent, isIl); }

    // ---- 运行期监视：在线时把当前激活的步点亮 ----
    // 步名集合按**步名**（不是 id），大小写不敏感；传空集合 = 取消高亮
    void setLiveSteps(const QSet<QString>& lowerStepNames);
    // Online cumulative active time: key = step name (lowercase, same rule as setLiveSteps), value =
    // display text. Only active steps (host-picked) get text, everything else is cleared -- last
    // frame's duration must not linger as "still timing".
    void setLiveStepTimes(const QMap<QString, QString>& lowerNameToText);
    // Tools>Options switch (CODESYS "ShowOnlineStepTime", OptionsDialog editor page): display-only
    // gate for the step-time text above. The last push is kept, so flipping it back on restores the
    // text immediately instead of waiting for the host's next refresh.
    void SetShowStepTimes(bool on);
    bool ShowStepTimes() const { return m_showStepTimes; }
    // 在线：转换条件当前为真的**转换 id** 集合；传空集合 = 全部取消
    void setLiveTransitions(const QSet<QString>& ids);
    // 在线监视态（CODESYS 的 online monitoring）：CalcActiveTransOnly 的
    // <转换>__ 监视格只在在线时出现 —— 离线时属性列不该凭空多一行 "FALSE"。
    // 宿主按快照空/非空下发（断开 = false）。
    void setOnlineActive(bool on);
    bool onlineActive() const { return m_onlineActive; }

    // F7 诊断双击定位：按步 id / 步名 / 转换 id 选中并滚到视野中央
    void HighlightElement(const QString& elementId);
    // Diagnostic attachment (CODESYS MessageIndication): elements with errors get red-dot badges.
    // Keys follow HighlightElement (step id / step name / transition id); replayed in full on every
    // compile, anything off the list is cleared.
    void setMarkedElements(const QSet<QString>& keys);

    // F9 tri-state (none -> breakpoint -> disabled -> none) on the selected step/transition. Both
    // steps and transitions are execution units (steps emit the state equation, transitions emit the
    // condition + fire), so unlike FBD there is no per-kind refusal -- there var/const are pure
    // sources emitting nothing. Returns false = nothing selected.
    bool ToggleBreakpointOnSelected();
    // Drop every breakpoint mark on this chart -- steps, transitions and macro-step sub-charts
    // (sub-chart keys carry the layer chain; a leftover mark in there would keep stopping the
    // debugger while the root canvas shows nothing). True = something changed.
    bool ClearBreakpoints();

    // ---- 在线"置步 / 复位步"（CODESYS 的 activate step；见 SfcStepActivate）----
    // 宿主注入出口：画布只交出"步名 + 想要的状态"，落哪条通路由宿主的 writeOrForceVar 判。
    void setStepActivateHook(SfcStepActivateHook hook) { m_stepActivate = std::move(hook); }
    bool HasStepActivateHook() const { return static_cast<bool>(m_stepActivate); }
    // ---- 画布右键「单步到此」（一次性断点 + 继续，见 EditorWindow::stepToCanvasElement）----
    // 交出右键落点那枚的图元 id（根图上的步/转换；与 SfcBreakpointKeys 的拼链在根图层
    // 空前缀时一致）。宏步子图窗口不注入这条钩子，菜单里也就不出现这一项。
    using ElementStepHook = std::function<void(const QString& elementId)>;
    void setElementStepHook(ElementStepHook hook) { m_elementStep = std::move(hook); }
    bool HasElementStepHook() const { return static_cast<bool>(m_elementStep); }
    // 对某一步执行置步/复位/释放。没有出口（离线/宿主没给）时返回 false 并把原因写进 why ——
    // 菜单路径据此弹原因，自检据此断言"画布交给宿主的是步名 + 状态"。
    bool activateStep(const QString& stepName, SfcStepActivate what, QString* why);
    // 被强制压住的步名（小写）集合 -> 画 "F" 角标。空集合 = 全部撤净（停机/断开）。
    void setForcedSteps(const QSet<QString>& lowerStepNames);

    // 只读查询：按步 id 找步图元（JumpTargetName 等自由助手也要用）
    SfcStepItem* stepById(const QString& id) const;
    // same, by transition id (the context menu's "insert branch" and the self-test use it as the anchor)
    SfcTransitionItem* transById(const QString& id) const;
    // 拖放命中：取离 at 最近的那一枚（在半径内），没有返回 nullptr。DropStep / DropBranch /
    // CanDrop* 共用这一份几何规则 —— 预览与落点各写一份迟早会"说的和做的不一样"。
    SfcTransitionItem* HitTransitionAt(const QPointF& at) const;
    SfcStepItem* HitStepAt(const QPointF& at) const;
    // 转换能否作为"插入步"的锚：分叉转换（多目标）不猜往哪条腿插；汇合转换
    // （多源、单目标）可以 —— 插在汇合后的目标步之前对所有源没有歧义。
    bool CanSpliceAtTransition(const SfcTransitionItem* t) const;
    // All step names of the diagram (in appearance order): the transition-condition input assistant
    // uses them as the "jump label" category (CODESYS' SFCJumpLabelsInputAssistantCategory -- a jump
    // target IS a step name, not found in the symbol table, so without listing them users could only
    // copy from the canvas).
    QStringList stepNames() const;
    // 计算宏步对应的子图编译前缀后缀（与 SfcCompiler::buildUnit 的 `_M<childSeq>` 同序）
    QString MacroSuffixFor(const SfcStepItem* item) const;

signals:
    void chartChanged();      // 内容变化（编辑/拖动结束）：压撤销快照 + 刷脏标记
    void breakpointsChanged();
    void liveMacroViewRequested(const QString& stepName, const ladderapp::SfcChart& subchart,
                                const QString& macroSuffix);
    void geometryChanged();   // 纯几何刷新（拖动中的逐像素）：只重画连线，不压快照
    // Canvas context-menu clipboard commands (the buffer itself lives in
    // SfcEditor, same forwarding pattern as FBD)
    void copyRequested();
    void cutRequested();
    void pasteRequested(const QPointF& scenePos);   // drop point = right-click pos

protected:
    void drawBackground(QPainter* painter, const QRectF& rect) override;
    void contextMenuEvent(QGraphicsSceneContextMenuEvent* event) override;

private:
    friend class SfcStepItem;
    friend class SfcTransitionItem;
    QPointF MidpointOf(const SfcTransition& t) const;  // 转换初始位置（端点均值）
    void addLink(const QString& transId);              // 转换下挂一条连线
    void scheduleUpdateLinks();                        // 拖动期 0ms 合并重排（N1）
    void setDraggingItem(bool dragging);               // 拖动期延迟汇流排重建，松手一次收口（N1）
    void updateLinks();
    void rebuildBuses();     // 全量重建选择/并行汇流排（由 updateLinks 调用）
    void updateSceneRect();   // 场景矩形跟着内容走（否则新画的图在滚动区外）

    QImage m_gridTile;                  // 网格瓦片（平铺成背景，见 drawBackground）
    qreal  m_gridTileDpr{0};
    qreal  GridDpr() const;             // 瓦片的"设备像素/场景单位"（含缩放）
    std::vector<SfcAction> m_actions;   // 动作定义（名称 + 体，体语言见 SfcAction）
    std::map<std::string, SfcChart::FlagOption> m_flags;   // 运行期标志配置（见 FlagOptions）
    bool m_calcActiveTransOnly{false};  // 生成码选项（见 calcActiveTransOnly）
    QList<SfcStepItem*> m_steps;
    QHash<QString, SfcStepItem*> m_stepById;
    QList<SfcTransitionItem*> m_transitions;
    QSet<QString> m_undeclared;         // 未声明变量名（小写）
    QStringList m_ancestorSteps;        // 祖先步名（子图窗口灌入；见 setAncestorStepNames）
    QStringList m_localWords;           // 本 POU 自己的声明名（见 setScopedOperandWords）
    QStringList m_globalWords;          // 全项目可见名（同上）
    QSet<QString> m_live;               // 在线激活的步（小写步名）
    bool m_onlineActive{false};         // 在线监视态（见 setOnlineActive）
    // Online step-time display gate + the last push (kept so a toggle-on can restore instantly).
    bool m_showStepTimes{true};
    QMap<QString, QString> m_lastStepTimes;
    BodyScanner m_bodyScan;             // 动作体未声明扫描器（可空 = 不标）
    NameGate m_nameGate;                // 属性提交的校验闸门（宿主注入；空 = 不校验）
    SfcStepActivateHook m_stepActivate; // 在线置步/复位步出口（宿主注入；空 = 不提供，见 setStepActivateHook）
    ElementStepHook m_elementStep;       // 画布右键「单步到此」出口（宿主注入；空 = 菜单里不出现）
    bool m_updatingLinks{false};        // updateLinks 重入保护
    bool m_linksFlushScheduled{false};  // geometryChanged -> 0ms 合并调度（N1）
    bool m_draggingItem{false};         // 拖动期跳过每像素 rebuildBuses/updateSceneRect（N1）
    bool m_busesDirty{false};           // 拖动期标脏，松手一次重建（N1）
    bool m_locked{false};               // 在线监视/调试态只读（见 SetLocked）
    // 连线按转换分组（并行分支一个转换多条；data(1)=转换 id）
    QMap<QString, QList<SfcLinkItem*>> m_links;
    // 汇流排按 key 建（rebuildBuses 先删后建；key 见该函数）
    QMap<QString, SfcBusItem*> m_buses;
};

class SfcEditor : public QWidget
{
    Q_OBJECT
public:
    // subchartMode：编辑宏步子图的独立窗口用 —— 动作定义按根图一份，子图里
    // 改它是半份状态，隐藏那个入口（其余全功能）
    explicit SfcEditor(QWidget* parent = nullptr, bool subchartMode = false);
    ~SfcEditor() override;   // 注销 EditorSettings 监听器

    void LoadFrom(const ladderapp::SfcChart& c);
    ladderapp::SfcChart Chart() const;
    // 只回转换 id 的轻量访问器（在线点灯用：不重建整张图）
    QStringList TransitionIds() const;

    // 一帧监控快照里属于本单元的三张表：激活步 / 步累计时间 / 为真的转换 id。
    // 三张表来自**同一次**变量扫描（此前宿主为每张表各扫一整帧，一个 SFC 页签
    // 一帧就是三遍）。纯函数：ids 由 TransitionIds() 给（与 Chart().transitions 同序），
    // 自检直接钉槽名口径。
    struct LiveFrame {
        QSet<QString> steps;                // 小写步名（$sfc_<pou>_x_<步名>）
        QMap<QString, QString> stepTimes;   // 小写步名 -> "T#12ms"
        QSet<QString> transitions;          // 转换 id（sfc_<pou>_t<下标>）
    };
    static LiveFrame BuildLiveFrame(const QString& pouName,
                                    const std::map<std::string, long long>& values,
                                    const QStringList& transitionIds,
                                    const QString& macroSuffix = QString());
    // 一帧监控快照更新根图及已打开的宏步子图在线监视窗口（空 map = 停机/断开清帧）
    void UpdateLiveValues(const QString& pouName,
                          const std::map<std::string, long long>& values,
                          bool onlineActive);
    // 在线监视态打开宏步子图的只读实时监视窗口（支持递归子图）
    void OpenLiveMacroSubchart(const QString& stepName,
                               const ladderapp::SfcChart& subchart,
                               const QString& macroSuffix);

    // ---- Whole-canvas render (file -> export / print) ----
    // Renders the full scene content (not just the viewport) into one pixmap so
    // EditorWindow can treat every graphical page uniformly: grab full image,
    // page it. Empty pixmap on an empty chart.
    // keepOut：导出位图像素坐标下的内容保留区（打印分幅按坐标避让切线用，
    // 见 SceneKeepOut.h）。给 nullptr 时行为与既有一致。
    QPixmap RenderFullCanvas(QVector<QRect>* keepOut = nullptr) const;

    // 在线监视/调试态：整张 SFC 图转只读（宿主在 applyMonitorStateToTabs 里下发）。
    // 点亮激活步、缩放、取值都不受影响。
    void SetEditLocked(bool on);
    bool EditLocked() const { return m_editLocked; }

    // 撤销/重做（快照式：内容每次变化压栈，最多 50 步）
    void Undo();
    void Redo();
    bool CanUndo() const { return m_undoStack.CanUndo(); }
    bool CanRedo() const { return m_undoStack.CanRedo(); }
    void DeleteSelected();   // 主窗口"编辑→删除"与 Del 键共用
    // ---- Canvas clipboard (edit menu / canvas context menu / shortcuts share
    // it; in-process, same semantics as FBD) ----
    void CopySelection();     // no selection clears the buffer ("copy nothing")
    void CutSelection();      // copy then delete (copy-only while online)
    void PasteSelection();    // drops at the view centre; no-op without a buffer
    void PasteSelectionAt(const QPointF& scenePos);   // drop at a chosen point
    bool HasClipboard() const;    // menu enable state
    // 主窗口工具栏入口（与页内小工具条同一批命令）
    void AddStep();          // 在选中步下方（无选中则视图中心）加一步
    void ConnectSelected();  // 把选中步连接到目标步
    void EditStepActions();  // 选中步的动作定义对话框
    void AutoLayout();       // 转换吸附到步中心线
    // 运行期标志 + 生成码选项对话框（CODESYS SFC 对象属性里的 Flags 表与
    // CalcActiveTransOnly）。改的是本图的 SfcChart 配置（随图存盘、进撤销快照），
    // 不影响其它 POU。
    void EditPouOptions();

    // ---- 视图缩放（25% ~ 400%）----
    // QGraphicsView 自带变换，图元/命中/滚动条都由 Qt 处理，鼠标坐标无需换算
    static constexpr double kZoomMin = 0.25;
    static constexpr double kZoomMax = 4.0;
    void SetZoom(double z);
    double Zoom() const { return m_zoom; }
    void ZoomBy(double factor);          // 相对缩放（菜单/快捷键用）

    // ---- 未声明变量标注（红色波浪下划线）----
    // 画布上标的是**转换条件**（一条 ST 表达式）；动作体与内联体的下划线标在
    // 各自的编辑框里（那才是它们的文本呈现处），扫描器由主窗口灌入。
    void SetUndeclaredNames(const QStringList& names);
    // Diagnostic attachment: compiler-named canvas elements (step id / step name / transition id) ->
    // red-dot badges on items. Same exit as FbdEditor::SetNodeErrors; the host pushes the full set
    // on every compile.
    void SetMarkedElements(const QStringList& elementIds);
    // 祖先步名（编辑宏步子图的独立窗口用）：子图文本可合法引用祖先步名，
    // 灌进场景，过滤/挖空名单把它算进来 —— 详情见 SfcScene::setAncestorStepNames
    void SetAncestorStepNames(const QStringList& names);
    // 输入助手的符号作用域（宿主按页签下发；见 SfcScene::setScopedOperandWords）
    void SetScopedOperandWords(const QStringList& local, const QStringList& global);
    void SetBodyScanner(SfcScene::BodyScanner scan);
    // 属性提交（转换条件/动作名/动作体）的校验闸门，转交给场景（见 SfcScene::setNameGate）
    void SetNameGate(SfcScene::NameGate gate);
    // 在线"置步/复位步"出口（宿主注入，转交画布；见 SfcScene::setStepActivateHook）
    void SetStepActivateHook(SfcStepActivateHook hook) {
        m_scene->setStepActivateHook(std::move(hook));
    }
    // 画布右键「单步到此」出口（宿主注入，转交画布；见 SfcScene::setElementStepHook）
    void SetElementStepHook(SfcScene::ElementStepHook hook) {
        m_scene->setElementStepHook(std::move(hook));
    }
    // 被强制压住的步名（小写）-> 画 "F" 角标（见 SfcScene::setForcedSteps）
    void SetForcedSteps(const QSet<QString>& lowerStepNames) {
        m_scene->setForcedSteps(lowerStepNames);
    }
    // 未启用的运行期标志名（小写；见 SfcScene::DisabledFlagNames）
    QSet<QString> DisabledFlagNames() const {
        return m_scene != nullptr ? m_scene->DisabledFlagNames() : QSet<QString>();
    }

    // ---- 在线监视：当前激活步点亮（主窗口 monitorVars 下发）----
    // names = 激活步的步名（小写）；空集合 = 取消（停机/断开）
    void SetLiveSteps(const QSet<QString>& lowerStepNames);    // step online time (CODESYS' "show step online time"): host reads the same frame's monitor snapshot,
    // per-step $SFC_<pou>_T_<step> slot; key = step name (lowercase). Empty set = clear all.
    void SetLiveStepTimes(const QMap<QString, QString>& lowerNameToText);
    // Toolbox double-click (no landing gesture): insert sfc:step / sfc:macro / sfc:trans with the
    // view center as the drop point. Same rule as FbdEditor::InsertAtViewCenter.
    bool InsertToolboxElement(const QString& role);
    // 在线：条件为真的转换 id 集合（空集合 = 全部取消）
    void SetLiveTransitions(const QSet<QString>& ids);
    // 在线监视态开关（CalcActiveTransOnly 的监视格只在在线时显示；见
    // SfcScene::setOnlineActive）。宿主按快照空/非空下发。
    void SetOnlineActive(bool on);

    // F7 诊断定位：按元素 id（步 id/步名、转换 id）选中并滚到视野中央
    void HighlightElement(const QString& elementId);

    // F9: toggle breakpoint tri-state on the selected step/transition; emit breakpointsChanged only on a real change (host re-pushes the table)
    bool ToggleBreakpoint();
    // "Clear all" entry for the debug panel button (same contract as ToggleBreakpoint:
    // breakpointsChanged only on a real change).
    bool ClearBreakpoints();

signals:
    void contentChanged();
    void zoomChanged(double zoom);
    void clipboardChanged();   // buffer changed: main window refreshes "paste"
    void breakpointsChanged();
    // Same contract as the FBD canvas: a refused canvas action reports through a transient
    // status-bar hint instead of a modal box or silence.
    void hintMessage(const QString& text);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;  // 视图 Del 键
    void changeEvent(QEvent* event) override;                    // 主题切换重绘画布

private:
    void RecordSnapshot();
    void ApplySnapshot(const nlohmann::json& snap);
    nlohmann::json Snapshot() const;
    // 配色设置/主题变更后的画布换装：背景刷、连线 pen、缓存作废、整幅重绘
    void ApplyCanvasSettings();

    SfcScene* m_scene{nullptr};
    QGraphicsView* m_view{nullptr};
    double m_zoom{1.0};
    // In-process clipboard (same as FBD: never goes to QClipboard - a sub-graph
    // would need a MIME convention, while in-project page-to-page paste is the
    // whole use case)
    SfcChart m_clipboard;
    QPointF m_clipMinPos;
    ladderapp::SnapshotUndoStack<nlohmann::json> m_undoStack;  // U1：统一快照撤销栈
    bool m_loadingSnap{false};      // 装载/撤销回放期间抑制快照记录
    bool m_editLocked{false};       // 在线监视/调试态只读（见 SetEditLocked）
    bool m_subchartMode{false};     // 宏步子图独立窗口模式
    int m_envListenerId{-1};        // EditorSettings 监听器（析构时注销）
    QString m_macroPrefix;          // 若本窗口是宏步子图在线监视，记录累计前缀（如 "_m0"）
    QPointer<SfcEditor> m_liveSubEditor;   // 当前打开的在线宏步子图监视编辑器
    QString m_liveSubSuffix;               // 其对应的宏步前缀后缀（如 "_m0"）
    QString m_lastLivePou;
    std::map<std::string, long long> m_lastLiveValues;
    bool m_lastOnlineActive{false};
};
