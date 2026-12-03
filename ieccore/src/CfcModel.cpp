// ieccore 模块：CFC 数据模型实现 —— 结构口径对齐 CODESYS CFCObject（见 CfcModel.hpp 头注释）。
#include "ladderapp/iec/CfcModel.hpp"

#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
#include <cstdint>
#include <cstdlib>     // 参数值判界：strtod/strtol（进制字面量按底数解）
#include <functional>
#include <queue>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace ladderapp {

namespace cfc {

const char* KindName(Kind k) {
    switch (k) {
    case Box: return "box";
    case Input: return "input";
    case Output: return "output";
    case SourceMark: return "sourceMark";
    case SinkMark: return "sinkMark";
    case Jump: return "jump";
    case Label: return "label";
    case Return: return "return";
    case Selector: return "selector";
    case Composer: return "composer";
    case Comment: return "comment";
    case Page: return "page";
    }
    return "box";
}

bool KindFromName(const std::string& s, Kind& out) {
    for (int i = 0; i <= Page; ++i) {
        if (s == KindName(static_cast<Kind>(i))) {
            out = static_cast<Kind>(i);
            return true;
        }
    }
    return false;
}

} // namespace cfc

// ---- 文本槽下标约定（[CO]CFCBoxElement.cs:745-771,1468-1511）----
// 唯一允许触碰 texts 的地方：下标算错不会编译失败，只会"块名画到实例位上"，
// 存档里存的是文本项而不是下标，所以错一次就永久错下去。
namespace {

size_t NameSlot(const CfcElement& e) { return e.inputs.size() + e.outputs.size(); }
size_t InstanceSlot(const CfcElement& e) { return NameSlot(e) + 1; }
size_t RequiredTexts(const CfcElement& e) {
    return e.inputs.size() + e.outputs.size() + 2;
}

// 补齐到"引脚数 + 名 + 实例"的长度并**顺手发号**：从 JSON 读旧/半残图与插入新元件
// 时走这里，否则下游按下标取文本会越界、按 id 定位引用会指空。
void EnsureTextSlotsWithIds(CfcElement& e, long& nextId) {
    const size_t need = RequiredTexts(e);
    while (e.texts.size() < need) {
        CfcText t;
        t.id = nextId++;
        e.texts.push_back(t);
    }
}

// 结构不变式：texts.size() 恒等于 inputs+outputs+2（名与实例两个尾槽一直在位，
// 否则按下标取块名就会读到空串 —— 而"块名是空"在编译期只表现为一句
// "盒没有块名"，看不出是下标错位，最难查的那种）。
void SyncTextTail(CfcElement& e) {
    const size_t need = RequiredTexts(e);
    while (e.texts.size() < need) e.texts.push_back(CfcText());
    while (e.texts.size() > need) e.texts.pop_back();
}

std::string Lower(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (unsigned char ch : s) r.push_back(static_cast<char>(std::tolower(ch)));
    return r;
}

} // namespace

std::string CfcElementName(const CfcElement& e) { return e.name(); }
std::string CfcElementInstance(const CfcElement& e) { return e.instance(); }

void CfcElement::EnsureTextSlots() {
    const size_t need = RequiredTexts(*this);
    while (texts.size() < need) texts.push_back(CfcText());
}

std::string CfcElement::name() const {
    const size_t i = NameSlot(*this);
    return i < texts.size() ? texts[i].text : std::string();
}

std::string CfcElement::instance() const {
    const size_t i = InstanceSlot(*this);
    return i < texts.size() ? texts[i].text : std::string();
}

std::string CfcElement::inputText(size_t i) const {
    return i < inputs.size() && i < texts.size() ? texts[i].text : std::string();
}

std::string CfcElement::outputText(size_t j) const {
    const size_t k = inputs.size() + j;
    return j < outputs.size() && k < texts.size() ? texts[k].text : std::string();
}

void CfcElement::setName(const std::string& s) {
    EnsureTextSlots();      // 没有引脚的元件也得有名槽，否则这里会静默不写
    const size_t i = NameSlot(*this);
    if (i < texts.size()) texts[i].text = s;
}

void CfcElement::setInstance(const std::string& s) {
    EnsureTextSlots();
    const size_t i = InstanceSlot(*this);
    if (i < texts.size()) texts[i].text = s;
}

void CfcElement::setInputText(size_t i, const std::string& s) {
    if (i < inputs.size() && i < texts.size()) texts[i].text = s;
}

void CfcElement::setOutputText(size_t j, const std::string& s) {
    const size_t k = inputs.size() + j;
    if (j < outputs.size() && k < texts.size()) texts[k].text = s;
}

void CfcElement::AppendInput(std::string label) {
    // 新输入脚插在 inputs 尾：它的文本槽落在 [inputs) 段的末尾，正好是插入位，
    // 原有输出/名/实例三项整体后移一格（对侧 AddPinToComplexElementAction 同形）。
    CfcPin p;
    const size_t at = inputs.size();
    inputs.push_back(p);
    CfcText t;
    t.text = std::move(label);
    texts.insert(texts.begin() + static_cast<ptrdiff_t>(at), t);
    SyncTextTail(*this);
}

void CfcElement::AppendOutput(std::string label) {
    CfcPin p;
    const size_t at = inputs.size() + outputs.size();
    outputs.push_back(p);
    CfcText t;
    t.text = std::move(label);
    texts.insert(texts.begin() + static_cast<ptrdiff_t>(at), t);
    SyncTextTail(*this);
}

void CfcElement::RemoveInput(size_t i) {
    if (i >= inputs.size()) return;
    inputs.erase(inputs.begin() + static_cast<ptrdiff_t>(i));
    if (i < texts.size()) texts.erase(texts.begin() + static_cast<ptrdiff_t>(i));
    SyncTextTail(*this);
}

void CfcElement::RemoveOutput(size_t j) {
    if (j >= outputs.size()) return;
    outputs.erase(outputs.begin() + static_cast<ptrdiff_t>(j));
    const size_t k = inputs.size() + j;
    if (k < texts.size()) texts.erase(texts.begin() + static_cast<ptrdiff_t>(k));
    SyncTextTail(*this);
}

void CfcElement::InsertInput(size_t index, std::string label) {
    if (index > inputs.size()) index = inputs.size();
    CfcPin p;
    inputs.insert(inputs.begin() + static_cast<ptrdiff_t>(index), p);
    CfcText t;
    t.text = std::move(label);
    // 输入段落在 texts 头部，插入点就是 index；输出/名/实例三项整体后移（SyncTextTail 收尾）
    if (index > texts.size()) index = texts.size();
    texts.insert(texts.begin() + static_cast<ptrdiff_t>(index), std::move(t));
    SyncTextTail(*this);
}

void CfcElement::InsertOutput(size_t index, std::string label) {
    if (index > outputs.size()) index = outputs.size();
    CfcPin p;
    outputs.insert(outputs.begin() + static_cast<ptrdiff_t>(index), p);
    CfcText t;
    t.text = std::move(label);
    // 输出段起点 = 输入数；插入点在输入段之后
    size_t at = inputs.size() + index;
    if (at > texts.size()) at = texts.size();
    texts.insert(texts.begin() + static_cast<ptrdiff_t>(at), std::move(t));
    SyncTextTail(*this);
}

long CfcGraph::AllocId() { return nextId++; }

void CfcGraph::BuildIndex(std::map<long, PinRef>& pins,
                          std::map<long, const CfcConnection*>& bySource,
                          std::map<long, const CfcConnection*>& byDest) const {
    pins.clear();
    bySource.clear();
    byDest.clear();
    for (size_t ei = 0; ei < items.size(); ++ei) {
        const CfcElement& e = items[ei];
        for (size_t p = 0; p < e.inputs.size(); ++p)
            if (e.inputs[p].id >= 0) pins[e.inputs[p].id] = {static_cast<int>(ei), true, static_cast<int>(p)};
        for (size_t p = 0; p < e.outputs.size(); ++p)
            if (e.outputs[p].id >= 0) pins[e.outputs[p].id] = {static_cast<int>(ei), false, static_cast<int>(p)};
    }
    for (const auto& c : connections) {
        bySource[c.sourcePinId] = &c;
        byDest[c.destPinId] = &c;
    }
}

// ---- 隐式变量名（[CO]Common.cs:154-169 的 3.5.3+ 拼法）----
std::string CfcImplicitVarName(const std::string& pouName, long pinId) {
    return pouName + "__ImpVar__" + std::to_string(pinId);
}

bool CfcIsImplicitVar(const std::string& name) {
    return name.find("__ImpVar__") != std::string::npos;
}

namespace {

// 数据流前驱解析，含**网标透传**：一根线落在汇标号上时，真正的前驱是同名源标号
// 的输入侧元件 —— 对侧 GetElementConnectedAtInput 就是这么走的
// （[CE]GfxEdAdapter.cs:1400-1422：查到 sink mark 后按 Texts[0] 找 GetSourceConnectionMark）。
// 返回元件下标，-1 = 未连线；aliasDepth 防"源↔汇互接"造成的无限递归。
int PredElement(const CfcGraph& g,
                const std::map<long, CfcGraph::PinRef>& pins,
                const std::map<long, const CfcConnection*>& byDest,
                const std::map<long, const CfcConnection*>& bySource,
                const std::map<std::string, std::vector<int>>& marksByName,
                int elementIndex, int inputIndex, int aliasDepth) {
    if (aliasDepth > 8) return -1;
    const CfcElement& e = g.items[elementIndex];
    if (inputIndex < 0 || static_cast<size_t>(inputIndex) >= e.inputs.size()) return -1;
    auto pit = pins.find(e.inputs[inputIndex].id);
    if (pit == pins.end()) return -1;
    auto cit = byDest.find(pit->first);
    if (cit == byDest.end()) return -1;
    auto sit = pins.find(cit->second->sourcePinId);
    if (sit == pins.end()) return -1;
    const int srcIdx = sit->second.elementIndex;
    if (srcIdx < 0 || static_cast<size_t>(srcIdx) >= g.items.size()) return -1;
    const CfcElement& src = g.items[srcIdx];
    if (src.kind != cfc::SinkMark) return srcIdx;
    // 汇标号 → 同名源标号 → 源标号输入侧的元件
    const std::string markName = src.texts.empty() ? std::string() : src.texts[0].text;
    auto mit = marksByName.find(Lower(markName));
    if (mit == marksByName.end()) return -1;
    for (int mi : mit->second) {
        if (g.items[mi].kind != cfc::SourceMark) continue;
        return PredElement(g, pins, byDest, bySource, marksByName, mi, 0, aliasDepth + 1);
    }
    return -1;
}

} // namespace

// "产出语句"的判据：整图整理、选中域整理与手动钉位次共用同一条规则
bool EmitsStatement(const CfcElement& e);

CfcOrderInfo CfcAnalyzeOrder(const CfcGraph& g) {
    CfcOrderInfo info;
    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> bySource, byDest;
    g.BuildIndex(pins, bySource, byDest);

    std::map<std::string, std::vector<int>> marks;
    for (size_t i = 0; i < g.items.size(); ++i)
        if (g.items[i].kind == cfc::SourceMark || g.items[i].kind == cfc::SinkMark)
            if (!g.items[i].texts.empty())
                marks[Lower(g.items[i].texts[0].text)].push_back(static_cast<int>(i));

    auto predsOf = [&](int ei, int inputIndex) {
        return PredElement(g, pins, byDest, bySource, marks, ei, inputIndex, 0);
    };

    // 反馈标记：memo 化 DFS，形状照 [CE]GfxEdAdapter.cs:1485-1540 的
    // FindFeedbacks/HasFeedback —— 每个元件一张按输入脚下标的 bool[]，
    // **已判定为反馈的边在后续递归里当剪枝用**（不再沿它找环），
    // 所以一个环只标真正闭环的那条边，不会把整条链都染成反馈。
    std::map<int, std::vector<char>> fb;   // 元件下标 -> 各输入脚是否反馈
    std::function<bool(int, int, std::unordered_set<int>&)> hasFb;
    hasFb = [&](int from, int target, std::unordered_set<int>& used) -> bool {
        if (used.count(from)) return false;
        used.insert(from);
        if (from == target) return true;
        auto it = fb.find(from);
        if (it == fb.end()) return false;
        for (size_t i = 0; i < it->second.size(); ++i) {
            if (it->second[i]) continue;             // 剪枝：这条边已是延迟边
            const int p = predsOf(from, static_cast<int>(i));
            if (p < 0) continue;
            if (hasFb(p, target, used)) return true;
        }
        return false;
    };
    for (size_t ei = 0; ei < g.items.size(); ++ei) {
        if (g.items[ei].kind == cfc::Page || g.items[ei].kind == cfc::Comment) continue;
        std::vector<char>& slot = fb[static_cast<int>(ei)];
        slot.assign(g.items[ei].inputs.size(), 0);
        for (size_t i = 0; i < g.items[ei].inputs.size(); ++i) {
            const int p = predsOf(static_cast<int>(ei), static_cast<int>(i));
            if (p < 0) continue;
            std::unordered_set<int> used;
            if (hasFb(p, static_cast<int>(ei), used)) {
                slot[i] = 1;
                info.feedback[{g.items[ei].id, static_cast<int>(i)}] = true;
            }
        }
    }

    // 网络分组：无向连通分量，走法同 [CE]MakeNetwork（[CE]GfxEdAdapter.cs:1210-1238，
    // 入边出边都扩散），只是这里用并查集避免深递归。
    std::unordered_map<int, int> parent;
    std::function<int(int)> find = [&](int x) {
        auto it = parent.find(x);
        if (it == parent.end()) { parent[x] = x; return x; }
        if (it->second == x) return x;
        int r = find(it->second);
        it->second = r;
        return r;
    };
    auto unite = [&](int a, int b) { parent[find(a)] = find(b); };
    for (size_t ei = 0; ei < g.items.size(); ++ei) {
        find(static_cast<int>(ei));
        for (size_t p = 0; p < g.items[ei].inputs.size(); ++p) {
            const int src = predsOf(static_cast<int>(ei), static_cast<int>(p));
            if (src >= 0) unite(static_cast<int>(ei), src);
        }
    }
    std::map<int, std::vector<long>> groups;
    for (size_t ei = 0; ei < g.items.size(); ++ei)
        if (g.items[ei].kind != cfc::Page && g.items[ei].kind != cfc::Comment)
            groups[find(static_cast<int>(ei))].push_back(g.items[ei].id);
    for (auto& kv : groups) info.networks.push_back(kv.second);
    return info;
}

