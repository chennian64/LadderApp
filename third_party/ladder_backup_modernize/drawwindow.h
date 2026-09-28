#ifndef DRAWWINDOW_H
#define DRAWWINDOW_H
#include "ldmicro.h"
#include "maincontrols.h"
class DrawWidget : public QWidget
{
    Q_OBJECT
private:
    int ColsAvailable{0};
    BOOL SelectionActive{false};
    BOOL ThisHighlighted{false};
    MainControl* _control{nullptr};
    QRect Cursor;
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
    BOOL CursorDrawn{false};
    SyntaxHighlightingColours HighlightColours;
    QWidget*  CursorObject{nullptr};
    int CursorTimer{0};
    int SimulateTimer{0};
public:
    DrawWidget(MainControl* control,QWidget* parent=nullptr):
         QWidget(parent),_control(control){}
    ~DrawWidget();
    void keyPressEvent(QKeyEvent* event)override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void mouseReleaseEvent(QMouseEvent* event)override;
    void mouseDoubleClickEvent(QMouseEvent* event)override;
    int CountHeightOfElement(int which, void *elem);
    int ProgCountWidestRow(void);
    void VerticalWire(PainterPtr Hcr, int cx, int cy);
    BOOL DrawElement(PainterPtr Hcr, int which, void *elem,
        int *cx, int *cy, BOOL poweredBefore);
    void InitForDrawing();
    BOOL BlinkCursor(BOOL kill);
    int GetColsAvailable()const{return ColsAvailable;}
    void SelectedAfterNextPaint(int x,int y);
    void ScrollSelectedIntoViewAfterNextPaintOn(){ScrollSelectedIntoViewAfterNextPaint=true;}
    void SetTimer(QWidget* hWid, UINT  nIDEvent, UINT uElapse);
    BOOL KillTimer(QWidget* hWid, UINT uIDEvent);
    int GetCursorTimer()const{return CursorTimer;}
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
protected:
    void paintEvent(QPaintEvent *event)override;
    void timerEvent(QTimerEvent *event)override;
signals:

public slots:
};
#endif // DRAWWINDOW_H
