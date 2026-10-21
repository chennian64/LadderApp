#pragma once
// ST 调试会话：构建调试镜像（梯形图 IR 展开 + 各 ST PROGRAM 编译段），
// 驱动 irvm::IrInterpreter 单线程执行，提供断点映射/暂停定位/变量监视。
// 行号映射：构建时把每段每个 Op 折算为文档行号（1 基，-1=无源行），
// 文档行断点 <-> (段,Op) 断点、暂停 (段,Op) -> 文档行 均经此表。
#include <QObject>
#include <QHash>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QMap>

#include <string>
#include <map>
#include <memory>
#include <vector>

#include "ladderapp/common/IoBoard.hpp"
#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/irvm/IrInterpreter.h"

class StDebugger : public QObject
{
    Q_OBJECT
public:
    explicit StDebugger(QObject* parent = nullptr);

    // 构建调试镜像。
    // segments：段 0 = 梯形图 IR（ST_CALL 已展开）；其后为各 ST PROGRAM 编译段。
    // opDocLines：与 segments 平行，每 Op 的文档行号（1 基；-1=无源行，
    //   梯形图本体的 Op 均为 -1，FB 内联展开的 Op 折算为 FB POU 文档行）。
    // segPous: parallel to segments; segment -> PROGRAM POU name (element breakpoints are POU-qualified:
    //   both diagrams call their nodes "n3"; without the POU the ids cross into another diagram).
    // opElements: parallel to segments; per-Op canvas element owner (indices AFTER expansion;
    //   empty string = no owner; LD/ST/IL segments have an all-empty table).
    // 返回 false 时 err 给出原因。
    // addrBindings：各段的定位变量登记（名字 -> %地址），交解释器引到 I/O 映像。
    //   少了它，`x AT %MW0` 写的是名字槽、`%MW0`/`b AT %MB0` 读的是映像，同一格静默分裂。
    // io：工程 io 段 —— 仿真的 %I/%Q 对面按它构造（编辑器没有主站，io.mode 里的
    //   ethercat 只能由虚拟通道顶替，差异写进 IoNote()，不静默换成别的）。
    bool Build(std::vector<std::vector<ladderapp::IrOp>> segments,
               std::vector<std::vector<int>> opDocLines,
               std::vector<std::string> segPous,
               std::vector<std::vector<std::string>> opElements,
               std::vector<std::pair<std::string, std::string>> addrBindings,
               const ladderapp::IoConfig& io,
               QString* err);
    // 声明位宽表（变量名 -> 位宽）。调试/仿真的会话与运行期一样要给 LD/FBD 段补注
    // 位宽：SHL/SHR/ROL/ROR/按位 NOT 必须按操作数的声明位宽回绕（IEC 61131-3），
    // 而这两条语言的元件/图元只存变量名，编译期拿不到类型。不给的话编辑器里调试
    // 出来的结果会和现场运行对不上（窄类型按 64 位槽算）。必须在 Build 之前设。
    void SetTypeBits(std::map<std::string, int> bits) { typeBits_ = std::move(bits); }

    bool Active() const { return active_; }

    // 文档行断点集合 -> 解释器断点（无映射的行忽略）。调试中可随时调用。
    void SetBreakpoints(const QSet<int>& docLines);
    QSet<int> BreakpointDocLines() const { return bpDocLines_; }

    // Canvas element breakpoints: POU name -> element keys that carry breakpoints (FBD = node id,
    // SFC = step id / transition id; the same id set as diagnostic navigation). Exactly one rule for
    // placing a breakpoint: the pc where the key FIRST appears in the post-expansion ownership table
    // -- spans mark ownership, not execution exclusivity (blocks with EN gates sit inside IF...END_IF
    // and the span still emits temporaries for other nodes), so breakpoints hit the first op only,
    // same as LD element breakpoints. Keys with no owner (pure sources, ownerless after expansion)
    // are ignored.
    void SetElementBreakpoints(const QHash<QString, QStringList>& keysByPou);

