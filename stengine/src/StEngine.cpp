#include "ladderapp/st/StEngine.hpp"

#include <map>
#include <set>
#include <utility>
#include <vector>

#include "StCodegen.hpp"
#include "StLexer.hpp"
#include "StParser.hpp"

namespace ladderapp {

const char* PouKindName(StPouKind k) {
    switch (k) {
    case StPouKind::Program:       return "PROGRAM";
    case StPouKind::FunctionBlock: return "FUNCTION_BLOCK";
    case StPouKind::Function:      return "FUNCTION";
    }
    return "?";
}

namespace {

bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}

bool IsPouStartKw(const std::string& text) {
    return IEquals(text, "PROGRAM") || IEquals(text, "FUNCTION_BLOCK") ||
           IEquals(text, "FUNCTION");
}

// END_* 结束关键字不能作为 POU 名（"FUNCTION_BLOCK\nEND_FUNCTION_BLOCK"
// 这类未写完的源码应报告缺名，而不是把 END 关键字当名字切出假 POU）
bool IsPouEndKw(const std::string& text) {
    return IEquals(text, "END_PROGRAM") || IEquals(text, "END_FUNCTION_BLOCK") ||
           IEquals(text, "END_FUNCTION");
}

}  // namespace

// ---- 基本数据类型表（单一事实源；见 StEngine.hpp 的说明）----
const std::vector<StBasicTypeInfo>& StBasicTypes() {
    static const std::vector<StBasicTypeInfo> kTypes = {
        {"BOOL", StBasicType::Bool, 1, false, false},
        {"BYTE", StBasicType::Byte, 8, true, false},
        {"WORD", StBasicType::Word, 16, true, false},
        {"DWORD", StBasicType::Dword, 32, true, false},
        {"LWORD", StBasicType::Lword, 64, true, false},
        {"SINT", StBasicType::Sint, 8, false, false},
        {"USINT", StBasicType::Usint, 8, true, false},
        {"INT", StBasicType::Int, 16, false, false},
        {"UINT", StBasicType::Uint, 16, true, false},
        {"DINT", StBasicType::Dint, 32, false, false},
        {"UDINT", StBasicType::Udint, 32, true, false},
        {"LINT", StBasicType::Lint, 64, false, false},
        {"ULINT", StBasicType::Ulint, 64, true, false},
        // TIME 运行期按存储宽度承载（无字面量/单位绑定，见审计 §7-C7）
        {"TIME", StBasicType::Time, 64, false, false},
        // 日期时间家族：DATE=天、TOD=当日毫秒、DT=epoch 毫秒，字面量在词法层
        // 就折成整数（见 StLexer 的类型化字面量）。TOD/TIME_OF_DAY 与
        // DT/DATE_AND_TIME 各是同一类型的两个拼法（对齐 matiec 的
        // tod_type_name_c / dt_type_name_c），因此同 id 两行；StFindBasic 取
        // 先出现的短名作规范名（与 standard_function_names.c 的 TOD_TO_*/DT_TO_* 一致）。
        {"DATE", StBasicType::Date, 64, false, false},
        {"TOD", StBasicType::Tod, 64, false, false},
        {"TIME_OF_DAY", StBasicType::Tod, 64, false, false},
        {"DT", StBasicType::Dt, 64, false, false},
        {"DATE_AND_TIME", StBasicType::Dt, 64, false, false},
        {"REAL", StBasicType::Real, 32, false, true, false},
        {"LREAL", StBasicType::Lreal, 64, false, true, false},
        // bits 对字符串而言是**默认容量**（字符数）；STRING[n]/WSTRING[n] 可覆盖。
        // WSTRING/WCHAR 的容量与 LEN/LEFT/… 位置按码点计（isWide），窄串按字节计。
        {"STRING", StBasicType::String, 80, false, false, true, false},
        {"CHAR", StBasicType::Char, 1, false, false, true, false},
        {"WSTRING", StBasicType::Wstring, 80, false, false, true, true},
        {"WCHAR", StBasicType::Wchar, 1, false, false, true, true},
    };
    return kTypes;
}

StBasicType StClassifyBasic(const std::string& name) {
    for (const auto& t : StBasicTypes())
        if (IEquals(name, t.name)) return t.id;
    return StBasicType::Unknown;
}

