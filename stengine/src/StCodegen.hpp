#pragma once
// ST 代码生成（stengine 内部头）：类型解析 + 语义检查 + 生成 IR Op 序列。
// 语义错误（未声明/重复声明/类型不匹配等）抛出 StDiag（行/列/消息）。
// 类型系统：基本类型（int64 承载）+ StTypeTable（结构体/枚举/别名）。
// 结构体/数组访问链：常量下标折叠为平面名（"arr[2].x"）；变量下标生成
// OP_ELEM_BASE/APPEND_STR/APPEND_IDX/LOAD/STORE 间接访问序列。
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "StAst.hpp"
#include "StLexer.hpp"  // StDiag
#include "ladderapp/st/StBuiltins.hpp"  // StBuiltinOps（标准函数 lowering 的共享层）
#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/st/StEngine.hpp"

namespace ladderapp::st {

class StCodegen {
public:
    // externalVars：PROGRAM 为可引用的外部（梯形图侧）变量基名（标量）；
    // FUNCTION_BLOCK/FUNCTION 传空（自包含）。
    // externalDecls：外部变量的带类型表（名字, 类型名），可空 = 全部按无类型标量；
    // 给了就能在 PROGRAM 里对外部结构体（如工程自动生成的 AX0:AXIS_REF）做成员
    // 访问。类型名解析不出来时退化为无类型标量（不因此报错）。
    // catalog：可被调用的 POU 签名表（POU 互调）；可空 = 不允许调用任何 POU。
    StCodegen(std::string pouName, StPouKind kind, std::string returnType,
              const std::vector<std::string>& externalVars,
              const StTypeTable* types, const StPouCatalog* catalog = nullptr,
              const std::vector<std::string>* tasks = nullptr,
              const std::vector<std::pair<std::string, std::string>>* externalDecls = nullptr);

    struct RunResult {
        std::vector<std::string> declaredVars;  // 全部 VAR 声明基名（声明顺序）
        // VAR_GLOBAL / VAR_EXTERNAL 的名字（declaredVars 的子集）：实例化时不改名
        std::vector<std::string> sharedVars;
        std::vector<std::string> inputs;        // VAR_INPUT 名（声明顺序）
        std::vector<std::string> outputs;       // VAR_OUTPUT 名（声明顺序）
        std::vector<std::string> inOuts;        // VAR_IN_OUT 名（声明顺序）
        std::vector<std::string> temps;         // VAR_TEMP 名
        std::vector<std::string> retains;       // VAR RETAIN 段的变量名
        std::vector<std::string> constants;     // VAR CONSTANT 段的变量名
        std::vector<std::pair<std::string, std::string>> addrOf;  // 变量名 -> AT 地址
        // 变量名 -> 未完成定位原文（"%I*"/"%QW*"）：偏移待配置补，见 StAst.hpp 的
        // StVarDecl::incompleteAddr
        std::vector<std::pair<std::string, std::string>> incompleteLocs;
        // 与上面三组名字同序的带类型接口，供宿主累加成 catalog（调用侧校验用）
        std::vector<StParamInfo> inputDecls;
        std::vector<StParamInfo> outputDecls;
        std::vector<StParamInfo> inOutDecls;
        std::vector<StParamInfo> varDecls;
        // 聚合 VAR_INPUT（结构体/数组）形参的逐槽拷贝计划（宿主搬进 StLinkedPou）
        std::vector<StAggInputPlan> inputAggPlans;
        // 聚合 VAR_OUTPUT 形参的逐槽拷回计划；VAR_IN_OUT 聚合两侧都登记
        std::vector<StAggInputPlan> outputAggPlans;
        std::string retVar;                     // 仅 FUNCTION：返回值变量（= POU 名）
        std::string retType;                    // 仅 FUNCTION：返回值类型名
        std::vector<int> opLines;               // 与 out 平行的源码行号（1 基；-1=无源行）
    };

