#pragma once
// ST 调试会话：构建调试镜像（梯形图 IR 展开 + 各 ST PROGRAM 编译段），
// 驱动 irvm::IrInterpreter 单线程执行，提供断点映射/暂停定位/变量监视。
// 行号映射：构建时把每段每个 Op 折算为文档行号（1 基，-1=无源行），
// 文档行断点 <-> (段,Op) 断点、暂停 (段,Op) -> 文档行 均经此表。
#include <QObject>
#include <QSet>
#include <QString>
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
    // 返回 false 时 err 给出原因。
    // addrBindings：各段的定位变量登记（名字 -> %地址），交解释器引到 I/O 映像。
    //   少了它，`x AT %MW0` 写的是名字槽、`%MW0`/`b AT %MB0` 读的是映像，同一格静默分裂。
    // io：工程 io 段 —— 仿真的 %I/%Q 对面按它构造（编辑器没有主站，io.mode 里的
    //   ethercat 只能由虚拟通道顶替，差异写进 IoNote()，不静默换成别的）。
    bool Build(std::vector<std::vector<ladderapp::IrOp>> segments,
               std::vector<std::vector<int>> opDocLines,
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

    // 开始新周期（复位执行位置/参数暂存；变量跨周期保持）
    void CycleStart();

    // 从当前位置继续：命中断点返回 true（PausedDocLine 给出暂停行）；
    // 本周期跑完返回 false（cycleFinished 置位，再次 Continue 前自动 CycleStart）。
    bool Continue();

    // 单周期：从周期头跑一个完整周期，遇断点停（返回 true）。
    bool StepCycle();

    // 逐行步进（F11）：从当前暂停位置执行到下一条有源码映射的语句行。
    // 未暂停时从周期头步进到首条语句行。命中返回 true（PausedDocLine 给出行）；
    // 本周期没有下一条语句行则跑完（cycleFinished，返回 false）。
    bool StepLine();

    // 暂停信息
    bool Paused() const { return interp_.Paused(); }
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

    ladderapp::rt::IrInterpreter interp_;
    // 仿真侧的 %I/%Q 对面：与运行期同用 MappedIoBoard + 虚拟通道，所以通道表、
    // 容量、未绑定字节的读 0 / 写丢弃这些行为在仿真里是同一条代码，不是第二套约定。
    std::map<int, ladderapp::VirtualChannels> virtCh_;
    std::unique_ptr<ladderapp::IoBoard> ioBoard_;
    int ioPanelSlave_ = 0;
    QString ioNote_;
    std::vector<std::vector<int>> opDocLines_;   // 与段平行
    std::map<std::string, int> typeBits_;        // 声明位宽（Build 时补注用）
    QSet<int> bpDocLines_;                       // 当前文档行断点（成功映射的）
    bool active_ = false;
    bool cycleFinished_ = false;
};