const StBasicTypeInfo* StFindBasic(StBasicType t) {
    if (t == StBasicType::Unknown) return nullptr;
    for (const auto& info : StBasicTypes())
        if (info.id == t) return &info;
    return nullptr;
}

bool StIsBasicType(const std::string& name) {
    return StClassifyBasic(name) != StBasicType::Unknown;
}

bool StIsTimeFamily(StBasicType t) {
    return t == StBasicType::Time || t == StBasicType::Date ||
           t == StBasicType::Tod || t == StBasicType::Dt;
}

bool StIsIntegerBasic(StBasicType t) {
    switch (t) {
    case StBasicType::Sint:  case StBasicType::Usint: case StBasicType::Int:
    case StBasicType::Uint:  case StBasicType::Dint:  case StBasicType::Udint:
    case StBasicType::Lint:  case StBasicType::Ulint: return true;
    default: return false;
    }
}

// 前缀表对齐 matiec 的词法：T#/TIME# 是 TIME，D#/DATE# 是 DATE，
// TOD#/TIME_OF_DAY# 是 TOD，DT#/DATE_AND_TIME# 是 DT（iec_flex.ll 的
// time_type_name/date_type_name/tod_type_name/dt_type_name 及其缩写形式）。
// LTIME# 归一成 TIME：本版本的类型表没有 LTIME（见 StBasicTypes 的注释）。
StBasicType StTimeLiteralType(const std::string& typePrefix) {
    struct Ent { const char* text; StBasicType id; };
    static const Ent kEnts[] = {
        {"T", StBasicType::Time},  {"TIME", StBasicType::Time},
        {"LTIME", StBasicType::Time},
        {"D", StBasicType::Date},  {"DATE", StBasicType::Date},
        {"TOD", StBasicType::Tod}, {"TIME_OF_DAY", StBasicType::Tod},
        {"DT", StBasicType::Dt},   {"DATE_AND_TIME", StBasicType::Dt},
    };
    for (const Ent& e : kEnts)
        if (IEquals(typePrefix, e.text)) return e.id;
    return StBasicType::Unknown;
}

// ---- EN/ENO 的 AST 注入 ----
// 只做三件事，全部复用已经测过的路径，不新开通道：
//   1) 接口补两个声明：EN（VAR_INPUT, BOOL）、ENO（VAR_OUTPUT, BOOL）。补在 decls
//      最前面，于是 inputs[0]=EN、outputs[0]=ENO，调用点的 `EN := e` / `ENO => v`
//      走的就是现成的形参绑定，不需要任何特判。
//   2) 体首补 `ENO := EN;`（标准：实现没写 ENO 时它跟随 EN；实现里再写
//      `ENO := FALSE` 表示"这次调用失败"，会覆盖这一条）。
//   3) 原语句整体包进 `IF EN THEN ... END_IF` —— EN=FALSE 时体不执行，输出保持
//      上一次的值（IEC 明确要求的语义）。用现成的 IF 代码生成而不是自己拼跳转，
//      因为 IF 的结构扫描（ELSE/END_IF 回扫）已经在成环用例里验过。
namespace {

st::StExprPtr VarExpr(const std::string& name, const st::StPos& pos) {
    auto e = std::make_unique<st::StExpr>();
    e->kind = st::StExprKind::Var;
    e->name = name;
    e->pos = pos;
    return e;
}

bool Declared(const st::StProgram& prog, const char* name) {
    for (const auto& d : prog.decls)
        if (IEquals(d.name, name)) return true;   // 标识符不区分大小写
    return false;
}

} // namespace

