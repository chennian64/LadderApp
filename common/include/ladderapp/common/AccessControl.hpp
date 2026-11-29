#pragma once
// 设备侧的用户与组（对齐 CODESYS 设备编辑器的「用户和组」页的**最小诚实形态**）。
//
// 我方此前的"访问控制"只有两个共享令牌（`DeviceSettings::authToken/writeToken`）：
// 能回答"能不能做"，答不出"谁做的"，也没有"这个账号只能看不能改"这一档。更要紧的是
// **编辑器侧从来没发过令牌** —— 设备一旦配了令牌，上位机就连不上，等于这套访问控制
// 只在裸 socket 上可用。
//
// 本模块补的是身份：
//   · 用户（名字 + 组 + 口令派生值 + 启用位），口令**只存 PBKDF2-HMAC-SHA256 派生值**
//     （每用户独立随机盐），不存明文、也不存可逆密文；
//   · 组是**固定四档**（管理员 / 开发者 / 操作员 / 访客），每档一组权限位。
//     对侧允许自定义组与权限集，我方不做 —— 权限项的名字与边界没有反编译底账，
//     自造一套矩阵会变成"看起来对齐、其实各说各话"。固定四档能说清，也够用。
//
// 空用户表 = **不做身份校验**（既有部署必须还能连上），此时退回共享令牌那套语义。
// 一旦有用户，除 Hello/Ping/Identify/Login 外的服务都要求登录，并按组校验权限。
//
// 纯 C++17（无 Qt）：协议侧在 runtime/DeviceServer，界面在 editor/DeviceManager。
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ladderapp {

// 权限位（**数值即线格式**，不得重排；新增只能往后加）
enum Permission : unsigned {
    kPermView = 1u << 0,      // 看：状态 / 变量 / 日志 / 诊断 / Trace / 地址映射
    kPermWrite = 1u << 1,     // 写变量（SetVars）
    kPermForce = 1u << 2,     // 强制 / 撤强制
    kPermRunStop = 1u << 3,   // 运行 / 暂停 / 停止 / 断点 / 单步（"把现场钉住"也算这一类）
    kPermDownload = 1u << 4,  // 下载工程（换程序）
    kPermManage = 1u << 5,    // 改设备设置 / 网络 / 时钟 / 用户
    kPermAll = 0x3Fu,
};

// 权限位的稳定名字（线格式与界面共用；顺序即显示顺序）
struct PermissionName {
    unsigned bit;
    const char* id;   // 线格式用（英文，稳定）
    const char* zh;   // 界面显示
};
const std::vector<PermissionName>& PermissionNames();
std::string PermissionListText(unsigned mask);  // "View, Write, Force"
unsigned PermissionMaskFromIds(const std::vector<std::string>& ids);

// 固定组（数值即线格式的组序号，不得重排）
struct GroupDef {
    const char* id;    // 线格式 / 落盘用（"Administrator" …）
    const char* zh;    // 界面显示
    unsigned mask;
};
const std::vector<GroupDef>& BuiltinGroups();
const GroupDef* FindGroup(const std::string& id);   // 大小写不敏感；未知返回 nullptr

struct UserAccount {
    std::string name;
    std::string group = "Guest";
    std::string salt;   // hex（16 字节随机）
    std::string hash;   // hex（PBKDF2 派生值，见 kPasswordIterations）
    bool enabled = true;

    bool HasPassword() const { return !salt.empty() && !hash.empty(); }
    unsigned Mask() const;
};

// 派生迭代次数：判据里要跑几十次校验，取 12000 是"能感觉到、但不拖慢测试"的折中。
// 对侧的口令存储方式没有底账，这个数值**不声称与对侧一致**。
inline constexpr unsigned kPasswordIterations = 12000;
inline constexpr std::size_t kMinPasswordLength = 4;

// 口令复杂度策略（对齐 §2.5）：缺省保持 minLength=4 且不强制字符类，
// 兼容既有工程与测试；管理员可按需收紧最小长度与大小写/数字/特殊字符要求。
struct PasswordPolicy {
    int minLength = static_cast<int>(kMinPasswordLength);   // 4..64
    bool requireUpper = false;
    bool requireLower = false;
    bool requireDigit = false;
    bool requireSpecial = false;

    bool IsDefault() const {
        return minLength == static_cast<int>(kMinPasswordLength) &&
               !requireUpper && !requireLower && !requireDigit && !requireSpecial;
    }
    nlohmann::json ToJson() const;
    static bool FromJson(const nlohmann::json& j, PasswordPolicy& out, std::string& err);
};
bool ValidatePasswordPolicy(const std::string& password, const PasswordPolicy& policy,
                            std::string& err);

// 随机十六进制串（std::random_device；用于盐与会话令牌）
std::string RandomHex(std::size_t bytes);

// 生成/校验口令。MakeUser 会新建随机盐；VerifyPassword 用恒定时间比较。
UserAccount MakeUser(const std::string& name, const std::string& group,
                     const std::string& password);
bool VerifyPassword(const UserAccount& user, const std::string& password);

// 口令派生值（判据用：给定盐与口令应得到确定的串）
std::string DerivePasswordHash(const std::string& password, const std::string& saltHex);

struct AccessConfig {
    std::vector<UserAccount> users;
    PasswordPolicy policy;

    // 空表 = 不做身份校验（既有部署）；界面上要明确提示这是"不设防"状态
    bool IsDefault() const { return users.empty(); }
    const UserAccount* Find(const std::string& name) const;   // 大小写不敏感
    // 启用中的管理员数量（SetUsers 用它拦"把最后一个管理员删掉/降级"）
    int EnabledAdminCount() const;

    nlohmann::json ToJson() const;
    static bool FromJson(const nlohmann::json& j, AccessConfig& out, std::string& err);

    // 整体替换用户表（界面的"保存"与协议的 SetUsers 共用同一套校验）：
    //   · 名字非空、去重（大小写不敏感）、组必须存在；
    //   · 每个用户必须有口令（空口令的账号等于没有账号）；
    //   · 替换后必须**至少留一个启用中的管理员** —— 否则保存那一刻就把自己锁在门外。
    // 失败时 out 不动，err 列出全部问题（不做"部分保存"）。
    static bool ValidateAndReplace(const AccessConfig& next, AccessConfig& out,
                                   std::string& err);
};

}  // namespace ladderapp
