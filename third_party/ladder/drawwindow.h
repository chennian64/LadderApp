#ifndef DRAWWINDOW_H
#define DRAWWINDOW_H
#include "ldmicro.h"
#include "maincontrols.h"
#include <QImage>
#include <QJsonObject>
#include <QLineF>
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
#include <QVector>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>
#include <vector>
#include <utility>
#include "ldcell.h"
#include "ldlayout.h"
class QCompleter;
class QLineEdit;
class QStringListModel;
class QToolButton;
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
    // R2：poweredAfter 槽指针 -> 画布格坐标倒排索引，仅在电路/内容版本变更时重建
    std::unordered_map<const BOOL*, std::vector<std::pair<int, int>>> m_powCellIndex;
    const void* m_powIndexCir{nullptr};
    quint64 m_powIndexEditGen{0};
    quint64 m_powIndexContentVer{0};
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
    // A-3: buffer-validity input for the Above-pass riders (gesture flags,
    // cursor style, live view, diff set size) - see draw.cpp.
    quint64 AboveDecoFingerprint() const;
    // 一趟绘制：只画 cull 范围内的图元；fullWalk=真时整幅重建显示矩阵与登记表
    void  RenderLadder(PainterPtr Hcr, const QRect &cull, bool fullWalk);
    // 易变覆盖层（走线选中高亮、拉线预览）：不进缓冲，逐帧画在内容之上
    void  PresentOverlays(PainterPtr Hcr, const QRect &clip);
    bool  EnsureBackBuffer(const QRect &want);
    // ---- P2/P3：布局/落笔分离（2026-10-08，见 docs/LadderApp绘制管线改造规划）----
    // 每梯级一条 flat cell 列表（LdRungLayout）：布局按"逐梯级深度指纹 + 几何
    // 相关全局量"的纪元失效；落笔只读产物、不再做度量。整级判定不混用：梯级内
    // 出现并联或未迁移叶（JMP/LBL/RET 族）时整级回退旧路径。
    // 失效粒度（2026-10-09 起）：**逐梯级** —— 编辑只让被改的梯级重建，其余
    // 级的缓存继续命中（见 m_rungFP 的说明）。
    std::vector<LdRungLayout> m_rungLayouts;
    std::vector<BOOL> m_pwScratch;   // 落笔前按产出顺序预推的能量态（分层遍历用）
    quint64 m_frameFingerprint{0};   // 本帧内容指纹（paintEvent 算一次；缓冲版本读）
    // ---- P3 增量重建（2026-10-09）：逐梯级深度指纹 ----
    // 原布局纪元把"全局内容版本"混进去，任何一次编辑让**所有**梯级的缓存一起
    // 失配 → 改一个触点也整幅重排。改为：全局量只留"真的与具体梯级无关"的项
    // （光标/仿真/编辑态/尺寸/列宽），**梯级自身的内容由逐级深度指纹判定**
    // （RungFingerprint 递归整棵子树，含每个叶的操作数字段 —— 浅指纹逮不住
    // "占位符原地换叶"这一类改动，那正是 2026-10-08 记录过的"模型已变画面不动"）。
    // 指纹只在内容可能变过时重算（MarkContentDirty 置脏），滚动/悬停/覆盖层
    // 这些"内容没变"的重绘一次都不算。
    std::vector<quint64> m_rungFP;   // 逐梯级深度指纹（下标 = 梯级号）
    bool                 m_rungFPValid{false};
    quint64              m_fpAtRungRebuild{0};  // 上次重算时的浅指纹（兜底检测用）
    int     m_ldLayoutLevel{-1};     // LD_LAYOUT 档位（进程内解析一次；-1=未读）
    int     LdLayoutLevel();         // LD_LAYOUT 档位（进程内解析一次）
    quint64 LayoutEpoch() const;     // 布局纪元：内容版本 + 几何相关全局量
    bool    RungFullyMigrated(ElemSubcktSeries *rung) const;
    int     LeafAdvanceChars(int which, ElemLeaf *leaf, int cx);
    void    LayoutWalkElement(int which, void *elem, int *cx, int *cy, LdRungLayout &L);
    void    BuildRungLayout(PainterPtr Hcr, int rungIndex, ElemSubcktSeries *rung,
                            int topRow);
    bool    RungLayoutUsable(const LdRungLayout &L, const ElemSubcktSeries *rung,
                             int rungIndex, int topRow) const;
    void    EnsureRungFingerprints();       // 内容变过才重算逐梯级深度指纹
    quint64 RungFingerprint(const ElemSubcktSeries *rg) const;
    void    PaintRungLayout(PainterPtr Hcr, int rungIndex);
    void    PaintCell(PainterPtr Hcr, const LdCell &cell, BOOL poweredBefore,
                      bool diag = true);
    // ---- P6a：显示矩阵登记的唯一产出点（2026-10-09）----
    // 原 DrawLeafBody 尾部登记块原样搬来：越界/超宽检查、叶锚格、指令盒覆盖格、
    // 注释满行、喂养腿让格。调用方两处：
    //   布局路径 —— CommitRungMatrix（落笔前按布局产物提交，落笔趟不再写矩阵）；
    //   旧路径   —— DrawLeafBody（未迁移梯级 / 幽灵预览）。
    // 返回 FALSEQ = 越界/超宽（调用方按原口径放弃本叶）；*legCellTakenOut 供
    // NoteFeedLeg 记"腿让出的格子"。
    BOOL    RegisterLeafMatrix(int which, ElemLeaf *leaf, int gx, int gy, int cy0,
                               int boxRows, int boxCols, int boxGxFirst,
                               bool *legCellTakenOut);
    // 布局路径的登记提交：每帧每梯级一遍，把布局产物里的登记格写进显示矩阵。
    // 返回 false = 该级已标 bailed（这一帧让给旧路径，矩阵不能半新半旧）。
    bool    CommitRungMatrix(int rungIndex);
    bool    m_paintingFromLayout{false};   // 落笔趟标记：登记已由 CommitRungMatrix 做完
    // ---- P6b：幽灵预览 = 一次性布局片段（2026-10-09）----
    // 幽灵造一枚临时 LdCell 走 PaintCell（与内容同一条落笔通路），登记表在绘制期
    // 仍是 append-only：画前记尺寸、画完截断，幽灵就等于没画过。不再为幽灵逐个
    // 登记点加守卫 —— 漏一处就是一个新的悬垂命中项（"点线闪退"这类账）。
    struct LdRegSizes {
        size_t wireSpans, wireSpansV, feedLegs, pinArgBoxes, argBoxes;
        size_t valueChips, monitorValues, rungHeaders, toolTips;
        size_t extraUi;            // F2/F3：扩展实参命中登记（同 append-only 口径）
        size_t textCells;          // CODESYS NWLTextCell：就地编辑文本单元登记
        size_t fedBoxBody;         // 拉长喂养方块的整框命中矩形登记
        size_t feedBoxRows;        // 拉长喂养方块的引脚显示行映射登记
        qreal  lastInsnBoxRight;
    };
    LdRegSizes SaveRegSizes() const;
    void       RestoreRegSizes(const LdRegSizes &s);
    // 11 张登记表的唯一清空点（只在整幅重建趟调用）。清单与 SaveRegSizes 一一
    // 对应：新增登记表三处一起加 —— 漏清一张会留下"which 在、leaf 空"的残格
    // （点线闪退），漏了截断则是一轮轮变长的重复登记。
    void    ClearRegistries(int numRungs);
    void    LdReportAdvanceMismatch(int which, int expect, int actual,
                                    int gx = -1, int gy = -1);
    void    LdReportPowMismatch(int which, BOOL expect = FALSEQ,
                                BOOL actual = FALSEQ);
    // ---- P5 包围盒（2026-10-08）：容器几何由子树推出（CODESYS Formation 同原理）----
    // LdBuildBounds：一趟递归同时产出宽（列）/高（POS_HEIGHT 行）与喂养车道结论；
    // 对拍（CountWidth/CountHeight 的并联入口）+ 并联 cell 的落笔口径都读它。
    LdBounds LdBuildBounds(int which, void *elem, int soFar);
    // 喂养车道行分配（唯一出处；原 DrawElement 落笔循环与 CountHeightOfElement
    // 各一份、注释要求"两边算法必须一致"）。m_feedLaneBase 契约同旧代码。
    void    LdAllocFeedLanes(ElemSubcktParallel *p, const ElemFeedPin *pins, int pinsN,
                             const QList<QPair<QString, QString>> &ins,
                             int boxRows, int laneBase, int laneRow[LD_FEED_MAX_LEGS],
                             int pinRow[LD_FEED_MAX_LEGS], int *laneCountOut,
                             int *charHOut);
