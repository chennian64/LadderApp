#pragma once
// common 模块：IEC 61131-3 日期时间族的**文本 ↔ 值**换算（单一事实源）。
//
// 为什么在 common：同一套文本形态有两处要认它 —— 词法层（源码里的 `T#1d2h3m4s500ms`
// 字面量折叠成整数）与运行期（`TIME_TO_STRING` / `STRING_TO_TIME`）。两处各写一份
// 解析器，早晚会一个接受 `T#1.5s`、另一个不接受；放在这里是刻意只留一份。
//
// 值形态与解释器一致（见 StCodegen 的日期时间处理）：
//   TIME → 毫秒；DATE → 距 1970-01-01 的天数；TOD → 当日毫秒；DT → 纪元毫秒
// 文本形态就是 IEC 的字面量写法（去掉类型前缀后的"体"），因此
//   STRING_TO_TIME(TIME_TO_STRING(x)) == x
// 天然成立，不需要另设一套显示格式；用户要"给人看的短格式"（1s 而非 T#1s）属于
// 报表/格式化层的事，不在语言语义里。
#include <string>

namespace ladderapp {

enum class TimeKind : int { Time = 0, Date = 1, Tod = 2, Dt = 3 };

// 公历换算（Howard Hinnant days_from_civil 及其逆变换）：不依赖 time.h 的平台差异，
// 负年份/闰年都确定。
long long DaysFromCivil(long long y, long long m, long long d);
void CivilFromDays(long long days, long long* y, long long* m, long long* d);

// 解析字面量体（前缀 `#` 之后那一段）。失败返回 false 并给精确原因。
bool ParseTimeBody(TimeKind kind, const std::string& body, long long* val,
                   std::string* err);

// 值的字面量文本形态（与 ParseTimeBody 往返自洽）。
std::string FormatTimeBody(TimeKind kind, long long val);

// 运行期字符串侧的**纳秒**分辨率入口：同上，但只认时长（T#/TIME#/LTIME#），
// 结果按纳秒给出。为什么要更细的一档：ParseTimeBody 的毫秒结果会把亚毫秒截掉，
// 而 LD 定时器的整定值是微秒口径（旧工程里的 T#500us 或裸数字 500 都是 500 微秒），
// 经毫秒口径往返会把 0.5ms 静默变成 0 —— 对定时器就是"当拍即通"。
bool ParseTimeTextNs(const std::string& text, long long* ns, std::string* err);

// 运行期字符串侧的宽容入口：可带类型前缀（"T#1s"、"D#2024-02-29"），前缀与 op 的
// kind 不符时按文本里的前缀走（更贴近用户意图），完全没前缀则按 kind。
bool ParseTimeText(TimeKind kind, const std::string& text, long long* val,
                   std::string* err);

// 文本里的类型前缀 → kind；无前缀返回 false
bool TimeKindOfPrefix(const std::string& prefix, TimeKind* out);

} // namespace ladderapp