void InjectEnEno(st::StProgram& prog) {
    const bool hasEn = Declared(prog, "EN");
    const bool hasEno = Declared(prog, "ENO");
    std::vector<st::StVarDecl> implicitDecls;
    if (!hasEn) {
        st::StVarDecl en;
        en.name = "EN";
        en.type = "BOOL";
        en.dir = st::StVarDecl::Dir::In;
        en.pos = prog.namePos;
        implicitDecls.push_back(std::move(en));
    }
    if (!hasEno) {
        st::StVarDecl eno;
        eno.name = "ENO";
        eno.type = "BOOL";
        eno.dir = st::StVarDecl::Dir::Out;
        eno.pos = prog.namePos;
        implicitDecls.push_back(std::move(eno));
    }
    if (!implicitDecls.empty())
        prog.decls.insert(prog.decls.begin(), implicitDecls.begin(), implicitDecls.end());

    // 体首：ENO := EN;
    auto head = std::make_unique<st::StStmt>();
    head->kind = st::StStmt::Kind::Assign;
    head->pos = prog.namePos;
    head->target = VarExpr("ENO", prog.namePos);
    head->value = VarExpr("EN", prog.namePos);

    // 包体：IF EN THEN <原语句> END_IF
    auto guard = std::make_unique<st::StStmt>();
    guard->kind = st::StStmt::Kind::If;
    guard->pos = prog.namePos;
    st::StIfBranch br;
    br.cond = VarExpr("EN", prog.namePos);
    br.body = std::move(prog.body);
    guard->ifBranches.push_back(std::move(br));

    prog.body.clear();
    prog.body.push_back(std::move(head));
    prog.body.push_back(std::move(guard));
}

StCompileResult StEngine::Compile(const std::string& pouName,
                                  const std::string& source,
                                  const std::vector<std::string>& externalVars,
                                  const StTypeTable* types,
                                  const StPouCatalog* catalog,
                                  const std::vector<std::string>* tasks,
                                  const std::vector<std::pair<std::string,
                                                                std::string>>* externalDecls) {
    StCompileResult result;

    const auto wrap = [&pouName](const st::StDiag& d) {
        StError e;
        e.pou = pouName;
        e.line = d.line;
        e.col = d.col;
        e.message = d.msg;
        e.symbol = d.symbol;  // 前向引用重试按它判定，漏了就成了"永远编不过"
        return e;
    };

    // 词法分析（词法级不支持的语法以诊断记录）
    st::StLexer lexer(source);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    if (!diags.empty()) {
        for (const auto& d : diags) result.errors.push_back(wrap(d));
        return result;
    }

    // 语法分析 + 语义检查 + IR 生成
    try {
        st::StParser parser(std::move(tokens), types);
        st::StProgram prog = parser.ParseProgram();
        // EN/ENO 隐式接口（IEC 61131-3 表：function_declaration / function_block_declaration
        // 的 var1_declarations 里 EN/ENO 是隐式存在的；matiec 的 en_param_declaration
        // iec_bison.yy:3808 / eno_param_declaration:4093 同口径）。
        // PROGRAM 由任务驱动、没有调用点，所以不加。
        if (prog.kind != StPouKind::Program) InjectEnEno(prog);
        result.kind = prog.kind;
        result.declarationOnly = prog.codeGenDisabled;
        st::StCodegen cg(pouName, prog.kind, prog.returnType, externalVars, types,
                         catalog, tasks, externalDecls);
        st::StCodegen::RunResult rr;
        cg.Run(prog, result.ops, rr);
        result.opLines = std::move(rr.opLines);
        if (result.declarationOnly) {
            // {disable code generation}：上面的 Run 已经做完整语义检查（未声明名字
            // 照样报错）、抽出接口，但执行体不落地（matiec 里实现落在 C 侧）。
            // 留着 ops 等于把"只有声明"的 POU 变成空实现混过去，链接期就查不出了。
            result.ops.clear();
            result.opLines.clear();
        }
        result.declaredVars = std::move(rr.declaredVars);
        result.sharedVars = std::move(rr.sharedVars);
        result.inputs = std::move(rr.inputs);
        result.outputs = std::move(rr.outputs);
        result.inOuts = std::move(rr.inOuts);
        result.temps = std::move(rr.temps);
        result.retains = std::move(rr.retains);
        result.constants = std::move(rr.constants);
        result.addrOf = std::move(rr.addrOf);
        result.incompleteLocs = std::move(rr.incompleteLocs);
        // 带类型接口 + 返回类型：宿主据此累加 catalog，调用侧才能校验实参类型
        // （此前只有名字列表，POU 互调的实参类型无处可查）
        result.inputDecls = std::move(rr.inputDecls);
        result.outputDecls = std::move(rr.outputDecls);
        result.inOutDecls = std::move(rr.inOutDecls);
        result.varDecls = std::move(rr.varDecls);
        result.inputAggPlans = std::move(rr.inputAggPlans);
        result.outputAggPlans = std::move(rr.outputAggPlans);
        result.retType = rr.retType;
        result.retVar = std::move(rr.retVar);
        result.ok = true;
    } catch (const st::StDiag& d) {
        result.ops.clear();          // 编译失败不产生 IR
        result.declaredVars.clear();
        result.inputs.clear();
        result.outputs.clear();
        result.inOuts.clear();
        result.temps.clear();
        result.retains.clear();
        result.constants.clear();
        result.addrOf.clear();
        result.retVar.clear();
        result.errors.push_back(wrap(d));
    }
    return result;
}

