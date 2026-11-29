// IEC 61131-3 标准库实现：库源码文本 + 查表。语义逐条照 IEC Part 3 Annex B 与
// matiec 的 lib/*.txt，见各块注释。
#include "ladderapp/common/IecLib.hpp"

#include <algorithm>
#include <map>

namespace ladderapp {
namespace {

PouDoc Fb(const std::string& name, const std::string& text) {
    PouDoc p;
    p.name = name;
    p.kind = PouKind::FunctionBlock;
    p.language = PouLanguage::St;
    p.text = text;
    return p;
}

// ---- 定时器（时间源 = __TIME_MS()，单位 ms；TIME 在本运行时就是 int64 ms）----
// 状态机与 matiec 一致：0=复位、1=计时、2=已到。启动只在 IN 的上升/下降沿且
// STATE=0 时发生，所以 IN 在计时期间再跳变不会重新定时（TON/TOF 的"可重触发"
// 只发生在重新经过一次电平变化之后）。
const char* kTon = R"ST(
FUNCTION_BLOCK TON
  VAR_INPUT  IN : BOOL;  PT : TIME;  END_VAR
  VAR_OUTPUT Q : BOOL := FALSE;  ET : TIME := T#0s;  END_VAR
  VAR STATE : SINT := 0;  PREV_IN : BOOL := FALSE;
      NOW : LINT := 0;  START : LINT := 0;  PTL : LINT := 0;  END_VAR
  NOW := __TIME_MS();
  PTL := TIME_TO_LINT(PT);
  IF PTL < 0 THEN
    PTL := 0;
  END_IF;
  IF (STATE = 0) AND NOT(PREV_IN) AND IN THEN
    STATE := 1;
    Q := FALSE;
    START := NOW;
  ELSIF NOT(IN) THEN
    ET := T#0s;
    Q := FALSE;
    STATE := 0;
  END_IF;
  IF STATE = 1 THEN
    IF (PTL <= 0) OR (NOW - START >= PTL) THEN
      STATE := 2;
      Q := TRUE;
      ET := LINT_TO_TIME(PTL);
    ELSE
      ET := LINT_TO_TIME(NOW - START);
    END_IF;
  END_IF;
  PREV_IN := IN;
END_FUNCTION_BLOCK
)ST";

const char* kTof = R"ST(
FUNCTION_BLOCK TOF
  VAR_INPUT  IN : BOOL;  PT : TIME;  END_VAR
  VAR_OUTPUT Q : BOOL := FALSE;  ET : TIME := T#0s;  END_VAR
  VAR STATE : SINT := 0;  PREV_IN : BOOL := FALSE;
      NOW : LINT := 0;  START : LINT := 0;  PTL : LINT := 0;  END_VAR
  NOW := __TIME_MS();
  PTL := TIME_TO_LINT(PT);
  IF PTL < 0 THEN
    PTL := 0;
  END_IF;
  IF (STATE = 0) AND PREV_IN AND NOT(IN) THEN
    STATE := 1;
    START := NOW;
  ELSIF IN THEN
    ET := T#0s;
    STATE := 0;
  END_IF;
  IF STATE = 1 THEN
    IF (PTL <= 0) OR (NOW - START >= PTL) THEN
      STATE := 2;
      ET := LINT_TO_TIME(PTL);
    ELSE
      ET := LINT_TO_TIME(NOW - START);
    END_IF;
  END_IF;
  Q := IN OR (STATE = 1);
  PREV_IN := IN;
END_FUNCTION_BLOCK
)ST";

// TP：脉冲一旦开始就不受 IN 再跳变影响（不可重触发），IN 回低后才清 ET 并允许
// 下一个脉冲。
const char* kTp = R"ST(
FUNCTION_BLOCK TP
  VAR_INPUT  IN : BOOL;  PT : TIME;  END_VAR
  VAR_OUTPUT Q : BOOL := FALSE;  ET : TIME := T#0s;  END_VAR
  VAR STATE : SINT := 0;  PREV_IN : BOOL := FALSE;
      NOW : LINT := 0;  START : LINT := 0;  PTL : LINT := 0;  END_VAR
  NOW := __TIME_MS();
  PTL := TIME_TO_LINT(PT);
  IF PTL < 0 THEN
    PTL := 0;
  END_IF;
  IF (STATE = 0) AND NOT(PREV_IN) AND IN THEN
    STATE := 1;
    Q := TRUE;
    START := NOW;
    ET := T#0s;
  END_IF;
  IF STATE = 1 THEN
    IF (PTL <= 0) OR (NOW - START >= PTL) THEN
      STATE := 2;
      Q := FALSE;
      ET := LINT_TO_TIME(PTL);
    ELSE
      ET := LINT_TO_TIME(NOW - START);
    END_IF;
  END_IF;
  IF (STATE = 2) AND NOT(IN) THEN
    ET := T#0s;
    STATE := 0;
  END_IF;
  PREV_IN := IN;
