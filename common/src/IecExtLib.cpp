// 扩展指令库实现：ST 源码文本 + 查表。分类对齐国产 PLC 扩展指令集的目录
//（日期和时间 / 字符串 / 队列 / 格雷码转换 / 模拟监视 / 模拟波形 /
// 滤波 / PID 控制 / 表格和区间 / 文件操作 / 诊断 / 系统），语义见各块注释。
// BCD 码转换不在库里：引擎原生转换族已实现同拼法同语义（显式/同宽/解码简写，
// 见 TestBcdConversions），库再供一份只会撞"与内建同名"拒绝。
#include "ladderapp/common/IecExtLib.hpp"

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

PouDoc Fn(const std::string& name, const std::string& text) {
    PouDoc p = Fb(name, text);
    p.kind = PouKind::Function;
    return p;
}

// ---- 内部工具（双下划线前缀 = 库私有；用户同名定义会覆盖库版本，属已知约定）----

// 公历日期 → 纪元日数（1970-01-01 = 0）。Howard Hinnant 的 days_from_civil 算法，
// 全程非负（要求年份 >= 1970），所以 IEC 的向零截断除法语义与数学地板除一致。
const char* kDateToDays = R"ST(
FUNCTION __DATE_TO_DAYS : LINT
  VAR_INPUT Y : INT; M : INT; D : INT; END_VAR
  VAR_TEMP y2, era, yoe, mp : LINT; END_VAR
  y2 := Y;
  IF M <= 2 THEN y2 := y2 - 1; END_IF;
  era := y2 / 400;
  yoe := y2 - era * 400;
  mp := (M + 9) MOD 12;
  // 719468 = civil 纪元（0000-03-01）到 unix 纪元（1970-01-01）的天数：
  // 没有它，unix 天数会被解释成公元 53 年（Howard Hinnant 算法的偏移项）。
  __DATE_TO_DAYS := era * 146097 + (365 * yoe + yoe / 4 - yoe / 100) +
                    (153 * mp + 2) / 5 + (D - 1) - 719468;
END_FUNCTION
)ST";

// 纪元日数 → 民用日期打包（高 16 位年、中 8 位月、低 8 位日）。打包成一个 LINT
// 返回，库内其它 FUNCTION 才能不复用 FB 实例地拆字段（FUNCTION 的 VAR 里挂
// FB 实例没有把握，一个打包值没有这种风险）。
const char* kCivilPack = R"ST(
FUNCTION __CIVIL_PACK : LINT
  VAR_INPUT Z : LINT; END_VAR
  VAR_TEMP era, doe, yoe, y2, doy, mp, m, d, zz : LINT; END_VAR
  // 同 __DATE_TO_DAYS：先补 civil→unix 纪元的 719468 天偏移
  zz := Z + 719468;
  era := zz / 146097;
  doe := zz - era * 146097;
  yoe := (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  y2 := yoe + era * 400;
  doy := doe - (365 * yoe + yoe / 4 - yoe / 100);
  mp := (5 * doy + 2) / 153;
  d := doy - (153 * mp + 2) / 5 + 1;
  IF mp < 10 THEN m := mp + 3; ELSE m := mp - 9; END_IF;
  IF m <= 2 THEN y2 := y2 + 1; END_IF;
  __CIVIL_PACK := y2 * 65536 + m * 256 + d;
END_FUNCTION
)ST";

// ---- 日期和时间 ----

const char* kChkLeapYear = R"ST(
FUNCTION ChkLeapYear : BOOL
  VAR_INPUT Year : INT; END_VAR
  ChkLeapYear := (Year MOD 4 = 0) AND ((Year MOD 100 <> 0) OR (Year MOD 400 = 0));
END_FUNCTION
)ST";

const char* kGetDaysOfMonth = R"ST(
FUNCTION GetDaysOfMonth : INT
  VAR_INPUT Year : INT; M : INT; END_VAR
  CASE M OF
  1, 3, 5, 7, 8, 10, 12: GetDaysOfMonth := 31;
  4, 6, 9, 11: GetDaysOfMonth := 30;
  2: IF ChkLeapYear(Year) THEN GetDaysOfMonth := 29; ELSE GetDaysOfMonth := 28; END_IF;
  ELSE GetDaysOfMonth := 0;
  END_CASE;
END_FUNCTION
)ST";

// 星期：0 = 周日 .. 6 = 周六（纪元日 0 = 1970-01-01 是周四）。
const char* kGetDayOfWeek = R"ST(
FUNCTION GetDayOfWeek : INT
  VAR_INPUT D : DATE; END_VAR
  GetDayOfWeek := LINT_TO_INT((DATE_TO_LINT(D) + 4) MOD 7);
END_FUNCTION
)ST";

// ISO 8601 周数：周四法则 —— ISO 周属于星期四所在的公历年。
const char* kGetWeekOfYear = R"ST(
FUNCTION GetWeekOfYear : INT
  VAR_INPUT D : DATE; END_VAR
  VAR_TEMP z, iso, thu, wy, wk, pk : LINT; END_VAR
  z := DATE_TO_LINT(D);
  iso := (z + 3) MOD 7 + 1;
  thu := z + 4 - iso;
  pk := __CIVIL_PACK(thu);
  wy := pk / 65536;
  wk := (thu - __DATE_TO_DAYS(LINT_TO_INT(wy), 1, 1)) / 7 + 1;
  GetWeekOfYear := LINT_TO_INT(wk);
END_FUNCTION
)ST";

// 截断（舍去）到整秒：ms/us/ns 分量清零。
const char* kTruncTime = R"ST(
FUNCTION TruncTime : TIME
  VAR_INPUT T : TIME; END_VAR
  TruncTime := LINT_TO_TIME(TIME_TO_LINT(T) / 1000 * 1000);
END_FUNCTION
)ST";

const char* kTruncDt = R"ST(
FUNCTION TruncDt : DT
  VAR_INPUT D : DT; END_VAR
  TruncDt := LINT_TO_DT(DT_TO_LINT(D) / 1000 * 1000);
END_FUNCTION
)ST";

const char* kTruncTod = R"ST(
FUNCTION TruncTod : TOD
  VAR_INPUT T : TOD; END_VAR
  TruncTod := LINT_TO_TOD(TOD_TO_LINT(T) / 1000 * 1000);
END_FUNCTION
)ST";

const char* kDtToSec = R"ST(
FUNCTION DtToSec : LINT
  VAR_INPUT D : DT; END_VAR
  DtToSec := DT_TO_LINT(D) / 1000;
END_FUNCTION
)ST";

const char* kDateToSec = R"ST(
FUNCTION DateToSec : LINT
  VAR_INPUT D : DATE; END_VAR
  DateToSec := DATE_TO_LINT(D) * 86400;
END_FUNCTION
)ST";

const char* kTodToSec = R"ST(
FUNCTION TodToSec : LINT
  VAR_INPUT T : TOD; END_VAR
  TodToSec := TOD_TO_LINT(T) / 1000;
END_FUNCTION
)ST";

const char* kSecToDt = R"ST(
FUNCTION SecToDt : DT
  VAR_INPUT S : LINT; END_VAR
  SecToDt := LINT_TO_DT(S * 1000);
END_FUNCTION
)ST";

const char* kSecToDate = R"ST(
FUNCTION SecToDate : DATE
  VAR_INPUT S : LINT; END_VAR
  SecToDate := LINT_TO_DATE(S / 86400);
END_FUNCTION
)ST";

const char* kSecToTod = R"ST(
FUNCTION SecToTod : TOD
  VAR_INPUT S : LINT; END_VAR
  SecToTod := LINT_TO_TOD((S MOD 86400) * 1000);
END_FUNCTION
)ST";

const char* kTimeToSec = R"ST(
FUNCTION TimeToSec : LINT
  VAR_INPUT T : TIME; END_VAR
  TimeToSec := TIME_TO_LINT(T) / 1000;
END_FUNCTION
)ST";

const char* kTimeToNanoSec = R"ST(
FUNCTION TimeToNanoSec : LINT
  VAR_INPUT T : TIME; END_VAR
  TimeToNanoSec := TIME_TO_LINT(T) * 1000000;
END_FUNCTION
)ST";

const char* kNanoSecToTime = R"ST(
FUNCTION NanoSecToTime : TIME
  VAR_INPUT NS : LINT; END_VAR
  NanoSecToTime := LINT_TO_TIME(NS / 1000000);
END_FUNCTION
)ST";

const char* kSecToTime = R"ST(
FUNCTION SecToTime : TIME
  VAR_INPUT S : LINT; END_VAR
  SecToTime := LINT_TO_TIME(S * 1000);
END_FUNCTION
)ST";

// 日期的月份提取（1..12）。
const char* kDaysToMonth = R"ST(
FUNCTION DaysToMonth : INT
  VAR_INPUT D : DATE; END_VAR
  DaysToMonth := LINT_TO_INT(__CIVIL_PACK(DATE_TO_LINT(D)) / 256 MOD 256);
END_FUNCTION
)ST";

// 墙上时钟（__SYS_EPOCH_MS = 本地时区纪元毫秒；与 __TIME_MS 逻辑时钟不同源）。
const char* kGetSystemDate = R"ST(
FUNCTION GetSystemDate : DT
  GetSystemDate := LINT_TO_DT(__SYS_EPOCH_MS());
END_FUNCTION
)ST";

const char* kGetSystemTime = R"ST(
FUNCTION GetSystemTime : TOD
  GetSystemTime := LINT_TO_TOD(__SYS_EPOCH_MS() MOD 86400000);
END_FUNCTION
)ST";

const char* kDtToDateStruct = R"ST(
FUNCTION_BLOCK DtToDateStruct
  VAR_INPUT D : DT; END_VAR
  VAR_OUTPUT Year : INT; Month : INT; Day : INT; Hour : INT;
             Minute : INT; Second : INT; MilliSecond : INT; DayOfWeek : INT; END_VAR
  VAR z, ms, pk : LINT; END_VAR
  z := DT_TO_LINT(D);
  ms := z MOD 86400000;
  IF ms < 0 THEN ms := ms + 86400000; END_IF;
  pk := __CIVIL_PACK(z / 86400000);
  Year := LINT_TO_INT(pk / 65536);
  Month := LINT_TO_INT(pk / 256 MOD 256);
  Day := LINT_TO_INT(pk MOD 256);
  DayOfWeek := LINT_TO_INT((z / 86400000 + 4) MOD 7);
  Hour := LINT_TO_INT(ms / 3600000);
  Minute := LINT_TO_INT(ms / 60000 MOD 60);
  Second := LINT_TO_INT(ms / 1000 MOD 60);
  MilliSecond := LINT_TO_INT(ms MOD 1000);
END_FUNCTION_BLOCK
)ST";

const char* kDateStructToDt = R"ST(
FUNCTION_BLOCK DateStructToDt
  VAR_INPUT Year : INT; Month : INT; Day : INT; Hour : INT;
            Minute : INT; Second : INT; MilliSecond : INT; END_VAR
  VAR_OUTPUT D : DT; END_VAR
  D := LINT_TO_DT((__DATE_TO_DAYS(Year, Month, Day) * 86400 +
                   INT_TO_LINT(Hour) * 3600 + INT_TO_LINT(Minute) * 60 +
                   Second) * 1000 + MilliSecond);
END_FUNCTION_BLOCK
)ST";

const char* kGetSystemDateSdt = R"ST(
FUNCTION_BLOCK GetSystemDate_sDT
  VAR_OUTPUT Year : INT; Month : INT; Day : INT; Hour : INT;
             Minute : INT; Second : INT; MilliSecond : INT; DayOfWeek : INT; END_VAR
  VAR ds : DtToDateStruct; END_VAR
  ds(D := GetSystemDate());
  Year := ds.Year; Month := ds.Month; Day := ds.Day; Hour := ds.Hour;
  Minute := ds.Minute; Second := ds.Second; MilliSecond := ds.MilliSecond;
  DayOfWeek := ds.DayOfWeek;
END_FUNCTION_BLOCK
)ST";

// 设置系统时钟：真改本机时钟（Windows SetSystemTime / POSIX clock_settime），
// 权限不足时 xDone = FALSE。
const char* kSetSystemDate = R"ST(
FUNCTION_BLOCK SetSystemDate
  VAR_INPUT Year : INT; Month : INT; Day : INT; Hour : INT;
            Minute : INT; Second : INT; MilliSecond : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; END_VAR
  VAR cd : DateStructToDt; ms : LINT; END_VAR
  cd(Year := Year, Month := Month, Day := Day, Hour := Hour,
     Minute := Minute, Second := Second, MilliSecond := MilliSecond);
  ms := DT_TO_LINT(cd.D);
  xDone := __SYS_SET_CLOCK(ms) <> 0;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcGetSystemDate = R"ST(
FUNCTION_BLOCK SysHC_GetSystemDate
  VAR_OUTPUT Year : INT; Month : INT; Day : INT; Hour : INT;
             Minute : INT; Second : INT; MilliSecond : INT; DayOfWeek : INT; END_VAR
  VAR ds : DtToDateStruct; END_VAR
  ds(D := GetSystemDate());
  Year := ds.Year; Month := ds.Month; Day := ds.Day; Hour := ds.Hour;
  Minute := ds.Minute; Second := ds.Second; MilliSecond := ds.MilliSecond;
  DayOfWeek := ds.DayOfWeek;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcSetSystemDate = R"ST(
FUNCTION_BLOCK SysHC_SetSystemDate
  VAR_INPUT Year : INT; Month : INT; Day : INT; Hour : INT;
            Minute : INT; Second : INT; MilliSecond : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  VAR cd : DateStructToDt; ms : LINT; END_VAR
  cd(Year := Year, Month := Month, Day := Day, Hour := Hour,
     Minute := Minute, Second := Second, MilliSecond := MilliSecond);
  ms := DT_TO_LINT(cd.D);
  xDone := __SYS_SET_CLOCK(ms) <> 0;
  IF xDone THEN uStatus := 0; ELSE uStatus := 1; END_IF;
END_FUNCTION_BLOCK
)ST";

// NTP 对时在仿真环境不可用：xExecute 后一个周期内给 Done + 明确的不支持状态码。
const char* kSysHcNtpClient = R"ST(
FUNCTION_BLOCK SysHC_NTPClient
  VAR_INPUT xExecute : BOOL; sServer : STRING; uTimeout : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : DWORD; END_VAR
  IF xExecute THEN
    xDone := TRUE;
    uStatus := 16#00FF_FFFF;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// ---- 格雷码转换 ----
// 编码 g = x ^ (x >> 1)；解码逐位异或折叠（b = g ^ g>>1 ^ g>>2 ...）。

const char* kByteToGray = R"ST(
FUNCTION BYTE_TO_GRAY : BYTE
  VAR_INPUT IN : BYTE; END_VAR
  BYTE_TO_GRAY := IN XOR SHR(IN, 1);
END_FUNCTION
)ST";

const char* kWordToGray = R"ST(
FUNCTION WORD_TO_GRAY : WORD
  VAR_INPUT IN : WORD; END_VAR
  WORD_TO_GRAY := IN XOR SHR(IN, 1);
END_FUNCTION
)ST";

const char* kDwordToGray = R"ST(
FUNCTION DWORD_TO_GRAY : DWORD
  VAR_INPUT IN : DWORD; END_VAR
  DWORD_TO_GRAY := IN XOR SHR(IN, 1);
END_FUNCTION
)ST";

