#pragma once
// SFC 顺序功能图编辑器：步（含动作块）+ 转换（条件）+ 连线。
// 数据模型为 ieccore::SfcChart（UI 与实现分离：编辑器只编辑/序列化模型，
// 编译由 ieccore::SfcCompiler 完成；转换条件是 ST 表达式，动作体是 ST 或 IL
// 语句序列，可以是共享的动作定义、也可以写在步旁的内联体）。
// 交互：添加步（选中步下方自动带转换）/ 连接到… / 动作定义 / 删除；
// 双击步编辑（名称/初始步/终止步/动作块含内联体），双击转换编辑条件与端点。
#include <QWidget>
#include <QGraphicsScene>
#include <QGraphicsObject>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QGuiApplication>
#include <QPalette>
#include <functional>
#include <nlohmann/json.hpp>

#include "ladderapp/iec/SfcModel.hpp"

#include "EditorSettings.h"   // SfcUndeclaredColor 走"未声明变量"角色配色

using ladderapp::SfcAction;
using ladderapp::SfcActionAssoc;
using ladderapp::SfcChart;
using ladderapp::SfcStep;
using ladderapp::SfcTransition;

class SfcScene;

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
    const std::vector<SfcActionAssoc>& actions() const { return m_actions; }

    // 步本体 + 动作块的高度（不含选中态虚线框的外扩）—— 摆位/间距用它，
    // 不能用 boundingRect().height()（那个含外扩边距，会把步间距越摆越开）
    qreal ItemHeight() const;

    void setName(const QString& n);
    void setInitial(bool on);
    void setFinal(bool on);
    void setActions(const std::vector<SfcActionAssoc>& a);
    void setSubchart(const SfcChart& c);
    void setTimeout(const QString& t, const QString& f);
    void SyncFromChart(const SfcStep& s);
    // 在线监视：该步当前激活（画布点亮）
    void setLive(bool on) { m_live = on; update(); }
    bool isLive() const { return m_live; }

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
    // 这次按下到底挪没挪（挪了才发 chartChanged：单击选中不该把文件标脏）
    bool m_dragMoved{false};
    std::vector<SfcActionAssoc> m_actions;
    QString m_timeout, m_timeoutFlag;   // 步超时（编译期校验成对给出）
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
    int priority() const { return m_priority; }   // 0 = 未指定（按图形顺序）
    void setCondition(const QString& c);
    void setPriority(int p);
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

    void SyncFromChart(const SfcTransition& t);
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
    QStringList m_from, m_to;
    int m_priority{0};
    bool m_undeclared{false};
    bool m_jump{false};        // 跳转图元（见 isJump()，纯视图标记）
    bool m_live{false};        // 在线：条件当前为真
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

    void AddStepBelow(SfcStepItem* above);          // above 可空（放视图中心）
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
    // 用户选"回去改名"则不关窗。签名：(文本, 父窗口) -> true 放行 / false 拦住。
    // 文本可以是单个名字，也可以是一段 ST 表达式（宿主按标识符扫描拆分）。
    using NameGate = std::function<bool(const QString& text, QWidget* parent)>;
    void setNameGate(NameGate gate) { m_nameGate = std::move(gate); }
    // 空闸门 = 不校验（独立跑画布/单测时）。步名在这里统一挖掉，两个调用点
    // （转换条件 / 动作体）就不必各写一遍
    bool gateNames(const QString& text, QWidget* parent) const
    { return !m_nameGate || m_nameGate(maskStepNames(text), parent); }

    // ---- 运行期监视：在线时把当前激活的步点亮 ----
    // 步名集合按**步名**（不是 id），大小写不敏感；传空集合 = 取消高亮
    void setLiveSteps(const QSet<QString>& lowerStepNames);
    // 在线：转换条件当前为真的**转换 id** 集合；传空集合 = 全部取消
    void setLiveTransitions(const QSet<QString>& ids);

    // F7 诊断双击定位：按步 id / 步名 / 转换 id 选中并滚到视野中央
    void HighlightElement(const QString& elementId);

    // 只读查询：按步 id 找步图元（JumpTargetName 等自由助手也要用）
    SfcStepItem* stepById(const QString& id) const;

