#pragma once
// ieccore 模块：CFC 编译器 —— 把 CfcGraph 物化成 ST 文本，再交给 stengine 编成 IR。
//
// 路线与 CODESYS 同构（对侧把图物化成 declaration/implementation 两个文本片段，
// 语句里插 `{p <itemId>}` 位置 pragma 让编译器把诊断钉回图元 ——
// [CO]AbstractCFCImplementationObject.cs:306-362、[CO]CFCLanguageModelBuilder.cs:103）。
// 我方沿用 SFC 已经跑通的那条包装（SfcCompiler.cpp:780-800 的 CompileSt：
// `PROGRAM <名> … END_PROGRAM` + externalVars/types/catalog 传下去），
// 位置映射换成"一行一语句 + 行号→元件 id 表"——StEngine 本来就报 line:col，
// 不必再发明一种 pragma。
//
// 发射序 = items 文档序，这一点与对侧完全一致（[CO]AbstractCFCItemVisitor.cs:8-36
// 的固定遍历序就是文档序，[CO]FillExecutionOrderTableVisitor.cs:22-33 只是给它编号
// 供诊断定位）。**编译器不重排**：重排是编辑命令的活（CfcOrderByTopology /
// CfcTopologicalInsert，对侧 OrderByTopology·OrderByDataFlow·SetExecutionOrder 三件套）。
//
// 反馈环是 CFC 的立身之本，这里没有延迟原语：环上的元件按文档序落在彼此之后，
// 于是"读一个还没被写的槽"读到的就是上一拍的值 —— IR 变量跨扫描驻留
// （机制同 FbdCompiler.cpp:463-476 的 _prevms/_dtms 那批跨周期槽）。
// 编译期只把反馈边报成 warning，供画布把那条线画成延迟线（对侧 FindFeedbacks，
// [CE]GfxEdAdapter.cs:1485-1540）。
//
// 与对侧的三处**有意偏离**（都在代码里点名，不是遗漏）：
//   1) 我方 ST 词法只有 `:=`（StLexer.cpp:449），没有 `S=`/`R=`/`REF=`。S/R 按
//      等价形状发射 `IF <cond> THEN <目标> := TRUE|FALSE; END_IF`（与 FBD 的
//      S/R 线圈同一口径）；`REF=` 直接点名不支持 —— 对侧在 3.5.1 之前也是这个
//      报错（[CO]CFCOutputElement.cs:118-121 的 RefAssignNotSupported）。
//   2) 对侧语句里插 `{cfc_conditional_statement}`/`{nobp}`/`{bp}`（断点抑制与
//      条件语句标记），我方解释器不认这些 pragma，EN/ENO 只发纯 `IF … THEN … END_IF`。
//   3) 对侧隐式变量的类型写 `__LAZY` 由编译器延迟推导（[CO]CFCLanguageModelBuilder.cs:229-237），
//      我方没有 LAZY 类型：按"目标引脚声明类型优先，否则由源推断"给出具体类型，
//      两者都定不出来就点名报错，而不是悄悄猜一个（宁可拒绝也不产语义靠猜的码，
//      同 SfcCompiler.cpp:812-820 对 IL 声明表的立场）。
#include <string>
#include <utility>
#include <vector>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/iec/CfcModel.hpp"
#include "ladderapp/st/StEngine.hpp"