END_FUNCTION_BLOCK
)ST";

// ---- 计数器 ----
// **引脚名按 IEC 61131-3 第 3 版**（RESET / LOAD），旧拼法 R / LD 由
// StLink 的形参别名通道继续接受 —— 库改名是为了让"按标准文档写的工程"能直接
// 装载，别名是为了不让存量工程一夜之间全部报"未声明形参"。
// CTU：RESET 优先清零；CU 上升沿加一，CV 到 PV 就停（不再上溢）；Q = (CV >= PV)。
// CTD：LOAD 装载 PV；CD 下降沿减一，CV 到 0 就停；Q = (CV <= 0)。
// CTUD：RESET/LOAD 优先，否则 CU/CD 分别加减；QU = (CV >= PV)，QD = (CV <= 0)。
// 变体名按标准：CTU / CTU_DINT / CTU_LINT / CTU_UDINT / CTU_ULINT。
std::string CounterBody(const std::string& kind, const std::string& T) {
    auto maxLitFor = [](const std::string& ty) -> std::string {
        if (ty == "INT")   return "32767";
        if (ty == "DINT")  return "2147483647";
        if (ty == "UDINT") return "4294967295";
        if (ty == "LINT" || ty == "ULINT") return "9223372036854775807";
        return "32767";
    };
    if (kind == "CTU") {
        const std::string pvMax = maxLitFor(T);
        return "FUNCTION_BLOCK CTU" + (T == "INT" ? std::string() : "_" + T) + "\n"
               "  VAR_INPUT  CU : BOOL;  RESET : BOOL;  PV : " + T + ";  END_VAR\n"
               "  VAR_OUTPUT Q : BOOL := FALSE;  CV : " + T + " := 0;  END_VAR\n"
               "  VAR PREV_CU : BOOL := FALSE;  END_VAR\n"
               "  IF RESET THEN\n"
               "    CV := 0;\n"
               "  ELSIF CU AND NOT(PREV_CU) THEN\n"
               "    IF CV < " + pvMax + " THEN\n"
               "      CV := CV + 1;\n"
               "    END_IF;\n"
               "  END_IF;\n"
               "  Q := CV >= PV;\n"
               "  PREV_CU := CU;\n"
               "END_FUNCTION_BLOCK\n";
    }
    if (kind == "CTD") {
        return "FUNCTION_BLOCK CTD" + (T == "INT" ? std::string() : "_" + T) + "\n"
               "  VAR_INPUT  CD : BOOL;  LOAD : BOOL;  PV : " + T + ";  END_VAR\n"
               "  VAR_OUTPUT Q : BOOL := FALSE;  CV : " + T + " := 0;  END_VAR\n"
               "  VAR PREV_CD : BOOL := FALSE;  END_VAR\n"
               "  IF LOAD THEN\n"
               "    CV := PV;\n"
               "  ELSIF CD AND NOT(PREV_CD) THEN\n"
               "    IF CV > 0 THEN\n"
               "      CV := CV - 1;\n"
               "    END_IF;\n"
               "  END_IF;\n"
               "  Q := CV <= 0;\n"
               "  PREV_CD := CD;\n"
               "END_FUNCTION_BLOCK\n";
    }
    // CTUD：无符号类型的 CV 不会减到负数（CV > 0 才减），有符号类型允许减到负，
    // 两种情况下 QD 都是 (CV <= 0)。
    const bool us = T == "UDINT" || T == "ULINT";
    return "FUNCTION_BLOCK CTUD" + (T == "INT" ? std::string() : "_" + T) + "\n"
           "  VAR_INPUT  CU : BOOL;  CD : BOOL;  RESET : BOOL;  LOAD : BOOL;  PV : " + T +
           ";  END_VAR\n"
           "  VAR_OUTPUT QU : BOOL := FALSE;  QD : BOOL := FALSE;  CV : " + T +
           " := 0;  END_VAR\n"
           "  VAR PREV_CU : BOOL := FALSE;  PREV_CD : BOOL := FALSE;  END_VAR\n"
           "  IF RESET THEN\n"
           "    CV := 0;\n"
           "  ELSIF LOAD THEN\n"
           "    CV := PV;\n"
           "  ELSE\n"
           "    IF CU AND NOT(PREV_CU) AND CV < PV THEN\n"
           "      CV := CV + 1;\n"
           "    END_IF;\n"
           "    IF CD AND NOT(PREV_CD)" +
           (us ? std::string(" AND CV > 0") : std::string()) +
           " THEN\n"
           "      CV := CV - 1;\n"
           "    END_IF;\n"
           "  END_IF;\n"
           "  PREV_CU := CU;\n"
           "  PREV_CD := CD;\n"
           "  QU := CV >= PV;\n"
           "  QD := CV <= 0;\n"
           "END_FUNCTION_BLOCK\n";
    }
}