// 编译结果的接口部分 -> 调用签名（宿主累加进 StPouCatalog 用的同一份判据）
static StPouSignature SignatureOf(const StCompileResult& r, const std::string& name) {
    StPouSignature sig;
    sig.name = name;
    sig.kind = r.kind;
    sig.inputs = r.inputDecls;
    sig.outputs = r.outputDecls;
    sig.inOuts = r.inOutDecls;
    sig.varDecls = r.varDecls;
    sig.retVar = r.retVar;
    sig.retType = r.retType;
    return sig;
}

bool StEngine::CompileInDependencyOrder(const std::vector<StPouSource>& sources,
                                        const StTypeTable* types,
                                        std::vector<StCompileResult>* out,
                                        StPouCatalog* catalog,
                                        std::vector<StError>* errs) {
    if (out != nullptr) out->assign(sources.size(), StCompileResult{});
    if (errs != nullptr) errs->clear();

    // 批内签名自洽：调用方没给目录（只关心"能不能编过"）时也要能解析批内前向引用，
    // 否则同一批 POU 换个调用方式结论就变了。
    StPouCatalog localCatalog;
    if (catalog == nullptr) catalog = &localCatalog;

    std::vector<char> done(sources.size(), 0);
    std::vector<size_t> pending;
    for (size_t i = 0; i < sources.size(); ++i) pending.push_back(i);

    // 递归到不动点：每轮被推迟的条目保留错误，最后原样报出来
    std::map<size_t, std::vector<StError>> deferredErrs;
    std::vector<std::pair<size_t, std::vector<StError>>> hardFailures;

    // 条目名 ≠ 声明名：宿主给的名字是文档/编辑器侧的，调用方按 POU **声明名**解析。
    // 重试判定与目录登记都按声明名走，两者不一致时才不会"这一轮编过了、下一轮仍叫不动"。
    std::vector<std::string> entryName(sources.size());
    for (size_t i = 0; i < sources.size(); ++i) {
        const std::vector<StPouInfo> infos = StEngine::SplitPous(sources[i].text, nullptr);
        entryName[i] = (!infos.empty() && !infos[0].name.empty()) ? infos[0].name
                                                                  : sources[i].name;
    }

    // "名字是不是还没编进来"：只看本轮还没成功的条目
    auto unresolvedName = [&](const std::string& sym) {
        for (size_t idx : pending) {
            if (done[idx]) continue;
            if (IEquals(entryName[idx], sym.c_str()) ||
                IEquals(sources[idx].name, sym.c_str()))
                return true;
        }
        return false;
    };

    while (!pending.empty()) {
        std::vector<size_t> next;
        bool progressed = false;
        for (size_t idx : pending) {
            StEngine st;
            StCompileResult r = st.Compile(sources[idx].name, sources[idx].text,
                                           sources[idx].externals, types, catalog);
            if (r.ok) {
                if (catalog != nullptr)
                    catalog->push_back(SignatureOf(r, entryName[idx]));
                done[idx] = 1;  // 本轮后面的条目就能看到它的签名了
                if (out != nullptr) (*out)[idx] = std::move(r);
                progressed = true;
                continue;
            }
            // 每条错误点的名字都还在等编译 -> 这条只是"轮到它时被调方还没编"，
            // 推迟到下一轮；其余是真错误，立刻收下（不再重试，避免刷屏）
            bool defer = !r.errors.empty();
            for (const auto& e : r.errors) {
                if (e.symbol.empty() || !unresolvedName(e.symbol)) { defer = false; break; }
            }
            if (defer) {
                deferredErrs[idx] = r.errors;
                next.push_back(idx);
            } else {
                hardFailures.emplace_back(idx, std::move(r.errors));
            }
        }
        if (!progressed) break;  // 不动点：剩下的互相牵着手（或真的编不过）
        pending = std::move(next);
    }

    bool ok = true;
    for (size_t i = 0; i < sources.size(); ++i)
        if (!done[i]) ok = false;

    if (errs != nullptr && !ok) {
        for (auto& [idx, es] : hardFailures)
            for (auto& e : es) errs->push_back(std::move(e));
        // 不动点后仍未编成功的：错误互相点名 = 循环引用。本运行时按内联展开
        //（没有调用栈），环无法支持，所以把原因说清楚而不是只丢每条错误。
        bool anyRing = false;
        for (size_t idx : pending) {
            auto it = deferredErrs.find(idx);
            if (it == deferredErrs.end()) continue;
            for (const auto& e : it->second) {
                if (e.symbol.empty()) continue;
                for (size_t other : pending) {
                    if (IEquals(entryName[other], e.symbol.c_str()) ||
                        IEquals(sources[other].name, e.symbol.c_str())) {
                        anyRing = true;
                        break;
                    }
                }
                if (anyRing) break;
            }
            if (anyRing) break;
        }
        for (size_t idx : pending) {
            auto it = deferredErrs.find(idx);
            if (it == deferredErrs.end()) continue;
            for (auto& e : it->second) errs->push_back(e);
        }
        if (anyRing) {
            StError e;
            e.pou = sources[pending.front()].name;
            e.message =
                "以上 POU 之间存在互相调用（或互相声明实例类型）：本运行时按内联展开执行，"
                "没有调用栈，不支持递归/互相调用；请把环上的一方改成单向依赖";
            errs->push_back(std::move(e));
        }
    }
    return ok;
}