    // Canvas element key at the pause point (empty = no owner). Rule: from the current pc look
    // DOWNWARD for the nearest non-empty owner -- stopped inside an unfolded FB body it reports the
    // box/transition that called it in, not "no owner" (body ops and expander-synthesized copies
    // stay empty; see StLink's outElem notes).
    QString PauseElement() const;

    // 开始新周期（复位执行位置/参数暂存；变量跨周期保持）
    void CycleStart();

    // 从当前位置继续：命中断点返回 true（PausedDocLine 给出暂停行）；
    // 本周期跑完返回 false（周期收口，下次 Continue 自动 CycleStart 开新拍；
    // a freshly created session that hasn't run a scan also starts at the cycle top).
    bool Continue();

    // 单周期：从周期头跑一个完整周期，遇断点停（返回 true）。
    bool StepCycle();

    // 逐行步进（F11）：从当前暂停位置执行到下一条有源码映射的语句行。
    // 未暂停时从周期头步进到首条语句行。命中返回 true（PausedDocLine 给出行）；
    // 本周期没有下一条语句行则跑完（周期收口，返回 false）。
    bool StepLine();

    // 暂停信息
    bool Paused() const { return interp_.Paused(); }
    // 一次性断点（"运行到光标" / 画布"单步到此"）下发前先问一句：这个落点真有一个
    // 可停的 Op 吗。没有映射的行/元素（注释、空行、纯数据源、展开后无主的键）发了
    // 也白等 —— 本机自由运行会一直跑，设备侧会永远等不到暂停，而用户看到的是
    // "点了没反应"。两条查询与会话内的断点折叠用的是同一批表、同一条规则。
    bool DocLineMapsToOp(int docLine) const;
    bool ElementMapsToOp(const QString& pou, const QString& key) const;
    int PauseSeg() const { return interp_.CurrentSeg(); }
    int PausePc() const { return interp_.CurrentPc(); }
    int PauseDocLine() const;  // 无映射 = -1（梯形图本体）

    // 变量监视（暂停/周期末均可读）；ForceVar 暂停点写值立即生效。
    // 值为 IrValue：整数槽历史语义，浮点槽由 OP_F* 变体写入。
    // 返回快照而不是引用：直接寻址单元住在 I/O 映像里，只回 vars_ 会让 %MW0
    // 一类在监视表里整个看不见（写值同理，见 ForceVar 走 SetVar）。
    std::map<std::string, ladderapp::IrValue> Vars()
    {
        return interp_.ValueSnapshot();
    }
    // 仿真 I/O 的虚拟通道：面板/测试预置输入位、回读输出位（编址 = 字节*8 + 位，
    // 与运行期同一约定，所以同一个工程在仿真与现场看到的 %I/%Q 行为一致）
    ladderapp::VirtualChannels& Io() { return virtCh_[ioPanelSlave_]; }
    int IoPanelSlave() const { return ioPanelSlave_; }
    // 工程 io 段落到仿真时的差异说明（无差异为空）；启动调试会话后展示一次
    const QString& IoNote() const { return ioNote_; }
    // 监视表"双击改值"：真正走解释器的**强制**通道（IrInterpreter::SetForce），
    // 而不是裸写。裸写（原来的 interp_.SetVar）有三个问题：程序下一个扫描周期
    // 就把它覆盖回去；绕过了只读/别名保护；而且 SetVar 会为已不存在的名字
    // "复活"一个幽灵槽位。
    // 输入按该槽**当前形态**分流：浮点槽吃双精度、字符串槽吃原文、其余吃整数
    // （BOOL 槽显示 TRUE/FALSE，这里也接受 TRUE/FALSE）。返回 false 时 why
    // 给出可展示的原因（变量不存在、形态不符等）。
    bool ForceVar(const QString& name, const QString& text, std::string& why);
    // 写入值（一次性，CODESYS 的"写入值"）：与 ForceVar 同一套形态/门禁校验，
    // 但写穿一次就撤 —— 值留在槽里直到下一拍被程序或输入注入覆盖，不进强制表、
    // 不带 F 标记。与 ForceVar 是两件事（见实现处说明）。
    bool WriteVar(const QString& name, const QString& text, std::string& why);
    // 强制表回读（名字 -> 值文本）：画布据此给被强制的值画 F 标记
    std::map<std::string, std::string> ForceTexts();
    // 撤除强制（监视表里已强制的变量可改回自动）
    bool ReleaseForce(const QString& name) { return interp_.ReleaseForce(name.toStdString()); }
    // 全部撤除（调试面板右键菜单），返回撤掉的条数
    std::size_t ReleaseAll() { return interp_.ReleaseAllForces(); }
    bool IsForced(const QString& name) { return interp_.IsForced(name.toStdString()); }
    // 当前强制条数（右键菜单"全部解除"的可用性判据）
    int ForcedCount() const { return static_cast<int>(interp_.Forces().size()); }