const char* kGrayToByte = R"ST(
FUNCTION GRAY_TO_BYTE : BYTE
  VAR_INPUT IN : BYTE; END_VAR
  VAR_TEMP x, m : BYTE; END_VAR
  x := IN;
  m := SHR(x, 1);
  WHILE m <> 0 DO
    x := x XOR m;
    m := SHR(m, 1);
  END_WHILE;
  GRAY_TO_BYTE := x;
END_FUNCTION
)ST";

const char* kGrayToWord = R"ST(
FUNCTION GRAY_TO_WORD : WORD
  VAR_INPUT IN : WORD; END_VAR
  VAR_TEMP x, m : WORD; END_VAR
  x := IN;
  m := SHR(x, 1);
  WHILE m <> 0 DO
    x := x XOR m;
    m := SHR(m, 1);
  END_WHILE;
  GRAY_TO_WORD := x;
END_FUNCTION
)ST";

const char* kGrayToDword = R"ST(
FUNCTION GRAY_TO_DWORD : DWORD
  VAR_INPUT IN : DWORD; END_VAR
  VAR_TEMP x, m : DWORD; END_VAR
  x := IN;
  m := SHR(x, 1);
  WHILE m <> 0 DO
    x := x XOR m;
    m := SHR(m, 1);
  END_WHILE;
  GRAY_TO_DWORD := x;
END_FUNCTION
)ST";

// ---- 字符串 ----
// （CONCAT/DELETE/FIND/INSERT/REPLACE/LEFT/LEN/MID/RIGHT 是 IEC 标准内建，已在内
// 建表；ToUCase/ToLCase/TrimL/TrimR/StringSum/AddDelimiter/AddDelimiter_LR/
// SubDelimiter/SubDelimiter_LR/GetByteLen 是扩展内建，由 codegen 直接产码。）
// 只剩 ClearString 是纯 ST：

const char* kClearString = R"ST(
FUNCTION ClearString : STRING
  VAR_INPUT IN : STRING; END_VAR
  ClearString := '';
END_FUNCTION
)ST";

// ---- 队列 / 堆栈 ----
// 数据类型 DINT、容量 128（库不带泛型；接口与汇川一致，数据类型收窄为 DINT）。
// 出队用平移实现（仿真容量下 O(n) 无感），行为与环形队列等价。

const char* kFifo = R"ST(
FUNCTION_BLOCK FIFO
  VAR_INPUT xPush : BOOL; rPushVal : DINT; xPop : BOOL; xClear : BOOL; END_VAR
  VAR_OUTPUT rPopVal : DINT; uCount : UINT; xEmpty : BOOL; xFull : BOOL; END_VAR
  VAR buf : ARRAY[0..127] OF DINT; n : INT := 0; i : INT; END_VAR
  IF xClear THEN n := 0; rPopVal := 0; END_IF;
  IF xPop AND (n > 0) THEN
    rPopVal := buf[0];
    n := n - 1;
    i := 0;
    WHILE i <= 126 DO buf[i] := buf[i + 1]; i := i + 1; END_WHILE;
  END_IF;
  IF xPush AND (n < 128) THEN buf[n] := rPushVal; n := n + 1; END_IF;
  uCount := INT_TO_UINT(n);
  xEmpty := n = 0;
  xFull := n >= 128;
END_FUNCTION_BLOCK
)ST";

const char* kStackFifo = R"ST(
FUNCTION_BLOCK StackFIFO
  VAR_INPUT xPush : BOOL; rPushVal : DINT; xPop : BOOL; xClear : BOOL; END_VAR
  VAR_OUTPUT rPopVal : DINT; uCount : UINT; xEmpty : BOOL; xFull : BOOL; END_VAR
  VAR buf : ARRAY[0..127] OF DINT; n : INT := 0; i : INT; END_VAR
  IF xClear THEN n := 0; rPopVal := 0; END_IF;
  IF xPop AND (n > 0) THEN
    rPopVal := buf[0];
    n := n - 1;
    i := 0;
    WHILE i <= 126 DO buf[i] := buf[i + 1]; i := i + 1; END_WHILE;
  END_IF;
  IF xPush AND (n < 128) THEN buf[n] := rPushVal; n := n + 1; END_IF;
  uCount := INT_TO_UINT(n);
  xEmpty := n = 0;
  xFull := n >= 128;
END_FUNCTION_BLOCK
)ST";

const char* kStackLifo = R"ST(
FUNCTION_BLOCK StackLIFO
  VAR_INPUT xPush : BOOL; rPushVal : DINT; xPop : BOOL; xClear : BOOL; END_VAR
  VAR_OUTPUT rPopVal : DINT; uCount : UINT; xEmpty : BOOL; xFull : BOOL; END_VAR
  VAR buf : ARRAY[0..127] OF DINT; n : INT := 0; END_VAR
  IF xClear THEN n := 0; rPopVal := 0; END_IF;
  IF xPop AND (n > 0) THEN n := n - 1; rPopVal := buf[n]; END_IF;
  IF xPush AND (n < 128) THEN buf[n] := rPushVal; n := n + 1; END_IF;
  uCount := INT_TO_UINT(n);
  xEmpty := n = 0;
  xFull := n >= 128;
END_FUNCTION_BLOCK
)ST";

const char* kStackPush = R"ST(
FUNCTION_BLOCK StackPush
  VAR_INPUT xExecute : BOOL; rVal : DINT; END_VAR
  VAR_OUTPUT xDone : BOOL; xFull : BOOL; uCount : UINT; END_VAR
  VAR buf : ARRAY[0..127] OF DINT; n : INT := 0; END_VAR
  xDone := FALSE;
  IF xExecute AND (n < 128) THEN buf[n] := rVal; n := n + 1; xDone := TRUE; END_IF;
  xFull := n >= 128;
  uCount := INT_TO_UINT(n);
END_FUNCTION_BLOCK
)ST";

// uPos 为 1 基位置（1 = 栈底方向第一个）。
const char* kStackIns = R"ST(
FUNCTION_BLOCK StackIns
  VAR_INPUT xExecute : BOOL; uPos : INT; rVal : DINT; END_VAR
  VAR_OUTPUT xDone : BOOL; uCount : UINT; END_VAR
  VAR buf : ARRAY[0..127] OF DINT; n : INT := 0; i : INT; END_VAR
  xDone := FALSE;
  IF xExecute AND (n < 128) AND (uPos >= 1) AND (uPos <= n + 1) THEN
    i := n;
    WHILE i >= uPos DO buf[i] := buf[i - 1]; i := i - 1; END_WHILE;
    buf[uPos - 1] := rVal;
    n := n + 1;
    xDone := TRUE;
  END_IF;
  uCount := INT_TO_UINT(n);
END_FUNCTION_BLOCK
)ST";

const char* kStackDel = R"ST(
FUNCTION_BLOCK StackDel
  VAR_INPUT xExecute : BOOL; uPos : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; rPopVal : DINT; uCount : UINT; END_VAR
  VAR buf : ARRAY[0..127] OF DINT; n : INT := 0; i : INT; END_VAR
  xDone := FALSE;
  IF xExecute AND (uPos >= 1) AND (uPos <= n) THEN
    rPopVal := buf[uPos - 1];
    i := uPos;
    WHILE i <= n - 1 DO buf[i - 1] := buf[i]; i := i + 1; END_WHILE;
    n := n - 1;
    xDone := TRUE;
  END_IF;
  uCount := INT_TO_UINT(n);
END_FUNCTION_BLOCK
)ST";

// ---- 模拟监视 ----

// 上下限报警（带回差）：QH 高报、QL 低报、Q = 处于上下限之间。
const char* kLimitAlarm = R"ST(
FUNCTION_BLOCK LIMITALARM
  VAR_INPUT X : REAL; H : REAL; L : REAL; HYST : REAL; END_VAR
  VAR_OUTPUT QH : BOOL; QL : BOOL; Q : BOOL; END_VAR
  IF QH THEN
    IF X <= H - HYST THEN QH := FALSE; END_IF;
  ELSIF X > H THEN
    QH := TRUE;
  END_IF;
  IF QL THEN
    IF X >= L + HYST THEN QL := FALSE; END_IF;
  ELSIF X < L THEN
    QL := TRUE;
  END_IF;
  Q := (NOT QH) AND (NOT QL);
END_FUNCTION_BLOCK
)ST";

// ---- 模拟波形 ----

// 闪烁：周期 T 的方波（逻辑时钟源，仿真可复现）。
const char* kBlink = R"ST(
FUNCTION_BLOCK BLINK
  VAR_INPUT ENABLE : BOOL; T : TIME; END_VAR
  VAR_OUTPUT OUT : BOOL; END_VAR
  VAR t0, now, half : LINT; END_VAR
  IF NOT ENABLE THEN
    OUT := FALSE;
    t0 := -1;
  ELSE
    now := __TIME_MS();
    half := TIME_TO_LINT(DIVTIME(T, 2));
    IF half <= 0 THEN half := 1; END_IF;
    IF t0 < 0 THEN t0 := now; OUT := TRUE; END_IF;
    IF now - t0 >= half THEN t0 := now; OUT := NOT OUT; END_IF;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// 波形发生器：0 正弦 / 1 方波 / 2 三角 / 3 斜坡（缺省斜坡），相位 0..1。
const char* kGen = R"ST(
FUNCTION_BLOCK GEN
  VAR_INPUT ENABLE : BOOL; MODE : INT; PERIOD : TIME;
            AMPLITUDE : REAL; OFFSET : REAL; END_VAR
  VAR_OUTPUT OUT : REAL; END_VAR
  VAR t0, p, ph : LINT; r : REAL; END_VAR
  p := TIME_TO_LINT(PERIOD);
  IF p <= 0 THEN p := 1000; END_IF;
  IF NOT ENABLE THEN
    OUT := OFFSET;
    t0 := -1;
  ELSE
    IF t0 < 0 THEN t0 := __TIME_MS(); END_IF;
    ph := (__TIME_MS() - t0) MOD p;
    r := LINT_TO_REAL(ph) / LINT_TO_REAL(p);
    CASE MODE OF
    0: OUT := AMPLITUDE * SIN(6.2831853 * r) + OFFSET;
    1: IF r < 0.5 THEN OUT := AMPLITUDE + OFFSET; ELSE OUT := OFFSET - AMPLITUDE; END_IF;
    2: IF r < 0.5 THEN OUT := 4.0 * AMPLITUDE * r - AMPLITUDE + OFFSET;
       ELSE OUT := OFFSET + 3.0 * AMPLITUDE - 4.0 * AMPLITUDE * r; END_IF;
    ELSE OUT := 2.0 * AMPLITUDE * r - AMPLITUDE + OFFSET;
    END_CASE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// 频率测量：WINDOW 窗口内数上升沿，FREQ = 沿数 / 窗口秒数（Hz）。
const char* kFreqMeas = R"ST(
FUNCTION_BLOCK FREQ_MEAS
  VAR_INPUT IN : BOOL; WINDOW : TIME; END_VAR
  VAR_OUTPUT FREQ : REAL; END_VAR
  VAR prev : BOOL := FALSE; cnt : DINT := 0; t0, now, span : LINT; END_VAR
  now := __TIME_MS();
  IF (NOT prev) AND IN THEN cnt := cnt + 1; END_IF;
  prev := IN;
  IF t0 < 0 THEN t0 := now; END_IF;
  span := now - t0;
  IF (span >= TIME_TO_LINT(WINDOW)) AND (span > 0) THEN
    FREQ := DINT_TO_REAL(cnt) * 1000.0 / LINT_TO_REAL(span);
    cnt := 0;
    t0 := now;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// ---- 滤波 ----
// 全部 xEn 使能、rIn 输入、rOut 输出；除一阶滞后外时间量都在扫描周期层。

const char* kArithAvgFilter = R"ST(
FUNCTION_BLOCK ArithmeticAverageFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; uN : INT; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR hist : ARRAY[0..7] OF REAL; n, cnt, i : INT; sum : REAL; END_VAR
  IF xEn THEN
    i := 7;
    WHILE i >= 1 DO hist[i] := hist[i - 1]; i := i - 1; END_WHILE;
    hist[0] := rIn;
    IF n < 8 THEN n := n + 1; END_IF;
    cnt := uN;
    IF cnt < 1 THEN cnt := 1; END_IF;
    IF cnt > n THEN cnt := n; END_IF;
    sum := 0.0;
    FOR i := 0 TO 7 DO
      IF i < cnt THEN sum := sum + hist[i]; END_IF;
    END_FOR;
    rOut := sum / INT_TO_REAL(cnt);
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kRecAvgFilter = R"ST(
FUNCTION_BLOCK RecursiveAverageFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; uN : INT; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR cnt : INT; END_VAR
  cnt := uN;
  IF cnt < 1 THEN cnt := 1; END_IF;
  IF xEn THEN rOut := rOut + (rIn - rOut) / INT_TO_REAL(cnt); END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kWrecAvgFilter = R"ST(
FUNCTION_BLOCK WeightRecursiveAverageFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; rW : REAL; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR w : REAL; END_VAR
  w := rW;
  IF w < 0.0 THEN w := 0.0; END_IF;
  IF w > 1.0 THEN w := 1.0; END_IF;
  IF xEn THEN rOut := w * rIn + (1.0 - w) * rOut; END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kMedianFilter = R"ST(
FUNCTION_BLOCK MedianFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR a, b, c, o1, o2, o3, t : REAL; END_VAR
  IF xEn THEN
    c := b; b := a; a := rIn;
    o1 := a; o2 := b; o3 := c;
    IF o2 < o1 THEN t := o1; o1 := o2; o2 := t; END_IF;
    IF o3 < o2 THEN t := o2; o2 := o3; o3 := t; END_IF;
    IF o2 < o1 THEN t := o1; o1 := o2; o2 := t; END_IF;
    rOut := o2;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// 中位值平均：4 点排序后去掉最大/最小，中间两值平均。
const char* kMedianAvgFilter = R"ST(
FUNCTION_BLOCK MedianAverageFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR s0, s1, s2, s3, t : REAL; END_VAR
  IF xEn THEN
    s3 := s2; s2 := s1; s1 := s0; s0 := rIn;
    IF s1 < s0 THEN t := s0; s0 := s1; s1 := t; END_IF;
    IF s2 < s1 THEN t := s1; s1 := s2; s2 := t; END_IF;
    IF s3 < s2 THEN t := s2; s2 := s3; s3 := t; END_IF;
    IF s1 < s0 THEN t := s0; s0 := s1; s1 := t; END_IF;
    IF s2 < s1 THEN t := s1; s1 := s2; s2 := t; END_IF;
    IF s1 < s0 THEN t := s0; s0 := s1; s1 := t; END_IF;
    rOut := (s1 + s2) / 2.0;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kLimitingFilter = R"ST(
FUNCTION_BLOCK LimitingFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; rMaxDelta : REAL; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR cand : REAL; END_VAR
  IF xEn THEN
    cand := rIn;
    IF rIn > rOut + rMaxDelta THEN cand := rOut + rMaxDelta; END_IF;
    IF rIn < rOut - rMaxDelta THEN cand := rOut - rMaxDelta; END_IF;
    rOut := cand;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kLimitingAvgFilter = R"ST(
