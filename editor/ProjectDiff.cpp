#include "ProjectDiff.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include <iomanip>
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

std::string FmtDouble(double v)
{
    std::ostringstream os;
    os << std::setprecision(12) << v;
    return os.str();
}

std::string JoinCsv(const std::vector<std::string> &items)
{
    std::string out;
    for(std::size_t i = 0; i < items.size(); ++i) {
        if(i > 0) out += ",";
        out += items[i];
    }
    return out;
}

// Flatten a JSON object/array into deterministic "path=value" diff keys so
// project-level config objects (tasks, libraries, symbols, devices, visu, etc.)
// produce readable, line-level drill-down diffs in DiffView.
void FlattenJsonKeys(const nlohmann::json &j, const std::string &prefix,
                     std::vector<std::string> &out)
{
    if(j.is_object()) {
        if(j.empty() && !prefix.empty()) {
            out.push_back("J:" + prefix + "={}");
            return;
        }
        for(auto it = j.begin(); it != j.end(); ++it) {
            const std::string p = prefix.empty() ? it.key() : (prefix + "." + it.key());
            FlattenJsonKeys(it.value(), p, out);
        }
        return;
    }
    if(j.is_array()) {
        if(j.empty()) {
            if(!prefix.empty()) out.push_back("J:" + prefix + "=[]");
            return;
        }
        for(std::size_t i = 0; i < j.size(); ++i) {
            const std::string p = prefix + "[" + std::to_string(i) + "]";
            FlattenJsonKeys(j[i], p, out);
        }
        return;
    }
    out.push_back("J:" + prefix + "=" + j.dump());
}

// ---- Alarm Configuration Diff Tree (CODESYS AlarmConfigurationEditors/Compare) ----

std::vector<std::string> KeysOfAlarmClass(const ladderapp::AlarmClassDef &c)
{
    std::vector<std::string> keys;
    keys.push_back("AC:Priority=" + std::to_string(c.priority));
    keys.push_back(std::string("AC:Archiving=") + (c.archiving ? "true" : "false"));
    keys.push_back(std::string("AC:AcknowledgeMethod=") + ladderapp::AlarmAckMethodName(c.ack));
    keys.push_back(std::string("AC:AcknowledgeSeparately=") +
                   (c.acknowledgeSeparately ? "true" : "false"));
    if(!c.minAckGroup.empty())
        keys.push_back("AC:MinAckGroup=" + c.minAckGroup);
    for(std::size_t i = 0; i < c.notificationActions.size(); ++i) {
        const auto &act = c.notificationActions[i];
        const std::string p = "AC:NotificationAction[" + std::to_string(i) + "].";
        keys.push_back(p + "Transitions=" + JoinCsv(act.transitions));
        if(!act.deactivation.empty())
            keys.push_back(p + "Deactivation=" + act.deactivation);
        keys.push_back(p + "Executable=" + act.type + ":" + act.target +
                       (act.value.empty() ? std::string() : ("=" + act.value)));
    }
    for(const auto &opt : c.displayOptions) {
        const std::string p = "AC:DisplayOptions." + opt.state + ".";
        if(!opt.fontName.empty() || opt.fontSize != 0 || opt.bold || opt.italic) {
            keys.push_back(p + "Font=" + opt.fontName + "/" + std::to_string(opt.fontSize) +
                           (opt.bold ? "/B" : "") + (opt.italic ? "/I" : ""));
        }
        if(!opt.fgColor.empty() || !opt.bgColor.empty())
            keys.push_back(p + "Color=fg:" + opt.fgColor + ",bg:" + opt.bgColor);
        if(!opt.bitmap.empty() || opt.transparent || !opt.transparentColor.empty()) {
            keys.push_back(p + "Bitmap=" + opt.bitmap +
                           (opt.transparent ? (",transparent:" + opt.transparentColor) : ""));
        }
    }
    return keys;
}

