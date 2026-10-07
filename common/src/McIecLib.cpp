// MC_* 运动控制功能块内置库（FR-8/F6）：以 ST 源码文本随运行时与编辑器分发，
// 不进工程文件。全部边沿/握手在 FB 体内完成（FR-18）：
//   · Execute 类：上升沿登记命令（票据 TICKET = __MC_MOVE 返回的 >0 值；
//     <0 表示当周期被拒，-TICKET 即 ErrorID），每拍用一次"打包状态"查询
//     （__MC_GET_I selector = 16384 + TICKET*8 + 7）拆出 Busy/Active/Done 脉冲/
//     CommandAborted 脉冲/Error/InVelocity；Done/CommandAborted/Error 按 FR-18
//     锁存，Execute 回 FALSE 清运动输出（Error/ErrorID 除外）。
//   · Enable 类（Power/Jog）：每拍电平下发，状态来自 __MC_GET_I。
// 子码/槽号/selector 契约见 common/IrModel.hpp（ir::McCmdKind、kMcArg*）与
// motion/AxisSupervisor.hpp（FeedbackSelector / TicketField）。
#include "ladderapp/common/IecLib.hpp"

namespace ladderapp {
namespace {

PouDoc Fb(const std::string& name, const char* text) {
    PouDoc p;
    p.name = name;
    p.kind = PouKind::FunctionBlock;
    p.language = PouLanguage::St;
    p.text = text;
    return p;
}

// 票据打包状态 selector：bit14 区标志 + 票据号 + 字段 7（kTfPacked）。
// 错误码字段为 6（kTfErrorId，电平）。
const char* kMcPower = R"ST(
FUNCTION_BLOCK MC_Power
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Enable : BOOL;
            EnablePositive : BOOL := TRUE;
            EnableNegative : BOOL := TRUE; END_VAR
  VAR_OUTPUT Status : BOOL; bRegulatorRealState : BOOL; bDriveReady : BOOL; END_VAR
  VAR RC : DINT; ENST : DINT; END_VAR
  RC := __MC_POWER(Axis.Id, Enable, EnablePositive, EnableNegative);
  ENST := __MC_GET_I(Axis.Id, 3);
  Status := ENST <> 0;
  bRegulatorRealState := Status;
  bDriveReady := Status;
END_FUNCTION_BLOCK
)ST";

// Execute 类边沿 FB 的公共骨架（六个标准输出）。CMD 字面子码：
// 2=Abs 3=Rel 4=Vel 5=Add 6=Super 7=Halt 8=Stop 9=Reset 10=Home 11=SetPos。
const char* kMcMoveAbsolute = R"ST(
FUNCTION_BLOCK MC_MoveAbsolute
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL;
            Position : LREAL; Velocity : LREAL; Acceleration : LREAL;
            Deceleration : LREAL; Jerk : LREAL := 0.0;
            Direction : INT := 0; BufferMode : INT := 0; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Active : BOOL; CommandAborted : BOOL;
             Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    Active := (STAT AND 2) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 8) <> 0 THEN CommandAborted := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 2, Position, Velocity, Acceleration, Deceleration,
                       Jerk, Direction, BufferMode);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

const char* kMcMoveRelative = R"ST(
FUNCTION_BLOCK MC_MoveRelative
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL;
            Distance : LREAL; Velocity : LREAL; Acceleration : LREAL;
            Deceleration : LREAL; Jerk : LREAL := 0.0;
            Direction : INT := 0; BufferMode : INT := 0; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Active : BOOL; CommandAborted : BOOL;
             Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    Active := (STAT AND 2) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 8) <> 0 THEN CommandAborted := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 3, Distance, Velocity, Acceleration, Deceleration,
                       Jerk, Direction, BufferMode);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

// 速度模式：InVelocity 替换 Done（打包状态 bit5），保留 Active。
const char* kMcMoveVelocity = R"ST(
FUNCTION_BLOCK MC_MoveVelocity
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL;
            Velocity : LREAL; Acceleration : LREAL; Deceleration : LREAL;
            Jerk : LREAL := 0.0; Direction : INT := 0; BufferMode : INT := 0; END_VAR
  VAR_OUTPUT InVelocity : BOOL; Busy : BOOL; Active : BOOL; CommandAborted : BOOL;
             Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    Active := (STAT AND 2) <> 0;
    InVelocity := (STAT AND 32) <> 0;
    IF (STAT AND 8) <> 0 THEN CommandAborted := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    InVelocity := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 4, 0.0, Velocity, Acceleration, Deceleration,
                       Jerk, Direction, BufferMode);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    InVelocity := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