FUNCTION_BLOCK LimitingAverageFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; rMaxDelta : REAL; uN : INT; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR hist : ARRAY[0..3] OF REAL; n, cnt, i : INT; cand, sum : REAL; END_VAR
  IF xEn THEN
    cand := rIn;
    IF rIn > rOut + rMaxDelta THEN cand := rOut + rMaxDelta; END_IF;
    IF rIn < rOut - rMaxDelta THEN cand := rOut - rMaxDelta; END_IF;
    i := 3;
    WHILE i >= 1 DO hist[i] := hist[i - 1]; i := i - 1; END_WHILE;
    hist[0] := cand;
    IF n < 4 THEN n := n + 1; END_IF;
    cnt := uN;
    IF cnt < 1 THEN cnt := 1; END_IF;
    IF cnt > n THEN cnt := n; END_IF;
    sum := 0.0;
    FOR i := 0 TO 3 DO
      IF i < cnt THEN sum := sum + hist[i]; END_IF;
    END_FOR;
    rOut := sum / INT_TO_REAL(cnt);
  END_IF;
END_FUNCTION_BLOCK
)ST";

// 限幅 + 消抖：限幅后的值须连续 uK 个周期不变才更新输出。
const char* kLimitingDebounceFilter = R"ST(
FUNCTION_BLOCK LimitingDebounceFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; rMaxDelta : REAL; uK : INT; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR cand : REAL; k, cnt : INT; END_VAR
  k := uK;
  IF k < 1 THEN k := 1; END_IF;
  IF xEn THEN
    cand := rIn;
    IF rIn > rOut + rMaxDelta THEN cand := rOut + rMaxDelta; END_IF;
    IF rIn < rOut - rMaxDelta THEN cand := rOut - rMaxDelta; END_IF;
    IF cand = rOut THEN
      cnt := 0;
    ELSE
      cnt := cnt + 1;
      IF cnt >= k THEN rOut := cand; cnt := 0; END_IF;
    END_IF;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kDebounceFilter = R"ST(
FUNCTION_BLOCK DebounceFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; uK : INT; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR last : REAL; k, cnt : INT; END_VAR
  k := uK;
  IF k < 1 THEN k := 1; END_IF;
  IF xEn THEN
    IF rIn = last THEN
      cnt := cnt + 1;
      IF cnt >= k THEN rOut := rIn; END_IF;
    ELSE
      cnt := 0;
    END_IF;
    last := rIn;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// 一阶滞后：y += (x - y) * CYCLE / (T + CYCLE)。
const char* kFirstOrderLagFilter = R"ST(
FUNCTION_BLOCK FirstOrderLagFilter
  VAR_INPUT xEn : BOOL; rIn : REAL; T : TIME; CYCLE : TIME; END_VAR
  VAR_OUTPUT rOut : REAL; END_VAR
  VAR dt, tt : REAL; END_VAR
  dt := TIME_TO_REAL(CYCLE);
  tt := TIME_TO_REAL(T);
  IF tt + dt <= 0.0 THEN tt := 1.0; END_IF;
  IF xEn THEN rOut := rOut + (rIn - rOut) * dt / (tt + dt); END_IF;
END_FUNCTION_BLOCK
)ST";

// ---- PID 控制 ----
// PD：比例 + 微分（无积分项）。
const char* kPd = R"ST(
FUNCTION_BLOCK PD
  VAR_INPUT AUTO : BOOL; PV : REAL; SP : REAL; X0 : REAL;
            KP : REAL; TD : REAL; CYCLE : TIME; END_VAR
  VAR_OUTPUT XOUT : REAL := 0.0; END_VAR
  VAR ERROR : REAL; DTERM : DERIVATIVE; END_VAR
  ERROR := PV - SP;
  DTERM(RUN := AUTO, XIN := ERROR, CYCLE := CYCLE);
  XOUT := KP * ERROR + DTERM.XOUT * TD;
END_FUNCTION_BLOCK
)ST";

// PID_FIXCYCLE：与 PID 同参数（CYCLE 可手设，名字保留汇川指令面）。
const char* kPidFixcycle = R"ST(
FUNCTION_BLOCK PID_FIXCYCLE
  VAR_INPUT AUTO : BOOL; PV : REAL; SP : REAL; X0 : REAL;
            KP : REAL; TR : REAL; TD : REAL; CYCLE : TIME; END_VAR
  VAR_OUTPUT XOUT : REAL := 0.0; END_VAR
  VAR pid : PID; END_VAR
  pid(AUTO := AUTO, PV := PV, SP := SP, X0 := X0, KP := KP,
      TR := TR, TD := TD, CYCLE := CYCLE);
  XOUT := pid.XOUT;
END_FUNCTION_BLOCK
)ST";

// PID_AT / PID_ATC：自整定为**占位实现** —— xTune 置位后 10 s 回当前参数并给
// Done，控制行为始终等同 PID（双极性温度版 ATC 同体）。真正的继电反馈整定
// 需要现场阶跃激励，仿真环境无法可靠完成，README 记录此口径。
const char* kPidAt = R"ST(
FUNCTION_BLOCK PID_AT
  VAR_INPUT AUTO : BOOL; xTune : BOOL; PV : REAL; SP : REAL; X0 : REAL;
            KP : REAL; TR : REAL; TD : REAL; CYCLE : TIME; END_VAR
  VAR_OUTPUT XOUT : REAL := 0.0; xTuneDone : BOOL := FALSE;
             KP_OUT : REAL := 0.0; TR_OUT : REAL := 0.0; TD_OUT : REAL := 0.0; END_VAR
  VAR pid : PID; t0 : LINT := -1; END_VAR
  pid(AUTO := AUTO, PV := PV, SP := SP, X0 := X0, KP := KP,
      TR := TR, TD := TD, CYCLE := CYCLE);
  XOUT := pid.XOUT;
  IF xTune AND (NOT xTuneDone) THEN
    IF t0 < 0 THEN t0 := __TIME_MS(); END_IF;
    IF __TIME_MS() - t0 >= 10000 THEN
      KP_OUT := KP;
      TR_OUT := TR;
      TD_OUT := TD;
      xTuneDone := TRUE;
    END_IF;
  ELSE
    t0 := -1;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kPidAtc = R"ST(
FUNCTION_BLOCK PID_ATC
  VAR_INPUT AUTO : BOOL; xTune : BOOL; PV : REAL; SP : REAL; X0 : REAL;
            KP : REAL; TR : REAL; TD : REAL; CYCLE : TIME; END_VAR
  VAR_OUTPUT XOUT : REAL := 0.0; xTuneDone : BOOL := FALSE;
             KP_OUT : REAL := 0.0; TR_OUT : REAL := 0.0; TD_OUT : REAL := 0.0; END_VAR
  VAR pid : PID; t0 : LINT := -1; END_VAR
  pid(AUTO := AUTO, PV := PV, SP := SP, X0 := X0, KP := KP,
      TR := TR, TD := TD, CYCLE := CYCLE);
  XOUT := pid.XOUT;
  IF xTune AND (NOT xTuneDone) THEN
    IF t0 < 0 THEN t0 := __TIME_MS(); END_IF;
    IF __TIME_MS() - t0 >= 10000 THEN
      KP_OUT := KP;
      TR_OUT := TR;
      TD_OUT := TD;
      xTuneDone := TRUE;
    END_IF;
  ELSE
    t0 := -1;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// ---- 表格和区间 ----
// 记录表固定 ARRAY[0..63] OF REAL（库不带泛型与开放数组）。

const char* kWsumTab = R"ST(
FUNCTION WSUM_TAB : REAL
  VAR_INPUT A : ARRAY[0..63] OF REAL; W : ARRAY[0..63] OF REAL; END_VAR
  VAR_TEMP i : INT; s : REAL; END_VAR
  s := 0.0;
  FOR i := 0 TO 63 DO s := s + A[i] * W[i]; END_FOR;
  WSUM_TAB := s;
END_FUNCTION
)ST";

const char* kMeanTab = R"ST(
FUNCTION MEAN_TAB : REAL
  VAR_INPUT A : ARRAY[0..63] OF REAL; END_VAR
  VAR_TEMP i : INT; s : REAL; END_VAR
  s := 0.0;
  FOR i := 0 TO 63 DO s := s + A[i]; END_FOR;
  MEAN_TAB := s / 64.0;
END_FUNCTION
)ST";

// 死区：X 落在 [L, H] 内输出 0，否则原值。
const char* kBzandTab = R"ST(
FUNCTION BZAND_TAB : REAL
  VAR_INPUT X : REAL; L : REAL; H : REAL; END_VAR
  IF (X >= L) AND (X <= H) THEN BZAND_TAB := 0.0; ELSE BZAND_TAB := X; END_IF;
END_FUNCTION
)ST";

// 区域：X 是否在 [L, H] 内。
const char* kZoneTab = R"ST(
FUNCTION ZONE_TAB : BOOL
  VAR_INPUT X : REAL; L : REAL; H : REAL; END_VAR
  ZONE_TAB := (X >= L) AND (X <= H);
END_FUNCTION
)ST";

// 定坐标：(X1,Y1)-(X2,Y2) 两点线性映射，输出夹在 Y1/Y2 之间。
const char* kSclTab = R"ST(
FUNCTION SCL_TAB : REAL
  VAR_INPUT X : REAL; X1 : REAL; X2 : REAL; Y1 : REAL; Y2 : REAL; END_VAR
  VAR_TEMP y, lo, hi : REAL; END_VAR
  IF X2 = X1 THEN
    y := Y1;
  ELSE
    y := Y1 + (X - X1) * (Y2 - Y1) / (X2 - X1);
  END_IF;
  lo := MIN(Y1, Y2);
  hi := MAX(Y1, Y2);
  SCL_TAB := LIMIT(lo, y, hi);
END_FUNCTION
)ST";

// 全部复位：DST 清零。排序：SRC 拷贝到 DST 后冒泡升序。调用形态
// s(SRC := a, DST => a)（先拷入、后拷回，同一变量安全）。
const char* kZrstTab = R"ST(
FUNCTION_BLOCK ZRST_TAB
  VAR_OUTPUT DST : ARRAY[0..63] OF REAL; END_VAR
  VAR i : INT; END_VAR
  FOR i := 0 TO 63 DO DST[i] := 0.0; END_FOR;
END_FUNCTION_BLOCK
)ST";

const char* kSortTab = R"ST(
FUNCTION_BLOCK SORT_TAB
  VAR_INPUT SRC : ARRAY[0..63] OF REAL; END_VAR
  VAR_OUTPUT DST : ARRAY[0..63] OF REAL; END_VAR
  VAR_TEMP i, j : INT; t : REAL; END_VAR
  FOR i := 0 TO 63 DO DST[i] := SRC[i]; END_FOR;
  FOR i := 0 TO 62 DO
    FOR j := 0 TO 62 - i DO
      IF DST[j] > DST[j + 1] THEN
        t := DST[j]; DST[j] := DST[j + 1]; DST[j + 1] := t;
      END_IF;
    END_FOR;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

// 记录检索族：uIdx 为 1 基下标（0 = 未找到）。
const char* kRecSearch = R"ST(
FUNCTION_BLOCK RecSearch
  VAR_INPUT KEY : REAL; A : ARRAY[0..63] OF REAL; END_VAR
  VAR_OUTPUT uIdx : INT := 0; xFound : BOOL := FALSE; END_VAR
  VAR i : INT; END_VAR
  uIdx := 0; xFound := FALSE;
  FOR i := 0 TO 63 DO
    IF (NOT xFound) AND (A[i] = KEY) THEN uIdx := i + 1; xFound := TRUE; END_IF;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

const char* kRecRangeSearch = R"ST(
FUNCTION_BLOCK RecRangeSearch
  VAR_INPUT LO : REAL; HI : REAL; A : ARRAY[0..63] OF REAL; END_VAR
  VAR_OUTPUT uCount : INT := 0; END_VAR
  VAR i : INT; rlo, rhi : REAL; END_VAR
  rlo := MIN(LO, HI);
  rhi := MAX(LO, HI);
  uCount := 0;
  FOR i := 0 TO 63 DO
    IF (A[i] >= rlo) AND (A[i] <= rhi) THEN uCount := uCount + 1; END_IF;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

const char* kRecSort = R"ST(
FUNCTION_BLOCK RecSort
  VAR_INPUT SRC : ARRAY[0..63] OF REAL; END_VAR
  VAR_OUTPUT DST : ARRAY[0..63] OF REAL; END_VAR
  VAR i, j : INT; t : REAL; END_VAR
  FOR i := 0 TO 63 DO DST[i] := SRC[i]; END_FOR;
  FOR i := 0 TO 62 DO
    FOR j := i + 1 TO 63 DO
      IF DST[j] < DST[i] THEN t := DST[i]; DST[i] := DST[j]; DST[j] := t; END_IF;
    END_FOR;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

// 记录数：固定容量 64（返回的是表容量，仿真表没有"尾部空洞"概念）。
const char* kRecNum = R"ST(
FUNCTION RecNum : INT
  VAR_INPUT A : ARRAY[0..63] OF REAL; END_VAR
  RecNum := 64;
END_FUNCTION
)ST";

const char* kRecMax = R"ST(
FUNCTION_BLOCK RecMax
  VAR_INPUT A : ARRAY[0..63] OF REAL; END_VAR
  VAR_OUTPUT rValue : REAL; uIdx : INT := 1; END_VAR
  VAR i : INT; END_VAR
  rValue := A[0];
  uIdx := 1;
  FOR i := 1 TO 63 DO
    IF A[i] > rValue THEN rValue := A[i]; uIdx := i + 1; END_IF;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

const char* kRecMin = R"ST(
FUNCTION_BLOCK RecMin
  VAR_INPUT A : ARRAY[0..63] OF REAL; END_VAR
  VAR_OUTPUT rValue : REAL; uIdx : INT := 1; END_VAR
  VAR i : INT; END_VAR
  rValue := A[0];
  uIdx := 1;
  FOR i := 1 TO 63 DO
    IF A[i] < rValue THEN rValue := A[i]; uIdx := i + 1; END_IF;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

// 斜坡：OUT 以 RateUp/RateDown（每秒）朝 SP 逼近。
const char* kRampTab = R"ST(
FUNCTION_BLOCK RAMP_TAB
  VAR_INPUT RUN : BOOL; SP : REAL; RateUp : REAL; RateDown : REAL; CYCLE : TIME; END_VAR
  VAR_OUTPUT OUT : REAL := 0.0; BUSY : BOOL := FALSE; END_VAR
  VAR stepU, stepD : REAL; END_VAR
  stepU := RateUp * TIME_TO_REAL(CYCLE) / 1000.0;
  stepD := RateDown * TIME_TO_REAL(CYCLE) / 1000.0;
  IF RUN THEN
    BUSY := TRUE;
    IF OUT < SP THEN
      OUT := MIN(OUT + stepU, SP);
    ELSIF OUT > SP THEN
      OUT := MAX(OUT - stepD, SP);
    ELSE
      BUSY := FALSE;
    END_IF;
  ELSE
    BUSY := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// ---- 文件操作 ----
// FB 包装 __FILE_* 内建。句柄 hFile 为 DINT（0 = 无效）；uStatus 0 成功 / 1 失败。
// 读按行（FileRead2/FileGets2 读一行到 sData，xEOF 报告文件结束）；写按行。
// 变量读写（FileWriteVar2/FileReadVar2）按文本值：整/实为空白分隔记号，串为一行。

const char* kFileOpen2 = R"ST(
FUNCTION_BLOCK FileOpen2
  VAR_INPUT xExecute : BOOL; sFileName : STRING; uMode : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; hFile : DINT := 0; uStatus : INT; END_VAR
  VAR m : STRING; t : DINT; END_VAR
  IF xExecute THEN
    m := 'r';
    IF uMode = 1 THEN m := 'w'; ELSIF uMode = 2 THEN m := 'a'; END_IF;
    t := __FILE_OPEN(sFileName, m);
    IF t <> 0 THEN hFile := t; uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileClose2 = R"ST(
