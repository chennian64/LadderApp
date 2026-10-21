#pragma once
// 表达式求值（监视表 + 报警 Deactivation 共用的唯一实现）。
//
// 只做**读**：变量、常量、算术 / 比较 / 逻辑 / 括号、**IEC 标准函数调用**。
// 没有赋值、没有用户函数（POU）调用 —— 那要整台解释器，不是监视窗的活。
//
// 函数族的语义**跟工程侧同一份**：名单与边界条件取自 stengine/StBuiltins（ST/IL 共用
// 的那一套 lowering）与 irvm 的 Op 实现。理由很实在 —— 监视窗显示的必须是程序真会
// 算出来的那个数；两边各按一套口径算，这扇窗口就没有意义了。逐条对照见
// docs/CODESYS未对齐子系统盘点 §52。
//
// 数组下标**按槽名原样通过**（`G_ARR[3]` / `G_M[1][0]` / `G_ARR[3].B`）：解释器的
// 变量槽是扁平名，数组元素就叫这个（stengine/StTypeLeaves 铺叶子名的同一口径，
// OPC UA 节点与符号页都按它查槽），所以下标不需要表达式层的语义 —— 名字过到查找，
// 越界/不存在由查找点名报错。成员访问同样写成扁平名（`Axis1.Status`）。
//
// 报警抑制表达式（AlarmDef/AlarmGroupDef::deactivation）走同一个 Eval：它在运行期
// 由 RuntimeEngine 提供带类型的变量查找，编辑器侧用同一份语法校验挡掉坏表达式。
// 两份实现迟早会对同一个表达式给出不同结果，所以这里没有"报警专用的简化求值器"。
//
// 纯 C++17、无 Qt：判据可以脱离 GUI 直接跑（见 test/unit/expr_eval_test.cpp）。
#include <functional>
#include <string>

namespace ladderapp {
namespace expreval {

enum class Kind { Int, Real, Bool, Str };

struct Value {
    Kind kind = Kind::Int;
    long long i = 0;
    double d = 0.0;
    std::string s;

    static Value Int(long long v);
    static Value Real(double v);
    static Value Bool(bool v);
    static Value Str(std::string v);
};

// 变量查找：返回 false = 没有这个变量。求值器据此**点名报错**，
// 不把它静默当 0 —— "表达式恒为 0"是最难查的一种监视结果。
using Lookup = std::function<bool(const std::string& name, Value& out)>;

// 变量**声明类型**查询（IEC 类型名原文，可带子界/数组后缀，如 "WORD"、"INT[0..9]"）。
// 不是必需的：给了它才做这两件事，不给就按"类型未知"处理 ——
//   1) 位移/旋转（SHL/SHR/ROL/ROR）按操作数的声明位宽回绕。解释器的
//      `DeclaredWidth` 也是这个口径，宽度查不到时同样退回 64 位存储宽度；
//   2) 类型转换族（`<源>_TO_<目标>` / `ANY_TO_<目标>` / `TO_<目标>`）按目标位宽
//      与符号性收尾（BYTE_TO_INT 的零扩展、INT_TO_BYTE 的截断）。
// 只对**裸变量名**问类型：表达式没有"声明"可言，硬猜一个会比 64 位缺省更糟。
using TypeOf = std::function<std::string(const std::string& name)>;

// 求值。失败时 why 给出 "第 N 列：..." 形式的原因（列号 1 基，指表达式原文）。
bool Eval(const std::string& text, const Lookup& lookup, Value& out, std::string& why);
// 同上，另带声明类型查询（位宽与转换用；见 TypeOf）。
bool Eval(const std::string& text, const Lookup& lookup, const TypeOf& typeOf, Value& out,
          std::string& why);

// 只查词法与**语法骨架**：变量名/类型由调用方在运行期或装载期另行校验。
// 报警配置在工程里只是一段文本，装载时就该把"少一个右括号"挡下来，而不是等到
// 第一拍求值失败才发现；这里不接变量表，所以不能拿 Eval + 假变量代替
//（那会把 NOT someBool 误判成类型错误）。
// 函数名与实参个数**在这里查**：它们不像变量名那样依赖运行期 —— 名字表是闭合的，
// 拼错 `ABS` 或写成 `ABS(a, b)` 属于装载期就能定死的错。
bool Validate(const std::string& text, std::string& why);

// 显示文本：BOOL 打 TRUE/FALSE，REAL 去掉多余的尾零，字符串带单引号。
std::string Format(const Value& v);

} // namespace expreval
} // namespace ladderapp
