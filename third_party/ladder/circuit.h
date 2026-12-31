#ifndef CIRCUIT_H
#define CIRCUIT_H
#include "ldmicro.h"
#include "export.h"
#include "ldneighbor.h"
#include <QJsonObject>
#include <map>
#include <string>
#include <vector>
// 撤销深度：每级是**整程序深拷贝快照**（PlcProgram 内嵌定长体，实测 ~70KB/级），
// undo/redo 各一条栈，所以每个 LD 页常驻 ≈ 2 × N × 70KB。32 级（老值）≈4.5MB/页、
// 64 级 ≈9MB/页、128 级 ≈18MB/页。取 64：比老值翻倍、内存仍是"每页个位数 MB"，
// 多开几个 LD 页也不会把地址空间吃掉（快照拷贝是 O(1) 于级数，与深度无关）。
constexpr int MAX_LEVELS_UNDO = 64;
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
// 批BO：断点身份。key = "R<1起的梯级号>"（梯级级）或 "R<级>/<容器下标链>"（元件级），
// 下标链的约定与 Circuit::SelectElementByPath 的读侧逐字一致（每一层记 contents[]
// 里的槽号，槽号含占位/注释这些不产码的空位，所以两边不用各自数"第几个元件"）。
// 只数**真实元件**（IsRealLeafKind 同口径：占位/填充/注释没有自己的 Op，不配身份）。
struct LdBpKey {
    std::string key;
    int rung;            // 0 起的梯级下标（key 里写的是 1 起）
    ElemLeaf *leaf;      // 梯级级条目 = nullptr
};
// 全程序的 key 表（梯级级每级一条 + 每枚真实元件一条），顺序 = 深度优先。
// 产码侧用它给每条 Op 标归属、画布侧用它列"已打点"清单，宿主只搬运字符串。
// LD_EXPORT：判据（ld_canvas_test）与宿主都直连 ladder.dll 用它，自由函数不像
// Circuit 那样整类导出，不标就是 LNK2019。
LD_EXPORT void LdCollectBreakpointKeys(PlcProgram *plc, std::vector<LdBpKey> *out);
// LD_EXPORT：编辑器（ladderEditor）经 DLL 直接使用 Circuit（新建/序列化）
class LD_EXPORT Circuit:public QObject
{
    Q_OBJECT
private:
    ElemLeaf *Selected{nullptr};
    int SelectedWhich{0};
    // AddLeaf 最近一次实际落进树里的叶（占位符替换分支里是占位符原本那个叶，
    // 不是传进去的 newElem —— 那个当场就释放了）。PasteElement 用它把"落进去
    // 的是谁"回给调用方；失败/未插入时为 nullptr。
    ElemLeaf *_lastAddedLeaf{nullptr};
    // 框选多选：主选中之外的附加选中项（键为叶元素，值为其类型码）。
    // 渲染/删除都按"主选中 + 本表"取并集；单选落地（SelectElement）、
    // 清矩阵（ForgetEverything）与元素释放（ForgetFromGrid）时同步清理。
    std::map<ElemLeaf*, int> MultiSel;
    BOOL CanInsertEnd{false};
    BOOL CanInsertOther{false};
    BOOL CanInsertComment{false};
    PlcProgram* _plc{nullptr};
    QJsonObject _comments;
    // 结构世代：整程序重建（FreeEntireProgram / PopProgramStack）时自增。
    // 那些路径会释放并重建全部节点，而分配器常把同尺寸的块复用回**同一地址** ——
    // 此时绘制侧"rung 指针比较"（LdRungLayout::key）与"内容深度指纹"都会看起来
    // 没变，按级缓存的布局被误命中，落笔期拿到的 cell.leaf / cell.parallel 即是
    // 悬垂指针（读到堆上他人数据里"看起来合理"的 count/载荷，版面据此算错）。
    // DrawWidget::LayoutEpoch 把它混进哈希：一代只作废一次布局缓存。
    unsigned _structGen{0};
    // 内容修改版本号（供宿主 pollLadder 空闲短路：无编辑时 O(1) 跳过全量 JSON 序列化；
    // 断点切换不递增，维持"设断点不标脏"口径）。
    uint64_t _editGen{1};
    UndoStack _undo;
    ElemLeaf* DisplayMatrix[DISPLAY_MATRIX_X_SIZE][DISPLAY_MATRIX_Y_SIZE];
    int DisplayMatrixWhich[DISPLAY_MATRIX_X_SIZE][DISPLAY_MATRIX_Y_SIZE];
    ElemLeaf DisplayMatrixFiller;
    // 可变列宽：逻辑列（显示矩阵的 gx）→ 物理字符起点。每个显示行一份：同一梯级
    // 的所有行共享一份（绘制期由 DrawWidget 提交）。顶层指令盒按内容收窄后，
    // 它后面的元件物理上左移，逻辑列号不变 —— 命中/选中/插入都认逻辑列，只有
    // "格 ↔ 像素" 的换算要过这张表。缺省 = 恒等（gx*POS_WIDTH）。
    int ColPhys[DISPLAY_MATRIX_Y_SIZE][DISPLAY_MATRIX_X_SIZE + 1];
    // 剪贴板是进程级共享的（CODESYS 语义：网络/元件可跨 POU 复制粘贴）：
    // 每个 LD 页一个 Circuit 实例，buffer 若是实例成员，A 页复制 B 页粘贴
    // 就是空操作。存的是序列化 JSON 副本，跨页/跨工程粘贴都安全（重名由
    // RenameConflictingNames 在落地前改号）。
    static QJsonObject _rungBuffer;
    static QJsonObject _selectBuffer;
    // 挂起的定位请求（见 RequestSelectByPath）：-1 = 没有
    int _pendSelRung{-1};
    std::string _pendSelPath;
    bool _isShift{false};
public:
    Circuit(PlcProgram* plc);
    ~Circuit()=default;
    decltype(DisplayMatrix)& GetDisplayMatrix(){return DisplayMatrix;}
    const decltype(DisplayMatrix)& GetDisplayMatrix() const {return DisplayMatrix;}
    decltype(DisplayMatrixWhich)& GetDisplayMatrixWhich(){return DisplayMatrixWhich; }
    const decltype(DisplayMatrixWhich)& GetDisplayMatrixWhich() const
        {return DisplayMatrixWhich; }
    QJsonObject GetComments()const{return _comments;}
    void SetComments(const QJsonObject& comments){ _comments = comments; BumpEditGen(); }
    ElemLeaf* GetDisplayMatrixFiller(){return &DisplayMatrixFiller;}
    // ---- 可变列宽的格↔像素换算（内容坐标；字符 = FONT_WIDTH 像素）----
    void ResetColPhys();                                   // 全表恢复恒等
    // 提交一个梯级的列表：cols[0..DISPLAY_MATRIX_X_SIZE] 为各逻辑列的物理字符起点
    void SetColPhysRows(int gyBegin, int gyEnd, const int *cols);
    int ColPhysChar(int gx, int gy) const;                 // 逻辑列 gx 的物理字符起点
    int CellLeftPx(int gx, int gy) const;                  // 格左缘像素
    int CellWidthPx(int gx, int gy) const;                 // 格宽像素
    int GxAtPx(int x, int gy) const;                       // 像素 → 逻辑列（可为负/越界）
    ElemLeaf* GetSelected()const{return Selected;}
    // 插入闸门只读出口（WhatCanWeDoFromCursorAndTopology 算出）。
    // CanInsertOther = 光标右侧能接后续元件（CODESYS 式功能块串接就靠它）；
    // CanInsertEnd   = 这个落点能放"末端元件"（线圈/JMP/RET 一类）。
    // 自检与 UI 菜单使能需要读它们，故给一对只读口，不改写语义。
    BOOL GetCanInsertOther()const{return CanInsertOther;}
    BOOL GetCanInsertEnd()const{return CanInsertEnd;}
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
    // IEC 61131-3 §9 的边沿检测线圈：-(P)- / -(N)-
    void AddCoilRising(void);
    void AddCoilFalling(void);
    void AddTimer(int which);
    void AddEmpty(int which);
    void AddReset(void);
    void AddRs(void);
    void AddShiftRegister(void);
    void AddLookUpTable(void);
    void AddMove(void);
    void AddConv(void);
    void AddExecBox(void);
    void AddMath(int which, int extraInputs = 0);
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
    // 把指令盒的某个"位输入"变成一条喂养支路（CODESYS：BOOL 参数变连线）。
    // box = nullptr 时用当前选中项；row < 0 = 自动取第一个尚未喂养的位输入；
    // row >= 0 = 指定引脚行（引脚引线上按"插入触点"走这条）。ST_CALL 沿用
    // mapping 的 $wf_ 约定；原生块（RS/RES）把形参字段改写成
    // $wf_<程序内唯一整数>_<形参>，支路结果由产码写进该临时位。
    // 支路首触点的形态由 negated/rising/falling 给（默认常开）——菜单/工具条
    // 的常闭/边沿触点条目在引脚引线选中时也走这里，首触点即该形态。
    BOOL AddBoxInputBranch(ElemLeaf *box, int row,
        BOOL negated = FALSEQ, BOOL rising = FALSEQ, BOOL falling = FALSEQ);
    // Feed-wire re-pinning (CODESYS: drag a pin piece onto another pin of
    // the same box): move the feed on pin fromRow over to pin toRow.
    // Strictly CODESYS (NWLEditor.cs:3571-3580, ReplaceBoxInput):
    //   . source pin <- empty operand ("", the "???" the user fills in);
    //   . target pin <- the dragged content, $wf_ key riding along (temp
    //     names stay unique); when the target was fed too, its old branch
    //     is the replaced content -- freed, and the member list compacts.
    // Branches are fed positionally (m-th branch <-> m-th fed row), so the
    // member relocation IS the re-pin under the positional model. TRUEQ on
    // success (undo point is the command layer's).
    BOOL MoveBoxInputFeed(ElemLeaf *box, int fromRow, int toRow);
    // Is legLeaf a member of some fed parallel's leg: if yes, report the fed
    // box and the pin row it currently feeds (leg k <-> k-th fed input, rows
    // ascending), plus the box's display type. The canvas uses this to read a
    // "pin piece" press as "dragging a feed wire" (G6 re-pinning).
    // FALSEQ when not a fed leg.
    BOOL FeedLegPinOf(ElemLeaf *legLeaf, ElemLeaf **boxOut, int *fromRowOut,
                      int *boxWhichOut = nullptr);
    // 视图问"这个方块的这条引脚是不是由支路喂着"（喂养并联的最后一名成员才算）。
    // 喂着的引脚不画自己的实参方块/引线 —— 接线已画成进框的分支线。判定走模型
    // 结构（喂养并联的 feedPin），与产码/命中同源；原生块按行号对号，ST_CALL 按
    // 形参名对号（行号在 ST 目录里，模型层推不出）。
    BOOL BoxPinIsFed(ElemLeaf *box, int row, const QString &formal);
    // 锚点元件是否直接落在喂养并联里（分支触点或方块本体）。喂养并联不接受
    // 新成员：多余成员没有对应的喂养引脚，绘制层只能画成悬空行（用户视角
    // "并联右边没有线"），LEFT/RIGHT 还会把方块包进 series 使整个并联退出
    // 喂养模式。通用插入（AddLeaf）与新增并联支路入口在落地前用它拦截；
    // 分支重排（挪支路）不走这里，放行。
    BOOL AnchorInFeedParallel(ElemLeaf *anchor);
    // 喂养并联的"腿上元件"：anchor 是该并联的直接成员、且不是被喂的方块本体。
    // 这种锚点**左右**插元件是合法扩展 —— AddLeafWorker 的并联分支会就地把这条腿
    // 包成 series（支路序号、"第 k 支路 ↔ 第 k 喂养引脚"的对号全不变），等于
    // "在这条支路上再串一个元件"（用户："这个分支和主线一样什么都可以添加"）。
    // 方块本体不在此列：包进 series 会让整个并联退出喂养模式，$wf_ 全悬空。
    BOOL IsBareFeedLegElem(ElemLeaf *anchor);
    // 在喂养块的前/后插入一个新元件（落到方块所在并联的父串联里）：
    // 点 SET 那条线（梯级串联）要能插指令，见实现处注释。
    BOOL InsertBesideFeedBlock(ElemLeaf *box, int state,
                               int newWhich, ElemLeaf *newElem);
    void DeleteSelectedFromProgram(void);
    // ---- 框选多选（橡皮筋）----
    // 命中项：叶元素 + 类型码 + 它的显示矩阵锚格（第一个作主选中）
    struct BoxSelItem {
        ElemLeaf *leaf;
        int which;
        int gx;
        int gy;
    };
    // 框选落地：首项成主选中（走单选路径），其余进多选集；空表＝只清多选
    void SetBoxSelection(const std::vector<BoxSelItem> &hits);
    // Shift/Ctrl+点击 多选切换（CODESYS GfxEdControl.cs）：在主选中/多选集中切换该元件
    void ToggleSelectionAt(int gx, int gy);
    BOOL IsMultiSelected(const ElemLeaf *leaf) const;
    BOOL HasMultiSelection(void)const{ return !MultiSel.empty(); }
    int MultiSelectionCount(void)const{ return static_cast<int>(MultiSel.size()); }
    void ClearMultiSelection(void);
    void FreeCircuit(int which, void *any);
    void FreeEntireProgram(void);
    // 结构世代（见成员区注释）：整程序重建一次 +1，绘制侧布局纪元读它
    unsigned StructGen(void)const{ return _structGen; }
    // 内容修改版本号（任意语义/元数据编辑、撤销/重做、重载时递增；断点切换不递增）
    uint64_t EditGen(void)const{ return _editGen; }
    void BumpEditGen(void){ ++_editGen; if(_editGen == 0) ++_editGen; }
    // 校验裸叶指针是否仍存活于当前电路树（局部删除不 bump StructGen 时的兜底护栏）
    BOOL ContainsLeaf(const ElemLeaf *target) const;
    // 返回裸叶指针在当前电路树中的元素类型码（ELEM_*），不在树中返回 0
    int WhichOfLeaf(const ElemLeaf *target) const;
    // 叶元素在显示矩阵中的锚点（最上、最左的登记格）
    BOOL FindLeafAnchor(ElemLeaf *seek, int *gx, int *gy);
    int RungContainingSelected(void);
    // 梯级级命令：atRung>=0 时直接对该下标操作（网络右键菜单点谁作用谁，
    // 不依赖光标选中——折叠起来的梯级在显示矩阵里没有登记格）；
    // atRung<0 沿用"光标所在梯级"的旧语义。
    void DeleteSelectedRung(int atRung = -1);
    void InsertRung(BOOL afterCursor, int atRung = -1);
    // 左侧栏"新网络"落点（CODESYS 式）的模型层：在 beforeRung 分界处新建一个
    // 网络（其余网络顺延），并把当前选中元件搬（copy=FALSEQ）/复制（copy=TRUEQ）
    // 进去。不走显示矩阵（InsertRung 之后矩阵是新网络插入前的旧快照），直接顶替
    // 新网络的占位符；载荷仍走序列化→反序列化，重名避让对复制生效。
    BOOL MoveSelectedLeafToNewRung(int beforeRung, BOOL copy);
    void PushRungDown(void);
    void PushRungUp(void);
    void NewProgram(void);
    BOOL ItemIsLastInCircuit(ElemLeaf *item);
    void UndoRemember(void);
    void UndoStage(void);
    void UndoCommit(void);
    void UndoDiscard(void);
    void UndoUndo(void);
    void UndoRedo(void);
    void UndoFlush(void);
    BOOL CanUndo(void);
    BOOL CanRedo(void);
    void SelectElement(int gx, int gy, int state);
    void MoveCursorKeyboard(int keyCode);
    // ---- 元素级邻居双向链（CODESYS GfxCellBoundsList / INeighborCells）----
    // 方向码与 ldnb::Dir 同序。查询是"元素级"而非"格级"：一个元件在显示矩阵
    // 里占多格（指令盒）时只算一条，包围盒取它占据的全部格。
    // NeighborOf 走几何规则（重叠优先、间隙次之），边界处没有邻居返回 nullptr
    //（与 CODESYS FindX(cell) 一致，只有 cell==null 才环绕）。链按需从当前
    // 显示矩阵重建 —— 布局是绘制期产物，缓存会跨帧失效。
    enum { NB_LEFT = ldnb::DirLeft, NB_UP = ldnb::DirUp,
           NB_RIGHT = ldnb::DirRight, NB_DOWN = ldnb::DirDown };
    ElemLeaf *NeighborOf(const ElemLeaf *leaf, int dir) const;
    // Shift+方向 = 扩展选择（CODESYS MoveToCell 读修饰键 → CellSelectionHandler）：
    // 当前主选中并入多选集，dir 方向的邻居成为新主选中（焦点前移 + 选区扩张）。
    // 边界无邻居返回 FALSEQ，现场不动。
    BOOL ExtendSelectionDir(int dir);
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
    // EN/ENO 修饰符（CODESYS 的 Ladder > EN/ENO 菜单）。NoEnStateOf 报告某个元件
    // 当前的 noEN：返回 -1 = 该元件不适用（能量引脚就是它的输入信号，去掉即断输入）。
    // ToggleSelectedNoEn 翻转选中项的修饰符，返回翻转后的值（-1 = 不适用）。
    static int NoEnStateOf(int which, ElemLeaf *leaf);
    int ToggleSelectedNoEn(void);
    void ForgetFromGrid(void *p);
    void ForgetEverything(void);
    void WhatCanWeDoFromCursorAndTopology(void);
    BOOL FindSelected(int *gx, int *gy);
    void MoveCursorNear(int gx, int gy);
    BOOL LoadProjectFromFile(char *filename,IOList* ioList);
    BOOL SaveProjectToFile(char *filename,IOList* ioList);
    BOOL LoadProjectFromBuffer(const QJsonObject& arr);
    // withBreakpoints = FALSEQ：断点标记不落进这份缓冲。宿主用"两份缓冲的差别"判定
    // 工程是否被改过，而断点不是语义改动（CODESYS 里设断点也不会把工程标成未保存；
    // 我方 FBD/SFC/CFC 同一条规则），算上它就会"按一下 F9 → 工程已修改 → 设备调试
    // 映射作废"。真正保存工程时仍走默认（断点随工程存盘）。
    BOOL SaveProjectToBuffer(QJsonObject& arr, BOOL withBreakpoints = TRUEQ);
    void CopyElement();
    void MoveElement();
    // 落地并返回"实际落进去的那个叶"（闸门挡下时返回 nullptr）——拖放路径要用
    // 它把元件垫到用户放下的那一格（见 PadPastedToColumn）。
    ElemLeaf *PasteElement();
    // 方向性粘贴（CODESYS PasteAbove / PasteBelow / PasteRight）：按指定插入方位
    // （SELECTED_ABOVE / SELECTED_BELOW / SELECTED_RIGHT）落地，失败时恢复原选中方位。
    ElemLeaf *PasteElementAt(int spotState);
    // 替换既有触点/线圈的操作数名（CODESYS 拖操作数到 Inside）：保留取反/边沿/置复位等属性。
    BOOL SetLeafOperand(ElemLeaf *target, const char *name);
    // 工具箱拖入同类元件到既有元件 Inside 替换：切换类型/修饰并保留原操作数与参数。
    BOOL ReplaceLeafFromMenu(ElemLeaf *target, int menuCode);
    // 拖拽移动/复制（CODESYS 式主体拖动）的落地：把选中元件搬到目标格
    // （copy=FALSEQ）或就地复制一份（copy=TRUEQ）。目标格为空白/导线格时
    // 锚到该处最近元件的插入侧，可跨梯级。整段事务由 MainControl 包在
    // 一次 CHANGING_PROGRAM 里，撤销一步到位。
    BOOL DragMoveSelectedElement(int gx, int gy, BOOL copy);
    // 多选整组拖拽移动/复制落地（按显示矩阵顺序整体搬移或复制到目标位置）
    BOOL DragMoveMultiSelectionAt(ElemLeaf *target, int state, int gx, int gy, BOOL copy);
    // 导线删除（CODESYS 式）的模型层：删除包含 target 的并联支路（整条腿；
    // 嵌套时取最内层）。target 不在任何支路里返回 FALSEQ——串联导线是隐式
    // 的（元件间天然连接，模型没有"断开"表示），不可删。
    BOOL DeleteBranchContaining(ElemLeaf *target);
    void CopyRung(int atRung = -1);
    void MoveRung(int atRung = -1);
    // Drag-rung reorder (CODESYS: drag the network margin bar): move rung
    // `from` to the boundary `before` (0..numRungs; boundary semantics --
    // the landing slot is the m-th gap in the ORIGINAL list). Dropping on
    // either of the rung's own boundaries (before == from or from+1) is a
    // no-op and returns FALSEQ. MainControl wraps the whole transaction in
    // CHANGING_PROGRAM.
    BOOL MoveRungTo(int from, int before);
    void PasteRung(int atRung = -1);
    // ---- F2/F3 (CODESYS NWLBoxCell.cs extensible inputs + pin-group fold) ----
    // Extensible families (ADD/MUL/AND/OR/XOR) may carry extra input operands
    // beyond op1/op2. BoxAddExtraInput appends one (empty); BoxInsertExtraInput
    // inserts one empty at position idx (F2 drag-insert, CODESYS Up triangle);
    // BoxRemoveExtraInput drops index idx (only while count > 2: CODESYS
    // MinInputPinCount rule); ToggleBoxExtraFold folds/unfolds the extra-input
    // group (F3). The *At mutation wrappers are called under the caller's
    // CHANGING_PROGRAM.
    // 程序表只读访问（F5 监控芯片按变量类型取最坏位数）
    PlcProgram* Plc(void)const{ return _plc; }
    BOOL BoxCanAddExtraInput(int which, const ElemLeaf *leaf) const;
    BOOL BoxAddExtraInput(ElemLeaf *box);
    BOOL BoxInsertExtraInput(ElemLeaf *box, int idx);
    BOOL BoxRemoveExtraInput(ElemLeaf *box, int idx);
    void ToggleBoxExtraFold(ElemLeaf *box);
    int  BoxExtraFoldState(int which, const ElemLeaf *leaf) const;
    // ---- 书签/断点（CODESYS BookmarkMgr / IHasModifiableBreakpoints）----
    // 梯级粒度、不走撤销栈（与 CODESYS 一致：书签在 undo 之外，DeepCopy 快照
    // 会原样带着走）。atRung<0 = 光标所在梯级。ToggleRungBookmark 返回设置后
    // 的书签编号（0 = 已清除）；GotoNeighbourRungBookmark 返回目标梯级下标
    //（-1 = 全程序没有书签），调用方负责滚动定位。
    int  ToggleRungBookmark(int atRung = -1);
    int  GotoNeighbourRungBookmark(int fromRung, BOOL backward);
    void ClearAllRungBookmarks(void);
    void ToggleRungBreakpoint(int atRung = -1);
    void ClearAllRungBreakpoints(void);
    // 当前生效的断点梯级清单（仿真暂停高亮 / 清单对话框共用）
    std::vector<int> BreakpointRungs(void) const;
    // ---- B-4: element-level breakpoints (CODESYS BreakPointList) ----
    // The rung-level flag above stays for networks; the element flag
    // (ElemLeaf::breakpoint) marks one leaf and pauses the simulation before
    // that element's first op (intcode registers the pc). Toggle does not
    // enter the undo stack (same contract as the rung-level toggles).
    // RungHasElementBreakpoint feeds the network margin dot, which aggregates
    // both levels like CODESYS's network breakpoint list.
    void ToggleElementBreakpoint(ElemLeaf *leaf);
    void ClearAllElementBreakpoints(void);
    BOOL RungHasElementBreakpoint(int rung) const;
    // 禁用态（CODESYS Enable/Disable Breakpoint）：只对**已打上**的断点有意
    // 义 —— 没打上的不动（避免"禁用一个不存在的断点"的中间态）。梯级级同名
    // 语义。RungHasEnabledElementBreakpoint 供表头圆点判空心（全禁才空心）。
    void ToggleElementBreakpointOff(ElemLeaf *leaf);
    void ToggleRungBreakpointOff(int atRung = -1);
    BOOL RungHasEnabledElementBreakpoint(int rung) const;
    // ---- 批BO：断点身份 -> 设备侧 (seg,pc) 的"上半段" ----
    // CODESYS 的 BreakPointList 把断点存在**元素 Id** 上（[O]BreakPointList.cs:22），
    // 所以我方能拿 Id 当跨会话的把手。我方断点标志本来就挂在元件身上
    // （ElemLeaf::breakpoint / ElemSubcktSeries::breakpoint，增删搬移都跟着指针走），
    // 于是身份**不需要再建一套 id**：复用梯形图既有的"元件地址"约定 —— 容器下标链，
    // 读侧就是 SelectElementByPath（交叉引用跳转与编译诊断共用那一套下标）。
    // 产/收各只有一处：拼 = LdCollectBreakpointKeys，反查 = SelectElementByPath，
    // 两者必须对得上（round-trip 判据见 test/unit/element_bp_test.cpp）。
    // 为什么不存进工程：断点标志已经存了，key 只是它在这棵树里的地址；树一改，
    // 宿主本来就把设备调试映像判作废（EditorWindow 的 m_devDbgValid），重编重下
    // 即重新导出，存一份 key 反而多一处会分叉的真相。
    // ---- Ctrl+A / Ctrl+End（CODESYS ISupportsMultiSelection / EndOfDocument）----
    void SelectAllElements(void);
    BOOL MoveCursorBottomRight(void);
    // 批BQ：裸 Home/End = 本网络（梯级）的第一个/最后一个可导航元件，与对侧
    // NWLEditor.cs:2350-2382 同口径（Ctrl+Home/End 才是文档首尾）。元件顺序复用
    // LdCollectBreakpointKeys 的 DFS，不另数一份"第几个元件"。光标不在元件上、
    // 或本级没有可导航元件（禁用的网络不产 key）时返回 FALSE，调用方回退文档级行为。
    BOOL MoveCursorToNetworkEdge(BOOL first);
    // ---- LD 查找/替换（图形页目标；CODESYS IEditorBasedFindReplace）----
    // 从 startRung 起（forward=false 反向）找下一个实参含 term 的元件，返回
    // true 时 outRung/outGx/outGy 给出梯级与显示矩阵锚格（调用方滚动+选中）。
    // 连续"下一个"由内部 last-find 指针推进，换词/换向自动重置。
    bool FindOperandFrom(const QString &term, bool cs, bool regex, bool whole,
                         int startRung, bool forward,
                         int *outRung, int *outGx, int *outGy);
    // 全程序把实参 from 改成 to（触点/线圈/盒实参/扩展实参/跳转标签），返回
    // 替换次数；调用方包 CHANGING_PROGRAM（撤销一步）。
    int  ReplaceOperandEverywhere(const QString &from, const QString &to,
                                  bool cs, bool whole);
    // 把 FindOperandFrom 游标停在的那个字段改写为 to（"替换当前命中项"），
    // 返回 1 = 已替换。游标无效或字段索引失配返回 0。
    int  ReplaceCurrentHit(const QString &to);
    // FindOperandFrom 的推进游标（换词/换选项自动重置；元件被撤销回收时
    // 下一轮查找也会自愈）
    QString m_findTerm;
    ElemLeaf *m_findLeaf{nullptr};
    int  m_findRung{-1};
    // index of the matched operand within LdCollectLeafOperands' list, kept
    // so "replace current hit" knows which char field to rewrite
    int  m_findField{-1};
    bool m_findForward{true}, m_findCs{false}, m_findRegex{false},
         m_findWhole{false};
    // 显示矩阵反查元件的类型码（F2 加/删实参时判族）
    int  LeafWhichOf(const ElemLeaf *leaf) const;
    // ---- 定位（交叉引用 / 编译诊断的"跳到那一级、那个元件"）----
    // path 是"容器下标链"，下标语义与梯形图 JSON 的 Leafs[j] 一致（交叉引用索引
    // 正是按同一套下标遍历 JSON 的）：
    //   ""    = 该梯级里深度优先的第一个真实元件
    //   "3"   = 该梯级 contents[3]（本身是容器就取它的第一个元件）
    //   "3.1" = contents[3]（并联子电路）的第 1 条支路的第一个元件
    // 占位/填充/注释不算"能指给人看的元件"，一律跳过。命中即选中该元件 ——
    // SelectElement 会发滚动信号，所以"选中并滚到可见"这一步不用另写。
    BOOL SelectElementByPath(int rung, const char *path);
    // 同上的"可挂起"版：显示矩阵是**绘制期**产物（刚装载/刚开页签时是空的），
    // 所以第一次调用可能命不中 —— 那就把请求挂起，等下一帧布局算完后补做
    //（ApplyPendingSelection 由绘制路径调用）。与"滚到可见"同一个套路。
    // ---- 支路（并联腿）结构编辑：选中粒度是元件，这几条以选中元件为锚 ----
    // target 是否活在并联支路里（决定"删除支路/支路换序"能不能用）
    BOOL IsInParallelLeg(const ElemLeaf *target) const;
    // 支路能不能朝这个方向换序（已在并联块首/末就换不动）
    BOOL CanMoveBranchWithinParallel(const ElemLeaf *target, BOOL up) const;
    // 支路在并联块内上移/下移（只换两条腿的次序，不动元件本身）
    BOOL MoveBranchWithinParallel(ElemLeaf *target, BOOL up);
    // 这条腿（which/any 取自 ElemSubcktParallel::contents[i]）里含不含**当前选中**
    // 元件。曾被绘制期用来把"选中所在的那条支路"整条垫色带 —— 现已不再画：色带
    // 宽度取分支全宽，把元件左右两段走线一起圈进了同一个方框，看着像"线也被选中
    // 了"（用户："为什么我点选并行的时候会一起选择两边的线？"）。查询本身留着，
    // 将来若要给支路做别的（不跨走线的）指示可直接用。
    BOOL LegContainsSelected(int which, void *any) const;