namespace ladderapp {

// 元件 -> ops 区间（画布断点/单步/暂停高亮）。与 FbdNodeSpan、SfcElementSpan
// 同一契约：编译期下标，装载期 ExpandStCalls 之后要由宿主重算。
struct CfcElementSpan {
    std::string element;   // 元件 id 的十进制串（与 CfcError::element 同一套键）
    int firstOp = 0;
    int lastOp = 0;        // 不含
};

struct CfcError {
    std::string context;   // 诊断归类（"元件 12"、"连接标号 NET1"、"CFC 图"）
    std::string message;
    std::string element;   // 画布定位用（整图级诊断为空）
};

struct CfcCompileResult {
    bool ok = false;
    std::vector<IrOp> ops;
    std::vector<CfcError> errors;
    std::vector<CfcError> warnings;
    // 生成的 ST 文本（"查看生成的 ST"与排错的唯一入口，也是 CFC 唯一的可读物证）
    std::string generatedSt;
    std::vector<CfcElementSpan> elementSpans;
    // 隐式变量登记表（名字, 类型）。宿主据此让**在线监视**读得到网上的值
    // （对侧 CFCMonitoringConnection 就是按连线 id 寻址的），但工程声明表
    // 永远看不到它们 —— 这就是 D7 的 hide 通道：隐式变量住在编译期包装体里，
    // 变量表/输入助手/OPC UA 枚举的都是工程声明表，天然不相干。
    std::vector<std::pair<std::string, std::string>> implicitVars;
};

// 工艺参数的发射形态。对侧按 POU 形态分两档
// （[CO]Common.cs:65-75 AvoidImprovedParameterInitialization：METHOD / 属性访问器 /
// FUNCTION 走内联，其余走隐藏方法），我方按 PouKind 判：FUNCTION（含我方编译成合成
// FUNCTION POU 的 method/action/transition/属性访问器体）走 InlineEachScan，
// PROGRAM / FUNCTION_BLOCK 走 InitOncePerReset。**编辑器与装载期必须给同一个值**，
// 否则会长出"编辑期改得住、下载后被覆盖"这种只有实机才暴露的差。
enum class CfcParamEmission {
    InitOncePerReset,   // 隐藏标志位 __bInitParameters_<POU> 做一次性守卫（对侧 3.5.7+ 的
                        // __InitializeParameters_<POU> 隐藏方法 + 声明初值调用，
                        // [CO]CFCParameterInitializationMethodObject.cs:171-236、
                        // CFCBoxElement.cs:944-966 同一效果；我方 ST 的声明初值不接受函数
                        // 调用，所以换成体首守卫块 —— 观测行为一致：复位后第一拍写一次）
    InlineEachScan,     // 在每个实例调用前内联 <实例>.<形参> := <值>;（对侧旧版与 FUNCTION
                        // 体这条，[CO]CFCBoxElement.cs:441-455），于是每拍生效
};

class CfcCompiler {
public:
    // externalVars：本 POU 可见的工程级变量名（严格模式判据，与 FBD/SFC 同口径）。
    // externalDecls：这些变量的**带类型**表（名字, 类型名）—— 隐式变量推断与
    //   输入元件取名类型都靠它，缺表时只能靠目标引脚类型，两头都没有就报错。
    // catalog：被调 POU 签名表（FB/FUNCTION 的引脚类型、实例输出读取都靠它）。
    CfcCompileResult Compile(
        const std::string& pouName, const CfcGraph& graph,
        const std::vector<std::string>& externalVars = {},
        const StTypeTable* types = nullptr,
        const StPouCatalog* catalog = nullptr,
        const std::vector<std::pair<std::string, std::string>>* externalDecls = nullptr,
        CfcParamEmission paramEmission = CfcParamEmission::InitOncePerReset);
};

// 运算符名 -> ST 文本 的映射（对侧 CFC 的盒名就是运算符本身：
// [CO]CFCBoxElement.cs:1011-1078 的 OPERATORS 表，含 ADD/+ 这一类别名对、
// MIN/MAX 这类可变元数、MOVE/":="）。这里同时收 CODESYS 拼法与我方 FBD 块库
// 拼法，让工具箱不必为 CFC 再造一张表。
struct CfcOperatorInfo {
    const char* name;       // 盒名原文（大小写不敏感匹配）
    int arity;              // -1 = 可变（至少 2）
    bool infix;             // 中缀拼写
    const char* stText;     // 中缀时的 ST 记号；函数式时是 ST 函数名
    const char* resultType; // 结果类型（"BOOL"/"NUM"/"TIME"，NUM 再按实型传播）
};
const std::vector<CfcOperatorInfo>& CfcOperatorTable();
const CfcOperatorInfo* CfcFindOperator(const std::string& name);
// X_TO_Y 形态的转换盒名判定（对侧靠名字：[CO]CFCBoxElement.cs:782-806
// IsConversionOperator = Name.Contains("_TO_")）
bool CfcIsConversionName(const std::string& name, std::string& targetType);

} // namespace ladderapp
