#pragma once
// ST 声明块（VAR ... END_VAR）的双向转换器：源码文本 <-> VarDecl 表。
// 供三处复用：POU 变量表的"表格/代码"两种形态、输入助手从 POU 源码抽形参
// 接口（名字/类型/段/注释）、以及 .ldproj 里声明表的规范化落盘。
//
// 规范文本形态（每列都有可逆的写法，往返不丢信息）：
//   VAR_INPUT                      <- VarDecl.cls
//     {attribute 'retain'}         <- VarDecl.retain
//     {attribute 'constant'}       <- VarDecl.constant
//     {attribute 'public'}         <- VarDecl.access（"public"/"private"，默认不写）
//     {attribute 'edge_detect'}    <- VarDecl.attrs 里的每一项
//     push_b AT %MW100 : BOOL := FALSE;   (* 按钮 *)
//     ^name   ^address ^type      ^initText   ^comment
// 解析器容忍：一行多名字（a, b : INT;）、:= 的数组初值（[1,2,3]）、行尾 //
// 注释、(* *) 块注释跨行、END_VAR 后的分号、大小写混用。表格表达不了的行
// （未知 pragma、奇形声明）收进 unparsed，生成时按类别回填，保证往返无损。
#include <string>
#include <vector>
#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {

struct StDeclParseResult {
    std::vector<VarDecl> vars;
    // 无法入表的原始行（含其所属类别，空串表示块外），生成时原样写回
    std::vector<std::pair<std::string, std::string>> unparsed;
};

// 解析声明文本（可以只含 VAR 块，也可以含 PROGRAM/FUNCTION_BLOCK 头与实现体，
// 只取其中的声明段）
StDeclParseResult ParseStDecls(const std::string& text);

// 生成声明文本：按 VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT/VAR_TEMP/VAR 的固定次序
// 分块，同段内按行序；unparsed 里的散行附在对应块尾部
std::string GenerateStDeclText(const std::vector<VarDecl>& vars,
    const std::vector<std::pair<std::string, std::string>>& unparsed = {});

// 类别关键字归一：INPUT/VAR_INPUT -> "VAR_INPUT"；无法识别 -> "VAR"
std::string StClassKeyword(const std::string& cls);

// 该类别是否声明 POU 接口（VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT）
bool StIsInterfaceClass(const std::string& cls);

} // namespace ladderapp