void AppendAlarmDefKeys(const ladderapp::AlarmDef &a, std::vector<std::string> &keys)
{
    const std::string p = "AG:Alarm." + a.name + ".";
    keys.push_back(p + "Enabled=" + (a.enabled ? "true" : "false"));
    std::string obs = std::string(ladderapp::AlarmKindName(a.kind)) + "(var=" + a.var;
    if(a.kind == ladderapp::AlarmKind::Above || a.kind == ladderapp::AlarmKind::Below ||
       a.kind == ladderapp::AlarmKind::InArea || a.kind == ladderapp::AlarmKind::OutOfArea) {
        obs += ",limit=" + a.limitOp + FmtDouble(a.limit);
        if(a.kind == ladderapp::AlarmKind::InArea || a.kind == ladderapp::AlarmKind::OutOfArea)
            obs += ",high=" + a.limitHighOp + FmtDouble(a.limitHigh);
        if(a.deadband != 0.0) obs += ",deadband=" + FmtDouble(a.deadband);
    }
    if(a.delayMs != 0) obs += ",delay=" + std::to_string(a.delayMs) + "ms";
    obs += ")";
    keys.push_back(p + "Observation=" + obs);
    if(!a.deactivation.empty())
        keys.push_back(p + "Deactivation=" + a.deactivation);
    keys.push_back(p + "AlarmClass=" + a.className);
    if(a.minPendingTimeMs != 0)
        keys.push_back(p + "MinPendingTime=" + std::to_string(a.minPendingTimeMs) + "ms");
    if(!a.latchVars.empty())
        keys.push_back(p + "LatchVars=" + JoinCsv(a.latchVars));
    if(!a.higherPrioName.empty())
        keys.push_back(p + "HigherPrioAlarm=" + a.higherPrioName);
    if(!a.message.empty())
        keys.push_back(p + "Message=" + a.message);
}

void AppendTextListKeys(const ladderapp::AlarmTextList &tl, const std::string &prefix,
                        std::vector<std::string> &keys)
{
    if(tl.IsDefault()) return;
    keys.push_back(prefix + "DefaultLanguage=" + tl.defaultLanguage);
    if(!tl.languages.empty())
        keys.push_back(prefix + "Languages=" + JoinCsv(tl.languages));
    for(const auto &row : tl.rows) {
        std::string val = row.text;
        for(std::size_t i = 0; i < row.texts.size(); ++i) {
            const std::string lang = i < tl.languages.size() ? tl.languages[i] : std::to_string(i);
            val += " | " + lang + "=" + row.texts[i];
        }
        keys.push_back(prefix + "Row." + row.id + "=" + val);
    }
}

std::vector<std::string> KeysOfAlarmGroup(const ladderapp::AlarmGroupDef &g)
{
    std::vector<std::string> keys;
    keys.push_back("AG:TextList=" + (g.textListName.empty() ? std::string("(embedded)") : g.textListName));
    keys.push_back("AG:AlarmStorage=" + (g.storageName.empty() ? std::string("(default)") : g.storageName));
    if(!g.deactivation.empty())
        keys.push_back("AG:Deactivation=" + g.deactivation);
    AppendTextListKeys(g.textList, "AG:TextList.", keys);
    for(const auto &a : g.alarms) AppendAlarmDefKeys(a, keys);
    return keys;
}

std::vector<std::string> KeysOfAlarmStorage(const ladderapp::AlarmStorageConfig &s)
{
    std::vector<std::string> keys;
    if(!s.path.empty()) keys.push_back("AS:Path=" + s.path);
    if(!s.subdirectory.empty()) keys.push_back("AS:Subdirectory=" + s.subdirectory);
    std::string fl = ladderapp::AlarmStorageLimitName(s.limit);
    if(s.limit == ladderapp::AlarmStorageLimit::Count)
        fl += ":" + std::to_string(s.count);
    else if(s.limit == ladderapp::AlarmStorageLimit::Size)
        fl += ":" + std::to_string(s.sizeKb) + "KB";
    keys.push_back("AS:FileLimit=" + fl);
    keys.push_back(std::string("AS:StopWhenFull=") + (s.stopWhenFull ? "true" : "false"));
    return keys;
}

}  // namespace

