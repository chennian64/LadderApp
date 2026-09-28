#ifndef DRAWWINDOW_H
#define DRAWWINDOW_H
#include "ldmicro.h"
#include "maincontrols.h"
#include <QPair>
#include <QRect>
#include <QRectF>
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
public:
    DrawWidget(MainControl* control,QWidget* parent=nullptr):
         QWidget(parent),_control(control){}
    ~DrawWidget();
    void keyPressEvent(QKeyEvent* event)override;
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
    // 某梯级表头标题行的可点区域（该梯级尚未绘制过则为空矩形）
    QRect RungNameRect(int rung) const {
        for(const RungHeader &rh : m_rungHeaders)
            if(rh.rung == rung) return rh.nameRect;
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
signals:

public slots:
};
#endif // DRAWWINDOW_H
