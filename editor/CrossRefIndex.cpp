#include "CrossRefIndex.h"

#include <QHash>
#include <QObject>
#include <QStringList>
#include <QString>
#include <algorithm>

#include "VarScope.h"
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/StDecl.hpp"
#include "ladderapp/iec/CfcModel.hpp"

namespace {

struct DeclKey {
    QString name;    // 声明处的拼写
    QString type;
    QString owner;   // "全局" 或 POU 名
};

using DeclMap = QHash<QString, DeclKey>;   // 小写名 -> 声明
using LocalMap = QHash<QString, DeclMap>;  // POU 名 -> 它的局部声明

// LD 叶子里带操作数的键。刻意白名单：叶子里还有 Comment/Pou/Str 这些字符串，
// 按"长得像标识符就算引用"会把它们误收进来。
// 名单要跟着 circuit.cpp 的存盘分支走 —— 少一个键，"查找用法"就少一整类引用而
// 且不报错（RANGE 的 Max/Min/Base/Op、RS 的 Set/Reset/Q、定时器整定值 Delay、
// 计数器上限 Max、LUT 的 Index、伺服五个实参、以及 ENO 引出位都曾漏在表外）。
// ST_CALL 的 Mapping 不在此列：它是 "形参=实参,…" 串，要单独只取等号右边。
const char* const kLdOperandKeys[] = {
    "Name", "Src", "Dest", "Op1", "Op2", "Instance",
    "Max", "Min", "Base", "Op",
    "Set", "Reset", "Q",
    "Delay", "Index",
    "Position", "Speed", "Acc", "Dec", "Abs",
    "ENO",
};

QString Ld(const std::string& s) { return QString::fromStdString(s); }

// 一行摘录：去两端空白并截到 90 字符（整行塞进列里会撑爆表宽）
QString ExcerptOf(const QString& line)
{
    const QString t = line.trimmed();
    return t.size() <= 90 ? t : t.left(87) + QStringLiteral("…");
}

// 按 IEC 作用域认领一处引用：先看所在 POU 的局部声明（同名时局部遮蔽全局），
// 再看全局。认领不到 = 不是变量引用（类型名/关键字/未声明的名字）。
bool ResolveDecl(const QString& pouLower, const QString& low, const DeclMap& globals,
                 const LocalMap& locals, DeclKey* out)
{
    const auto lit = locals.constFind(pouLower);
    if (lit != locals.constEnd()) {
        const DeclMap& own = lit.value();
        const auto mit = own.constFind(low);
        if (mit != own.constEnd()) { *out = mit.value(); return true; }
    }
    const auto git = globals.constFind(low);
    if (git == globals.constEnd()) return false;
    *out = git.value();
    return true;
}

// 声明索引：全局 + 每个 POU 的局部。ST/IL 的声明写在源码里，其余语言的接口本来就
// 在变量表里（那个 POU 没有源码声明段）—— 与 refreshStSupport 同一判据。
void CollectDecls(const ladderapp::ProjectDoc& doc, DeclMap& globals, LocalMap& locals)
{
    for (const auto& g : doc.globals) {
        const QString n = Ld(g.name);
        globals.insert(n.toLower(), DeclKey{n, Ld(g.type), QObject::tr("全局")});
    }
    for (const auto& p : doc.pous) {
        const QString pou = Ld(p.name);
        // 键一律小写（IEC 标识符不区分大小写），查询侧也是小写 —— 用原名做键的话
        // 局部声明一条都认领不到，同名遮蔽全局的规则直接失效
        DeclMap& own = locals[pou.toLower()];
        auto push = [&own, &pou](const ladderapp::VarDecl& v) {
            const QString n = Ld(v.name);
            if (n.isEmpty()) return;
            own.insert(n.toLower(), DeclKey{n, Ld(v.type), pou});
        };
        if (p.language == ladderapp::PouLanguage::St ||
            p.language == ladderapp::PouLanguage::Il) {
            for (const auto& v : ladderapp::ParseStDecls(p.text).vars) push(v);
        }
        for (const auto& v : p.vars) push(v);
    }
}

// 图形语言的公共收口：一段操作数文本里挑出"已声明变量"的标识符，逐个按作用域认领。
// 文本语言不走这里，它们能给行号。
void AddOperandRefs(const QString& text, bool ilLike, const VarScope& scope,
                    const QString& pou, const QString& lang, const QString& where,
                    const DeclMap& globals, const LocalMap& locals,
                    QVector<CrossRefHit>* out)
{
    if (text.trimmed().isEmpty()) return;
    const auto refs = ilLike ? scope.ScanIlRefs(text) : scope.ScanStRefs(text);
    const QString pouLower = pou.toLower();
    for (const auto& r : refs) {
        DeclKey d;
        if (!ResolveDecl(pouLower, r.text.toLower(), globals, locals, &d)) continue;
        out->push_back(CrossRefHit{d.name, d.type, d.owner, pou, lang, where,
                                   -1, -1, ExcerptOf(text)});
    }
}

// LD：递归走叶子（并联支路会嵌套 "Leafs"），只认操作数键。
// path = 给人看的定位文本；machine = 给跳转用的容器下标链（"2"、"2.0"），
// 下标语义与梯形图 JSON 的 Leafs[j] 一致 —— 画布侧按同一套下标定位
//（见 Circuit::SelectElementByPath），两边不需要各自维护"第几个元件"的约定。
void WalkLdLeaf(const nlohmann::json& leaf, const QString& path, const QString& machine,
                const VarScope& scope, const QString& pou, const DeclMap& globals,
                const LocalMap& locals, QVector<CrossRefHit>* out)
{
    if (!leaf.is_object()) return;
    for (const auto& kv : leaf.items()) {
        const QString key = Ld(kv.key());
        for (const char* k : kLdOperandKeys) {
            if (key == QLatin1String(k) && kv.value().is_string()) {
                const int first = out->size();
                AddOperandRefs(Ld(kv.value().get<std::string>()), false, scope, pou,
                               QStringLiteral("LD"), path, globals, locals, out);
                // 这一轮新增的命中共用同一个机器路径（同一个元件里的多个操作数）
                for (int i = first; i < out->size(); ++i)
                    (*out)[i].ldPath = machine;
                break;
            }
        }
        if (key == QLatin1String("Mapping") && kv.value().is_string()) {
            // ST_CALL 的实参表是 "形参=实参,形参=实参" 一串：形参是功能块接口上的
            // 名字（IN/OUT/Q1…），不在工程变量空间里，整串去扫会把它们当成引用。
            const QString text = Ld(kv.value().get<std::string>());
            const int first = out->size();
            for (const QString& pair : text.split(',', Qt::SkipEmptyParts)) {
                const int eq = pair.indexOf('=');
                if (eq <= 0) continue;
                AddOperandRefs(pair.mid(eq + 1), false, scope, pou,
                               QStringLiteral("LD"), path, globals, locals, out);
            }
            for (int i = first; i < out->size(); ++i)
                (*out)[i].ldPath = machine;
        }
        if (kv.value().is_object()) {
            WalkLdLeaf(kv.value(), path, machine, scope, pou, globals, locals, out);
        } else if (kv.value().is_array()) {
            // 嵌套支路：路径带上支程序号，否则同一梯级里的并联元件会混成一条
            const bool branch = (key == QLatin1String("Leafs"));
            int idx = 0;
            for (const auto& x : kv.value()) {
                ++idx;
                const QString next =
                    branch ? path + QStringLiteral("·") +
                                 QObject::tr("支路 %1").arg(idx)
                           : path;
                const QString nextMachine =
                    branch ? machine + QStringLiteral(".") + QString::number(idx - 1)
                           : machine;
                WalkLdLeaf(x, next, nextMachine, scope, pou, globals, locals, out);
            }
        }
    }
}

}  // namespace

