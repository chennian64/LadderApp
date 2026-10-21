#include "ladderapp/common/LibraryVersion.hpp"

#include <algorithm>
#include <cctype>
#include <map>
#include <set>
#include <sstream>

#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {
namespace {

// 段值上限：版本号不会真到这么大，夹住是为了防止 "4294967296" 这类把 int
// 撑爆还比较出错误结果的说法。比较按段做，超范围直接算非法串更诚实。
constexpr int kMaxVersionPart = 1000000;
constexpr size_t kVersionParts = 4;

std::string Trim(const std::string& s)
{
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

}  // namespace

bool ParseLibraryVersion(const std::string& text, int out[4], std::string& why)
{
    for (size_t i = 0; i < kVersionParts; ++i) out[i] = 0;
    const std::string s = Trim(text);
    if (s.empty()) {
        why = "版本号为空";
        return false;
    }
    size_t part = 0;
    size_t i = 0;
    const size_t n = s.size();
    if (s.find_first_not_of("0123456789.") != std::string::npos) {
        why = "版本号「" + s + "」含非数字字符";
        return false;
    }
    // 尾点单独判：循环按"段 + 分隔符"推进，"1." 的最后一段是 "1"，尾点根本不会被
    // 当成空段走一遍 —— 于是 "1." 与 "1" 会读成同一个版本。差一个点的笔误读成
    // 合法版本，正是约束"看着配了、其实没约束住"的那类错。
    if (s.back() == '.') {
        why = "版本号「" + s + "」有空段";
        return false;
    }
    while (i < n) {
        size_t j = i;
        while (j < n && s[j] != '.') ++j;
        const std::string seg = s.substr(i, j - i);
        if (seg.empty()) {   // "1..2"
            why = "版本号「" + s + "」有空段";
            return false;
        }
        if (part == kVersionParts) {
            why = "版本号「" + s + "」超过 " + std::to_string(kVersionParts) + " 段";
            return false;
        }
        long long v = 0;
        for (char c : seg) {
            v = v * 10 + (c - '0');
            if (v > kMaxVersionPart) {
                why = "版本号「" + s + "」的段值超出允许范围";
                return false;
            }
        }
        out[part++] = static_cast<int>(v);
        i = (j == n) ? n : j + 1;
    }
    if (part == 0) {   // 理论不可达（空串已在上面拦住）
        why = "版本号为空";
        return false;
    }
    why.clear();
    return true;
}

std::string NormalizeLibraryVersion(const std::string& text)
{
    int v[4] = {0, 0, 0, 0};
    std::string why;
    if (!ParseLibraryVersion(text, v, why)) return text;   // 非法原样给调用方判
    std::ostringstream os;
    os << v[0] << '.' << v[1] << '.' << v[2] << '.' << v[3];
    return os.str();
}

bool IsConstraintSatisfied(const std::string& constraint, const std::string& actual,
                           std::string& why)
{
    const std::string c = Trim(constraint);
    if (c.empty() || c == "*") return true;   // 未配 / 任意

    char op = '=';
    std::string rest = c;
    if (c.size() >= 2 && (c[0] == '>' || c[0] == '<') && c[1] == '=') {
        op = c[0] == '>' ? 'g' : 'l';   // g = 大于等于, l = 小于等于
        rest = c.substr(2);
    } else if (c[0] == '>' || c[0] == '<') {
        op = c[0] == '>' ? 'G' : 'L';   // G = 大于, L = 小于
        rest = c.substr(1);
    } else if (c[0] == '=') {
        rest = c.substr(1);
    }
    rest = Trim(rest);

    int want[4] = {0, 0, 0, 0};
    int have[4] = {0, 0, 0, 0};
    std::string w1, w2;
    if (!ParseLibraryVersion(rest, want, w1)) {
        why = "版本约束「" + c + "」不是合法版本号（" + w1 + "）";
        return false;
    }
    if (!ParseLibraryVersion(actual, have, w2)) {
        why = "库的实际版本「" + Trim(actual) + "」不是合法版本号（" + w2 + "）";
        return false;
    }
    const int cmp = std::lexicographical_compare(want, want + 4, have, have + 4)
                        ? -1
                        : (std::lexicographical_compare(have, have + 4, want, want + 4)
                               ? 1
                               : 0);
    switch (op) {
    case 'g': if (cmp <= 0) return true; break;              // have >= want
    case 'l': if (cmp >= 0) return true; break;              // have <= want
    case 'G': if (cmp < 0)  return true; break;              // have >  want
    case 'L': if (cmp > 0)  return true; break;              // have <  want
    default:  if (cmp == 0) return true; break;              // have == want
    }
    why = "版本 " + NormalizeLibraryVersion(actual) + " 不满足约束 " + c;
    return false;
}

std::vector<std::string> MissingLibraryDependencies(const ProjectDoc& doc,
                                                    const std::vector<LibraryDep>& deps)
{
    std::vector<std::string> errs;
    for (const auto& d : deps) {
        const std::string name = Trim(d.name);
        if (name.empty()) {   // 依赖没写库名 = 库文件坏了，别猜
            errs.push_back("有一条依赖没有写库名");
            continue;
        }
        const LibraryRef* ref = nullptr;
        for (const auto& l : doc.libraries)
            if (l.name == name) { ref = &l; break; }
        if (ref == nullptr) {
            errs.push_back("缺少依赖库 " + name +
                           (Trim(d.constraint).empty() || Trim(d.constraint) == "*"
                                ? std::string()
                                : "（约束 " + Trim(d.constraint) + "）"));
            continue;
        }
        std::string why;
        if (!IsConstraintSatisfied(d.constraint, ref->version, why))
            errs.push_back("依赖库 " + name + "：" + why);
    }
    return errs;
}

std::vector<std::string> FindLibraryDependencyCycle(const ProjectDoc& doc)
{
    // 名字 -> 工程里真实存在的依赖名（指向不存在的库不构成环，导入期已经拦了）
    std::map<std::string, std::vector<std::string>> edges;
    std::set<std::string> present;
    for (const auto& l : doc.libraries) present.insert(l.name);
    for (const auto& l : doc.libraries) {
        std::vector<std::string> to;
        for (const auto& d : l.dependencies) {
            const std::string n = Trim(d.name);
            if (!n.empty() && present.count(n) != 0) to.push_back(n);
        }
        edges[l.name] = std::move(to);
    }

    std::vector<std::string> path;      // 当前 DFS 栈（环就在这里被找出来）
    std::set<std::string> onStack;
    std::set<std::string> done;
    std::vector<std::string> cycle;

    // 迭代式 DFS（显式栈）：代码不长，且不会在深依赖链上吃栈。
    struct Frame { std::string node; size_t next; };
    std::vector<Frame> st;
    for (const auto& l : doc.libraries) {
        if (!cycle.empty()) break;
        if (done.count(l.name) != 0) continue;
        st.push_back({l.name, 0});
        onStack.insert(l.name);
        path.push_back(l.name);
        while (!st.empty()) {
            Frame& f = st.back();
            const auto it = edges.find(f.node);
            const std::vector<std::string>* to =
                (it == edges.end()) ? nullptr : &it->second;
            const bool childLeft = to != nullptr && f.next < to->size();
            if (childLeft) {
                const std::string child = (*to)[f.next++];
                if (onStack.count(child) != 0) {
                    // 回到栈上某个节点 = 环。从它出现的位置开始截出路径。
                    auto at = std::find(path.begin(), path.end(), child);
                    for (auto p = at; p != path.end(); ++p) cycle.push_back(*p);
                    cycle.push_back(child);
                    break;
                }
                if (done.count(child) != 0) continue;
                onStack.insert(child);
                path.push_back(child);
                st.push_back({child, 0});
                continue;
            }
            onStack.erase(f.node);
            done.insert(f.node);
            path.pop_back();
            st.pop_back();
        }
    }
    return cycle;
}

} // namespace ladderapp