// Stop：制动期间 Busy，到位 Done；Execute 保持期间轴锁定（supervisor 侧），
// Execute 下降沿发 ReleaseStop(15) 解除，仅在下降 transition 发一次。
const char* kMcStop = R"ST(
FUNCTION_BLOCK MC_Stop
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL; Deceleration : LREAL; Jerk : LREAL := 0.0; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; RC : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 8, 0.0, 0.0, 0.0, Deceleration,
                       Jerk, 0, 0);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT(Execute) AND PREV_EXEC THEN
    RC := __MC_MOVE(Axis.Id, 15, 0.0, 0.0, 0.0, 0.0, 0.0, 0, 0);
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

// Halt：六个标准输出；停止后不锁定，可被新命令打断。
const char* kMcHalt = R"ST(
FUNCTION_BLOCK MC_Halt
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL; Deceleration : LREAL := 0.0; Jerk : LREAL := 0.0; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Active : BOOL; CommandAborted : BOOL;
             Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    Active := (STAT AND 2) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 8) <> 0 THEN CommandAborted := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 7, 0.0, 0.0, 0.0, Deceleration,
                       Jerk, 0, 0);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

const char* kMcReset = R"ST(
FUNCTION_BLOCK MC_Reset
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 9, 0.0, 0.0, 0.0, 0.0, 0.0, 0, 0);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

// Jog：电平类，无 Done/Busy。两方向同时 TRUE 由 supervisor 判 DirectionConflict，
// 轴进入 ErrorDisabled，FB 经轴错误码 selector(2) 当拍给出 Error/ErrorID。
const char* kMcJog = R"ST(
FUNCTION_BLOCK MC_Jog
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT JogForward : BOOL; JogBackward : BOOL;
            Velocity : LREAL; Acceleration : LREAL; Deceleration : LREAL; END_VAR
  VAR_OUTPUT Error : BOOL; ErrorID : WORD; END_VAR
  VAR MASK : INT; RC : DINT; EID : DINT; END_VAR
  IF JogForward AND JogBackward THEN
    MASK := 3;
  ELSIF JogForward THEN
    MASK := 1;
  ELSIF JogBackward THEN
    MASK := 2;
  ELSE
    MASK := 0;
  END_IF;
  RC := __MC_MOVE(Axis.Id, 14, 0.0, Velocity, Acceleration, Deceleration,
                 0.0, MASK, 0);
  EID := __MC_GET_I(Axis.Id, 2);
  Error := EID <> 0;
  ErrorID := DINT_TO_WORD(EID);
END_FUNCTION_BLOCK
)ST";

const char* kMcHome = R"ST(
FUNCTION_BLOCK MC_Home
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL; Position : LREAL; HomingMode : INT := 1; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Active : BOOL; CommandAborted : BOOL;
             Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    Active := (STAT AND 2) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 8) <> 0 THEN CommandAborted := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 10, Position, 0.0, 0.0, 0.0,
                       0.0, HomingMode, 0);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

const char* kMcMoveAdditive = R"ST(
FUNCTION_BLOCK MC_MoveAdditive
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL;
            Distance : LREAL; Velocity : LREAL; Acceleration : LREAL;
            Deceleration : LREAL; Jerk : LREAL := 0.0; BufferMode : INT := 0; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Active : BOOL; CommandAborted : BOOL;
             Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    Active := (STAT AND 2) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 8) <> 0 THEN CommandAborted := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 5, Distance, Velocity, Acceleration, Deceleration,
                       Jerk, 0, BufferMode);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

const char* kMcMoveSuperImposed = R"ST(
FUNCTION_BLOCK MC_MoveSuperImposed
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL;
            Distance : LREAL; Velocity : LREAL; Acceleration : LREAL;
            Deceleration : LREAL; Jerk : LREAL := 0.0; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Active : BOOL; CommandAborted : BOOL;
             Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    Active := (STAT AND 2) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 8) <> 0 THEN CommandAborted := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_MOVE(Axis.Id, 6, Distance, Velocity, Acceleration, Deceleration,
                       Jerk, 0, 0);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE; Active := FALSE; CommandAborted := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

