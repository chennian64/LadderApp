#ifndef DRAWWINDOW_H
#define DRAWWINDOW_H
#include "ldmicro.h"
#include "maincontrols.h"
#include <QImage>
#include <QPair>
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
    // 临时自检用：取当前离屏缓冲内容与它覆盖的内容坐标区
    QImage DebugBackBuffer(QRect *contentRectOut) const {
        if(contentRectOut) *contentRectOut = m_bufRect;
        return m_backBuf;
    }
    void keyReleaseEvent(QKeyEvent *event) override;
    void mousePressEvent(QMouseEvent* event)override;
    void mouseMoveEvent(QMouseEvent* event)override;
    void mouseReleaseEvent(QMouseEvent* event)override;
    void mouseDoubleClickEvent(QMouseEvent* event)override;
    // ---- 拉线连接（CODESYS 式拖拽并联）----
    void PosToGrid(const QPoint &p, int *gx, int *gy) const;
    void DrawWirePreview(PainterPtr Hcr);
    // 走线选中段高亮（CODESYS 式整段网络线着色）
    void DrawSelectedWire(PainterPtr Hcr);
    void ResetWireDrag();
    // ---- 走线段命中（CODESYS 式网络线选择）----
    // 绘制时按像素登记每一条画出来的水平走线，命中测试与高亮都以实际线段
    // 为准：相邻元件之间没有空闲栅格（线是画在元件格内的），按栅格判定会
    // 整段漏选；而元件符号处天然不画线，正好充当线段的边界。
    struct WireSpan { qreal y; qreal x0; qreal x1; };
    std::vector<WireSpan> m_wireSpans;
    QPointF m_wireSelPos;      // 选中段的取样点（每次绘制据此重算，结构变了自动失效）
    bool m_wireSelActive{false};
    void NoteWireSpan(qreal yPx, qreal x0, qreal x1);
    // 命中该行走线则返回 TRUE，out 给出向左右合并后的整段像素矩形
    BOOL WireSpanAt(const QPointF &p, QRectF *out) const;
    void SelectWireAt(const QPointF &p);
    void ClearWireSelection(){m_wireSelActive = false;}
    BOOL HasWireSelection()const{return m_wireSelActive;}
    // ---- 运行值芯片（仿真/在线监控，CODESYS 式黑底白字）----
    // 方块绘制时收集（引脚位置 + 值文本），paintEvent 末尾统一绘制，
    // 保证芯片盖在后继元件的导线之上
    void DrawValueChips(PainterPtr Hcr);
    std::vector<std::pair<QRectF, QString>> m_valueChips;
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
    QPoint m_wirePressPos;        // 按下像素位置（预览起点＝实际按下处）
    QPoint m_wireCurPx;           // 当前光标像素（预览终点＝实际光标处）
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
        BOOL isName);
    void DrawComments(PainterPtr Hcr, int cx, int cy, char *str, BOOL powered);
    // 未声明变量的红色波浪下划线（画布自绘，没有 QTextCharFormat 可用）
    void DrawUndeclaredUnderline(PainterPtr Hcr, int cx, int cy, const char *str);
    bool IsDarkCanvas() const;
    void CenterWithWiresWidth(PainterPtr Hcr, int cx, int cy,const char *str,
        BOOL before, BOOL after, int totalWidth,qreal offset=0.3);
    void CenterWithWires(PainterPtr Hcr, int cx, int cy, const char *str,
       BOOL before, BOOL after,qreal offset=0.3);
    BOOL DrawEndOfLine(PainterPtr Hcr, int which, ElemLeaf *leaf,
        int *cx, int *cy, BOOL poweredBefore);
    BOOL DrawLeaf(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
        BOOL poweredBefore);
    void DrawEndRung(PainterPtr Hcr, int cx, int cy);
    void DrawLine(PainterPtr Hcr, int sx, int sy, int dx,int dy);
    void DrawLineF(PainterPtr Hcr, qreal sx, qreal sy, qreal dx,qreal dy);
    void DrawChars(PainterPtr Hcr, int cx, int cy, const char *str,bool powered);
    int ScreenColsAvailable(void);
    int ScreenRowsAvailable(void);
    void SetSyntaxHighlightingColours(void);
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
