#pragma once
// 表达式求值（监视表 + 报警 Deactivation 共用的唯一实现）。
//
// 只做**读**：变量、常量、算术 / 比较 / 逻辑 / 括号。没有赋值、没有函数调用。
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

// 求值。失败时 why 给出 "第 N 列：..." 形式的原因（列号 1 基，指表达式原文）。
bool Eval(const std::string& text, const Lookup& lookup, Value& out, std::string& why);

// 只查语法与词法：变量名/类型由调用方在运行期或装载期另行校验。
// 报警配置在工程里只是一段文本，装载时就该把"少一个右括号"挡下来，而不是等到
// 第一拍求值失败才发现；这里不接变量表，所以不能拿 Eval + 假变量代替
//（那会把 NOT someBool 误判成类型错误）。
bool Validate(const std::string& text, std::string& why);

// 显示文本：BOOL 打 TRUE/FALSE，REAL 去掉多余的尾零，字符串带单引号。
std::string Format(const Value& v);

} // namespace expreval
} // namespace ladderapp
