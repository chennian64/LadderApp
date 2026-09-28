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
#include <QStringList>
#include <nlohmann/json.hpp>

#include "ladderapp/iec/SfcModel.hpp"

using ladderapp::SfcAction;
using ladderapp::SfcChart;
using ladderapp::SfcStep;
using ladderapp::SfcTransition;

class SfcScene;

class SfcStepItem : public QGraphicsObject
{
    Q_OBJECT
public:
    SfcStepItem(SfcScene* scene, const SfcStep& s);

    QString id() const { return m_id; }
    QString stepName() const { return m_name; }
    bool isInitial() const { return m_initial; }
    const std::vector<std::pair<std::string, std::string>>& actions() const
    {
        return m_actions;
    }

    void setName(const QString& n);
    void setInitial(bool on);
    void setActions(const std::vector<std::pair<std::string, std::string>>& a);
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
    std::vector<std::pair<std::string, std::string>> m_actions;
};

class SfcTransitionItem : public QGraphicsObject
{
    Q_OBJECT
public:
    SfcTransitionItem(SfcScene* scene, const SfcTransition& t, QPointF pos);

    QString id() const { return m_id; }
    QStringList fromIds() const { return m_from; }
    QStringList toIds() const { return m_to; }
    QString condition() const { return m_condition; }
    void setCondition(const QString& c);
    // 并行分支：多源（汇合）/ 多目标（分叉）
    void SetEndpoints(const QStringList& froms, const QStringList& tos);

    void SyncFromChart(const SfcTransition& t);

    QRectF boundingRect() const override;
    void paint(QPainter* painter, const QStyleOptionGraphicsItem* option,
               QWidget* widget) override;

protected:
    QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;
    void mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event) override;

private:
    SfcScene* m_scene{nullptr};
    QString m_id, m_condition;
    QStringList m_from, m_to;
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
    void EditStepDialog(SfcStepItem* item);            // 供步图元双击调用
    void EditTransitionDialog(SfcTransitionItem* item); // 供转换图元双击调用

    std::vector<SfcAction> m_actions;   // 动作定义（名称 + ST 体）
    QList<SfcStepItem*> m_steps;
    QList<SfcTransitionItem*> m_transitions;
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

signals:
    void contentChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;  // 视图 Del 键
    void changeEvent(QEvent* event) override;                    // 主题切换重绘画布

private:
    void RecordSnapshot();
    void ApplySnapshot(const nlohmann::json& snap);
    nlohmann::json Snapshot() const;

    SfcScene* m_scene{nullptr};
    QList<nlohmann::json> m_undo;
    QList<nlohmann::json> m_redo;
    nlohmann::json m_currentSnap;   // 最近一次已入栈的状态
    bool m_loadingSnap{false};      // 装载/撤销回放期间抑制快照记录
};