    std::vector<ladderapp::rt::ServoAction> TakeActions()
    {
        return interp_.TakeActions();
    }

    // 结束会话（清断点/暂停态；变量表随之失效）
    void Reset();

signals:
    // 命中断点：docLine 为暂停文档行（-1=梯形图本体，不高亮 ST 编辑器）
    void paused(int docLine);
    // 一个周期执行完毕（无断点暂停）
    void cycleFinished();

private:
    // 按工程 io 段接仿真的过程映像（Build 内调用一次，会话期只读）
    void BindSimulationIo(const ladderapp::IoConfig& io);
    // Document-line breakpoints and element breakpoints fold together into the interpreter's (seg,pc)
    // set. Both channels feed the same interpreter breakpoint table, so a change on either side must
    // re-push the WHOLE table (SetBreakpoints replaces; pushing half drops the other half).
    void applyBreakpoints();

    ladderapp::rt::IrInterpreter interp_;
    // 仿真侧的 %I/%Q 对面：与运行期同用 MappedIoBoard + 虚拟通道，所以通道表、
    // 容量、未绑定字节的读 0 / 写丢弃这些行为在仿真里是同一条代码，不是第二套约定。
    std::map<int, ladderapp::VirtualChannels> virtCh_;
    std::unique_ptr<ladderapp::IoBoard> ioBoard_;
    int ioPanelSlave_ = 0;
    QString ioNote_;
    std::vector<std::vector<int>> opDocLines_;   // 与段平行
    std::vector<std::string> segPous_;           // parallel to segments: POU qualifier for element breakpoints
    std::vector<std::vector<std::string>> opElements_;   // parallel to segments: per-Op element owner
    std::map<std::string, int> typeBits_;        // 声明位宽（Build 时补注用）
    QSet<int> bpDocLines_;                       // 当前文档行断点（成功映射的）
    QHash<QString, QStringList> bpElements_;     // current canvas element breakpoints (POU name -> keys)
    bool active_ = false;
    // Whether the current cycle is open (true after CycleStart; false after cycle close / Reset /
    // rebuild). "Has it ever run" must not stand in: a fresh session that hasn't run a scan still
    // opens with CycleStart (sampling %I, advancing the logical clock) or the first scan reads a cold
    // image and TON loses one scan.
    bool cycleOpen_ = false;
};

// ---- the two table lookups behind canvas element breakpoints ----
// The ownership table (opElements + segPous) is one compile product with two consumers far
// apart: the local session (StDebugger, feeding irvm) and the device session (EditorWindow,
// folding keys into the (seg,pc) positions the device speaks). Keeping one definition per
// consumer would let the two drift, and the symptom would be "the device stops somewhere
// else than the local run" -- so the rules live here, shared.
//
// (seg,pc) set of one POU-qualified element key: within every segment of that POU, the FIRST pc
// whose owner is the key (spans mark ownership, not execution exclusivity -- see the class docs
// above). Empty result = the key owns no op (pure source / ownerless after expansion).
std::vector<std::pair<int, int>> ElementBreakpointOps(
    const std::vector<std::vector<std::string>>& opElements,
    const std::vector<std::string>& segPous, const QString& pou, const QString& key);
// Nearest non-empty owner at or after (seg,pc); empty = the position has no owner at all
// (see the class docs: stopped inside an unfolded FB body reports the caller's element).
QString ElementOwnerAt(const std::vector<std::vector<std::string>>& opElements, int seg, int pc);