// ---- 双稳态与边沿 ----
// 引脚名按 IEC 61131-3 第 3 版：SR 用 SET1/RESET，RS 用 SET/RESET1
//（第 2 版与 matiec 是 S1/R 与 S/R1，由 StLink 的别名通道继续接受）。
// SR 是置位优先（SET1 与 RESET 同时为真时 Q1 保持真），RS 是复位优先。
const char* kSr = R"ST(
FUNCTION_BLOCK SR
  VAR_INPUT  SET1, RESET : BOOL;  END_VAR
  VAR_OUTPUT Q1 : BOOL;  END_VAR
  Q1 := SET1 OR ((NOT RESET) AND Q1);
END_FUNCTION_BLOCK
)ST";

const char* kRs = R"ST(
FUNCTION_BLOCK RS
  VAR_INPUT  SET, RESET1 : BOOL;  END_VAR
  VAR_OUTPUT Q1 : BOOL;  END_VAR
  Q1 := (NOT RESET1) AND (SET OR Q1);
END_FUNCTION_BLOCK
)ST";

// 边沿块的 M 必须是 RETAIN：跨扫描保持的是"上一次电平"，不是本次输出。
const char* kRTrig = R"ST(
FUNCTION_BLOCK R_TRIG
  VAR_INPUT  CLK : BOOL;  END_VAR
  VAR_OUTPUT Q : BOOL;  END_VAR
  VAR RETAIN M : BOOL;  END_VAR
  Q := CLK AND NOT M;
  M := CLK;
END_FUNCTION_BLOCK
)ST";

const char* kFTrig = R"ST(
FUNCTION_BLOCK F_TRIG
  VAR_INPUT  CLK : BOOL;  END_VAR
  VAR_OUTPUT Q : BOOL;  END_VAR
  VAR RETAIN M : BOOL;  END_VAR
  Q := NOT CLK AND M;
  M := CLK;
END_FUNCTION_BLOCK
)ST";

// ---- 过程控制（逐字照 matiec 的 lib/{derivative,integral,pid,ramp,hysteresis,
// rtc,sema}_st.txt；唯一适配是本运行时 TIME=int64 ms、TIME_TO_REAL 给原始 ms，
// 而 matiec 的 TIME 是秒——凡 TIME_TO_REAL 参与"速率/时长"量纲处都除以 1000.0
// 还原 IEC 的"每秒"语义。RAMP 里是 T/TR 比值，ms 自行约掉，无需改动）----
const char* kDerivative = R"ST(
FUNCTION_BLOCK DERIVATIVE
  VAR_INPUT  RUN : BOOL;  XIN : REAL;  CYCLE : TIME;  END_VAR
  VAR_OUTPUT XOUT : REAL := 0.0;  END_VAR
  VAR X1, X2, X3 : REAL;  END_VAR
  IF RUN THEN
    IF CYCLE > T#0s THEN
      XOUT := (3.0 * (XIN - X3) + X1 - X2) / (10.0 * TIME_TO_REAL(CYCLE) / 1000.0);
    ELSE
      XOUT := 0.0;
    END_IF;
    X3 := X2;
    X2 := X1;
    X1 := XIN;
  ELSE
    XOUT := 0.0;
    X1 := XIN;
    X2 := XIN;
    X3 := XIN;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kIntegral = R"ST(