signals:
    void chartChanged();      // 内容变化（编辑/拖动结束）：压撤销快照 + 刷脏标记
    void geometryChanged();   // 纯几何刷新（拖动中的逐像素）：只重画连线，不压快照

protected:
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private:
    friend class SfcStepItem;
    friend class SfcTransitionItem;
    QPointF MidpointOf(const SfcTransition& t) const;  // 转换初始位置（端点均值）
    void addLink(const QString& transId);              // 转换下挂一条连线
    void updateLinks();
    void rebuildBuses();     // 全量重建选择/并行汇流排（由 updateLinks 调用）
    void updateSceneRect();   // 场景矩形跟着内容走（否则新画的图在滚动区外）

    QImage m_gridTile;                  // 网格瓦片（平铺成背景，见 drawBackground）
    qreal  m_gridTileDpr{0};
    qreal  GridDpr() const;             // 瓦片的"设备像素/场景单位"（含缩放）
    std::vector<SfcAction> m_actions;   // 动作定义（名称 + 体，体语言见 SfcAction）
    QList<SfcStepItem*> m_steps;
    QList<SfcTransitionItem*> m_transitions;
    QSet<QString> m_undeclared;         // 未声明变量名（小写）
    QStringList m_ancestorSteps;        // 祖先步名（子图窗口灌入；见 setAncestorStepNames）
    QSet<QString> m_live;               // 在线激活的步（小写步名）
    BodyScanner m_bodyScan;             // 动作体未声明扫描器（可空 = 不标）
    NameGate m_nameGate;                // 属性提交的校验闸门（宿主注入；空 = 不校验）
    bool m_updatingLinks{false};        // updateLinks 重入保护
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

    // 在线监视/调试态：整张 SFC 图转只读（宿主在 applyMonitorStateToTabs 里下发）。
    // 点亮激活步、缩放、取值都不受影响。
    void SetEditLocked(bool on);
    bool EditLocked() const { return m_editLocked; }

    // 撤销/重做（快照式：内容每次变化压栈，最多 50 步）
    void Undo();
    void Redo();
    bool CanUndo() const { return !m_undo.isEmpty(); }
    bool CanRedo() const { return !m_redo.isEmpty(); }
    void DeleteSelected();   // 主窗口"编辑→删除"与 Del 键共用
    // 主窗口工具栏入口（与页内小工具条同一批命令）
    void AddStep();          // 在选中步下方（无选中则视图中心）加一步
    void ConnectSelected();  // 把选中步连接到目标步
    void EditStepActions();  // 选中步的动作定义对话框
    void AutoLayout();       // 转换吸附到步中心线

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
    // 祖先步名（编辑宏步子图的独立窗口用）：子图文本可合法引用祖先步名，
    // 灌进场景，过滤/挖空名单把它算进来 —— 详情见 SfcScene::setAncestorStepNames
    void SetAncestorStepNames(const QStringList& names);
    void SetBodyScanner(SfcScene::BodyScanner scan);
    // 属性提交（转换条件/动作名/动作体）的校验闸门，转交给场景（见 SfcScene::setNameGate）
    void SetNameGate(SfcScene::NameGate gate);

    // ---- 在线监视：当前激活步点亮（主窗口 monitorVars 下发）----
    // names = 激活步的步名（小写）；空集合 = 取消（停机/断开）
    void SetLiveSteps(const QSet<QString>& lowerStepNames);
    // 在线：条件为真的转换 id 集合（空集合 = 全部取消）
    void SetLiveTransitions(const QSet<QString>& ids);

    // F7 诊断定位：按元素 id（步 id/步名、转换 id）选中并滚到视野中央
    void HighlightElement(const QString& elementId);

signals:
    void contentChanged();
    void zoomChanged(double zoom);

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
    QList<nlohmann::json> m_undo;
    QList<nlohmann::json> m_redo;
    nlohmann::json m_currentSnap;   // 最近一次已入栈的状态
    bool m_loadingSnap{false};      // 装载/撤销回放期间抑制快照记录
    bool m_editLocked{false};       // 在线监视/调试态只读（见 SetEditLocked）
    int m_envListenerId{-1};        // EditorSettings 监听器（析构时注销）
};