std::vector<Entry> EntriesOf(const ladderapp::ProjectDoc &doc,
                             bool ignoreComments, bool ignoreWhitespace)
{
    std::vector<Entry> out;
    out.reserve(doc.pous.size());

    // 1) POUs (LD / SFC / FBD / CFC / ST / IL / IR)
    for(const ladderapp::PouDoc &p : doc.pous) {
        Entry e;
        e.name = p.name;
        e.lang = ladderapp::PouLangName(p.language);
        e.keys = KeysOfPou(p, ignoreComments, ignoreWhitespace);
        out.push_back(std::move(e));
    }

    // 2) Global variables (GVL), Data Types (DUT), Configuration text
    if(!doc.globals.empty()) {
        Entry e;
        e.name = "[GVL] Globals";
        e.lang = "gvl";
        for(const auto &v : doc.globals) {
            std::string line = v.name + " : " + v.type;
            if(!v.address.empty()) line += " AT " + v.address;
            if(!v.initText.empty()) line += " := " + v.initText;
            else if(v.init != 0) line += " := " + std::to_string(v.init);
            if(v.retain) line += " [RETAIN]";
            if(v.persistent) line += " [PERSISTENT]";
            if(v.constant) line += " [CONST]";
            if(!ignoreComments && !v.comment.empty()) line += " // " + v.comment;
            if(ignoreWhitespace) line = CollapseWs(line);
            e.keys.push_back("G:" + line);
        }
        out.push_back(std::move(e));
    }
    if(!doc.stTypes.empty()) {
        Entry e;
        e.name = "[DUT] Types";
        e.lang = "dut";
        e.keys = TextKeys(doc.stTypes, ignoreWhitespace);
        out.push_back(std::move(e));
    }
    if(!doc.configText.empty()) {
        Entry e;
        e.name = "[Config] Configuration";
        e.lang = "cfg";
        e.keys = TextKeys(doc.configText, ignoreWhitespace);
        out.push_back(std::move(e));
    }

    // 3) Alarm Configuration Diff Tree (Classes / Groups / Storages / TextLists)
    if(!doc.alarms.IsDefault()) {
        const auto &classes = ladderapp::EffectiveAlarmClasses(doc.alarms);
        for(const auto &c : classes) {
            Entry e;
            e.name = "[AlarmClass] " + c.name;
            e.lang = "alarm_class";
            e.keys = KeysOfAlarmClass(c);
            out.push_back(std::move(e));
        }
        for(const auto &g : doc.alarms.groups) {
            Entry e;
            e.name = "[AlarmGroup] " + g.name;
            e.lang = "alarm_group";
            e.keys = KeysOfAlarmGroup(g);
            out.push_back(std::move(e));
        }
        if(!doc.alarms.ungrouped.empty()) {
            Entry e;
            e.name = "[AlarmGroup] (Ungrouped)";
            e.lang = "alarm_group";
            for(const auto &a : doc.alarms.ungrouped) AppendAlarmDefKeys(a, e.keys);
            out.push_back(std::move(e));
        }
        if(!doc.alarms.storage.IsDefault()) {
            Entry e;
            e.name = "[AlarmStorage] (Default)";
            e.lang = "alarm_storage";
            e.keys = KeysOfAlarmStorage(doc.alarms.storage);
            out.push_back(std::move(e));
        }
        for(const auto &st : doc.alarms.storages) {
            Entry e;
            e.name = "[AlarmStorage] " + st.name;
            e.lang = "alarm_storage";
            e.keys = KeysOfAlarmStorage(st.config);
            out.push_back(std::move(e));
        }
        for(const auto &tl : doc.alarms.textLists) {
            Entry e;
            e.name = "[AlarmTextList] " + tl.name;
            e.lang = "alarm_textlist";
            AppendTextListKeys(tl.list, "ATL:", e.keys);
            out.push_back(std::move(e));
        }
    }

    // 4) Other project-level objects (Tasks, Libraries, Symbols, Devices, Visualizations,
    //    Recipes, Traces, Hardware/IO/Network/Memory/LocalHSIO) — emitted sparsely from
    //    canonical ProjectDoc::ToJson() so default/empty sections add zero noise.
    const bool hasExtra =
        !doc.tasks.empty() || !doc.libraries.empty() || !doc.symbols.IsDefault() ||
        !doc.devices.empty() || !doc.recipes.IsDefault() || !doc.visualizations.IsDefault() ||
        !doc.traces.empty() || !doc.localHsio.IsDefault();
    static const nlohmann::json kDefaultJson = ladderapp::ProjectDoc{}.ToJson();
    const nlohmann::json j = doc.ToJson();

    if(j.contains("tasks") && j["tasks"].is_array()) {
        for(const auto &t : j["tasks"]) {
            Entry e;
            e.name = "[Task] " + t.value("name", std::string("(unnamed)"));
            e.lang = "task";
            FlattenJsonKeys(t, "", e.keys);
            out.push_back(std::move(e));
        }
    }
    if(j.contains("libraries") && j["libraries"].is_array()) {
        for(const auto &lib : j["libraries"]) {
            Entry e;
            e.name = "[Library] " + lib.value("name", std::string("(unnamed)"));
            e.lang = "lib";
            FlattenJsonKeys(lib, "", e.keys);
            out.push_back(std::move(e));
        }
    }
    if(!doc.symbols.IsDefault() && j.contains("symbols")) {
        Entry e;
        e.name = "[Symbols] SymbolConfig";
        e.lang = "sym";
        FlattenJsonKeys(j["symbols"], "", e.keys);
        out.push_back(std::move(e));
    }
    if(!doc.devices.empty() && j.contains("devices") && j["devices"].is_array()) {
        for(const auto &d : j["devices"]) {
            Entry e;
            e.name = "[Device] " + d.value("name", std::string("(unnamed)"));
            e.lang = "dev";
            FlattenJsonKeys(d, "", e.keys);
            out.push_back(std::move(e));
        }
    }
    if(!doc.visualizations.IsDefault()) {
        if(j.contains("visualizations") && j["visualizations"].is_array()) {
            for(const auto &page : j["visualizations"]) {
                Entry e;
                e.name = "[Visu] " + page.value("name", std::string("(unnamed)"));
                e.lang = "visu";
                FlattenJsonKeys(page, "", e.keys);
                out.push_back(std::move(e));
            }
        }
        if(j.contains("visuImages") && j["visuImages"].is_array() && !j["visuImages"].empty()) {
            Entry e;
            e.name = "[VisuImages] ImagePool";
            e.lang = "visu";
            FlattenJsonKeys(j["visuImages"], "", e.keys);
            out.push_back(std::move(e));
        }
    }
    if(!doc.recipes.IsDefault() && j.contains("recipes")) {
        Entry e;
        e.name = "[Recipes] RecipeManager";
        e.lang = "recipe";
        FlattenJsonKeys(j["recipes"], "", e.keys);
        out.push_back(std::move(e));
    }
    if(!doc.traces.empty() && j.contains("traces") && j["traces"].is_array()) {
        for(const auto &tr : j["traces"]) {
            Entry e;
            e.name = "[Trace] " + tr.value("name", std::string("(unnamed)"));
            e.lang = "trace";
            FlattenJsonKeys(tr, "", e.keys);
            out.push_back(std::move(e));
        }
    }
    auto emitIfChanged = [&](const char *jsonKey, const char *title, const char *langTag) {
        if(!j.contains(jsonKey)) return;
        const bool sameAsDef = kDefaultJson.contains(jsonKey) && (j[jsonKey] == kDefaultJson[jsonKey]);
        if(sameAsDef) return;
        Entry e;
        e.name = title;
        e.lang = langTag;
        FlattenJsonKeys(j[jsonKey], "", e.keys);
        out.push_back(std::move(e));
    };
    (void)hasExtra;
    emitIfChanged("ethercat", "[Hardware] EtherCAT", "hw");
    emitIfChanged("io", "[Hardware] IO", "hw");
    emitIfChanged("network", "[Hardware] Network", "hw");
    emitIfChanged("memory", "[Hardware] Memory", "hw");
    emitIfChanged("localHsio", "[Hardware] LocalHSIO", "hw");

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
