#pragma once
// 库的版本约束与依赖关系（CODESYS 库管理器的两条硬语义，纯 C++17 无 Qt）。
//
// ① **版本约束**：工程引用一个库时记录一个"有效版本"约束（CODESYS 列表里那列的
//    原名就是 "有效的版本"）。约束不参与解析的话，"更新库"可以悄悄换成一个不兼容
//    的旧版/新版，而工程里看起来什么都没变 —— 现场最难归因的一类问题。
//    语法（最小可用子集，未反编译取证）：
//        "*"            任意版本（缺省；老工程没这个字段时就是这个意思）
//        ">=1.2.0.0"    "> / >= / < / <= / =" 五个比较符
//        "1.2.0.0"      恰好 1.2.0.0（等价 "=1.2.0.0"）
//    版本号 = 1..4 段点分非负整数，缺段补 0（"1.2" == "1.2.0.0"），超过 4 段或
//    段内非数字视为**非法**。非法串一律不放过：调用方要么拒收，要么明确报错，
//    不能当"任意"处理 —— 把笔误当任意，等于把约束静默作废。
//
// ② **依赖**：库可以引用别的库。我方库表是平表，所以"导入 A 时 A 依赖的 B 必须
//    已经在工程里"是最小诚实形态（不做连带导入，那是另一个产品面）。缺失依赖
//    整笔拒绝并列出全部缺失项 —— 半进来的库既编不过也撤不干净。
//
// 依赖只给库管理器用：导入 = 把 POU/TYPE 拷进工程，运行期看不到库，也不需要看到。
#include <string>
#include <vector>

namespace ladderapp {

struct ProjectDoc;   // ProjectDoc.hpp

// 一条依赖（库名 + 该库的版本约束）。约束空 = 任意。
struct LibraryDep {
    std::string name;
    std::string constraint;
};

// ---- 版本号 / 版本约束 ----

// 解析版本号到 4 段（缺段补 0）。合法返回 true；空串、超 4 段、段内非数字、
// 段值超出 [0, kMaxVersionPart] 都返回 false 并把原因写进 why。
bool ParseLibraryVersion(const std::string& text, int out[4], std::string& why);

// 规范化展示用（"1.2" -> "1.2.0.0"；非法原样返回，由调用方决定怎么提示）
std::string NormalizeLibraryVersion(const std::string& text);

// 约束串是否满足实际版本。约束空串或 "*" = 任意。任一侧非法返回 false，
// why 说明是谁非法（约束串笔误 vs 库没写版本号）。
bool IsConstraintSatisfied(const std::string& constraint, const std::string& actual,
                           std::string& why);

// ---- 依赖校验（导入期）----

// deps 中每个库都必须已在 doc 中装载，且实际版本满足约束。返回错误条目（逐条
// 人话，空 = 全满足）。自依赖（库声明依赖自己）也在这里拦。
std::vector<std::string> MissingLibraryDependencies(const ProjectDoc& doc,
                                                    const std::vector<LibraryDep>& deps);

// 工程现有库台账上的依赖环检测（A→B 且 B→A）。返回环路径（"A -> B -> A"），
// 空 = 无环。环不拦导入（入库时还没闭合成环），但必须在界面上点名 —— 依赖环
// 没有加载顺序可言，是工程自身的病。
std::vector<std::string> FindLibraryDependencyCycle(const ProjectDoc& doc);

} // namespace ladderapp
