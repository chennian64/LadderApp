#include "ladderapp/common/ExprEval.hpp"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace ladderapp {
namespace expreval {

Value Value::Int(long long v) { Value x; x.kind = Kind::Int; x.i = v; return x; }
Value Value::Real(double v) { Value x; x.kind = Kind::Real; x.d = v; return x; }
Value Value::Bool(bool v) { Value x; x.kind = Kind::Bool; x.i = v ? 1 : 0; return x; }
Value Value::Str(std::string v) { Value x; x.kind = Kind::Str; x.s = std::move(v); return x; }

namespace {

// ---- 词法 ----
enum class Tok { End, Number, String, Ident, Op };

struct Token {
    Tok kind = Tok::End;
    std::string text;     // Ident/Op 原文；Number 的原文也留着（报错用）
    Value value;          // Number/String 的已解析值
    std::size_t col = 1;  // 1 基列号
};

bool IsIdentStart(unsigned char c) { return std::isalpha(c) || c == '_'; }
bool IsIdentChar(unsigned char c) { return std::isalnum(c) || c == '_'; }

std::string Upper(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out += static_cast<char>(std::toupper(c));
    return out;
}

class Lexer {
public:
    explicit Lexer(const std::string& src) : src_(src) {}

    bool Next(Token& t, std::string& why) {
        while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_])))
            ++pos_;
        t = Token{};
        t.col = pos_ + 1;
        if (pos_ >= src_.size()) { t.kind = Tok::End; return true; }
        const unsigned char c = static_cast<unsigned char>(src_[pos_]);

        // 字符串：'abc'，内部 '' 转义成一个单引号（IEC 61131-3）
        if (c == '\'') {
            ++pos_;
            std::string out;
            for (;;) {
                if (pos_ >= src_.size()) {
                    why = "第 " + std::to_string(t.col) + " 列：字符串没有结束的单引号";
                    return false;
                }
                if (src_[pos_] == '\'') {
                    if (pos_ + 1 < src_.size() && src_[pos_ + 1] == '\'') {
                        out += '\'';
                        pos_ += 2;
                        continue;
                    }
                    ++pos_;
                    break;
                }
                out += src_[pos_++];
            }
            t.kind = Tok::String;
            t.value = Value::Str(out);
            return true;
        }

        // 数字：10 / 16#FF / 2#1010 / 8#77 / 1.5 / 1.5E3
        if (std::isdigit(c)) {
            const std::size_t start = pos_;
            while (pos_ < src_.size() &&
                   std::isdigit(static_cast<unsigned char>(src_[pos_])))
                ++pos_;
            if (pos_ < src_.size() && src_[pos_] == '#') {
                const int base = std::atoi(src_.substr(start, pos_ - start).c_str());
                ++pos_;
                const std::size_t dstart = pos_;
                while (pos_ < src_.size() &&
                       (std::isalnum(static_cast<unsigned char>(src_[pos_]))))
                    ++pos_;
                const std::string digits = src_.substr(dstart, pos_ - dstart);
                if (digits.empty() || (base != 2 && base != 8 && base != 10 && base != 16)) {
                    why = "第 " + std::to_string(t.col) + " 列：进制字面量 '" +
                          src_.substr(start, pos_ - start) + "' 无效";
                    return false;
                }
                char* end = nullptr;
                const long long v = std::strtoll(digits.c_str(), &end, base);
                if (end == nullptr || *end != '\0') {
                    why = "第 " + std::to_string(t.col) + " 列：进制字面量 '" +
                          src_.substr(start, pos_ - start) + "' 里有不属于该进制的数字";
                    return false;
                }
                t.kind = Tok::Number;
                t.text = src_.substr(start, pos_ - start);
                t.value = Value::Int(v);
                return true;
            }
            bool real = false;
            if (pos_ < src_.size() && src_[pos_] == '.') {
                real = true;
                ++pos_;
                while (pos_ < src_.size() &&
                       std::isdigit(static_cast<unsigned char>(src_[pos_])))
                    ++pos_;
            }
            if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
                real = true;
                ++pos_;
                if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
                while (pos_ < src_.size() &&
                       std::isdigit(static_cast<unsigned char>(src_[pos_])))
                    ++pos_;
            }
            const std::string text = src_.substr(start, pos_ - start);
            t.kind = Tok::Number;
            t.text = text;
            if (real) t.value = Value::Real(std::strtod(text.c_str(), nullptr));
            else t.value = Value::Int(std::strtoll(text.c_str(), nullptr, 10));
            return true;
        }

        // 直接地址：%MW0 / %IX0.1 / %QB3
        if (c == '%') {
            const std::size_t start = pos_;
            ++pos_;
            while (pos_ < src_.size() &&
                   (std::isalnum(static_cast<unsigned char>(src_[pos_])) ||
                    src_[pos_] == '_' || src_[pos_] == '.'))
                ++pos_;
            if (pos_ == start + 1) {
                why = "第 " + std::to_string(t.col) + " 列：'%' 后面没有地址";
                return false;
            }
            t.kind = Tok::Ident;
            t.text = src_.substr(start, pos_ - start);
            return true;
        }

        // 标识符 / 关键字 / 成员访问（a.b.c）/ 数组下标（arr[3].b、m[1][0]）。
        // 下标**原样收进名字**，不在这里做语义：解释器的变量槽就是扁平名，
        // 数组元素叫 `G_ARR[3]`（stengine/StTypeLeaves 铺叶子名的同一口径，
        // OPC UA 节点与符号页都按它查槽）。于是"支持下标"= 让这个名字过到查找，
        // 越界/不存在由查找点名报错，不静默当 0。
        if (IsIdentStart(c)) {
            const std::size_t start = pos_;
            for (;;) {
                while (pos_ < src_.size() &&
                       IsIdentChar(static_cast<unsigned char>(src_[pos_])))
                    ++pos_;
                if (pos_ + 1 < src_.size() && src_[pos_] == '.' &&
                    IsIdentStart(static_cast<unsigned char>(src_[pos_ + 1]))) {
                    ++pos_;
                    continue;
                }
                if (pos_ < src_.size() && src_[pos_] == '[') {
                    const std::size_t bracket = pos_;
                    ++pos_;
                    const std::size_t dstart = pos_;
                    while (pos_ < src_.size() &&
                           std::isdigit(static_cast<unsigned char>(src_[pos_])))
                        ++pos_;
                    if (pos_ == dstart || pos_ >= src_.size() || src_[pos_] != ']') {
                        why = "第 " + std::to_string(bracket + 1) +
                              " 列：数组下标只接受十进制数字（如 arr[3]）";
                        return false;
                    }
                    ++pos_;   // ']'
                    continue;
                }
                break;
            }
            t.kind = Tok::Ident;
            t.text = src_.substr(start, pos_ - start);
            return true;
        }

        // 运算符（长的先认：<> <= >= **）
        static const char* kOps[] = {"**", "<>", "<=", ">=", "=", "<", ">", "+",
                                     "-",  "*",  "/",  "&",  "(", ")"};
        for (const char* op : kOps) {
            const std::string s(op);
            if (src_.compare(pos_, s.size(), s) == 0) {
                pos_ += s.size();
                t.kind = Tok::Op;
                t.text = s;
                return true;
            }
        }
        why = "第 " + std::to_string(t.col) + " 列：不认识的字符 '" +
              std::string(1, static_cast<char>(c)) + "'";
        return false;
    }

