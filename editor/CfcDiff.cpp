#include "CfcDiff.h"

#include <QObject>

namespace cfcdiff {

std::vector<Entry> GraphEntries(const ladderapp::CfcGraph &g)
{
    std::vector<Entry> out;
    for(std::size_t i = 0; i < g.items.size(); ++i) {
        const ladderapp::CfcElement &e = g.items[i];
        if(e.kind == ladderapp::cfc::Page) continue;   // 页是容器，不进键表
        Entry en;
        en.kind = 'E';
        en.index = static_cast<int>(i);
        en.key = "E:" + ladderapp::CfcElementSignature(e, false, false);
        QString nm = QString::fromStdString(e.name());
        if(nm.isEmpty()) nm = QString::fromStdString(e.instance());
        en.label = QStringLiteral("%1 %2")
                       .arg(QString::fromLatin1(ladderapp::cfc::KindName(e.kind)), nm)
                       .trimmed();
        out.push_back(en);
    }
    for(std::size_t i = 0; i < g.connections.size(); ++i) {
        const ladderapp::CfcConnection &c = g.connections[i];
        Entry en;
        en.kind = 'C';
        en.index = static_cast<int>(i);
        en.key = "C:" + std::to_string(c.sourcePinId) + ">" + std::to_string(c.destPinId);
        en.label = QObject::tr("连线 %1→%2").arg(c.sourcePinId).arg(c.destPinId);
        out.push_back(en);
    }
    return out;
}

ladderapp::CfcGraph MergeGraph(const ladderapp::CfcGraph &left,
                               const ladderapp::CfcGraph &right,
                               const std::vector<diffcore::VirtualSlot> &pick)
{
    const std::vector<Entry> le = GraphEntries(left);
    const std::vector<Entry> re = GraphEntries(right);
    ladderapp::CfcGraph out;

    for(const ladderapp::CfcElement &e : left.items)
        if(e.kind == ladderapp::cfc::Page) out.items.push_back(e);

    for(const diffcore::VirtualSlot &s : pick) {
        const bool fromLeft = s.left >= 0 && s.left < (int)le.size();
        const bool fromRight =
            !fromLeft && s.right >= 0 && s.right < (int)re.size();
        if(!fromLeft && !fromRight) continue;
        const Entry &en = fromLeft ? le[(size_t)s.left] : re[(size_t)s.right];
        if(en.kind == 'E') {
            const std::vector<ladderapp::CfcElement> &src =
                fromLeft ? left.items : right.items;
            if(en.index >= 0 && en.index < (int)src.size())
                out.items.push_back(src[(size_t)en.index]);
        } else {
            const std::vector<ladderapp::CfcConnection> &src =
                fromLeft ? left.connections : right.connections;
            if(en.index >= 0 && en.index < (int)src.size())
                out.connections.push_back(src[(size_t)en.index]);
        }
    }

    for(const ladderapp::CfcRoutingPath &path : left.paths) {
        bool alive = false;
        for(const ladderapp::CfcConnection &c : out.connections)
            if(c.id == path.connectionId) { alive = true; break; }
        if(alive) out.paths.push_back(path);
    }

    out.nextId = left.nextId > right.nextId ? left.nextId : right.nextId;
    return out;
}

}  // namespace cfcdiff