    // 成功时填充 out 与 result；失败抛出 StDiag（out 可能已被部分写入，由调用者丢弃）。
    void Run(const StProgram& prog, std::vector<IrOp>& out, RunResult& result);

private:
    // ---- 类型信息 ----
    struct TypeInfo {
        enum class K { Scalar, Enum, Array, Struct, Pointer, FbInstance };
        K k = K::Scalar;
        std::string name;           // Scalar: 基本类型名；Enum: 枚举名；Struct: 结构体名
                                    // Array: 元素类型名；Pointer: 被指向的类型名
                                    // FbInstance: FB 类型名（实例状态槽的前缀来源）
        std::vector<StDim> dims;    // 仅 Array
        const std::vector<StStructMember>* members = nullptr;  // 仅 Struct
        // STRING[n] 的容量（0 = 用类型表里的默认容量）。Array 时指**元素**容量。
        long long strCap = 0;
        // 子范围约束（VAR 声明的 INT(0..100) 或别名 TYPE MyR : INT(0..100)）：
        // 常量赋值必须落在 [subLo, subHi] 内
        bool hasSub = false;
        long long subLo = 0, subHi = 0;
        // 指针层级（仅 K::Pointer 有意义）：REF_TO REF_TO T 为 2。每解引用一层
        // 减 1，到 0 时按 name/dims 还原被指向的数据类型。
        int ptrDepth = 1;

        // 基本类型身份（宽度/符号/浮点判据）。字面量等未标注类型的标量返回
        // Unknown —— 由上下文（左值类型）推断，不在此层猜测。
        // 指针的 name 是被指向类型名，FB 实例的 name 是 FB 类型名，两者都不是
        // 该变量自身的标量类型，不得参与基本类型检查。
        // 引用（REFERENCE TO T）例外：语义上就是 T 的别名，除 REF= 重绑（直接发
        // OP_PTR_OF，不经过这里）以外一律按被指类型检查与解引用。
        StBasicType Basic() const {
            if (k == K::Pointer && !isRef) return StBasicType::Unknown;
            if (k == K::FbInstance) return StBasicType::Unknown;
            return StClassifyBasic(name);
        }
        bool HasBasic() const { return Basic() != StBasicType::Unknown; }
        bool IsPointer() const { return k == K::Pointer; }
        // REFERENCE TO：与指针同为 K::Pointer（name = 被指类型），但访问隐式解引用、
        // 绑定走 REF=。区分开是为了让 `r := 5` 写穿到被指变量，而不是把 5 当地址。
        bool IsReference() const { return k == K::Pointer && isRef; }
        bool isRef = false;
        bool IsFbInstance() const { return k == K::FbInstance; }
        // 字符串形态（STRING/CHAR/WSTRING/WCHAR）：走字符串 Op，与数值槽互斥
        bool IsString() const {
            const StBasicType b = Basic();
            return b == StBasicType::String || b == StBasicType::Char ||
                   b == StBasicType::Wstring || b == StBasicType::Wchar;
        }
        // 宽字符族（WSTRING/WCHAR）：与窄串共用字符串 Op，但容量与 LEN/LEFT/…
        // 的位置按码点计。判据只有这一处，Op 的 aux 宽标记由它生成。
        bool IsWide() const {
            const StBasicTypeInfo* i = StFindBasic(Basic());
            return i != nullptr && i->isWide;
        }
        // 字符串 Op 的 aux：容量（0=不截断）+ 宽标记。所有写字符串槽的站点都经这里，
        // 免得某处漏打标记后 WSTRING 又按字节截断。
        long long StrAux() const {
            return ir::PackStrAux(IsString() ? StrCap() : 0, IsWide());
        }
        static long long StrAuxOf(bool wide) { return ir::PackStrAux(0, wide); }
        long long StrCap() const {
            if (strCap != 0) return strCap;
            const StBasicTypeInfo* i = StFindBasic(Basic());
            return (i != nullptr && i->isString) ? i->bits : 0;
        }
    };

    // 访问链解析结果（Var + 后缀链）：无变量下标时 flat 即运行时变量名；
    // 有变量下标时按段生成 OP_ELEM_* 序列（base + appends）。
    struct ElemAppend {
        bool isIdx = false;   // true: 追加下标变量（text=变量名，lo/hi 为该维边界）
        bool isVBase = false; // true: OP_ELEM_VBASE 段（解引用：缓冲里是指针槽名，
                              // 运行时换成被指向变量的基名；text/lo/hi 不用）
        std::string text;     // 常量片段（".成员"/"[N]"）或下标变量名
        long long lo = 0, hi = 0;  // 仅 isIdx：维度边界（运行时越界检查）
    };
    struct AccessPath {
        std::string flat;
        bool hasVarIdx = false;
        std::string base;              // 首常量段
        std::vector<ElemAppend> appends;
        TypeInfo type;                 // 最终元素类型
        // 位访问 w.3 / st.byt.2：槽名仍是 flat，位号单独携带（IR 用
        // SET/CLEAR_VARIABLE_BIT 与 IF_BIT_*_IN_VAR 三件套实现）
        bool hasBit = false;
        long long bit = 0;
    };