bool CfcOrderByTopology(CfcGraph& g) {
    const CfcOrderInfo info = CfcAnalyzeOrder(g);
    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> bySource, byDest;
    g.BuildIndex(pins, bySource, byDest);
    std::map<std::string, std::vector<int>> marks;
    for (size_t i = 0; i < g.items.size(); ++i)
        if ((g.items[i].kind == cfc::SourceMark || g.items[i].kind == cfc::SinkMark) &&
            !g.items[i].texts.empty())
            marks[Lower(g.items[i].texts[0].text)].push_back(static_cast<int>(i));

    const auto& items = g.items;
    auto preds = [&](int ei, int ii) {
        return PredElement(g, pins, byDest, bySource, marks, ei, ii, 0);
    };
    const auto emits = [](const CfcElement& e) { return EmitsStatement(e); };

    // 只对"产出语句"的元件排序；其余保持相对次序跟在后面（对侧把这些先摘出
    // 待排表：[CE]GfxEdAdapter.cs:1251-1266 里 GetExecutionOrder<0 的直接挪走）。
    std::vector<int> emitting, rest;
    for (size_t i = 0; i < items.size(); ++i)
        (emits(items[i]) ? emitting : rest).push_back(static_cast<int>(i));

    std::unordered_set<int> placed;
    std::vector<int> out;
    auto depsReady = [&](int ei) {
        for (size_t p = 0; p < items[ei].inputs.size(); ++p) {
            // 反馈边不算依赖：它读的就是上一拍的槽值，本来就不要求源先执行
            if (info.feedback.count({items[ei].id, static_cast<int>(p)})) continue;
            const int src = preds(ei, static_cast<int>(p));
            if (src >= 0 && emits(items[src]) && !placed.count(src)) return false;
        }
        return true;
    };

    // 两轮：先把用户钉了 executionOrder 的元件（与 selector —— 对侧同样当锚）
    // 按现有相对次序落位，再对剩下的做 Kahn。锚点自己也在环里时照样落位
    // （对侧"推不动就整批落下"的同一条出路，环就是这么断的）。
    for (int round = 0; round < 2; ++round) {
        bool progress = true;
        while (progress) {
            progress = false;
            for (int ei : emitting) {
                if (placed.count(ei)) continue;
                const bool pinned = items[ei].executionOrder >= 0 ||
                                    items[ei].kind == cfc::Selector;
                if (round == 0 ? !pinned : pinned) continue;
                if (round == 1 && !depsReady(ei)) continue;
                placed.insert(ei);
                out.push_back(ei);
                progress = true;
                break;   // 一轮只落一个，保证次序确定
            }
        }
    }
    // 卡死批（环上剩下的）：按原 items 相对次序整批落下
    bool cyclic = out.size() < emitting.size();
    for (int ei : emitting)
        if (!placed.count(ei)) { placed.insert(ei); out.push_back(ei); }

    std::vector<CfcElement> reordered;
    reordered.reserve(g.items.size());
    for (int ei : out) reordered.push_back(g.items[ei]);
    for (int ei : rest) reordered.push_back(g.items[ei]);
    g.items.swap(reordered);
    return !cyclic;
}

bool CfcOrderByDataFlow(CfcGraph& g) {
    const CfcOrderInfo info = CfcAnalyzeOrder(g);
    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> bySource, byDest;
    g.BuildIndex(pins, bySource, byDest);
    std::map<std::string, std::vector<int>> marks;
    for (size_t i = 0; i < g.items.size(); ++i)
        if ((g.items[i].kind == cfc::SourceMark || g.items[i].kind == cfc::SinkMark) &&
            !g.items[i].texts.empty())
            marks[Lower(g.items[i].texts[0].text)].push_back(static_cast<int>(i));

    const auto& items = g.items;
    const auto emits = [](const CfcElement& e) { return EmitsStatement(e); };

    // 页序表：按页对象在 items 里的出现顺序给页排号（pageId==0 归最前）
    std::map<long, int> pageRank;
    int nextPageRank = 1;
    for (const auto& e : items)
        if (e.kind == cfc::Page) pageRank[e.id] = nextPageRank++;
    auto rankOfPage = [&](long pid) {
        auto it = pageRank.find(pid);
        return it == pageRank.end() ? 0 : it->second;
    };

    std::vector<int> emitting, rest;
    std::map<int, int> emitPos;
    for (size_t i = 0; i < items.size(); ++i) {
        if (emits(items[i])) {
            emitPos[static_cast<int>(i)] = static_cast<int>(emitting.size());
            emitting.push_back(static_cast<int>(i));
        } else {
            rest.push_back(static_cast<int>(i));
        }
    }
    if (emitting.empty()) return true;

    // 建有向依赖图（跳过反馈边）与无向连通图（用于按数据流网络归组）
    const int n = static_cast<int>(emitting.size());
    std::vector<std::vector<int>> preds(n), succs(n), undir(n);
    for (int u = 0; u < n; ++u) {
        const int ei = emitting[u];
        for (size_t p = 0; p < items[ei].inputs.size(); ++p) {
            if (info.feedback.count({items[ei].id, static_cast<int>(p)})) continue;
            const int src = PredElement(g, pins, byDest, bySource, marks, ei,
                                        static_cast<int>(p), 0);
            if (src < 0 || !emits(items[src])) continue;
            auto it = emitPos.find(src);
            if (it == emitPos.end() || it->second == u) continue;
            const int v = it->second;
            preds[u].push_back(v);
            succs[v].push_back(u);
            undir[u].push_back(v);
            undir[v].push_back(u);
        }
    }

    // 提取数据流连通分量（网络），每个网络内部连续落位
    std::vector<int> comp(n, -1);
    std::vector<std::vector<int>> nets;
    for (int i = 0; i < n; ++i) {
        if (comp[i] >= 0) continue;
        const int cid = static_cast<int>(nets.size());
        std::vector<int> members;
        std::vector<int> q = {i};
        comp[i] = cid;
        for (size_t qi = 0; qi < q.size(); ++qi) {
            int cur = q[qi];
            members.push_back(cur);
            for (int nb : undir[cur]) {
                if (comp[nb] < 0) {
                    comp[nb] = cid;
                    q.push_back(nb);
                }
            }
        }
        nets.push_back(std::move(members));
    }

    auto geoLess = [&](int u, int v) {
        const CfcElement& a = items[emitting[u]];
        const CfcElement& b = items[emitting[v]];
        const int pa = rankOfPage(a.pageId), pb = rankOfPage(b.pageId);
        if (pa != pb) return pa < pb;
        if (a.y != b.y) return a.y < b.y;
        if (a.x != b.x) return a.x < b.x;
        return a.id < b.id;
    };

    // 网络间按页序 → 网络最左上角元件 (y, x) 排序
    std::vector<int> netOrder(nets.size());
    for (size_t i = 0; i < nets.size(); ++i) netOrder[i] = static_cast<int>(i);
    std::vector<int> netAnchor(nets.size(), 0);
    for (size_t i = 0; i < nets.size(); ++i) {
        int best = nets[i][0];
        for (int u : nets[i])
            if (geoLess(u, best)) best = u;
        netAnchor[i] = best;
    }
    std::sort(netOrder.begin(), netOrder.end(), [&](int a, int b) {
        return geoLess(netAnchor[a], netAnchor[b]);
    });

    // 网络内做数据流 Kahn 排序（同层按左→右 x、上→下 y 决胜；重排后清除旧钉序 executionOrder）
    std::vector<int> out;
    out.reserve(n);
    bool cyclic = false;
    for (int nid : netOrder) {
        const auto& members = nets[nid];
        std::unordered_set<int> inNet(members.begin(), members.end());
        std::unordered_set<int> placed;
        std::vector<int> netOut;
        netOut.reserve(members.size());
        auto ready = [&](int u) {
            for (int p : preds[u])
                if (inNet.count(p) && !placed.count(p)) return false;
            return true;
        };
        while (netOut.size() < members.size()) {
            int pick = -1;
            for (int u : members) {
                if (placed.count(u) || !ready(u)) continue;
                if (pick < 0) {
                    pick = u;
                } else {
                    const CfcElement& a = items[emitting[u]];
                    const CfcElement& b = items[emitting[pick]];
                    const int pa = rankOfPage(a.pageId), pb = rankOfPage(b.pageId);
                    bool better = false;
                    if (pa != pb) better = pa < pb;
                    else if (a.x != b.x) better = a.x < b.x;
                    else if (a.y != b.y) better = a.y < b.y;
                    else better = a.id < b.id;
                    if (better) pick = u;
                }
            }
            if (pick < 0) {
                cyclic = true;
                for (int u : members) {
                    if (placed.count(u)) continue;
                    if (pick < 0 || geoLess(u, pick)) pick = u;
                }
            }
            placed.insert(pick);
            netOut.push_back(pick);
        }
        for (int u : netOut) out.push_back(emitting[u]);
    }

    std::vector<CfcElement> reordered;
    reordered.reserve(g.items.size());
    for (int ei : out) {
        CfcElement el = g.items[ei];
        el.executionOrder = -1;
        reordered.push_back(std::move(el));
    }
    for (int ei : rest) reordered.push_back(g.items[ei]);
    g.items.swap(reordered);
    return !cyclic;
}

// 发射名次只看"产出语句"的元件（与 CfcOrderByTopology 的 emits 判据同一条规则，
// 两处各写一遍就会长成"整理命令数的位次"与"手动钉位次数的位次"不一样）。
bool EmitsStatement(const CfcElement& e) {
    switch (e.kind) {
    case cfc::Box: case cfc::Output: case cfc::Jump: case cfc::Label:
    case cfc::Return: case cfc::Selector: case cfc::Composer:
        return true;
    default:
        return false;   // 输入元件/网标/注释/页都只是表达式贡献，位置无所谓
    }
}


bool CfcOrderByTopologySelected(CfcGraph& g, const std::vector<long>& ids) {
    if (ids.empty()) return false;      // 对侧 requiresSelection:true
    std::set<long> sel(ids.begin(), ids.end());
    std::vector<int> slots;
    std::vector<long> moving;
    for (size_t i = 0; i < g.items.size(); ++i) {
        if (!sel.count(g.items[i].id)) continue;
        slots.push_back(static_cast<int>(i));
        moving.push_back(g.items[i].id);
    }
    if (slots.empty()) return false;    // 选中的都不在这张图上（撤销回放后可能）

    // 整图先排一遍拿"目标名次"（复用同一条拓扑规则，不另写一份 Kahn）
    CfcGraph probe = g;
    const bool acyclic = CfcOrderByTopology(probe);
    std::map<long, int> rank;
    for (size_t i = 0; i < probe.items.size(); ++i)
        rank.insert({probe.items[i].id, static_cast<int>(i)});

    std::stable_sort(moving.begin(), moving.end(), [&](long a, long b) {
        const auto ia = rank.find(a), ib = rank.find(b);
        const int ra = ia == rank.end() ? INT_MAX : ia->second;
        const int rb = ib == rank.end() ? INT_MAX : ib->second;
        return ra < rb;
    });
    std::vector<CfcElement> out = g.items;
    for (size_t k = 0; k < slots.size(); ++k) {
        const auto it = std::find_if(g.items.begin(), g.items.end(),
                                     [&](const CfcElement& e) { return e.id == moving[k]; });
        if (it == g.items.end()) continue;
        out[slots[k]] = *it;
    }
    g.items.swap(out);
    return acyclic;
}

int CfcEmitterCount(const CfcGraph& g) {
    int n = 0;
    for (const auto& e : g.items) if (EmitsStatement(e)) ++n;
    return n;
}

int CfcExecutionOrdinal(const CfcGraph& g, long id) {
    int n = 0;
    for (const auto& e : g.items) {
        if (!EmitsStatement(e)) continue;
        ++n;
        if (e.id == id) return n;
    }
    return -1;
}

bool CfcSetExecutionOrder(CfcGraph& g, long id, int ordinal) {
    if (ordinal < 1) return false;
    const int cur = CfcExecutionOrdinal(g, id);
    if (cur < 0) return false;                       // 不产出语句 = 没有位置可钉
    const int total = CfcEmitterCount(g);
    const int target = ordinal > total ? total : ordinal;   // 越界钳到末位（对侧同形）
    // 先把自己摘出来，再在"没有自己"的表里数第 target 枚发射元件，插到它**前面**
    // （对侧 SetExecutionOrderAction 就是"插到执行序==N 的那枚之前"）。
    // 注意摘的是 id 那一枚，不是现在占着第 target 位的那枚 —— 抄错过一次，
    // 表现是"把别人搬走了，自己要的位次没变"。
    size_t self = g.items.size();
    for (size_t i = 0; i < g.items.size(); ++i)
        if (g.items[i].id == id) { self = i; break; }
    if (self >= g.items.size()) return false;
    CfcElement moving = g.items[self];
    moving.executionOrder = ordinal;                 // 从此它是锚点
    g.items.erase(g.items.begin() + static_cast<long>(self));

    size_t insertAt = g.items.size();
    int seen = 0;
    for (size_t i = 0; i < g.items.size(); ++i) {
        if (!EmitsStatement(g.items[i])) continue;
        ++seen;
        if (seen == target) { insertAt = i; break; }
    }
    if (seen < target) {   // 剩下的发射元件不够 target 个：落在最后一枚之后
        for (size_t i = g.items.size(); i-- > 0; )
            if (EmitsStatement(g.items[i])) { insertAt = i + 1; break; }
    }
    g.items.insert(g.items.begin() + static_cast<long>(insertAt), moving);
    return true;
}

namespace {
void CfcTopologicalInsertImpl() {}
} // namespace

void CfcTopologicalInsert(CfcGraph& g, const CfcElement& e) {
    // 先落尾部再整理：对侧 TopologicalInsert 的效果就是"新元件排在它所有前驱之后"，
    // 而整表次序仍由同一套规则决定，分两条路反而会长出两种结果。
    CfcElement copy = e;
    if (copy.id < 0) copy.id = g.AllocId();
    EnsureTextSlotsWithIds(copy, g.nextId);
    for (auto& p : copy.inputs) if (p.id < 0) p.id = g.AllocId();
    for (auto& p : copy.outputs) if (p.id < 0) p.id = g.AllocId();
    for (auto& t : copy.texts) if (t.id < 0) t.id = g.AllocId();
    g.items.push_back(copy);
    CfcOrderByTopology(g);
}