private:
    const std::string& src_;
    std::size_t pos_ = 0;
};

// ---- 语法 + 求值（递归下降，边解析边算）----
class Parser {
public:
    Parser(const std::string& src, const Lookup& lookup, bool syntaxOnly = false)
        : lex_(src), lookup_(lookup), syntaxOnly_(syntaxOnly) {}

    bool Run(Value& out, std::string& why) {
        if (!Advance(why)) return false;
        if (cur_.kind == Tok::End) {
            why = "表达式为空";
            return false;
        }
        if (!ParseOr(out, why)) return false;
        if (cur_.kind != Tok::End) {
            why = "第 " + std::to_string(cur_.col) + " 列：多出来的 '" + TextOf(cur_) + "'";
            return false;
        }
        return true;
    }

private:
    static std::string TextOf(const Token& t) {
        if (t.kind == Tok::Ident || t.kind == Tok::Op) return t.text;
        if (t.kind == Tok::Number) return t.text;
        if (t.kind == Tok::String) return "'" + t.value.s + "'";
        return "<末尾>";
    }

    bool Advance(std::string& why) { return lex_.Next(cur_, why); }

    bool IsKw(const char* kw) const {
        return cur_.kind == Tok::Ident && Upper(cur_.text) == kw;
    }
    bool IsOp(const char* op) const {
        return cur_.kind == Tok::Op && cur_.text == op;
    }
    bool Fail(std::string& why, const std::string& msg) const {
        why = "第 " + std::to_string(cur_.col) + " 列：" + msg;
        return false;
    }