public:
    // 内容变化统一入口：编辑/仿真刷新都经 update()/repaint()，这里递增版本，
    // 版本一变离屏缓冲整体作废（渲染结果不再可信）
    void MarkContentDirty();
    // 纯外观（配色）脏化：只作废离屏缓冲，不动显示矩阵/指纹/选中态
    void MarkAppearanceDirty();
    // G11 真·局部失效：监视态帧的轻量重绘入口。模型没动（内容版本/布局纪元/
    // 显示矩阵/选中态全部原地不动），变的只是带电着色（可按显示矩阵定位到元
    // 件）或值/芯片文本（定位不了）。挖掉受影响区域的缓冲有效区，paintEvent
    // 只重画挖空的部分；varDirty 或对不上号时退回"可见区整体重画"，仍免去布
    // 局重建与矩阵 walkAll。同步直绘（QWidget::repaint），不走 UpdateRequest
    // 兜底 —— 那条路会 bump 内容版本、把布局纪元搅浑。
    void MonitorRepaint(const std::set<BOOL *> &powDirty, bool varDirty);
    // P6 种子自检：布局产出的登记格（cell.gx/gy）与旧登记路径（落笔时
    // DrawLeafBody 写显示矩阵）必须指向同一个模型叶。返回不一致格数
    // （0 = 一致），检查过的 cell 数经 *checkedCellsOut 返回。
    // --shot 探针 ld_cell_matrix 用（编辑器从 --shot 直调，需公开）。
    int LdCellMatrixCheck(int *checkedCellsOut);
    // P6 回归（"点线闪退"的病根）：显示矩阵里不得有"which 在、leaf 空"的残格。
    // 返回残格数（0 = 干净）；*cellsOut = 非空格总数（0 表示还没画过 → 探针判 SKIP）。
    // --shot 探针 ld_matrix_residual 用。
    int LdMatrixResidualCheck(int *cellsOut);
    // P6c 回归：登记表条目总数。整幅重建几遍都必须落在同一个数（清空+重建幂等），
    // 分幅重绘更不许让它变长。--shot 探针 ld_reg_stable 用。
    int LdRegEntryCount() const;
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
    // 画布是否要自己消费 Del（导线选中 / 扩展实参行选中）：供宿主 eventFilter 让位
    bool WantsDeleteKey() const;
    // 解析内容坐标处可向画布外拖出的操作数/实例名（供拖出与自检共用）
    QString DragOutOperandAt(const QPoint &contentPos) const;
    void mousePressEvent(QMouseEvent* event)override;
    void mouseMoveEvent(QMouseEvent* event)override;
    void mouseReleaseEvent(QMouseEvent* event)override;
    // 光标离开画布：连接点菱形与悬浮提示一起收工
    void leaveEvent(QEvent* event)override;
    // 焦点/可见性丢失时停掉边缘自动滚动：鼠标抓取被系统收回后收不到
    // MouseRelease，25ms 定时器会一直滚下去。
    void focusOutEvent(QFocusEvent* event)override;
    void hideEvent(QHideEvent* event)override;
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
    // P6b 起幽灵走"一次性布局片段"：临时 LdCell → PaintCell，与内容同一条落笔
    // 通路。登记表在绘制期都是 append-only，画前记尺寸、画完截断（SaveRegSizes/
    // RestoreRegSizes），幽灵就等于没画过；显示矩阵与选中框/滚动目标由
    // m_ghostDraw 早退让位（见 DrawLeafBody 尾部）。

    void PrepareGhost(int mnu);
    // 拖变量入图时的幽灵：一枚带该变量名的常开触点（落点真的插进去的就是它）。
    // 与 PrepareGhost 共用缓存口径：名字没变就不重填。
    void PrepareGhostOperand(const QString &name);
    void ClearGhost();
    ElemLeaf *GhostLeaf();
    bool m_ghostDraw{false};       // 幽灵预览趟（登记表已按"画完截断"处理；本标志
                                   // 只守显示矩阵与选中框/滚动目标不被改写）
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
    bool m_moveMulti{false};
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
    // 扩展实参行（F2）的观察面：行几何只在内容落笔时算（m_extraUi），调用前先
    // grab() 一次。--selftest 靠它投递"点选扩展行"（需要命中区中心），
    // ExtraRowSelected 用来钉住"内容一作废就清掉行选中"这条不变量 —— 成员
    // 是模型裸指针，作废后还留着，下一次 Del 就是 UAF。
    QRectF ExtraRowPixelRect(ElemLeaf *box, int idx) const;
    bool   ExtraRowSelected() const { return m_extraSelBox != nullptr; }
    // 覆盖层：插入点标记（◇▢△▽ + 命中实心绿）与无效落点的 ⛔
    void DrawInsertMarkers(PainterPtr Hcr);
    // 元件拖动时的源元件粉底/虚线框（它还在原地，松手才搬走；拖动不再牵引导线
    // ——灰色折线预览只属于拉线手势，元件拉与线拉互斥）
    void DrawDragLeader(PainterPtr Hcr);
    // G8: while an element drag hovers a rung, every element of that rung
    // shows a miniature grey ◇▢△▽ hint (the hovered target keeps the full
    // size live marks) -- an affordance map of where the drop could land.
    void DrawRungSpotHints(PainterPtr Hcr);
    // 诊断计数（--shot 探针读；对齐 LdDiagEnInactive 的"信息量"口径）：
    // 最近一帧 G8 提示层画了几个元件、G4 候选层画了几枚菱形。
    int m_diagRungHintElems{0};
    int m_diagWireCandidates{0};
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
    // ---- G3: rung drag (CODESYS: grab a network by its header / margin strip
    // and drop it on another network boundary to reorder). Pressing records
    // the candidate rung; crossing the usual drag threshold arms m_rungDrag,
    // which reuses the left-strip boundary arrows (m_netDropActive /
    // m_netBeforeRung) as its drop preview -- one visual, two gestures.
    int    m_rungPressRung{-1};
    QPoint m_rungPressPos;
    bool   m_rungDrag{false};
    // ---- G1: gesture cursor (CODESYS: cross while dragging a wire, SizeAll
    // while dragging an object, forbidden while the current drop would be
    // rejected). Re-evaluated on every move, but only STATE TRANSITIONS call
    // setCursor/unsetCursor -- see ApplyGestureCursor.
    int  m_gestureCursor{0};   // 0 = default, 1 = cross, 2 = SizeAll, 3 = forbidden
    int  m_gestureCursorApplied{0};   // last shape pushed to the widget (shift edge)
    bool m_gestureEaten{false};       // G2: gesture was Esc-cancelled mid-press
    QString m_gestureTipText;         // G9: last hint text (only re-show on change)
    void ApplyGestureCursor();
    bool CancelActiveGesture();          // G2: Esc while a gesture is in flight
    void UpdateGestureTip(const QPoint &globalPos);   // G9: context hint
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
    // ---- G7: two-stage branch command (CODESYS NWLEditor.SetBranchPoint) ----
    // 选中一段走线后按 B（或 LD 菜单命令）武装起点（CODESYS Salmon 高亮），
    // 全网络可落点亮起（FindPossibleEndPoints，浅蓝）；第二击落在候选上即
    // InsertParallelBranch 切段入并联并追加 "???" 空腿。Esc 解除武装
    //（CODESYS：Escape 清 _startPointSel）。
    bool    m_branchArm{false};
    int     m_branchRung{-1};
    QPointF m_branchAnchor;          // 起点走线段锚点（内容像素坐标，同 m_wireSelPos）
    void DrawBranchArm(PainterPtr Hcr);   // 武装高亮 + 全行候选（浅蓝）
    // ---- F2/F3: 扩展实参的命中登记（"(-" 括号 / "+" 加实参 / 组折叠 / 行点选）----
    struct ExtraUiHit {
        QRectF r;        // 内容像素命中区
        ElemLeaf *box;
        int kind;        // 0 = extra row, 1 = "+", 2 = fold toggle
        int idx;         // kind==0：扩展实参下标
    };
    std::vector<ExtraUiHit> m_extraUi;
    ElemLeaf *m_extraSelBox{nullptr};   // 点选的扩展实参行（Del = 删该实参）
    int        m_extraSelIdx{-1};
    unsigned   m_extraSelStructGen{0};  // 登记该选中时的结构世代（变了即摘）
    // ---- F2 drag-to-insert: the "+" button can be dragged onto a pin's top
    // edge to insert a new empty input BEFORE that pin (CODESYS
    // NWLBoxConnectorCell.PaintDropPositions Up triangle); the plain click
    // still appends at the end. Candidate triangles are snapshotted when the
    // drag arms -- the content paint that fills m_extraUi does not re-run
    // while the overlay animates, so a later read would target edited rows.
    bool   m_inputDragPress{false};
    bool   m_inputDrag{false};
    QPoint m_inputDragPressPos;
    ElemLeaf *m_inputDragBox{nullptr};
    int    m_inputDragToIdx{-1};       // hovered extra index (insert before it)
    bool   m_inputDragValid{false};
    struct InputDragMark { qreal cx; qreal baseY; int extraIdx; QRectF hit; };
    InputDragMark m_inputDragMarks[MAX_BOX_EXTRA_INS];
    int    m_inputDragMarkN{0};
    int    m_inputDragMarkHit{-1};
    void   SnapshotInputDragMarks();
    void   UpdateInputDrag(const QPoint &p);
    void   DrawInputDragMarkers(PainterPtr Hcr);
    // ---- 平移（CODESYS 中键拖动平移画布）----
    bool   m_panning{false};
    QPoint m_panLast;
    // ---- 放大镜（CODESYS loupe）：开启后光标旁浮层显示放大区域 ----
    bool m_magnifier{false};
    void DrawMagnifier(PainterPtr Hcr);
    // ---- F7: 在线更改外圈（CODESYS Added/Deleted/Changed/Accepted 配色）----
    // 进入在线（监视）时拍 JSON 基线；程序变更后按"梯级内序号"配对 diff，
    // 绘制期给新增/删除/更改的元件画 2px 外圈；"接受更改"= 基线重拍。
    QJsonObject m_onlineBase;
    bool m_onlineBaseValid{false};
    struct OnlineDiffItem { int rung; int idx; int state; ElemLeaf *leaf; };
    std::vector<OnlineDiffItem> m_onlineDiff;
    // 不可能等于 LayoutEpoch() 的哨兵：内容脏了就把纪元写成它，逼下一帧重算 diff。
    static constexpr unsigned long long kOnlineDiffEpochStale = ~0ull;
    // LayoutEpoch 里**故意**不含内容版本（那会让逐梯级布局缓存整片失配），可 diff
    // 必须跟着内容走：MarkContentDirty 把它写成 kOnlineDiffEpochStale，
    // 下一帧就能重算，不必新增成员（成员一动，同一次构建里的 exe/dll 就错位）。
    unsigned long long m_onlineDiffEpoch{0};
    void RefreshOnlineDiff();
    void AcceptOnlineChanges();
    // 反方向：把画布回退到进监视那一刻的基线（丢掉本地还没下发的改动）。
    // 与 Accept 成对 —— 只有"接受"没有"回退"，看完四色外圈就只能手工改回去。
    bool RejectOnlineChanges();
    int  OnlineDiffCount() const { return static_cast<int>(m_onlineDiff.size()); }
    bool HasOnlineBaseline() const { return m_onlineBaseValid; }
    // A-3: riders of the Above paint pass, per rung (insert cursor + diff rings).
    void DrawRungAboveDeco(PainterPtr Hcr, int rungIndex);
    void DrawOnlineDiffRings(PainterPtr Hcr, int rungFilter = -1);
    // ---- 书签/断点：表头侧栏标记（书签编号牌 / 断点圆点）----
    void DrawRungMarks(PainterPtr Hcr, int rung, const QRectF &headerRect);
    // 该梯级表头右缘有没有标记（打印保留区与绘制共用同一条判据）
    bool RungHasMarginMarks(int rung) const;
    // ---- B-4/B: element-level breakpoints and the current execution
    // position (CODESYS BreakPointList / ChangeExecutionPosition keyed by
    // the element). Both paint as flat backplates UNDER the elements
    // (LightCoral for a breakpoint, Yellow for the paused hit), matching the
    // CODESYS Z order: NWLNetworkCell paints them in its own Cell pass,
    // which GfxEdControl runs before the child element cells. So they ride
    // our Below layer. L may be null on the legacy path - the rect then
    // comes from the grid geometry (LeafPixelRect).
    void DrawRungDebugUnderlays(PainterPtr Hcr, int rungIndex,
                                const LdRungLayout *L);
    void DrawElemBpWalk(PainterPtr Hcr, const LdRungLayout *L, int which,
                        void *any, ElemLeaf *hit);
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
    // 裸指针安全由结构世代（paintEvent）+ ContainsLeaf 校验共同兜底，
    // 不在 MarkContentDirty 里误清（避免普通重绘吞掉选中态）。
    ElemLeaf *m_pinSelBox{nullptr};
    int       m_pinSelRow{-1};
    unsigned  m_pinSelStructGen{0};
    BOOL HasPinSelection() const { return m_pinSelRow >= 0 && m_pinSelBox != nullptr; }
    void ClearPinSelection() { m_pinSelBox = nullptr; m_pinSelRow = -1; }
    // 当前引脚引线选中的归属（HasPinSelection() 为真时才有意义）。画布只能
    // 拦住按键（Ctrl+K 的 ShortcutOverride），菜单/工具条/工具箱的"插入触点"
    // 走 MainControl::ProcessMenu，那里据此把同一选中态接到"BOOL 形参变
    // 喂养支路"上 —— 与 Ctrl+K 同一个手势、同一条模型路径。
    void GetPinSelection(ElemLeaf **box, int *row) const
        { *box = m_pinSelBox; *row = m_pinSelRow; }
    unsigned PinSelectionStructGen() const { return m_pinSelStructGen; }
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
    // ---- 喂养支路的叶：画出来的几何（点选 / 插入锚定）----
    // 喂养支路的行距是 INSN_PIN_PITCH(2)、登记格的行距是 POS_HEIGHT(3)，两者不同
    // 拍：支路的叶**画在**引脚行上、却**登记在** rung 行（cy/POS_HEIGHT 取整）。
    // 于是按登记格反查像素会落到相邻行上 —— 点画出来的符号选不中触点本人（用户：
    // "点击 contact，不会高亮"），点引线后的插入锚点也跑到上面的方块上（用户：
    // "点选线后，插入点不会和线一起"）。绘制期把每条腿的叶按**画出来的**像素另
    // 登记一份，点选/锚定/按住手势先查这张表 —— 与 m_wireSpans 同一口径（都是
    // "画出来的"几何，改版面时两处一起变）。
    struct FeedLeg {
        QRectF glyph;          // 符号本体（触点双杆框/线圈弧框；非符号类=整格带）
        QRectF cell;           // 整格（含左右引线；y 向 = 导线行 ±kFeedLegBandDy）
        qreal  rowY{0};        // 这条腿的导线 y（插入锚定的行参照）
        ElemLeaf *leaf{nullptr};
        int which{0};          // 显示矩阵里的类型码（补把手格时要连它一起写）
        // 登记格（SelectElement/FindSelected 的把手）。腿的引脚行距比矩阵元素行距
        // 细：像素整格落在登记格里才登记，错拍（引脚行落在格中间）或撞上主线元件
        // 的格一律先记 -1，收线画完后由喂养分支在行尾空白里补一个空位（见 DrawLeaf
        // 的 legCellAligned 与"补格"）。
        int gx{-1}, gy{-1};
    };
    std::vector<FeedLeg> m_feedLegs;
    void NoteFeedLeg(ElemLeaf *leaf, int which, int gx, int gy,
                     qreal xStartC, int rowC, qreal xEndC);
    // p 处喂养支路画出来的叶：命中给出叶与它的登记格，onGlyph 报告 p 是否落在符号
    // 本体上（本体＝选元件、本体外的引线＝选线，与普通格同一口径）；glyph 非空时
    // 给出本体框（左右插入侧按它的中线判，与 BoxClickSide 同口径）。
    BOOL FeedLegAt(const QPointF &p, ElemLeaf **leaf, int *gx, int *gy,
                   BOOL *onGlyph, QRectF *glyph = nullptr) const;
    // 腿带（符号本体以外）上的一点 → 这条腿走线上的取样点（沿本腿导线行吸附到
    // 最近一枚登记段）。腿带比走线像素宽：点在引线端头外侧/腿带上下沿时
    // WireSpanAt 够不着，但用户点的就是这条线（选线/起手拉线都按它判）。
    BOOL FeedLegWireSample(const QPointF &p, QPointF *out) const;
    // 叶是不是喂养腿画出来的（是则给出它的命中几何；登记格只是把手，不等于画在
    // 的位置 —— 见 FeedLeg）。标记/预览/本体框要按画出来的几何走的地方都用它。
    const FeedLeg *FeedLegOf(const ElemLeaf *leaf) const;
    // (gx,gy) 是不是某条喂养腿的"登记幽灵格"（腿里的叶画在引脚行、却登记在
    // 这一格）。那一格上没有它的像素：命中/锚定都不能认它，否则穿过这一格的
    // rung 走线永远点不到（见实现处的说明）。
    BOOL FeedLegPhantomCellAt(int gx, int gy) const;
    // ---- G6: feed-pin (pin piece) drag ----
    // CODESYS drags a box's pin connector cell onto another pin of the same
    // box to re-pin the input (NWLBoxConnectorCell.AcceptDropAt: same box,
    // same direction, different index). Our pin piece = the sliver where a
    // fed leg's wire meets the box frame (the leg cell's right end, outside
    // the glyph -- glyph presses stay element drags, mid-line presses stay
    // wire drags). Grab -> drag -> drop lands through MainControl::DropFeedOnPin.
    BOOL GrabFeedPinPiece(const QPointF &p);   // press routing: fills the drag state
    void UpdateFeedPinDrag(const QPoint &p);   // hover: pick the target row
    void DrawFeedPinDrag(PainterPtr Hcr);      // overlay: candidates + ghost
    qreal FeedPinRowY(const ElemLeaf *box, int row) const;  // pin row -> content px
                      // （拉长方块的显示行先查 FeedBoxDisplayRow 再套 DrawLineF 式）
    bool   m_feedPinPress{false};      // pressed the pin piece (below the drag threshold)
    bool   m_feedPinDrag{false};       // armed: past the drag threshold
    QPoint m_feedPinPressPos;
    ElemLeaf *m_feedPinBox{nullptr};   // the fed box (no edits mid-drag: stays valid)
    int    m_feedPinBoxWhich{0};
    int    m_feedPinFromRow{-1};       // fed row the grabbed piece belongs to
    int    m_feedPinToRow{-1};         // hovered target row (-1 = none)
    bool   m_feedPinValid{false};
    bool   m_feedPinSelfHit{false};    // hovering the source row (drop = no-op)
    qreal  m_feedPinEdgePx{0};         // box frame edge (content px, from the leg cell)
    int    m_feedPinCy0{0};            // char row of the box's first matrix row
    int    m_feedPinRows[8];           // candidate feedable input rows (BoxBitInputPins)
    int    m_feedPinRowN{0};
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
    void ClearWireSelection(){ m_wireSelActive = false; ClearPinSelection(); }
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
    // ---- CODESYS NWLTextCell：画布文字单元的就地编辑 + 「…」输入助手 ----
    // 与 CODESYS 同构：一套**统一文本单元**挂在五个位置上 ——
    //   ① 盒类型名（kind 0）② 盒实例名（kind 1）
    //   ③ 输入引脚实参（kind 2）④ 输出引脚目标（kind 3）
    //   ⑤ 触点/线圈操作数名（kind 4，符号上方那行文字）
    // 交互（NWLTextCell.OnClick）：点一下＝选中（Selected，粉底 247,226,234），
    // 已选中的再点一下＝BeginEdit —— 浮出编辑面板：宽度 = 单元宽 + 按钮宽 +
    // 6*zoom，右端一枚 "..." 按钮（ST_BUTTONTEXT），点它发起输入助手；Enter
    // 提交、Esc 取消、失焦提交。引脚**名**（Cmd/Run 这些形参名）不是单元 ——
    // CODESYS 里它们是 NWLUnselectableTextCell，只读；可编的是实参值。
    // 能量行（行 0 = EN/ENO、IN/CU）不登记：CODESYS 里那一行是梯级连接行。
    struct TextCellHit {
        QRectF r;        // 内容像素命中区（引脚行含框外实参方块）
        // 贴身命中区：**文字/实参方块真的画在哪儿**（不带"好点中"的加宽）。密集
        // 版面下（并联腿、贴得很近的两级方块）上一格的实例名/类型名命中带会压到
        // 本格的实参方块上 —— 反查优先给"贴身命中"的那一个，避免点着 T#5ms 的
        // 方块却开出一个不相干的名字格。空矩形 = 退化为 r（旧口径）。
        QRectF h;
        ElemLeaf *box;
        int kind;        // 0 = 类型名, 1 = 实例名, 2 = 输入实参, 3 = 输出目标,
                         // 4 = 触点/线圈操作数名
        int idx;         // kind 2/3：引脚行号（InsnBoxSpec 的 ins/outs 下标）
        QString formal;  // kind 2/3：形参名（ST_CALL 写回 mapping 按它定位）
        QString text;    // 当前可编文本（编辑框初值）
    };
    std::vector<TextCellHit> m_textCells;    // 每次绘制重建（append-only + 截断）
    // 选中态按 (box, kind, idx) 存而不是登记表下标：登记表每帧重建，下标会漂
    ElemLeaf *m_textSelBox{nullptr};
    int      m_textSelKind{-1};
    int      m_textSelIdx{-1};
    // 这一枪按在文字单元上：点选/进编辑在**按下**时就定了，松手不许再落到
    // "选元件/选线"那条路上（否则点一格实参会顺手选中那条引脚线、点实例名
    // 会选中整个盒）。与 m_inputDragPress 同一个套路：按下置位、松手自收。
    bool     m_textCellPress{false};
    // 画布向外部拖出（CODESYS NWLEditor 文本单元拖到监视表/其它编辑器）：
    // 按在文字单元（非类型名）或在线/Alt 元件操作数上，拖动过阈值后起 QDrag。
    bool     m_outDragPress{false};
    QPoint   m_outDragPressPos{-1, -1};
    QString  m_outDragText;
    // 就地编辑面板：编辑框 + 自动补全 + "..." 按钮（都是本 widget 的子控件，浮在画布上）
    QLineEdit        *m_textEdit{nullptr};
    QToolButton      *m_textEditBtn{nullptr};
    QCompleter       *m_textCompleter{nullptr};
    QStringListModel *m_textCompleterModel{nullptr};
    ElemLeaf *m_textEditBox{nullptr};
    int      m_textEditKind{-1};
    int      m_textEditIdx{-1};
    QString  m_textEditFormal;    // 形参名（kind 2/3 写回 mapping 用）
    QString  m_textEditOrig;      // 取消用：进入编辑时的原文
    // A copy of the currently edited cell's registry entry: when the commit is blocked by the symbol
    // gate, the panel is pulled back to the SAME cell (the registry rebuilds every frame; don't keep a
    // reference into it).
    TextCellHit m_textEditCell{};
    // 正在调输入助手（"..." 的那一下）：助手是模态窗，它一开焦点就离开编辑框，
    // 会撞上 eventFilter 的"失焦即提交"——那一下提交会把面板收掉，助手选完的
    // 值再也没处落。CODESYS 靠面板 GotFocus 把焦点弹回编辑框躲开这回事
    // （NWLTextCell.OnPanelGotFocus :780），这里用标志位等价表达。
    bool     m_textAsstBusy{false};
    // 悬停高亮（NWLTextCell.OnPaintCellLayer：CellUnderMouse → LightGray 底）
    ElemLeaf *m_textHoverBox{nullptr};
    int      m_textHoverKind{-1};
    int      m_textHoverIdx{-1};
    bool     m_textHoverSet{false};
    // 批DN：拖放操作数命中盒体/指令引脚或实例名文本格时的高亮与落点缓存
    bool        m_dropTextHit{false};
    TextCellHit m_dropTextCell{};
    const TextCellHit *TextCellAt(const QPointF &p) const;
    const TextCellHit *TextCellForSel() const;        // 当前选中态对应的登记项
    bool  TextCellSame(const TextCellHit &h) const;   // 与当前选中态同单元？
    void  SelectTextCell(const TextCellHit &h);
    void  ClearTextCellSel();
    void  BeginTextCellEdit(const TextCellHit &h);
    void  CommitTextCellEdit();
    void  AbortTextCellEdit();
    void  EndTextCellEdit(bool commit);
    void  InvokeTextCellAssistant();      // "..." → 输入助手（按 kind 选分类）
    void  DrawTextCellSelection(PainterPtr Hcr);   // 选中/悬停底（覆盖层）
    void  UpdateTextCellHover(const QPoint &viewportPt);   // 悬停单元变化时重绘
    bool  textCellEditing() const { return m_textEditBox != nullptr; }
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
    // 打印分幅的内容保留区（**内容坐标**，与绘制同一份几何）：元件外接框、
    // 画出来的走线、梯级表头/注释的实际文字框。调用方负责缩放到导出位图像素
    //（ToWidget × devicePixelRatio）。空表 = 还没绘制过 / 没有内容。
    // CODESYS PrintAvoidElementsCut 按元素排切线；LD 此前只能退回像素探针。
    QVector<QRect> ContentKeepOutRects() const;
    // 原地编辑表头文字（forComment=TRUE 编辑网络注释）
    void StartRungTextEdit(int rung, BOOL forComment);
    void CommitRungTextEdit();
    void AbortRungTextEdit();
    bool eventFilter(QObject *watched, QEvent *event) override;
    QLineEdit *m_rungEdit{nullptr};
    int m_rungEditIdx{-1};      // 正在编辑的梯级；-1 表示没有
    BOOL m_rungEditIsComment{false};
    // 开编时的结构世代：MarkContentDirty 只在"模型整棵换过"时才收起编辑框
    //（普通内容脏化 / 外观更新不许把正在输入的段名吞掉）
    int m_rungEditStructGen{-1};
    QFont m_rungHdrFont;        // 每次绘制时从画表头的 painter 抄下，原地编辑框同字体
    QFont m_textCellFont;       // 同上：指令盒文字单元的就地编辑框用这一份字体
    QSet<QString> m_undeclared; // 未声明的操作数名（小写）
    bool  m_wireDragging{false};   // 已越过拖动阈值，正在拉线
    bool  m_wireValid{false};      // 当前落点可连接（预览着色用）
    bool  m_wireWireMode{false};   // 按在导线/空白上：只能拉出新支路
    bool  m_wireCurBad{false};     // 拉线当前落点被模型拒绝（G1 禁落光标）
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
    void DrawSelectedBand(QPainter *Hcr, const QRectF &r, qreal radius = 0.0);
    int GetColsAvailable()const{return ColsAvailable;}
    void SelectedAfterNextPaint(int x,int y);
    void ScrollSelectedIntoViewAfterNextPaintOn(){ScrollSelectedIntoViewAfterNextPaint=true;}
    void SetTimer(QWidget* hWid, UINT  nIDEvent, UINT uElapse);
    BOOL KillTimer(QWidget* hWid, UINT uIDEvent);
    int GetSimulateTimer()const{return SimulateTimer;}
