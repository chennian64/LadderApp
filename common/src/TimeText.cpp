// IEC 日期时间族的文本 ↔ 值换算，见 TimeText.hpp 头注释。
// ParseTimeBody 是从 stengine 词法层原样搬过来的（那里曾有一份、运行期再写一份就
// 会漂移），格式化是它的逆变换，两者用同一组单位常量与同一套越界判据。
#include "ladderapp/common/TimeText.hpp"

#include <cctype>
#include <cstdlib>

namespace ladderapp {
namespace {

bool ScanNum(const std::string& s, size_t& p, long long* out) {
    const size_t st = p;
    while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
    if (p == st) return false;
    *out = std::stoll(s.substr(st, p - st));
    return true;
}

// 单位 → 纳秒倍数（TIME 内部按 ns 累计，最后收成 ms，与词法层原实现一致）
struct UnitMul { const char* text; long long ns; };
const UnitMul kUnits[] = {
    {"ms", 1000000LL}, {"us", 1000LL}, {"ns", 1LL},
    {"d", 86400000000000LL}, {"h", 3600000000000LL},
    {"m", 60000000000LL}, {"s", 1000000000LL},
};

constexpr long long kMsPerDay = 86400000LL;

// TIME 字面量体 → **纳秒**（带符号：前导 '-' 在内部就归一到符号上）。
// 为什么不让 ParseTimeBody 自己算到底：库内的 TIME 值就是毫秒，亚毫秒一律截断，
// 而 LD 定时器的整定值是微秒口径（旧工程里的 T#500us / 裸数字 500 都是 500 微秒），
// 那个方向上的截断会把 0.5ms 变成 0 —— 定时器整定值归零是"当拍即通"，静默错。
bool ParseTimeNsBody(const std::string& body, long long* ns, std::string* err) {
    auto bad = [&](const std::string& m) { if (err) *err = m; return false; };
    if (body.empty()) return bad("日期时间字面量缺少数值");

    size_t p = 0;
    bool neg = false;
    if (body[0] == '-') { neg = true; p = 1; }
    else if (body[0] == '+') { p = 1; }
    long long nsTotal = 0;
    bool any = false;
    while (p < body.size()) {
        long long num = 0;
        if (!ScanNum(body, p, &num)) return bad("TIME 字面量缺少数字");
        // 小数段（IEC 允许，意义落在本段单位上）：T#1.5s、T#2.25h
        long long fracNum = 0, fracPow = 1;
        if (p < body.size() && body[p] == '.') {
            if (p + 1 >= body.size() ||
                !std::isdigit(static_cast<unsigned char>(body[p + 1])))
                return bad("TIME 字面量小数点后缺少数字");
            for (++p; p < body.size() && std::isdigit(static_cast<unsigned char>(body[p])); ++p) {
                if (fracPow <= 1000000000LL) {   // 超出 1e-9 的位数直接丢弃
                    fracNum = fracNum * 10 + (body[p] - '0');
                    fracPow *= 10;
                }
            }
        }
        long long mul = 1000000;               // 无单位时按 ms（IEC 允许纯数字）
        if (p < body.size()) {
            bool matched = false;
            for (const auto& u : kUnits) {
                const size_t ul = std::string(u.text).size();
                if (p + ul <= body.size() && body.compare(p, ul, u.text) == 0) {
                    p += ul; mul = u.ns; matched = true; break;
                }
            }
            if (!matched)
                return bad("TIME 字面量单位非法（d/h/m/s/ms/us/ns）");
        }
        nsTotal += num * mul;
        if (fracPow > 1)   // 用长浮点换算小数段，避免 mul 与 fracNum 直接相乘溢出
            nsTotal += static_cast<long long>(
                static_cast<long double>(mul) * static_cast<long double>(fracNum) /
                static_cast<long double>(fracPow));
        any = true;
    }
    if (!any) return bad("TIME 字面量缺少数值");
    *ns = neg ? -nsTotal : nsTotal;
    return true;
}

// 拆类型前缀："T#1s" / "TIME#1s" / "D#2024-01-01"。带前缀时按**文本里的前缀**改写
// kind（用户写的字面量比调用方的函数名更贴近他的意图），体写进 body。
void SplitTimePrefix(TimeKind* kind, const std::string& text, std::string* body) {
    const size_t hash = text.find('#');
    if (hash != std::string::npos && hash > 0) {
        TimeKind k2 = *kind;
        if (TimeKindOfPrefix(text.substr(0, hash), &k2)) *kind = k2;
    }
    *body = hash == std::string::npos ? text : text.substr(hash + 1);
}

} // namespace

long long DaysFromCivil(long long y, long long m, long long d) {
    y -= m <= 2;
    const long long era = (y >= 0 ? y : y - 399) / 400;
    const long long yoe = y - era * 400;
    const long long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

void CivilFromDays(long long days, long long* y, long long* m, long long* d) {
    days += 719468;
    const long long era = (days >= 0 ? days : days - 146096) / 146097;
    const long long doe = days - era * 146097;
    const long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const long long yy = yoe + era * 400;
    const long long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const long long mp = (5 * doy + 2) / 153;
    const long long dd = doy - (153 * mp + 2) / 5 + 1;
    const long long mm = mp < 10 ? mp + 3 : mp - 9;
    *y = yy + (mm <= 2);
    *m = mm;
    *d = dd;
}

bool TimeKindOfPrefix(const std::string& prefix, TimeKind* out) {
    auto eq = [&](const char* p) {
        size_t i = 0;
        for (; i < prefix.size() && p[i] != '\0'; ++i)
            if (std::toupper(static_cast<unsigned char>(prefix[i])) != p[i]) return false;
        return i == prefix.size() && p[i] == '\0';
    };
    if (eq("T") || eq("TIME") || eq("LTIME")) { *out = TimeKind::Time; return true; }
    if (eq("D") || eq("DATE")) { *out = TimeKind::Date; return true; }
    if (eq("TOD") || eq("TIME_OF_DAY")) { *out = TimeKind::Tod; return true; }
    if (eq("DT") || eq("DATE_AND_TIME")) { *out = TimeKind::Dt; return true; }
    return false;
}

bool ParseTimeBody(TimeKind kind, const std::string& body, long long* val,
                   std::string* err) {
    auto bad = [&](const std::string& m) { if (err) *err = m; return false; };
    if (body.empty()) return bad("日期时间字面量缺少数值");

    if (kind == TimeKind::Time) {
        long long ns = 0;
        if (!ParseTimeNsBody(body, &ns, err)) return false;
        *val = ns / 1000000;   // 库内 TIME = 毫秒（亚毫秒按旧实现截断，逐位不变）
        return true;
    }

    // TOD / DT 共用的 HH:MM:SS[.mmm]
    auto parseClock = [&](const std::string& s, size_t from, long long* msOut,
                          size_t* end) -> bool {
        long long h = 0, mi = 0, se = 0, frac = 0;
        size_t p = from;
        if (!ScanNum(s, p, &h) || p >= s.size() || s[p] != ':') return false;
        ++p;
        if (!ScanNum(s, p, &mi) || p >= s.size() || s[p] != ':') return false;
        ++p;
        if (!ScanNum(s, p, &se)) return false;
        if (p < s.size() && s[p] == '.') {
            ++p;
            const size_t fs = p;
            while (p < s.size() && s[p] >= '0' && s[p] <= '9') ++p;
            if (p == fs) return false;
            std::string f = s.substr(fs, p - fs);
            while (f.size() < 3) f += '0';          // 补齐到毫秒
            frac = std::stoll(f.substr(0, 3));      // 亚毫秒按 ms 量纲截断
        }
        if (h > 23 || mi > 59 || se > 60) return false;
        *msOut = ((h * 3600 + mi * 60 + se) * 1000) + frac;
        *end = p;
        return true;
    };

    if (kind == TimeKind::Date) {
        long long y = 0, m = 0, d = 0;
        size_t p = 0;
        if (!ScanNum(body, p, &y) || p >= body.size() || body[p] != '-')
            return bad("DATE 应为 D#YYYY-MM-DD");
        ++p;
        if (!ScanNum(body, p, &m) || p >= body.size() || body[p] != '-')
            return bad("DATE 应为 D#YYYY-MM-DD");
        ++p;
        if (!ScanNum(body, p, &d) || p != body.size())
            return bad("DATE 应为 D#YYYY-MM-DD");
        if (m < 1 || m > 12 || d < 1 || d > 31) return bad("DATE 的月/日越界");
        *val = DaysFromCivil(y, m, d);
        return true;
    }
    if (kind == TimeKind::Tod) {
        long long ms = 0; size_t end = 0;
        if (!parseClock(body, 0, &ms, &end) || end != body.size())
            return bad("TOD 应为 TOD#HH:MM:SS[.mmm]");
        *val = ms;
        return true;
    }
    {   // DT: YYYY-MM-DD-HH:MM:SS[.mmm]
        long long y = 0, mo = 0, d = 0;
        size_t p = 0;
        if (!ScanNum(body, p, &y) || p >= body.size() || body[p] != '-')
            return bad("DT 应为 DT#YYYY-MM-DD-HH:MM:SS");
        ++p;
        if (!ScanNum(body, p, &mo) || p >= body.size() || body[p] != '-')
            return bad("DT 应为 DT#YYYY-MM-DD-HH:MM:SS");
        ++p;
        if (!ScanNum(body, p, &d) || p >= body.size() || body[p] != '-')
            return bad("DT 应为 DT#YYYY-MM-DD-HH:MM:SS");
        ++p;
        long long ms = 0; size_t end = 0;
        if (!parseClock(body, p, &ms, &end) || end != body.size())
            return bad("DT 应为 DT#YYYY-MM-DD-HH:MM:SS[.mmm]");
        *val = DaysFromCivil(y, mo, d) * kMsPerDay + ms;
        return true;
    }
}

std::string FormatTimeBody(TimeKind kind, long long val) {
    auto pad = [](long long v, int w) {
        std::string s = std::to_string(v < 0 ? -v : v);
        while (static_cast<int>(s.size()) < w) s = "0" + s;
        return s;
    };
    if (kind == TimeKind::Time) {
        if (val == 0) return "0ms";
        std::string out;
        long long ms = val;
        if (ms < 0) { out += '-'; ms = -ms; }        // 负时长：符号写在最前
        const long long d = ms / 86400000LL; ms %= 86400000LL;
        const long long h = ms / 3600000LL;  ms %= 3600000LL;
        const long long m = ms / 60000LL;    ms %= 60000LL;
        const long long s = ms / 1000LL;     ms %= 1000LL;
        if (d) out += std::to_string(d) + "d";
        if (h) out += std::to_string(h) + "h";
        if (m) out += std::to_string(m) + "m";
        if (s) out += std::to_string(s) + "s";
        if (ms) out += std::to_string(ms) + "ms";
        return out;
    }
    if (kind == TimeKind::Date) {
        long long y = 0, mo = 0, dd = 0;
        CivilFromDays(val, &y, &mo, &dd);
        return std::to_string(y) + "-" + pad(mo, 2) + "-" + pad(dd, 2);
    }
    auto clock = [&](long long ms) {
        const long long h = ms / 3600000LL;  ms %= 3600000LL;
        const long long mi = ms / 60000LL;   ms %= 60000LL;
        const long long se = ms / 1000LL;    ms %= 1000LL;
        std::string s = pad(h, 2) + ":" + pad(mi, 2) + ":" + pad(se, 2);
        if (ms) s += "." + pad(ms, 3);
        return s;
    };
    if (kind == TimeKind::Tod) return clock(val < 0 ? 0 : val);
    {   // DT：日期与时钟用 '-' 连接（IEC 的字面量形态）
        const long long days = val >= 0 ? val / kMsPerDay
                                        : -(( -val + kMsPerDay - 1) / kMsPerDay);
        long long msInDay = val - days * kMsPerDay;
        if (msInDay < 0) msInDay += kMsPerDay;
        long long y = 0, mo = 0, dd = 0;
        CivilFromDays(days, &y, &mo, &dd);
        return std::to_string(y) + "-" + pad(mo, 2) + "-" + pad(dd, 2) + "-" +
               clock(msInDay);
    }
}

bool ParseTimeText(TimeKind kind, const std::string& text, long long* val,
                   std::string* err) {
    // 允许带类型前缀（TIME_TO_STRING 的产物就带）：前缀与 op 的 kind 不符时按
    // 文本里的前缀走 —— 用户写的字面量比调用的函数名更靠近他的意图
    std::string body;
    SplitTimePrefix(&kind, text, &body);
    return ParseTimeBody(kind, body, val, err);
}

bool ParseTimeTextNs(const std::string& text, long long* ns, std::string* err) {
    TimeKind kind = TimeKind::Time;
    std::string body;
    SplitTimePrefix(&kind, text, &body);
    if (kind != TimeKind::Time) {   // "D#2024-01-01" 是日期，不是时长
        if (err) *err = "不是时长字面量（T#/TIME#）";
        return false;
    }
    return ParseTimeNsBody(body, ns, err);
}

} // namespace ladderapp
