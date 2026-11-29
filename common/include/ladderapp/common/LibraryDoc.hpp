#pragma once
// 库（.ldlib）—— IEC 61131-3 可复用单元：FUNCTION_BLOCK / FUNCTION POU + TYPE
// 声明 + 可选的全局变量表。CODESYS 的库管理器的极简实现：
//   1) 文件格式复用工程 JSON（format 3 的 pous + stTypes 子集 + library 元数据段），
//      工程序列化代码零重复，库文件本身也能被工程读取器直接打开；
//   2) 导入采用"拷贝进工程"语义（CODESYS 的 Import）：POU 进 ProjectDoc::pous、
//      TYPE 文本并入 ProjectDoc::stTypes，checkSyntax / refreshStSupport /
//      RuntimeEngine::LoadAndCompile 三条链路都按"工程自带 POU"处理，无需改动；
//   3) LibraryRef 只作台账：列表展示、删除库时反删对应 POU/TYPE、防同名重复导入。
// 库分两个级别（按 POU 的 language 区分，不是文件级开关）：
//   · 源码级（st/il/fbd/sfc/ld）：带源码，导入后可查看、可调试；
//   · IR 级（language == "ir"）：POU 只有编译产物（ir.ops）+ 接口声明表（vars），
//     没有任何源码 —— 导入后可调用、可监视变量，但看不到实现、不能调试。
//     编译/链接按"保存期产物直接用"处理（与 LD POU 的 ir.ops 同一待遇）。
//     导出端（编辑器库管理器"创建库"的 IR 级选项）负责把源码 POU 编译成 IR 并
//     剥掉全部源码字段；ST POU 的接口从声明段抽出填进 vars（含 FUNCTION 返回值
//     变量 = 与 POU 同名的 VAR 声明，非 ST 族的既有约定）。
// 纯 C++17（无 Qt）：UI 在 editor/LibraryManagerDialog.{h,cpp}。
#pragma once
#include <string>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {

struct LibraryDoc {
    std::string name;        // 库名（工程内唯一键）
    std::string version;
    std::string vendor;
    std::string description;
    std::vector<LibraryDep> dependencies;  // 该库依赖的库（导入期校验，见 LibraryVersion.hpp）
    std::vector<PouDoc> pous;  // FB/FUNCTION POU（PROGRAM 不进库）
    std::string stTypes;       // TYPE ... END_TYPE 声明源文本
    std::vector<VarDecl> globals;  // 库自带的全局变量表（VAR_GLOBAL，常量包常见）
    std::vector<LibraryParam> params;  // 库参数表（CODESYS Parameter List）

    std::string SaveToString(std::string* err = nullptr) const;
    static bool LoadFromString(const std::string& text, LibraryDoc& out, std::string& err);
    static bool LoadFromFile(const std::string& path, LibraryDoc& out, std::string& err);
    bool SaveToFile(const std::string& path, std::string& err) const;
};

// 导入结果：实际入库的条目（界面提示用）。
struct LibraryImportResult {
    std::vector<std::string> pous;
    std::vector<std::string> types;
    std::vector<std::string> globals;
};

// 把库并入工程：POU 拷入 doc.pous，TYPE 文本并入 doc.stTypes，成功后登记
// LibraryRef 台账。整笔事务 —— 任何重名（POU/TYPE）、版本约束不满足、依赖缺失
// 都整体拒绝并返回 false，err 列出全部冲突项：不做静默跳过，半进来的库既编不过
// 也撤不干净。
// constraint = 工程侧对该库记的版本约束（"" = 任意，老工程与"添加库"默认）；
// lib.dependencies 必须在 doc 里已存在且满足各自约束（见 MissingLibraryDependencies）。
bool ImportLibrary(const LibraryDoc& lib, const std::string& file, ProjectDoc& doc,
                   LibraryImportResult& rep, std::string& err,
                   const std::string& constraint = std::string());

// 删除库：移除台账 ref、其 POU 与导入的 TYPE 块（未登记的不动）
void RemoveLibrary(ProjectDoc& doc, const std::string& name);

// 更新库 = "按台账撤掉旧内容 + 按新文件导入"两笔，但对外必须是一笔：
// 在副本上做，成功了才写回。失败时 doc 一字不动 —— 否则"新版本不满足约束"这类
// 拒绝会把工程里的旧库一起带走，用户看到的只是一句"更新被拒绝"，库却没了。
// 台账上原有的版本约束（constraint）跟着新版本继续生效。
bool UpdateLibrary(ProjectDoc& doc, const std::string& name, const LibraryDoc& lib,
                   const std::string& file, LibraryImportResult& rep, std::string& err);

const LibraryRef* FindLibrary(const ProjectDoc& doc, const std::string& name);

// 应用库参数覆写：更新 LibraryRef::params 并将各参数生效值同步写入 doc.globals
// 中对应 VarDecl::init（不存在则补充登记进 doc.globals 与 ref.globals）。
bool ApplyLibraryParams(ProjectDoc& doc, const std::string& libName,
                        const std::vector<LibraryParam>& params, std::string& err);

// ---- TYPE 文本块工具（工程 stTypes 与库 stTypes 同一形态）----
// 已声明的 TYPE 名（按出现顺序，重复只留一个）
std::vector<std::string> DeclaredTypeNames(const std::string& stTypes);
// 取出指定 TYPE 块的文本（大小写不敏感；未列名的不取）—— 导出库只打包用户勾选
// 的类型，不是整段 stTypes 倒出去。
std::string SelectTypeBlocks(const std::string& stTypes, const std::vector<std::string>& names);
// 按名删除 TYPE ... END_TYPE 块；未列名的文本原样保留（末尾无换行也算一个块，
// 不吞文本——删库绝不能吃掉用户手写的类型声明）。
void RemoveTypeBlocks(std::string& stTypes, const std::vector<std::string>& names);

} // namespace ladderapp
