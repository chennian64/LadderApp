#include "ProjectDiff.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <sstream>

#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/iec/CfcModel.hpp"

#include "DiffJson.h"
#include "LdDiff.h"
#include "SfcDiff.h"

namespace projectdiff {

namespace {

// nlohmann::json -> QJsonObject (serialise then parse; key order is stable on
// both sides, so the same document always yields the same keys).
QJsonObject ToQ(const nlohmann::json &j)
{
    return QJsonDocument::fromJson(
               QByteArray::fromStdString(j.dump())).object();
}

// Collapse runs of whitespace inside one source line (the ST/IL reading of the
// ignore-whitespace switch).
std::string CollapseWs(const std::string &s)
{
    std::string out;
    out.reserve(s.size());
    bool pending = false;
    for(char c : s) {
        const bool space = (c == ' ' || c == '\t' || c == '\r' || c == '\n');
        if(space) { pending = !out.empty(); continue; }
        if(pending) { out.push_back(' '); pending = false; }
        out.push_back(c);
    }
    return out;
}

std::vector<std::string> TextKeys(const std::string &text, bool ignoreWhitespace)
{
    std::vector<std::string> keys;
    std::istringstream is(text);
    std::string line;
    while(std::getline(is, line)) {
        if(ignoreWhitespace) line = CollapseWs(line);
        keys.push_back(line);
    }
    return keys;
}

std::vector<std::string> KeysOfPou(const ladderapp::PouDoc &p,
                                   bool ignoreComments, bool ignoreWhitespace)
{
    switch(p.language) {
    case ladderapp::PouLanguage::Ld:
        return lddiff::RungKeys(lddiff::ProgramOf(ToQ(p.ladder)),
                                ignoreComments, ignoreWhitespace);
    case ladderapp::PouLanguage::Sfc:
        return sfcdiff::ChartKeys(ToQ(p.sfc), ignoreComments, ignoreWhitespace);
    case ladderapp::PouLanguage::Fbd: {
        const QJsonObject q = ToQ(p.fbd);
        std::vector<std::string> keys;
        const QJsonValue nodes = q.value(QStringLiteral("nodes"));
        if(nodes.isArray())
            for(const QJsonValue &n : nodes.toArray())
                keys.push_back(diffjson::KeyOf(n, QStringLiteral("N"),
                                               ignoreComments, ignoreWhitespace));
        const QJsonValue edges = q.value(QStringLiteral("edges"));
        if(edges.isArray())
            for(const QJsonValue &e : edges.toArray())
                keys.push_back(diffjson::KeyOf(e, QStringLiteral("E"),
                                               ignoreComments, ignoreWhitespace));
        return keys;
    }
    case ladderapp::PouLanguage::Cfc: {
        // CFC：元件级键（对齐 CfcDiff 的口径 —— 以元件为身份，文本/修饰进签名，坐标不进）。
        // 页是容器，不进键表；连接按"源引脚 > 目标引脚"当一条键。
        ladderapp::CfcGraph g;
        std::string err;
        if(!ladderapp::CfcFromJson(p.cfc, g, err)) return {};
        std::vector<std::string> keys;
        keys.reserve(g.items.size() + g.connections.size());
        for(const ladderapp::CfcElement &e : g.items) {
            if(e.kind == ladderapp::cfc::Page) continue;
            if(ignoreComments && e.kind == ladderapp::cfc::Comment) continue;
            keys.push_back("E:" + ladderapp::CfcElementSignature(e, ignoreWhitespace,
                                                                 ignoreComments));
        }
        for(const ladderapp::CfcConnection &c : g.connections)
            keys.push_back("C:" + std::to_string(c.sourcePinId) + ">" +
                           std::to_string(c.destPinId));
        return keys;
    }
    default:
        // ST / IL / IR: one key per source line.
        return TextKeys(p.text, ignoreWhitespace);
    }
}

}  // namespace

std::vector<Entry> EntriesOf(const ladderapp::ProjectDoc &doc,
                             bool ignoreComments, bool ignoreWhitespace)
{
    std::vector<Entry> out;
    out.reserve(doc.pous.size());
    for(const ladderapp::PouDoc &p : doc.pous) {
        Entry e;
        e.name = p.name;
        e.lang = ladderapp::PouLangName(p.language);
        e.keys = KeysOfPou(p, ignoreComments, ignoreWhitespace);
        out.push_back(std::move(e));
    }
    return out;
}

diffcore::Result Compare(const ladderapp::ProjectDoc &left,
                         const ladderapp::ProjectDoc &right,
                         bool ignoreComments, bool ignoreWhitespace,
                         std::vector<diffcore::Result> *subs)
{
    const std::vector<Entry> le = EntriesOf(left, ignoreComments, ignoreWhitespace);
    const std::vector<Entry> re = EntriesOf(right, ignoreComments, ignoreWhitespace);

    std::vector<std::string> ln, rn;
    ln.reserve(le.size());
    rn.reserve(re.size());
    for(const Entry &e : le) ln.push_back(e.name);
    for(const Entry &e : re) rn.push_back(e.name);

    // pairSubstitutions = false: a POU's name is its identity, so a rename
    // must read as Deleted + Added rather than one Changed row.
    diffcore::Result top = diffcore::Compare(ln, rn, /*pairSubstitutions=*/false);
    if(subs != nullptr) subs->assign(top.rows.size(), diffcore::Result{});

    for(std::size_t i = 0; i < top.rows.size(); ++i) {
        diffcore::Row &row = top.rows[i];
        if(row.left < 0 || row.right < 0) continue;   // one-sided: nothing to compare
        const diffcore::Result sub =
            diffcore::Compare(le[(std::size_t)row.left].keys,
                              re[(std::size_t)row.right].keys);
        if(subs != nullptr) (*subs)[i] = sub;
        // Same name but different content -> Changed (not Same).
        if(row.state == diffcore::StateSame && sub.diffCount() > 0)
            row.state = diffcore::StateChanged;
    }
    diffcore::Recount(top);
    return top;
}

}  // namespace projectdiff