    // ---- 游标 / 工具 ----
    long long Here() const;
    // aux：IrOp 的附加常量位。目前只有字符串 Op 用它携带**赋值点容量**
    //（0 = 不截断），其余 Op 传默认值。
    int Emit(int op, const std::string& n1 = "", const std::string& n2 = "",
             const std::string& n3 = "", IrValue lit = IrValue(), long long aux = 0);
    void Fixup(size_t at, long long target);
    std::string NewTemp();
    [[noreturn]] void Fail(const StPos& pos, const std::string& msg) const;
    // 同上，但带上"未解析的名字"（前向引用重试的判据，见 StEngine.hpp 的
    // CompileInDependencyOrder）。只用于"名字还没编进来"这一类错误。
    [[noreturn]] void FailUnresolved(const StPos& pos, const std::string& msg,
                                     const std::string& symbol) const;
    static bool ConstLiteral(const StExpr& e, long long* v);
    static bool ConstRealLiteral(const StExpr& e, double* v);
    // 编译期可算出的整型常量表达式（字面量/取负/四则）：只用于"除数是常量 0"
    // 这类编译期体检，不参与代码生成。
    static bool TryConstInt(const StExpr& e, long long* v);

    // ---- 类型解析 ----
    TypeInfo ResolveType(const std::string& name, const StPos& pos, int depth = 0);
    // 查变量类型；canon 非空时带回规范名（声明处的大小写；IEC 标识符不区分
    // 大小写，生成 Op 一律使用规范名）。未声明抛 StDiag。
    TypeInfo VarType(const std::string& name, const StPos& pos,
                     std::string* canon = nullptr);
    // 解析访问链（含校验）。求值其中的变量下标表达式（产生 Op）。
    // suffixCount 限制只处理前 N 段后缀（解引用 p^ 需要先看 ^ 之前那段）。
    AccessPath ResolveAccess(const StExpr& varExpr, size_t suffixCount = SIZE_MAX);
    // 校验 "p^" / "pp^^" 形态并返回**最外层指针变量**本身的扁平槽名；derefCount
    // 非空时带回尾部连续解引用的层数 k，pointee 带回解满 k 层后的类型（仍是
    // 指针时保持 K::Pointer 且 ptrDepth 已减；中间层由调用方逐层 DEREF_LOAD）。
    // 支持简单变量与常量下标/常量成员链前缀（fb.p^、arr[2]^）；指针含变量下标
    // 或中途解引用的组合精确拒绝。
    std::string PointerSlotOf(const StExpr& varExpr, const StPos& pos,
                              TypeInfo* pointee, int* derefCount = nullptr);
    // 发射间接访问的名字构建序列（BASE + APPEND*；ap.hasVarIdx 必为真）
    void EmitElemSeq(const AccessPath& ap);
    // 枚举常量/枚举初值解析："类型#值" -> 数值
    long long EnumValue(const std::string& scoped, const StPos& pos);
    // 裸枚举值查找：在全部枚举中找值名匹配的枚举类型；返回类型名（"" 无匹配），
    // 多个枚举含同名值时 *ambiguous=true（歧义，调用方报错）。
    std::string FindEnumValueOwner(const std::string& valueName, bool* ambiguous) const;
    // 表达式类型推断（不生成 Op；仅用于枚举校验，能区分枚举/标量即可）
    TypeInfo TypeOfExpr(const StExpr& e);
    // 任一实参是宽串（WSTRING/WCHAR）：字符串函数结果形态的宽窄跟着实参走
    bool AnyArgWide(const std::vector<StExprPtr>& args);
    // 整数二元运算（算术/位运算）的结果类型 = 两侧最宽者（IEC 提升到较宽类型后
    // 运算、结果同宽）。两侧都判不出来时返回未标注，沿用"判不了就不拦"的口径。
    TypeInfo ArithResultType(const StExpr& a, const StExpr& b, StBinaryOp op);
    // 比较操作数可归一到的类型名（同型判据；空 = 判不了）。desc 给报错用的说法。
    // 判据与 matiec 的 widen_CMP_table/候选集规则对齐，见 StCodegen.cpp 的实现注释。
    void ComparisonCands(const StExpr& e, std::vector<std::string>* out,
                         std::string* desc);
    // IF/ELSIF/WHILE/UNTIL 的条件必须是 BOOL（matiec 的 "Invalid data type for
    // 'IF' condition"）；判不出类型的一侧（外部变量/LD 位名）放行。
    void CheckBoolCondition(const StExpr& cond, const char* what);
    // 枚举赋值校验：值表达式必须与目标枚举类型一致（禁整数字面量直接赋值）
    void CheckEnumAssign(const TypeInfo& lhsType, const StExpr& value, const StPos& pos);
    // ---- IEC 61131-3 类型转换函数族（<Src>_TO_<Dst> / ANY_TO_<Dst>）----
    // 规格与拼法解析都在 StBuiltins.hpp（ST 与 IL 共用一份：两边各自 split 一遍
    // "_TO_"，早晚一个认 `TO_REAL` 另一个不认）。
    using ConvSpec = st::StConvSpec;
    static bool ParseConvName(const std::string& callee, ConvSpec* out);
    // 被调名是否为已实现的内建/转换函数（未实现者不参与类型推断，
    // 以免"不支持的函数"被后续的赋值类型检查盖掉）
    static bool IsKnownCall(const std::string& callee);
    std::string EmitConversion(const StExpr& e, const ConvSpec& conv);
    // ---- 枚举类型的转换族（<E>_TO_<INT|STRING> 与 <INT|STRING>_TO_<E>）----
    // 参考不把它们写进标准库，而是每个枚举声明现场生成一组 ST 函数
    // （stage1_2/create_enumtype_conversion_functions.cc:118-137），这里等价展开。
    struct EnumInfo {
        const std::vector<std::pair<std::string, long long>>* values = nullptr;
        std::string canonName;   // 声明处的大小写（文本形态用它，不用名字参数的大写）
    };
    // 类型名 → 枚举信息：大小写不敏感，允许别名链指向枚举（与 EnumValue 同口径）。
    // 不是枚举时 values 为空。
    EnumInfo EnumLookup(const std::string& name) const;
    // 该转换名是否一侧为枚举；out 带结果类型（枚举侧给 K::Enum）
    bool EnumConvType(const ConvSpec& conv, TypeInfo* out) const;
    // 枚举转换的产码不在这儿：它随整个转换族一起进了标准函数共享单元
    // （EmitSharedConversion），宿主只需要答 enumShape 那张表。
    // 该调用名是否是"返回字符串"的 IEC 标准函数（CONCAT/LEFT/RIGHT/MID/
    // INSERT/DELETE/REPLACE）；LEN/FIND 返回整数，不在此列。
    static bool IsStringCall(const std::string& callee);
    // 幂：任一操作数为实型 → OP_FPOW；纯整型则要求常量指数并展开为连乘
    // （非常量整数指数需要整数幂 Op，尚未提供，明确报错而非静默浮点化）。
    std::string EmitPower(const StPos& pos, const StExpr& base, const StExpr& exp);
    // 把 int64 值规范到目标类型的位表示：按位宽截断，有符号目标再做符号回补
    std::string NormalizeToInt(const std::string& v, const StBasicTypeInfo& target);
    // 常量取值范围/符号校验（IEC 61131-3 4.3.3）：目标类型未标注（外部变量、
    // 循环变量等）时不猜；变量→更窄变量的隐式收窄不在这里管，须等 TO_ 转换
    // 函数落地，否则用户没有合法写法可改写。
    void CheckConstInRange(const TypeInfo& t, long long v, const StPos& pos,
                           const std::string& what, bool asBitPattern = false);
    void CheckRealInRange(const TypeInfo& t, double v, const StPos& pos,
                          const std::string& what);
    // 结构体整体赋值：按成员递归展开为逐成员拷贝（含嵌套结构体与数组成员）
    void EmitStructCopy(const std::string& dstFlat, const TypeInfo& ty,
                        const std::string& srcFlat, const StPos& pos);
    // 枚举聚合类型的全部叶子槽（行主序；pre 为相对基名的累积片段，
    // 形如 ".Id" / "[0][1].x"），供聚合 VAR_INPUT 拷贝计划与调用点共用
    void EnumerateAggSlots(const TypeInfo& ty, std::vector<StAggSlot>& slots,
                           const std::string& pre = "");
    // 聚合实参同型校验：结构体按叶子布局、数组按维界+元素。strictCap=true 时
    // STRING 容量也必须一致（VAR_IN_OUT 两侧同一存储，不允许容量差）。
    void CheckAggCompatible(const TypeInfo& actual, const TypeInfo& formal,
                            const StPos& pos, const std::string& formalName,
                            bool strictCap);
    // 聚合（结构体/定界数组）实参 → 以 dstBase 为基名的临时/前缀空间逐槽拷贝。
    // 实参必须是静态路径变量（裸变量/常量成员/常量下标；变量下标暂不支持）。
    void EmitAggCopy(const std::string& dstBase, const StExpr& e,
                     const TypeInfo& formalTy, const std::string& label);