FUNCTION_BLOCK FileClose2
  VAR_INPUT xExecute : BOOL; hFile : DINT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __FILE_CLOSE(hFile) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileRead2 = R"ST(
FUNCTION_BLOCK FileRead2
  VAR_INPUT xExecute : BOOL; hFile : DINT; END_VAR
  VAR_OUTPUT sData : STRING; xEOF : BOOL; xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    sData := __FILE_GETS(hFile);
    xEOF := __FILE_EOF(hFile) <> 0;
    uStatus := 0;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileWrite2 = R"ST(
FUNCTION_BLOCK FileWrite2
  VAR_INPUT xExecute : BOOL; hFile : DINT; sData : STRING; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __FILE_PUTS(hFile, sData) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileCopy2 = R"ST(
FUNCTION_BLOCK FileCopy2
  VAR_INPUT xExecute : BOOL; sSrcName : STRING; sDstName : STRING; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __FILE_COPY(sSrcName, sDstName) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileRemove2 = R"ST(
FUNCTION_BLOCK FileRemove2
  VAR_INPUT xExecute : BOOL; sFileName : STRING; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __FILE_REMOVE(sFileName) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileRename2 = R"ST(
FUNCTION_BLOCK FileRename2
  VAR_INPUT xExecute : BOOL; sOldName : STRING; sNewName : STRING; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __FILE_RENAME(sOldName, sNewName) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileWriteVar2 = R"ST(
FUNCTION_BLOCK FileWriteVar2
  VAR_INPUT xExecute : BOOL; hFile : DINT; rVar : LREAL; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __FILE_WRITE_VAL(hFile, rVar) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileReadVar2 = R"ST(
FUNCTION_BLOCK FileReadVar2
  VAR_INPUT xExecute : BOOL; hFile : DINT; END_VAR
  VAR_OUTPUT rVar : LREAL := 0.0; xEOF : BOOL; xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    rVar := __FILE_READ_VAL_R(hFile);
    xEOF := __FILE_EOF(hFile) <> 0;
    uStatus := 0;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileSeek2 = R"ST(
FUNCTION_BLOCK FileSeek2
  VAR_INPUT xExecute : BOOL; hFile : DINT; uPos : DINT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __FILE_SEEK(hFile, uPos) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileGets2 = R"ST(
FUNCTION_BLOCK FileGets2
  VAR_INPUT xExecute : BOOL; hFile : DINT; END_VAR
  VAR_OUTPUT sData : STRING; xEOF : BOOL; xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    sData := __FILE_GETS(hFile);
    xEOF := __FILE_EOF(hFile) <> 0;
    uStatus := 0;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFilePuts2 = R"ST(
FUNCTION_BLOCK FilePuts2
  VAR_INPUT xExecute : BOOL; hFile : DINT; sData : STRING; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __FILE_PUTS(hFile, sData) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kDirCreate2 = R"ST(
FUNCTION_BLOCK DirCreate2
  VAR_INPUT xExecute : BOOL; sDirName : STRING; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __DIR_CREATE(sDirName) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kDirRemove2 = R"ST(
FUNCTION_BLOCK DirRemove2
  VAR_INPUT xExecute : BOOL; sDirName : STRING; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    IF __DIR_REMOVE(sDirName) <> 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileTell = R"ST(
FUNCTION_BLOCK FileTell
  VAR_INPUT xExecute : BOOL; hFile : DINT; END_VAR
  VAR_OUTPUT uPos : DINT := 0; xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    uPos := __FILE_TELL(hFile);
    IF uPos >= 0 THEN uStatus := 0; ELSE uStatus := 1; END_IF;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kFileFindList = R"ST(
FUNCTION_BLOCK FileFindList
  VAR_INPUT xExecute : BOOL; sPattern : STRING; END_VAR
  VAR_OUTPUT sList : STRING; xDone : BOOL; uStatus : INT; END_VAR
  IF xExecute THEN
    sList := __FILE_FIND(sPattern);
    uStatus := 0;
    xDone := TRUE;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// ---- 诊断（SysHC_* 为硬件诊断口，仿真返回空闲值）----

const char* kSysHcCpuDiagnose = R"ST(
FUNCTION_BLOCK SysHC_CPUDiagnose
  VAR_OUTPUT xDone : BOOL; uStatus : INT;
             rCpuUsage : REAL; rMemUsage : REAL; rTaskUsage : REAL; END_VAR
  xDone := TRUE;
  uStatus := 0;
  rCpuUsage := 0.0;
  rMemUsage := 0.0;
  rTaskUsage := 0.0;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcMbRtuDeviceDiag = R"ST(
FUNCTION_BLOCK SysHC_ModbusRtuDeviceDiagnose
  VAR_INPUT xExecute : BOOL; uNode : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; uErrInfo : DINT; END_VAR
  IF xExecute THEN
    xDone := TRUE; uStatus := 0; uErrInfo := 0;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcMbRtuSlaveDiag = R"ST(
FUNCTION_BLOCK SysHC_ModbusRtuSlaveDiagnose
  VAR_INPUT xExecute : BOOL; uNode : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; uErrInfo : DINT; END_VAR
  IF xExecute THEN
    xDone := TRUE; uStatus := 0; uErrInfo := 0;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcMbTcpDeviceDiag = R"ST(
FUNCTION_BLOCK SysHC_ModbusTcpDeviceDiagnose
  VAR_INPUT xExecute : BOOL; uNode : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; uErrInfo : DINT; END_VAR
  IF xExecute THEN
    xDone := TRUE; uStatus := 0; uErrInfo := 0;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcMbTcpSlaveDiag = R"ST(
FUNCTION_BLOCK SysHC_ModbusTcpSlaveDiagnose
  VAR_INPUT xExecute : BOOL; uNode : INT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : INT; uErrInfo : DINT; END_VAR
  IF xExecute THEN
    xDone := TRUE; uStatus := 0; uErrInfo := 0;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcGetAllGl20 = R"ST(
FUNCTION_BLOCK SysHC_GetAllGL20ModuleInfo
  VAR_OUTPUT uCount : INT := 0; xDone : BOOL; END_VAR
  uCount := 0;
  xDone := TRUE;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcGetGl20 = R"ST(
FUNCTION_BLOCK SysHC_GetGL20ModuleInfo
  VAR_INPUT uSlot : INT; END_VAR
  VAR_OUTPUT xValid : BOOL := FALSE; uStatus : INT := 0; uType : INT := 0; END_VAR
  xValid := FALSE;
  uStatus := 0;
  uType := 0;
END_FUNCTION_BLOCK
)ST";

// ---- 系统 ----

const char* kSysHcCpuInfo = R"ST(
FUNCTION_BLOCK SysHC_CPUInfo
  VAR_OUTPUT xDone : BOOL; sModel : STRING; sVendor : STRING;
             uCoreCount : DINT; uUpTimeSec : DINT; END_VAR
  xDone := TRUE;
  sModel := 'LadderApp Simulator';
  sVendor := 'LadderApp';
  uCoreCount := 0;
  uUpTimeSec := 0;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcHwInfo = R"ST(
FUNCTION_BLOCK SysHC_HWInfo
  VAR_OUTPUT xDone : BOOL; sModel : STRING; sSerial : STRING; END_VAR
  xDone := TRUE;
  sModel := 'Generic PC';
  sSerial := 'SIM-0000';
END_FUNCTION_BLOCK
)ST";

const char* kSysHcSwInfo = R"ST(
FUNCTION_BLOCK SysHC_SWInfo
  VAR_OUTPUT xDone : BOOL; sRuntime : STRING; sKernel : STRING; END_VAR
  xDone := TRUE;
  sRuntime := 'LadderApp Runtime 1.0';
  sKernel := 'irvm';
END_FUNCTION_BLOCK
)ST";

const char* kSysHcUDiskPath = R"ST(
FUNCTION SysHC_UDiskPath : STRING
  SysHC_UDiskPath := '';
END_FUNCTION
)ST";

const char* kSysHcNetworkConfig = R"ST(
FUNCTION_BLOCK SysHC_NetworkConfig
  VAR_INPUT xExecute : BOOL; sIP : STRING; sMask : STRING; sGateway : STRING; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : DWORD; END_VAR
  IF xExecute THEN
    xDone := TRUE;
    uStatus := 16#00FF_FFFF;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcNetworkInfo = R"ST(
FUNCTION_BLOCK SysHC_NetworkInfo
  VAR_OUTPUT xDone : BOOL; sIP : STRING; sMask : STRING; sGateway : STRING; END_VAR
  xDone := TRUE;
  sIP := '127.0.0.1';
  sMask := '255.255.255.0';
  sGateway := '0.0.0.0';
END_FUNCTION_BLOCK
)ST";

const char* kGetBootVersion = R"ST(
FUNCTION GetBootVersion : STRING
  GetBootVersion := '1.0.0';
END_FUNCTION
)ST";

const char* kGetPlcVersion = R"ST(
FUNCTION GetPLCVersion : STRING
  GetPLCVersion := '1.0.0';
END_FUNCTION
)ST";

const char* kGetProductName = R"ST(
FUNCTION GetProductName : STRING
  GetProductName := 'LadderApp PLC';
END_FUNCTION
)ST";

const char* kGetRuntimeVersion = R"ST(
FUNCTION GetRuntimeVersion : STRING
  GetRuntimeVersion := '1.0.0';
END_FUNCTION
)ST";

const char* kGetSerialNumber = R"ST(
FUNCTION GetSerialNumber : STRING
  GetSerialNumber := 'SIM-0000-0000';
END_FUNCTION
)ST";

const char* kGetFpgaLogicVersion = R"ST(
FUNCTION GetFPGALogicVersion : STRING
  GetFPGALogicVersion := 'N/A';
END_FUNCTION
)ST";

const char* kGetFpgaSoftwareVersion = R"ST(
FUNCTION GetFPGASoftwareVersion : STRING
  GetFPGASoftwareVersion := 'N/A';
END_FUNCTION
)ST";

const char* kDiagnosticMessage = R"ST(
FUNCTION_BLOCK DiagnosticMessage
  VAR_OUTPUT sMessage : STRING; uCount : INT := 0; END_VAR
  sMessage := '';
  uCount := 0;
END_FUNCTION_BLOCK
)ST";

// 掉电保存：仿真运行时没有持久化后端，保存为无操作成功。
const char* kSysHcSaveAllRetains = R"ST(
FUNCTION_BLOCK SysHC_SaveAllRetains
  VAR_INPUT xExecute : BOOL; END_VAR
  VAR_OUTPUT xDone : BOOL; END_VAR
  xDone := xExecute;
END_FUNCTION_BLOCK
)ST";

const char* kGetCpuIoModuleDiagnose = R"ST(
FUNCTION_BLOCK GET_CPU_IOMODULE_DIAGNOSE
  VAR_OUTPUT uStatus : INT := 0; xError : BOOL := FALSE; END_VAR
  uStatus := 0;
  xError := FALSE;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcAppbackup = R"ST(
FUNCTION_BLOCK SysHC_Appbackup
  VAR_INPUT xExecute : BOOL; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : DWORD; END_VAR
  IF xExecute THEN
    xDone := TRUE;
    uStatus := 16#00FF_FFFF;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcGetPersistentInfo = R"ST(
FUNCTION_BLOCK SysHC_GetPersistentDataInfo
  VAR_OUTPUT xDone : BOOL; uSize : DINT := 0; uCount : DINT := 0; END_VAR
  xDone := TRUE;
  uSize := 0;
  uCount := 0;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcReadPersistent = R"ST(
FUNCTION_BLOCK SysHC_ReadPersistentData
  VAR_INPUT xExecute : BOOL; uOffset : DINT; uSize : DINT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : DWORD; END_VAR
  IF xExecute THEN
    xDone := TRUE;
    uStatus := 16#00FF_FFFF;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kSysHcWritePersistent = R"ST(
FUNCTION_BLOCK SysHC_WritePersistentData
  VAR_INPUT xExecute : BOOL; uOffset : DINT; uSize : DINT; END_VAR
  VAR_OUTPUT xDone : BOOL; uStatus : DWORD; END_VAR
  IF xExecute THEN
    xDone := TRUE;
    uStatus := 16#00FF_FFFF;
  ELSE
    xDone := FALSE;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// ============================================================================
// 基础工具（位逻辑 / 选择 / 定时器 / 比较）——对齐目标工具箱"基础指令"目录。
// 数组形参一律定界 ARRAY[0..63]，N 为参与元素个数（与表格族同口径）；
// 需要按引用改写的用 VAR_IN_OUT（IN_OUT 聚合已支持逐槽改址）。
// ============================================================================

// ---- 位逻辑运算 ----
// 边沿检测：Q 在 IN 上升/下降沿的一个扫描周期为真（Up/Down/PLS/PLF 同语义的
// 四个名字并存，对齐工具箱图标；R_TRIG/F_TRIG 在标准库）。
const char* kUp = R"ST(
FUNCTION_BLOCK Up
  VAR_INPUT IN : BOOL; END_VAR
  VAR_OUTPUT Q : BOOL := FALSE; END_VAR
  VAR PREV : BOOL := FALSE; END_VAR
  Q := IN AND NOT(PREV);
  PREV := IN;
END_FUNCTION_BLOCK
)ST";

const char* kDown = R"ST(
FUNCTION_BLOCK Down
  VAR_INPUT IN : BOOL; END_VAR
  VAR_OUTPUT Q : BOOL := FALSE; END_VAR
  VAR PREV : BOOL := FALSE; END_VAR
  Q := NOT(IN) AND PREV;
  PREV := IN;
END_FUNCTION_BLOCK
)ST";

const char* kPls = R"ST(
FUNCTION_BLOCK PLS
  VAR_INPUT IN : BOOL; END_VAR
  VAR_OUTPUT Q : BOOL := FALSE; END_VAR
  VAR PREV : BOOL := FALSE; END_VAR
  Q := IN AND NOT(PREV);
  PREV := IN;
END_FUNCTION_BLOCK
)ST";

const char* kPlf = R"ST(
FUNCTION_BLOCK PLF
  VAR_INPUT IN : BOOL; END_VAR
  VAR_OUTPUT Q : BOOL := FALSE; END_VAR
  VAR PREV : BOOL := FALSE; END_VAR
  Q := NOT(IN) AND PREV;
  PREV := IN;
END_FUNCTION_BLOCK
)ST";

// ALT：IN 每个上升沿把 OUT 翻转一次（交替输出）。
const char* kAlt = R"ST(
FUNCTION_BLOCK ALT
  VAR_INPUT IN : BOOL; END_VAR
  VAR_OUTPUT OUT : BOOL := FALSE; END_VAR
  VAR PREV : BOOL := FALSE; END_VAR
  IF IN AND NOT(PREV) THEN
    OUT := NOT(OUT);
  END_IF;
  PREV := IN;
END_FUNCTION_BLOCK
)ST";

// BOUT：把字 S 的第 N 位送到输出位 D。
const char* kBout = R"ST(
FUNCTION_BLOCK BOUT
  VAR_INPUT S : WORD; N : INT; END_VAR
  VAR_OUTPUT D : BOOL := FALSE; END_VAR
  D := WORD_TO_INT(SHR(S, N)) MOD 2 = 1;