    // OR
    bool ParseOr(Value& out, std::string& why) {
        if (!ParseXor(out, why)) return false;
        while (IsKw("OR")) {
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseXor(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind != Kind::Bool || rhs.kind != Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：OR 两侧必须是 BOOL";
                return false;
            }
            out = Value::Bool(out.i != 0 || rhs.i != 0);
        }
        return true;
    }

    bool ParseXor(Value& out, std::string& why) {
        if (!ParseAnd(out, why)) return false;
        while (IsKw("XOR")) {
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseAnd(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind != Kind::Bool || rhs.kind != Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：XOR 两侧必须是 BOOL";
                return false;
            }
            out = Value::Bool((out.i != 0) != (rhs.i != 0));
        }
        return true;
    }

    bool ParseAnd(Value& out, std::string& why) {
        if (!ParseCmp(out, why)) return false;
        // '&' 在 ST 里既是 AND 又是字符串连接；这里按操作数形态分流，
        // 与 IEC 的语义一致（BOOL 位与 / STRING 连接），不猜。
        while (IsKw("AND") || IsOp("&")) {
            const bool isAnd = IsKw("AND");
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseCmp(rhs, why)) return false;
            if (isAnd) {
                if (out.kind != Kind::Bool || rhs.kind != Kind::Bool) {
                    why = "第 " + std::to_string(col) + " 列：AND 两侧必须是 BOOL";
                    return false;
                }
                out = Value::Bool(out.i != 0 && rhs.i != 0);
            } else {
                if (out.kind == Kind::Str && rhs.kind == Kind::Str) {
                    out = Value::Str(out.s + rhs.s);
                } else if (out.kind == Kind::Bool && rhs.kind == Kind::Bool) {
                    out = Value::Bool(out.i != 0 && rhs.i != 0);
                } else {
                    why = "第 " + std::to_string(col) + " 列：'&' 只能连两个 STRING 或两个 BOOL";
                    return false;
                }
            }
        }
        return true;
    }

    bool ParseCmp(Value& out, std::string& why) {
        if (!ParseAdd(out, why)) return false;
        const char* op = nullptr;
        if (cur_.kind == Tok::Op) {
            if (cur_.text == "=") op = "=";
            else if (cur_.text == "<>") op = "<>";
            else if (cur_.text == "<") op = "<";
            else if (cur_.text == ">") op = ">";
            else if (cur_.text == "<=") op = "<=";
            else if (cur_.text == ">=") op = ">=";
        }
        if (op == nullptr) return true;   // 比较是**非结合**的：a = b = c 报错
        const std::string opText = op;
        const std::size_t col = cur_.col;
        if (!Advance(why)) return false;
        Value rhs;
        if (!ParseAdd(rhs, why)) return false;
        if (syntaxOnly_) { out = Value::Bool(false); return true; }
        bool res = false;
        if (out.kind == Kind::Str || rhs.kind == Kind::Str) {
            if (out.kind != Kind::Str || rhs.kind != Kind::Str) {
                why = "第 " + std::to_string(col) + " 列：字符串只能和字符串比较";
                return false;
            }
            if (opText == "=") res = out.s == rhs.s;
            else if (opText == "<>") res = out.s != rhs.s;
            else if (opText == "<") res = out.s < rhs.s;
            else if (opText == ">") res = out.s > rhs.s;
            else if (opText == "<=") res = out.s <= rhs.s;
            else res = out.s >= rhs.s;
        } else {
            if (out.kind == Kind::Bool || rhs.kind == Kind::Bool) {
                // BOOL 只允许 = / <>（大小比较没有意义，报错而不是给个次序）
                if (out.kind != rhs.kind) {
                    why = "第 " + std::to_string(col) + " 列：BOOL 不能和数值比较";
                    return false;
                }
                if (opText == "=") res = (out.i != 0) == (rhs.i != 0);
                else if (opText == "<>") res = (out.i != 0) != (rhs.i != 0);
                else {
                    why = "第 " + std::to_string(col) + " 列：BOOL 只能比较 = 或 <>";
                    return false;
                }
            } else {
                const bool real = out.kind == Kind::Real || rhs.kind == Kind::Real;
                const double a = real ? (out.kind == Kind::Real ? out.d : double(out.i)) : 0;
                const double b = real ? (rhs.kind == Kind::Real ? rhs.d : double(rhs.i)) : 0;
                const long long ai = out.i, bi = rhs.i;
                if (opText == "=") res = real ? a == b : ai == bi;
                else if (opText == "<>") res = real ? a != b : ai != bi;
                else if (opText == "<") res = real ? a < b : ai < bi;
                else if (opText == ">") res = real ? a > b : ai > bi;
                else if (opText == "<=") res = real ? a <= b : ai <= bi;
                else res = real ? a >= b : ai >= bi;
            }
        }
        out = Value::Bool(res);
        return true;
    }

    bool ParseAdd(Value& out, std::string& why) {
        if (!ParseMul(out, why)) return false;
        while (IsOp("+") || IsOp("-")) {
            const bool plus = IsOp("+");
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseMul(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind == Kind::Str || rhs.kind == Kind::Str) {
                why = "第 " + std::to_string(col) + " 列：字符串不支持 +/-（连接用 '&'）";
                return false;
            }
            if (out.kind == Kind::Bool || rhs.kind == Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：BOOL 不支持算术运算";
                return false;
            }
            const bool real = out.kind == Kind::Real || rhs.kind == Kind::Real;
            if (real) {
                const double a = out.kind == Kind::Real ? out.d : double(out.i);
                const double b = rhs.kind == Kind::Real ? rhs.d : double(rhs.i);
                out = Value::Real(plus ? a + b : a - b);
            } else {
                out = Value::Int(plus ? out.i + rhs.i : out.i - rhs.i);
            }
        }
        return true;
    }

    bool ParseMul(Value& out, std::string& why) {
        if (!ParseUnary(out, why)) return false;
        for (;;) {
            const bool mul = IsOp("*");
            const bool div = IsOp("/");
            const bool mod = IsKw("MOD");
            const bool pow = IsOp("**");
            if (!mul && !div && !mod && !pow) break;
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseUnary(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind == Kind::Str || rhs.kind == Kind::Str) {
                why = "第 " + std::to_string(col) + " 列：字符串不支持算术运算";
                return false;
            }
            if (out.kind == Kind::Bool || rhs.kind == Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：BOOL 不支持算术运算";
                return false;
            }
            if (mod) {
                if (out.kind == Kind::Real || rhs.kind == Kind::Real) {
                    why = "第 " + std::to_string(col) + " 列：MOD 只支持整数";
                    return false;
                }
                if (rhs.i == 0) return Fail(why, "MOD 的除数为 0");
                out = Value::Int(out.i % rhs.i);
                continue;
            }
            const bool real = out.kind == Kind::Real || rhs.kind == Kind::Real;
            const double a = out.kind == Kind::Real ? out.d : double(out.i);
            const double b = rhs.kind == Kind::Real ? rhs.d : double(rhs.i);
            if (pow) {
                out = Value::Real(std::pow(a, b));
                continue;
            }
            if (mul) {
                out = real ? Value::Real(a * b) : Value::Int(out.i * rhs.i);
                continue;
            }
            // 除法：两边都是整数时按 IEC 的整数除法（向零截断），不偷偷升级成浮点
            if (!real) {
                if (rhs.i == 0) return Fail(why, "除数为 0");
                out = Value::Int(out.i / rhs.i);
            } else {
                if (b == 0.0) return Fail(why, "除数为 0");
                out = Value::Real(a / b);
            }
        }
        return true;
    }

    bool ParseUnary(Value& out, std::string& why) {
        if (IsOp("-") || IsOp("+")) {
            const bool neg = IsOp("-");
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            if (!ParseUnary(out, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); return true; }
            if (!neg) return true;
            if (out.kind == Kind::Int) { out = Value::Int(-out.i); return true; }
            if (out.kind == Kind::Real) { out = Value::Real(-out.d); return true; }
            why = "第 " + std::to_string(col) + " 列：只能对数值取负";
            return false;
        }
        if (IsKw("NOT")) {
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            if (!ParseUnary(out, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); return true; }
            if (out.kind != Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：NOT 的操作数必须是 BOOL";
                return false;
            }
            out = Value::Bool(out.i == 0);
            return true;
        }
        return ParsePrimary(out, why);
    }

    bool ParsePrimary(Value& out, std::string& why) {
        if (IsOp("(")) {
            if (!Advance(why)) return false;
            if (!ParseOr(out, why)) return false;
            if (!IsOp(")")) return Fail(why, "缺少右括号");
            return Advance(why);
        }
        if (cur_.kind == Tok::Number || cur_.kind == Tok::String) {
            out = cur_.value;
            return Advance(why);
        }
        if (cur_.kind == Tok::Ident) {
            if (IsKw("TRUE") || IsKw("FALSE")) {
                out = Value::Bool(IsKw("TRUE"));
                return Advance(why);
            }
            const std::string name = cur_.text;
            const std::size_t col = cur_.col;
            if (syntaxOnly_) {
                out = Value::Bool(false);
                return Advance(why);
            }
            if (!lookup_) {
                why = "第 " + std::to_string(col) + " 列：没有变量表，'" + name + "' 无法求值";
                return false;
            }
            if (!lookup_(name, out)) {
                why = "第 " + std::to_string(col) + " 列：没有变量 '" + name + "'";
                return false;
            }
            return Advance(why);
        }
        if (cur_.kind == Tok::End) return Fail(why, "表达式不完整");
        return Fail(why, "这里不该出现 '" + TextOf(cur_) + "'");
    }

    Lexer lex_;
    const Lookup& lookup_;
    Token cur_;
    bool syntaxOnly_ = false;
};

} // namespace

