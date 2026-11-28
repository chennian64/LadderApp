#include "ladderapp/common/StInclude.hpp"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>

namespace ladderapp {
namespace {

constexpr int kMaxIncludeDepth = 16;  // matiec MAX_INCLUDE_DEPTH（iec_flex.ll:583）

bool IsPathSep(char c) { return c == '/' || c == '\\'; }

bool IsAbsPath(const std::string& p) {
    if (p.size() >= 2 && p[1] == ':') return true;  // C:\... / C:/...
    return !p.empty() && IsPathSep(p[0]);
}

std::string DirName(const std::string& p) {
    const size_t i = p.find_last_of("/\\");
    return i == std::string::npos ? std::string() : p.substr(0, i);
}

// 规范路径：统一分隔符、折叠 "." 与 ".."、Windows 下大小写归一。
// 只用于查环（同一文件用不同写法包含两次必须认出是同一个），不用于显示。
std::string CanonPath(const std::string& p) {
    std::string s = p;
    for (char& c : s)
        if (c == '\\') c = '/';
    std::vector<std::string> parts;
    size_t i = 0;
    const bool abs = !s.empty() && s[0] == '/';
    const bool drive = s.size() >= 2 && s[1] == ':';
    std::string head;
    if (drive) { head = s.substr(0, 2); i = 2; }
    else if (abs) { head = "/"; i = 1; }
    while (i <= s.size()) {
        const size_t j = s.find('/', i);
        const std::string seg = s.substr(i, j == std::string::npos ? std::string::npos : j - i);
        if (seg == "..") {
            if (!parts.empty() && parts.back() != "..") parts.pop_back();
            else if (!abs && !drive) parts.push_back("..");
        } else if (!seg.empty() && seg != ".") {
            parts.push_back(seg);
        }
        if (j == std::string::npos) break;
        i = j + 1;
    }
    std::string out = head;
    for (size_t k = 0; k < parts.size(); ++k) {
        if (k || (out.size() && out.back() != '/')) out += '/';
        out += parts[k];
    }
    if (out.empty()) out = ".";
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool FileExists(const std::string& p) {
    FILE* f = std::fopen(p.c_str(), "rb");
    if (f == nullptr) return false;
    std::fclose(f);
    return true;
}

bool ReadFileText(const std::string& p, std::string* out) {
    FILE* f = std::fopen(p.c_str(), "rb");
    if (f == nullptr) return false;
    std::fseek(f, 0, SEEK_END);
    const long len = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (len < 0) { std::fclose(f); return false; }
    out->assign(static_cast<size_t>(len), '\0');
    const size_t got = len > 0 ? std::fread(&(*out)[0], 1, static_cast<size_t>(len), f) : 0;
    std::fclose(f);
    out->resize(got);
    return true;
}

bool IsSpaceChar(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f';
}

std::string JoinTried(const std::vector<std::string>& tried) {
    std::string s;
    for (size_t i = 0; i < tried.size(); ++i) {
        if (i) s += "、";
        s += "'" + tried[i] + "'";
    }
    return s;
}

// 输出缓冲 + 行号映射。Append 按"一段内容来自某文件的某行"记账：展开文本的每一行
// 记它**第一个**来源（同一行由多处拼成时，第一个来源就是诊断该看的地方）。
struct Sink {
    std::string text;
    std::vector<std::pair<std::string, int>> lineSrc;
    std::vector<std::string> files;
    int outLine = 1;

    void Append(const std::string& chunk, const std::string& file, int firstLine) {
        int line = firstLine;
        for (char c : chunk) {
            if (lineSrc.size() < static_cast<size_t>(outLine))
                lineSrc.emplace_back(file, line);
            text.push_back(c);
            if (c == '\n') { ++outLine; ++line; }
        }
    }
};

struct Ctx {
    std::string baseDir;
    Sink sink;
    std::vector<std::string> diags;     // 已格式化的诊断（含位置与包含链）
    std::vector<std::string> chain;     // 包含链（"file:line"，由外到内）
    std::vector<std::string> canonStack;  // 正在展开的文件规范路径（查环）
};

// 把失败信息记进 ctx（只记第一条：后续错误多半是它的连锁反应）。
void Fail(Ctx* ctx, const std::string& file, int line, int col, const std::string& msg) {
    if (!ctx->diags.empty()) return;
    std::string where = file + ":" + std::to_string(line) + ":" + std::to_string(col);
    std::string m = msg;
    if (!ctx->chain.empty()) {
        m += "（包含自 ";
        for (size_t i = ctx->chain.size(); i-- > 0;) {
            if (i + 1 < ctx->chain.size()) m += " ← ";
            m += ctx->chain[i];
        }
        m += "）";
    }
    ctx->diags.push_back(where + ": " + m);
}

// 展开一段源文本。fileDisplay：这段文本在诊断里显示的名字（主文本传 POU 名，
// 被包含文件传解析后的路径）。depth：包含深度（主文本为 0）。
bool ExpandInto(const std::string& src, const std::string& selfDir, const std::string& fileDisplay,
                int depth, Ctx* ctx) {
    const size_t n = src.size();
    size_t i = 0;
    int line = 1, col = 1;
    auto bump = [&](size_t from, size_t to) {
        for (size_t k = from; k < to; ++k) {
            if (src[k] == '\n') { ++line; col = 1; } else ++col;
        }
    };

    while (i < n) {
        const char c = src[i];

        // 块注释 (* … *)：嵌套深度计数，与词法同口径。未闭合时原文照抄 ——
        // "注释未闭合"是词法层的既有诊断，包含展开不该抢先解释了它。
        if (c == '(' && i + 1 < n && src[i + 1] == '*') {
            size_t j = i + 2;
            int d = 1;
            while (j < n && d > 0) {
                if (src[j] == '(' && j + 1 < n && src[j + 1] == '*') { ++d; j += 2; continue; }
                if (src[j] == '*' && j + 1 < n && src[j + 1] == ')') { --d; j += 2; continue; }
                ++j;
            }
            if (d > 0) j = n;
            ctx->sink.Append(src.substr(i, j - i), fileDisplay, line);
            bump(i, j);
            i = j;
            continue;
        }

        // 行注释 // …：整行余下原样照抄。词法层认 //，这里不跳就等于"注释里的
        // {#include} 也算"，与本文件头注释第 1 条承诺相反（参考在词法层天然免疫）。
        // 注意下面"普通文本"分支的终止集必须含 '/'，否则这段注释会被整段照抄过去、
        // 撞到里面的 { 才停，指令照样被展开。
        if (c == '/' && i + 1 < n && src[i + 1] == '/') {
            size_t j = i;
            while (j < n && src[j] != '\n') ++j;
            ctx->sink.Append(src.substr(i, j - i), fileDisplay, line);
            bump(i, j);
            i = j;
            continue;
        }

        // 字符串/宽字符串字面量：'…' / "…"（内部的 { 不是指令）
        if (c == '\'' || c == '"') {
            size_t j = i + 1;
            while (j < n && src[j] != c && src[j] != '\n') ++j;
            if (j < n && src[j] == c) ++j;
            ctx->sink.Append(src.substr(i, j - i), fileDisplay, line);
            bump(i, j);
            i = j;
            continue;
        }

        if (c == '{') {
            const bool dbl = (i + 1 < n && src[i + 1] == '{');
            const size_t open = dbl ? 2 : 1;
            size_t j = i + open;
            bool closed = false;
            if (dbl) {
                while (j + 1 < n) {
                    if (src[j] == '}' && src[j + 1] == '}') { closed = true; break; }
                    ++j;
                }
            } else {
                while (j < n) {
                    if (src[j] == '}') { closed = true; break; }
                    ++j;
                }
            }
            if (!closed) {  // 未闭合：照抄，交给词法的既有诊断
                ctx->sink.Append(src.substr(i), fileDisplay, line);
                bump(i, n);
                i = n;
                continue;
            }

            // 是不是 {#include "…"}？matiec 的词法："{#include"{空白}" 后跟文件名，
            // 文件名后再是 {空白}"}"。不满足就退回普通 pragma 原样照抄。
            size_t k = i + 1;
            bool isInclude = false;
            if (!dbl && k < n && src[k] == '#') {
                static const char kKw[] = "#include";
                const size_t kwLen = sizeof(kKw) - 1;
                if (n - k >= kwLen && std::memcmp(src.data() + k, kKw, kwLen) == 0) {
                    size_t t = k + kwLen;
                    while (t < n && IsSpaceChar(src[t])) ++t;
                    if (t < n && src[t] == '"') isInclude = true;
                }
            }
            if (!isInclude) {
                const size_t end = dbl ? j + 2 : j + 1;
                ctx->sink.Append(src.substr(i, end - i), fileDisplay, line);
                bump(i, end);
                i = end;
                continue;
            }

            // 解析：{#include<空白>"文件名"
            const int dirLine = line, dirCol = col;
            size_t t = k + (sizeof("#include") - 1);
            while (t < n && IsSpaceChar(src[t])) ++t;
            ++t;  // 开引号（上面已确认）
            const size_t nameBeg = t;
            while (t < n && src[t] != '"') ++t;
            const std::string name = src.substr(nameBeg, t - nameBeg);
            ++t;  // 闭引号
            while (t < n && IsSpaceChar(src[t])) ++t;
            if (t >= n || src[t] != '}') {  // 理论上不可达（闭括号已在上面找到）
                ctx->sink.Append(src.substr(i, (dbl ? j + 2 : j + 1) - i), fileDisplay, line);
                bump(i, dbl ? j + 2 : j + 1);
                i = dbl ? j + 2 : j + 1;
                continue;
            }
            const size_t dirEnd = t + 1;

            if (name.empty()) {
                Fail(ctx, fileDisplay, dirLine, dirCol, "{#include} 缺少文件名");
                return false;
            }
            if (depth >= kMaxIncludeDepth) {
                Fail(ctx, fileDisplay, dirLine, dirCol,
                     "{#include} 嵌套超过 " + std::to_string(kMaxIncludeDepth) +
                         " 层（与参考 MAX_INCLUDE_DEPTH 同值）；多半是包含成了环");
                return false;
            }

            // Security: reject UNC network paths (prevents SMB/NTLM leakage) and path traversal outside baseDir
            const bool isUnc = name.size() >= 2 &&
                               ((name[0] == '\\' && name[1] == '\\') ||
                                (name[0] == '/' && name[1] == '/'));
            if (isUnc) {
                Fail(ctx, fileDisplay, dirLine, dirCol,
                     "{#include} 禁止包含 UNC 网络路径：'" + name + "'");
                return false;
            }
            if (!ctx->baseDir.empty() && IsAbsPath(name)) {
                Fail(ctx, fileDisplay, dirLine, dirCol,
                     "{#include} 禁止使用绝对路径：'" + name + "'");
                return false;
            }

            // 搜索：绝对路径原样（仅当无 baseDir 约束时）；否则 包含者目录 → 工程目录 → 当前工作目录
            std::vector<std::string> tried;
            std::string resolved;
            if (IsAbsPath(name)) {
                tried.push_back(name);
                if (FileExists(name)) resolved = name;
            } else {
                if (!selfDir.empty()) {
                    const std::string p = selfDir + "/" + name;
                    tried.push_back(p);
                    if (FileExists(p)) resolved = p;
                }
                if (resolved.empty() && !ctx->baseDir.empty()) {
                    const std::string p = ctx->baseDir + "/" + name;
                    tried.push_back(p);
                    if (FileExists(p)) resolved = p;
                }
                if (resolved.empty() && ctx->baseDir.empty()) {
                    tried.push_back(name + "（当前工作目录）");
                    if (FileExists(name)) resolved = name;
                }
            }
            if (resolved.empty()) {
                Fail(ctx, fileDisplay, dirLine, dirCol,
                     "找不到被包含的文件 '" + name + "'（搜索过：" + JoinTried(tried) + "）");
                return false;
            }

            const std::string canon = CanonPath(resolved);
            if (!ctx->baseDir.empty()) {
                const std::string baseCanon = CanonPath(ctx->baseDir);
                const bool within =
                    canon == baseCanon ||
                    (canon.size() > baseCanon.size() &&
                     canon.compare(0, baseCanon.size(), baseCanon) == 0 &&
                     (baseCanon.back() == '/' || baseCanon.back() == '\\' ||
                      canon[baseCanon.size()] == '/' || canon[baseCanon.size()] == '\\'));
                if (!within) {
                    Fail(ctx, fileDisplay, dirLine, dirCol,
                         "{#include} 越出工程目录范围：'" + name + "'");
                    return false;
                }
            }
            for (size_t s = 0; s < ctx->canonStack.size(); ++s) {
                if (ctx->canonStack[s] != canon) continue;
                std::string ring;
                for (size_t q = s; q < ctx->canonStack.size(); ++q) ring += ctx->canonStack[q] + " → ";
                ring += canon;
                Fail(ctx, fileDisplay, dirLine, dirCol, "循环包含：" + ring);
                return false;
            }

            std::error_code szEc;
            const auto fsz = std::filesystem::file_size(std::filesystem::u8path(resolved), szEc);
            constexpr std::uintmax_t kMaxIncludeBytes = 4u * 1024u * 1024u;
            if (!szEc && fsz > kMaxIncludeBytes) {
                Fail(ctx, fileDisplay, dirLine, dirCol,
                     "被包含的文件 '" + resolved + "' 超过 4 MB 大小上限");
                return false;
            }

            std::string content;
            if (!ReadFileText(resolved, &content)) {
                Fail(ctx, fileDisplay, dirLine, dirCol,
                     "被包含的文件 '" + resolved + "' 读不出来（存在但打不开？）");
                return false;
            }

            ctx->sink.files.push_back(resolved);
            ctx->chain.push_back(fileDisplay + ":" + std::to_string(dirLine));
            ctx->canonStack.push_back(canon);
            const bool ok = ExpandInto(content, DirName(resolved), resolved, depth + 1, ctx);
            ctx->canonStack.pop_back();
            ctx->chain.pop_back();
            if (!ok) return false;

            bump(i, dirEnd);
            i = dirEnd;
            continue;
        }

        // 普通文本：整段照抄到下一个候选字符
        {
            size_t j = i;
            while (j < n && src[j] != '(' && src[j] != '\'' && src[j] != '"' &&
                   src[j] != '{' && src[j] != '/') ++j;
            // 注意：'(' 只有紧跟 '*'、'/' 只有紧跟 '/' 才是注释；这里多切一刀
            // 不影响结果（下一轮再判）。所以单个 '/'（除法）会在这里原样吐出去。
            if (j == i) ++j;
            ctx->sink.Append(src.substr(i, j - i), fileDisplay, line);
            bump(i, j);
            i = j;
        }
    }
    return true;
}

}  // namespace

bool StIncludeMap::Expand(const std::string& source, const std::string& selfDir,
                          const std::string& baseDir) {
    text_.clear();
    diags_.clear();
    files_.clear();
    lineSrc_.clear();

    Ctx ctx;
    ctx.baseDir = baseDir;
    if (!ExpandInto(source, selfDir, display_, 0, &ctx)) {
        for (auto& d : ctx.diags) {
            const size_t i = d.find(": ");
            StIncludeDiag diag;
            if (i != std::string::npos) { diag.where = d.substr(0, i); diag.message = d.substr(i + 2); }
            else { diag.where = display_; diag.message = d; }
            diags_.push_back(std::move(diag));
        }
        text_ = source;  // 未展开的原文：调用方应立即报错，不要编译它
        return false;
    }
    text_ = std::move(ctx.sink.text);
    lineSrc_ = std::move(ctx.sink.lineSrc);
    files_ = std::move(ctx.sink.files);
    return true;
}

std::string StIncludeMap::Locate(int line, int col) const {
    if (line >= 1 && static_cast<size_t>(line) <= lineSrc_.size()) {
        const auto& p = lineSrc_[line - 1];
        if (!p.first.empty() && p.first != display_ && p.second > 0)
            return p.first + ":" + std::to_string(p.second) + ":" + std::to_string(col);
    }
    return display_ + ":" + std::to_string(line) + ":" + std::to_string(col);
}

bool StIncludeMap::IsMainLine(int line) const {
    if (line >= 1 && static_cast<size_t>(line) <= lineSrc_.size()) {
        const auto& p = lineSrc_[line - 1];
        return p.first.empty() || p.first == display_ || p.second <= 0;
    }
    return true;  // 越界行没有来源可指，按主文本处理（显示原行号）
}

}  // namespace ladderapp