END_FUNCTION_BLOCK
)ST";

// BSET / BRST：置位 / 复位字的第 N 位（函数形态：w := BSET(w, i)）。
const char* kBset = R"ST(
FUNCTION BSET : WORD
  VAR_INPUT IN : WORD; N : INT; END_VAR
  BSET := IN OR INT_TO_WORD(SHL(1, N));
END_FUNCTION
)ST";

const char* kBrst = R"ST(
FUNCTION BRST : WORD
  VAR_INPUT IN : WORD; N : INT; END_VAR
  BRST := IN AND (INT_TO_WORD(16#FFFF) XOR INT_TO_WORD(SHL(1, N)));
END_FUNCTION
)ST";

// EXTRACT：取字的第 N 位；PUTBIT：把字的第 N 位写成 B。
const char* kExtract = R"ST(
FUNCTION EXTRACT : BOOL
  VAR_INPUT IN : WORD; N : INT; END_VAR
  EXTRACT := WORD_TO_INT(SHR(IN, N)) MOD 2 = 1;
END_FUNCTION
)ST";

const char* kPutbit = R"ST(
FUNCTION PUTBIT : WORD
  VAR_INPUT IN : WORD; N : INT; B : BOOL; END_VAR
  IF B THEN
    PUTBIT := IN OR INT_TO_WORD(SHL(1, N));
  ELSE
    PUTBIT := IN AND (INT_TO_WORD(16#FFFF) XOR INT_TO_WORD(SHL(1, N)));
  END_IF;
END_FUNCTION
)ST";

// PACK：8 个布尔量整合成一个字节（B0 为最低位）。
const char* kPack = R"ST(
FUNCTION PACK : BYTE
  VAR_INPUT B0 : BOOL; B1 : BOOL; B2 : BOOL; B3 : BOOL;
              B4 : BOOL; B5 : BOOL; B6 : BOOL; B7 : BOOL; END_VAR
  VAR v : INT := 0; END_VAR
  IF B0 THEN v := v + 1; END_IF;
  IF B1 THEN v := v + 2; END_IF;
  IF B2 THEN v := v + 4; END_IF;
  IF B3 THEN v := v + 8; END_IF;
  IF B4 THEN v := v + 16; END_IF;
  IF B5 THEN v := v + 32; END_IF;
  IF B6 THEN v := v + 64; END_IF;
  IF B7 THEN v := v + 128; END_IF;
  PACK := INT_TO_BYTE(v);
END_FUNCTION
)ST";

// UNPACK：一个字节拆成 8 个布尔量（B0 为最低位）。
const char* kUnpack = R"ST(
FUNCTION_BLOCK UNPACK
  VAR_INPUT IN : BYTE; END_VAR
  VAR_OUTPUT B0 : BOOL; B1 : BOOL; B2 : BOOL; B3 : BOOL;
               B4 : BOOL; B5 : BOOL; B6 : BOOL; B7 : BOOL; END_VAR
  VAR w : INT := 0; END_VAR
  w := BYTE_TO_INT(IN);
  B0 := w MOD 2 = 1;
  B1 := (w / 2) MOD 2 = 1;
  B2 := (w / 4) MOD 2 = 1;
  B3 := (w / 8) MOD 2 = 1;
  B4 := (w / 16) MOD 2 = 1;
  B5 := (w / 32) MOD 2 = 1;
  B6 := (w / 64) MOD 2 = 1;
  B7 := (w / 128) MOD 2 = 1;
END_FUNCTION_BLOCK
)ST";

// BIT_AS_BYTE / BYTE_AS_BIT：8 位布尔数组 <-> 字节（BIT[0] 为最低位）。
const char* kBitAsByte = R"ST(
FUNCTION BIT_AS_BYTE : BYTE
  VAR_INPUT BIT : ARRAY[0..7] OF BOOL; END_VAR
  VAR v : INT := 0; p : INT := 1; i : INT := 0; END_VAR
  FOR i := 0 TO 7 DO
    IF BIT[i] THEN v := v + p; END_IF;
    p := p * 2;
  END_FOR;
  BIT_AS_BYTE := INT_TO_BYTE(v);
END_FUNCTION
)ST";

const char* kByteAsBit = R"ST(
FUNCTION_BLOCK BYTE_AS_BIT
  VAR_INPUT IN : BYTE; END_VAR
  VAR_OUTPUT BIT : ARRAY[0..7] OF BOOL; END_VAR
  VAR t : INT := 0; i : INT := 0; END_VAR
  t := BYTE_TO_INT(IN);
  FOR i := 0 TO 7 DO
    BIT[i] := t MOD 2 = 1;
    t := t / 2;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

// BIT_AS_WORD / WORD_AS_BIT：16 位布尔数组 <-> 字。
const char* kBitAsWord = R"ST(
FUNCTION BIT_AS_WORD : WORD
  VAR_INPUT BIT : ARRAY[0..15] OF BOOL; END_VAR
  VAR v : DINT := 0; p : DINT := 1; i : INT := 0; END_VAR
  FOR i := 0 TO 15 DO
    IF BIT[i] THEN v := v + p; END_IF;
    p := p * 2;
  END_FOR;
  BIT_AS_WORD := DINT_TO_WORD(v);
END_FUNCTION
)ST";

const char* kWordAsBit = R"ST(
FUNCTION_BLOCK WORD_AS_BIT
  VAR_INPUT IN : WORD; END_VAR
  VAR_OUTPUT BIT : ARRAY[0..15] OF BOOL; END_VAR
  VAR t : DINT := 0; i : INT := 0; END_VAR
  t := WORD_TO_DINT(IN);
  FOR i := 0 TO 15 DO
    BIT[i] := t MOD 2 = 1;
    t := t / 2;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

// BIT_AS_DWORD / DWORD_AS_BIT：32 位布尔数组 <-> 双字。
const char* kBitAsDword = R"ST(
FUNCTION BIT_AS_DWORD : DWORD
  VAR_INPUT BIT : ARRAY[0..31] OF BOOL; END_VAR
  VAR v : LINT := 0; p : LINT := 1; i : INT := 0; END_VAR
  FOR i := 0 TO 31 DO
    IF BIT[i] THEN v := v + p; END_IF;
    p := p * 2;
  END_FOR;
  BIT_AS_DWORD := LINT_TO_DWORD(v);
END_FUNCTION
)ST";

const char* kDwordAsBit = R"ST(
FUNCTION_BLOCK DWORD_AS_BIT
  VAR_INPUT IN : DWORD; END_VAR
  VAR_OUTPUT BIT : ARRAY[0..31] OF BOOL; END_VAR
  VAR t : LINT := 0; i : INT := 0; END_VAR
  t := DWORD_TO_LINT(IN);
  FOR i := 0 TO 31 DO
    BIT[i] := t MOD 2 = 1;
    t := t / 2;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

// AryAnd / AryOr / AryXor / AryOrN：布尔数组前 N 项的逻辑积/和/异或/反相或。
const char* kAryAndB = R"ST(
FUNCTION AryAnd : BOOL
  VAR_INPUT A : ARRAY[0..63] OF BOOL; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND A[i];
  END_FOR;
  AryAnd := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryOrB = R"ST(
FUNCTION AryOr : BOOL
  VAR_INPUT A : ARRAY[0..63] OF BOOL; N : INT; END_VAR
  VAR r : BOOL := FALSE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r OR A[i];
  END_FOR;
  AryOr := r;
END_FUNCTION
)ST";

const char* kAryXorB = R"ST(
FUNCTION AryXor : BOOL
  VAR_INPUT A : ARRAY[0..63] OF BOOL; N : INT; END_VAR
  VAR r : BOOL := FALSE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r XOR A[i];
  END_FOR;
  AryXor := r;
END_FUNCTION
)ST";

const char* kAryOrN = R"ST(
FUNCTION AryOrN : BOOL
  VAR_INPUT A : ARRAY[0..63] OF BOOL; N : INT; END_VAR
  VAR r : BOOL := FALSE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r OR (NOT(A[i]));
  END_FOR;
  AryOrN := r;
END_FUNCTION
)ST";

// ---- 选择 ----
// AryMax / AryMin：整数数组前 N 项的最大/最小值。
const char* kAryMaxF = R"ST(
FUNCTION AryMax : INT
  VAR_INPUT A : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR m : INT := 0; i : INT := 0; END_VAR
  IF N > 0 THEN
    m := A[0];
    FOR i := 1 TO N - 1 DO
      IF A[i] > m THEN m := A[i]; END_IF;
    END_FOR;
  END_IF;
  AryMax := m;
END_FUNCTION
)ST";

const char* kAryMinF = R"ST(
FUNCTION AryMin : INT
  VAR_INPUT A : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR m : INT := 0; i : INT := 0; END_VAR
  IF N > 0 THEN
    m := A[0];
    FOR i := 1 TO N - 1 DO
      IF A[i] < m THEN m := A[i]; END_IF;
    END_FOR;
  END_IF;
  AryMin := m;
END_FUNCTION
)ST";

// ArySearch：前 N 项里找 KEY，返回首个命中下标（0 基），未找到 = -1。
// ArySearch2：从尾部找，返回最后一个命中下标。
const char* kArySearchF = R"ST(
FUNCTION ArySearch : INT
  VAR_INPUT A : ARRAY[0..63] OF INT; KEY : INT; N : INT; END_VAR
  VAR idx : INT := -1; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    IF (idx < 0) AND (A[i] = KEY) THEN idx := i; END_IF;
  END_FOR;
  ArySearch := idx;
END_FUNCTION
)ST";

const char* kArySearch2 = R"ST(
FUNCTION ArySearch2 : INT
  VAR_INPUT A : ARRAY[0..63] OF INT; KEY : INT; N : INT; END_VAR
  VAR idx : INT := -1; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    IF A[i] = KEY THEN idx := i; END_IF;
  END_FOR;
  ArySearch2 := idx;
END_FUNCTION
)ST";

// ---- 定时器 ----
// AccumulationTimer（累计定时器）：IN 为真期间累计，RESET 清零；
// Q = 累计值 >= PT。时间源与 TON 同（__TIME_MS 差分）。
const char* kAccumTimer = R"ST(
FUNCTION_BLOCK AccumulationTimer
  VAR_INPUT IN : BOOL; PT : TIME; RESET : BOOL; END_VAR
  VAR_OUTPUT Q : BOOL := FALSE; ET : TIME := T#0s; END_VAR
  VAR ACC : LINT := 0; LAST : LINT := 0; NOW : LINT := 0; DT : LINT := 0;
      PTL : LINT := 0; INIT : BOOL := FALSE; END_VAR
  NOW := __TIME_MS();
  IF NOT(INIT) THEN LAST := NOW; INIT := TRUE; END_IF;
  DT := NOW - LAST;
  LAST := NOW;
  PTL := TIME_TO_LINT(PT);
  IF RESET THEN
    ACC := 0;
  ELSIF IN THEN
    ACC := ACC + DT;
  END_IF;
  Q := ACC >= PTL;
  ET := LINT_TO_TIME(ACC);
END_FUNCTION_BLOCK
)ST";

// Timer：软定时器（TON 语义的毫秒基版本，供"1ms/10ms/100ms/1s 定时器"组使用；
// 不同基期由 PT 量级表达，时基由 __TIME_MS 提供）。
const char* kTimerFb = R"ST(
FUNCTION_BLOCK Timer
  VAR_INPUT IN : BOOL; PT : TIME; END_VAR
  VAR_OUTPUT Q : BOOL := FALSE; ET : TIME := T#0s; END_VAR
  VAR STATE : SINT := 0; PREV_IN : BOOL := FALSE;
      NOW : LINT := 0; START : LINT := 0; PTL : LINT := 0; END_VAR
  NOW := __TIME_MS();
  PTL := TIME_TO_LINT(PT);
  IF STATE = 0 THEN
    ET := T#0s;
    Q := FALSE;
    IF IN AND NOT(PREV_IN) THEN
      STATE := 1;
      START := NOW;
    END_IF;
  END_IF;
  IF STATE = 1 THEN
    IF NOT(IN) THEN
      STATE := 0;
    ELSIF NOW - START >= PTL THEN
      STATE := 2;
      Q := TRUE;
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

// ---- 比较 ----
// ZoneCmp：区域比较 LO <= IN <= HI。
const char* kZoneCmp = R"ST(
FUNCTION ZoneCmp : BOOL
  VAR_INPUT IN : INT; LO : INT; HI : INT; END_VAR
  ZoneCmp := (IN >= LO) AND (IN <= HI);
END_FUNCTION
)ST";

// TableCmp：两个数组前 N 项逐项相等。
const char* kTableCmp = R"ST(
FUNCTION TableCmp : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; B : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] = B[i]);
  END_FOR;
  TableCmp := r AND (N > 0);
END_FUNCTION
)ST";

// AryCmpEQ/NE/LT/LE/GT/GE：数组前 N 项与常量 V 批量比较（全真才真）。
// AryCmpEQV/NEV/LTV/LEV/GTV/GEV：两数组前 N 项逐对比较（全对成立才真）。
const char* kAryCmpEq = R"ST(
FUNCTION AryCmpEQ : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; V : INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] = V);
  END_FOR;
  AryCmpEQ := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpNe = R"ST(
FUNCTION AryCmpNE : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; V : INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] <> V);
  END_FOR;
  AryCmpNE := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpLt = R"ST(
FUNCTION AryCmpLT : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; V : INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] < V);
  END_FOR;
  AryCmpLT := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpLe = R"ST(
FUNCTION AryCmpLE : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; V : INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] <= V);
  END_FOR;
  AryCmpLE := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpGt = R"ST(
FUNCTION AryCmpGT : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; V : INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] > V);
  END_FOR;
  AryCmpGT := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpGe = R"ST(
FUNCTION AryCmpGE : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; V : INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] >= V);
  END_FOR;
  AryCmpGE := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpEqV = R"ST(
FUNCTION AryCmpEQV : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; B : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] = B[i]);
  END_FOR;
  AryCmpEQV := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpNeV = R"ST(
FUNCTION AryCmpNEV : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; B : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] <> B[i]);
  END_FOR;
  AryCmpNEV := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpLtV = R"ST(
FUNCTION AryCmpLTV : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; B : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] < B[i]);
  END_FOR;
  AryCmpLTV := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpLeV = R"ST(
FUNCTION AryCmpLEV : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; B : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] <= B[i]);
  END_FOR;
  AryCmpLEV := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpGtV = R"ST(
FUNCTION AryCmpGTV : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; B : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] > B[i]);
  END_FOR;
  AryCmpGTV := r AND (N > 0);
END_FUNCTION
)ST";

const char* kAryCmpGeV = R"ST(
FUNCTION AryCmpGEV : BOOL
  VAR_INPUT A : ARRAY[0..63] OF INT; B : ARRAY[0..63] OF INT; N : INT; END_VAR
  VAR r : BOOL := TRUE; i : INT := 0; END_VAR
  FOR i := 0 TO N - 1 DO
    r := r AND (A[i] >= B[i]);
  END_FOR;
  AryCmpGEV := r AND (N > 0);
END_FUNCTION
)ST";

// ============================================================================
// 基础工具（数学 / 数据处理 / 数据移位）——对齐目标工具箱"基础指令"目录。
// SQRT/SIN/EXP/EXPT/MOD/移位等一批**泛型内建**已接受对应类型，这里的 *_LREAL /
// *_DINT 等是按工具箱名录登记的具名别名（行为与内建完全一致）。
// 字符串 = / <> / < 比较、FIND/LEFT/MID/CONCAT 内建可直接在库体里用。
// ============================================================================

