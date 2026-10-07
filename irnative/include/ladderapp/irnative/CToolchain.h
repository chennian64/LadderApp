#pragma once
// irnative 模块：本机 C 编译器探测与驱动。
//
// "多平台"这件事的全部落点在这里：本模块自己不含任何指令编码器，平台适配
// 全靠"找一台本机 C 编译器，把生成器产出的 C99 源码编成动态库"。于是只要
// 目标平台有 C 编译器，后端就能工作，且天然覆盖 x86-64 / AArch64 / RISC-V /
// 以及未来任何架构 —— 不需要为每种指令集各写一套发射器。
//
// 探测顺序（先到先用）：
//   1. 环境变量 LADDER_IRCC          —— 运维显式指定，最高优先
//   2. PATH 里的 cc / gcc / clang    —— POSIX 常规、Windows 装了 MinGW 的情形
//   3. Windows: Qt 工具链自带的 MinGW —— 本仓库开发机上的既有事实源
//                                   （Qt6 安装目录下的 Tools/mingw*_64）
//   4. Windows: MSVC cl.exe          —— 经 vswhere 找 vcvars64.bat 并注入环境
#include <string>
#include <vector>

namespace ladderapp {
namespace native {

// 编译器家族：决定命令行参数形态（GCC 系 vs MSVC 系）。
enum class CcFamily {
    None = 0,
    GccLike,  // gcc / clang / cc：-shared -fPIC -O2 -o
    Msvc      // cl.exe：/LD /O2 /Fe:
};

// 一次编译请求。
struct CcRequest {
    std::string sourcePath;               // 输入 .c
    std::string outputPath;               // 输出 .dll / .so / .dylib
    int optLevel = 2;                     // 0/1/2/3，0 = -O0（排查"是不是优化引起差异"时用）
    std::vector<std::string> includeDirs; // -I：生成的 C 要 include LadderAbi.h
};

// 编译诊断：成功时 output 里是编译器 stdout/stderr 的合并文本（通常是空），
// 失败时是编译器报错原文 —— 直接透传给调用方，不做二次加工，
// 因为报错里带行列号的原文比任何转述都有用。
struct CcResult {
    bool ok = false;
    std::string output;
    std::string command;  // 实际执行的命令行（错误诊断与复现用）
    int exitCode = -1;
};

class CToolchain {
public:
    CToolchain() = default;

    // 探测本机可用的 C 编译器。失败时 err 说明"找过了哪些位置"。
    bool Detect(std::string& err);
    // 直接指定编译器（跳过探测；测试与特殊部署用）
    void UseCompiler(const std::string& exe, CcFamily family);
    // 追加额外的探测目录（例如宿主知道自己捆绑的 MinGW 在哪）
    void AddSearchDir(const std::string& dir) { extraDirs_.push_back(dir); }

    bool Available() const { return family_ != CcFamily::None; }
    CcFamily Family() const { return family_; }
    // 人类可读的编译器标识（日志/诊断面板展示用）
    std::string Describe() const;
    const std::string& CompilerPath() const { return compiler_; }

    // 编译成动态库。outputPath 的扩展名由调用方给全（本函数不猜）。
    CcResult Compile(const CcRequest& req) const;

    // 本平台动态库的默认后缀（".dll" / ".so" / ".dylib"）
    static const char* SharedLibSuffix();

private:
    // 在 dir 下找 gcc（Windows 上还有 clang/cc 的变体）
    static std::string ProbeGccInDir(const std::string& dir);
    // Windows: 用 vswhere 定位 VS 安装，再找 vcvars64.bat
    bool ProbeMsvc(std::string& exe, std::string& vcvars) const;

    CcFamily family_ = CcFamily::None;
    std::string compiler_;   // 可执行文件全路径
    std::string vcvars_;     // MSVC 专用：编译前要 call 的 vcvars 批处理
    std::vector<std::string> extraDirs_;
};

// 执行命令行并捕获合并输出（内部按平台走 CreateProcess+popen）。
// 暴露出来是为了让测试能验证"编译器确实存在于该路径"。
int RunCommandLine(const std::string& cmdline, std::string& output);

} // namespace native
} // namespace ladderapp