    // ---- 初始化（首次进入 POU 生效；$st_<pou>_init 标志守卫）----
    void EmitInits(const std::vector<StVarDecl>& decls);
    // VAR_INPUT 的 R_EDGE/F_EDGE 过滤（体首，紧接 EmitInits 之后）
    void EmitEdgeFilter();

    // ---- 表达式：返回持有表达式值的变量/临时/平面元素名 ----
    std::string EmitExpr(const StExpr& e);
    // 字符串侧：返回持有 STRING 值的槽名（临时或变量本身）。数值表达式在这里
    // 一律报错——IEC 不允许隐式 数值→字符串（必须 TO_STRING）。
    std::string EmitStringExpr(const StExpr& e);
    // 字符串侧的**非标准**扩展（AS_HEX）。IEC 那一族 CONCAT/LEFT/RIGHT/MID/INSERT/
    // DELETE/REPLACE 的产码在标准函数共享单元里（EmitSharedBuiltin，与 IL 共用一份），
    // EmitStringExpr 先问共享单元、没接住的名字才落到这里。
    std::string EmitStringCall(const StExpr& e);
    // 连接两个字符串槽（返回新临时）；`+` 与 CONCAT 共用这一条 Op
    std::string EmitStrCat(const std::string& a, const std::string& b);
    std::string EmitComparison(const StExpr& e);  // 经 IF 组产生 0/1 临时位
    // ---- POU 互调（阶段 1 第 1 项）----
    // 被调名在 catalog 中的签名（大小写不敏感）；未找到返回 nullptr。
    const StPouSignature* FindCallee(const std::string& name) const;
    // 跨 POU 形参/返回值类型：只认基本类型身份，命名类型返回未标注 TypeInfo
    // （属于被调方的类型表，调用方不该猜，也不该因此报错）。
    static TypeInfo BasicTypeOnly(const std::string& tn);
    // 形参声明 -> 签名项（带 STRING[n] 容量与子界边界，供调用点检查）
    static StParamInfo ParamInfoOf(const StVarDecl& d, const TypeInfo& t);
    // 签名项 -> 赋值/存储用的 TypeInfo（跨 POU 调用点按被调方形参类型校验）。
    // 非 static：定界数组/结构体形参要按本侧类型表解析元素/成员类型。
    TypeInfo FormalType(const StParamInfo& p);
    // FB 实例的接口成员 inst.member -> 成员类型（canon 带回声明处的大小写，用作
    // 扁平槽名的后缀）。成员来自被调 FB 的接口签名（catalog）：IEC 61131-3 里 FB
    // 的内部变量对外不可见，所以只认 VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT。
    // 成员本身是 FB 实例时返回 K::FbInstance，访问链据此还能再折一层。
    TypeInfo FbMemberType(const std::string& instName, const TypeInfo& inst,
                          const std::string& member, const StPos& pos,
                          std::string* canon);
    // 把源码里的调用编成与梯形图 ELEM_ST_CALL **完全同形**的 IR（op 114 描述行
    // + 续行，name3 为 "形参=实参" 分块），由 common/StLink 在装载期内联展开。
    // 复用同一个展开器而不是再造一条调用机制：ST 与 LD 产出的调用由此天然等价。
    std::string EmitPouCall(const StExpr& e, const StPouSignature& sig);
    // 被调函数实参按形参名对位（命名实参）：实参位序与 formals 对齐（形参个数
    // 不符时返回的向量长度即实际给到的个数，由调用方报错）。形参名写错/重复
    // 直接报错。位置实参原样返回。
    std::vector<const StExpr*> OrderCallArgs(const StExpr& e,
                                             const std::vector<StParamInfo>& formals);
    // kStCall 描述行 + 续行的实际发射（name1=POU 名、name2=实例前缀、name3 映射分块）。
    // 表达式调用与调用语句共用，保证两者产出的 IR 完全同形。
    void EmitStCallOp(const StPos& pos, const std::string& pouName,
                      const std::string& instancePrefix,
                      const std::vector<std::pair<std::string, std::string>>& pairs);
    std::string EmitCall(const StExpr& e);        // 内建函数 ABS/MIN/MAX/LIMIT/SQRT
    // 数组批量族 / 变异型内建（ARY_* / BMOV / FMOV / WTOB / BTOW）的共享产码：
    // 表达式调用（EmitCall）与调用语句（EmitCallStmt）都必须产出同形 IR。
    // 名字不在名单里返回 false（调用方继续走自己的解析路径）。
    struct BuiltinCallView {
        std::string callee;
        StPos pos;
        std::vector<const StExpr*> args;   // 借用；实参按声明顺序对位
    };
    bool EmitArrayBuiltin(const BuiltinCallView& v, std::string* result);
    // 常量整型实参（数组族的个数 N / SEXT·ZEXT 的位宽）：非常量在实参处报错
    long long ConstIntArg(const StExpr& a, const std::string& what);
    // 整型表达式实参（不收 REAL/字符串）；fn 用于错误文案
    std::string EmitIntArg(const StExpr& a, const std::string& fn);
    // 把"求值一个 ST 表达式实参"适配成共享 lowering 需要的查询与动作，交给
    // EmitSharedBuiltin 产码（名单与序列见 StBuiltins.hpp）。判据一条都不在这层
    // 新增：它只是把 TypeOfExpr/ExprIsReal/EmitExpr/EmitRealOperand/EmitStringExpr
    // 与 Emit/NewTemp/Fixup/Fail 按名字挂上去，搬过来的分支逐字保留原有顺序。
    StBuiltinOps MakeBuiltinOps(const StExpr& e);
    // 同一份适配，但实参表不在 StExpr 上：`**` 的两个操作数是二元表达式的 a/b，
    // 不是一个调用的 e.args。failPos 是错误落点（调用点/运算符的行列）。
    // 实参指针表**按值**收进各 lambda —— 按引用捕获会把生命周期绑死在调用点上。
    StBuiltinOps MakeBuiltinOps(const StPos& failPos, std::vector<const StExpr*> args);
    // （原来这两个成员是 generic 函数的实参辅助；标准函数 lowering 搬进共享单元后，
    // 同一件事由 StBuiltinOps::argForm / argSlot 承担，这里不再留第二套入口。）
    // 表达式是否为实型（REAL/LREAL）：字面量带 kind、变量看声明类型、
    // 运算/内建函数按操作数传播。生成期据此在整数 Op 与浮点 Op 变体之间选择。
    bool ExprIsReal(const StExpr& e);
    // 求值一个必须是实型的操作数：整型操作数插入 OP_ITOR 隐式加宽（IEC 允许
    // INT→REAL），实型操作数直接返回其槽名。
    std::string EmitRealOperand(const StExpr& e);
    // dstLabel：调用方给的用户可见名字（跨 POU 注入时 dst 是内部临时量，报错要
    // 点名形参而不是 "$t3"）。空 = 用 dst。
    void EmitCopy(const std::string& dst, const StExpr& e,
                  const TypeInfo& dstType = TypeInfo{},
                  const std::string& dstLabel = "");
    // 整型赋值的隐式转换守卫：不收窄、不跨 TIME/DATE 族（两侧类型身份都明确才判）
    void CheckImplicitIntConversion(const TypeInfo& dst, const TypeInfo& src,
                                    const StPos& pos, const std::string& dstName);
    // 子界变量（INT(0..100) 一类）的运行期越界陷阱，仅非常量赋值需要
    void EmitSubrangeTrap(const TypeInfo& dstType, const std::string& valueName,
                          const std::string& dstName);