// ---- 重构：变量 ↔ 盒引脚 ----
namespace {

// 大小写不敏感相等（IEC 标识符口径）
bool IEqName(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

// 名字槽是否"正好"是某个标识符（不含运算符/空格/点）—— 只有这种输入/输出元件
// 才能整体删；复合表达式（A + gCount）保留元件，交给调用方做整词重写。
bool IsSimpleIdentifier(const std::string& s) {
    if (s.empty()) return false;
    unsigned char c0 = static_cast<unsigned char>(s[0]);
    if (!(std::isalpha(c0) || s[0] == '_')) return false;
    for (unsigned char c : s)
        if (!(std::isalnum(c) || c == '_')) return false;
    return true;
}

} // namespace

int CfcReorderPins(CfcElement& e, const std::vector<std::string>& newInputOrder,
                   const std::vector<std::string>& newOutputOrder) {
    const size_t nIn = e.inputs.size(), nOut = e.outputs.size();
    // 下标约定被破坏的图不动（别把坏图改得更坏）
    if (e.texts.size() != nIn + nOut + 2) return 0;

    // 一个段的重排：按 order 里的名字依次挑脚，未列名的按原相对序补到末尾。
    // moved 只在"脚的新位置 != 旧位置"时累加 —— 表里没有任何顺序变化就返回 0。
    auto reorderSeg = [](const std::vector<CfcPin>& pins, const std::vector<CfcText>& texts,
                         size_t textBase, const std::vector<std::string>& order,
                         std::vector<CfcPin>* outPins, std::vector<CfcText>* outTexts) -> int {
        const size_t n = pins.size();
        std::vector<bool> used(n, false);
        int moved = 0;
        for (const auto& want : order) {
            int found = -1;
            for (size_t i = 0; i < n; ++i)
                if (!used[i] && IEqName(texts[textBase + i].text, want)) { found = static_cast<int>(i); break; }
            if (found < 0) continue;
            used[static_cast<size_t>(found)] = true;
            if (static_cast<size_t>(found) != outPins->size()) ++moved;
            outPins->push_back(pins[static_cast<size_t>(found)]);
            outTexts->push_back(texts[textBase + static_cast<size_t>(found)]);
        }
        for (size_t i = 0; i < n; ++i) {
            if (used[i]) continue;
            if (i != outPins->size()) ++moved;
            outPins->push_back(pins[i]);
            outTexts->push_back(texts[textBase + i]);
        }
        return moved;
    };

    std::vector<CfcPin> newIn, newOut;
    std::vector<CfcText> newInT, newOutT;
    int moved = reorderSeg(e.inputs, e.texts, 0, newInputOrder, &newIn, &newInT);
    moved += reorderSeg(e.outputs, e.texts, nIn, newOutputOrder, &newOut, &newOutT);
    if (moved == 0) return 0;

    e.inputs.swap(newIn);
    e.outputs.swap(newOut);
    // 重建 texts，段序恒为 [输入标签][输出标签][块名][实例名]，文本项原样搬运（保住 id）
    std::vector<CfcText> rebuilt;
    rebuilt.reserve(nIn + nOut + 2);
    for (auto& t : newInT) rebuilt.push_back(t);
    for (auto& t : newOutT) rebuilt.push_back(t);
    rebuilt.push_back(e.texts[nIn + nOut]);       // 块名
    rebuilt.push_back(e.texts[nIn + nOut + 1]);   // 实例名
    e.texts.swap(rebuilt);
    return moved;
}

bool CfcSetEnEno(CfcGraph& g, long elementId, bool on, std::string* why) {
    CfcElement* e = nullptr;
    for (auto& it : g.items)
        if (it.id == elementId) { e = &it; break; }
    if (e == nullptr) {
        if (why != nullptr) *why = "元件不存在";
        return false;
    }
    const auto say = [why](const char* text) {
        if (why != nullptr) *why = text;
        return false;
    };
    if (on) {
        if (e->enEno) return say("已经开着 EN/ENO");
        // 同名脚已存在：插下去就是两枚 EN，而编译器只认 0 号脚那一枚，另一枚成死脚
        for (size_t i = 0; i < e->inputs.size(); ++i)
            if (IEqName(e->inputText(i), "EN")) return say("盒上已有名为 EN 的输入脚");
        for (size_t j = 0; j < e->outputs.size(); ++j)
            if (IEqName(e->outputText(j), "ENO")) return say("盒上已有名为 ENO 的输出脚");
        e->InsertInput(0, "EN");
        e->inputs[0].id = g.AllocId();
        e->texts[0].modifiable = false;          // 固定标签：画布不给改
        e->InsertOutput(0, "ENO");
        e->outputs[0].id = g.AllocId();
        e->texts[e->inputs.size()].modifiable = false;   // 输出段第一槽 = ENO
        for (auto& t : e->texts) if (t.id < 0) t.id = g.AllocId();
        e->enEno = true;
        return true;
    }
    if (!e->enEno) return say("已经关着 EN/ENO");
    // 摘之前确认这两枚就是我们插的那两枚（标签对得上）；对不上说明图被手工改过，
    // 照摘会摘错脚。EN 还接着线就不摘 —— RemoveInput 会静默丢掉那条连线。
    const bool enFirst = !e->inputs.empty() && IEqName(e->inputText(0), "EN");
    const bool enoFirst = !e->outputs.empty() && IEqName(e->outputText(0), "ENO");
    if (enFirst) {
        const long enPin = e->inputs[0].id;
        for (const auto& c : g.connections)
            if (c.destPinId == enPin)
                return say("EN 脚还接着线：先断开再关 EN/ENO");
    }
    if (enoFirst) {
        const long enoPin = e->outputs[0].id;
        for (const auto& c : g.connections)
            if (c.sourcePinId == enoPin)
                return say("ENO 脚还接着线：先断开再关 EN/ENO");
    }
    if (enFirst) e->RemoveInput(0);
    if (enoFirst) e->RemoveOutput(0);
    e->enEno = false;
    return true;
}

int CfcRemoveUnusedInputPins(CfcGraph& g, long elementId, size_t keepMin) {
    CfcElement* e = nullptr;
    for (auto& it : g.items)
        if (it.id == elementId) { e = &it; break; }
    if (e == nullptr || e->inputs.size() <= keepMin) return 0;
    // 接在哪些输入脚上：一次扫表建集合，后面每个脚 O(1) 判
    std::set<long> wired;
    for (const auto& c : g.connections) wired.insert(c.destPinId);
    int removed = 0;
    // 逆序摘：删一个只让还没扫到的那些下标前移，先摘后面的不影响前面的判断
    for (size_t i = e->inputs.size(); i-- > keepMin;) {
        if (wired.count(e->inputs[i].id) != 0) continue;   // 接着线的脚不动
        e->RemoveInput(i);
        ++removed;
    }
    return removed;
}

int CfcRemovePinByLabel(CfcElement& e, const std::string& label, bool input) {
    int removed = 0;
    // 从后往前删，避免删一个下标就整体前移
    if (input) {
        for (int i = static_cast<int>(e.inputs.size()) - 1; i >= 0; --i)
            if (IEqName(e.inputText(static_cast<size_t>(i)), label)) {
                e.RemoveInput(static_cast<size_t>(i));
                ++removed;
            }
    } else {
        for (int j = static_cast<int>(e.outputs.size()) - 1; j >= 0; --j)
            if (IEqName(e.outputText(static_cast<size_t>(j)), label)) {
                e.RemoveOutput(static_cast<size_t>(j));
                ++removed;
            }
    }
    return removed;
}

int CfcPruneConnections(CfcGraph& g) {
    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> bySrc, byDst;
    g.BuildIndex(pins, bySrc, byDst);
    const size_t before = g.connections.size();
    std::vector<CfcConnection> kept;
    kept.reserve(before);
    for (const auto& c : g.connections) {
        // 两端都必须还是"某个现存元件的现存引脚"
        if (pins.find(c.sourcePinId) == pins.end()) continue;
        if (pins.find(c.destPinId) == pins.end()) continue;
        kept.push_back(c);
    }
    g.connections.swap(kept);
    if (!g.paths.empty()) {
        std::set<long> aliveConns;
        for (const auto& c : g.connections) aliveConns.insert(c.id);
        std::vector<CfcRoutingPath> keptPaths;
        keptPaths.reserve(g.paths.size());
        for (auto& p : g.paths) {
            if (aliveConns.count(p.connectionId) != 0)
                keptPaths.push_back(std::move(p));
        }
        g.paths.swap(keptPaths);
    }
    return static_cast<int>(before - g.connections.size());
}

int CfcDropVariable(CfcGraph& g, const std::string& varName) {
    // 项目变量在 CFC 里只住在输入/输出元件的名字槽里（盒的引脚标签是形参名，
    // 与被删的项目变量无关 —— 这与对侧"删接口变量"删的是同名 Input/Output 元件
    // 是同一件事）。名字槽是复合表达式（A + gCount）时保留元件，标识符的空缺
    // 由调用方用整词重写填掉（对侧 HandleInputOrOutput 的保守分支同此）。
    int removedElements = 0;
    std::vector<CfcElement> kept;
    kept.reserve(g.items.size());
    for (const auto& e : g.items) {
        const bool named = (e.kind == cfc::Input || e.kind == cfc::Output) &&
                           IsSimpleIdentifier(e.name()) && IEqName(e.name(), varName);
        if (named) { ++removedElements; continue; }
        kept.push_back(e);
    }
    if (removedElements > 0) g.items.swap(kept);
    CfcPruneConnections(g);   // 被删元件上的连线随之悬空，一并剪掉
    return removedElements;
}

// ---- 分组（[CE]AbstractElementGroupAction.cs:39-73）----
// 只给元件盖号：页是容器（对侧 Group() 也只对 ICFCElement 盖，页不参与），
// 连线没有 groupId 字段。新组号取"现有最大组号 + 1"，保证同一张图里不撞。
long CfcGroupElements(CfcGraph& g, const std::vector<long>& ids) {
    if (ids.empty()) return 0;
    const std::set<long> want(ids.begin(), ids.end());
    long maxGid = 0;
    for (const auto& e : g.items) maxGid = std::max(maxGid, e.groupId);
    const long gid = maxGid + 1;
    int n = 0;
    for (auto& e : g.items) {
        if (e.kind == cfc::Page) continue;          // 页不参与分组
        if (!want.count(e.id)) continue;
        e.groupId = gid;
        ++n;
    }
    return n > 0 ? gid : 0;
}

int CfcUngroupElements(CfcGraph& g, long groupId) {
    if (groupId == 0) return 0;   // 0 = 未分组，不是一个可取消的组
    int n = 0;
    for (auto& e : g.items) {
        if (e.groupId == groupId) { e.groupId = 0; ++n; }
    }
    return n;
}

std::vector<long> CfcGroupMembers(const CfcGraph& g, long groupId) {
    std::vector<long> out;
    if (groupId == 0) return out;
    for (const auto& e : g.items)
        if (e.groupId == groupId) out.push_back(e.id);
    return out;
}

// ---- 叠放序 ----
namespace {

// 按 want 把 items 分成"保留序"与"命中序"两段，front = 命中段在后、back = 命中段在前。
// 返回是否真的改了序（一个都没命中 / 本来就在目标位置 -> false，调用方据此跳过落盘）。
bool ReorderBySelection(CfcGraph& g, const std::set<long>& want, bool front) {
    if (want.empty()) return false;
    std::vector<CfcElement> hits, rest;
    hits.reserve(want.size());
    rest.reserve(g.items.size());
    for (const auto& e : g.items) (want.count(e.id) ? hits : rest).push_back(e);
    if (hits.empty() || hits.size() == g.items.size()) return false;
    std::vector<CfcElement> out;
    out.reserve(g.items.size());
    if (front) {
        out.insert(out.end(), rest.begin(), rest.end());
        out.insert(out.end(), hits.begin(), hits.end());
    } else {
        out.insert(out.end(), hits.begin(), hits.end());
        out.insert(out.end(), rest.begin(), rest.end());
    }
    bool same = (out.size() == g.items.size());
    for (size_t i = 0; same && i < out.size(); ++i) same = (out[i].id == g.items[i].id);
    if (same) return false;   // 本来就在目标位置
    g.items.swap(out);
    return true;
}

} // namespace

bool CfcSendToFront(CfcGraph& g, const std::vector<long>& ids) {
    return ReorderBySelection(g, std::set<long>(ids.begin(), ids.end()), /*front=*/true);
}

bool CfcSendToBack(CfcGraph& g, const std::vector<long>& ids) {
    return ReorderBySelection(g, std::set<long>(ids.begin(), ids.end()), /*front=*/false);
}

// ---- 连线按数据类型着色（纯映射）----
int CfcTypeColorSlot(const std::string& typeText) {
    std::string s;
    s.reserve(typeText.size());
    for (char c : typeText)
        if (!std::isspace(static_cast<unsigned char>(c))) s.push_back(c);
    if (s.empty()) return CfcColorDefault;
    auto upper = [](std::string v) {
        for (char& c : v) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        return v;
    };
    std::string u = upper(s);
    // ARRAY[a..b] OF <elem> -> 看元素类型（数组的颜色跟着元素走，对侧按 DerivedType 也是这个口径）
    if (u.rfind("ARRAY", 0) == 0) {
        const size_t of = u.find("OF");
        if (of == std::string::npos) return CfcColorOther;
        s = s.substr(of + 2);
        u = upper(s);
    }
    // 命名空间前缀 NS.TYPE -> TYPE（数组范围里的 '.' 已在上一步剥掉）
    if (u.find('[') == std::string::npos) {
        const size_t dot = u.rfind('.');
        if (dot != std::string::npos) u = u.substr(dot + 1);
    }
    // 参数后缀 STRING(80) / WSTRING(20)
    const size_t lp = u.find('(');
    if (lp != std::string::npos) u = u.substr(0, lp);
    if (u.empty()) return CfcColorDefault;

    static const std::set<std::string> kBool = {"BOOL"};
    static const std::set<std::string> kBit = {"BYTE", "WORD", "DWORD", "LWORD"};
    static const std::set<std::string> kSigned = {"SINT", "INT", "DINT", "LINT"};
    static const std::set<std::string> kUnsigned = {"USINT", "UINT", "UDINT", "ULINT"};
    static const std::set<std::string> kReal = {"REAL", "LREAL"};
    static const std::set<std::string> kStr = {"STRING", "WSTRING", "CHAR", "WCHAR"};
    static const std::set<std::string> kTime = {"TIME", "LTIME", "DATE", "LDATE",
                                                "TOD", "LTOD", "DT", "LDT"};
    if (kBool.count(u)) return CfcColorBool;
    if (kBit.count(u)) return CfcColorBitStr;
    if (kSigned.count(u)) return CfcColorIntSigned;
    if (kUnsigned.count(u)) return CfcColorIntUnsigned;
    if (kReal.count(u)) return CfcColorReal;
    if (kStr.count(u)) return CfcColorString;
    if (kTime.count(u)) return CfcColorTime;
    return CfcColorOther;
}

// ---- 工艺参数与合成初始化方法 ----
CfcParamSet CfcCollectParameters(const CfcGraph& g) {
    CfcParamSet set;
    // 遍历序 = items 序（对侧 CollectItemsVisitor 也是按文档序访问）；每条参数
    // 带上宿主盒的实例名，空的实例名对侧直接跳过（Instance 没设就发不出来）。
    for (const auto& e : g.items) {
        if (e.kind != cfc::Box) continue;   // 参数只挂在盒上
        const std::string inst = e.instance();
        auto take = [&](const std::vector<CfcParameter>& src, bool prepared) {
            for (const auto& p : src) {
                if (inst.empty()) continue;   // 对侧：!string.IsNullOrEmpty(stInstanceText)
                CfcParamRef r;
                r.elementId = e.id;
                r.elementName = e.name();
                r.param = p;
                r.param.instance = inst;
                r.prepared = prepared;
                set.params.push_back(std::move(r));
            }
        };
        take(e.parameters, false);
        take(e.preparedParameters, true);
    }
    // 重名实例检测：同一实例名出现在多个盒上 → AmbigousInstanceUsage（对侧 :44-46）
    for (size_t i = 0; i < set.params.size() && !set.ambiguousInstance; ++i) {
        for (size_t j = i + 1; j < set.params.size(); ++j) {
            if (set.params[i].elementId == set.params[j].elementId) continue;
            if (IEqName(set.params[i].param.instance, set.params[j].param.instance)) {
                set.ambiguousInstance = true;
                break;
            }
        }
    }
    // 稳定排序：按 (实例名, 元件 id, 形参名)，与合成发射序一致（对侧 OrderBy(Instance)）
    std::stable_sort(set.params.begin(), set.params.end(),
                     [](const CfcParamRef& a, const CfcParamRef& b) {
                         const int c = Lower(a.param.instance).compare(Lower(b.param.instance));
                         if (c != 0) return c < 0;
                         if (a.elementId != b.elementId) return a.elementId < b.elementId;
                         return Lower(a.param.identifier) < Lower(b.param.identifier);
                     });
    return set;
}

std::string CfcParameterInitMethodName(const std::string& pouName) {
    return "__InitializeParameters_" + pouName;
}

std::string CfcParameterInitVariableName(const std::string& pouName) {
    return "__bInitParameters_" + pouName;
}

const char* CfcParameterInitReturnType() { return "BOOL"; }

std::string CfcSynthesizeParameterInit(const std::string& pouName, const CfcGraph& g) {
    (void)pouName;
    const CfcParamSet set = CfcCollectParameters(g);
    std::string body;
    for (const auto& r : set.params) {
        // 准备值表不发：对侧要先"接受准备值"（[CE]IncurPreparedParametersAction.cs）把它
        // 提升进 Parameters 才进初始化方法。在这里一起发就成了未接受的准备值抢跑。
        if (r.prepared) continue;
        if (r.param.identifier.empty()) continue;
        const std::string v = r.param.value;   // 空值 = 这条不发射（对侧 :212）
        if (v.empty()) continue;
        body += "{p " + std::to_string(r.elementId) + "}";
        body += r.param.instance + "." + r.param.identifier + " := " + v + ";";
        body += "\n";
    }
    return body;
}

// ---- 参数表列 / 校验 / 准备值提升（对话框与判据共用的那一份口径）----
const std::vector<std::string>& CfcParamColumns() {
    // 对侧 [CE]ParameterModel.cs:41-48 的八列，中间插一列**只读**的准备值：
    // 准备值在对话框里要看得见，才谈得上"接受准备值"这个动作。
    static const std::vector<std::string> cols = {
        "name", "type", "value", "prepared", "initial", "min", "max", "unit", "description"};
    return cols;
}

int CfcParamColumnIndex(const std::string& key) {
    const std::vector<std::string>& cols = CfcParamColumns();
    for (size_t i = 0; i < cols.size(); ++i)
        if (cols[i] == key) return static_cast<int>(i);
    return -1;
}

std::string CfcParamValidate(const CfcParameter& p) {
    auto validIdent = [](const std::string& s) {
        if (s.empty()) return false;
        unsigned char c0 = static_cast<unsigned char>(s[0]);
        if (!(std::isalpha(c0) || s[0] == '_')) return false;
        for (unsigned char c : s)
            if (!(std::isalnum(c) || c == '_')) return false;
        return true;
    };
    if (p.identifier.empty()) return std::string();   // 空名行由对话框丢弃，不算错
    if (!validIdent(p.identifier))
        return "形参名 \"" + p.identifier + "\" 不是合法标识符（字母或下划线开头，"
                                           "只能含字母/数字/下划线）";
    // 留空 = 这条不发射（[CO]CFCParameterInitializationMethodObject.cs:212），合法。
    if (p.value.empty()) return std::string();
    auto asNum = [](const std::string& s, double& out) {
        std::string t;
        for (char c : s) if (c != ' ' && c != '\t' && c != '_') t += c;   // IEC 允许 1#1010_1010
        if (t.empty()) return false;
        const size_t i = (t[0] == '-') ? 1u : 0u;
        const size_t h = t.find('#');
        if (h != std::string::npos) {
            // 只有 `<底数>#<数字串>` 这一种写法算数值（16#FF / 2#1010）。
            // 别的带 # 的东西（T#5s、DATE#2026-10-15）是时间/日期字面量，
            // 拿它跟"最小/最大值"比大小在语义上就不成立 —— 必须读不成数值，
            // 才能走到"给了界就必须是数值"那条点名。
            if (h <= i || h + 1 >= t.size()) return false;
            for (size_t k = i; k < h; ++k)
                if (!std::isdigit(static_cast<unsigned char>(t[k]))) return false;
            const int base = std::atoi(t.substr(i, h - i).c_str());
            if (base < 2 || base > 36) return false;
            const std::string digits = t.substr(h + 1);
            for (char c : digits)
                if (!std::isalnum(static_cast<unsigned char>(c))) return false;
            char* end = nullptr;
            out = static_cast<double>(std::strtol(digits.c_str(), &end, base));
            return end != nullptr && *end == '\0';
        }
        char* end = nullptr;
        out = std::strtod(t.c_str(), &end);
        return end != nullptr && *end == '\0';
    };
    const bool hasMin = !p.min.empty(), hasMax = !p.max.empty();
    if (!hasMin && !hasMax) return std::string();
    double v = 0.0, lo = 0.0, hi = 0.0;
    if (!asNum(p.value, v))
        return "形参 \"" + p.identifier + "\" 给了最小/最大值，值就必须是数值，"
                                         "现在 \"" + p.value + "\" 读不成数值";
    if (hasMin) {
        if (!asNum(p.min, lo)) return "形参 \"" + p.identifier + "\" 的最小值 \"" + p.min + "\" 不是数值";
        if (v < lo) return "形参 \"" + p.identifier + "\" 的值 " + p.value + " 小于最小值 " + p.min;
    }
    if (hasMax) {
        if (!asNum(p.max, hi)) return "形参 \"" + p.identifier + "\" 的最大值 \"" + p.max + "\" 不是数值";
        if (v > hi) return "形参 \"" + p.identifier + "\" 的值 " + p.value + " 大于最大值 " + p.max;
    }
    return std::string();
}

size_t CfcAcceptPreparedParameters(CfcElement& e) {
    // 对侧 IncurPreparedParametersAction 的做法：按标识符找到 parameters 里 Origin==0 的
    // 那条，把准备值的 Value 写过去；找不到就补一条。准备值表随后清空（接受了就不该
    // 再挂着，否则下次打开还显示"有待接受的准备值"）。
    // 标识符比较大小写不敏感（IEC 标识符不敏感；对侧用 InvariantCultureIgnoreCase）。
    auto ieq = [](const std::string& a, const std::string& b) {
        if (a.size() != b.size()) return false;
        for (size_t i = 0; i < a.size(); ++i)
            if (std::tolower(static_cast<unsigned char>(a[i])) !=
                std::tolower(static_cast<unsigned char>(b[i]))) return false;
        return true;
    };
    size_t moved = 0;
    for (const CfcParameter& pp : e.preparedParameters) {
        if (pp.identifier.empty()) continue;
        bool hit = false;
        for (CfcParameter& p : e.parameters) {
            if (p.origin != 0) continue;
            if (!ieq(p.identifier, pp.identifier)) continue;
            p.value = pp.value;
            hit = true;
            break;
        }
        if (!hit) {
            CfcParameter np = pp;
            np.origin = 0;
            np.id = -1;   // 新行不继承准备值那条的 id（同图里两个 id 相同会指错引用）；
                          // 落盘/读回时由 CfcFromJson 的发号补上，与画布新增行同一条路
            e.parameters.push_back(std::move(np));
        }
        ++moved;
    }
    e.preparedParameters.clear();
    return moved;
}

// ---- 双向合并 diff 与影子图元 ----
namespace {
std::string NormWs(const std::string& s, bool fold) {
    if (!fold) return s;
    std::string r;
    bool pendingSpace = false;
    for (unsigned char c : s) {
        if (std::isspace(c)) { pendingSpace = !r.empty(); continue; }
        if (pendingSpace) { r.push_back(' '); pendingSpace = false; }
        r.push_back(static_cast<char>(c));
    }
    return r;
}
} // namespace

std::string CfcElementSignature(const CfcElement& e, bool ignoreWhitespace,
                                bool ignoreComments) {
    (void)ignoreComments;   // 注释元件的取舍在 CfcDiff 一层做，签名本身照常拼
    const auto N = [ignoreWhitespace](const std::string& s) { return NormWs(s, ignoreWhitespace); };
    std::string sig = cfc::KindName(e.kind);
    sig += "|" + N(e.name());
    sig += "|" + N(e.instance());
    sig += "|k" + std::to_string(e.kindOfCall);
    if (e.enEno) sig += "|en";
    if (e.containsExtensibleInputs) sig += "|ext";
    if (!e.typeName.empty()) sig += "|t" + N(e.typeName);
    if (e.executionOrder >= 0) sig += "|eo" + std::to_string(e.executionOrder);
    if (e.pageId > 0) sig += "|pg" + std::to_string(e.pageId);
    if (e.kind == cfc::Page) {
        sig += "|sz" + std::to_string(static_cast<long>(std::lround(e.w))) + "x" +
               std::to_string(static_cast<long>(std::lround(e.h)));
    }
    for (size_t i = 0; i < e.inputs.size(); ++i) {
        sig += "|i" + N(e.inputText(i));
        if (e.inputs[i].negated) sig += "!";
        if (e.inputs[i].setReset != cfc::SrrAssign) sig += "s" + std::to_string(e.inputs[i].setReset);
        if (e.inputs[i].inOut) sig += "~";
    }
    for (size_t j = 0; j < e.outputs.size(); ++j) {
        sig += "|o" + N(e.outputText(j));
        if (e.outputs[j].negated) sig += "!";
    }
    // 参数（含准备参数）：形参名 + 值 + 类型
    for (const auto& p : e.parameters)
        sig += "|P" + N(p.identifier) + "=" + N(p.value) + ":" + N(p.type);
    for (const auto& p : e.preparedParameters)
        sig += "|Q" + N(p.identifier) + "=" + N(p.value) + ":" + N(p.type);
    return sig;
}

CfcDiffResult CfcDiff(const CfcGraph& left, const CfcGraph& right, bool ignoreWhitespace,
                      bool ignoreComments) {
    CfcDiffResult res;
    std::map<long, const CfcElement*> lmap, rmap;
    for (const auto& e : left.items) lmap[e.id] = &e;
    for (const auto& e : right.items) rmap[e.id] = &e;
    const auto skip = [ignoreComments](const CfcElement& e) {
        return ignoreComments && e.kind == cfc::Comment;
    };

    // 元件：以 id 为身份键
    for (const auto& e : right.items) {
        if (skip(e)) continue;
        const auto it = lmap.find(e.id);
        if (it == lmap.end()) {
            res.entries.push_back({false, CfcDiffState::Added, e.id, -1, -1});
            ++res.additions;
        } else if (CfcElementSignature(*it->second, ignoreWhitespace, ignoreComments) !=
                   CfcElementSignature(e, ignoreWhitespace, ignoreComments)) {
            res.entries.push_back({false, CfcDiffState::Changed, e.id, -1, -1});
            ++res.changes;
        } else if (EmitsStatement(e) &&
                   CfcExecutionOrdinal(left, e.id) != CfcExecutionOrdinal(right, e.id)) {
            // 仅执行序变化（软差异，对侧 CFCItemComparer.cs:406-417）
            res.entries.push_back({false, CfcDiffState::OrderChanged, e.id, -1, -1});
            ++res.orderChanges;
        }
    }
    for (const auto& e : left.items) {
        if (skip(e)) continue;
        if (rmap.find(e.id) == rmap.end()) {
            res.entries.push_back({false, CfcDiffState::Removed, e.id, -1, -1});
            ++res.deletions;
        }
    }

    // 连线：以 (源引脚 id, 目标引脚 id) 对为键（引脚 id 是稳定的身份）
    const auto keyOf = [](const CfcConnection& c) {
        return std::make_pair(c.sourcePinId, c.destPinId);
    };
    std::map<std::pair<long, long>, const CfcConnection*> lc, rc;
    for (const auto& c : left.connections) lc[keyOf(c)] = &c;
    for (const auto& c : right.connections) rc[keyOf(c)] = &c;
    for (const auto& c : right.connections) {
        if (lc.find(keyOf(c)) == lc.end()) {
            res.entries.push_back({true, CfcDiffState::Added, c.id, c.sourcePinId, c.destPinId});
            ++res.additions;
        }
    }
    for (const auto& c : left.connections) {
        if (rc.find(keyOf(c)) == rc.end()) {
            res.entries.push_back({true, CfcDiffState::Removed, c.id, c.sourcePinId, c.destPinId});
            ++res.deletions;
        }
    }
    return res;
}

std::vector<CfcShadow> CfcShadowItems(const CfcGraph& base, const CfcGraph& other) {
    std::map<long, bool> have;
    for (const auto& e : base.items) have[e.id] = true;
    std::vector<CfcShadow> out;
    for (const auto& e : other.items) {
        if (have.find(e.id) != have.end()) continue;
        CfcShadow s;
        s.elementId = e.id;
        s.state = CfcDiffState::Added;   // 只在 other 有 → 在 base 上画成"待补"的幽灵
        s.x = e.x; s.y = e.y; s.w = e.w; s.h = e.h;
        s.label = e.name().empty() ? std::string(cfc::KindName(e.kind)) : e.name();
        out.push_back(std::move(s));
    }
    return out;
}

// ---- 绕径路由（纯几何） ----
namespace {
constexpr double kRouteClear = 6.0;   // 与元件包围盒的净空

bool RouteCrossV(const CfcRect& r, double cx, double y0, double y1) {
    if (cx < r.x - 1e-9 || cx > r.x + r.w + 1e-9) return false;
    const double a = std::min(y0, y1), b = std::max(y0, y1);
    return !(b < r.y - 1e-9 || a > r.y + r.h + 1e-9);
}
bool RouteCrossH(const CfcRect& r, double cy, double x0, double x1) {
    if (cy < r.y - 1e-9 || cy > r.y + r.h + 1e-9) return false;
    const double a = std::min(x0, x1), b = std::max(x0, x1);
    return !(b < r.x - 1e-9 || a > r.x + r.w + 1e-9);
}

// 障碍按 clearance 膨胀后的矩形（路径点落在膨胀矩形**边界上**算干净 —— 净空正好用完）
CfcRect RouteGrown(const CfcRect& r, double c) {
    return CfcRect{r.x - c, r.y - c, r.w + 2 * c, r.h + 2 * c};
}

// 水平段 {y=cy, x∈[x0,x1]} 撞上膨胀障碍、且交叠**没有被豁免区间并集盖住**才算撞。
// 豁免按 union 减而不是"单个区间内含"：同行引脚时 rowA==rowB，两条短桩都压在
// 同一行上，各查一个区间会把出口短桩用入口区间（上下限反了 = 空区间 = 无豁免）
// 判成撞墙 —— 实测所有同行画布连线因此白走波面，远了还误报绕行失败。
bool RouteHitsHEx(const CfcRect& g, double cy, double x0, double x1,
                  const std::vector<std::pair<double, double>>& exempt) {
    if (cy <= g.y + 1e-9 || cy >= g.y + g.h - 1e-9) return false;
    const double a = std::max(std::min(x0, x1), g.x);
    const double b = std::min(std::max(x0, x1), g.x + g.w);
    if (b <= a + 1e-9) return false;                      // 与矩形无交叠
    std::vector<std::pair<double, double>> parts = {{a, b}};
    for (const auto& e : exempt) {
        if (e.first > e.second) continue;                 // 空区间：这一行没有该短桩
        std::vector<std::pair<double, double>> next;
        for (const auto& p : parts) {
            if (e.second <= p.first + 1e-9 || e.first >= p.second - 1e-9) { next.push_back(p); continue; }
            if (e.first > p.first + 1e-9) next.push_back({p.first, e.first});
            if (e.second < p.second - 1e-9) next.push_back({e.second, p.second});
        }
        parts.swap(next);
    }
    return !parts.empty();                                // 还有盖不住的部分 = 撞
}
bool RouteHitsV(const CfcRect& g, double cx, double y0, double y1, double cA, double cB) {
    if (cx <= g.x + 1e-9 || cx >= g.x + g.w - 1e-9) return false;
    const double p = std::max(std::min(y0, y1), g.y), q = std::min(std::max(y0, y1), g.y + g.h);
    if (q <= p + 1e-9) return false;                      // 与矩形无交叠
    if (cA <= cB && std::min(q, cB) >= std::max(p, cA) - 1e-9) return false;   // 交叠全在豁免区
    return true;
}

// 在 [lo,hi] 里挑一条穿越障碍最少、离 prefer 最近的通道坐标。
double PickChannel(double lo, double hi, double prefer, const std::vector<CfcRect>& obs,
                   bool vertical, double a0, double a1) {
    if (hi < lo) std::swap(lo, hi);
    std::vector<double> cands;
    cands.push_back(prefer);
    for (const auto& r : obs) {
        if (vertical) { cands.push_back(r.x - kRouteClear); cands.push_back(r.x + r.w + kRouteClear); }
        else          { cands.push_back(r.y - kRouteClear); cands.push_back(r.y + r.h + kRouteClear); }
    }
    double best = prefer;
    int bestCost = INT_MAX;
    double bestDist = 1e18;
    for (double c : cands) {
        if (c < lo - 1e-6 || c > hi + 1e-6) continue;
        int cost = 0;
        for (const auto& r : obs)
            if (vertical ? RouteCrossV(r, c, a0, a1) : RouteCrossH(r, c, a0, a1)) ++cost;
        const double dist = std::abs(c - prefer);
        if (cost < bestCost || (cost == bestCost && dist < bestDist)) {
            bestCost = cost; best = c; bestDist = dist;
        }
    }
    return best;
}

void RoutePush(std::vector<CfcPoint>* pts, double x, double y) {
    CfcPoint p;
    p.x = static_cast<int>(std::lround(x));
    p.y = static_cast<int>(std::lround(y));
    if (!pts->empty()) {
        const CfcPoint& b = pts->back();
        if (b.x == p.x && b.y == p.y) return;   // 去重合点
    }
    pts->push_back(p);
}

// 对侧惯用形状的候选（通道选择版）：正向 H-V-H（竖段通道取"中点+各障碍边±净空"里
// 穿越最少的），反向绕上/下一条自由水平通道。**只负责长得像**，干净与否由
// RouteCandidateClean 判定。
std::vector<CfcPoint> RouteCandidate(double ax, double ay, double bx, double by,
                                     const std::vector<CfcRect>& obstacles,
                                     double exitDx, double entryDx) {
    std::vector<CfcPoint> pts;
    RoutePush(&pts, ax, ay);
    const double px = ax + exitDx, py = ay;    // 出口短桩端点
    const double qx = bx - entryDx, qy = by;   // 入口短桩端点
    RoutePush(&pts, px, py);
    if (qx >= px) {
        // 正向：H-V-H，竖段通道在 [px,qx] 里选（穿越障碍最少的那条）
        const double mid = PickChannel(px, qx, (px + qx) / 2.0, obstacles, true, py, qy);
        RoutePush(&pts, mid, py);
        RoutePush(&pts, mid, qy);
    } else {
        // 反向：出到 px 后沿上/下一条自由水平通道折回，再进 qx（取穿越更少的一侧）
        const double above = std::min(py, qy) - 20.0;
        const double below = std::max(py, qy) + 20.0;
        auto costAt = [&](double cy) {
            int c = 0;
            for (const auto& r : obstacles) if (RouteCrossH(r, cy, qx, px)) ++c;
            return c;
        };
        const double chan = costAt(above) <= costAt(below) ? above : below;
        RoutePush(&pts, px, chan);
        RoutePush(&pts, qx, chan);
    }
    RoutePush(&pts, qx, qy);
    RoutePush(&pts, bx, by);
    return pts;
}

// 候选折线整条做净空校验。stubA/stubB 是两条水平短桩的 x 区间（源行/目标行上的
// 那几段豁免）—— 调用方把两端宿主块也当障碍传进来时，自己的短桩必须能从块体里
// 出来，否则每条线都会被判脏而永远走不上快速路。
bool RouteCandidateClean(const std::vector<CfcPoint>& pts,
                         const std::vector<CfcRect>& obstacles, double clear,
                         double ax, double ay, double bx, double by,
                         double exitDx, double entryDx) {
    std::vector<CfcRect> grown;
    grown.reserve(obstacles.size());
    for (const auto& r : obstacles) grown.push_back(RouteGrown(r, clear));
    const double stubAx = std::min(ax, ax + exitDx), stubBx = std::max(ax, ax + exitDx);
    const double entAx = std::min(bx, bx - entryDx), entBx = std::max(bx, bx - entryDx);
    const long rowA = std::lround(ay), rowB = std::lround(by);
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const CfcPoint& p = pts[i];
        const CfcPoint& q = pts[i + 1];
        if (p.y != q.y) {
            // 竖直段：无豁免
            for (const auto& g : grown)
                if (RouteHitsV(g, p.x, p.y, q.y, 1.0, 0.0)) return false;
            continue;
        }
        // 水平段：豁免区间取**并集**（源行/目标行各自的短桩；同行引脚时两条都算）
        std::vector<std::pair<double, double>> exempt;
        if (p.y == rowA) exempt.push_back({stubAx, stubBx});
        if (p.y == rowB) exempt.push_back({entAx, entBx});
        for (const auto& g : grown)
            if (RouteHitsHEx(g, p.y, p.x, q.x, exempt)) return false;
    }
    return true;
}

// ---- Lee 波面（A*：折角代价 + 中点偏好）----
// 栅格步长 1（与对侧 SparsePointArray 一致：点是整数像素），4 邻域。
// 代价 = bendCost × 折角数 + 步数 + 极小中点偏好；h = 曼哈顿距离（可采纳）。
// 方向：0=+x 1=-x 2=+y 3=-y；起始不允许 -x（不许回折压住源引脚那一列），
// 到达目标不允许 -x（入口短桩就是 +x）。
// 稀疏态表 —— 对侧 [CE]SparsePointArray.cs:10-36 的等价物（对侧是 (x<<16)|y 键的
// 字典；这里按 32×32 的块按需分配）。语义与密集 vector 逐字一致：没分配的块读出来
// 就是"未访问"（cost -1 / 无父 / 未阻挡）。差别只在内存形状 —— 密集版是"搜索框多大
// 就吃多少"（1.2M 格 ≈ 16MB/条，画布每条线重建都要走一遍，纯浪费），稀疏版只给
// **真正碰过的格**付内存。读写都是 O(1) 常数寻址，不引入哈希、不改搜索顺序，
// 所以输出字节与密集版完全一致（旧判据继续守）。
struct RouteSparse {
    static constexpr int kBlock = 32;                  // 块边长（格）；每块 1024 格
    static constexpr int kDir = 4;                     // 4 个方向态
    static constexpr int kParentOff = kBlock * kBlock * kDir;   // cost[4] 后紧跟 parent[4]
    int gw = 0, gh = 0, nbx = 0, nby = 0;
    int maxBlocks = 4096;      // 态块硬顶：4096×32KB = 128MB（实际远到不了，见出堆预算）
    int allocated = 0;         // 已分配的态块数
    std::vector<std::vector<int>> stateBlocks;         // 空 = 未分配；size = kBlock²×8
    std::vector<std::vector<uint8_t>> maskBlocks;      // 障碍位图（0 = 可走），空 = 全可走

