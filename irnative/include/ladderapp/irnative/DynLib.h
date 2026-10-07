#pragma once
// irnative 模块：跨平台动态库加载的最小封装。
// 只做三件事：加载、按名取符号、卸载 —— 不引入任何平台类型到调用方。
#include <string>

namespace ladderapp {
namespace native {

class DynLib {
public:
    DynLib() = default;
    ~DynLib();
    DynLib(const DynLib&) = delete;
    DynLib& operator=(const DynLib&) = delete;
    DynLib(DynLib&& o) noexcept;
    DynLib& operator=(DynLib&& o) noexcept;

    // 加载动态库。失败返回 false，错误文本写入 err。
    // 注意：Windows 下加载目录需要有 DLL 搜索权限，且生成的 DLL 依赖的运行库
    // 必须能找到 —— 编译器驱动会把它自己的运行库一并链接进来（见 CToolchain）。
    bool Open(const std::string& path, std::string& err);
    void Close();
    bool IsOpen() const { return handle_ != nullptr; }

    // 按名取符号（C 名字，无修饰）。找不到返回 nullptr。
    void* Symbol(const std::string& name) const;

    const std::string& Path() const { return path_; }
    // 最近一次失败的错误文本（由本平台 API 给出，不是我们自己编的）
    static std::string LastErrorText();

private:
    void* handle_ = nullptr;
    std::string path_;
};

} // namespace native
} // namespace ladderapp