FUNCTION_BLOCK INTEGRAL
  VAR_INPUT  RUN : BOOL;  R1 : BOOL;  XIN : REAL;  X0 : REAL;  CYCLE : TIME;  END_VAR
  VAR_OUTPUT Q : BOOL := FALSE;  XOUT : REAL := 0.0;  END_VAR
  Q := NOT R1;
  IF R1 THEN
    XOUT := X0;
  ELSIF RUN THEN
    XOUT := XOUT + XIN * TIME_TO_REAL(CYCLE) / 1000.0;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// PID 依赖 INTEGRAL/DERIVATIVE 实例（VAR 里的嵌套 FB，装载期按依赖序先编它们）。
const char* kPid = R"ST(
FUNCTION_BLOCK PID
  VAR_INPUT  AUTO : BOOL;  PV : REAL;  SP : REAL;  X0 : REAL;
             KP : REAL;  TR : REAL;  TD : REAL;  CYCLE : TIME;  END_VAR
  VAR_OUTPUT XOUT : REAL := 0.0;  END_VAR
  VAR ERROR : REAL;  ITERM : INTEGRAL;  DTERM : DERIVATIVE;  END_VAR
  ERROR := PV - SP;
  DTERM(RUN := AUTO, XIN := ERROR, CYCLE := CYCLE);
  IF TR <> 0.0 THEN
    ITERM(RUN := AUTO, R1 := NOT AUTO, XIN := ERROR,
          X0 := TR * (X0 - ERROR), CYCLE := CYCLE);
    XOUT := KP * (ERROR + ITERM.XOUT / TR + DTERM.XOUT * TD);
  ELSE
    ITERM(RUN := FALSE, R1 := TRUE, XIN := 0.0, X0 := 0.0, CYCLE := CYCLE);
    XOUT := KP * (ERROR + DTERM.XOUT * TD);
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kRamp = R"ST(
FUNCTION_BLOCK RAMP
  VAR_INPUT  RUN : BOOL;  X0, X1 : REAL;  TR : TIME;  CYCLE : TIME;  END_VAR
  VAR_OUTPUT BUSY : BOOL := FALSE;  XOUT : REAL := 0.0;  END_VAR
  VAR XI : REAL := 0.0;  T : TIME := T#0s;  END_VAR
  BUSY := RUN;
  IF RUN THEN
    IF T >= TR THEN
      BUSY := FALSE;
      XOUT := X1;
    ELSE
      XOUT := XI + (X1 - XI) * TIME_TO_REAL(T) / TIME_TO_REAL(TR);
      T := T + CYCLE;
    END_IF;
  ELSE
    XOUT := X0;
    XI := X0;
    T := T#0s;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kHysteresis = R"ST(
FUNCTION_BLOCK HYSTERESIS
  VAR_INPUT  XIN1, XIN2, EPS : REAL;  END_VAR
  VAR_OUTPUT Q : BOOL := FALSE;  END_VAR
  IF Q THEN
    IF XIN1 < (XIN2 - EPS) THEN Q := FALSE; END_IF;
  ELSIF XIN1 > (XIN2 + EPS) THEN
    Q := TRUE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// RTC 的"当前时间"用解释器逻辑时钟（与定时器同一个源，selftest/单步可复现），
// 即把运行启动当 1970-01-01 起走；要墙上时钟的工程可自定义同名 RTC 覆盖本库。
//
// **引脚刻意保留第 2 版的 IN，不跟随第 3 版改叫 EN**（其余标准 FB 都已按第 3 版）。
// 原因不是遗漏：stengine 会给每个 FUNCTION_BLOCK 注入隐式使能门（体首
// `ENO := EN` + `IF EN THEN <体> END_IF`），那个 EN 与 RTC 的标准引脚 EN **同名**。
// 一旦 RTC 也声明 EN，调用方传 `EN := FALSE` 就会连 ELSE 分支一起被门控吞掉 ——
// 而 IEC 的 RTC 恰恰要求 EN=FALSE 时**继续**把 CDT 跟到当前时间（Q 随 EN 走）。
// 两个 EN 语义不同、名字相同，只能让出其中一个；让出的是库侧的引脚名。
const char* kRtc = R"ST(
FUNCTION_BLOCK RTC
  VAR_INPUT  IN : BOOL;  PDT : DT;  END_VAR
  VAR_OUTPUT Q : BOOL := FALSE;  CDT : DT := DT#1970-01-01-00:00:00;  END_VAR
  VAR PREV_IN : BOOL := FALSE;  OFFSET_MS : LINT := 0;  NOWMS : LINT := 0;  END_VAR
  NOWMS := __TIME_MS();
  IF IN THEN
    IF NOT PREV_IN THEN OFFSET_MS := DT_TO_LINT(PDT) - NOWMS; END_IF;
    CDT := LINT_TO_DT(NOWMS + OFFSET_MS);
  ELSE
    CDT := LINT_TO_DT(NOWMS);
  END_IF;
  Q := IN;
  PREV_IN := IN;