QVector<CrossRefHit> BuildCrossIndex(const ladderapp::ProjectDoc& doc,
                                     const VarScope& scope)
{
    QVector<CrossRefHit> hits;
    DeclMap globals;
    LocalMap locals;
    CollectDecls(doc, globals, locals);

    for (const auto& p : doc.pous) {
        const QString pou = Ld(p.name);
        const QString pouLower = pou.toLower();
        switch (p.language) {
        case ladderapp::PouLanguage::St:
        case ladderapp::PouLanguage::Il: {
            const bool ilLike = (p.language == ladderapp::PouLanguage::Il);
            const QString text = Ld(p.text);
            const QStringList lines = text.split(QLatin1Char('\n'));
            const auto refs = ilLike ? scope.ScanIlRefs(text) : scope.ScanStRefs(text);
            for (const auto& r : refs) {
                DeclKey d;
                if (!ResolveDecl(pouLower, r.text.toLower(), globals, locals, &d))
                    continue;
                const QString excerpt =
                    (r.line >= 0 && r.line < lines.size()) ? ExcerptOf(lines[r.line])
                                                           : QString();
                hits.push_back(CrossRefHit{d.name, d.type, d.owner, pou,
                                           ilLike ? QStringLiteral("IL")
                                                  : QStringLiteral("ST"),
                                           QString(), r.line + 1, r.col + 1, excerpt});
            }
            break;
        }
        case ladderapp::PouLanguage::Ld: {
            if (!p.ladder.is_object() || !p.ladder.contains("Program")) break;
            const auto& rungs = p.ladder.at("Program");
            if (!rungs.is_array()) break;
            for (size_t r = 0; r < rungs.size(); ++r) {
                if (!rungs[r].is_object() || !rungs[r].contains("Leafs")) continue;
                const auto& leaves = rungs[r].at("Leafs");
                if (!leaves.is_array()) continue;
                for (size_t j = 0; j < leaves.size(); ++j) {
                    const int first = hits.size();
                    WalkLdLeaf(leaves[j],
                               QObject::tr("梯级 %1 · 元件 %2").arg(r + 1).arg(j + 1),
                               QString::number(j),   // 机器路径：梯级里的容器下标链
                               scope, pou, globals, locals, &hits);
                    // 梯级号只有这一层知道（递归里只跟着容器下标走）
                    for (int k = first; k < hits.size(); ++k)
                        hits[k].rung = static_cast<int>(r);
                }
            }
            break;
        }
        case ladderapp::PouLanguage::Fbd: {
            if (!p.fbd.is_object() || !p.fbd.contains("nodes")) break;
            const auto& nodes = p.fbd.at("nodes");
            if (!nodes.is_array()) break;
            for (const auto& n : nodes) {
                if (!n.is_object()) continue;
                const QString kind = Ld(n.value("kind", std::string()));
                const QString id = Ld(n.value("id", std::string()));
                const QString label = Ld(n.value("label", std::string()));
                if (kind == QStringLiteral("var") || kind == QStringLiteral("out")) {
                    AddOperandRefs(label, false, scope, pou, QStringLiteral("FBD"),
                                   QObject::tr("节点 %1").arg(id), globals, locals,
                                   &hits);
                } else if (kind == QStringLiteral("block") && !label.isEmpty()) {
                    // 块上的实例名本身就是个变量（FB 实例），计入
                    AddOperandRefs(label, false, scope, pou, QStringLiteral("FBD"),
                                   QObject::tr("节点 %1 · 实例名").arg(id), globals,
                                   locals, &hits);
                }
            }
            break;
        }
        case ladderapp::PouLanguage::Sfc: {
            if (!p.sfc.is_object()) break;
            if (p.sfc.contains("transitions") && p.sfc.at("transitions").is_array()) {
                for (const auto& t : p.sfc.at("transitions")) {
                    if (!t.is_object()) continue;
                    AddOperandRefs(Ld(t.value("condition", std::string())), false, scope,
                                   pou, QStringLiteral("SFC"),
                                   QObject::tr("转换 %1 条件")
                                       .arg(Ld(t.value("id", std::string()))),
                                   globals, locals, &hits);
                }
            }
            if (p.sfc.contains("actions") && p.sfc.at("actions").is_array()) {
                for (const auto& a : p.sfc.at("actions")) {
                    if (!a.is_object()) continue;
                    const QString lang = Ld(a.value("lang", std::string("ST")));
                    AddOperandRefs(Ld(a.value("body", std::string())),
                                   lang.compare(QLatin1String("IL"),
                                                Qt::CaseInsensitive) == 0,
                                   scope, pou, QStringLiteral("SFC"),
                                   QObject::tr("动作 %1")
                                       .arg(Ld(a.value("name", std::string()))),
                                   globals, locals, &hits);
                }
            }
            break;
        }
        case ladderapp::PouLanguage::Ir:
            // IR 级库 POU：没有源码可供交叉引用扫描
            break;
        case ladderapp::PouLanguage::Cfc: {
            // 变量引用只住在两个槽里：输入/输出元件的名字槽（表达式 / 赋值目标）、
            // 盒的实例名槽（FB 实例变量）。引脚标签是形参名、网标名是网络标识、
            // 选择器/构造器的文本是成员名 —— 都不算引用（与 renameVariable 的
            // RewriteCfcJsonVarRefs 同一张口径表）。
            ladderapp::CfcGraph g;
            std::string jerr;
            if (!ladderapp::CfcFromJson(p.cfc, g, jerr)) break;
            for (const auto& e : g.items) {
                if (e.kind == ladderapp::cfc::Input || e.kind == ladderapp::cfc::Output) {
                    AddOperandRefs(Ld(e.name()), false, scope, pou, QStringLiteral("CFC"),
                                   QObject::tr("元件 %1").arg(e.id), globals, locals, &hits);
                } else if (e.kind == ladderapp::cfc::Box) {
                    const std::string inst = e.instance();
                    if (!inst.empty())
                        AddOperandRefs(Ld(inst), false, scope, pou, QStringLiteral("CFC"),
                                       QObject::tr("元件 %1 · 实例名").arg(e.id), globals,
                                       locals, &hits);
                }
            }
            break;
        }
        }
    }

    std::sort(hits.begin(), hits.end(),
              [](const CrossRefHit& a, const CrossRefHit& b) {
                  const int c = a.var.compare(b.var, Qt::CaseInsensitive);
                  if (c != 0) return c < 0;
                  if (a.pou != b.pou) return a.pou < b.pou;
                  // 同 POU 内按行；-1（图形语言）排在最前，读作"未定位"
                  if (a.line != b.line) return a.line < b.line;
                  return a.where < b.where;
              });
    return hits;
}