    // 拖变量入图：把带名字的操作数元件落到**当前光标**处。
    // 落点只能放收尾元件（线圈）时插线圈，否则插常开触点 —— 判据直接用菜单插入
    // 那两条各自的闸门（CanInsertOther / CanInsertEnd），不另发明一套规则。
    // 名字一次写进去，省掉"先插默认名 X1、再开对话框改名"两步。
    BOOL AddOperandAtCursor(const char *name);
    void RequestSelectByPath(int rung, const char *path);
    void ApplyPendingSelection(void);
    // ---- 剪贴板载荷（跨进程/跨工程的复制粘贴）----
    // 内容就是内部那两个 JSON 缓冲（元素 / 整级），带一个 kind 判据；文本形态
    // 是为了过系统剪贴板与 DLL 边界（C++ 对象不能跨这两条界）。
    std::string ClipboardPayload() const;
    BOOL SetClipboardPayload(const std::string &text);
    bool HasClipboard() const;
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
    // 禁用网络（保留图形、不参与编译）；见 ElemSubcktSeries::disabled
    bool IsRungDisabled(int i)const;
    void ToggleRungDisabled(int i);
    // 某梯级在屏幕上的表头是否被折叠（折叠时不画网络体，高度塌成表头行）
    int RungCount()const{ return _plc->numRungs; }
    // 名字是不是本程序内某个定时器(TON/TOF/RTO)/计数器(CTU/CTD/CTC)元件的
    // 实例。触点引用实例名即读其完成位（codegen 直接识别，不进工程变量表），
    // CODESYS 式属性框据此跳过未声明变量校验。
    bool IsTimerCounterName(const char *name) const;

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
    // 只做校验不改结构：返回 WIRE_* 代码。allowCrossRung=FALSEQ（默认）＝拉线
    // 手势的口径：只能同梯级；元件本体拖动传 TRUEQ —— CODESYS 式"把元件从一个
    // 网络拖进另一个网络当上/下并联支路"要走通。keepSrc=TRUEQ（复制）时源不动，
    // 跨梯级也就不会把源梯级搬空，跳过"搬完不能剩零个元件"的兜底。
    // wireStart=TRUEQ：线起手拉线的宽口径（CODESYS 式"拉线生成并联支路"）——
    // 同梯级内落在同排元件、复接点/线端格解析出的元件（含与起手解析出的同一
    // 个元件）都算有效落点，落地是在该元件旁新建触点支路；元件起手仍按窄口径
    // （同排＝已隐式串联无需拉线，自己并自己无意义）。
    int WireConnectProbe(ElemLeaf *src, ElemLeaf *dst,
        BOOL allowCrossRung = FALSEQ, BOOL keepSrc = FALSEQ,
        BOOL wireStart = FALSEQ, BOOL parallelSpot = FALSEQ);
    // 把 src 移动为 dst 的并联支路（above=TRUE 时 src 落在 dst 上方），返回 WIRE_* 代码
    int ConnectLeavesInParallel(ElemLeaf *src, ElemLeaf *dst, BOOL above,
        BOOL allowCrossRung = FALSEQ, BOOL keepSrc = FALSEQ,
        BOOL parallelSpot = FALSEQ);
    // 在锚点元件旁挂一条新触点支路（above=TRUE 插在锚点的上一位，即新腿占住
    // 锚点原来的行、锚点顺次下移——拉线松手时的 CODESYS 指示点形态）
    int AddContactBranchAt(ElemLeaf *anchor, BOOL above);
    // 在锚点元件旁挂一条纯短接支路（ELEM_SHORT，即 CODESYS 式"拉一条网络线"）
    int AddShortBranchAt(ElemLeaf *anchor, BOOL above);
    // 网络菜单"插入分支/在上面插入分支/插入并联上下触点"：以光标选中的元件为
    // 锚点插一条并联触点支路（negated=TRUE 为常闭）；返回 WIRE_* 代码
    int InsertBranchHere(BOOL above, BOOL negated);
    // ---- CODESYS 式插入点（元件本体拖动 / 工具箱·变量表拖放的落点）----
    // 方位码复用 selectedState 的取值：SELECTED_LEFT=插到目标元件之前、
    // RIGHT=之后、ABOVE/BELOW=目标元件的上/下并联支路。
    // 只读探测：把落格 (gx,gy) 处"最近的插入点"算出来（几何口径与 MoveCursorNear
    // 完全一致，但不动光标/选中），命中返回 TRUEQ 并给出目标元件、方位与它的锚格。
    // cursorX 为内容坐标的鼠标 x（<0 表示无），用在与目标元件同格的情形：
    // 与 MoveCursorMouseClick 一样按格内左/右半区决定 SELECTED_LEFT/RIGHT。
    BOOL ProbeInsertSpot(int gx, int gy, int cursorX, ElemLeaf **pTarget, int *pState,
        int *pAnchorGx, int *pAnchorGy);
    // 插入点能不能容纳 which 类型的元件：临时把选中指向该插入点问一次
    // WhatCanWeDoFromCursorAndTopology（与菜单插入同一套闸门），随后完整恢复
    // 现场。拖放预览的"悬停变绿 / 无效 ⛔"判据，不产生任何结构改动。
    BOOL CanInsertAtSpot(ElemLeaf *target, int state, int which);
    // 落地（工具箱/变量表拖放）：把 (gx,gy) 处的插入点设为当前选中，供
    // ProcessMenu/AddXxx 按既有闸门与默认值插入。命中返回 TRUEQ；未命中
    //（附近没有任何元件）返回 FALSEQ，调用方回落 MoveCursorMouseClick 老路径。
    BOOL SelectInsertSpotAt(int gx, int gy);
    // 落地（元件拖动）：把 src 搬为 dst 的上/下并联支路；copy=TRUEQ 时 src 保留，
    // 克隆一份插进去（Ctrl 拖动）。返回是否成功，撤销点由命令层负责。
    BOOL DragMoveToParallel(ElemLeaf *src, ElemLeaf *dst, BOOL above, BOOL copy);
    // 落地（元件拖动，串联方位）：把选中元件按显式方位 state（SELECTED_LEFT=
    // 插到 target 之前、RIGHT=之后）搬过去；copy=TRUEQ 时克隆。失败时现场
    // 原样恢复。返回是否成功，撤销点由命令层负责。
    BOOL DragMoveSelectedElementAt(ElemLeaf *target, int state, BOOL copy);
    // Drop landing (element drag, Inside = whole replacement, CODESYS
    // Pos.Inside): move (copy=FALSEQ) / clone (copy=TRUEQ) the currently
    // selected element onto target's slot and replace it. Same-family only
    // -- contacts over contacts this round (ReplaceFamilyOf). FALSEQ on a
    // family mismatch. The undo point is the command layer's (MainControl
    // wraps the transaction in one CHANGING_PROGRAM).
    BOOL ReplaceSelectedElementAt(ElemLeaf *target, BOOL copy);
    // Drop landing (toolbox/variable-table drag, Inside): put the freshly
    // built leaf/which into target's slot and replace it, taking ownership
    // of leaf (freed internally on failure). Family mismatch rejected too.
    BOOL InsertLeafAsReplacementOf(ElemLeaf *target, int which, ElemLeaf *leaf);
    // 落地（工具箱/变量表拖放，并联方位）：把新建的 leaf/which 挂成 target 的
    // 上/下并联支路并接管 leaf 的所有权（失败时内部释放）。
    BOOL InsertLeafAsParallelTo(ElemLeaf *target, BOOL above, int which, ElemLeaf *leaf);
    // 选中的 ST_CALL：按 ST 目录里当前的形参表刷新映射（补齐新形参、剔除已
    // 不存在的形参），以及剔除实参为空的映射项。返回改动条数，-1 表示不适用
    int UpdateStCallParams();
    int PruneStCallParams();
    // 选中的 ST_CALL 的被调 POU 名；无选中/该类型不符/未配置返回空串
    //（右键"编辑源码（到下一层）"用它取钩子参数）
    QString SelectedStCallPou(void) const;
    // 切换选中 ST_CALL 的"隐藏默认参数"显示开关（UndoRemember 在内，可撤销）。
    // 返回切换后的状态（1/0）；没有选中 ST_CALL 时返回 -1
    int ToggleStCallHideDefault(void);
    // 设置输出连接（CODESYS: Set Output Connection / Ctrl+W）：选调用盒的哪个
    // BOOL 输出引脚当作本级梯级的能量去向（UndoRemember 在内，可撤销）。
    // 返回 1 = 有改动，0 = 取消/没改，-1 = 没选中 ST_CALL 或没有可选引脚
    int SetStCallOutputConn(void);
    // CODESYS NWLTextCell 就地编辑的写回口（**不限于选中元件**：画布上直接
    // 点到哪一格就编哪一格）。kind 与 DrawWidget::TextCellHit::kind 同口径。
    // TextCellHit 的登记与这里的写回共用 ldmicro.h 的 BoxTextField/可编判定，
    // 不会出现"能点不能写"。UndoRemember 在内（可撤销）。返回 TRUEQ = 已写入。
    BOOL EditBoxText(ElemLeaf *box, int kind, int idx, const QString& formal,
                     const QString& text);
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
    // 删除当前 Selected 这一个元素（框选多删循环把每个 victim 提为 Selected
    // 后复用这条单删路径）
    void DeleteOneSelected(void);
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
    // 粘贴重名改号：片段里的定义型名字（线圈/定时器/计数器/RS-Q/移位寄存器基名/
    // ST_CALL 实例名）与目标程序撞名时换下一个空闲尾号，片段内部引用同步改
    void RenameConflictingNames(int which, void *any);
    // 落点保留（CODESYS 式"元件停在放下的那一格"）：模型是顺序串联表、没有
    // "空格"，元件贴到哪就压实在哪。把刚贴下的 pasted 垫到目标格——在它与
    // 锚点 anchor 之间插 cells 个 ELEM_SHORT（编译期直通、绘制为贯通线），
    // 空档就显式存在了。anchorState 是贴之前 MoveCursorNear/SelectElement
    // 给的插入侧（RIGHT=已贴到锚点之后，LEFT=之前）。
    void PadPastedToColumn(ElemLeaf *anchor, int anchorState, ElemLeaf *pasted,
        int cells);
    // 定位叶元素：所在梯级 + 直接父容器（串联/并联子电路）+ 下标 + 叶类型
    BOOL LocateLeaf(ElemLeaf *seek, int *pRung, int *pParentWhich,
        void **pParent, int *pIndex, int *pWhich);
    BOOL LocateLeafIn(int which, void *any, ElemLeaf *seek, int *pParentWhich,
        void **pParent, int *pIndex, int *pWhich);
    // 把 newLeaf 插为 dst 的并联支路并选中它（ConnectLeavesInParallel 与
    // AddContactBranchAt 共用的收尾步骤；必要时先收拢 dst 父链）
    BOOL InsertAsParallelTo(ElemLeaf *newLeaf, int newWhich, ElemLeaf *dst,
        BOOL above);
    void SaveElemToFile(FILE *f, int which, void *any, int depth);
    void SaveElemToBuffer(QJsonObject& arr,int which, void *any,int depth,
                          BOOL withBreakpoints = TRUEQ);
    // 邻居链缓存（见 NeighborOf）：按当前显示矩阵重建。mutable —— 查询是 const，
    // 而链是绘制期布局的派生物，不能反过来要求布局先来登记。
    void RebuildNeighborChain(void) const;
    mutable std::vector<ldnb::Item> _nbItems;
    mutable std::vector<ElemLeaf *> _nbLeaf;             // id -> 叶
    mutable std::vector<ldnb::Links> _nbLinks;           // id -> 四邻 id
    mutable std::map<const ElemLeaf *, int> _nbIndex;    // 叶 -> id
};

#endif // CIRCUIT_H