END_FUNCTION_BLOCK
)ST";

const char* kSema = R"ST(
FUNCTION_BLOCK SEMA
  VAR_INPUT  CLAIM : BOOL;  RELEASE : BOOL;  END_VAR
  VAR_OUTPUT BUSY : BOOL := FALSE;  END_VAR
  VAR Q_INTERNAL : BOOL := FALSE;  END_VAR
  Q_INTERNAL := CLAIM OR (Q_INTERNAL AND NOT RELEASE);
  BUSY := Q_INTERNAL;
END_FUNCTION_BLOCK
)ST";

std::vector<PouDoc> Build() {
    std::vector<PouDoc> v;
    v.push_back(Fb("TON", kTon));
    v.push_back(Fb("TOF", kTof));
    v.push_back(Fb("TP", kTp));
    static const char* kinds[] = {"CTU", "CTD", "CTUD"};
    // 计数值的类型变体：标准给的是 INT + 四种宽度（matiec counter.txt 同集合）
    static const char* Ts[] = {"INT", "DINT", "LINT", "UDINT", "ULINT"};
    for (const char* k : kinds)
        for (const char* t : Ts) v.push_back(Fb(std::string(k) + (t == std::string("INT") ? "" : "_" + std::string(t)),
                                                CounterBody(k, t)));
    v.push_back(Fb("SR", kSr));
    v.push_back(Fb("RS", kRs));
    v.push_back(Fb("R_TRIG", kRTrig));
    v.push_back(Fb("F_TRIG", kFTrig));
    v.push_back(Fb("DERIVATIVE", kDerivative));
    v.push_back(Fb("INTEGRAL", kIntegral));
    v.push_back(Fb("PID", kPid));
    v.push_back(Fb("RAMP", kRamp));
    v.push_back(Fb("HYSTERESIS", kHysteresis));
    v.push_back(Fb("RTC", kRtc));
    v.push_back(Fb("SEMA", kSema));
    return v;
}

const std::vector<PouDoc>& Lib() {
    static const std::vector<PouDoc> v = Build();
    return v;
}

} // namespace

namespace ladderapp {

const std::vector<PouDoc>& IecStandardLibrary() { return Lib(); }

const PouDoc* FindLibraryPou(const std::string& name) {
    auto hit = [&](const std::vector<PouDoc>& v) -> const PouDoc* {
        auto it = std::find_if(v.begin(), v.end(),
                               [&](const PouDoc& p) { return p.name == name; });
        return it == v.end() ? nullptr : &*it;
    };
    if (const PouDoc* p = hit(Lib())) return p;
    return hit(McMotionLibrary());
}

bool IsLibraryPou(const std::string& name) { return FindLibraryPou(name) != nullptr; }

// ---- 内置运动控制数据类型（MC_* FB 的轴/轴组引用）----
// Id：0 基下标，对应工程 ethercat.axes / ethercat.groups，由装载期按工程配置填写，
// 用户手改视为配置错误（装载期覆盖）。
// bSim：后端标记（TRUE=fake/仿真，FALSE=真实 EtherCAT），内部使用。
// 字段集刻意保持最小：PLCopen 运行时的轴状态不进结构（走 __MC_GET_* 原语），
// 避免每个扫描周期把整轴状态刷进用户可见槽。
const char* kBuiltinTypes = R"ST(
TYPE AXIS_REF : STRUCT
  Id : DINT;
  bSim : BOOL;
END_STRUCT;
END_TYPE
TYPE AXIS_GROUP_REF : STRUCT
  Id : DINT;
END_STRUCT;
END_TYPE
)ST";

const char* IecBuiltinTypeSource() { return kBuiltinTypes; }

} // namespace ladderapp