// SetPosition：不产生运动；Mode(BOOL) 0=相对偏移 1=绝对设置，经 dir 槽(I1) 下发。
const char* kMcSetPosition = R"ST(
FUNCTION_BLOCK MC_SetPosition
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL; Position : LREAL; Mode : BOOL := FALSE; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EXEC : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; MODEI : INT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EXEC) THEN
    Done := FALSE; Busy := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    IF Mode THEN MODEI := 1; ELSE MODEI := 0; END_IF;
    TICKET := __MC_MOVE(Axis.Id, 11, Position, 0.0, 0.0, 0.0,
                       0.0, MODEI, 0);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EXEC := Execute;
END_FUNCTION_BLOCK
)ST";

// ReadStatus：Enable 电平；Enable=FALSE 时 Valid=FALSE、全部输出清 0（FR-18）。
// 状态位来自 selector 1 的状态字（位序见 motion StatusBit），错误码 selector 2。
const char* kMcReadStatus = R"ST(
FUNCTION_BLOCK MC_ReadStatus
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Enable : BOOL; END_VAR
  VAR_OUTPUT Valid : BOOL; Error : BOOL; Disabled : BOOL; Stopping : BOOL;
             Homing : BOOL; ConstantVelocity : BOOL; Accelerating : BOOL;
             Decelerating : BOOL; StandStill : BOOL; DiscreteMotion : BOOL;
             ContinuousMotion : BOOL; SynchronizedMotion : BOOL;
             ErrorID : WORD; END_VAR
  VAR SW : DINT; EID : DINT; END_VAR
  IF Enable THEN
    SW := __MC_GET_I(Axis.Id, 1);
    EID := __MC_GET_I(Axis.Id, 2);
    Valid := TRUE;
    Error := (SW AND 1) <> 0;
    Disabled := (SW AND 2) <> 0;
    Stopping := (SW AND 4) <> 0;
    Homing := (SW AND 8) <> 0;
    ConstantVelocity := (SW AND 16) <> 0;
    Accelerating := (SW AND 32) <> 0;
    Decelerating := (SW AND 64) <> 0;
    StandStill := (SW AND 128) <> 0;
    DiscreteMotion := (SW AND 256) <> 0;
    ContinuousMotion := (SW AND 512) <> 0;
    SynchronizedMotion := (SW AND 1024) <> 0;
    ErrorID := DINT_TO_WORD(EID);
  ELSE
    Valid := FALSE; Error := FALSE; Disabled := FALSE; Stopping := FALSE;
    Homing := FALSE; ConstantVelocity := FALSE; Accelerating := FALSE;
    Decelerating := FALSE; StandStill := FALSE; DiscreteMotion := FALSE;
    ContinuousMotion := FALSE; SynchronizedMotion := FALSE;
    ErrorID := DINT_TO_WORD(0);
  END_IF;
END_FUNCTION_BLOCK
)ST";

// TouchProbe（FR-6/Task 8）：本版 TriggerInput 即在 ST 侧可见的触发信号（软探针），
// FB 体按 ActiveEdge 选沿（TRUE=上升/FALSE=下降），选中沿当拍 __MC_PROBE 布防，
// 票据 busy/active 表达 Busy/InOperation；触发收口 Done 一次并经 GET_R(selector
// 102) 取锁存位置。TriggerInput 回到"空闲电平"（上升沿模式=FALSE、下降沿模式=
// TRUE）时清运动输出与票据，允许下一沿重新布防。
const char* kMcTouchProbe = R"ST(
FUNCTION_BLOCK MC_TouchProbe
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT TriggerInput : BOOL;
            ActiveEdge : BOOL := TRUE;
            OnlyMeasure : BOOL := FALSE; END_VAR
  VAR_OUTPUT InOperation : BOOL; Done : BOOL; Busy : BOOL; Error : BOOL;
             ErrorID : WORD; RecordedPosition : LREAL; END_VAR
  VAR PREV_TRIG : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; ARMEDGE : BOOL; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    InOperation := (STAT AND 2) <> 0;
    IF (STAT AND 4) <> 0 THEN
      Done := TRUE;
      RecordedPosition := __MC_GET_R(Axis.Id, 102);
    END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  ARMEDGE := (TriggerInput AND NOT(PREV_TRIG) AND ActiveEdge)
         OR ((NOT TriggerInput) AND PREV_TRIG AND NOT(ActiveEdge));
  IF ARMEDGE THEN
    Done := FALSE; Busy := FALSE; InOperation := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_PROBE(Axis.Id, ActiveEdge, OnlyMeasure);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF (ActiveEdge AND NOT TriggerInput) OR (NOT(ActiveEdge) AND TriggerInput) THEN
    Done := FALSE; Busy := FALSE; InOperation := FALSE;
    TICKET := 0;
  END_IF;
  PREV_TRIG := TriggerInput;