    void Init(int w, int h, int cap) {
        gw = w; gh = h;
        nbx = (w + kBlock - 1) / kBlock;
        nby = (h + kBlock - 1) / kBlock;
        maxBlocks = cap;
        stateBlocks.assign(static_cast<size_t>(nbx) * nby, {});
        maskBlocks.assign(static_cast<size_t>(nbx) * nby, {});
    }
    static int CellBase(int x, int y) { return (y % kBlock) * kBlock + (x % kBlock); }
    static size_t BlockOf(int x, int y, int nbx) {
        return static_cast<size_t>(y / kBlock) * static_cast<size_t>(nbx) + x / kBlock;
    }

    std::vector<int>* StateBlock(int x, int y) {
        auto& b = stateBlocks[BlockOf(x, y, nbx)];
        if (b.empty()) {
            if (allocated >= maxBlocks) return nullptr;             // 预算打满：调用方放弃
            b.assign(static_cast<size_t>(kBlock * kBlock * 2 * kDir), -1);
            ++allocated;
        }
        return &b;
    }
    std::vector<uint8_t>* MaskBlock(int x, int y) {
        auto& b = maskBlocks[BlockOf(x, y, nbx)];
        if (b.empty()) b.assign(static_cast<size_t>(kBlock * kBlock), 0);
        return &b;
    }
    bool SetCost(int x, int y, int dir, int v) {
        std::vector<int>* b = StateBlock(x, y);
        if (b == nullptr) return false;
        (*b)[static_cast<size_t>(CellBase(x, y) * kDir + dir)] = v;
        return true;
    }
    void SetParent(int x, int y, int dir, int v) {
        std::vector<int>* b = StateBlock(x, y);                     // 与同格的 SetCost 同块，必已分配
        if (b == nullptr) return;
        (*b)[static_cast<size_t>(CellBase(x, y) * kDir + dir + kParentOff)] = v;
    }
    int CostPeek(int x, int y, int dir) const {
        const auto& b = stateBlocks[BlockOf(x, y, nbx)];
        if (b.empty()) return -1;
        return b[static_cast<size_t>(CellBase(x, y) * kDir + dir)];
    }
    int ParentPeek(int x, int y, int dir) const {
        const auto& b = stateBlocks[BlockOf(x, y, nbx)];
        if (b.empty()) return -1;
        return b[static_cast<size_t>(CellBase(x, y) * kDir + dir + kParentOff)];
    }
    bool Blocked(int x, int y) const {
        const auto& b = maskBlocks[BlockOf(x, y, nbx)];
        return !b.empty() && b[static_cast<size_t>(CellBase(x, y))] != 0;
    }
    void SetBlocked(int x, int y) { (*MaskBlock(x, y))[static_cast<size_t>(CellBase(x, y))] = 1; }
    void ClearBlocked(int x, int y) {
        auto& b = maskBlocks[BlockOf(x, y, nbx)];
        if (!b.empty()) b[static_cast<size_t>(CellBase(x, y))] = 0;   // 空块 = 本来就没障碍
    }
};

} // namespace

