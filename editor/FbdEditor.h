#pragma once
// FBD 图形编辑器：QGraphicsView 画布 + 功能块/变量/常量/输出图元 + 引脚连线。
// 数据模型为 ieccore::FbdGraph（UI 与实现分离：编辑器只编辑/序列化模型，
// 编译由 ieccore::FbdCompiler 在非 UI 侧完成）。
// 交互：工具栏或组合框插入节点；从输出引脚拖到输入引脚建立连线；
// 节点可拖动（坐标写回模型）；Del 删除选中；双击编辑属性。
#include <QWidget>
#include <QGraphicsScene>
#include <QGraphicsObject>
#include <QGraphicsView>
#include <QImage>
#include <QGuiApplication>
#include <QPalette>
#include <QSet>
#include <nlohmann/json.hpp>

#include "ladderapp/iec/FbdModel.hpp"

using ladderapp::FbdEdge;
using ladderapp::FbdGraph;
using ladderapp::FbdNode;
using ladderapp::FbdBlockInfo;
using ladderapp::FbdBlockLibrary;
using ladderapp::FbdFindBlock;
using ladderapp::FbdInputPins;
using ladderapp::FbdOutputPins;

class QComboBox;
class QGraphicsPathItem;
class FbdScene;

// 未声明变量的红色（深色主题下用亮红，亮色主题下用暗红）
inline QColor UndeclaredColor()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128
               ? QColor(0xff, 0x6b, 0x6b)
               : QColor(0xc0, 0x20, 0x20);
}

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
    // 命中检测（引脚 8px 半径）；返回 pin 序号，未命中 -1
    int HitPin(const QPointF& scenePos, bool* output) const;

    // 属性对话框（双击）。返回 true 表示有修改。
    virtual bool EditProperties(QWidget* parent) = 0;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

    FbdScene* m_scene{nullptr};
    QString m_id;
};

class FbdBlockItem;  // 前置声明（FbdScene::RenameInstance）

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
    bool EditProperties(QWidget* parent) override;

private:
    QString m_type, m_label;
    int m_in{2}, m_out{1};
    qreal m_w{120};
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
    void setName(const QString& n) { m_name = n; update(); }
    void setUndeclared(bool on) { m_undeclared = on; update(); }
    QRectF boundingRect() const override { return QRectF(0, 0, 96, 28); }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    QPointF PinPos(bool output, int) const override;
    int PinCount(bool output) const override { return output ? 1 : 0; }
    bool EditProperties(QWidget* parent) override;
private:
    QString m_name;
    bool m_undeclared{false};
};

class FbdConstItem : public FbdBaseItem
{
    Q_OBJECT
public:
    FbdConstItem(FbdScene* scene, const FbdNode& n) : FbdBaseItem(scene, QString::fromStdString(n.id))
    {
        m_value = n.value;
        setPos(n.x, n.y);
    }
    QString kind() const override { return QStringLiteral("const"); }
    long long value() const { return m_value; }
    void setValue(long long v) { m_value = v; update(); }
    QRectF boundingRect() const override { return QRectF(0, 0, 64, 28); }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    QPointF PinPos(bool output, int) const override;
    int PinCount(bool output) const override { return output ? 1 : 0; }
    bool EditProperties(QWidget* parent) override;
private:
    long long m_value{0};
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
    void setName(const QString& n) { m_name = n; update(); }
    void setUndeclared(bool on) { m_undeclared = on; update(); }
    QRectF boundingRect() const override { return QRectF(0, 0, 96, 28); }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    QPointF PinPos(bool output, int) const override;
    int PinCount(bool output) const override { return !output ? 1 : 0; }
    bool EditProperties(QWidget* parent) override;
private:
    QString m_name;
    bool m_undeclared{false};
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

    // 连线要"点得中、删得掉"：细线本身只有 1.6px，命中区按 9px 描边算；
    // 选中时画橙色粗线高亮（CODESYS 式），所以包围盒要留出余量。
    QPainterPath shape() const override;
    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

private:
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

    // 视图中心插入
    void InsertAt(const QPointF& scenePos, const QString& what);  // 块类型 / var / const / out
    void DeleteSelected();
    // 状态块实例重命名（含唯一性检查）
    void RenameInstance(FbdBlockItem* item, const QString& label);

    FbdBaseItem* itemById(const QString& id) const;
    void RebuildEdges() { updateEdgePaths(); }
    // 主题/DPI 变化：作废网格瓦片与所有图元的离屏缓存（下次绘制重建）
    void InvalidateItemCaches();
    // 未声明变量名单（小写）-> 给 var/out 图元打标，画红色波浪下划线
    void setUndeclaredNames(const QSet<QString>& lowerNames);

signals:
    void graphChanged();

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
    void updateEdgePaths();
    void emitChanged() { emit graphChanged(); }

    QImage m_gridTile;                  // 网格瓦片（平铺成背景，见 drawBackground）
    qreal  m_gridTileDpr{0};
    qreal  GridDpr() const;             // 瓦片用的像素比（跟随视图）

    QList<FbdBaseItem*> m_items;
    QList<FbdEdgeItem*> m_edges;
    QSet<QString> m_undeclared;   // 未声明变量名（小写）

    // 连线拖拽状态
    FbdBaseItem* m_dragItem{nullptr};
    int m_dragPin{-1};
    bool m_dragOut{false};
    QGraphicsPathItem* m_dragLine{nullptr};
    // 正在被"拖着端点走"的既有连线（CODESYS 式：抓输入引脚上的端点拖开）。
    // 拖到别的输入引脚＝改接，拖到空白松手＝断开；只是点一下没拖动就原样放回。
    FbdEdgeItem* m_dragEdge{nullptr};
};

// ---- 编辑器部件 ----
class FbdEditor : public QWidget
{
    Q_OBJECT
public:
    explicit FbdEditor(QWidget* parent = nullptr);

    void LoadFrom(const ladderapp::FbdGraph& g);
    ladderapp::FbdGraph Graph() const;

    // 视图中心插入节点（块类型 / var / const / out）—— 工具箱调用入口
    void InsertAtViewCenter(const QString& what);

    // 撤销/重做（快照式：内容每次变化压栈，最多 50 步）
    void Undo();
    void Redo();
    bool CanUndo() const { return !m_undo.isEmpty(); }
    bool CanRedo() const { return !m_redo.isEmpty(); }
    void DeleteSelected();   // 主窗口"编辑→删除"与 Del 键共用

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

signals:
    void contentChanged();
    void zoomChanged(double zoom);

protected:
    // 主题切换（ApplicationPaletteChange）：画布底色/网格按新主题重绘
    void changeEvent(QEvent* ev) override;
    bool eventFilter(QObject* watched, QEvent* event) override;   // 画布 Del 键

private:
    void RecordSnapshot();
    void ApplySnapshot(const nlohmann::json& snap);
    nlohmann::json Snapshot() const;

    FbdScene* m_scene{nullptr};
    QGraphicsView* m_view{nullptr};
    double m_zoom{1.0};
    QComboBox* m_insert{nullptr};
    QList<nlohmann::json> m_undo;
    QList<nlohmann::json> m_redo;
    nlohmann::json m_currentSnap;   // 最近一次已入栈的状态
    bool m_loadingSnap{false};      // 装载/撤销回放期间抑制快照记录
};