END_FUNCTION_BLOCK
)ST";

// AbortTrigger：TriggerInput 上升沿发 __MC_PROBE_ABORT（撤防 + AbortTrigger 自身
// 票据登记即 Done）；回 FALSE 清输出。
const char* kMcAbortTrigger = R"ST(
FUNCTION_BLOCK MC_AbortTrigger
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT TriggerInput : BOOL; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_TRIG : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF TriggerInput AND NOT(PREV_TRIG) THEN
    Done := FALSE; Busy := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_PROBE_ABORT(Axis.Id);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT TriggerInput THEN
    Done := FALSE; Busy := FALSE;
    TICKET := 0;
  END_IF;
  PREV_TRIG := TriggerInput;
END_FUNCTION_BLOCK
)ST";

// ---- 配置类 4 FB（FR-6/Task 9）---------------------------------------------
// ParameterNumber DWORD 打包（与 motion/SdoPacking 同一规则）：
//   高16位=索引、bits0..7=子索引、bits8..15=字节宽度(仅 1/2/4，3 非法)。
// SDO 为同步访问：票据登记即 Done，读值挂票据上经 0x8000 区选择子读
// （GET_R field0=LREAL；GET_I field1=BOOL/整型）。

// ReadParameter：Enable 上升沿发起一次读，Valid 在 Enable 保持期间锁存；
// Enable=FALSE 时 Valid=FALSE、Value=0（AC-6）。
const char* kMcReadParameter = R"ST(
FUNCTION_BLOCK MC_ReadParameter
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Enable : BOOL; ParameterNumber : DWORD; END_VAR
  VAR_OUTPUT Valid : BOOL; Busy : BOOL; Error : BOOL;
             ErrorID : WORD; Value : LREAL; END_VAR
  VAR PREV_EN : BOOL; GOT : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    IF (STAT AND 4) <> 0 THEN GOT := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF GOT AND NOT Error THEN
    Valid := TRUE;
    Value := __MC_GET_R(Axis.Id, 32768 + TICKET*8);
  END_IF;
  IF Enable AND NOT(PREV_EN) THEN
    Valid := FALSE; Busy := FALSE; Error := FALSE; GOT := FALSE;
    ErrorID := DINT_TO_WORD(0); Value := 0.0;
    TICKET := __MC_SDO_R(Axis.Id, ParameterNumber);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Enable THEN
    Valid := FALSE; Busy := FALSE; Error := FALSE; GOT := FALSE;
    ErrorID := DINT_TO_WORD(0); Value := 0.0; TICKET := 0;
  END_IF;
  PREV_EN := Enable;
END_FUNCTION_BLOCK
)ST";

// WriteParameter：Execute 上升沿写一次（LREAL→整型截断在运动层），Done 锁存到
// Execute 下降沿。
const char* kMcWriteParameter = R"ST(
FUNCTION_BLOCK MC_WriteParameter
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL; ParameterNumber : DWORD; Value : LREAL; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EX : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EX) THEN
    Done := FALSE; Busy := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_SDO_W(Axis.Id, ParameterNumber, Value);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EX := Execute;
END_FUNCTION_BLOCK
)ST";