std::vector<CfcPoint> CfcRouteWavefront(double ax, double ay, double bx, double by,
                                        const std::vector<CfcRect>& obstacles,
                                        const CfcRouteOptions& opt, CfcRouteFail* why) {
    // 起点/终点 = 两条水平短桩的内端点（短桩本身在折线首尾补齐）
    const double exX = ax + opt.exitDx, exY = ay;      // 出口短桩内端点
    const double enX = bx - opt.entryDx, enY = by;     // 入口短桩内端点
    const int gx0 = static_cast<int>(std::lround(exX));
    const int gy0 = static_cast<int>(std::lround(exY));
    const int gx1 = static_cast<int>(std::lround(enX));
    const int gy1 = static_cast<int>(std::lround(enY));
    if (gx0 == gx1 && gy0 == gy1) return {};     // 两桩重合：没有可路由的中段

    // 早退：任何路径至少要走曼哈顿距离那么远（每步只挪 1 格），超上限就没有。
    // 这一句同时把"两端离得老远"的情况挡在栅格分配之前。
    const long long reach = std::abs(static_cast<long long>(gx1) - gx0) +
                            std::abs(static_cast<long long>(gy1) - gy0);
    if (reach > static_cast<long long>(opt.maxSteps)) {
        if (why != nullptr) *why = CfcRouteFail::StepBudget;
        return {};
    }

    // 搜索框分两步定，**不是**"所有障碍的包围盒"—— 那会被画面另一头的元件撑到上百万格，
    // 而波面根本走不到那儿去：
    //   ① region = 两根引脚圈出的范围 ⊕ (slack+clearance)；
    //   ② 只把**膨胀后与 region 有交**的障碍算进来（其余的自然到不了）；
    //   ③ box = (引脚 ∪ 入选障碍) 的包围盒 ⊕ pad，再按起点的 maxSteps 可达窗口裁一次。
    const double pad = opt.slack + opt.clearance;
    double minX = std::min(ax, bx), maxX = std::max(ax, bx);
    double minY = std::min(ay, by), maxY = std::max(ay, by);
    double rMinX = minX - pad, rMaxX = maxX + pad;
    double rMinY = minY - pad, rMaxY = maxY + pad;
    for (const auto& r : obstacles) {
        const CfcRect g = RouteGrown(r, opt.clearance);
        if (g.x + g.w < rMinX - 1e-9 || g.x > rMaxX + 1e-9 ||
            g.y + g.h < rMinY - 1e-9 || g.y > rMaxY + 1e-9) continue;   // 与 region 无交 → 到不了
        minX = std::min(minX, g.x); maxX = std::max(maxX, g.x + g.w);
        minY = std::min(minY, g.y); maxY = std::max(maxY, g.y + g.h);
    }
    const long long win = static_cast<long long>(opt.maxSteps);
    minX = std::max(minX, static_cast<double>(gx0) - static_cast<double>(win));
    maxX = std::min(maxX, static_cast<double>(gx0) + static_cast<double>(win));
    minY = std::max(minY, static_cast<double>(gy0) - static_cast<double>(win));
    maxY = std::min(maxY, static_cast<double>(gy0) + static_cast<double>(win));
    const int ox = static_cast<int>(std::floor(minX - pad));
    const int oy = static_cast<int>(std::floor(minY - pad));
    const int gw = static_cast<int>(std::ceil(maxX + pad)) - ox + 1;
    const int gh = static_cast<int>(std::ceil(maxY + pad)) - oy + 1;
    const long long cells = static_cast<long long>(gw) * static_cast<long long>(gh);
    // cells 上限现在**只是堆打包的约束**（state = cell×4+dir 占 23 位，cells 必须 < 2^21），
    // 不再是内存约束 —— 内存交给 RouteSparse 的块预算（见下）。密集版时代的 120 万格
    // 帽是"每格 8 int 常驻"逼出来的，稀疏后搜索框可以更大而内存只跟碰过的格走。
    const long long kMaxCells = 2097152;
    if (gw <= 0 || gh <= 0 || cells > kMaxCells) {
        if (why != nullptr) *why = CfcRouteFail::BoxTooLarge;
        return {};
    }

    RouteSparse sp;
    // 4096 块 = 128MB 硬顶。真实用量远低于此：出堆预算 maxPops 内最多碰
    // maxPops×4+3 个态 ≈ 24 万格 ≈ 235 块；障碍块按"膨胀矩形与搜索框的交"算，
    // region 相关性过滤已经把远处元件挡在外面。
    sp.Init(gw, gh, 4096);
    auto markRect = [&](const CfcRect& g) {
        const int x0 = std::max(0, static_cast<int>(std::floor(g.x)) - ox);
        const int x1 = std::min(gw - 1, static_cast<int>(std::ceil(g.x + g.w)) - ox);
        const int y0 = std::max(0, static_cast<int>(std::floor(g.y)) - oy);
        const int y1 = std::min(gh - 1, static_cast<int>(std::ceil(g.y + g.h)) - oy);
        for (int y = y0; y <= y1; ++y) {
            for (int x = x0; x <= x1; ++x) {
                // 只挡严格内部：膨胀矩形边界上的点算"净空正好用完"，可走
                if (x + ox > g.x + 1e-9 && x + ox < g.x + g.w - 1e-9 &&
                    y + oy > g.y + 1e-9 && y + oy < g.y + g.h - 1e-9)
                    sp.SetBlocked(x, y);
            }
        }
    };
    for (const auto& r : obstacles) markRect(RouteGrown(r, opt.clearance));

    // 豁免：两条短桩所在的 x 区间（自己的块体必须能出来）。只开短桩那么宽，
    // 不整行开 —— 整行开等于在别的元件上钻一条隧道。
    auto carveStub = [&](int gy, double xa, double xb) {
        if (gy < 0 || gy >= gh) return;
        const int a = std::max(0, static_cast<int>(std::lround(std::min(xa, xb))) - ox);
        const int b = std::min(gw - 1, static_cast<int>(std::lround(std::max(xa, xb))) - ox);
        for (int x = a; x <= b; ++x) sp.ClearBlocked(x, gy);
    };
    carveStub(gy0 - oy, ax, ax + opt.exitDx);
    carveStub(gy1 - oy, bx - opt.entryDx, bx);

    const int sx = gx0 - ox, sy = gy0 - oy;
    const int tx = gx1 - ox, ty = gy1 - oy;
    if (sx < 0 || sy < 0 || sx >= gw || sy >= gh ||
        tx < 0 || ty < 0 || tx >= gw || ty >= gh) return {};
    if (sp.Blocked(sx, sy) || sp.Blocked(tx, ty)) {
        if (why != nullptr) *why = CfcRouteFail::Blocked;
        return {};
    }

    // ---- A* 主循环 ----
    // 代价是**整数**：`折角数 × kBend + 步数`。h 用曼哈顿距离（可采纳：每步至少花 1，
    // 折角只加钱）。堆里只塞一个 uint64：
    //     [f:20][seq:21][state:23]
    // 升序出堆 = f 升序、同 f 按发现顺序（seq）→ **确定性**；state 从低 23 位直接解出，
    // 不用再拖一个 tuple<double,...>（实测元组堆在最坏情况下 1.2 s/条，打包后快一个量级）。
    // 两个上限：① 代价 ≤ maxSteps×(1+kBend) —— 这是"步数 ≤ maxSteps"的超集
    // （步数 + 折角折算 ≤ 步数×(1+kBend)），所以**绝不会把对侧会接受的路径挡掉**；
    // ② 出堆次数 ≤ maxPops —— 对侧靠 nMaxDistance + maxBroadcastTime 兜底，这里用出堆数，
    // 超了就放弃（由 CfcRouteOrthogonal 回退候选）—— 宁可折线丑，不可卡住 UI。
    const int kBend = std::max(1, static_cast<int>(std::lround(opt.bendCost)));
    const int costCap = static_cast<int>(opt.maxSteps) * (1 + kBend);
    using Key = unsigned long long;
    std::priority_queue<Key, std::vector<Key>, std::greater<Key>> heap;
    long long seq = 0;
    long long pops = 0;
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};
    auto stateOf = [&](int x, int y, int dir) { return ((y * gw) + x) * 4 + dir; };
    auto pack = [](int f, long long sq, int state) {
        return (static_cast<Key>(static_cast<unsigned>(f)) << 44) |
               (static_cast<Key>(static_cast<unsigned long long>(sq)) << 23) |
               static_cast<Key>(static_cast<unsigned>(state));
    };

    for (int dir = 0; dir < 4; ++dir) {
        if (dir == 1) continue;                       // 起始不许 -x：不回折压住源引脚那一列
        const int s = stateOf(sx, sy, dir);
        if (!sp.SetCost(sx, sy, dir, 0)) {   // 块预算打满：放弃（调用方回退候选）
            if (why != nullptr) *why = CfcRouteFail::BoxTooLarge;
            return {};
        }
        // 注意 f = g + h：起始态也要带上自己的 h，否则出堆时 g = f - h 算出来是负的，
        // 会被"过期堆项"判掉 —— 整个搜索第一步就死光（本批实测踩到）。
        const int h0 = std::abs(sx - tx) + std::abs(sy - ty);
        heap.push(pack(h0, seq++, s));
    }
    int goalState = -1;
    while (!heap.empty()) {
        const Key k = heap.top();
        heap.pop();
        if (++pops > static_cast<long long>(opt.maxPops)) {           // 工作量上限
            if (why != nullptr) *why = CfcRouteFail::PopBudget;
            return {};
        }
        const int cur = static_cast<int>(k & 0x7FFFFF);
        const int cell = cur / 4;
        const int cx = cell % gw, cy = cell / gw, dir = cur % 4;
        const int g = static_cast<int>(k >> 44) - (std::abs(cx - tx) + std::abs(cy - ty));
        if (sp.CostPeek(cx, cy, dir) != g) continue;                    // 过期堆项
        if (cx == tx && cy == ty && dir != 1) { goalState = cur; break; }
        for (int nd = 0; nd < 4; ++nd) {
            const int nx = cx + dx[nd], ny = cy + dy[nd];
            if (nx < 0 || ny < 0 || nx >= gw || ny >= gh) continue;
            if (sp.Blocked(nx, ny)) continue;
            const int ng = g + 1 + ((nd != dir) ? kBend : 0);
            if (ng > costCap) continue;
            const int ns = stateOf(nx, ny, nd);
            const int old = sp.CostPeek(nx, ny, nd);
            if (old >= 0 && old <= ng) continue;
            if (!sp.SetCost(nx, ny, nd, ng)) {                          // 块预算打满：放弃
                if (why != nullptr) *why = CfcRouteFail::BoxTooLarge;
                return {};
            }
            sp.SetParent(nx, ny, nd, cur);
            heap.push(pack(ng + std::abs(nx - tx) + std::abs(ny - ty), seq++, ns));
        }
    }
    if (goalState < 0) {
        if (why != nullptr) *why = CfcRouteFail::StepBudget;   // 预算内搜遍仍无路
        return {};
    }

    // 回溯（parent == -1 即某个起始态），再把同一直线上的中间点合掉
    std::vector<CfcPoint> cellsSeq;
    for (int s = goalState; s >= 0; ) {
        const int cell = s / 4;
        const int cx = cell % gw, cy = cell / gw, dir = s % 4;
        CfcPoint p;
        p.x = cx + ox;
        p.y = cy + oy;
        cellsSeq.push_back(p);
        s = sp.ParentPeek(cx, cy, dir);
    }
    std::reverse(cellsSeq.begin(), cellsSeq.end());
    std::vector<CfcPoint> merged;
    for (size_t i = 0; i < cellsSeq.size(); ++i) {
        const bool interior = (i > 0 && i + 1 < cellsSeq.size());
        if (interior) {
            const CfcPoint& a = cellsSeq[i - 1];
            const CfcPoint& b = cellsSeq[i];
            const CfcPoint& c = cellsSeq[i + 1];
            const int d1 = (a.x == b.x) ? ((b.y > a.y) ? 2 : 3) : ((b.x > a.x) ? 0 : 1);
            const int d2 = (b.x == c.x) ? ((c.y > b.y) ? 2 : 3) : ((c.x > b.x) ? 0 : 1);
            if (d1 == d2) continue;                  // 直行：这个点不改变方向
        }
        merged.push_back(cellsSeq[i]);
    }

    // 首尾补精确引脚点与短桩
    std::vector<CfcPoint> out;
    RoutePush(&out, ax, ay);
    RoutePush(&out, exX, exY);
    for (const auto& p : merged) RoutePush(&out, p.x, p.y);
    RoutePush(&out, enX, enY);
    RoutePush(&out, bx, by);
    return out;
}

