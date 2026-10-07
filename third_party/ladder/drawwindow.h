#ifndef DRAWWINDOW_H
#define DRAWWINDOW_H
#include "ldmicro.h"
#include "maincontrols.h"
#include <QImage>
#include <QMenu>
#include <QPair>
#include <QTimer>
#include <QtMath>
#include <QPixmap>
#include <QRect>
#include <QRectF>
#include <QRegion>
#include <QSet>
#include <QString>
#include <vector>
#include <utility>
class QLineEdit;
// LD_EXPORT：编辑器（ladderEditor）在 --shot 里 qobject_cast 到 DrawWidget 驱动
// 网络表头的原地编辑，需要它的 metaObject/成员符号可见
class LD_EXPORT DrawWidget : public QWidget
{
    Q_OBJECT
private:
    int ColsAvailable{0};
    BOOL SelectionActive{false};
    BOOL ThisHighlighted{false};
    MainControl* _control{nullptr};
    // 本帧选中元件的像素外接框，以及上一次已经滚进视口的那个框
    QRect SelectedPxRect;
    QRect LastScrolledRect;
    int SelectedGxAfterNextPaint{-1};
    int SelectedGyAfterNextPaint{-1};
    BOOL ScrollSelectedIntoViewAfterNextPaint{false};
    FontPtr FixedWidthFont{nullptr};
    FontPtr FixedWidthFontBold{nullptr};
    ColorPtr   BusRightBus{nullptr};
    ColorPtr   BusLeftBrush{nullptr};
    ColorPtr   BusBrush{nullptr};
    ColorPtr   BgBrush{nullptr};
    ColorPtr   SimBgBrush{nullptr};
    SyntaxHighlightingColours HighlightColours;
    int SimulateTimer{0};
    // ---- 视口裁剪 + 多缓冲渲染（大程序整幅重绘导致 GUI 卡顿）----
    // 绘制原语按 m_cullRect 提前返回：只画"视口 + 余量"以内的图元；显示矩阵、
    // 走线/芯片/表头登记表仍然整幅维护，交互语义与原来完全一致。
    QRect   m_cullRect;             // 本帧允许落笔的像素区（widget 坐标）
    bool    m_cullActive{false};    // m_cullRect 是否生效
    // 离屏后备缓冲（内容位图，不含易变覆盖层）。用 QImage 而不是 QPixmap：
    // 保证是纯 CPU 光栅目标（QPixmap 在 Windows 上可能落到 GPU 后端，绘制更慢）
    QImage  m_backBuf;
    QRect   m_bufRect;              // 缓冲覆盖的像素区（widget 坐标）
    QRegion m_bufValid;             // 缓冲内已绘制且仍然有效的区域
    quint64 m_contentVersion{1};    // 内容版本：编辑/仿真刷新一次 +1
    quint64 m_bufVersion{0};        // 缓冲内容对应的版本
    bool    m_matrixValid{false};   // 显示矩阵是否已按当前内容整幅重建
    // 缓冲余量：滚动/悬停落在余量内时无需重绘，直接位块搬移
    static constexpr int kBufMarginX = 192;
    static constexpr int kBufMarginY = 640;
    static constexpr int kBufMaxPixels = 10*1024*1024;   // 内容像素上限
    // 缓冲**设备**像素上限（缩放/高 DPI 下内容像素小、设备像素可能很大）
    static constexpr qint64 kBufMaxDevicePixels = 16ll*1024*1024;   // ≈64MB
    bool BufFits(const QRect &contentRect) const {
        const qreal k = m_zoom * devicePixelRatioF();
        return (qint64)contentRect.width() * contentRect.height() <= (qint64)kBufMaxPixels
            && (qint64)qCeil(contentRect.width() * k)
                   * qCeil(contentRect.height() * k) <= kBufMaxDevicePixels;
    }
    // 可见视口矩形（widget 坐标，取不到时退化为整幅）
    QRect VisibleViewportRect() const;
    // 内容指纹：update()/repaint() 之外直接改模型时也能发现"内容变了"
    quint64 ContentFingerprint() const;
    // 一趟绘制：只画 cull 范围内的图元；fullWalk=真时整幅重建显示矩阵与登记表
    void  RenderLadder(PainterPtr Hcr, const QRect &cull, bool fullWalk);
    // 易变覆盖层（走线选中高亮、拉线预览）：不进缓冲，逐帧画在内容之上
    void  PresentOverlays(PainterPtr Hcr, const QRect &clip);
    bool  EnsureBackBuffer(const QRect &want);
public:
    // 内容变化统一入口：编辑/仿真刷新都经 update()/repaint()，这里递增版本，
    // 版本一变离屏缓冲整体作废（渲染结果不再可信）
    void MarkContentDirty();
    // 编辑器（ladderEditor）的"选项→编辑器"页可配置梯形图配色：这是当前应用
    // 的方案（深浅主题各自一套），**新建** DrawWidget 在 InitForDrawing 里取它
    // 作为初值；不设置则用本库内置的两套方案（独立使用时的兜底）。
    static void SetDefaultSyntaxColours(const SyntaxHighlightingColours &c);
    // **已存在**的画布热更新配色：拷贝方案 + 重建缓存画刷 + 作废离屏缓冲。
    // 编辑器在设置变更/主题切换时对 findChildren<DrawWidget*>() 逐个调用。
    void ApplyHighlightColours(const SyntaxHighlightingColours &c);
    // 裁剪判定：落在本帧落笔范围之外 → 直接跳过绘制（登记矩阵不受影响）
    bool CullHitPx(const QRectF &px) const {
        return !m_cullActive || m_cullRect.intersects(px.toAlignedRect());
    }
    // 字符栅格矩形（cx/cy 为字符单位，wCells/hCells 为字符数）的裁剪判定
    bool CullHitCells(qreal cx, qreal cy, qreal wCells = 1, qreal hCells = POS_HEIGHT) const {
        return CullHitPx(QRectF(cx*FONT_WIDTH + X_PADDING, cy*FONT_HEIGHT + Y_PADDING,
                                wCells*FONT_WIDTH, hCells*FONT_HEIGHT));
    }
    // 离屏整幅抓图（--shot/缩略图）：Qt 会把整个 widget 作为重绘区域传下来，
    // 走"直画"分支，裁剪范围就是整幅，不受视口限制。
    bool m_bufEnabled{true};        // 缓冲开关（排障：环境变量 LD_NO_BUF 关闭）
    bool m_cullEnabled{true};       // 视口裁剪开关（排障：LD_NO_CULL 关闭＝旧行为）
    // ---- 未声明变量标注（编辑器侧灌入，红色波浪下划线）----
    // 操作数（触点/线圈/定时器…）的名字若不在当前 POU 的变量表里，就在画布上
    // 画红色波浪线。键一律小写（IEC 标识符比较不区分大小写）。
    void SetUndeclaredNames(const QSet<QString>& lowerNames);
    bool IsUndeclaredName(const char* name) const;
    // ---- 视图缩放 ----
    // 两套坐标：内容坐标（绘制原语用的 px，与缩放无关，等于 100% 时的像素）
    // 与视口像素（widget 坐标，内容坐标 × m_zoom）。缓冲区/裁剪都按内容坐标
    // 计算，只在贴图与鼠标事件两端换算。
    double m_zoom{1.0};
    bool   m_forceResize{false};    // 缩放刚变过：强制把尺寸改成内容尺寸×缩放
    QSize  ZoomedSize(const QSize &contentSize) const {
        if(qFuzzyCompare(m_zoom, 1.0)) return contentSize;
        return QSize(qRound(contentSize.width() * m_zoom),
                     qRound(contentSize.height() * m_zoom));
    }
    DrawWidget(MainControl* control,QWidget* parent=nullptr):
         QWidget(parent),_control(control)
    {
        // 工具箱 → 画布拖放插入的接收端（见 dropEvent）
        setAcceptDrops(true);
        // 排障用：LD_NO_BUF=1 关掉离屏缓冲（保留视口裁剪），便于对比；
        // LD_NO_CULL=1 连裁剪一起关掉＝改前的整幅重绘行为
        if(qEnvironmentVariableIsSet("LD_NO_BUF")) m_bufEnabled = false;
        if(qEnvironmentVariableIsSet("LD_NO_CULL")) {
            m_cullEnabled = false;
            m_bufEnabled = false;
        }
    }
    ~DrawWidget();
    // ---- 视图缩放（25% ~ 400%）----
    static constexpr double kZoomMin = 0.25;
    static constexpr double kZoomMax = 4.0;
    void   SetZoom(double z);                    // 夹到 [kZoomMin,kZoomMax]，1.0=100%
    double Zoom() const { return m_zoom; }
    QPoint ToContent(const QPoint &viewportPx) const;   // 视口像素 → 内容坐标
    // 视口像素矩形 → 覆盖它的内容坐标矩形（外扩取整，保证不漏画边缘像素）
    QRect  ToContent(const QRect &viewportRect) const;
    QRect  ToWidget(const QRect &contentRect) const;    // 内容坐标 → 视口像素
    QRegion ToWidgetRegion(const QRegion &contentRegion) const;
    void keyPressEvent(QKeyEvent* event)override;
    // Ctrl+滚轮缩放；不带 Ctrl 的滚轮不处理（继续传给滚动区滚动）
    void wheelEvent(QWheelEvent *event) override;
    // "带电视图"判据：本地仿真在跑，**或**在线监视已推来快照 —— 两种情况都该画
    // 元件的得电/失电外观（触点、线圈、支路走线；CODESYS 的在线监视同理）。
    // 监视态的能量状态由 Simulate::PushMonitorValues 用真实快照在本侧重算（那些
    // 仿真 Op 不导出到运行期）。交互门控仍用 IsSimulate()：看得见值不等于只读。
    BOOL LiveView() const;
    // 运行值芯片的文本链（DrawInsnBox 的值芯片与 --selftest 共用同一条）：
    // 在线快照的格式化文本优先（按声明类型，BOOL 出 TRUE/FALSE），没有才回落
    // DescribeForIoList（T→时间、R/X/Y→TRUE/FALSE、其余→十进制）
    QString MonitorValueText(const QString& name) const;
    // FB 实例成员引脚（ST_CALL 方块）：运行期为每个实例登记 <实例>_<成员> 槽
    // （装载期 registerFbInstances，类型随 FB 声明），在线快照按同一名字带出。
    // 成员槽总是存在，映射变量只在映射了才有 —— 引脚自己的值优先
    QString MonitorPinText(int which, const QString& instance,
                           const QString& pin, const QString& mapped) const;
    // 临时自检用：取当前离屏缓冲内容与它覆盖的内容坐标区
    QImage DebugBackBuffer(QRect *contentRectOut) const {
        if(contentRectOut) *contentRectOut = m_bufRect;
        return m_backBuf;
    }
    void keyReleaseEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent* event)override;
    void mouseMoveEvent(QMouseEvent* event)override;
    void mouseReleaseEvent(QMouseEvent* event)override;
    // 光标离开画布：连接点菱形与悬浮提示一起收工
    void leaveEvent(QEvent* event)override;
    void mouseDoubleClickEvent(QMouseEvent* event)override;
    // 工具箱 → 画布的拖放插入（CODESYS 式）：载荷见 dropEvent 的说明。落点换算成
    // 内容坐标后定位光标，再走 MainControl::ProcessMenu —— 与双击插入同一条通路。
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dragLeaveEvent(QDragLeaveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    // 拖放落点预览（内容坐标的格子；空 = 不高亮）。属于易变覆盖层，不进离屏缓冲
    void DrawDropHighlight(PainterPtr Hcr);
    QRect m_dropCell;
    // 插入点刻线（CODESYS 风格）：选中元件左/右缘画静态插入标记，提示
    // "下一个插入命令落在这里"。只读 Selected/selectedState/SelectedPxRect，
    // 不引入新状态；经典风格与仿真/监视态不画
    void DrawInsertCursor(PainterPtr Hcr);
    // 拖放幽灵预览（CODESYS 式）：落格虚线框内再叠画半透明的默认元件
    // （默认值与对应 Circuit::AddXxx 一致，见 draw.cpp 的 GhostFillLeaf）。
    // 幽灵属覆盖层绘制，但 DrawLeaf 平时会往显示矩阵/走线表里登记 —— 那些表
    // 只在整幅重建时清空，不能被幽灵污染：绘制期间 m_ghostDraw 置位守卫，
    // 向量类登记表（框外实参方块/悬停提示/运行值芯片）由绘制点保存尺寸回滚。

    void PrepareGhost(int mnu);
    // 拖变量入图时的幽灵：一枚带该变量名的常开触点（落点真的插进去的就是它）。
    // 与 PrepareGhost 共用缓存口径：名字没变就不重填。
    void PrepareGhostOperand(const QString &name);
    void ClearGhost();
    ElemLeaf *GhostLeaf();
    bool m_ghostDraw{false};       // 幽灵绘制中（DrawLeaf/NoteWireSpan 读）
    int m_ghostMnu{-1};            // 幽灵叶已按哪个菜单码备好（-1 = 无）
    int m_ghostWhich{0};           // 0 = 当前无幽灵（梯级级菜单码不出幽灵）
    QString m_ghostOperand;        // 操作数幽灵的名字（m_ghostMnu == kGhostOperandMnu 时有效）
    ElemLeaf *m_ghostLeaf{nullptr};
    // 显示矩阵越界点名（判据 DM_OUT_OF_BOUNDS）：以前越界走 oops()=exit(1)，
    // 现在跳格 + 每轮重建最多报一条（重建入口 memset 处复位）。
    void ReportRungTooWideOnce(int gx, int gy);
    bool m_rungTooWideReported{false};
    // 元件级右键菜单（CODESYS 式）：按元件类型构建，动作带 data(MNU 码)，
    // -1 = 就地编辑。contextMenuEvent 里 exec 分发；公开出来供自检/截图
    // 检查菜单内容（只构建不弹出）。
    void BuildElementContextMenu(ElemLeaf *leaf, int which, QMenu &menu);
    // 视口边缘自动滚动（CODESYS 式）：拖放（工具箱）或拖动（框选/拉线）把
    // 指针停在滚动区边缘附近就持续滚屏。m_autoScrollPos 记 widget 像素；
    // 手势已存的内容坐标锚点不受滚动影响。
    QTimer *m_autoScrollTimer{nullptr};
    QPoint m_autoScrollPos;
    void EnsureAutoScroll(bool on);
    void AutoscrollTick();
    // 元件拖移手势（CODESYS 式主体拖动）：按住元件本体拖动即移动（Ctrl=复制），
    // 落点由插入点探测决定（◇插它前/▢插它后/△▽并到上/下支路）。m_moveLeaf 只
    // 借用不拥有（拖动中源元件仍在程序里，落地时才由 MainControl 搬走）。
    bool m_moveDrag{false};
    // 按住元件本体（还没越过拖动阈值）也立即出控制点（CODESYS 式"按住才出"）；
    // 手势被判成拉线/框选或松手时清除，拖动中由 m_moveDrag 接管
    bool m_pressOnElem{false};
    int m_moveWhich{0};
    int m_moveSrcGx{-1}, m_moveSrcGy{-1};
    ElemLeaf *m_moveLeaf{nullptr};
    // ---- CODESYS 式插入点（元件拖动 / 工具箱·变量表拖放的落点）----
    // 探测结果来自 Circuit::ProbeInsertSpot（几何与 MoveCursorNear 逐条对应）；方位
    // 复用 SELECTED_LEFT/RIGHT/ABOVE/BELOW；m_spotValid 是"能不能插"的闸门结论
    //（Circuit::CanInsertAtSpot）。标记只画在 m_spotTarget 上：◇插它前、▢插它后、
    // △▽=上/下并联支路；命中方位有效＝实心绿，无效＝光标处画 ⛔。
    // copy=true（Ctrl 拖动＝复制）时源元件不动，CanInsert/WireConnectProbe 的
    // "别把源梯级搬空"兜底可以跳过 —— 与松手落地时 `event->modifiers()` 同一口径。
    void ProbeSpot(const QPoint &contentPos, bool copy = false);
    void ClearSpot();
    ElemLeaf *m_spotTarget{nullptr};
    int m_spotState{SELECTED_NONE};
    int m_spotAnchorGx{-1}, m_spotAnchorGy{-1};
    bool m_spotValid{false};
    bool m_cursorBad{false};      // 无效落点：光标处画红圈斜杠 ⛔
    // 新元件会落进的那一格（◇=目标格、▢=目标右缘右一格、△▽=上/下邻格）
    QRect SpotCellRect() const;
    // 元件在显示矩阵里占格的外接像素框（标记画在它的边缘；无登记返回空矩形）
    QRectF LeafPixelRect(ElemLeaf *leaf) const;
    // 元件"符号本体"的像素外接框：触点=两根竖杆、线圈=那段弧。不是触点/线圈类
    // （或格子里没登记）返回空矩形，调用方退回格子框。左右插入点标记按它定位，
    // 才不会因为"一个 POS_WIDTH 格子 = 136px、符号只占中间 3 个字符"而被推到
    // 格子最外缘（元件在首格时压在左母线上、右缘那枚压在并联复接竖线上，看着
    // 就是两枚凭空多出来的菱形）。
    QRectF SymbolRectOf(ElemLeaf *leaf) const;
    // "并联方位判定带"：光标横向落在带内时按线上/线下来给 ABOVE/BELOW 方位。
    // 有符号本体框就用它，否则退回格子中心 ±14px 的窄带（详见 draw.cpp）。
    QRectF ParallelZoneRect(ElemLeaf *leaf) const;
    // 覆盖层：插入点标记（◇▢△▽ + 命中实心绿）与无效落点的 ⛔
    void DrawInsertMarkers(PainterPtr Hcr);
    // 元件拖动时的源元件粉底/虚线框（它还在原地，松手才搬走；拖动不再牵引导线
    // ——灰色折线预览只属于拉线手势，元件拉与线拉互斥）
    void DrawDragLeader(PainterPtr Hcr);
    // ---- 左侧栏"新网络"落点（CODESYS 参考图）----
    // 拖动元件到左侧栏（x < X_PADDING）时，在离光标最近的网络分界处画一对
    // ⇩⇧ 箭头：在那里松手＝新建一个网络并把该元件放进去（beforeRung 即分界
    // 下标 0..numRungs，其余网络顺延）。不走插入点探测，也没有落格预览。
    bool m_netDropActive{false};
    int  m_netBeforeRung{-1};
    bool NetDropAllowed() const;                     // 网络数未达上限才允许落
    qreal NetBoundaryY(int beforeRung) const;        // 分界的像素 y（内容坐标）
    int NetBoundaryForPoint(const QPoint &p) const;  // 离光标最近的分界下标
    void DrawNetDropArrows(PainterPtr Hcr);
    // ---- 连接点菱形（CODESYS 式）----
    // 某一梯级里所有走线端点的空心小菱形（= 从这里可以起手拉线）；只在按住
    // 元件（m_pressOnElem）或元件拖动进行中出现（拉线手势不画——起手拉线后它
    // 就该收工，画面留给折线预览），光标附近最近的一枚画实心绿。数据每帧从
    // 走线登记表现算。
    void DrawConnectionPoints(PainterPtr Hcr);
    void CollectConnectionPoints(std::vector<QPointF> *out) const;
    // 指定梯级的走线端点集合（拉线时只用"源梯级"，控制点不跨梯级）
    void CollectConnectionPointsForRung(int rung, std::vector<QPointF> *out) const;
    // p 附近（maxDist 像素内）最近的一枚控制点；命中返回 TRUE 并给出坐标
    bool SnapToConnectionPoint(int rung, const QPointF &p, qreal maxDist,
                               QPointF *out) const;
    // 悬停/拖动中的光标状态：更新连接点命中，命中/梯级变了才重绘覆盖层
    void UpdateHoverState(const QPoint &contentPos, bool onCanvas);
    QPoint  m_hoverPx{-1, -1};    // 光标（内容坐标；-1 = 不在画布上）
    int     m_hoverRung{-1};      // 悬停梯级（按住/拖动时连接点只画它的）
    bool    m_connHover{false};   // 光标附近有连接点（画实心绿）
    QPointF m_connHitPt;          // 命中的那枚连接点（内容坐标）
    // ---- 拉线连接（CODESYS 式拖拽并联）----
    void PosToGrid(const QPoint &p, int *gx, int *gy) const;
    void DrawWirePreview(PainterPtr Hcr);
    // 走线选中段高亮（CODESYS 式整段网络线着色）
    void DrawSelectedWire(PainterPtr Hcr);
    void ResetWireDrag();
    // ---- 走线段命中（CODESYS 式网络线选择）----
    // 绘制时按像素登记每一条画出来的走线（水平 + 竖直），命中测试与高亮都以
    // 实际线段为准：相邻元件之间没有空闲栅格（线是画在元件格内的），按栅格
    // 判定会整段漏选；而元件符号处天然不画线，正好充当线段的边界。
    struct WireSpan { qreal y; qreal x0; qreal x1; ElemLeaf *owner{nullptr};
                      // pinRow >= 0：这条线是**指令盒某个位输入的引脚引线**
                      //（CODESYS：BOOL 参数可以选中引脚上的线再加触点变成支路）。
                      // owner 仍为空 —— Del 落在它上面不该删任何东西。
                      ElemLeaf *pinBox{nullptr}; int pinRow{-1}; };
    std::vector<WireSpan> m_wireSpans;
    // 竖直走线（并联复接/喂养线的竖段）：x 固定、沿 y 延伸；命中/高亮与水平段
    // 共用同一条通路（WireSpanAt 先横后竖）。owner 恒为空 → 竖直段不可删。
    struct WireSpanV { qreal x; qreal y0; qreal y1; ElemLeaf *owner{nullptr}; };
    std::vector<WireSpanV> m_wireSpansV;
    QPointF m_wireSelPos;      // 选中段的取样点（每次绘制据此重算，结构变了自动失效）
    bool m_wireSelActive{false};
    // 选中的那条线如果是"指令盒位输入引线"，这里记住它归属哪个盒的哪个引脚：
    // 按"插入触点"（Ctrl+K）就把它变成喂养支路（BOOL 参数变连线）。
    // 由任何一次内容作废清掉（MarkContentDirty）。
    ElemLeaf *m_pinSelBox{nullptr};
    int       m_pinSelRow{-1};
    BOOL HasPinSelection() const { return m_pinSelRow >= 0; }
    void ClearPinSelection() { m_pinSelBox = nullptr; m_pinSelRow = -1; }
    // 走线段归属：DrawLeaf 画某叶时其入线段归该叶（导线删除据此定位所在支路）。
    // 并联结构自身画的线（竖直复接/喂养线）不归任何叶，owner 为空、不可删。
    ElemLeaf *m_spanOwner{nullptr};
    void NoteWireSpan(qreal yPx, qreal x0, qreal x1);
    void NoteWireSpanV(qreal xPx, qreal y0, qreal y1);
    // 指令盒位输入的引脚引线：与普通走线同一张命中表（可点选/可高亮），但额外
    // 记住它归属哪个盒的第几个引脚行 —— "选中引线 → 加触点"据此把那个 BOOL
    // 形参变成喂养支路。owner 留空：Del 落在引线上不动程序。
    void NotePinWire(qreal yPx, qreal x0, qreal x1, ElemLeaf *box, int row);
    // p 处的走线是不是某条引脚引线（是则给出归属盒与引脚行）
    BOOL PinWireAt(const QPointF &p, ElemLeaf **box, int *row) const;
    // 按 (盒, 引脚行) 选中那条引脚引线（点实参方块时的入口：点方块＝点它那根线）
    void SelectPinWireByBox(ElemLeaf *box, int row);
    // 可喂养位输入的"实参方块"命中表（绘制期登记）：点它等价于点它的引脚引线。
    // 与 m_argBoxes 分开登记 —— 后者是双击进入编辑的命中表，语义不同。
    struct PinArgBox { QRectF rect; ElemLeaf *box; int row; };
    std::vector<PinArgBox> m_pinArgBoxes;
    BOOL PinArgBoxAt(const QPointF &p, ElemLeaf **box, int *row) const;
    // 命中 p 处的走线（先找最近的横线，横线上没接上再看竖线）则返回 TRUE，
    // out 给出合并后的整段像素矩形；outVertical 报告命中的是竖段（高亮轴向用）
    BOOL WireSpanAt(const QPointF &p, QRectF *out, bool *outVertical = nullptr) const;
    // 点选/起手拉线的判据（按下与单击共用）：p 命中画出来的走线、且不在触点/
    // 线圈符号本体上——符号的线端与竖杆/弧像素重合，必须按符号排除，否则点
    // 符号也会选中线（见 OnLeafGlyphAt）。线/元件的手势互斥就靠它。
    BOOL WirePressHitAt(int gx, int gy, const QPointF &p) const;
    // p 是否落在触点/边沿触点/线圈的符号本体上（外接框 + 2px 余量，与选中底同源）
    BOOL OnLeafGlyphAt(int gx, int gy, const QPointF &p) const;
    // 点击处走线段的归属叶（没有则空）；导线删除的定位入口。只看水平段——
    // 竖直复接段没有归属叶，Del 落在它上面＝无操作。
    ElemLeaf *WireSpanOwnerAt(const QPointF &p) const;
    void SelectWireAt(const QPointF &p);
    // 选线/选引脚引线成功后，把插入锚点（光标）跟到取样点附近 —— 选线＝
    // "我要在这段线上做插入"，光标三角停在旧位置会误导（用户实测反馈）
    void CursorFollowSample(const QPointF &p);
    void ClearWireSelection(){m_wireSelActive = false;}
    BOOL HasWireSelection()const{return m_wireSelActive;}
    // ---- 运行值芯片（仿真/在线监控，CODESYS 式黑底白字）----
    // 方块绘制时收集（引脚位置 + 值文本），paintEvent 末尾统一绘制，
    // 保证芯片盖在后继元件的导线之上。
    // name 是该芯片对应的变量名（强制/准备值标记按它判定；空 = 无归属，不画标记）。
    struct ValueChip {
        QRectF  rect;
        QString text;
        QString name;
    };
    void DrawValueChips(PainterPtr Hcr);
    std::vector<ValueChip> m_valueChips;
    // ---- 在线监视态：双击下发"准备值"的命中表 ----
    // 监视态下元件不可选中，双击要落到"这个格对应哪个变量"上。绘制期按可下发的
    // 单元登记矩形 -> 变量名（触点/线圈按整格，指令盒按值芯片/实参方块），
    // DrawWidget::mouseDoubleClickEvent 用 MonitorNameAt 反查后交给宿主。
    std::vector<std::pair<QRectF, QString>> m_monitorValues;
    QString MonitorNameAt(const QPointF &p) const;
    // 触点/线圈共用的两件小事（监视态）：把本格登记进上面的命中表；在本元件名字
    // 右侧画"强制/准备值"标记（F / p）。名字不存在或没标记时都不落笔。
    void NoteMonitorValue(int cx, int cy, const char *name);
    void DrawMonitorMark(PainterPtr Hcr, int cx, int cy, const char *name);
    // 强制/准备值标记：在锚点 (x,y) 左上角处画一个红色小方块，内写 text（CODESYS
    // 的 "F" 标记；准备值用 'p'）。宽度固定按单字符算，right 侧对齐由调用方给。
    void DrawForceBadge(PainterPtr Hcr, qreal x, qreal y, const QString &text);
    // 准备值徽标（CODESYS 式）：蓝底反白 <值> 文本（如 <TRUE>），宽度随文本。
    // 返回绘宽供 F 徽标与它并排续排。
    qreal DrawPreparedBadge(PainterPtr Hcr, qreal x, qreal y, const QString &text);
    // ---- 省略号截断文本的悬浮提示（绘制时登记矩形，hover 时弹 QToolTip）----
    std::vector<std::pair<QRectF, QString>> m_toolTips;
    void NoteTip(const QRectF &r, const QString &full);
    BOOL TipAt(const QPoint &p, QString *out) const;
    // ---- 框外实参方块命中表（TON 的 PT/PV、输出值/变量方块等）----
    // 这些方块画在元件显示矩阵登记格之外，双击命不中矩阵；绘制时登记矩形
    // （内容坐标），双击时据此反查元件并进入编辑（同 m_valueChips 的模式）
    std::vector<std::pair<QRectF, ElemLeaf *>> m_argBoxes;
    ElemLeaf *ArgBoxAt(const QPointF &p) const;
    // ---- 网络表头：程序段名称 + 网络注释 + 折叠 + 右键菜单 ----
    // 每个梯级在 body 之前占 1~2 个整格（POS_HEIGHT 的整数倍），保证
    // DisplayMatrix 的 gy = cy/POS_HEIGHT 行对齐不被表头打乱。表头在第 0 行，
    // 注释行在下一格的第 0 行；最后一行留空当呼吸。
    struct RungHeader {
        int rung;
        QRect nameRect;     // "程序段 N : 名称" 的可点区域
        QRect commentRect;  // 注释行区域（不显示时为空矩形）
        int bodyTopRow;     // 网络体首行（字符行），未折叠时为 -1
        int endY;           // 网络体底边像素 y（左侧栏"新网络"分界定位用）
    };
    std::vector<RungHeader> m_rungHeaders;   // 每次绘制重建
    void DrawRungHeaders(PainterPtr Hcr);
    // 命中表头：返回梯级下标，*onComment 指示点在注释行；未命中返回 -1
    int RungHeaderAt(const QPoint &p, BOOL *onComment) const;
    // 点在梯级体内：返回所属梯级下标，未命中返回 -1
    int RungAtPoint(const QPoint &p) const;
    // 弹出"转到…"并跳到用户指定的网络（右键菜单与 LD/FBD 菜单共用）
    void AskGoToRung(int hintRung = -1);
    // 某梯级表头标题行的可点区域（该梯级尚未绘制过则为空矩形）。
    // 对外按视口像素给出：调用方（原地编辑框定位、右键菜单）都在 widget 上。
    QRect RungNameRect(int rung) const {
        for(const RungHeader &rh : m_rungHeaders)
            if(rh.rung == rung) return ToWidget(rh.nameRect);
        return QRect();
    }
    // 原地编辑表头文字（forComment=TRUE 编辑网络注释）
    void StartRungTextEdit(int rung, BOOL forComment);
    void CommitRungTextEdit();
    void AbortRungTextEdit();
    bool eventFilter(QObject *watched, QEvent *event) override;
    QLineEdit *m_rungEdit{nullptr};
    int m_rungEditIdx{-1};      // 正在编辑的梯级；-1 表示没有
    BOOL m_rungEditIsComment{false};
    QFont m_rungHdrFont;        // 每次绘制时从画表头的 painter 抄下，原地编辑框同字体
    QSet<QString> m_undeclared; // 未声明的操作数名（小写）
    bool  m_wireDragging{false};   // 已越过拖动阈值，正在拉线
    bool  m_wireValid{false};      // 当前落点可连接（预览着色用）
    bool  m_wireWireMode{false};   // 按在导线/空白上：只能拉出新支路
    bool  m_wireSrcIsWire{false};  // 按下处命中画出来的走线（线→线判定用）
    ElemLeaf *m_wireSrc{nullptr};      // 拉线源元件（元件模式）
    ElemLeaf *m_wireRungLeaf{nullptr}; // 导线模式下节点所属梯级的代表元件
    int   m_wireSrcGx{-1}, m_wireSrcGy{-1};  // 按下处网格（源）
    int   m_wireCurGx{-1}, m_wireCurGy{-1};  // 当前鼠标网格（目标）
    QPoint m_wirePressPos;        // 按下像素位置（手势判据；不再是预览起点）
    QPoint m_wireCurPx;           // 当前光标像素（预览终点＝实际光标处）
    // ---- 拉线起点/落点吸附（CODESYS 式）----
    // 起点＝被选中走线段的中点（"从线的中心点拉出"，与 CODESYS 观感一致，不随按点漂移）；
    // 落点在源梯级控制点附近（SnapToConnectionPoint）时吸附到该控制点。
    QPointF m_wireAnchor;         // 拉线起点（内容坐标；起手时＝选中段中点）
    int     m_wireSrcRung{-1};    // 拉线源梯级（控制点只显示/吸附它 → 不跨梯级）
    QPointF m_wireDstPt;          // 落点（吸附后的控制点或原始光标）
    bool    m_wireDstSnap{false}; // 落点是否吸附到了控制点（画实心绿）
    // ---- 橡皮筋框选（Shift+拖动；或在梯级间空隙里直接拖动——拉线无事可做的
    //      落点才退化为框选，按在元件/导线上仍是拉线语义）----
    bool   m_rubberActive{false};
    QPoint m_rubberOrigin;        // 内容坐标：按下处
    QPoint m_rubberCur;           // 内容坐标：当前光标
    QRect  RubberBandRect() const;
    void   DrawRubberBand(PainterPtr Hcr);
    void   CommitRubberBand();
    int CountHeightOfElement(int which, void *elem);
    int ProgCountWidestRow(void);
    void VerticalWire(PainterPtr Hcr, int cx, int cy);
    BOOL DrawElement(PainterPtr Hcr, int which, void *elem,
        int *cx, int *cy, BOOL poweredBefore);
    void InitForDrawing();
    // 把本帧算出的选中元件滚进视口（绘制末尾调一次，位置没变则不动滚动条）
    void ScrollSelectedIntoView();
    // 选中态统一画法（走线选中与元件选中共用）：selected 色 1px 描边 + 同色
    // alpha 55 半透明底
    void DrawSelectedBand(QPainter *Hcr, const QRectF &r);
    int GetColsAvailable()const{return ColsAvailable;}
    void SelectedAfterNextPaint(int x,int y);
    void ScrollSelectedIntoViewAfterNextPaintOn(){ScrollSelectedIntoViewAfterNextPaint=true;}
    void SetTimer(QWidget* hWid, UINT  nIDEvent, UINT uElapse);
    BOOL KillTimer(QWidget* hWid, UINT uIDEvent);
    int GetSimulateTimer()const{return SimulateTimer;}
private:
    BOOL CheckBoundsUndoIfFails(int gx, int gy);
    int CountWidthOfElement(int which, void *elem, int soFar);
    void NormText(PainterPtr Hcr);
    void EmphText(PainterPtr Hcr);
    void NameText(PainterPtr Hcr,bool powered);
    void BodyText(PainterPtr Hcr,bool powered);
    void PoweredText(PainterPtr Hcr, BOOL powered);
    void CenterWithSpaces(PainterPtr Hcr, int cx, int cy, char *str, BOOL powered,
        BOOL isName, int nameYOffset = 0);
    void DrawComments(PainterPtr Hcr, int cx, int cy, char *str, BOOL powered,
        int nameYOffset = 0);
    // 未声明变量的红色波浪下划线（画布自绘，没有 QTextCharFormat 可用）
    void DrawUndeclaredUnderline(PainterPtr Hcr, int cx, int cy, const char *str,
        int yPxOffset = 0);
    bool IsDarkCanvas() const;
    void CenterWithWiresWidth(PainterPtr Hcr, int cx, int cy,const char *str,
        BOOL before, BOOL after, int totalWidth,qreal offset=0.3);
    void CenterWithWires(PainterPtr Hcr, int cx, int cy, const char *str,
       BOOL before, BOOL after,qreal offset=0.3);
    BOOL DrawEndOfLine(PainterPtr Hcr, int which, ElemLeaf *leaf,
        int *cx, int *cy, BOOL poweredBefore);
    BOOL DrawLeaf(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
                  BOOL poweredBefore);
    BOOL DrawLeafBody(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
                      BOOL poweredBefore);
    void DrawEndRung(PainterPtr Hcr, int cx, int cy);
    void DrawLine(PainterPtr Hcr, int sx, int sy, int dx,int dy);
    void DrawLineF(PainterPtr Hcr, qreal sx, qreal sy, qreal dx,qreal dy);
    void DrawChars(PainterPtr Hcr, int cx, int cy, const char *str,bool powered,
        int yPxOffset = 0);
    int ScreenColsAvailable(void);
    int ScreenRowsAvailable(void);
    void SetSyntaxHighlightingColours(void);
    // 由 HighlightColours 重建母线/背景等缓存画刷（InitForDrawing 与
    // ApplyHighlightColours 共用；换配色必须重建，否则画刷还是旧色）
    void RebuildHighlightBrushes(void);
    // CODESYS 风格绘制支持：ST_CALL 与各类指令（定时器/计数器/比较/运算等）
    // 统一绘制为方块——顶部加粗类型名（首个输入/输出引脚同行），实例名在框上方，
    // 左缘输入引脚、右缘输出引脚，实参以 "形参 := 实参" 形式显示。
    void StCallPins(ElemLeaf *leaf,
        QList<QPair<QString, QString>> &ins, QList<QPair<QString, QString>> &outs);
    // 取某叶元素的方块规格（类型名/实例名/引脚表）；非方块元素返回 false
    bool InsnBoxSpec(int which, ElemLeaf *leaf, QString *type, QString *instance,
        QList<QPair<QString, QString>> &ins, QList<QPair<QString, QString>> &outs);
    // 方块占用的梯级行数（实例行? + 引脚行）；非方块元素返回 0
    int InsnBoxRows(int which, ElemLeaf *leaf);
    // 方块占用的列数：常规 2 列；行 0 以外还有值输出引脚时 3 列（多出的
    // 1 列预留输出值/变量小方块位置）；非方块元素返回 0
    int InsnBoxCols(int which, ElemLeaf *leaf);
    // 指令盒"内容宽"（字符列）：DrawInsnBox 画出来的框宽算式，插入标记/
    // 插入刻线/拖动引导线贴画出来的框缘时同源共用（登记宽 InsnBoxCols 不变）
    int InsnBoxContentC(int which, ElemLeaf *leaf);
    // 指令盒框左缘（字符列）：cx+1 起步，有未喂养输入实参时为框外实参方块
    // 让通道再右移。喂养模式的分支收线与 DrawInsnBox 必须共用这条算式，
    // 否则收线止于移位前的老框缘，支路看着"差一截没进框"。
    // argWallOut 回传通道右壁（DrawInsnBox 放置框外实参方块还要用）。
    // 注意会临时切换画笔字体（量宽需要）；调用方如需保持环境字体请自行
    // 保存/恢复。
    qreal InsnBoxLeftEdgeC(PainterPtr Hcr, int which, ElemLeaf *leaf, int cx,
        qreal *argWallOut = nullptr);
    void DrawInsnBox(PainterPtr Hcr, int cx, int cy, int which, ElemLeaf *leaf,
        BOOL poweredBefore, BOOL poweredAfter);
    // 上一个指令方块的右缘 px（框外输入实参避让前一方块框内文本用；-1=无）
    qreal m_lastInsnBoxRight{ -1.0 };
protected:
    void paintEvent(QPaintEvent *event)override;
    void timerEvent(QTimerEvent *event)override;
    void contextMenuEvent(QContextMenuEvent *event)override;
    // 更新请求（QWidget::update 的任何调用路径都会走到这里）：内容可能已变，
    // 缓冲作废。用事件而不是重载 update()，连经 QWidget* 调用的路径也覆盖到。
    bool event(QEvent *event)override;
    void changeEvent(QEvent *event)override;
signals:
    void zoomChanged(double zoom);   // 供编辑器同步缩放菜单/状态

public slots:
    // 隐藏 QWidget 的同名方法：内容变化一律经这里（版本 +1）。经 QWidget* 调用
    // 的那几条路径由 event() 里的 UpdateRequest 兜住，不会漏。
    void update();
    void update(const QRect &r);
    void update(const QRegion &r);
    void update(int x, int y, int w, int h);
    void repaint();
    void repaint(const QRect &r);
    void repaint(const QRegion &r);
    void repaint(int x, int y, int w, int h);
};
#endif // DRAWWINDOW_H