private:
    // 喂养支路绘制态：当前画的是哪条腿的引脚行（0 = 能量行），-1 = 不在喂养腿里。
    // DrawLeafBody 据此把"画出来的"几何登记进 m_feedLegs（行距与登记格不同拍，
    // 见上面 FeedLeg 的说明）。
    int m_feedLegRow{-1};
    // 车道分配基线（字符行）：串联循环在为每个子项调用前设置 —— 本串联里前面
    // 兄弟占掉的字符行之下，才是下一个喂养并联的车道可占区（CODESYS 形：车道
    // 永远从母线起笔，行不够就往下叠，绝不横穿前置方块、也不从 SET 进线分接）。
    // CountHeightOfElement 与 DrawElement 的串联循环都推进它；喂养并联分支读完
    // 即作废（下一子项重设；画腿内容时临时清 0 —— 腿内容自成一个行空间）。
    int m_feedLaneBase{0};
    // 喂养方块引脚行重排（CODESYS 拉长方块 = 参考图 4）：喂养并联画被喂方块前，
    // 把每条腿的"引脚索引 → 显示行"写在这里（行单位 = **字符行**，即该腿的
    // 车道行；常规引脚的标称显示行 = 索引 × INSN_PIN_PITCH，由 FeedBoxDisplayRow
    // 兜底换算）。DrawInsnBox 据此把该引脚的引脚名/走线/实参方块改画到它的来线
    // 车道行上，盒底拉长到最低引脚显示行 —— 支路收线水平段与引脚引线同 y 直插
    //（BoxTreePainter.cs:4895-4923：引脚名 Y = 来线子树版面 Y；
    // :4267-4288 盒高 = 引脚组外接框 + 表头）。N=0 = 常规方块（引脚行 = 索引）。
    int m_feedStretchN{0};
    int m_feedStretchIdx[LD_FEED_MAX_LEGS]{};
    int m_feedStretchVal[LD_FEED_MAX_LEGS]{};
    // 拉长方块的整框命中矩形（绘制时登记，内容坐标）：拉长段落在显示矩阵登记行
    // 之外，点框体选中/双击编辑要按像素命中表反查（点载体行为见 mousePress/
    // mouseDoubleClick 的 FedBoxBodyAt 分支）。
    std::vector<std::pair<QRectF, ElemLeaf *>> m_fedBoxBody;
    const std::pair<QRectF, ElemLeaf *> *FedBoxBodyAt(const QPointF &p) const;
    // 拉长方块的引脚显示行（绘制时登记，跨帧留存）：G6 喂养引脚拖拽发生在落笔
    // 之后的事件里，而 m_feedStretch* 是落笔期瞬态、画完即清 —— 绘制时把同一份
    // 映射抄存一份给鼠标期反查（候选菱形/命中带 y 要落在引脚**画出来的**行上）。
    // append-only + 截断，与其它登记表同纪律；反查取最近一条。
    struct FeedBoxRows {
        ElemLeaf *box;
        int n;
        int idx[LD_FEED_MAX_LEGS];
        int val[LD_FEED_MAX_LEGS];
    };
    std::vector<FeedBoxRows> m_feedBoxRows;
    int FeedBoxDisplayRow(const ElemLeaf *box, int pinRow) const;
    int CountWidthOfElement(int which, void *elem, int soFar);
    void NormText(PainterPtr Hcr);
    void EmphText(PainterPtr Hcr);
    void NameText(PainterPtr Hcr,bool powered);
    void BodyText(PainterPtr Hcr,bool powered);
    void PoweredText(PainterPtr Hcr, BOOL powered);
    void CenterWithSpaces(PainterPtr Hcr, int cx, int cy, const char *str, BOOL powered,
        BOOL isName, int nameYOffset = 0);
    void DrawComments(PainterPtr Hcr, int cx, int cy, const char *str, BOOL powered,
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
    // Wire stroke width tiers (CODESYS PaintObjects.GetAnyPen): offline 1px,
    // online-monitored (sim colours) 3px; the 2px "P" tier is our bus rect.
    qreal WireStrokeWidth(const QColor &c) const;
    // One wire segment through the width tier; caller pen restored afterwards.
    void StrokeWireLine(PainterPtr Hcr, const QLineF &ln);
    void DrawLineNoSpan(PainterPtr Hcr, qreal sx, qreal sy, qreal dx, qreal dy);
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
    // physW = 该方块占用的物理宽度（字符）= 它覆盖的各逻辑列的物理宽度之和（可变
    // 列宽表给出，见下），不小于框按内容实际需要的宽度（InsnBoxPhysWidth）。
    void DrawInsnBox(PainterPtr Hcr, int cx, int cy, int which, ElemLeaf *leaf,
        BOOL poweredBefore, BOOL poweredAfter, int physW);
    // 指令盒按内容实际需要的物理宽度（字符，夹到 [POS_WIDTH+1, InsnBoxCols*POS_WIDTH]）：
    // 框左缘让位 + 框内容 + 出线/值方块，与 DrawInsnBox 同源。只用于梯级量宽
    // （MeasureRungCols），与是否被视口裁剪无关。
    int InsnBoxPhysWidth(PainterPtr Hcr, int which, ElemLeaf *leaf, int cx, int cols);

    // ---- 可变列宽布局（任意深度的指令盒按内容收窄）----
    // 逻辑列 = 显示矩阵的 gx，一格登记宽 POS_WIDTH 字符；物理上每列宽度可小于它。
    // 画梯级之前先量一遍（MeasureRungCols）：非方块元素的列恒为整格；被方块覆盖、
    // 又没有非方块元素占着的列，缩到刚好够覆盖它的各方块（各行共用同一张表，所以
    // 并联支路里的方块也能收紧而不破坏列对齐）。表放在 m_curCols：每列的物理字符
    // 起点。画的时候 cx 始终落在某列起点上，逻辑列 = LogicalColAt(cx)。
    bool m_useColTable{false};                       // 梯级绘制中才用表，其余按恒等
    int m_curCols[DISPLAY_MATRIX_X_SIZE + 1];
    int ColStart(int g) const;                       // 逻辑列 g 的物理字符起点
    int LogicalColAt(int cx) const;                  // 物理字符 → 逻辑列
    // 点指令盒 → 插入侧：按画出来的**框**中线切左右（登记格中心不适用：框左缘
    // 为框外实参方块让位后右移几字符，按格判点框左沿也会插到框后面）。非方块返回
    // SELECTED_NONE，调用方保持原状态。
    int BoxClickSide(ElemLeaf *leaf, int which, qreal x);
    // 点击落点归一：选中项是指令盒时按框中线重算插入侧（见 BoxClickSide）
    void NormalizeBoxClickSide(const QPoint &at);
    struct BoxReq { int col; int cells; int w; };
    void MeasureElementCols(PainterPtr Hcr, int which, void *elem, int col,
        std::vector<BoxReq> &boxes, std::vector<char> &fixed);
    void MeasureRungCols(PainterPtr Hcr, ElemSubcktSeries *rung);
    void CommitRungColMap(int gyBegin, int gyEnd);
    // 逻辑列 → 内容像素的格矩形（过梯级的可变列宽表）
    QRect CellRectPx(int gx, int gy) const;
    // 上一个指令方块的右缘 px（框外输入实参避让前一方块框内文本用；-1=无）
    qreal m_lastInsnBoxRight{ -1.0 };
    // 最近一次画的指令盒的"插入点刻线（右）"像素 x（框右缘 + 出线端）。
    // DrawElement 在该盒被选中时才取用；<0 表示无（回退登记格右缘）。
    qreal m_boxInsRightPx{ -1.0 };
    qreal m_selInsRightPx{ -1.0 };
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