std::vector<CfcPoint> CfcRouteOrthogonal(double ax, double ay, double bx, double by,
                                         const std::vector<CfcRect>& obstacles,
                                         double exitDx, double entryDx,
                                         CfcRouteReport* report) {
    CfcRouteReport rep;                                    // 失败信息照实报，不改几何
    const std::vector<CfcPoint> cand = RouteCandidate(ax, ay, bx, by, obstacles, exitDx, entryDx);
    if (RouteCandidateClean(cand, obstacles, kRouteClear, ax, ay, bx, by, exitDx, entryDx)) {
        if (report != nullptr) *report = rep;              // 干净：fellBack=false
        return cand;                                       // 快速路：与通道选择版一致
    }
    CfcRouteOptions opt;
    opt.exitDx = exitDx;
    opt.entryDx = entryDx;
    rep.fellBack = true;
    const std::vector<CfcPoint> wave = CfcRouteWavefront(ax, ay, bx, by, obstacles, opt, &rep.why);
    if (wave.size() >= 2) {
        rep.fellBack = false;                              // 波面接上了：这条路是干净的
    }                                                      // 否则 rep.why 保留波面的失败原因
    if (report != nullptr) *report = rep;
    return wave.size() >= 2 ? wave : cand;                 // 波面没路：至少给条确定的折线
}

// ---- 共享起点整组路由（对侧 RouteAllConnections / PerformJoint 的最小等价物）----
namespace {

constexpr double kGroupBranchEntryDx = 12.0;   // 与 CfcRouteOrthogonal 的入口短桩一致

double GroupSegLen(const CfcPoint& a, const CfcPoint& b) {
    return std::abs(double(a.x) - double(b.x)) + std::abs(double(a.y) - double(b.y));
}

double GroupPathLen(const std::vector<CfcPoint>& p) {
    double s = 0.0;
    for (size_t i = 0; i + 1 < p.size(); ++i) s += GroupSegLen(p[i], p[i + 1]);
    return s;
}

bool GroupSamePoint(const CfcPoint& a, const CfcPoint& b) {
    return a.x == b.x && a.y == b.y;
}

// m 是否落在折线 path 的某一段上（含端点/段内部）。
bool GroupPointOnPath(const std::vector<CfcPoint>& path, const CfcPoint& m,
                      size_t* outSeg = nullptr) {
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        const CfcPoint& a = path[i];
        const CfcPoint& b = path[i + 1];
        if (a.x == b.x) {
            if (m.x == a.x && m.y >= std::min(a.y, b.y) && m.y <= std::max(a.y, b.y)) {
                if (outSeg != nullptr) *outSeg = i;
                return true;
            }
        } else if (a.y == b.y) {
            if (m.y == a.y && m.x >= std::min(a.x, b.x) && m.x <= std::max(a.x, b.x)) {
                if (outSeg != nullptr) *outSeg = i;
                return true;
            }
        }
    }
    return path.size() == 1 && GroupSamePoint(path.front(), m);
}

// 从 path 起点走到 m（m 必须在 path 上），返回含 m 的前缀与长度。
bool GroupPrefixTo(const std::vector<CfcPoint>& path, const CfcPoint& m,
                   std::vector<CfcPoint>* out, double* len) {
    size_t seg = 0;
    if (!GroupPointOnPath(path, m, &seg)) return false;
    out->clear();
    out->push_back(path.front());
    double total = 0.0;
    if (path.size() >= 2) {
        for (size_t i = 0; i <= seg; ++i) {
            const CfcPoint& a = path[i];
            const CfcPoint& b = path[i + 1];
            if (i < seg) {
                total += GroupSegLen(a, b);
                if (!out->empty() && !GroupSamePoint(out->back(), b)) out->push_back(b);
                continue;
            }
            total += GroupSegLen(a, m);
            if (!out->empty() && !GroupSamePoint(out->back(), m)) out->push_back(m);
        }
    }
    if (len != nullptr) *len = total;
    return !out->empty();
}

// 干路上可作为 T 形分叉点的栅格点。**顺序重要**：先试最像 T 的点（水平干路
// 取入口 (dest.x - 12, y)，竖直干路取目的行投影），再退到顶点与粗采样点 ——
// 每个候选都要跑一次分叉路由（可能落到 A*），4px 全扫在大图上会把拖动拖死。
constexpr int kGroupSampleStep = 24;   // 与画布栅格步同量级，只作兜底

void GroupMergeCandidates(const std::vector<CfcPoint>& path, const CfcPoint& dest,
                          std::vector<CfcPoint>* out) {
    std::set<std::pair<int, int>> seen;
    auto add = [&](int x, int y) {
        if (!seen.insert({x, y}).second) return;
        CfcPoint p;
        p.x = x;
        p.y = y;
        out->push_back(p);
    };
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        const CfcPoint& a = path[i];
        const CfcPoint& b = path[i + 1];
        if (a.x == b.x) {
            const int lo = std::min(a.y, b.y), hi = std::max(a.y, b.y);
            add(a.x, std::max(lo, std::min(hi, dest.y)));   // dest 在该段上的投影
            add(a.x, a.y);
            add(a.x, b.y);
            for (int y = lo; y <= hi; y += kGroupSampleStep) add(a.x, y);
        } else if (a.y == b.y) {
            const int lo = std::min(a.x, b.x), hi = std::max(a.x, b.x);
            // 目的引脚从左入口进来：最优并入点常是入口点 (dest.x - 12, y)，
            // 不是目的点 x 本身（否则分叉段还要多折一次 12px 横腿）。
            const int entryX = static_cast<int>(std::lround(dest.x - kGroupBranchEntryDx));
            if (entryX >= lo && entryX <= hi) add(entryX, a.y);
            add(std::max(lo, std::min(hi, dest.x)), a.y);
            add(a.x, a.y);
            add(b.x, b.y);
            for (int x = lo; x <= hi; x += kGroupSampleStep) add(x, a.y);
        } else {
            // 非正交段（理论上不会出现）：只保留两端
            add(a.x, a.y);
            add(b.x, b.y);
        }
    }
    if (!path.empty()) add(path.back().x, path.back().y);
}

// 分叉线除并入点/终点外是否又碰回干路（叠回干路就不是 T 形了）。
bool GroupBranchTouchesTrunk(const std::vector<CfcPoint>& trunk,
                             const std::vector<CfcPoint>& branch,
                             const CfcPoint& merge) {
    for (size_t i = 0; i < branch.size(); ++i) {
        if (GroupSamePoint(branch[i], merge)) continue;
        if (i + 1 == branch.size()) continue;   // 终点引脚正好落在干路上是允许的
        if (GroupPointOnPath(trunk, branch[i])) return true;
    }
    return false;
}

