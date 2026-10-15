#include "LdDiff.h"

#include <QJsonDocument>

#include "DiffJson.h"   // 共享的归一化（恒去画布坐标 x/y）
namespace lddiff {

namespace {

// Collapse every run of whitespace and the ignore switches are the shared
// diffjson implementation -- it always drops the canvas x/y (layout is not
// semantics). LdDiff used to carry its own copy that only handled comments, so
// "moving a rung on the canvas" read as a content change in the LD compare
// (pinned now by the 5r self-test). Only the rung-header comment is LD-specific:
// strip it here, then hand the rest to the one normaliser.
QJsonValue Normalize(const QJsonValue &v, bool ignoreComments, bool ignoreWhitespace)
{
    if(ignoreComments && v.isObject()) {
        QJsonObject o = v.toObject();
        o.remove(QStringLiteral("RungComment"));
        return diffjson::Normalize(QJsonValue(o), true, ignoreWhitespace);
    }
    return diffjson::Normalize(v, ignoreComments, ignoreWhitespace);
}

}  // namespace

QJsonArray ProgramOf(const QJsonObject &ladderJson)
{
    const QJsonValue v = ladderJson.value(QStringLiteral("Program"));
    return v.isArray() ? v.toArray() : QJsonArray();
}

std::vector<std::string> RungKeys(const QJsonArray &program,
                                  bool ignoreComments, bool ignoreWhitespace)
{
    std::vector<std::string> keys;
    keys.reserve((size_t)program.size());
    for(const QJsonValue &rung : program) {
        const QJsonValue n = Normalize(rung, ignoreComments, ignoreWhitespace);
        const QJsonDocument doc(n.isObject() ? QJsonDocument(n.toObject())
                                             : QJsonDocument());
        keys.push_back(doc.toJson(QJsonDocument::Compact).toStdString());
    }
    return keys;
}

void RungElementKeys(const QJsonValue &rung, bool ignoreComments, bool ignoreWhitespace,
                     std::vector<std::string> *keys, QStringList *labels)
{
    if (keys == nullptr || !rung.isObject()) return;
    const QJsonValue leafs = rung.toObject().value(QStringLiteral("Leafs"));
    if (!leafs.isArray()) return;
    int i = 0;
    for (const QJsonValue &leaf : leafs.toArray()) {
        ++i;
        const QJsonValue n = Normalize(leaf, ignoreComments, ignoreWhitespace);
        const QJsonDocument doc(n.isObject() ? QJsonDocument(n.toObject())
                                             : QJsonDocument());
        keys->push_back(doc.toJson(QJsonDocument::Compact).toStdString());
        if (labels == nullptr) continue;
        // 标签只给人看：取 Kind（+ 操作数名，有的话），拿不到就退回序号 ——
        // 判据认的是键表，不是这里可见文本
        QString kind;
        if (leaf.isObject()) {
            const QJsonObject o = leaf.toObject();
            kind = o.value(QStringLiteral("Kind")).toString();
            if (kind.isEmpty()) kind = o.value(QStringLiteral("Type")).toString();
            for (const QString &k : {QStringLiteral("Contacts"), QStringLiteral("Coil"),
                                     QStringLiteral("Insn")}) {
                const QJsonValue v = o.value(k);
                if (!v.isObject()) continue;
                const QString nm = v.toObject().value(QStringLiteral("Name")).toString();
                if (!nm.isEmpty()) { kind += QStringLiteral(" ") + nm; break; }
            }
        }
        labels->append(QObject::tr("元件 %1%2").arg(i)
                           .arg(kind.isEmpty() ? QString() : QStringLiteral(" · ") + kind));
    }
}

int RungElementCount(const QJsonValue &rung)
{
    if(!rung.isObject()) return 0;
    const QJsonValue leafs = rung.toObject().value(QStringLiteral("Leafs"));
    return leafs.isArray() ? leafs.toArray().size() : 0;
}

QString RungLabel(const QJsonValue &rung, int index)
{
    QString name;
    if(rung.isObject())
        name = rung.toObject().value(QStringLiteral("RungName")).toString();
    QString label = QStringLiteral("%1. %2 个元件").arg(index + 1).arg(RungElementCount(rung));
    if(!name.isEmpty()) label += QStringLiteral(" · ") + name;
    return label;
}

// 形参叫 pick 不叫 slots：Qt 把 slots 定义成关键字宏（public），一叫它声明就散。
QJsonArray MergeProgram(const QJsonArray &left, const QJsonArray &right,
                        const std::vector<diffcore::VirtualSlot> &pick)
{
    QJsonArray out;
    for(const diffcore::VirtualSlot &s : pick) {
        if(s.left >= 0 && s.left < left.size()) {
            out.append(left.at(s.left));
            continue;
        }
        if(s.right >= 0 && s.right < right.size()) out.append(right.at(s.right));
    }
    return out;
}

}  // namespace lddiff