    // ---- 语句 ----
    void EmitStmt(const StStmt& s);
    void EmitTaskCtl(const StStmt& s);   // 任务服务调用 T1.STOP()/START()/RESET()
    void EmitAssign(const StStmt& s);
    // p^ := v / pp^^ := v / DREF(p) := v 的公共写侧：中间层逐层 DEREF_LOAD，
    // 右值按 pointee 检查/转换进临时槽（pointee 仍是指针时右值必须是指针表达式），
    // 最后对最内层发 DEREF_STORE。k 是解引用层数（≥1）。
    void EmitDerefStore(const StPos& pos, const std::string& ptrSlot, int k,
                        const TypeInfo& pointee, const StExpr& value);
    // 右值是不是指针值：指针变量（含解引用后仍为指针的 p^/DREF(pp)）、
    // &x / ADR / REF / LOC、DREF(p)、NULL 字面量。
    bool IsPointerValueExpr(const StExpr& e);
    // `r REF= x`：把 r 绑定到 x（存 x 的槽地址）。与 := 严格分开——在引用上
    // := 是写穿到被指变量，用同一个运算符就无法既绑定又写值。
    void EmitRefAssign(const StStmt& s);
    // 调用语句：FB 实例调用（fbInst(IN := x, Q => y);）与 FUNCTION 语句调用
    void EmitCallStmt(const StStmt& s);
    void EmitBody(const std::vector<StStmtPtr>& body);
    void EmitIfBranches(const std::vector<StIfBranch>& branches, size_t i,
                        const std::vector<StStmtPtr>& elseBody);
    void EmitCase(const StStmt& s);
    void EmitFor(const StStmt& s);
    void EmitWhile(const StStmt& s);
    void EmitRepeat(const StStmt& s);

