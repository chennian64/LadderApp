// ST 声明块双向转换器。规范文本形态见 StDecl.hpp。
#include "ladderapp/common/StDecl.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <map>
#include <set>

namespace ladderapp {
namespace {

std::string Trim(const std::string& s)
{
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

char Upch(char c) { return static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }

std::string Upper(const std::string& s)
{
    std::string r = s;
    for (char& c : r) c = Upch(c);
    return r;
}

bool IsNameChar(char c)
{
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

// 一个标识符（大小写不敏感）比较
bool WordIs(const std::string& s, const char* w) { return Upper(s) == w; }

// 取字符串开头的标识符；没有则返回空
std::string HeadWord(const std::string& s)
{
    size_t i = 0;
    while (i < s.size() && (std::isspace(static_cast<unsigned char>(s[i])))) ++i;
    size_t j = i;
    while (j < s.size() && IsNameChar(s[j])) ++j;
    return s.substr(i, j - i);
}

// 去掉行内注释并回收注释文字；(* *) 允许跨行，靠 inBlock 串联。
// 字符串初值里的 "//" 与 "(*" 是数据不是注释（如 'http://…'），扫描必须感知
// 引号：'…' 内 $' 是转义引号、'' 是翻倍引号，均不结束字符串。引号状态按行
// 重置——声明表不使用跨行字符串，未闭合引号最多影响本行，不会像 inBlock
// 那样吞掉后续声明。
struct LineScan { std::string code; std::string comment; };

LineScan ScanLine(const std::string& line, bool& inBlock)
{
    LineScan out;
    bool inStr = false, inWStr = false;
    for (size_t i = 0; i < line.size();) {
        if (inBlock) {
            const size_t e = line.find("*)", i);
            if (e == std::string::npos) { out.comment += line.substr(i); break; }
            out.comment += line.substr(i, e - i);
            inBlock = false;
            i = e + 2;
            continue;
        }
        const char c = line[i];
        if (inStr || inWStr) {
            const char q = inStr ? '\'' : '"';
            out.code += line[i++];
            if (inStr && c == '$' && i < line.size()) {
                out.code += line[i++];   // $ 转义：$' 不结束字符串
                continue;
            }
            if (c == q) {
                if (i < line.size() && line[i] == q) out.code += line[i++]; // ''/""
                else inStr = inWStr = false;
            }
            continue;
        }
        if (c == '\'') { inStr = true; out.code += line[i++]; continue; }
        if (c == '"') { inWStr = true; out.code += line[i++]; continue; }
        if (line.compare(i, 2, "(*") == 0) { inBlock = true; i += 2; continue; }
        if (line.compare(i, 2, "//") == 0) { out.comment += line.substr(i + 2); break; }
        out.code += line[i++];
    }
    out.comment = Trim(out.comment);
    return out;
}

// 整数初值判定：纯数字（可带符号/0x）才算，数组/字符串/枚举初值留文本
bool ParseIntText(const std::string& s, long long& out)
{
    const std::string t = Trim(s);
    if (t.empty()) return false;
    errno = 0;
    char* end = nullptr;
    const long long v = std::strtoll(t.c_str(), &end, 0);
    if (errno != 0 || end == nullptr) return false;
    while (*end && std::isspace(static_cast<unsigned char>(*end))) ++end;
    if (*end != '\0') return false;
    out = v;
    return true;
}

// 拆解 "{attribute 'xxx'}"：取出 xxx；不是这个形态返回 false
bool ParsePragma(const std::string& code, std::string& attr, std::string& rest)
{
    const std::string t = Trim(code);
    if (t.empty() || t.front() != '{') return false;
    const size_t close = t.find('}');
    if (close == std::string::npos) return false;
    rest = t.substr(close + 1);
    const size_t q1 = t.find('\'');
    const size_t q2 = t.rfind('\'');
    if (q1 == std::string::npos || q2 <= q1) return false;
    attr = Trim(t.substr(q1 + 1, q2 - q1 - 1));
    return true;
}

struct SectionFlags {
    bool retain = false;
    bool persistent = false;   // IEC 第 3 版：掉电保持 + 跨下载/冷复位保留
    bool constant = false;
};

// s 里是否有引号外的分号（引号内的分号是数据，如 'x;y' 初值）
bool HasSemicolonOutsideQuotes(const std::string& s)
{
    bool inStr = false, inWStr = false;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (inStr || inWStr) {
            const char q = inStr ? '\'' : '"';
            if (c == q) inStr = inWStr = false;
            else if (inStr && c == '$') ++i;   // $ 转义
            continue;
        }
        if (c == '\'') { inStr = true; continue; }
        if (c == '"')  { inWStr = true; continue; }
        if (c == ';') return true;
    }
    return false;
}

// 单条声明行："a[, b] [AT %MW100] : type [:= init]"（分号已由调用方剥掉）
// 失败返回 false，调用方按原始行保留
bool ParseOneDecl(const std::string& code, const std::string& comment,
                  const std::string& cls, const SectionFlags& sec,
                  const std::vector<std::string>& pragmas,
                  std::vector<VarDecl>& out)
{
    std::string t = Trim(code);
    while (!t.empty() && t.back() == ';') t.pop_back();
    const size_t colon = t.find(':');
    if (colon == std::string::npos || colon == 0) return false;

    std::string lhs = Trim(t.substr(0, colon));
    std::string rhs = Trim(t.substr(colon + 1));
    if (rhs.empty()) return false;

    std::string type = rhs, init;
    const size_t assign = rhs.find(":=");
    if (assign != std::string::npos) {
        type = Trim(rhs.substr(0, assign));
        init = Trim(rhs.substr(assign + 2));
    }
    // 语句切分（SplitStmts）已按分号做过；这里再见到引号外的分号说明这行
    // 不是一条干净的声明（如老式 "x := 1; END_VAR" 残渣）
    if (type.empty() || HasSemicolonOutsideQuotes(type)) return false;
    if (HasSemicolonOutsideQuotes(init)) return false;

    std::string address;
    const std::string lu = Upper(lhs);
    const size_t at = lu.find(" AT ");
    if (at != std::string::npos) {
        address = Trim(lhs.substr(at + 4));
        lhs = Trim(lhs.substr(0, at));
        if (address.empty()) return false;
    }

    std::vector<std::string> names;
    for (size_t p = 0;;) {
        const size_t comma = lhs.find(',', p);
        const std::string n = Trim(lhs.substr(
            p, comma == std::string::npos ? std::string::npos : comma - p));
        if (n.empty() || !(std::isalpha(static_cast<unsigned char>(n[0])) || n[0] == '_'))
            return false;
        for (char c : n) if (!IsNameChar(c)) return false;
        names.push_back(n);
        if (comma == std::string::npos) break;
        p = comma + 1;
    }
    // 直接地址属于单个变量；多名字行带地址无法可逆表达
    if (names.size() > 1 && !address.empty()) return false;

    SectionFlags f = sec;
    std::string access, attrs;
    for (const std::string& p : pragmas) {
        if (WordIs(p, "RETAIN"))               f.retain = true;
        else if (WordIs(p, "PERSISTENT"))      f.persistent = true;
        else if (WordIs(p, "CONSTANT"))        f.constant = true;
        else if (WordIs(p, "PUBLIC"))          access = "public";
        else if (WordIs(p, "PRIVATE"))         access = "private";
        else { if (!attrs.empty()) attrs += ","; attrs += p; }
    }

    long long num = 0;
    const bool isNum = ParseIntText(init, num);
    for (const std::string& n : names) {
        VarDecl d;
        d.name = n;
        d.type = type;
        d.cls = cls;
        d.init = isNum ? num : 0;
        d.initText = init;
        d.address = address;
        d.retain = f.retain;
        d.persistent = f.persistent;
        d.constant = f.constant;
        d.access = access;
        d.attrs = attrs;
        d.comment = comment;
        out.push_back(std::move(d));
    }
    return true;
}

// 段级默认在前、变量行 pragma 在后：ParseSymbolAttribute 按"后出现者覆盖"
// 取最后一个，正好让行内 pragma 覆盖段级默认。
std::vector<std::string> WithSectionDefaults(const std::vector<std::string>& defaults,
                                             const std::vector<std::string>& local)
{
    if (defaults.empty()) return local;
    std::vector<std::string> out = defaults;
    out.insert(out.end(), local.begin(), local.end());
    return out;
}

const char* const kClassOrder[] = {"VAR_INPUT", "VAR_OUTPUT", "VAR_IN_OUT",
                                   "VAR_TEMP", "VAR_GLOBAL", "VAR_EXTERNAL",
                                   "VAR_STAT", "VAR"};

// 按分号把一段声明文本切成一条或多条声明语句（引号里的分号是数据不是分隔符，
// 如 'a;b' 初值）；尾段没有分号也算一条。
std::vector<std::string> SplitStmts(const std::string& s)
{
    std::vector<std::string> out;
    std::string cur;
    bool inStr = false, inWStr = false;
    for (size_t i = 0; i < s.size(); ++i) {
        const char c = s[i];
        if (inStr || inWStr) {
            cur += c;
            const char q = inStr ? '\'' : '"';
            if (c == q) inStr = inWStr = false;
            else if (inStr && c == '$' && i + 1 < s.size()) cur += s[++i];
            continue;
        }
        if (c == '\'') { inStr = true; cur += c; continue; }
        if (c == '"')  { inWStr = true; cur += c; continue; }
        if (c == ';') {
            if (!Trim(cur).empty()) out.push_back(Trim(cur));
            cur.clear();
            continue;
        }
        cur += c;
    }
    if (!Trim(cur).empty()) out.push_back(Trim(cur));
    return out;
}

std::string PragmaLine(const std::string& attr)
{
    return "{attribute '" + attr + "'}";
}

} // namespace

std::string StClassKeyword(const std::string& cls)
{
    const std::string s = Upper(Trim(cls));
    if (s == "VAR_INPUT" || s == "INPUT")     return "VAR_INPUT";
    if (s == "VAR_OUTPUT" || s == "OUTPUT")   return "VAR_OUTPUT";
    if (s == "VAR_IN_OUT" || s == "IN_OUT")   return "VAR_IN_OUT";
    if (s == "VAR_TEMP"   || s == "TEMP")     return "VAR_TEMP";
    if (s == "VAR_GLOBAL" || s == "GLOBAL")   return "VAR_GLOBAL";
    if (s == "VAR_EXTERNAL" || s == "EXTERNAL") return "VAR_EXTERNAL";
    // 必须登记：漏了它，源码里的 VAR_STAT 段经"表格↔代码"往返会被静默改写成
    // VAR —— 语义虽近（都是实例内部状态），但那是数据被悄悄改了
    if (s == "VAR_STAT" || s == "STAT")        return "VAR_STAT";
    return "VAR";
}

bool StIsInterfaceClass(const std::string& cls)
{
    const std::string k = StClassKeyword(cls);
    return k == "VAR_INPUT" || k == "VAR_OUTPUT" || k == "VAR_IN_OUT";
}

StDeclParseResult ParseStDecls(const std::string& text)
{
    StDeclParseResult res;
    bool inBlock = false;
    std::string cls;                       // 当前段类别；空 = 不在声明段内
    SectionFlags sec;
    std::vector<std::string> pragmas;      // 攒着待配给下一条声明
    std::string pendingComment;            // 声明行之前的独立注释行

    std::vector<std::string> lines;
    {
        size_t s = 0;
        for (;;) {
            const size_t nl = text.find('\n', s);
            lines.push_back(text.substr(s, nl == std::string::npos ? std::string::npos
                                                                   : nl - s));
            if (nl == std::string::npos) break;
            s = nl + 1;
        }
    }

    // 段级 {attribute 'symbol'}：CODESYS 把声明编辑器首行的 pragma 作用到整段，
    // 变量行上的同名 pragma 覆盖它。这里只收集 symbol —— 其它 attribute 没有
    // "整段默认"的官方口径，按原来的"下一行"语义走。
    std::vector<std::string> sectionPragmas;
    for (const std::string& raw : lines) {
        const LineScan ls = ScanLine(raw, inBlock);
        std::string code = Trim(ls.code);

        if (!ls.comment.empty())
            pendingComment = pendingComment.empty() ? ls.comment
                                                    : pendingComment + " " + ls.comment;

        // 一行里可以连着写多个 {attribute '...'} pragma
        for (;;) {
            if (code.empty() || code.front() != '{') break;
            std::string attr, rest;
            if (!ParsePragma(code, attr, rest)) break;
            if (!attr.empty()) pragmas.push_back(attr);
            code = Trim(rest);
        }
        if (code.empty()) continue;

        const std::string u = Upper(code);
        if (u.compare(0, 7, "END_VAR") == 0) {
            cls.clear(); sec = SectionFlags(); pragmas.clear(); pendingComment.clear();
            sectionPragmas.clear();
            continue;
        }
        const std::string head = HeadWord(code);
        const std::string hu = Upper(head);
        // POU 头关键字行：其前的独立注释是 POU 文档（LeadingCommentToDoc 的领地），
        // 不该粘给段内第一个变量
        if (hu == "PROGRAM" || hu == "FUNCTION_BLOCK" || hu == "FUNCTION")
            pendingComment.clear();
        if (hu == "VAR" || hu.compare(0, 4, "VAR_") == 0) {
            cls = StClassKeyword(head);
            const std::string tail = u.substr(head.size());
            sec = SectionFlags();
            // 进入段之前积累的 pragma = 段级默认（声明编辑器首行）；进段后清零，
            // 行内 pragma 仍只作用于下一条声明。
            sectionPragmas.clear();
            for (const std::string& p : pragmas)
                if (Upper(p).find("SYMBOL") != std::string::npos)
                    sectionPragmas.push_back(p);
            pragmas.clear();
            if (tail.find("RETAIN") != std::string::npos &&
                tail.find("NON_RETAIN") == std::string::npos) sec.retain = true;
            // PERSISTENT 同理（NON_PERSISTENT 不置位）。注意 find("PERSISTENT")
            // 会命中 "NON_PERSISTENT"，必须先排除它
            if (tail.find("PERSISTENT") != std::string::npos &&
                tail.find("NON_PERSISTENT") == std::string::npos)
                sec.persistent = true;
            if (tail.find("CONSTANT") != std::string::npos) sec.constant = true;
            // 声明可与段关键字同行（IEC 允许，CODESYS 生成的源码就是这种形态）：
            //   VAR_INPUT x : BOOL; END_VAR   —— 同行收尾的紧凑块
            //   VAR_OUTPUT cur : DINT;        —— 段首条声明贴在关键字后（无 END_VAR；
            //                                    此前这个尾巴被整行丢弃 = 静默丢变量）
            const size_t ei = u.find("END_VAR");
            const std::string inner = Trim(code.substr(
                head.size(), ei == std::string::npos ? std::string::npos
                                                     : ei - head.size()));
            if (!inner.empty()) {
                const size_t before = res.vars.size();
                bool ok = true;
                const std::vector<std::string> effective =
                    WithSectionDefaults(sectionPragmas, pragmas);
                for (const std::string& st : SplitStmts(inner)) {
                    if (!ParseOneDecl(st, pendingComment, cls, sec, effective, res.vars)) {
                        ok = false;
                        break;
                    }
                }
                if (ok) {
                    pragmas.clear();
                    pendingComment.clear();
                } else {
                    res.vars.resize(before);   // 整行回退：半条不入表
                    res.unparsed.emplace_back(cls, Trim(raw));
                    pragmas.clear();
                }
            }
            if (ei != std::string::npos) {
                cls.clear(); sec = SectionFlags(); pragmas.clear(); pendingComment.clear();
            }
            continue;
        }
        if (cls.empty()) continue;         // 段外的一切（POU 头、实现体）不入表

        // 声明行内联段尾："enable : BOOL; END_VAR" —— 声明与 END_VAR 同行
        const size_t endVar = u.find("END_VAR");
        std::string stmt = endVar == std::string::npos ? code : code.substr(0, endVar);
        while (!stmt.empty() && stmt.back() == ';') stmt.pop_back();
        stmt = Trim(stmt);
        if (stmt.empty()) {
            // 行上只剩 END_VAR（注释已被剥掉）
            cls.clear(); sec = SectionFlags(); pragmas.clear(); pendingComment.clear();
            continue;
        }
        const std::string comment = pendingComment.empty() ? std::string() : pendingComment;
        {
            // 一行里多条声明（a : BOOL; b : INT := 7;）：按分号切分逐条解析，
            // 任一条失败整行回退为 unparsed（引号里的分号不是分隔符）
            const size_t before = res.vars.size();
            bool ok = true;
            const std::vector<std::string> effective =
                WithSectionDefaults(sectionPragmas, pragmas);
            for (const std::string& one : SplitStmts(stmt)) {
                if (!ParseOneDecl(one, comment, cls, sec, effective, res.vars)) {
                    ok = false;
                    break;
                }
            }
            if (ok) {
                pragmas.clear();
                pendingComment.clear();
            } else {
                res.vars.resize(before);
                res.unparsed.emplace_back(cls, Trim(raw));
                pragmas.clear();
            }
        }
        if (endVar != std::string::npos) {
            cls.clear(); sec = SectionFlags(); pragmas.clear(); pendingComment.clear();
        }
    }
    return res;
}

std::string GenerateStDeclText(const std::vector<VarDecl>& vars,
    const std::vector<std::pair<std::string, std::string>>& unparsed)
{
    std::map<std::string, std::vector<const VarDecl*>> byClass;
    for (const VarDecl& v : vars) byClass[StClassKeyword(v.cls)].push_back(&v);
    std::map<std::string, std::vector<std::string>> rawByClass;
    for (const auto& p : unparsed) rawByClass[p.first].push_back(p.second);

    std::vector<std::string> order;
    for (const char* c : kClassOrder) {
        const std::string k = c;
        if (byClass.count(k) || rawByClass.count(k)) order.push_back(k);
    }
    // 段限定符（VAR RETAIN 等）已按行 pragma 输出，不再额外开桶
    for (const auto& kv : rawByClass)
        if (std::find(order.begin(), order.end(), kv.first) == order.end())
            order.push_back(kv.first);

    std::string out;
    for (const std::string& cls : order) {
        if (!out.empty()) out += "\n";
        out += cls + "\n";
        const auto it = byClass.find(cls);
        if (it != byClass.end()) {
            for (const VarDecl* v : it->second) {
                if (v->retain)     out += "  " + PragmaLine("retain") + "\n";
                if (v->persistent) out += "  " + PragmaLine("persistent") + "\n";
                if (v->constant)   out += "  " + PragmaLine("constant") + "\n";
                if (v->access == "public")  out += "  " + PragmaLine("public") + "\n";
                if (v->access == "private") out += "  " + PragmaLine("private") + "\n";
                for (size_t p = 0; p < v->attrs.size();) {
                    size_t c = v->attrs.find(',', p);
                    if (c == std::string::npos) c = v->attrs.size();
                    const std::string a = Trim(v->attrs.substr(p, c - p));
                    if (!a.empty()) out += "  " + PragmaLine(a) + "\n";
                    p = c + 1;
                }
                std::string line = "  " + v->name;
                if (!v->address.empty()) line += " AT " + v->address;
                line += " : " + v->type;
                std::string init = v->initText;
                if (init.empty() && v->init != 0) init = std::to_string(v->init);
                if (!init.empty()) line += " := " + init;
                line += ";";
                if (!v->comment.empty()) line += "   (* " + v->comment + " *)";
                out += line + "\n";
            }
        }
        const auto rit = rawByClass.find(cls);
        if (rit != rawByClass.end())
            for (const std::string& raw : rit->second) out += raw + "\n";
        out += "END_VAR\n";
    }
    while (!out.empty() && out.back() == '\n') out.pop_back();
    return out;
}

} // namespace ladderapp
