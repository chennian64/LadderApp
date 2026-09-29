#ifndef CIRCUIT_H
#define CIRCUIT_H
#include "ldmicro.h"
#include "export.h"
#include <QJsonObject>
constexpr int MAX_LEVELS_UNDO = 32;
class Simulate;
struct ProgramStack {
    PlcProgram prog[MAX_LEVELS_UNDO];
    struct {
        int gx;
        int gy;
    } cursor[MAX_LEVELS_UNDO];
    int write;
    int count;
};

struct UndoStack {
    ProgramStack undo{};
    ProgramStack redo{};
};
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
    void AddRs(void);
    void AddShiftRegister(void);
    void AddLookUpTable(void);
    void AddMove(void);
    void AddMath(int which);
    void AddCmp(int which);
    void AddRange();
    void AddCounter(int which);
    void AddServo(int which);
    void AddStCall(void);
    // 跳转/标签/返回（信捷指令树同名指令）：JMP/RET 为线圈类（梯级末端插入），
    // LBL 标签同样按末端插入（建议独占一个梯级）
    void AddJmp(void);
    void AddLbl(void);
    void AddRet(void);
    // 输入助手选定后落地：直接生成一个配置好的 ST_CALL 指令盒（实例名自动
    // 取 <POU小写>_<n>，形参映射按目录一次建齐；FB 走 $wf_ 喂养约定）
    BOOL AddStCallFromInfo(const StCallPouInfo& info);
    BOOL AddStCallInputBranch(void);
    void DeleteSelectedFromProgram(void);
    void FreeCircuit(int which, void *any);
    void FreeEntireProgram(void);
    int RungContainingSelected(void);
    // 梯级级命令：atRung>=0 时直接对该下标操作（网络右键菜单点谁作用谁，
    // 不依赖光标选中——折叠起来的梯级在显示矩阵里没有登记格）；
    // atRung<0 沿用"光标所在梯级"的旧语义。
    void DeleteSelectedRung(int atRung = -1);
    void InsertRung(BOOL afterCursor, int atRung = -1);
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
    // 框外实参方块（PT/PV、输出值/变量方块）双击：方块画在显示矩阵登记格之外，
    // 按格命不中；这里直接对给定叶元素定位锚格、选中并打开编辑对话框
    void EditLeafElement(ElemLeaf *leaf);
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
    void CopyRung(int atRung = -1);
    void MoveRung(int atRung = -1);
    void PasteRung(int atRung = -1);
    void SetShift(bool shift){_isShift=shift;}
    // ---- 网络（梯级）元数据：程序段名称 + 网络注释 + 折叠 ----
    const char *RungName(int i)const{ return RungMeta(i, true); }
    const char *RungComment(int i)const{ return RungMeta(i, false); }
    bool IsRungCollapsed(int i)const;
    bool IsRungCommentShown(int i)const;
    void SetRungName(int i, const char *name);
    void SetRungComment(int i, const char *text);
    void ToggleRungCollapsed(int i);
    void SetAllRungsCollapsed(bool yes);
    void ToggleRungCommentShown(int i);
    // 某梯级在屏幕上的表头是否被折叠（折叠时不画网络体，高度塌成表头行）
    int RungCount()const{ return _plc->numRungs; }

    // ---- 拉线连接（CODESYS 式：按住元件拖到另一元件，重构为并联支路）----
    enum {
        WIRE_OK = 0,      // 可以连接（或已连接成功）
        WIRE_INVALID,     // 无法定位/不可连接的元素（注释、占位等）或容量超限
        WIRE_SAME_ROW,    // 两元素已在同一能量行（隐式串联），无需拉线
        WIRE_CROSS_RUNG,  // 跨梯级，不允许拉线
    };
    // 显示矩阵 (gx,gy) 处可参与拉线连接的叶元素（排除空白/走线填充/注释/占位）
    ElemLeaf *ConnectableLeafAt(int gx, int gy);
    // 行 gy 中离 gx 最近的叶元素（按在导线上拉线时确定节点所属梯级；左优先）
    ElemLeaf *NearestLeafInRow(int gx, int gy);
    // 只做校验不改结构：返回 WIRE_* 代码
    int WireConnectProbe(ElemLeaf *src, ElemLeaf *dst);
    // 把 src 移动为 dst 的并联支路（above=TRUE 时 src 落在 dst 上方），返回 WIRE_* 代码
    int ConnectLeavesInParallel(ElemLeaf *src, ElemLeaf *dst, BOOL above);
    // 空白格落点：在同列上下找最近元件作并联锚点（先下后上取更近者），
    // 须与 src 同梯级；返回 WIRE_*，成功时给出锚点与新支路方位
    int WireAnchorForCell(ElemLeaf *src, int gx, int gy,
        ElemLeaf **pAnchor, BOOL *pAbove);
    // 在锚点元件旁挂一条新触点支路（默认常开触点 X1，与工具箱插入一致）
    int AddContactBranchAt(ElemLeaf *anchor, BOOL above);
    // 在锚点元件旁挂一条纯短接支路（ELEM_SHORT，即 CODESYS 式"拉一条网络线"）
    int AddShortBranchAt(ElemLeaf *anchor, BOOL above);
    // 网络菜单"插入分支/在上面插入分支/插入并联上下触点"：以光标选中的元件为
    // 锚点插一条并联触点支路（negated=TRUE 为常闭）；返回 WIRE_* 代码
    int InsertBranchHere(BOOL above, BOOL negated);
    // 选中的 ST_CALL：按 ST 目录里当前的形参表刷新映射（补齐新形参、剔除已
    // 不存在的形参），以及剔除实参为空的映射项。返回改动条数，-1 表示不适用
    int UpdateStCallParams();
    int PruneStCallParams();
    // 光标选中元件的操作数名（触点/线圈/定时器…）；无选中或该类型没有操作数
    // 返回 FALSEQ
    BOOL SelectedOperandName(char *out, size_t cap);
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
    // 查找叶 seek 所在的直接父串联电路及下标（结构变换用）
    BOOL FindParentSeriesOf(int which, void *any, ElemLeaf *seek,
        ElemSubcktSeries **ps, int *pindex);
    ElemSubcktSeries *AllocEmptyRung(void);
    // 取梯级元数据字符串（name=true 取程序段名称，false 取网络注释）；越界返回空串
    const char *RungMeta(int i, bool name)const;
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
    // 定位叶元素：所在梯级 + 直接父容器（串联/并联子电路）+ 下标 + 叶类型
    BOOL LocateLeaf(ElemLeaf *seek, int *pRung, int *pParentWhich,
        void **pParent, int *pIndex, int *pWhich);
    BOOL LocateLeafIn(int which, void *any, ElemLeaf *seek, int *pParentWhich,
        void **pParent, int *pIndex, int *pWhich);
    // 叶元素在显示矩阵中的锚点（最上、最左的登记格）
    BOOL FindLeafAnchor(ElemLeaf *seek, int *gx, int *gy);
    // 把 newLeaf 插为 dst 的并联支路并选中它（ConnectLeavesInParallel 与
    // AddContactBranchAt 共用的收尾步骤；必要时先收拢 dst 父链）
    BOOL InsertAsParallelTo(ElemLeaf *newLeaf, int newWhich, ElemLeaf *dst,
        BOOL above);
    void SaveElemToFile(FILE *f, int which, void *any, int depth);
    void SaveElemToBuffer(QJsonObject& arr,int which, void *any,int depth);
};

#endif // CIRCUIT_H