bool Eval(const std::string& text, const Lookup& lookup, Value& out, std::string& why) {
    why.clear();
    Parser p(text, lookup);
    return p.Run(out, why);
}

bool Validate(const std::string& text, std::string& why) {
    why.clear();
    Value ignored;
    static const Lookup kNoVariables;
    Parser p(text, kNoVariables, /*syntaxOnly=*/true);
    return p.Run(ignored, why);
}

std::string Format(const Value& v) {
    char buf[64];
    switch (v.kind) {
        case Kind::Int:
            std::snprintf(buf, sizeof(buf), "%lld", v.i);
            return buf;
        case Kind::Bool:
            return v.i != 0 ? "TRUE" : "FALSE";
        case Kind::Real: {
            // 去掉多余的尾零：12.500000 打 12.5，12.000000 打 12
            std::snprintf(buf, sizeof(buf), "%.6f", v.d);
            std::string s(buf);
            const std::size_t dot = s.find('.');
            if (dot != std::string::npos) {
                std::size_t end = s.find_last_not_of('0');
                if (end == dot) --end;   // 全零：连小数点一起去掉
                s = s.substr(0, end + 1);
            }
            return s;
        }
        case Kind::Str:
            return "'" + v.s + "'";
    }
    return std::string();
}

} // namespace expreval
} // namespace ladderapp