    std::string pou_;
    StPouKind kind_ = StPouKind::Program;
    std::string returnType_;
    const StTypeTable* types_ = nullptr;
    const StPouCatalog* catalog_ = nullptr;   // 可被调 POU 的签名表（可空）
    // 工程任务名清单：任务服务调用（T1.STOP()）按它校验任务名，没传就不给过
    const std::vector<std::string>* tasks_ = nullptr;
    std::map<std::string, TypeInfo> varTypes_;  // 规范名 -> 类型（含外部）
    // 小写名 -> 规范名（IEC 标识符不区分大小写；规范名 = 首个注册的大小写）
    std::map<std::string, std::string> canonNames_;
    // AT 直接变量：规范名 -> 地址串（文档/诊断用；归一化靠 canonNames_）
    std::map<std::string, std::string> addrOf_;
    // 未完成定位（AT %I* 一类）：变量名 -> 原文，按声明顺序（宿主据此提示"待补偏移"）
    std::vector<std::pair<std::string, std::string>> incompleteLocs_;
    // VAR CONSTANT 段里的变量：赋值在代码生成期即报错（IEC 语义）
    std::set<std::string> constants_;
    // VAR RETAIN 段里的变量：跨周期/重载保留（解释器侧消费）
    std::set<std::string> retains_;
    // VAR_INPUT 的边沿限定符：规范名 -> 1=R_EDGE / 2=F_EDGE，体首过滤（EmitEdgeFilter）
    std::vector<std::pair<std::string, int>> edgeVars_;
    int tempN_ = 0;
    int curLine_ = -1;        // 当前语句源码行号（Emit 同步记录到 lines_）
    std::vector<int> lines_;  // 与 out_ 平行的行号数组
    std::vector<std::vector<size_t>> exitFixups_;  // EXIT -> 当前最内层循环出口
    std::vector<std::vector<size_t>> continueFixups_;  // CONTINUE -> 本层的下一轮起点
                                                        //（FOR：步进；WHILE/REPEAT：条件）
    // 处于体内（含嵌套）的 FOR 控制变量（小写名）：体内再给它赋值要报错
    //（matiec: "Assignment to FOR control variable is not allowed"）。
    std::vector<std::string> forCtrlVars_;
    std::vector<size_t> returnFixups_;             // RETURN -> POU 体末尾
    std::vector<IrOp>* out_ = nullptr;
};

} // namespace ladderapp::st