// 分叉段离开并入点的第一段是否与干路在该点的某段共线（共线 = 叠在干路上）。
bool GroupFirstSegCollinear(const std::vector<CfcPoint>& branch,
                            const CfcPoint& merge,
                            const std::vector<CfcPoint>& trunk) {
    size_t k = 0;
    while (k < branch.size() && GroupSamePoint(branch[k], merge)) ++k;
    if (k >= branch.size()) return false;
    const CfcPoint& n = branch[k];   // 离开并入点的第一段的另一端
    const bool bh = (n.y == merge.y && n.x != merge.x);
    const bool bv = (n.x == merge.x && n.y != merge.y);
    if (!bh && !bv) return false;
    for (size_t i = 0; i + 1 < trunk.size(); ++i) {
        const CfcPoint& a = trunk[i];
        const CfcPoint& b = trunk[i + 1];
        const bool on =
            (a.x == b.x && merge.x == a.x && merge.y >= std::min(a.y, b.y) &&
             merge.y <= std::max(a.y, b.y)) ||
            (a.y == b.y && merge.y == a.y && merge.x >= std::min(a.x, b.x) &&
             merge.x <= std::max(a.x, b.x));
        if (!on) continue;
        const bool th = (a.y == b.y);
        if ((bh && th) || (bv && !th)) return true;
    }
    return false;
}

struct GroupAttach {
    std::vector<CfcPoint> points;
    CfcRouteReport report;
    double length = 1e18;
    bool valid = false;
};

} // namespace

std::vector<CfcGroupRouteResult> CfcRouteSharedStart(
    const CfcPoint& start, const std::vector<CfcGroupRouteRequest>& reqs) {
    std::vector<CfcGroupRouteResult> out(reqs.size());
    if (reqs.empty()) return out;

    // 1) 每条先算独立走线；存盘/锁定路径原样固定。
    std::vector<std::vector<CfcPoint>> ind(reqs.size());
    std::vector<CfcRouteReport> indRep(reqs.size());
    std::vector<bool> isFixed(reqs.size(), false);
    for (size_t i = 0; i < reqs.size(); ++i) {
        if (reqs[i].fixed.size() >= 2) {
            ind[i] = reqs[i].fixed;
            isFixed[i] = true;
            continue;
        }
        ind[i] = CfcRouteOrthogonal(start.x, start.y, reqs[i].dest.x, reqs[i].dest.y,
                                    reqs[i].obstacles, 12.0, 12.0, &indRep[i]);
    }

    // 2) 存盘路径先入干路候选；自动路径按长度从长到短处理（长线先立干路）。
    std::vector<std::vector<CfcPoint>> accepted;
    std::vector<size_t> autoOrder;
    for (size_t i = 0; i < reqs.size(); ++i) {
        if (!isFixed[i]) {
            autoOrder.push_back(i);
            continue;
        }
        out[i].points = ind[i];
        out[i].report = CfcRouteReport{};
        // 只把"起点确实对得上"的存盘路径当干路候选：源引脚挪过之后旧路径的
        // 首点不在当前起点，把它当干路会把新线接到一条已经断开的旧线上。
        if (!ind[i].empty() && GroupSamePoint(ind[i].front(), start))
            accepted.push_back(ind[i]);
    }
    std::stable_sort(autoOrder.begin(), autoOrder.end(),
                     [&ind](size_t a, size_t b) {
                         const double la = GroupPathLen(ind[a]);
                         const double lb = GroupPathLen(ind[b]);
                         if (la != lb) return la > lb;
                         return a < b;   // 同长按文档序，结果可复现
                     });

    // 3) 逐条尝试并入已有干路；并入后总长不得超过独立走线（对侧 joint 只在
    //    最短路上成立，长出来的绕路不会被 BFS 选中）。
    for (size_t oi : autoOrder) {
        const double indLen = GroupPathLen(ind[oi]);
        GroupAttach best;
        bool settled = false;   // 已拿到"干净且不增长"的并入：后面的候选不会更好
        for (const auto& trunk : accepted) {
            if (trunk.size() < 2) continue;
            std::vector<CfcPoint> cands;
            GroupMergeCandidates(trunk, reqs[oi].dest, &cands);
            for (const auto& merge : cands) {
                std::vector<CfcPoint> prefix;
                double prefixLen = 0.0;
                if (!GroupPrefixTo(trunk, merge, &prefix, &prefixLen)) continue;
                std::vector<CfcPoint> branch;
                CfcRouteReport rep;
                if (!GroupSamePoint(merge, reqs[oi].dest)) {
                    // 并入点不是引脚：出口短桩设 0（不硬造 12px 拐头）；
                    // 目的端保留 12px 入口短桩（它确实是引脚）。
                    branch = CfcRouteOrthogonal(merge.x, merge.y, reqs[oi].dest.x,
                                                reqs[oi].dest.y, reqs[oi].obstacles,
                                                0.0, kGroupBranchEntryDx, &rep);
                    if (branch.size() < 2) continue;
                    if (GroupFirstSegCollinear(branch, merge, trunk)) continue;
                    if (GroupBranchTouchesTrunk(trunk, branch, merge)) continue;
                }
                const double total = prefixLen + GroupPathLen(branch);
                if (total > indLen) continue;   // 并入反而更长：保留独立走线
                std::vector<CfcPoint> pts = prefix;
                for (const auto& p : branch) {
                    if (GroupSamePoint(p, merge)) continue;
                    if (!pts.empty() && GroupSamePoint(pts.back(), p)) continue;
                    pts.push_back(p);
                }
                const bool better =
                    !best.valid || total < best.length ||
                    (total == best.length && best.report.fellBack && !rep.fellBack);
                if (better) {
                    best.points = std::move(pts);
                    best.report = rep;
                    best.length = total;
                    best.valid = true;
                }
                if (best.valid && !best.report.fellBack && best.length <= indLen) {
                    settled = true;
                    break;
                }
            }
            if (settled) break;
        }
        if (best.valid) {
            out[oi].points = std::move(best.points);
            out[oi].report = best.report;
        } else {
            out[oi].points = ind[oi];
            out[oi].report = indRep[oi];
        }
        accepted.push_back(out[oi].points);
    }

    // 兜底：路由失败/空路径原样回独立结果（调用方仍能画一条确定的折线）。
    for (size_t i = 0; i < reqs.size(); ++i) {
        if (!out[i].points.empty()) continue;
        out[i].points = ind[i];
        out[i].report = indRep[i];
    }
    return out;
}


// 干线结点（关节）标注。占用集收"段覆盖的全部格点"（含段两端与内部穿越点）——
// 对侧 GetConnectionIds 查的就是邻点有没有连线经过，而它的绘制循环是逐栅格点问
// IsJoint 的，所以段内部的十字穿越点也算 joint（不只是折线顶点）。
// 单点折线（size<2）不贡献占用（没有段，对侧也不会给它发连接路径）。
// 非正交段按不存在处理：只标两端 —— 我们的路径恒正交（CfcRouteOrthogonal/波面
// 输出都保证），控制点拖出的非正交形状由画布拒绝，不会走到这。
std::vector<CfcPoint> CfcMarkJoints(const std::vector<std::vector<CfcPoint>>& paths) {
    // 占用：所有折线所有段覆盖的整数格点
    std::set<std::pair<int, int>> occ;
    auto walk = [&](const std::vector<CfcPoint>& p, const std::function<void(int, int)>& fn) {
        if (p.size() < 2) return;
        for (size_t i = 0; i + 1 < p.size(); ++i) {
            const CfcPoint& a = p[i];
            const CfcPoint& b = p[i + 1];
            if (a.x == b.x) {
                const int lo = std::min(a.y, b.y), hi = std::max(a.y, b.y);
                for (int y = lo; y <= hi; ++y) fn(a.x, y);
            } else if (a.y == b.y) {
                const int lo = std::min(a.x, b.x), hi = std::max(a.x, b.x);
                for (int x = lo; x <= hi; ++x) fn(x, a.y);
            } else {
                fn(a.x, a.y);
                fn(b.x, b.y);
            }
        }
    };
    for (const auto& p : paths) walk(p, [&](int x, int y) { occ.insert({x, y}); });

    std::vector<CfcPoint> joints;
    std::set<std::pair<int, int>> seen;
    for (const auto& p : paths) {
        walk(p, [&](int x, int y) {
            if (seen.count({x, y})) return;
            int dirs = 0;
            if (occ.count({x, y - 1})) ++dirs;
            if (occ.count({x, y + 1})) ++dirs;
            if (occ.count({x - 1, y})) ++dirs;
            if (occ.count({x + 1, y})) ++dirs;
            if (dirs < 3) return;                    // T/十字分叉才是干线结点
            seen.insert({x, y});
            CfcPoint j;
            j.x = x; j.y = y; j.joint = true;
            joints.push_back(j);
        });
    }
    return joints;
}

// ---- 连线控制点编辑 ----
namespace {
CfcRoutingPath* FindPath(CfcGraph& g, long connectionId) {
    for (auto& p : g.paths)
        if (p.connectionId == connectionId) return &p;
    return nullptr;
}
// 路径是否还值得留在表里（含控制点或锁定）；不留则移出表
void DropPathIfTrivial(CfcGraph& g, long connectionId) {
    for (size_t i = 0; i < g.paths.size(); ++i) {
        if (g.paths[i].connectionId != connectionId) continue;
        bool hasCp = g.paths[i].locked;
        for (const auto& pt : g.paths[i].points) if (pt.controlPoint) { hasCp = true; break; }
        if (!hasCp) g.paths.erase(g.paths.begin() + static_cast<ptrdiff_t>(i));
        return;
    }
}
} // namespace

int CfcAddControlPoint(CfcGraph& g, long connectionId, const std::vector<CfcPoint>& basePath,
                       int x, int y) {
    CfcRoutingPath* path = FindPath(g, connectionId);
    if (path == nullptr) {
        CfcRoutingPath np;
        np.connectionId = connectionId;
        np.points = basePath;
        g.paths.push_back(std::move(np));
        path = &g.paths.back();
    }
    if (path->points.size() < 2) return -1;

    // 找离 (x,y) 最近的那一段（点到线段距离，正交段退化成轴距）
    int bestSeg = 0;
    double bestDist = 1e18;
    for (size_t i = 0; i + 1 < path->points.size(); ++i) {
        const CfcPoint& a = path->points[i];
        const CfcPoint& b = path->points[i + 1];
        double dx = 0, dy = 0;
        if (a.y == b.y) {                        // 水平段
            dy = std::abs(static_cast<double>(y) - a.y);
            dx = (x < std::min(a.x, b.x)) ? std::min(a.x, b.x) - x
                                          : (x > std::max(a.x, b.x) ? x - std::max(a.x, b.x) : 0);
        } else {                                 // 竖直段
            dx = std::abs(static_cast<double>(x) - a.x);
            dy = (y < std::min(a.y, b.y)) ? std::min(a.y, b.y) - y
                                          : (y > std::max(a.y, b.y) ? y - std::max(a.y, b.y) : 0);
        }
        const double d = dx * dx + dy * dy;
        if (d < bestDist) { bestDist = d; bestSeg = static_cast<int>(i); }
    }

    CfcPoint cp;
    cp.x = x; cp.y = y; cp.controlPoint = true;
    path->points.insert(path->points.begin() + bestSeg + 1, cp);
    return bestSeg + 1;
}

bool CfcMoveControlPoint(CfcGraph& g, long connectionId, int index, int x, int y) {
    CfcRoutingPath* path = FindPath(g, connectionId);
    if (path == nullptr || index < 0 || index >= static_cast<int>(path->points.size())) return false;
    path->points[static_cast<size_t>(index)].x = x;
    path->points[static_cast<size_t>(index)].y = y;
    path->points[static_cast<size_t>(index)].controlPoint = true;
    return true;
}

bool CfcRemoveControlPoint(CfcGraph& g, long connectionId, int index) {
    CfcRoutingPath* path = FindPath(g, connectionId);
    if (path == nullptr || index < 0 || index >= static_cast<int>(path->points.size())) return false;
    path->points.erase(path->points.begin() + index);
    DropPathIfTrivial(g, connectionId);   // 删到没有控制点且未锁定 → 回到自动路由
    return true;
}

bool CfcMoveSegment(CfcGraph& g, long connectionId, int segIndex, int delta) {
    CfcRoutingPath* path = FindPath(g, connectionId);
    if (path == nullptr || segIndex < 0 ||
        segIndex + 1 >= static_cast<int>(path->points.size())) return false;
    CfcPoint& a = path->points[static_cast<size_t>(segIndex)];
    CfcPoint& b = path->points[static_cast<size_t>(segIndex + 1)];
    if (a.y == b.y) { a.y += delta; b.y += delta; }        // 水平段：整体上下平移
    else if (a.x == b.x) { a.x += delta; b.x += delta; }   // 竖直段：整体左右平移
    else return false;                                     // 非正交段不动
    return true;
}

void CfcSetPathLocked(CfcGraph& g, long connectionId, bool locked) {
    CfcRoutingPath* path = FindPath(g, connectionId);
    if (path == nullptr) {
        if (!locked) return;
        CfcRoutingPath np;
        np.connectionId = connectionId;
        np.locked = true;
        g.paths.push_back(std::move(np));
        return;
    }
    path->locked = locked;
    DropPathIfTrivial(g, connectionId);
}

void CfcClearRoutingPath(CfcGraph& g, long connectionId) {
    for (size_t i = 0; i < g.paths.size(); ++i)
        if (g.paths[i].connectionId == connectionId) {
            g.paths.erase(g.paths.begin() + static_cast<ptrdiff_t>(i));
            return;
        }
}

CfcMarkResolve CfcResolveMark(const CfcGraph& g, const CfcElement& sink) {
    CfcMarkResolve r;
    const std::string name = sink.texts.empty() ? std::string() : sink.texts[0].text;
    if (name.empty()) { r.error = "连接标号未命名"; return r; }
    const std::string low = Lower(name);
    for (const auto& e : g.items) {
        if (e.kind != cfc::SourceMark) continue;
        if (!e.texts.empty() && Lower(e.texts[0].text) == low) {
            if (r.source) { r.error = "存在多个同名源连接标号 \"" + name + "\""; return r; }
            r.source = &e;
        }
    }
    if (!r.source) r.error = "找不到源连接标号 \"" + name + "\"";
    return r;
}

// ============================ 页 ============================
// 页是一等 item（[CO]CFCPage.cs:14-94）：名字/说明是它的 texts[0]/texts[1]，幅面就是它
// 自己的 bounds，元素靠 pageId 归属。页**不产语句**，所以调页序不会动元素的发射次序 ——
// 这是"页序可以随便排、语义不变"的根据，也是只 swap 两个页条目就够了的理由。

std::vector<long> CfcPageIds(const CfcGraph& g) {
    std::vector<long> ids;
    for (const auto& e : g.items)
        if (e.kind == cfc::Page) ids.push_back(e.id);
    return ids;
}

std::string CfcPageName(const CfcElement& page) {
    return page.texts.empty() ? std::string() : page.texts[0].text;
}

std::string CfcPageDescription(const CfcElement& page) {
    return page.texts.size() > 1 ? page.texts[1].text : std::string();
}

void CfcSetPageName(CfcElement& page, const std::string& name) {
    page.EnsureTextSlots();
    if (!page.texts.empty()) page.texts[0].text = name;
}

void CfcSetPageDescription(CfcElement& page, const std::string& text) {
    page.EnsureTextSlots();
    if (page.texts.size() > 1) page.texts[1].text = text;
}