std::vector<StPouInfo> StEngine::SplitPous(const std::string& source,
                                           std::vector<StError>* errs) {
    std::vector<StPouInfo> out;
    if (errs) errs->clear();

    st::StLexer lexer(source);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    // 词法诊断不在拆分阶段报告（完整编译时逐 POU 复现），仅用于边界扫描

    // 收集 POU 声明关键字位置：关键字 token 后必须紧跟标识符（POU 名）
    struct Start { size_t offset; size_t preOffset; std::string kw; std::string name; int line, col; };
    std::vector<Start> starts;
    for (size_t i = 0; i + 1 < tokens.size(); ++i) {
        const auto& t = tokens[i];
        if (t.kind != st::StTokKind::Ident || !IsPouStartKw(t.text)) continue;
        const auto& next = tokens[i + 1];
        // POU 前的 pragma 归属这个 POU：{disable code generation} 写在声明前，
        // 切片把它丢掉就等于静默取消了这个开关（切片是从关键字处开始的）。
        size_t pre = t.offset;
        for (size_t k = i; k > 0 && tokens[k - 1].kind == st::StTokKind::Pragma; --k)
            pre = tokens[k - 1].offset;
        Start s{t.offset, pre, t.text, "", t.line, t.col};
        if (next.kind == st::StTokKind::Ident && !IsPouStartKw(next.text) &&
            !IsPouEndKw(next.text))
            s.name = next.text;
        starts.push_back(std::move(s));
    }
    for (size_t i = 0; i < starts.size(); ++i) {
        if (starts[i].name.empty() && errs) {
            errs->push_back({"", starts[i].line, starts[i].col,
                             starts[i].kw + " 后缺少 POU 名称"});
        }
        const size_t begin = starts[i].preOffset;
        const size_t end = i + 1 < starts.size() ? starts[i + 1].preOffset : source.size();
        StPouInfo info;
        info.name = starts[i].name;
        info.startOffset = begin;
        info.kind = IEquals(starts[i].kw, "PROGRAM") ? StPouKind::Program
                  : IEquals(starts[i].kw, "FUNCTION_BLOCK") ? StPouKind::FunctionBlock
                                                            : StPouKind::Function;
        // 去掉切片尾部多余空白
        size_t e = end;
        while (e > begin && (source[e - 1] == '\n' || source[e - 1] == '\r' ||
                             source[e - 1] == ' ' || source[e - 1] == '\t'))
            --e;
        info.source = source.substr(begin, e - begin);
        out.push_back(std::move(info));
    }
    return out;
}