// ---- 数学 ----
// LREAL 具名别名（工具箱把 LREAL 档单列；内建本身按实参宽度走浮点变体）。
const char* kSqrtLreal = R"ST(
FUNCTION SQRT_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  SQRT_LREAL := SQRT(IN);
END_FUNCTION
)ST";

const char* kTrigLreal = R"ST(
FUNCTION SIN_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  SIN_LREAL := SIN(IN);
END_FUNCTION
)ST";

const char* kCosLreal = R"ST(
FUNCTION COS_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  COS_LREAL := COS(IN);
END_FUNCTION
)ST";

const char* kTanLreal = R"ST(
FUNCTION TAN_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  TAN_LREAL := TAN(IN);
END_FUNCTION
)ST";

const char* kAsinLreal = R"ST(
FUNCTION ASIN_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  ASIN_LREAL := ASIN(IN);
END_FUNCTION
)ST";

const char* kAcosLreal = R"ST(
FUNCTION ACOS_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  ACOS_LREAL := ACOS(IN);
END_FUNCTION
)ST";

const char* kAtanLreal = R"ST(
FUNCTION ATAN_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  ATAN_LREAL := ATAN(IN);
END_FUNCTION
)ST";

const char* kExpLreal = R"ST(
FUNCTION EXP_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  EXP_LREAL := EXP(IN);
END_FUNCTION
)ST";

const char* kLnLreal = R"ST(
FUNCTION LN_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  LN_LREAL := LN(IN);
END_FUNCTION
)ST";

const char* kLogLreal = R"ST(
FUNCTION LOG_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  LOG_LREAL := LOG(IN);
END_FUNCTION
)ST";

// LOG10：常用对数 = IEC 的 LOG（LN 是自然对数），REAL/LREAL 两个档。
const char* kLog10 = R"ST(
FUNCTION LOG10 : REAL
  VAR_INPUT IN : REAL; END_VAR
  LOG10 := LOG(IN);
END_FUNCTION
)ST";

const char* kLog10Lreal = R"ST(
FUNCTION LOG10_LREAL : LREAL
  VAR_INPUT IN : LREAL; END_VAR
  LOG10_LREAL := LOG(IN);
END_FUNCTION
)ST";

// EXPT 的具名档（REAL/LREAL）；内建 EXPT 浮点路径发 OP_FPOW。
const char* kExptReal = R"ST(
FUNCTION EXPT_REAL : REAL
  VAR_INPUT IN1 : REAL; IN2 : REAL; END_VAR
  EXPT_REAL := EXPT(IN1, IN2);
END_FUNCTION
)ST";

const char* kExptLreal = R"ST(
FUNCTION EXPT_LREAL : LREAL
  VAR_INPUT IN1 : LREAL; IN2 : LREAL; END_VAR
  EXPT_LREAL := EXPT(IN1, IN2);
END_FUNCTION
)ST";

// ATAN2：四象限反正切（ATAN(Y/X) 加象限修正）。
const char* kAtan2 = R"ST(
FUNCTION ATAN2 : REAL
  VAR_INPUT Y : REAL; X : REAL; END_VAR
  IF X > 0.0 THEN
    ATAN2 := ATAN(Y / X);
  ELSIF X < 0.0 THEN
    IF Y >= 0.0 THEN
      ATAN2 := ATAN(Y / X) + 3.141592653589793;
    ELSE
      ATAN2 := ATAN(Y / X) - 3.141592653589793;
    END_IF;
  ELSE
    IF Y > 0.0 THEN
      ATAN2 := 1.5707963267948966;
    ELSIF Y < 0.0 THEN
      ATAN2 := -1.5707963267948966;
    ELSE
      ATAN2 := 0.0;
    END_IF;
  END_IF;
END_FUNCTION
)ST";

const char* kAtan2Lreal = R"ST(
FUNCTION ATAN2_LREAL : LREAL
  VAR_INPUT Y : LREAL; X : LREAL; END_VAR
  IF X > 0.0 THEN
    ATAN2_LREAL := ATAN(Y / X);
  ELSIF X < 0.0 THEN
    IF Y >= 0.0 THEN
      ATAN2_LREAL := ATAN(Y / X) + 3.141592653589793;
    ELSE
      ATAN2_LREAL := ATAN(Y / X) - 3.141592653589793;
    END_IF;
  ELSE
    IF Y > 0.0 THEN
      ATAN2_LREAL := 1.5707963267948966;
    ELSIF Y < 0.0 THEN
      ATAN2_LREAL := -1.5707963267948966;
    ELSE
      ATAN2_LREAL := 0.0;
    END_IF;
  END_IF;
END_FUNCTION
)ST";

// MOD 的类型化档：内建 MOD 中缀按实参宽度在 IR 层分派，这里只是具名入口。
const char* kModDint = R"ST(
FUNCTION MOD_DINT : DINT
  VAR_INPUT IN1 : DINT; IN2 : DINT; END_VAR
  MOD_DINT := IN1 MOD IN2;
END_FUNCTION
)ST";

const char* kModLint = R"ST(
FUNCTION MOD_LINT : LINT
  VAR_INPUT IN1 : LINT; IN2 : LINT; END_VAR
  MOD_LINT := IN1 MOD IN2;
END_FUNCTION
)ST";

const char* kModUdint = R"ST(
FUNCTION MOD_UDINT : UDINT
  VAR_INPUT IN1 : UDINT; IN2 : UDINT; END_VAR
  MOD_UDINT := IN1 MOD IN2;
END_FUNCTION
)ST";

const char* kModUlint = R"ST(
FUNCTION MOD_ULINT : ULINT
  VAR_INPUT IN1 : ULINT; IN2 : ULINT; END_VAR
  MOD_ULINT := IN1 MOD IN2;
END_FUNCTION
)ST";

// ---- 数据处理（字符串）----
// TOUPPER / TOLOWER / TOBIG / Trim / GetChar / JoinStr 做成 FB 而不是 FUNCTION：
// 字符串槽与数值槽互斥，引擎的 POU 调用通道（EmitPouCall）只产数值结果槽，
// 库 FUNCTION 返回 STRING 无法落到调用点的字符串目标（FB 的 VAR_OUTPUT 走
// STR_ASSIGN 拷回，是已有通道）。名字仍按工具箱名录登记。
const char* kToUpper = R"ST(
FUNCTION_BLOCK TOUPPER
  VAR_INPUT IN : STRING; END_VAR
  VAR_OUTPUT OUT : STRING; END_VAR
  OUT := TOUCASE(IN);
END_FUNCTION_BLOCK
)ST";

const char* kToLower = R"ST(
FUNCTION_BLOCK TOLOWER
  VAR_INPUT IN : STRING; END_VAR
  VAR_OUTPUT OUT : STRING; END_VAR
  OUT := TOLCASE(IN);
END_FUNCTION_BLOCK
)ST";

// TOBIG：首字符大写（信捷 TOBIG 语义），空串原样返回。
const char* kToBig = R"ST(
FUNCTION_BLOCK TOBIG
  VAR_INPUT IN : STRING; END_VAR
  VAR_OUTPUT OUT : STRING; END_VAR
  IF LEN(IN) = 0 THEN
    OUT := IN;
  ELSE
    OUT := TOUCASE(LEFT(IN, 1)) + MID(IN, LEN(IN) - 1, 2);
  END_IF;
END_FUNCTION_BLOCK
)ST";

// Trim：两端空白裁剪 = TRIMR(TRIML(IN))。
const char* kTrim = R"ST(
FUNCTION_BLOCK Trim
  VAR_INPUT IN : STRING; END_VAR
  VAR_OUTPUT OUT : STRING; END_VAR
  OUT := TRIMR(TRIML(IN));
END_FUNCTION_BLOCK
)ST";

// GetChar：取第 POS 个字符（1 基）为 1 字符串。
const char* kGetChar = R"ST(
FUNCTION_BLOCK GetChar
  VAR_INPUT IN : STRING; POS : INT; END_VAR
  VAR_OUTPUT OUT : STRING; END_VAR
  OUT := MID(IN, 1, POS);
END_FUNCTION_BLOCK
)ST";

// StrEq / StrNe / StrCmp：字符串相等/不等/字典序比较（内建 = / <> / <）。
const char* kStrEq = R"ST(
FUNCTION StrEq : BOOL
  VAR_INPUT S1 : STRING; S2 : STRING; END_VAR
  StrEq := S1 = S2;
END_FUNCTION
)ST";

const char* kStrNe = R"ST(
FUNCTION StrNe : BOOL
  VAR_INPUT S1 : STRING; S2 : STRING; END_VAR
  StrNe := S1 <> S2;
END_FUNCTION
)ST";

const char* kStrCmp = R"ST(
FUNCTION StrCmp : INT
  VAR_INPUT S1 : STRING; S2 : STRING; END_VAR
  IF S1 = S2 THEN
    StrCmp := 0;
  ELSIF S1 < S2 THEN
    StrCmp := -1;
  ELSE
    StrCmp := 1;
  END_IF;
END_FUNCTION
)ST";

// SplitStr：按分隔符把串拆进字符串数组（最多 16 段），N = 实际段数。
// FIND 1 基定位；段后剩余用 MID(LEN-…) 截取，避免空串字面量。
const char* kSplitStr = R"ST(
FUNCTION_BLOCK SplitStr
  VAR_INPUT IN : STRING; SEP : STRING; END_VAR
  VAR_OUTPUT Ary : ARRAY[0..15] OF STRING; N : INT := 0; END_VAR
  VAR rest : STRING; p : INT := 0; seg : INT := 0; END_VAR
  rest := IN;
  N := 0;
  seg := LEN(SEP);
  WHILE (LEN(rest) > 0) AND (N < 16) DO
    p := FIND(rest, SEP);
    IF p = 0 THEN
      Ary[N] := rest;
      N := N + 1;
      rest := MID(rest, 0, 1);
    ELSE
      Ary[N] := LEFT(rest, p - 1);
      N := N + 1;
      rest := MID(rest, LEN(rest) - p - seg + 1, p + seg);
    END_IF;
  END_WHILE;
END_FUNCTION_BLOCK
)ST";

// JoinStr：把字符串数组前 N 项顺次连接成一个串（FB 形态，理由同 TOUPPER）。
const char* kJoinStr = R"ST(
FUNCTION_BLOCK JoinStr
  VAR_INPUT Ary : ARRAY[0..15] OF STRING; N : INT; END_VAR
  VAR_OUTPUT O : STRING; END_VAR
  VAR r : STRING; i : INT := 0; END_VAR
  r := MID(Ary[0], 0, 1);
  FOR i := 0 TO N - 1 DO
    r := CONCAT(r, Ary[i]);
  END_FOR;
  O := r;
END_FUNCTION_BLOCK
)ST";

// ---- 数据移位 ----
// ROL/ROR/SHL/SHR 的类型化具名档（工具箱按类型单列）。旋转宽度由解释器按
// 第一实参声明位宽执行（OP_ROL/ROR 的 literal 下传），这里的具名档只是类型化入口。
const char* kShiftTyped = R"ST(
FUNCTION ROL_DINT : DINT
  VAR_INPUT IN : DINT; N : INT; END_VAR
  ROL_DINT := ROL(IN, N);
END_FUNCTION
)ST";

const char* kRolUdint = R"ST(
FUNCTION ROL_UDINT : UDINT
  VAR_INPUT IN : UDINT; N : INT; END_VAR
  ROL_UDINT := ROL(IN, N);
END_FUNCTION
)ST";

const char* kRolDword = R"ST(
FUNCTION ROL_DWORD : DWORD
  VAR_INPUT IN : DWORD; N : INT; END_VAR
  ROL_DWORD := ROL(IN, N);
END_FUNCTION
)ST";

const char* kRolLint = R"ST(
FUNCTION ROL_LINT : LINT
  VAR_INPUT IN : LINT; N : INT; END_VAR
  ROL_LINT := ROL(IN, N);
END_FUNCTION
)ST";

const char* kRolUlint = R"ST(
FUNCTION ROL_ULINT : ULINT
  VAR_INPUT IN : ULINT; N : INT; END_VAR
  ROL_ULINT := ROL(IN, N);
END_FUNCTION
)ST";

const char* kRolLword = R"ST(
FUNCTION ROL_LWORD : LWORD
  VAR_INPUT IN : LWORD; N : INT; END_VAR
  ROL_LWORD := ROL(IN, N);
END_FUNCTION
)ST";

const char* kRorDint = R"ST(
FUNCTION ROR_DINT : DINT
  VAR_INPUT IN : DINT; N : INT; END_VAR
  ROR_DINT := ROR(IN, N);
END_FUNCTION
)ST";

const char* kRorUdint = R"ST(
FUNCTION ROR_UDINT : UDINT
  VAR_INPUT IN : UDINT; N : INT; END_VAR
  ROR_UDINT := ROR(IN, N);
END_FUNCTION
)ST";

const char* kRorDword = R"ST(
FUNCTION ROR_DWORD : DWORD
  VAR_INPUT IN : DWORD; N : INT; END_VAR
  ROR_DWORD := ROR(IN, N);
END_FUNCTION
)ST";

const char* kRorLint = R"ST(
FUNCTION ROR_LINT : LINT
  VAR_INPUT IN : LINT; N : INT; END_VAR
  ROR_LINT := ROR(IN, N);
END_FUNCTION
)ST";

const char* kRorUlint = R"ST(
FUNCTION ROR_ULINT : ULINT
  VAR_INPUT IN : ULINT; N : INT; END_VAR
  ROR_ULINT := ROR(IN, N);
END_FUNCTION
)ST";

const char* kRorLword = R"ST(
FUNCTION ROR_LWORD : LWORD
  VAR_INPUT IN : LWORD; N : INT; END_VAR
  ROR_LWORD := ROR(IN, N);
END_FUNCTION
)ST";

const char* kShlDword = R"ST(
FUNCTION SHL_DWORD : DWORD
  VAR_INPUT IN : DWORD; N : INT; END_VAR
  SHL_DWORD := SHL(IN, N);
END_FUNCTION
)ST";

const char* kShlLword = R"ST(
FUNCTION SHL_LWORD : LWORD
  VAR_INPUT IN : LWORD; N : INT; END_VAR
  SHL_LWORD := SHL(IN, N);
END_FUNCTION
)ST";

const char* kShrDword = R"ST(
FUNCTION SHR_DWORD : DWORD
  VAR_INPUT IN : DWORD; N : INT; END_VAR
  SHR_DWORD := SHR(IN, N);
END_FUNCTION
)ST";

const char* kShrLword = R"ST(
FUNCTION SHR_LWORD : LWORD
  VAR_INPUT IN : LWORD; N : INT; END_VAR
  SHR_LWORD := SHR(IN, N);
END_FUNCTION
)ST";

