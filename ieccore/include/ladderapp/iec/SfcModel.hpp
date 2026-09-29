#pragma once
// ieccore 模块：SFC（顺序功能图，Sequential Function Chart）数据模型。
// 图 = 步（Step，可挂动作块）+ 有向转换（Transition，条件为 ST 表达式）
//     + 动作定义（Action，主体为 ST 语句序列）。
// 选择分支 = 同一源步的多条转换（同拍为真时按 (priority, 图形顺序) 取第一条触发）；
//   并行分支 = 单转换多目标（分叉）/ 多源单目标（汇合，IEC 61131-3 双横线语义：
//   fire = 所有源步激活 AND 条件，触发后所有目标步同时激活）。
//   一个转换不能同时多源又多目标 —— 标准里那是两个图形，编译器报错（不静默）
// 限定符（IEC 61131-3 的动作限定符全集，11 个）：
//   N（步激活期间执行）/ S（置位存储）/ R（复位存储）/ P（激活沿脉冲）/
//   P1（= P）/ P0（失活沿脉冲）/ L（限时，步激活期间至多执行 t）/
//   D（延时，步激活 t 之后执行）/ SD（延时置位存储，延时到即置位且此后保持）/
//   DS（延时置位存储，延时未到就失活则取消）/ SL（置位存储 + t 后自动复位）。
// 后五个是**定时限定符**，动作时间取 TIME 字面量或运行期变量（见 SfcActionAssoc）。
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {

// 动作体的语言。IEC 61131-3 的动作体不要求必须是 ST（IL 也是文本语言，matiec 的
// body_state 两种都认），所以这里带上语言字段；名单与限定符表同一口径 —— 只在
// SfcSupportedActionLanguages() 一处定义，编辑器下拉、JSON 校验、编译分派都问它。
// "ST" 是默认值，也是所有**没有 lang 字段**的旧工程的语义（读到空即按 ST）。
const std::vector<std::string>& SfcSupportedActionLanguages();
bool SfcIsValidActionLanguage(const std::string& lang);   // 大小写不敏感；空串=默认 ST

struct SfcAction {
    std::string name;      // 动作名（唯一）
    std::string body;      // 语句体（可空：仅作 S/R 存储标志使用）
    std::string language = "ST";   // "ST" | "IL"
};

// 动作挂接（步 → 动作）：限定符 + 定时量。
// time 只对定时限定符有意义，取值二选一：
//   · TIME 字面量（"T#100ms" / "100ms"，编译期折成毫秒）
//   · 变量名（编译期取运行期的当前值；IEC 的动作时间只许字面量，
//     matiec 的 action_time 接受变量，本项目跟随参考）
// 定时量在编译期逐个校验（字面量解析失败且不是已知变量名 → 报错，不静默当 0）。
struct SfcActionAssoc {
    std::string action;
    std::string qualifier = "N";
    std::string time;
};

struct SfcStep {
    std::string id;      // 唯一 id（编辑器生成）
    std::string name;    // 步名（如 Step0；唯一）
    bool initial = false;
    double x = 0, y = 0; // 画布坐标
    std::vector<SfcActionAssoc> actions;  // 挂接的动作块
};

struct SfcTransition {
    std::string id;
    std::vector<std::string> from;  // 源步 id（汇合转换 >1，须全部激活才可能触发）
    std::vector<std::string> to;    // 目标步 id（分叉转换 >1，触发后全部激活）
    std::string condition;          // ST 布尔表达式（引用共享变量表）
    // 转换优先级（IEC 61131-3 的 "(PRIORITY := n)"，跟随参考 matiec 的
    // transition_priority）。同源转换同拍为真时只有排序最前的一条触发：
    // 先比 priority（数字小的先判定），相同再比声明（图形）顺序；0 = 未指定，
    // 与显式写 0 等价 —— 于是未指定的转换排在显式正优先级之前、负优先级之后
    //（参考的插入规则：按升序插到第一个严格更大者之前，未指定者按序追加）。
    int priority = 0;
};

struct SfcChart {
    std::vector<SfcAction> actions;
    std::vector<SfcStep> steps;
    std::vector<SfcTransition> transitions;
};

// 受支持的动作限定符 —— 单一事实源：编辑器下拉、JSON 校验、编译检查共用此表。
// 此前四处各自硬编码 N/S/R/P，新增限定符（L/D/SD/DS/SL/P0/P1）时极易漏改某处而
// 静默丢数据。补限定符 = 改这里 + SfcCompiler 的执行侧。
const std::vector<std::string>& SfcSupportedQualifiers();
bool SfcIsValidQualifier(const std::string& q);
// 定时限定符（需要动作时间）：L/D/SD/DS/SL。判断只有这一处 —— 编辑器据它启用
// 时间输入框，编译器据它决定是否要求动作时间。
bool SfcIsTimedQualifier(const std::string& q);

// JSON 互转（schema version:2 —— from/to 恒为数组；v1 字符串端点仍可加载）。
// priority 是增量字段：只在非 0 时写出，缺省 0 = 未指定，不需要升版本
nlohmann::json SfcToJson(const SfcChart& c);
bool SfcFromJson(const nlohmann::json& j, SfcChart& out, std::string& err);

} // namespace ladderapp
