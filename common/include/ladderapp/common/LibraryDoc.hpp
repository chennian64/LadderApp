#pragma once
// 库（.ldlib）—— IEC 61131-3 可复用单元：FUNCTION_BLOCK / FUNCTION POU + TYPE
// 声明 + 可选的全局变量表。CODESYS 的库管理器的极简实现：
//   1) 文件格式复用工程 JSON（format 3 的 pous + stTypes 子集 + library 元数据段），
//      工程序列化代码零重复，库文件本身也能被工程读取器直接打开；
//   2) 导入采用"拷贝进工程"语义（CODESYS 的 Import）：POU 进 ProjectDoc::pous、
//      TYPE 文本并入 ProjectDoc::stTypes，checkSyntax / refreshStSupport /
//      RuntimeEngine::LoadAndCompile 三条链路都按"工程自带 POU"处理，无需改动；
//   3) LibraryRef 只作台账：列表展示、删除库时反删对应 POU/TYPE、防同名重复导入。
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
    std::vector<PouDoc> pous;  // FB/FUNCTION POU（PROGRAM 不进库）
    std::string stTypes;       // TYPE ... END_TYPE 声明源文本
    std::vector<VarDecl> globals;  // 库自带的全局变量表（VAR_GLOBAL，常量包常见）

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
// LibraryRef 台账。整笔事务 —— 任何重名（POU/TYPE）都整体拒绝并返回 false，
// err 列出全部冲突项：不做静默跳过，半进来的库既编不过也撤不干净。
bool ImportLibrary(const LibraryDoc& lib, const std::string& file, ProjectDoc& doc,
                   LibraryImportResult& rep, std::string& err);

// 删除库：移除台账 ref、其 POU 与导入的 TYPE 块（未登记的不动）
void RemoveLibrary(ProjectDoc& doc, const std::string& name);

const LibraryRef* FindLibrary(const ProjectDoc& doc, const std::string& name);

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
