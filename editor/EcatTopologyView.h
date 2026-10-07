#pragma once
// EtherCAT 网络拓扑画布（CODESYS「网络组态」视图的对应物）：主站在左，从站沿总线
// 一字排开挂在总线下方。它承担三件事：
//   1) 看得见 —— 链路上有哪几台从站、什么型号、站号几，以及每台被哪些轴/IO 位引用；
//   2) 拉得进来 —— 从右侧设备目录拖一个型号到落点，就在那个位置插入一台从站；
//   3) 动得了 —— 画布内拖动从站可重排链路（站号 = 链路位置，重排后自动重编）。
//
// 视图只维护"正在编辑的从站清单"，落库（工程文档 / 工程树）由宿主页面统一做：
// 它发 structureChanged 让宿主标脏并刷新，自己不改文档。
#include <QEvent>
#include <QGraphicsView>
#include <QtGlobal>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

struct EcCatalogDevice;   // DeviceCatalog.h（只前向声明，避免头文件互相包含）

class EcatTopologyView : public QGraphicsView
{
    Q_OBJECT
public:
    explicit EcatTopologyView(QWidget* parent = nullptr);

    // 全量重设（打开页签 / 文档被外部改过）
    void SetModel(const std::vector<ladderapp::EsiDeviceRef>& slaves, int cycleUs,
                  const std::vector<ladderapp::AxisConfig>& axes,
                  const std::vector<ladderapp::IoBitConfig>& bits);
    // 只换引用（轴表 / IO 位表改了但链路没动）：重画徽标即可
    void SetReferences(const std::vector<ladderapp::AxisConfig>& axes,
                       const std::vector<ladderapp::IoBitConfig>& bits);
    void SetCycleUs(int cycleUs);

    const std::vector<ladderapp::EsiDeviceRef>& Slaves() const { return m_slaves; }
    int CurrentIndex() const { return m_cur; }
    void SetCurrentIndex(int index);
    // 第 index 台从站在场景里的矩形（越界给空矩形）。选中/定位/自检都用它，
    // 避免"布局常量"在几处各写一遍。
    QRectF SlaveBoxRect(int index) const;

    // 从设备目录插入一台（index < 0 或越界 = 追加到末尾），返回新下标
    int InsertDevice(const EcCatalogDevice& dev, int index);
    bool RemoveCurrent();
    bool MoveCurrent(int delta);     // <-1 左移 / +1 右移>
    void Renumber();                 // 站号 = 位置 + 1（落库前宿主也会调一次）
    // 改某一台的字段（型号 / 设备名 / 类别）：不动链路顺序，有变化才返回 true
    bool UpdateSlave(int index, const ladderapp::EsiDeviceRef& slave);

    // 本从站被哪些轴 / IO 位引用（页面的"从站参数"面板与徽标同口径）
    QStringList AxisRefsOf(int index) const;
    int BitCountOf(int index) const;

    void ZoomBy(qreal factor);
    void ResetZoom();
    qreal Zoom() const { return m_zoom; }

    // 拖放载荷里的"画布内重排"标记（与设备目录的载荷区分开）
    static QString MoveMimeType();

signals:
    void selectionChanged(int index);
    void structureChanged();         // 增 / 删 / 重排（宿主据此标脏 + 刷新设备树）
    void zoomChanged(qreal zoom);    // 工具栏的百分数显示（Ctrl+滚轮与按钮共用）
    void paramsRequested(int index); // 双击 / 右键"从站参数…"
    void axisRequested(int index);   // 右键"添加为轴"
    void bitsRequested(int index);   // 右键"生成 IO 位"

protected:
    bool event(QEvent* e) override;   // 主题切换 -> 背景位图作废（CacheBackground）
    void drawBackground(QPainter* p, const QRectF& rect) override;
    void drawForeground(QPainter* p, const QRectF& rect) override;
    void dragEnterEvent(QDragEnterEvent* e) override;
    void dragMoveEvent(QDragMoveEvent* e) override;
    void dragLeaveEvent(QDragLeaveEvent* e) override;
    void dropEvent(QDropEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void mouseDoubleClickEvent(QMouseEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    void rebuild();                        // 重建图元与场景矩形
    int DropIndexAt(const QPointF& scenePos) const;   // 落点 -> 插入位置
    void StartInternalDrag(int index, const QPoint& viewportPos);

    std::vector<ladderapp::EsiDeviceRef> m_slaves;
    std::vector<ladderapp::AxisConfig> m_axes;
    std::vector<ladderapp::IoBitConfig> m_bits;
    int m_cycleUs = 1000;
    int m_cur = -1;
    int m_dropIndex = -1;        // 落点指示线（-1 = 不画）
    int m_pressIdx = -1;         // 按下时命中的从站（拖动重排用）
    QPoint m_pressPos;
    qreal m_zoom = 1.0;
};