std::vector<long> CfcElementsOutsidePage(const CfcGraph& g, long pageId) {
    std::vector<long> out;
    const CfcElement* pg = nullptr;
    for (const auto& e : g.items)
        if (e.id == pageId && e.kind == cfc::Page) { pg = &e; break; }
    if (pg == nullptr || pg->w <= 0 || pg->h <= 0) return out;   // 没幅面的页不判
    const double m = pg->marginWidth;
    const double x0 = pg->x + m, y0 = pg->y + m;
    const double x1 = pg->x + pg->w - m, y1 = pg->y + pg->h - m;
    for (const auto& e : g.items) {
        if (e.kind == cfc::Page || e.pageId != pageId) continue;
        // 尺寸还没算出来的元件（没经过画布同步）只按左上角判 ——
        // 按 0×0 判会把每个元件都说成越界，那是误报而不是判据
        const double ex1 = e.w > 0 ? e.x + e.w : e.x;
        const double ey1 = e.h > 0 ? e.y + e.h : e.y;
        if (e.x < x0 || e.y < y0 || ex1 > x1 || ey1 > y1) out.push_back(e.id);
    }
    return out;
}

bool CfcMovePage(CfcGraph& g, long pageId, int delta) {
    std::vector<size_t> pos;
    for (size_t i = 0; i < g.items.size(); ++i)
        if (g.items[i].kind == cfc::Page) pos.push_back(i);
    int k = -1;
    for (size_t i = 0; i < pos.size(); ++i)
        if (g.items[pos[i]].id == pageId) { k = static_cast<int>(i); break; }
    if (k < 0) return false;
    const int t = k + delta;
    if (t < 0 || t >= static_cast<int>(pos.size())) return false;
    std::swap(g.items[pos[static_cast<size_t>(k)]], g.items[pos[static_cast<size_t>(t)]]);
    return true;
}

long CfcMarkNeighborPage(const CfcGraph& g, const CfcElement& mark, std::string& why) {
    why.clear();
    if (mark.kind != cfc::SourceMark && mark.kind != cfc::SinkMark) {
        why = "只有连接标号能跳页";
        return -1;
    }
    const std::string name = mark.texts.empty() ? std::string() : Lower(mark.texts[0].text);
    if (name.empty()) { why = "连接标号未命名"; return -1; }
    const cfc::Kind want = mark.kind == cfc::SourceMark ? cfc::SinkMark : cfc::SourceMark;
    int hits = 0;
    long page = -1;
    for (const auto& e : g.items) {
        if (e.kind != want || e.texts.empty()) continue;
        if (Lower(e.texts[0].text) != name) continue;
        ++hits;
        if (page < 0) page = e.pageId;      // 第一个对端的页（源标号可能有多个汇端）
    }
    if (hits == 0) {
        why = mark.kind == cfc::SourceMark ? "这个源连接标号还没有人用它"
                                           : "找不到同名的源连接标号";
        return -1;
    }
    if (page <= 0) page = 0;    // 对端没归属页 = 跳到"无页语境"，由画布决定怎么显示
    return page;
}

// ============================ JSON ============================

namespace {

void ElemToJson(const CfcElement& e, nlohmann::json& j) {
    j["id"] = e.id;
    j["kind"] = cfc::KindName(e.kind);
    if (e.pageId) j["pageId"] = e.pageId;
    if (e.groupId) j["groupId"] = e.groupId;
    if (e.executionOrder >= 0) j["executionOrder"] = e.executionOrder;
    if (e.x || e.y || e.w || e.h) j["bounds"] = {e.x, e.y, e.w, e.h};
    if (e.kind == cfc::Box) {
        if (e.kindOfCall != cfc::KocOperator) j["kindOfCall"] = e.kindOfCall;
        if (e.enEno) j["enEno"] = true;
        if (e.containsExtensibleInputs) j["extensible"] = true;
        if (e.forced) j["forced"] = true;
    }
    if (!e.typeName.empty()) j["typeName"] = e.typeName;
    if (e.marginWidth != 0) j["margin"] = e.marginWidth;
    nlohmann::json ins = nlohmann::json::array();
    for (const auto& p : e.inputs) {
        nlohmann::json q = nlohmann::json::object();
        q["id"] = p.id;
        if (p.negated) q["negated"] = true;
        if (p.setReset != cfc::SrrAssign) q["setReset"] = p.setReset;
        if (p.pretendsConnected) q["pretendsConnected"] = true;
        if (p.inOut) q["inout"] = true;
        ins.push_back(q);
    }
    nlohmann::json outs = nlohmann::json::array();
    for (const auto& p : e.outputs) {
        nlohmann::json q = nlohmann::json::object();
        q["id"] = p.id;
        if (p.negated) q["negated"] = true;
        if (p.pretendsConnected) q["pretendsConnected"] = true;
        outs.push_back(q);
    }
    if (!ins.empty()) j["inputs"] = std::move(ins);
    if (!outs.empty()) j["outputs"] = std::move(outs);
    nlohmann::json ts = nlohmann::json::array();
    for (const auto& t : e.texts) {
        nlohmann::json q = nlohmann::json::object();
        q["id"] = t.id;
        if (!t.text.empty()) q["text"] = t.text;
        if (!t.modifiable) q["modifiable"] = false;
        ts.push_back(q);
    }
    if (!ts.empty()) j["texts"] = std::move(ts);
    // 工艺参数（稀疏键风格：默认值不写）
    auto putParams = [&j](const char* key, const std::vector<CfcParameter>& ps) {
        if (ps.empty()) return;
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& p : ps) {
            nlohmann::json q = nlohmann::json::object();
            q["id"] = p.id;
            if (!p.identifier.empty()) q["identifier"] = p.identifier;
            if (!p.value.empty()) q["value"] = p.value;
            if (!p.initialValue.empty()) q["initialValue"] = p.initialValue;
            if (!p.type.empty()) q["type"] = p.type;
            if (p.origin != 0) q["origin"] = p.origin;
            if (!p.category.empty()) q["category"] = p.category;
            if (!p.unit.empty()) q["unit"] = p.unit;
            if (!p.min.empty()) q["min"] = p.min;
            if (!p.max.empty()) q["max"] = p.max;
            if (!p.description.empty()) q["description"] = p.description;
            arr.push_back(std::move(q));
        }
        j[key] = std::move(arr);
    };
    putParams("parameters", e.parameters);
    putParams("preparedParameters", e.preparedParameters);
}

// 工艺参数 JSON 反序列化（id 缺失留 -1，由 CfcFromJson 统一发号）
static CfcParameter ParamFromJson(const nlohmann::json& q) {
    CfcParameter p;
    if (!q.is_object()) return p;
    p.id = q.value("id", -1LL);
    p.identifier = q.value("identifier", std::string());
    p.value = q.value("value", std::string());
    p.initialValue = q.value("initialValue", std::string());
    p.type = q.value("type", std::string());
    p.origin = q.value("origin", 0);
    p.category = q.value("category", std::string());
    p.unit = q.value("unit", std::string());
    p.min = q.value("min", std::string());
    p.max = q.value("max", std::string());
    p.description = q.value("description", std::string());
    return p;
}

bool ElemFromJson(const nlohmann::json& j, CfcElement& e, std::string& err) {
    if (!j.is_object()) { err = "cfc.items[]: must be object"; return false; }
    e.id = j.value("id", -1LL);
    std::string kind = j.value("kind", std::string("box"));
    if (!cfc::KindFromName(kind, e.kind)) {
        err = "cfc.items[]: 未知元件种类 \"" + kind + "\"";
        return false;
    }
    e.kindStr = kind;
    e.pageId = j.value("pageId", 0LL);
    e.groupId = j.value("groupId", 0LL);
    e.executionOrder = j.value("executionOrder", -1);
    if (j.contains("bounds") && j["bounds"].is_array() && j["bounds"].size() == 4) {
        e.x = j["bounds"][0]; e.y = j["bounds"][1];
        e.w = j["bounds"][2]; e.h = j["bounds"][3];
    }
    if (j.contains("kindOfCall")) e.kindOfCall = j["kindOfCall"].get<int>();
    e.enEno = j.value("enEno", false);
    e.containsExtensibleInputs = j.value("extensible", false);
    e.forced = j.value("forced", false);
    e.typeName = j.value("typeName", std::string());
    e.marginWidth = j.value("margin", 0.0);
    if (j.contains("inputs")) {
        for (const auto& p : j["inputs"]) {
            CfcPin pin;
            pin.id = p.value("id", -1LL);
            pin.negated = p.value("negated", false);
            pin.setReset = p.value("setReset", 0);
            pin.pretendsConnected = p.value("pretendsConnected", false);
            pin.inOut = p.value("inout", false);
            e.inputs.push_back(pin);
        }
    }
    if (j.contains("outputs")) {
        for (const auto& p : j["outputs"]) {
            CfcPin pin;
            pin.id = p.value("id", -1LL);
            pin.negated = p.value("negated", false);
            pin.pretendsConnected = p.value("pretendsConnected", false);
            e.outputs.push_back(pin);
        }
    }
    if (j.contains("texts")) {
        for (const auto& t : j["texts"]) {
            CfcText x;
            x.id = t.value("id", -1LL);
            x.text = t.value("text", std::string());
            x.modifiable = t.value("modifiable", true);
            e.texts.push_back(x);
        }
    }
    if (j.contains("parameters")) {
        for (const auto& q : j["parameters"]) e.parameters.push_back(ParamFromJson(q));
    }
    if (j.contains("preparedParameters")) {
        for (const auto& q : j["preparedParameters"]) e.preparedParameters.push_back(ParamFromJson(q));
    }
    return true;
}

} // namespace

nlohmann::json CfcToJson(const CfcGraph& g) {
    nlohmann::json j;
    j["version"] = 1;
    nlohmann::json items = nlohmann::json::array();
    for (const auto& e : g.items) {
        nlohmann::json je = nlohmann::json::object();
        ElemToJson(e, je);
        items.push_back(je);
    }
    j["items"] = std::move(items);
    nlohmann::json conns = nlohmann::json::array();
    for (const auto& c : g.connections)
        conns.push_back({{"id", c.id}, {"src", c.sourcePinId}, {"dst", c.destPinId}});
    if (!conns.empty()) j["connections"] = std::move(conns);
    // 路径只在含控制点时落盘（[CO]CFCRoutingPathTable.cs:33-48 同规则）：
    // 纯自动绕行的几何是编译期之外可重算的东西，存了就会与栅格设置互相绑死。
    nlohmann::json paths = nlohmann::json::array();
    for (const auto& p : g.paths) {
        bool hasCp = false;
        for (const auto& pt : p.points) if (pt.controlPoint) { hasCp = true; break; }
        if (!hasCp && !p.locked) continue;
        nlohmann::json jp;
        jp["connectionId"] = p.connectionId;
        if (p.locked) jp["locked"] = true;
        nlohmann::json pts = nlohmann::json::array();
        for (const auto& pt : p.points) {
            nlohmann::json one = {{"x", pt.x}, {"y", pt.y}};
            if (pt.joint) one["joint"] = true;
            if (pt.controlPoint) one["cp"] = true;
            pts.push_back(one);
        }
        jp["points"] = std::move(pts);
        paths.push_back(jp);
    }
    if (!paths.empty()) j["paths"] = std::move(paths);
    j["nextId"] = g.nextId;
    return j;
}

bool CfcFromJson(const nlohmann::json& j, CfcGraph& out, std::string& err) {
    out = CfcGraph();
    if (!j.is_object()) { err = "cfc: must be object"; return false; }
    const int version = j.value("version", 1);
    if (version != 1) {
        err = "cfc: 不支持的 schema 版本 " + std::to_string(version);
        return false;
    }
    if (j.contains("items")) {
        if (!j["items"].is_array()) { err = "cfc.items: must be array"; return false; }
        for (const auto& je : j["items"]) {
            CfcElement e;
            if (!ElemFromJson(je, e, err)) return false;
            out.items.push_back(std::move(e));
        }
    }
    if (j.contains("connections")) {
        std::set<long> seenDest;
        for (const auto& jc : j["connections"]) {
            CfcConnection c;
            c.id = jc.value("id", -1LL);
            c.sourcePinId = jc.value("src", -1LL);
            c.destPinId = jc.value("dst", -1LL);
            if (c.sourcePinId < 0 || c.destPinId < 0) {
                err = "cfc.connections[]: 缺少引脚 id";
                return false;
            }
            if (!seenDest.insert(c.destPinId).second) {
                err = "cfc.connections[]: 输入引脚 " + std::to_string(c.destPinId) +
                      " 存在多条源连线";
                return false;
            }
            out.connections.push_back(c);
        }
    }
    if (j.contains("paths")) {
        for (const auto& jp : j["paths"]) {
            CfcRoutingPath p;
            p.connectionId = jp.value("connectionId", -1LL);
            p.locked = jp.value("locked", false);
            if (jp.contains("points")) {
                for (const auto& jt : jp["points"]) {
                    CfcPoint pt;
                    pt.x = jt.value("x", 0);
                    pt.y = jt.value("y", 0);
                    pt.joint = jt.value("joint", false);
                    pt.controlPoint = jt.value("cp", false);
                    p.points.push_back(pt);
                }
            }
            out.paths.push_back(std::move(p));
        }
    }
    // 先扫描全图最大已用 ID 与存档 nextId，再给缺失 ID 的引脚/文本/参数/连线补号，
    // 防止补号器从 1 起步与已有 ID 冲突。
    long maxUsed = 0;
    auto bump = [&](long id) { if (id > maxUsed) maxUsed = id; };
    for (const auto& e : out.items) {
        bump(e.id);
        for (const auto& p : e.inputs) bump(p.id);
        for (const auto& p : e.outputs) bump(p.id);
        for (const auto& t : e.texts) bump(t.id);
        for (const auto& pp : e.parameters) bump(pp.id);
        for (const auto& pp : e.preparedParameters) bump(pp.id);
    }
    for (const auto& c : out.connections) {
        bump(c.id);
        bump(c.sourcePinId);
        bump(c.destPinId);
    }
    for (const auto& p : out.paths) bump(p.connectionId);
    out.nextId = maxUsed + 1;
    if (j.contains("nextId")) {
        const long seeded = j["nextId"].is_number_integer()
                                ? static_cast<long>(j["nextId"].get<long long>()) : 1L;
        if (seeded > out.nextId) out.nextId = seeded;
    }
    if (out.nextId < 1L) out.nextId = 1L;
    for (auto& e : out.items) {
        if (e.id < 0) e.id = out.AllocId();
        EnsureTextSlotsWithIds(e, out.nextId);
        for (auto& p : e.inputs) if (p.id < 0) p.id = out.AllocId();
        for (auto& p : e.outputs) if (p.id < 0) p.id = out.AllocId();
        for (auto& t : e.texts) if (t.id < 0) t.id = out.AllocId();
        for (auto& pp : e.parameters) if (pp.id < 0) pp.id = out.AllocId();
        for (auto& pp : e.preparedParameters) if (pp.id < 0) pp.id = out.AllocId();
    }
    for (auto& c : out.connections) {
        if (c.id < 0) c.id = out.AllocId();
    }
    return true;
}

} // namespace ladderapp