// 词法级收集变量声明名。语法：VAR[INPUT/OUTPUT] 名[,名...] : 类型 ; ... END_VAR。
// 状态机容错（ ': ' 后为类型区，';' 后回到名字区，块外标识符忽略），
// 源码残缺时仍返回已收集部分——仅供补全提示，不做语法裁决。
std::vector<std::string> StEngine::CollectDeclaredVars(const std::string& source) {
    std::vector<std::string> out;
    std::set<std::string> seen;

    st::StLexer lexer(source);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);  // 词法诊断忽略（容错收集）

    constexpr int kOutside = 0, kNames = 1, kType = 2;
    int state = kOutside;
    // 块关键字之后、名字之前可以跟 RETAIN/NON_RETAIN/CONSTANT（限定符只挂在块上，
    // 见 StParser 的同名规则）。不跳过的话会把 "RETAIN" 当成一个变量名收进候选表。
    bool afterBlockKw = false;
    for (const auto& t : tokens) {
        if (t.kind == st::StTokKind::Ident) {
            if (IEquals(t.text, "VAR") || IEquals(t.text, "VAR_INPUT") ||
                IEquals(t.text, "VAR_OUTPUT") || IEquals(t.text, "VAR_IN_OUT") ||
                IEquals(t.text, "VAR_TEMP") || IEquals(t.text, "VAR_GLOBAL") ||
                IEquals(t.text, "VAR_EXTERNAL") || IEquals(t.text, "VAR_STAT")) {
                // VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL 的变量同样是可引用名，
                // 漏收会让补全在写完这些段之后整块失聪
                state = kNames;
                afterBlockKw = true;
            } else if (IEquals(t.text, "END_VAR")) {
                state = kOutside;
                afterBlockKw = false;
            } else if (afterBlockKw && (IEquals(t.text, "RETAIN") ||
                                        IEquals(t.text, "NON_RETAIN") ||
                                        IEquals(t.text, "CONSTANT"))) {
                continue;   // 块限定符，不是名字
            } else if (state == kNames && seen.insert(t.text).second) {
                out.push_back(t.text);
                afterBlockKw = false;
            }
        } else if (t.kind == st::StTokKind::Colon) {
            if (state == kNames) { state = kType; afterBlockKw = false; }
        } else if (t.kind == st::StTokKind::Semi) {
            if (state == kType) state = kNames;  // 同一 VAR 块内可接续一组声明
            if (state == kNames) afterBlockKw = false;
        }
    }
    return out;
}

// TYPE...END_TYPE 数据类型声明解析。out 先清空再填充（成功部分为准）；
// 词法/语法/语义错误逐条记入 errs（可空）并返回 false。
bool StEngine::ParseTypes(const std::string& typeSource, StTypeTable& out,
                          std::vector<StError>* errs) {
    if (errs) errs->clear();
    out = StTypeTable{};

    st::StLexer lexer(typeSource);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    if (!diags.empty()) {
        if (errs)
            for (const auto& d : diags) errs->push_back({"", d.line, d.col, d.msg});
        return false;
    }
    if (tokens.empty()) return true;  // 空声明 = 无类型

    try {
        st::StParser parser(std::move(tokens));
        parser.ParseTypeDecls(out);
        return true;
    } catch (const st::StDiag& d) {
        if (errs) errs->push_back({"", d.line, d.col, d.msg});
        return false;
    }
}

bool StEngine::ParseConfiguration(const std::string& source, StConfiguration& out,
                                  const StTypeTable* types,
                                  std::vector<StError>* errs) {
    if (errs) errs->clear();
    out = StConfiguration{};

    st::StLexer lexer(source);
    std::vector<st::StToken> tokens;
    std::vector<st::StDiag> diags;
    lexer.Tokenize(tokens, diags);
    if (!diags.empty()) {
        if (errs)
            for (const auto& d : diags) errs->push_back({"", d.line, d.col, d.msg});
        return false;
    }
    if (tokens.empty()) return true;   // 空配置 = 不配置（工程按 tasks 段跑）

    try {
        st::StParser parser(std::move(tokens), types);
        parser.ParseConfiguration(out);
        return true;
    } catch (const st::StDiag& d) {
        if (errs) errs->push_back({"", d.line, d.col, d.msg});
        return false;
    }
}

} // namespace ladderapp
