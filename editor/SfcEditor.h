#pragma once
// SFC 顺序功能图编辑器：步（含动作块）+ 转换（条件）+ 连线。
// 数据模型为 ieccore::SfcChart（UI 与实现分离：编辑器只编辑/序列化模型，
// 编译由 ieccore::SfcCompiler 完成；转换条件/动作体均为 ST 片段）。
// 交互：添加步（选中步下方自动带转换）/ 连接到… / 动作定义 / 删除；
// 双击步编辑（名称/初始步/动作块），双击转换编辑条件。
#include <QWidget>
#include <QGraphicsScene>
#include <QGraphicsObject>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QGuiApplication>
#include <QPalette>
#include <nlohmann/json.hpp>

#include "ladderapp/iec/SfcModel.hpp"

using ladderapp::SfcAction;
using ladderapp::SfcActionAssoc;
using ladderapp::SfcChart;
using ladderapp::SfcStep;
using ladderapp::SfcTransition;

class SfcScene;

// 未声明变量的红色（深色主题下用亮红，亮色主题下用暗红），与 ST/IL/FBD/LD 同色
inline QColor SfcUndeclaredColor()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128
               ? QColor(0xff, 0x6b, 0x6b)
               : QColor(0xc0, 0x20, 0x20);
}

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
    const std::vector<SfcActionAssoc>& actions() const { return m_actions; }

    void setName(const QString& n);
    void setInitial(bool on);
    void setActions(const std::vector<SfcActionAssoc>& a);
    void SyncFromChart(const SfcStep& s);

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

    QPointF BottomPoint() const;   // 底边中点（场景坐标）
    QPointF TopPoint() const;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;

private:
    SfcScene* m_scene{nullptr};
    QString m_id, m_name;
    bool m_initial{false};
    std::vector<SfcActionAssoc> m_actions;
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

    void SyncFromChart(const SfcTransition& t);
    // 条件文本里引用了未声明变量 -> 文本底下画红色波浪线
    void setUndeclared(bool on) { m_undeclared = on; update(); }

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;

private:
    void UpdateToolTip();   // 转换的判定顺序提示（同源互斥规则）
    SfcScene* m_scene{nullptr};
    QString m_id, m_condition;
    QStringList m_from, m_to;
    int m_priority{0};
    bool m_undeclared{false};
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
    void EditActionsDialog();                       // 动作定义表
    void Relayout();
    SfcStepItem* SelectedStep() const;              // 当前选中步（工具栏用）
    // 主题/DPI 变化：作废网格瓦片与所有图元的离屏缓存（下次绘制重建）
    void InvalidateItemCaches();
    void EditStepDialog(SfcStepItem* item);         // 步编辑对话框（双击 / --shot 截图）
    void EditTransitionDialog(SfcTransitionItem* item);  // 转换编辑对话框（双击 / --shot）
    // 未声明变量名单（小写）-> 转换条件画红色波浪下划线
    void setUndeclaredNames(const QSet<QString>& lowerNames);

signals:
    void chartChanged();

protected:
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private:
    friend class SfcStepItem;
    friend class SfcTransitionItem;
    SfcStepItem* stepById(const QString& id) const;
    QPointF MidpointOf(const SfcTransition& t) const;  // 转换初始位置（端点均值）
    void addLink(const QString& transId);              // 转换下挂一条连线
    void updateLinks();

    QImage m_gridTile;                  // 网格瓦片（平铺成背景，见 drawBackground）
    qreal  m_gridTileDpr{0};
    qreal  GridDpr() const;             // 瓦片用的像素比（跟随视图）
    std::vector<SfcAction> m_actions;   // 动作定义（名称 + ST 体）
    QList<SfcStepItem*> m_steps;
    QList<SfcTransitionItem*> m_transitions;
    QSet<QString> m_undeclared;         // 未声明变量名（小写）
    // 连线按转换分组（并行分支一个转换多条线；data(1)=转换 id）
    QMap<QString, QList<QGraphicsPathItem*>> m_links;
};

class SfcEditor : public QWidget
{
    Q_OBJECT
public:
    explicit SfcEditor(QWidget* parent = nullptr);

    void LoadFrom(const ladderapp::SfcChart& c);
    ladderapp::SfcChart Chart() const;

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
    // 转换条件是 ST 表达式、动作体是 ST 语句序列，其中的未声明变量在这两处
    // 文本底下画波浪线
    void SetUndeclaredNames(const QStringList& names);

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

    SfcScene* m_scene{nullptr};
    QGraphicsView* m_view{nullptr};
    double m_zoom{1.0};
    QList<nlohmann::json> m_undo;
    QList<nlohmann::json> m_redo;
    nlohmann::json m_currentSnap;   // 最近一次已入栈的状态
    bool m_loadingSnap{false};      // 装载/撤销回放期间抑制快照记录
};
