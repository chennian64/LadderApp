#include "ladderapp/st/StTypeLeaves.hpp"

#include <cctype>

namespace ladderapp {
namespace {

std::string Trim(const std::string& s)
{
    size_t b = 0;
    size_t e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

std::string Upper(const std::string& s)
{
    std::string up;
    up.reserve(s.size());
    for (char c : s) up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return up;
}

bool IEquals(const std::string& a, const std::string& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::toupper(static_cast<unsigned char>(a[i])) !=
            std::toupper(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

// "STRING[10]" -> "STRING"（容量只用来认出字符串族，判断类型身份时不参与）。
// 方括号里带 ".." 的是维界，不是容量 —— 那种文本走到这里说明解析漏了，返回 false。
bool StripStringCapacity(std::string& text)
{
    const size_t open = text.find('[');
    if (open == std::string::npos) return true;
    if (text.empty() || text.back() != ']') return false;
    if (text.find("..", open) != std::string::npos) return false;
    text = Trim(text.substr(0, open));
    return true;
}

const std::vector<StStructMember>* FindStruct(
    const std::map<std::string, std::vector<StStructMember>>& m, const std::string& name)
{
    for (auto it = m.begin(); it != m.end(); ++it)
        if (IEquals(it->first, name)) return &it->second;
    return nullptr;
}

const StTypeAlias* FindAlias(const std::map<std::string, StTypeAlias>& m,
                             const std::string& name)
{
    for (auto it = m.begin(); it != m.end(); ++it)
        if (IEquals(it->first, name)) return &it->second;
    return nullptr;
}

bool IsEnumName(const StTypeTable& types, const std::string& name)
{
    for (auto it = types.enums.begin(); it != types.enums.end(); ++it)
        if (IEquals(it->first, name)) return true;
    return false;
}

bool ParseIntText(const std::string& s, long long* out)
{
    const std::string t = Trim(s);
    if (t.empty()) return false;
    size_t i = 0;
    bool neg = false;
    if (t[i] == '+' || t[i] == '-') {
        neg = t[i] == '-';
        ++i;
    }
    if (i >= t.size()) return false;
    long long v = 0;
    for (; i < t.size(); ++i) {
        if (!std::isdigit(static_cast<unsigned char>(t[i]))) return false;
        v = v * 10 + (t[i] - '0');
    }
    *out = neg ? -v : v;
    return true;
}

bool ParseDimsText(const std::string& inside,
                   std::vector<std::pair<long long, long long>>& dims)
{
    size_t start = 0;
    while (start <= inside.size()) {
        const size_t comma = inside.find(',', start);
        const std::string part =
            Trim(inside.substr(start, comma == std::string::npos ? std::string::npos
                                                                 : comma - start));
        if (part.empty()) return false;
        const size_t dots = part.find("..");
        if (dots == std::string::npos) return false;
        long long lo = 0;
        long long hi = 0;
        if (!ParseIntText(part.substr(0, dots), &lo)) return false;
        if (!ParseIntText(part.substr(dots + 2), &hi)) return false;
        // 反序维界（[3..0]）按 IEC 是空区间，展开出来是 0 个槽 —— 与其静默产出
        // "一个节点都没有的结构体"，不如当场说类型写法有问题。
        if (lo > hi) return false;
        dims.emplace_back(lo, hi);
        if (comma == std::string::npos) break;
        start = comma + 1;
    }
    return !dims.empty();
}

// 成员属性外->内拼接；ParseSymbolAttribute 取最后一个，内层覆盖外层（更具体者赢）。
std::string JoinAttrs(const std::string& outer, const std::string& inner)
{
    if (outer.empty()) return inner;
    if (inner.empty()) return outer;
    return outer + "," + inner;
}

// 递归展开。dims 非空表示"当前还要按维界铺开一层"。
bool AppendLeaves(const StTypeTable& types, const std::string& typeText,
                  const std::vector<std::pair<long long, long long>>& dims,
                  const std::string& path, int depth, std::vector<StTypeLeaf>& out,
                  std::string& why, std::size_t maxLeaves, const std::string& attrs,
                  const std::string& comment)
{
    if (depth > 16) {
        why = "类型嵌套过深（别名可能成环）";
        return false;
    }
    if (!dims.empty()) {
        std::vector<long long> idx(dims.size());
        for (size_t i = 0; i < dims.size(); ++i) idx[i] = dims[i].first;
        for (;;) {
            std::string sub;
            for (long long v : idx) sub += "[" + std::to_string(v) + "]";
            if (!AppendLeaves(types, typeText, {}, path + sub, depth + 1, out, why,
                              maxLeaves, attrs, comment))
                return false;
            // 行主序进位：最右维变化最快，全进位 = 铺完
            bool done = true;
            for (size_t carry = dims.size(); carry > 0; --carry) {
                const size_t i = carry - 1;
                if (++idx[i] <= dims[i].second) {
                    done = false;
                    break;
                }
                idx[i] = dims[i].first;
            }
            if (done) return true;
        }
    }

    const std::string base = Trim(typeText);
    if (base.empty()) {
        why = "类型名为空";
        return false;
    }
    std::string core = base;
    if (!StripStringCapacity(core)) {
        why = "类型「" + base + "」的方括号里没有 \"..\"，既不是数组维界也不是字符串容量";
        return false;
    }
    if (core.empty()) {
        why = "类型名为空";
        return false;
    }
    auto emit = [&](const std::string& leafType) {
        if (out.size() >= maxLeaves) {
            why = "展开后的叶子超过 " + std::to_string(maxLeaves) + " 个";
            return false;
        }
        out.push_back(StTypeLeaf{path, leafType, attrs, comment});
        return true;
    };

    if (StClassifyBasic(core) != StBasicType::Unknown) return emit(base);

    if (const auto* members = FindStruct(types.structs, core)) {
        for (const auto& m : *members) {
            std::string mt = m.type;
            if (m.strLen > 0) mt += "[" + std::to_string(m.strLen) + "]";
            // 注释"最内层非空"：外层写了说明、内层又写了自己的，叶子报内层那条。
            const std::string& mc = m.comment.empty() ? comment : m.comment;
            if (!AppendLeaves(types, mt, m.dims, path + "." + m.name, depth + 1, out,
                              why, maxLeaves, JoinAttrs(attrs, m.attrs), mc))
                return false;
        }
        return true;
    }
    if (FindStruct(types.unions, core) != nullptr) {
        why = "「" + core + "」是联合体：成员共享同一段存储，没有独立的槽";
        return false;
    }
    if (IsEnumName(types, core)) return emit(base);
    if (const auto* a = FindAlias(types.aliases, core)) {
        std::string at = a->type;
        if (a->strLen > 0) at += "[" + std::to_string(a->strLen) + "]";
        // 别名本身可以带数组维界（TYPE MyArr : ARRAY[1..3] OF INT）：
        // 那时 at 是元素类型，dims 走别名自己的。
        return AppendLeaves(types, at, a->dims, path, depth + 1, out, why, maxLeaves,
                            attrs, comment);
    }
    why = "类型「" + base + "」不在类型表里（拼错 / 库没导入 / {#include} 没展开）";
    return false;
}

}  // namespace

bool StParseDeclaredType(const std::string& text, std::string& base,
                         std::vector<std::pair<long long, long long>>& dims)
{
    base.clear();
    dims.clear();
    const std::string t = Trim(text);
    if (t.empty()) return false;
    const std::string up = Upper(t);
    if (up.rfind("ARRAY", 0) != 0) {
        base = t;   // 标量/命名类型（可能带 STRING[10] 这样的容量）
        return true;
    }
    const size_t open = t.find('[');
    if (open == std::string::npos) return false;
    const size_t close = t.find(']', open);
    if (close == std::string::npos) return false;
    if (!ParseDimsText(t.substr(open + 1, close - open - 1), dims)) return false;
    const std::string rest = Trim(t.substr(close + 1));
    const std::string restUp = Upper(rest);
    if (rest.size() < 2 || restUp.rfind("OF", 0) != 0) return false;
    // "OF" 后面必须是空白分隔（否则 "OFFSET" 也会被当成 OF 开始）—— IEC 的写法
    // 本来就要求分隔，这里只是不替用户猜。
    if (rest.size() > 2 && !std::isspace(static_cast<unsigned char>(rest[2]))) return false;
    base = Trim(rest.substr(2));
    return !base.empty();
}

bool StIsAggregateType(const StTypeTable& types, const std::string& declared)
{
    std::string base;
    std::vector<std::pair<long long, long long>> dims;
    if (!StParseDeclaredType(declared, base, dims)) return false;
    if (!dims.empty()) return true;   // 数组就是聚合，元素是什么都不影响这一点
    std::string core = base;
    if (!StripStringCapacity(core) || core.empty()) return false;
    // 别名跟到底（带维界的别名本身就是数组）
    for (int depth = 0; depth < 16; ++depth) {
        if (StClassifyBasic(core) != StBasicType::Unknown) return false;
        if (FindStruct(types.structs, core) != nullptr) return true;
        if (FindStruct(types.unions, core) != nullptr) return false;
        if (IsEnumName(types, core)) return false;
        if (const auto* a = FindAlias(types.aliases, core)) {
            if (!a->dims.empty()) return true;   // 别名本身就是数组
            core = a->type;
            if (!StripStringCapacity(core)) return false;
            continue;
        }
        return false;   // 类型不在表里：不假装它是聚合
    }
    return false;
}

bool StExpandTypeLeaves(const StTypeTable& types, const std::string& rootName,
                        const std::string& declared, std::vector<StTypeLeaf>& leaves,
                        std::string& why, std::size_t maxLeaves)
{
    leaves.clear();
    why.clear();
    std::string base;
    std::vector<std::pair<long long, long long>> dims;
    if (!StParseDeclaredType(declared, base, dims)) {
        why = "类型「" + declared + "」解析不了（数组维界写法有问题）";
        return false;
    }
    if (!StIsAggregateType(types, declared)) {
        // 说清楚"为什么不是聚合"：标量/枚举、联合体、类型不在表里是三种不同的
        // 情况，调用方（符号页 tooltip / 装载日志）靠这句话定位问题。别名先跟到底。
        std::string core = base;
        if (!StripStringCapacity(core) || core.empty()) {
            why = "类型「" + declared + "」解析不了";
            return false;
        }
        for (int depth = 0; depth < 16; ++depth) {
            if (StClassifyBasic(core) != StBasicType::Unknown) break;
            if (FindStruct(types.structs, core) != nullptr ||
                FindStruct(types.unions, core) != nullptr || IsEnumName(types, core))
                break;
            const auto* a = FindAlias(types.aliases, core);
            if (a == nullptr) break;
            core = a->type;
            if (!StripStringCapacity(core)) break;
        }
        if (StClassifyBasic(core) != StBasicType::Unknown || IsEnumName(types, core))
            why = "不是可展开的聚合类型（标量/枚举没有子节点）";
        else if (FindStruct(types.unions, core) != nullptr)
            why = "「" + core + "」是联合体：成员共享同一段存储，没有独立的槽";
        else
            why = "类型「" + base + "」不在类型表里（拼错 / 库没导入 / {#include} 没展开）";
        return false;
    }
    const int depth = 0;
    return AppendLeaves(types, base, dims, rootName, depth, leaves, why, maxLeaves,
                        std::string(), std::string());
}

}  // namespace ladderapp