// ReadBoolParameter：同 ReadParameter，值固定 1 字节 SDO，Value 为 BOOL。
const char* kMcReadBoolParameter = R"ST(
FUNCTION_BLOCK MC_ReadBoolParameter
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Enable : BOOL; ParameterNumber : DWORD; END_VAR
  VAR_OUTPUT Valid : BOOL; Busy : BOOL; Error : BOOL;
             ErrorID : WORD; Value : BOOL; END_VAR
  VAR PREV_EN : BOOL; GOT : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; IV : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    IF (STAT AND 4) <> 0 THEN GOT := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF GOT AND NOT Error THEN
    Valid := TRUE;
    IV := __MC_GET_I(Axis.Id, 32768 + TICKET*8 + 1);
    Value := IV <> 0;
  END_IF;
  IF Enable AND NOT(PREV_EN) THEN
    Valid := FALSE; Busy := FALSE; Error := FALSE; GOT := FALSE;
    ErrorID := DINT_TO_WORD(0); Value := FALSE;
    TICKET := __MC_SDO_RB(Axis.Id, ParameterNumber);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Enable THEN
    Valid := FALSE; Busy := FALSE; Error := FALSE; GOT := FALSE;
    ErrorID := DINT_TO_WORD(0); Value := FALSE; TICKET := 0;
  END_IF;
  PREV_EN := Enable;
END_FUNCTION_BLOCK
)ST";

// WriteBoolParameter：Execute 上升沿写 1 字节布尔。
const char* kMcWriteBoolParameter = R"ST(
FUNCTION_BLOCK MC_WriteBoolParameter
  VAR_IN_OUT Axis : AXIS_REF; END_VAR
  VAR_INPUT Execute : BOOL; ParameterNumber : DWORD; Value : BOOL; END_VAR
  VAR_OUTPUT Done : BOOL; Busy : BOOL; Error : BOOL; ErrorID : WORD; END_VAR
  VAR PREV_EX : BOOL; TICKET : DINT; STAT : DINT; EID : DINT; END_VAR
  IF TICKET <> 0 THEN
    STAT := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 7);
    Busy := (STAT AND 1) <> 0;
    IF (STAT AND 4) <> 0 THEN Done := TRUE; END_IF;
    IF (STAT AND 16) <> 0 THEN
      Error := TRUE;
      EID := __MC_GET_I(Axis.Id, 16384 + TICKET*8 + 6);
      ErrorID := DINT_TO_WORD(EID);
    END_IF;
  END_IF;
  IF Execute AND NOT(PREV_EX) THEN
    Done := FALSE; Busy := FALSE;
    Error := FALSE; ErrorID := DINT_TO_WORD(0);
    TICKET := __MC_SDO_WB(Axis.Id, ParameterNumber, Value);
    IF TICKET < 0 THEN
      Error := TRUE;
      ErrorID := DINT_TO_WORD(0 - TICKET);
      TICKET := 0;
    END_IF;
  END_IF;
  IF NOT Execute THEN
    Done := FALSE; Busy := FALSE;
    TICKET := 0;
  END_IF;
  PREV_EX := Execute;
END_FUNCTION_BLOCK
)ST";

std::vector<PouDoc> Build() {
    std::vector<PouDoc> v;
    v.push_back(Fb("MC_Power", kMcPower));
    v.push_back(Fb("MC_MoveAbsolute", kMcMoveAbsolute));
    v.push_back(Fb("MC_MoveRelative", kMcMoveRelative));
    v.push_back(Fb("MC_MoveVelocity", kMcMoveVelocity));
    v.push_back(Fb("MC_Stop", kMcStop));
    v.push_back(Fb("MC_Halt", kMcHalt));
    v.push_back(Fb("MC_Reset", kMcReset));
    v.push_back(Fb("MC_Jog", kMcJog));
    v.push_back(Fb("MC_Home", kMcHome));
    v.push_back(Fb("MC_MoveAdditive", kMcMoveAdditive));
    v.push_back(Fb("MC_MoveSuperImposed", kMcMoveSuperImposed));
    v.push_back(Fb("MC_TouchProbe", kMcTouchProbe));
    v.push_back(Fb("MC_AbortTrigger", kMcAbortTrigger));
    v.push_back(Fb("MC_ReadParameter", kMcReadParameter));
    v.push_back(Fb("MC_WriteParameter", kMcWriteParameter));
    v.push_back(Fb("MC_ReadBoolParameter", kMcReadBoolParameter));
    v.push_back(Fb("MC_WriteBoolParameter", kMcWriteBoolParameter));
    v.push_back(Fb("MC_SetPosition", kMcSetPosition));
    v.push_back(Fb("MC_ReadStatus", kMcReadStatus));
    return v;
}

}  // namespace

const std::vector<PouDoc>& McMotionLibrary() {
    static const std::vector<PouDoc> v = Build();
    return v;
}

}  // namespace ladderapp
