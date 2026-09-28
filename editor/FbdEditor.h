#pragma once
// FBD 图形编辑器：QGraphicsView 画布 + 功能块/变量/常量/输出图元 + 引脚连线。
// 数据模型为 ieccore::FbdGraph（UI 与实现分离：编辑器只编辑/序列化模型，
// 编译由 ieccore::FbdCompiler 在非 UI 侧完成）。
// 交互：工具栏或组合框插入节点；从输出引脚拖到输入引脚建立连线；
// 节点可拖动（坐标写回模型）；Del 删除选中；双击编辑属性。
#include <QWidget>
#include <QGraphicsScene>
#include <QGraphicsObject>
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

// ---- 节点图元基类 ----
class FbdBaseItem : public QGraphicsObject
{
    Q_OBJECT
public:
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
    QRectF boundingRect() const override { return QRectF(0, 0, 96, 28); }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    QPointF PinPos(bool output, int) const override;
    int PinCount(bool output) const override { return output ? 1 : 0; }
    bool EditProperties(QWidget* parent) override;
private:
    QString m_name;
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
    QRectF boundingRect() const override { return QRectF(0, 0, 96, 28); }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override;
    QPointF PinPos(bool output, int) const override;
    int PinCount(bool output) const override { return !output ? 1 : 0; }
    bool EditProperties(QWidget* parent) override;
private:
    QString m_name;
};

// ---- 连线 ----
class FbdEdgeItem : public QGraphicsPathItem
{
public:
    FbdEdgeItem(const FbdEdge& e) : m_edge(e) {}
    const FbdEdge& edge() const { return m_edge; }
    void UpdatePath(FbdScene* scene);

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

signals:
    void graphChanged();

protected:
    void mousePressEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseMoveEvent(QGraphicsSceneMouseEvent* event) override;
    void mouseReleaseEvent(QGraphicsSceneMouseEvent* event) override;
    // 双击图元 = 编辑属性（此前无入口，"双击节点编辑属性"的提示是空承诺）
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;
    void drawBackground(QPainter* painter, const QRectF& rect) override;

private:
    void addEdgeItem(const FbdEdge& e);
    void updateEdgePaths();
    void emitChanged() { emit graphChanged(); }

    QList<FbdBaseItem*> m_items;
    QList<FbdEdgeItem*> m_edges;

    // 连线拖拽状态
    FbdBaseItem* m_dragItem{nullptr};
    int m_dragPin{-1};
    bool m_dragOut{false};
    QGraphicsPathItem* m_dragLine{nullptr};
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

signals:
    void contentChanged();

protected:
    // 主题切换（ApplicationPaletteChange）：画布底色/网格按新主题重绘
    void changeEvent(QEvent* ev) override;
    bool eventFilter(QObject* watched, QEvent* event) override;   // 画布 Del 键

private:
    void RecordSnapshot();
    void ApplySnapshot(const nlohmann::json& snap);
    nlohmann::json Snapshot() const;

    FbdScene* m_scene{nullptr};
    QComboBox* m_insert{nullptr};
    QList<nlohmann::json> m_undo;
    QList<nlohmann::json> m_redo;
    nlohmann::json m_currentSnap;   // 最近一次已入栈的状态
    bool m_loadingSnap{false};      // 装载/撤销回放期间抑制快照记录
};
