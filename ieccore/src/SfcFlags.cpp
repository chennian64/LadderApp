#include "ladderapp/iec/SfcFlags.hpp"

#include <cctype>

namespace ladderapp {

namespace {

// 大小写不敏感全等（IEC 标识符口径；SfcCompiler.cpp 的匿名命名空间里有一份
// 同款实现，这里自用一份 —— ieccore 内各 Translation Unit 本就各自持有）。
bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}

const SfcFlagInfo kFlags[kSfcFlagCount] = {
    // 名字/类型与 CODESYS FlagDefinition.cs:7 的两张表逐字一致（含哨兵 MAX
    // 与分析两项的对侧类型原文）；implemented 只对延后两项为 false。
    {"SFCEnableLimit", "BOOL", true},
    {"SFCInit", "BOOL", true},
    {"SFCReset", "BOOL", true},
    {"SFCQuitError", "BOOL", true},
    {"SFCPause", "BOOL", true},
    {"SFCError", "BOOL", true},
    {"SFCTrans", "BOOL", true},
    {"SFCErrorStep", "STRING", true},
    {"SFCErrorPOU", "STRING", true},
    {"SFCCurrentStep", "STRING", true},
    {"SFCTip", "BOOL", true},
    {"SFCTipMode", "BOOL", true},
    {"MAX", "FFFFFF", false},   // 哨兵：对侧 FLAGS_VARIABLE_TYPE 里就是这个占位
    {"SFCErrorAnalyzation", "STRING", true},
    {"SFCErrorAnalyzationTable",
     "ARRAY [0..TABLE_UPPER_BOUND] OF ExpressionResult", false},
};

} // namespace

const SfcFlagInfo& SfcFlagInfoOf(SfcFlag f) {
    const int i = static_cast<int>(f);
    return kFlags[i >= 0 && i < kSfcFlagCount ? i : 0];
}

std::vector<SfcFlag> SfcImplementedFlags() {
    std::vector<SfcFlag> v;
    for (int i = 0; i < kSfcFlagCount; ++i) {
        const SfcFlag f = static_cast<SfcFlag>(i);
        if (SfcFlagImplemented(f)) v.push_back(f);
    }
    return v;   // 13 项：SFCErrorAnalyzationTable（依赖对侧 Analyzation 库）与 MAX 哨兵不在内
}

bool SfcFlagTarget(const std::string& pouName, SfcFlag f,
                   const std::vector<std::string>& externalVars,
                   const std::vector<std::pair<std::string, std::string>>* externalDecls,
                   std::string* out, bool* bound, std::string* typeError) {
    const SfcFlagInfo& fi = SfcFlagInfoOf(f);
    for (const std::string& n : externalVars) {
        if (!IEquals(n, fi.name)) continue;
        // 声明拼写优先（保大小写）；给得出声明表就核对类型
        if (externalDecls != nullptr) {
            for (const auto& d : *externalDecls) {
                if (!IEquals(d.first, fi.name)) continue;
                if (!IEquals(d.second, fi.type)) {
                    if (typeError != nullptr)
                        *typeError = std::string("标志 ") + fi.name + " 要求类型 " +
                                     fi.type + "，工程变量表里声明为 " + d.second +
                                     "（CODESYS 语义：标志与同名工程变量是同一个变量，"
                                     "类型必须一致）";
                    return false;
                }
                break;
            }
        }
        if (out != nullptr) *out = n;
        if (bound != nullptr) *bound = true;
        return true;
    }
    if (out != nullptr) *out = SfcFlagVarName(pouName, f);
    if (bound != nullptr) *bound = false;
    return true;
}

} // namespace ladderapp
