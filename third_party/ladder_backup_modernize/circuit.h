#ifndef CIRCUIT_H
#define CIRCUIT_H
#include "ldmicro.h"
#include "export.h"
#include <QJsonObject>
#define MAX_LEVELS_UNDO 32
class Simulate;
typedef struct ProgramStackTag {
    PlcProgram prog[MAX_LEVELS_UNDO];
    struct {
        int gx;
        int gy;
    } cursor[MAX_LEVELS_UNDO];
    int write;
    int count;
} ProgramStack;

typedef struct UndoStackTag{
    ProgramStack undo{};
    ProgramStack redo{};
} UndoStack;
class IOList;
// LD_EXPORT：编辑器（ladderEditor）经 DLL 直接使用 Circuit（新建/序列化）
class LD_EXPORT Circuit:public QObject
{
    Q_OBJECT
private:
    ElemLeaf *Selected{nullptr};
    int SelectedWhich{0};
    BOOL CanInsertEnd{false};
    BOOL CanInsertOther{false};
    BOOL CanInsertComment{false};
    PlcProgram* _plc{nullptr};
    QJsonObject _comments;
    UndoStack _undo;
    ElemLeaf* DisplayMatrix[DISPLAY_MATRIX_X_SIZE][DISPLAY_MATRIX_Y_SIZE];
    int DisplayMatrixWhich[DISPLAY_MATRIX_X_SIZE][DISPLAY_MATRIX_Y_SIZE];
    ElemLeaf DisplayMatrixFiller;
    QJsonObject _rungBuffer;
    QJsonObject _selectBuffer;
    bool _isShift{false};
public:
    Circuit(PlcProgram* plc);
    ~Circuit()=default;
    decltype(DisplayMatrix)& GetDisplayMatrix(){return DisplayMatrix;}
    decltype(DisplayMatrixWhich)& GetDisplayMatrixWhich(){return DisplayMatrixWhich; }
    QJsonObject GetComments()const{return _comments;}
    void SetComments(const QJsonObject& comments){_comments=comments;}
    ElemLeaf* GetDisplayMatrixFiller(){return &DisplayMatrixFiller;}
    ElemLeaf* GetSelected()const{return Selected;}
    ElemLeaf *AllocLeaf(void);
    ElemSubcktSeries *AllocSubcktSeries(void);
    ElemSubcktParallel *AllocSubcktParallel(void);
    BOOL AddLeafWorker(int which, void *any,int pwhich,void* pany,int pindex,int newWhich, ElemLeaf *newElem);
    BOOL AddLeaf(int newWhich, ElemLeaf *newElem);
    void AddComment(char *str);
    void AddContact(void);
    void AddContactNeg(void);
    void AddContactRising(void);
    void AddContactFalling(void);
    void AddCoil(void);
    void AddCoilNeg(void);
    void AddCoilSet(void);
    void AddCoilRes(void);
    void AddTimer(int which);
    void AddEmpty(int which);
    void AddReset(void);
    void AddShiftRegister(void);
    void AddLookUpTable(void);
    void AddMove(void);
    void AddMath(int which);
    void AddCmp(int which);
    void AddRange();
    void AddCounter(int which);
    void AddServo(int which);
    void AddStCall(void);
    void DeleteSelectedFromProgram(void);
    void FreeCircuit(int which, void *any);
    void FreeEntireProgram(void);
    int RungContainingSelected(void);
    void DeleteSelectedRung(void);
    void InsertRung(BOOL afterCursor);
    void PushRungDown(void);
    void PushRungUp(void);
    void NewProgram(void);
    BOOL ItemIsLastInCircuit(ElemLeaf *item);
    void UndoRemember(void);
    void UndoUndo(void);
    void UndoRedo(void);
    void UndoFlush(void);
    BOOL CanUndo(void);
    BOOL CanRedo(void);
    void SelectElement(int gx, int gy, int state);
    void MoveCursorKeyboard(int keyCode);
    void MoveCursorMouseClick(int x, int y,int core);
    BOOL MoveCursorTopLeft(void);
    void EditElementMouseDoubleclick(int x, int y,Simulate* sim);
    void EditSelectedElement(void);
    void MakeResetOnlySelected(void);
    void MakeSetOnlySelected(void);
    void MakeNormalSelected(void);
    void MakeRisingSelected(void);
    void MakeFallingSelected(void);
    void NegateSelected(void);
    void ForgetFromGrid(void *p);
    void ForgetEverything(void);
    void WhatCanWeDoFromCursorAndTopology(void);
    BOOL FindSelected(int *gx, int *gy);
    void MoveCursorNear(int gx, int gy);
    BOOL LoadProjectFromFile(char *filename,IOList* ioList);
    BOOL SaveProjectToFile(char *filename,IOList* ioList);
    BOOL LoadProjectFromBuffer(const QJsonObject& arr);
    BOOL SaveProjectToBuffer(QJsonObject& arr);
    void CopyElement();
    void MoveElement();
    void PasteElement();
    void CopyRung();
    void MoveRung();
    void PasteRung();
    void SetShift(bool shift){_isShift=shift;}
Q_SIGNALS:
    void ScrollSelectedIntoViewAfterNext();
    void SelectedGxAfterNext(int x,int y);
    void EnabledMenu(BOOL canNegate, BOOL canNormal, BOOL canRising,BOOL canFalling,
                         BOOL canResetOnly,BOOL canSetOnly, BOOL canDelete, BOOL canInsertEnd,
                         BOOL canInsertOther,BOOL canPushDown, BOOL canPushUp, BOOL canInsertComment);
    void UndoEnabled(BOOL undoEnabled, BOOL redoEnabled,BOOL update);
private:
    BOOL CollapseUnnecessarySubckts(int which, void *any);
    BOOL DeleteSelectedFromSubckt(int which, void *any);
    BOOL ContainsElem(int which, void *any, ElemLeaf *seek);
    ElemSubcktSeries *AllocEmptyRung(void);
    void LastInCircuit(int which, void *any, ElemLeaf *seek,
        BOOL *found, BOOL *andItemAfter);
    BOOL ContainsWhich(int which, void *any, int seek1, int seek2, int seek3);
    void *DeepCopy(int which, void *any);
    void EmptyProgramStack(ProgramStack *ps);
    void PushProgramStack(ProgramStack *ps, BOOL deepCopy);
    void PopProgramStack(ProgramStack *ps);
    ElemSubcktParallel* LoadParallelFromFile(FILE *f);
    ElemSubcktSeries* LoadSeriesFromFile(FILE *f);
    ElemSubcktParallel* LoadParallelFromBuffer(const QJsonObject& obj);
    ElemSubcktSeries* LoadSeriesFromBuffer(const QJsonObject& obj);
    BOOL LoadLeafFromFile(char *line, void **any, int *which);
    BOOL LoadLeafFromBuffer(const QJsonObject& obj, void **any);
    void SaveElemToFile(FILE *f, int which, void *any, int depth);
    void SaveElemToBuffer(QJsonObject& arr,int which, void *any,int depth);
};

#endif // CIRCUIT_H