// ---- 三菱 FX 风格：带进位循环移位 / 字节交换 / 交换 / 数组块移位 ----
// RCR/RCL 是 FX 的"含进位位循环"：16 位本征宽度，进位从环的一端进、另一端出。
// IEC 没有全局进位标志，做成实例形式（CIN 进 / C 出，两次调用可以链起来，
// 32 位循环 = 低字 C 出接高字 CIN）。N <= 0 时不移位（Q=IN、C=CIN）。
const char* kRcrFb = R"ST(
(* RCR：带进位循环右移。bit0 移出成为新进位，旧进位落回 bit15。 *)
FUNCTION_BLOCK RCR
  VAR_INPUT IN : WORD; N : INT; CIN : BOOL; END_VAR
  VAR_OUTPUT Q : WORD; C : BOOL; END_VAR
  VAR_TEMP i : INT; v : WORD; lo : BOOL; cy : BOOL; END_VAR
  v := IN;
  cy := CIN;
  FOR i := 1 TO N DO
    lo := EXTRACT(v, 0);
    v := SHR(v, 1);
    v := PUTBIT(v, 15, cy);
    cy := lo;
  END_FOR;
  Q := v;
  C := cy;
END_FUNCTION_BLOCK
)ST";

const char* kRclFb = R"ST(
(* RCL：带进位循环左移。bit15 移出成为新进位，旧进位落回 bit0。 *)
FUNCTION_BLOCK RCL
  VAR_INPUT IN : WORD; N : INT; CIN : BOOL; END_VAR
  VAR_OUTPUT Q : WORD; C : BOOL; END_VAR
  VAR_TEMP i : INT; v : WORD; hi : BOOL; cy : BOOL; END_VAR
  v := IN;
  cy := CIN;
  FOR i := 1 TO N DO
    hi := EXTRACT(v, 15);
    v := SHL(v, 1);
    v := PUTBIT(v, 0, cy);
    cy := hi;
  END_FOR;
  Q := v;
  C := cy;
END_FUNCTION_BLOCK
)ST";

// SWAP：字节/字交换（FX SWAP）。WORD 内高低字节对调、DWORD 内高低字对调。
const char* kSwap16 = R"ST(
(* SWAP16：WORD 的高低字节对调（如 16#ABCD → 16#CDAB）。 *)
FUNCTION SWAP16 : WORD
  VAR_INPUT IN : WORD; END_VAR
  SWAP16 := SHL(IN, 8) OR SHR(IN, 8);
END_FUNCTION
)ST";

const char* kSwap32 = R"ST(
(* SWAP32：DWORD 的高低字对调（如 16#12345678 → 16#56781234）。 *)
FUNCTION SWAP32 : DWORD
  VAR_INPUT IN : DWORD; END_VAR
  SWAP32 := SHL(IN, 16) OR SHR(IN, 16);
END_FUNCTION
)ST";

// XCH：两变量交换（FX XCH）。VAR_IN_OUT 逐槽改址，调用后两实参内容互换。
const char* kXch = R"ST(
(* XCH：交换两个 INT 变量的内容（A↔B）。 *)
FUNCTION_BLOCK XCH
  VAR_IN_OUT A : INT; B : INT; END_VAR
  VAR_TEMP t : INT; END_VAR
  t := A;
  A := B;
  B := t;
END_FUNCTION_BLOCK
)ST";

// ArySHL/ArySHR：数组元素块移位（对手工具箱 ArySHL/ArySHR 同名同义）。
// 左移 = 元素向小下标挪 N 格，尾部补 0；右移 = 向大下标挪 N 格，头部补 0。
// 移出数组的元素丢弃。N <= 0 原样不动。就地算法：左移升序读 i+N（还没写到）、
// 右移用"流动寄存器"整圈轮转，都不需要降序循环或临时数组。
const char* kAryShl = R"ST(
(* ArySHL：数组元素左移 N 格（向小下标），尾部补 0。
   N 截到 64 —— 再大结果同为全 0；不用 RETURN（StLink 的跳转回填不支持
   "跳出体末"，早退一律用嵌套 IF 表达）。 *)
FUNCTION_BLOCK ArySHL
  VAR_IN_OUT T : ARRAY[0..63] OF REAL; END_VAR
  VAR_INPUT N : INT; END_VAR
  VAR_TEMP i : INT; k : INT; m : INT; END_VAR
  m := N;
  IF m > 64 THEN m := 64; END_IF;
  IF m > 0 THEN
    FOR k := 1 TO m DO
      FOR i := 0 TO 62 DO
        T[i] := T[i + 1];
      END_FOR;
      T[63] := 0;
    END_FOR;
  END_IF;
END_FUNCTION_BLOCK
)ST";

const char* kAryShr = R"ST(
(* ArySHR：数组元素右移 N 格（向大下标），头部补 0。N 截到 64。 *)
FUNCTION_BLOCK ArySHR
  VAR_IN_OUT T : ARRAY[0..63] OF REAL; END_VAR
  VAR_INPUT N : INT; END_VAR
  VAR_TEMP i : INT; k : INT; m : INT; last : REAL; cur : REAL; END_VAR
  m := N;
  IF m > 64 THEN m := 64; END_IF;
  IF m > 0 THEN
    FOR k := 1 TO m DO
      last := 0;
      FOR i := 0 TO 63 DO
        cur := T[i];
        T[i] := last;
        last := cur;
      END_FOR;
    END_FOR;
  END_IF;
END_FUNCTION_BLOCK
)ST";

// ---- 数组移位寄存器（对手工具箱同款）：CLK 上升沿动一格，实例变量 prev 记沿 ----
// 右移用"流动寄存器"整圈轮转（IN 从 T[0] 进、原 T[63] 落到 Q），不需要降序循环。
const char* kAryShiftReg = R"ST(
(* AryShiftReg：数组移位寄存器。CLK 上升沿：整表向大下标挪一格，
   IN 装入 T[0]，原 T[63] 从尾部移出并送到 Q。 *)
FUNCTION_BLOCK AryShiftReg
  VAR_INPUT CLK : BOOL; IN : REAL; END_VAR
  VAR_OUTPUT Q : REAL; END_VAR
  VAR_IN_OUT T : ARRAY[0..63] OF REAL; END_VAR
  VAR prev : BOOL; END_VAR
  VAR_TEMP i : INT; carry : REAL; cur : REAL; END_VAR
  IF CLK AND NOT prev THEN
    carry := IN;
    FOR i := 0 TO 63 DO
      cur := T[i];
      T[i] := carry;
      carry := cur;
    END_FOR;
    Q := carry;
  END_IF;
  prev := CLK;
END_FUNCTION_BLOCK
)ST";

const char* kAryShiftRegLR = R"ST(
(* AryShiftRegLR：方向可选的数组移位寄存器。CLK 上升沿：
   DIR=1 右移 —— IN 装入 T[0]，原 T[63] 移出送到 Q；
   DIR=0 左移 —— IN 装入 T[63]，原 T[0] 移出送到 Q。 *)
FUNCTION_BLOCK AryShiftRegLR
  VAR_INPUT CLK : BOOL; IN : REAL; DIR : BOOL; END_VAR
  VAR_OUTPUT Q : REAL; END_VAR
  VAR_IN_OUT T : ARRAY[0..63] OF REAL; END_VAR
  VAR prev : BOOL; END_VAR
  VAR_TEMP i : INT; carry : REAL; cur : REAL; END_VAR
  IF CLK AND NOT prev THEN
    IF DIR THEN
      Q := T[63];
      carry := IN;
      FOR i := 0 TO 63 DO
        cur := T[i];
        T[i] := carry;
        carry := cur;
      END_FOR;
    ELSE
      Q := T[0];
      FOR i := 0 TO 62 DO
        T[i] := T[i + 1];
      END_FOR;
      T[63] := IN;
    END_IF;
  END_IF;
  prev := CLK;
END_FUNCTION_BLOCK
)ST";

// ---- 转换：日期/时刻/日期时间 → 文本，数组块填充 ----
// 输入就是本库日期时间族的原生类型（DATE=纪元日数、TOD=午夜毫秒、DT=纪元毫秒），
// 与 SecToDate/SecToTod/SecToDt/GetSystemDate 的产出直接衔接。
// 文本拼装用内建 TO_STRING + CONCAT；两位数补零用私有 __PAD2（数值判别，
// 不依赖 LEN —— 库体里可用的是 FIND/LEFT/MID/CONCAT）。
const char* kPad2 = R"ST(
(* Pad2：两位数补零（9 → '09'）。注意不能带 __ 前缀 —— __ 名字在扫库链接
   侧不可见，注册了会让 StSweep 生成的调用假红。 *)
FUNCTION Pad2 : STRING
  VAR_INPUT V : INT; END_VAR
  IF V < 10 THEN
    Pad2 := CONCAT('0', TO_STRING(V));
  ELSE
    Pad2 := TO_STRING(V);
  END_IF;
END_FUNCTION
)ST";

const char* kDateToString = R"ST(
(* DateToString：DATE → 'YYYY-MM-DD'（如 '2026-09-30'）。
   降到 INT 域再取余/转文本 —— LINT 的 MOD/TO_STRING 没有泛型重载；
   字符串用临时变量逐段拼接，避开深层嵌套。 *)
FUNCTION_BLOCK DateToString
  VAR_INPUT D : DATE; END_VAR
  VAR_OUTPUT S : STRING; END_VAR
  VAR_TEMP p : LINT; y : INT; mo : INT; dy : INT;
          m2 : STRING; d2 : STRING; sep : STRING; END_VAR
  p := __CIVIL_PACK(DATE_TO_LINT(D));
  y := LINT_TO_INT(p / 65536);
  mo := LINT_TO_INT(p / 256) MOD 256;
  dy := LINT_TO_INT(p) MOD 256;
  sep := '-';
  (* 补零就地做，别调 Pad2：FB/FUNCTION 体里取用户 STRING 函数的结果，连整语句
     赋值都会被 EmitStringExpr 拒（"该表达式的结果不是字符串"）。+100 定长三位，
     MID(IN, L, P) 从第 2 位取 2 个字符就是补零结果。 *)
  m2 := MID(TO_STRING(mo + 100), 2, 2);
  d2 := MID(TO_STRING(dy + 100), 2, 2);
  S := CONCAT(CONCAT(TO_STRING(y), sep), CONCAT(m2, CONCAT(sep, d2)));
END_FUNCTION_BLOCK
)ST";

const char* kTodToString = R"ST(
(* TodToString：TOD → 'HH:MM:SS'（24 小时制，秒级）。 *)
FUNCTION_BLOCK TodToString
  VAR_INPUT T : TOD; END_VAR
  VAR_OUTPUT S : STRING; END_VAR
  VAR_TEMP ms : DINT; h : INT; mi : INT; se : INT;
          h2 : STRING; mi2 : STRING; se2 : STRING; sep : STRING; END_VAR
  ms := LINT_TO_DINT(TOD_TO_LINT(T));
  h := DINT_TO_INT(ms / 3600000);
  mi := DINT_TO_INT(ms / 60000) MOD 60;
  se := DINT_TO_INT(ms / 1000) MOD 60;
  sep := ':';
  h2 := MID(TO_STRING(h + 100), 2, 2);
  mi2 := MID(TO_STRING(mi + 100), 2, 2);
  se2 := MID(TO_STRING(se + 100), 2, 2);
  S := CONCAT(h2, CONCAT(sep, CONCAT(mi2, CONCAT(sep, se2))));
END_FUNCTION_BLOCK
)ST";

const char* kDtToString = R"ST(
(* DtToString：DT → 'YYYY-MM-DD HH:MM:SS'。 *)
FUNCTION_BLOCK DtToString
  VAR_INPUT D : DT; END_VAR
  VAR_OUTPUT S : STRING; END_VAR
  VAR_TEMP days : LINT; tod : DINT; p : LINT;
          y : INT; mo : INT; dy : INT; h : INT; mi : INT; se : INT;
          y2 : STRING; m2 : STRING; d2 : STRING; h2 : STRING;
          mi2 : STRING; se2 : STRING; sep : STRING; END_VAR
  days := DT_TO_LINT(D) / 86400000;
  p := __CIVIL_PACK(days);
  y := LINT_TO_INT(p / 65536);
  mo := LINT_TO_INT(p / 256) MOD 256;
  dy := LINT_TO_INT(p) MOD 256;
  tod := LINT_TO_DINT(DT_TO_LINT(D) - days * 86400000);
  h := DINT_TO_INT(tod / 3600000);
  mi := DINT_TO_INT(tod / 60000) MOD 60;
  se := DINT_TO_INT(tod / 1000) MOD 60;
  y2 := TO_STRING(y);
  m2 := MID(TO_STRING(mo + 100), 2, 2);
  d2 := MID(TO_STRING(dy + 100), 2, 2);
  h2 := MID(TO_STRING(h + 100), 2, 2);
  mi2 := MID(TO_STRING(mi + 100), 2, 2);
  se2 := MID(TO_STRING(se + 100), 2, 2);
  sep := '-';
  S := CONCAT(y2, CONCAT(sep, CONCAT(m2, CONCAT(sep,
         CONCAT(d2, CONCAT(' ', CONCAT(h2, CONCAT(sep,
         CONCAT(mi2, CONCAT(sep, se2))))))))));
END_FUNCTION_BLOCK
)ST";

const char* kSetBlock = R"ST(
(* SetBlock：把数组从下标 POS 起的 N 个元素填成 V（FX 的块填充）。
   越界部分忽略：起点夹到 0，终点夹到 63。 *)
FUNCTION_BLOCK SetBlock
  VAR_IN_OUT T : ARRAY[0..63] OF REAL; END_VAR
  VAR_INPUT POS : INT; N : INT; V : REAL; END_VAR
  VAR_TEMP i : INT; st : INT; hi : INT; END_VAR
  st := POS;
  IF st < 0 THEN st := 0; END_IF;
  hi := POS + N - 1;
  IF hi > 63 THEN hi := 63; END_IF;
  FOR i := st TO hi DO
    T[i] := V;
  END_FOR;
END_FUNCTION_BLOCK
)ST";

std::vector<PouDoc> Build() {
    std::vector<PouDoc> v;
    // 内部工具（必须先编；CompileInDependencyOrder 也保证被调方先编）
    v.push_back(Fn("__DATE_TO_DAYS", kDateToDays));
    v.push_back(Fn("__CIVIL_PACK", kCivilPack));
    // 基础工具：位逻辑运算
    v.push_back(Fb("Up", kUp));
    v.push_back(Fb("Down", kDown));
    v.push_back(Fb("PLS", kPls));
    v.push_back(Fb("PLF", kPlf));
    v.push_back(Fb("ALT", kAlt));
    v.push_back(Fb("BOUT", kBout));
    v.push_back(Fn("BSET", kBset));
    v.push_back(Fn("BRST", kBrst));
    v.push_back(Fn("EXTRACT", kExtract));
    v.push_back(Fn("PUTBIT", kPutbit));
    v.push_back(Fn("PACK", kPack));
    v.push_back(Fb("UNPACK", kUnpack));
    v.push_back(Fn("BIT_AS_BYTE", kBitAsByte));
    v.push_back(Fb("BYTE_AS_BIT", kByteAsBit));
    v.push_back(Fn("BIT_AS_WORD", kBitAsWord));
    v.push_back(Fb("WORD_AS_BIT", kWordAsBit));
    v.push_back(Fn("BIT_AS_DWORD", kBitAsDword));
    v.push_back(Fb("DWORD_AS_BIT", kDwordAsBit));
    v.push_back(Fn("AryAnd", kAryAndB));
    v.push_back(Fn("AryOr", kAryOrB));
    v.push_back(Fn("AryXor", kAryXorB));
    v.push_back(Fn("AryOrN", kAryOrN));
    // 基础工具：选择
    v.push_back(Fn("AryMax", kAryMaxF));
    v.push_back(Fn("AryMin", kAryMinF));
    v.push_back(Fn("ArySearch", kArySearchF));
    v.push_back(Fn("ArySearch2", kArySearch2));
    // 基础工具：定时器
    v.push_back(Fb("AccumulationTimer", kAccumTimer));
    v.push_back(Fb("Timer", kTimerFb));
    // 基础工具：比较
    v.push_back(Fn("ZoneCmp", kZoneCmp));
    v.push_back(Fn("TableCmp", kTableCmp));
    v.push_back(Fn("AryCmpEQ", kAryCmpEq));
    v.push_back(Fn("AryCmpNE", kAryCmpNe));
    v.push_back(Fn("AryCmpLT", kAryCmpLt));
    v.push_back(Fn("AryCmpLE", kAryCmpLe));
    v.push_back(Fn("AryCmpGT", kAryCmpGt));
    v.push_back(Fn("AryCmpGE", kAryCmpGe));
    v.push_back(Fn("AryCmpEQV", kAryCmpEqV));
    v.push_back(Fn("AryCmpNEV", kAryCmpNeV));
    v.push_back(Fn("AryCmpLTV", kAryCmpLtV));
    v.push_back(Fn("AryCmpLEV", kAryCmpLeV));
    v.push_back(Fn("AryCmpGTV", kAryCmpGtV));
    v.push_back(Fn("AryCmpGEV", kAryCmpGeV));
    // 基础工具：数学（具名类型化档 + LOG10/ATAN2/MOD 族）
    v.push_back(Fn("SQRT_LREAL", kSqrtLreal));
    v.push_back(Fn("SIN_LREAL", kTrigLreal));
    v.push_back(Fn("COS_LREAL", kCosLreal));
    v.push_back(Fn("TAN_LREAL", kTanLreal));
    v.push_back(Fn("ASIN_LREAL", kAsinLreal));
    v.push_back(Fn("ACOS_LREAL", kAcosLreal));
    v.push_back(Fn("ATAN_LREAL", kAtanLreal));
    v.push_back(Fn("EXP_LREAL", kExpLreal));
    v.push_back(Fn("LN_LREAL", kLnLreal));
    v.push_back(Fn("LOG_LREAL", kLogLreal));
    v.push_back(Fn("LOG10", kLog10));
    v.push_back(Fn("LOG10_LREAL", kLog10Lreal));
    v.push_back(Fn("EXPT_REAL", kExptReal));
    v.push_back(Fn("EXPT_LREAL", kExptLreal));
    v.push_back(Fn("ATAN2", kAtan2));
    v.push_back(Fn("ATAN2_LREAL", kAtan2Lreal));
    v.push_back(Fn("MOD_DINT", kModDint));
    v.push_back(Fn("MOD_LINT", kModLint));
    v.push_back(Fn("MOD_UDINT", kModUdint));
    v.push_back(Fn("MOD_ULINT", kModUlint));
    // 基础工具：数据处理（字符串）
    v.push_back(Fb("TOUPPER", kToUpper));
    v.push_back(Fb("TOLOWER", kToLower));
    v.push_back(Fb("TOBIG", kToBig));
    v.push_back(Fb("Trim", kTrim));
    v.push_back(Fb("GetChar", kGetChar));
    v.push_back(Fn("StrEq", kStrEq));
    v.push_back(Fn("StrNe", kStrNe));
    v.push_back(Fn("StrCmp", kStrCmp));
    v.push_back(Fb("SplitStr", kSplitStr));
    v.push_back(Fb("JoinStr", kJoinStr));
    // 基础工具：数据移位（类型化具名档）
    v.push_back(Fn("ROL_DINT", kShiftTyped));
    v.push_back(Fn("ROL_UDINT", kRolUdint));
    v.push_back(Fn("ROL_DWORD", kRolDword));
    v.push_back(Fn("ROL_LINT", kRolLint));
    v.push_back(Fn("ROL_ULINT", kRolUlint));
    v.push_back(Fn("ROL_LWORD", kRolLword));
    v.push_back(Fn("ROR_DINT", kRorDint));
    v.push_back(Fn("ROR_UDINT", kRorUdint));
    v.push_back(Fn("ROR_DWORD", kRorDword));
    v.push_back(Fn("ROR_LINT", kRorLint));
    v.push_back(Fn("ROR_ULINT", kRorUlint));
    v.push_back(Fn("ROR_LWORD", kRorLword));
    v.push_back(Fn("SHL_DWORD", kShlDword));
    v.push_back(Fn("SHL_LWORD", kShlLword));
    v.push_back(Fn("SHR_DWORD", kShrDword));
    v.push_back(Fn("SHR_LWORD", kShrLword));

    // ---- 三菱 FX 风格（对手工具箱"数据移位"同源指令；SFWR/SFRD 的 FIFO 语义
    //      已由 FIFO/StackFIFO 覆盖，不重复提供）----
    v.push_back(Fb("RCR", kRcrFb));
    v.push_back(Fb("RCL", kRclFb));
    v.push_back(Fn("SWAP16", kSwap16));
    v.push_back(Fn("SWAP32", kSwap32));
    v.push_back(Fb("XCH", kXch));
    v.push_back(Fb("ArySHL", kAryShl));
    v.push_back(Fb("ArySHR", kAryShr));
    v.push_back(Fb("AryShiftReg", kAryShiftReg));
    v.push_back(Fb("AryShiftRegLR", kAryShiftRegLR));

    // ---- 转换（对手工具箱"数据传送"组）。三条 ToString 的可用写法（多轮编译
    //      考试换来的引擎约束，改写时别踩回去）：FB/FUNCTION 体里取不到用户 STRING
    //      函数的结果（整语句赋值同样被拒，EmitStringExpr 只认内建/字面量/变量），
    //      补零只能就地做 MID(TO_STRING(n + 100), 2, 2)；Pad2 仍注册，用户在
    //      PROGRAM 里可以直接调。拼接用 '+'（引擎里就是 CONCAT）；
    //      Pad2 助手不能带 __ 前缀（扫库链接侧不可见）。LINT 的 MOD/TO_STRING
    //      无泛型重载，先降到 INT 域。标识符不区分大小写（d 撞 D）。
    v.push_back(Fn("Pad2", kPad2));
    v.push_back(Fn("DateToString", kDateToString));
    v.push_back(Fn("TodToString", kTodToString));
    v.push_back(Fn("DtToString", kDtToString));
    v.push_back(Fb("SetBlock", kSetBlock));
    // 日期和时间
    v.push_back(Fn("ChkLeapYear", kChkLeapYear));
    v.push_back(Fn("GetDaysOfMonth", kGetDaysOfMonth));
    v.push_back(Fn("GetDayOfWeek", kGetDayOfWeek));
    v.push_back(Fn("GetWeekOfYear", kGetWeekOfYear));
    v.push_back(Fn("TruncTime", kTruncTime));
    v.push_back(Fn("TruncDt", kTruncDt));
    v.push_back(Fn("TruncTod", kTruncTod));
    v.push_back(Fn("DtToSec", kDtToSec));
    v.push_back(Fn("DateToSec", kDateToSec));
    v.push_back(Fn("TodToSec", kTodToSec));
    v.push_back(Fn("SecToDt", kSecToDt));
    v.push_back(Fn("SecToDate", kSecToDate));
    v.push_back(Fn("SecToTod", kSecToTod));
    v.push_back(Fn("TimeToSec", kTimeToSec));
    v.push_back(Fn("TimeToNanoSec", kTimeToNanoSec));
    v.push_back(Fn("NanoSecToTime", kNanoSecToTime));
    v.push_back(Fn("SecToTime", kSecToTime));
    v.push_back(Fn("DaysToMonth", kDaysToMonth));
    v.push_back(Fn("GetSystemDate", kGetSystemDate));
    v.push_back(Fn("GetSystemTime", kGetSystemTime));
    v.push_back(Fb("DtToDateStruct", kDtToDateStruct));
    v.push_back(Fb("DateStructToDt", kDateStructToDt));
    v.push_back(Fb("GetSystemDate_sDT", kGetSystemDateSdt));
    v.push_back(Fb("SetSystemDate", kSetSystemDate));
    v.push_back(Fb("SysHC_GetSystemDate", kSysHcGetSystemDate));
    v.push_back(Fb("SysHC_SetSystemDate", kSysHcSetSystemDate));
    v.push_back(Fb("SysHC_NTPClient", kSysHcNtpClient));
    // BCD 码转换
    // 格雷码转换
    v.push_back(Fn("BYTE_TO_GRAY", kByteToGray));
    v.push_back(Fn("WORD_TO_GRAY", kWordToGray));
    v.push_back(Fn("DWORD_TO_GRAY", kDwordToGray));
    v.push_back(Fn("GRAY_TO_BYTE", kGrayToByte));
    v.push_back(Fn("GRAY_TO_WORD", kGrayToWord));
    v.push_back(Fn("GRAY_TO_DWORD", kGrayToDword));
    // 字符串
    v.push_back(Fn("ClearString", kClearString));
    // 队列 / 堆栈
    v.push_back(Fb("FIFO", kFifo));
    v.push_back(Fb("StackFIFO", kStackFifo));
    v.push_back(Fb("StackLIFO", kStackLifo));
    v.push_back(Fb("StackPush", kStackPush));
    v.push_back(Fb("StackIns", kStackIns));
    v.push_back(Fb("StackDel", kStackDel));
    // 模拟监视 / 模拟波形
    v.push_back(Fb("LIMITALARM", kLimitAlarm));
    v.push_back(Fb("BLINK", kBlink));
    v.push_back(Fb("GEN", kGen));
    v.push_back(Fb("FREQ_MEAS", kFreqMeas));
    // 滤波
    v.push_back(Fb("ArithmeticAverageFilter", kArithAvgFilter));
    v.push_back(Fb("RecursiveAverageFilter", kRecAvgFilter));
    v.push_back(Fb("WeightRecursiveAverageFilter", kWrecAvgFilter));
    v.push_back(Fb("MedianFilter", kMedianFilter));
    v.push_back(Fb("MedianAverageFilter", kMedianAvgFilter));
    v.push_back(Fb("LimitingFilter", kLimitingFilter));
    v.push_back(Fb("LimitingAverageFilter", kLimitingAvgFilter));
    v.push_back(Fb("LimitingDebounceFilter", kLimitingDebounceFilter));
    v.push_back(Fb("DebounceFilter", kDebounceFilter));
    v.push_back(Fb("FirstOrderLagFilter", kFirstOrderLagFilter));
    // PID 控制
    v.push_back(Fb("PD", kPd));
    v.push_back(Fb("PID_FIXCYCLE", kPidFixcycle));
    v.push_back(Fb("PID_AT", kPidAt));
    v.push_back(Fb("PID_ATC", kPidAtc));
    // 表格和区间
    v.push_back(Fn("WSUM_TAB", kWsumTab));
    v.push_back(Fn("MEAN_TAB", kMeanTab));
    v.push_back(Fn("BZAND_TAB", kBzandTab));
    v.push_back(Fn("ZONE_TAB", kZoneTab));
    v.push_back(Fn("SCL_TAB", kSclTab));
    v.push_back(Fb("ZRST_TAB", kZrstTab));
    v.push_back(Fb("SORT_TAB", kSortTab));
    v.push_back(Fb("RecSearch", kRecSearch));
    v.push_back(Fb("RecRangeSearch", kRecRangeSearch));
    v.push_back(Fb("RecSort", kRecSort));
    v.push_back(Fn("RecNum", kRecNum));
    v.push_back(Fb("RecMax", kRecMax));
    v.push_back(Fb("RecMin", kRecMin));
    v.push_back(Fb("RAMP_TAB", kRampTab));
    // 文件操作
    v.push_back(Fb("FileOpen2", kFileOpen2));
    v.push_back(Fb("FileClose2", kFileClose2));
    v.push_back(Fb("FileRead2", kFileRead2));
    v.push_back(Fb("FileWrite2", kFileWrite2));
    v.push_back(Fb("FileCopy2", kFileCopy2));
    v.push_back(Fb("FileRemove2", kFileRemove2));
    v.push_back(Fb("FileRename2", kFileRename2));
    v.push_back(Fb("FileWriteVar2", kFileWriteVar2));
    v.push_back(Fb("FileReadVar2", kFileReadVar2));
    v.push_back(Fb("FileSeek2", kFileSeek2));
    v.push_back(Fb("FileGets2", kFileGets2));
    v.push_back(Fb("FilePuts2", kFilePuts2));
    v.push_back(Fb("DirCreate2", kDirCreate2));
    v.push_back(Fb("DirRemove2", kDirRemove2));
    v.push_back(Fb("FileTell", kFileTell));
    v.push_back(Fb("FileFindList", kFileFindList));
    // 诊断
    v.push_back(Fb("SysHC_CPUDiagnose", kSysHcCpuDiagnose));
    v.push_back(Fb("SysHC_ModbusRtuDeviceDiagnose", kSysHcMbRtuDeviceDiag));
    v.push_back(Fb("SysHC_ModbusRtuSlaveDiagnose", kSysHcMbRtuSlaveDiag));
    v.push_back(Fb("SysHC_ModbusTcpDeviceDiagnose", kSysHcMbTcpDeviceDiag));
    v.push_back(Fb("SysHC_ModbusTcpSlaveDiagnose", kSysHcMbTcpSlaveDiag));
    v.push_back(Fb("SysHC_GetAllGL20ModuleInfo", kSysHcGetAllGl20));
    v.push_back(Fb("SysHC_GetGL20ModuleInfo", kSysHcGetGl20));
    // 系统
    v.push_back(Fb("SysHC_CPUInfo", kSysHcCpuInfo));
    v.push_back(Fb("SysHC_HWInfo", kSysHcHwInfo));
    v.push_back(Fb("SysHC_SWInfo", kSysHcSwInfo));
    v.push_back(Fn("SysHC_UDiskPath", kSysHcUDiskPath));
    v.push_back(Fb("SysHC_NetworkConfig", kSysHcNetworkConfig));
    v.push_back(Fb("SysHC_NetworkInfo", kSysHcNetworkInfo));
    v.push_back(Fn("GetBootVersion", kGetBootVersion));
    v.push_back(Fn("GetPLCVersion", kGetPlcVersion));
    v.push_back(Fn("GetProductName", kGetProductName));
    v.push_back(Fn("GetRuntimeVersion", kGetRuntimeVersion));
    v.push_back(Fn("GetSerialNumber", kGetSerialNumber));
    v.push_back(Fn("GetFPGALogicVersion", kGetFpgaLogicVersion));
    v.push_back(Fn("GetFPGASoftwareVersion", kGetFpgaSoftwareVersion));
    v.push_back(Fb("DiagnosticMessage", kDiagnosticMessage));
    v.push_back(Fb("SysHC_SaveAllRetains", kSysHcSaveAllRetains));
    v.push_back(Fb("GET_CPU_IOMODULE_DIAGNOSE", kGetCpuIoModuleDiagnose));
    v.push_back(Fb("SysHC_Appbackup", kSysHcAppbackup));
    v.push_back(Fb("SysHC_GetPersistentDataInfo", kSysHcGetPersistentInfo));
    v.push_back(Fb("SysHC_ReadPersistentData", kSysHcReadPersistent));
    v.push_back(Fb("SysHC_WritePersistentData", kSysHcWritePersistent));
    return v;
}

const std::vector<PouDoc>& Lib() {
    static const std::vector<PouDoc> v = Build();
    return v;
}

} // namespace

const std::vector<PouDoc>& IecExtensionLibrary() { return Lib(); }

} // namespace ladderapp
