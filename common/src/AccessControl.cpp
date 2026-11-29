#include "ladderapp/common/AccessControl.hpp"

#include <algorithm>
#include <cctype>
#include <random>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include "ladderapp/common/Sha256.hpp"

namespace ladderapp {
namespace {

std::string Upper(const std::string& s)
{
    std::string o = s;
    for (auto& c : o) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return o;
}

std::string Trim(const std::string& s)
{
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

}  // namespace

const std::vector<PermissionName>& PermissionNames()
{
    static const std::vector<PermissionName> kNames = {
        {kPermView, "view", "查看"},
        {kPermWrite, "write", "写变量"},
        {kPermForce, "force", "强制"},
        {kPermRunStop, "runstop", "运行/停止"},
        {kPermDownload, "download", "下载程序"},
        {kPermManage, "manage", "管理设备"},
    };
    return kNames;
}

std::string PermissionListText(unsigned mask)
{
    std::string s;
    for (const auto& n : PermissionNames()) {
        if ((mask & n.bit) == 0) continue;
        if (!s.empty()) s += ", ";
        s += n.id;
    }
    return s;
}

unsigned PermissionMaskFromIds(const std::vector<std::string>& ids)
{
    unsigned mask = 0;
    for (const auto& id : ids) {
        for (const auto& n : PermissionNames())
            if (Upper(n.id) == Upper(Trim(id))) mask |= n.bit;
    }
    return mask;
}

const std::vector<GroupDef>& BuiltinGroups()
{
    // 四档的划分口径（**我方读法**，对侧权限项名称与边界未反编译取证）：
    //   · 管理员：全权，含改设备设置与用户表；
    //   · 开发者：能改程序、能强制、能启停，但动不了设备设置与用户（"能调机器，
    //     不能改这台机器的门锁"）；
    //   · 操作员：能启停、能写变量，不能改程序、不能强制（强制会覆盖程序输出，
    //     现场排故常用，但它同时也是"让程序看起来正常"的最快手段，留给开发者）；
    //   · 访客：只看。
    static const std::vector<GroupDef> kGroups = {
        {"Administrator", "管理员", kPermAll},
        {"Developer", "开发者",
         kPermView | kPermWrite | kPermForce | kPermRunStop | kPermDownload},
        {"Operator", "操作员", kPermView | kPermWrite | kPermRunStop},
        {"Guest", "访客", kPermView},
    };
    return kGroups;
}

const GroupDef* FindGroup(const std::string& id)
{
    const std::string key = Upper(Trim(id));
    for (const auto& g : BuiltinGroups())
        if (Upper(g.id) == key) return &g;
    return nullptr;
}

unsigned UserAccount::Mask() const
{
    const GroupDef* g = FindGroup(group);
    return g == nullptr ? 0u : g->mask;   // 未知组 = 无权限（不是"全权限"）
}

std::string RandomHex(std::size_t bytes)
{
    std::vector<std::uint8_t> buf(bytes);
    bool filled = false;
#ifdef _WIN32
    if (bytes > 0) {
        using BCryptGenRandomFn = long(WINAPI*)(void*, unsigned char*, unsigned long, unsigned long);
        static HMODULE hBcrypt = ::LoadLibraryW(L"bcrypt.dll");
        static BCryptGenRandomFn pGen =
            hBcrypt != nullptr
                ? reinterpret_cast<BCryptGenRandomFn>(::GetProcAddress(hBcrypt, "BCryptGenRandom"))
                : nullptr;
        // BCRYPT_USE_SYSTEM_PREFERRED_RNG = 0x00000002
        if (pGen != nullptr &&
            pGen(nullptr, buf.data(), static_cast<unsigned long>(buf.size()), 0x00000002UL) == 0) {
            filled = true;
        }
    }
#endif
    if (!filled) {
        std::random_device rd;
        std::uint32_t acc = rd();
        for (std::size_t i = 0; i < bytes; ++i) {
            if ((i % 4) == 0) acc = rd() ^ (acc * 1664525u + 1013904223u);
            buf[i] = static_cast<std::uint8_t>((acc >> ((i % 4) * 8)) & 0xFFu);
        }
    }
    return ToHex(buf);
}

std::string DerivePasswordHash(const std::string& password, const std::string& saltHex)
{
    std::vector<std::uint8_t> salt;
    if (!FromHex(saltHex, salt)) salt.assign(saltHex.begin(), saltHex.end());
    return ToHex(Pbkdf2HmacSha256(password, salt, kPasswordIterations, 32));
}

UserAccount MakeUser(const std::string& name, const std::string& group,
                     const std::string& password)
{
    UserAccount u;
    u.name = Trim(name);
    // 未知组**原样保留**，交给 ValidateAndReplace 报错。这里若悄悄降级成 Guest，
    // 用户会得到一个"看起来建好了、权限却是最低档"的账号 —— 错要错在明处。
    const GroupDef* g = FindGroup(group);
    u.group = g != nullptr ? g->id : Trim(group);
    u.salt = RandomHex(16);
    u.hash = DerivePasswordHash(password, u.salt);
    u.enabled = true;
    return u;
}

bool VerifyPassword(const UserAccount& user, const std::string& password)
{
    if (!user.HasPassword()) return false;
    return ConstantTimeEqual(user.hash, DerivePasswordHash(password, user.salt));
}

nlohmann::json PasswordPolicy::ToJson() const
{
    return nlohmann::json{
        {"minLength", std::clamp(minLength, static_cast<int>(kMinPasswordLength), 64)},
        {"requireUpper", requireUpper},
        {"requireLower", requireLower},
        {"requireDigit", requireDigit},
        {"requireSpecial", requireSpecial},
    };
}

bool PasswordPolicy::FromJson(const nlohmann::json& j, PasswordPolicy& out, std::string& err)
{
    out = PasswordPolicy{};
    if (j.is_null()) return true;
    if (!j.is_object()) { err = "access.policy: 必须是对象"; return false; }
    if (j.contains("minLength")) {
        if (!j["minLength"].is_number_integer()) {
            err = "access.policy.minLength: 必须是整数";
            return false;
        }
        out.minLength = std::clamp(j["minLength"].get<int>(),
                                   static_cast<int>(kMinPasswordLength), 64);
    }
    auto readBool = [&](const char* key, bool& dst) -> bool {
        if (!j.contains(key)) return true;
        if (!j[key].is_boolean()) {
            err = std::string("access.policy.") + key + ": 必须是布尔值";
            return false;
        }
        dst = j[key].get<bool>();
        return true;
    };
    return readBool("requireUpper", out.requireUpper) &&
           readBool("requireLower", out.requireLower) &&
           readBool("requireDigit", out.requireDigit) &&
           readBool("requireSpecial", out.requireSpecial);
}

bool ValidatePasswordPolicy(const std::string& password, const PasswordPolicy& policy,
                            std::string& err)
{
    err.clear();
    const int minLen = std::clamp(policy.minLength, static_cast<int>(kMinPasswordLength), 64);
    if (static_cast<int>(password.size()) < minLen) {
        err = "口令太短（至少 " + std::to_string(minLen) + " 个字符）";
        return false;
    }
    bool hasUpper = false, hasLower = false, hasDigit = false, hasSpecial = false;
    for (unsigned char c : password) {
        if (std::isupper(c)) hasUpper = true;
        else if (std::islower(c)) hasLower = true;
        else if (std::isdigit(c)) hasDigit = true;
        else if (std::ispunct(c)) hasSpecial = true;
    }
    if (policy.requireUpper && !hasUpper) { err = "口令必须包含至少一个大写字母"; return false; }
    if (policy.requireLower && !hasLower) { err = "口令必须包含至少一个小写字母"; return false; }
    if (policy.requireDigit && !hasDigit) { err = "口令必须包含至少一个数字"; return false; }
    if (policy.requireSpecial && !hasSpecial) { err = "口令必须包含至少一个特殊符号"; return false; }
    return true;
}

const UserAccount* AccessConfig::Find(const std::string& name) const
{
    const std::string key = Upper(Trim(name));
    for (const auto& u : users)
        if (Upper(u.name) == key) return &u;
    return nullptr;
}

int AccessConfig::EnabledAdminCount() const
{
    int n = 0;
    for (const auto& u : users)
        if (u.enabled && Upper(u.group) == "ADMINISTRATOR") ++n;
    return n;
}

nlohmann::json AccessConfig::ToJson() const
{
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& u : users) {
        nlohmann::json uj;
        uj["name"] = u.name;
        uj["group"] = u.group;
        uj["salt"] = u.salt;
        uj["hash"] = u.hash;
        if (!u.enabled) uj["enabled"] = false;
        arr.push_back(std::move(uj));
    }
    nlohmann::json j;
    j["users"] = std::move(arr);
    if (!policy.IsDefault()) j["policy"] = policy.ToJson();
    return j;
}

bool AccessConfig::FromJson(const nlohmann::json& j, AccessConfig& out, std::string& err)
{
    out = AccessConfig{};
    if (j.is_null()) return true;
    if (!j.is_object()) { err = "access: 必须是对象"; return false; }
    if (j.contains("policy") && !j["policy"].is_null()) {
        if (!PasswordPolicy::FromJson(j["policy"], out.policy, err)) return false;
    }
    if (!j.contains("users") || j["users"].is_null()) return true;
    if (!j["users"].is_array()) { err = "access.users: 必须是数组"; return false; }
    for (const auto& uj : j["users"]) {
        if (!uj.is_object()) { err = "access.users[]: 必须是对象"; return false; }
        UserAccount u;
        if (!uj.contains("name") || !uj["name"].is_string()) {
            // 缺名字的条目跳过（与下面"空名字跳过"同一口径）：整份设置读不进来
            // 的后果是"设备以默认设置启动、令牌一起清空"，比丢掉一条坏记录糟得多。
            continue;
        }
        u.name = uj["name"].get<std::string>();
        if (uj.contains("group") && uj["group"].is_string())
            u.group = uj["group"].get<std::string>();
        if (uj.contains("salt") && uj["salt"].is_string())
            u.salt = uj["salt"].get<std::string>();
        if (uj.contains("hash") && uj["hash"].is_string())
            u.hash = uj["hash"].get<std::string>();
        if (uj.contains("enabled") && uj["enabled"].is_boolean())
            u.enabled = uj["enabled"].get<bool>();
        if (Trim(u.name).empty()) continue;   // 坏条目丢掉，不因此让整份设置读不进来
        out.users.push_back(std::move(u));
    }
    return true;
}

bool AccessConfig::ValidateAndReplace(const AccessConfig& next, AccessConfig& out,
                                      std::string& err)
{
    std::vector<std::string> errs;
    std::vector<UserAccount> cleaned;
    std::vector<std::string> seen;
    for (const auto& u : next.users) {
        UserAccount c = u;
        c.name = Trim(c.name);
        if (c.name.empty()) { errs.push_back("有一条用户没有名字"); continue; }
        const std::string key = Upper(c.name);
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            errs.push_back("用户名重复：" + c.name);
            continue;
        }
        seen.push_back(key);
        const GroupDef* g = FindGroup(c.group);
        if (g == nullptr) {
            errs.push_back("用户 " + c.name + " 的组「" + c.group + "」不存在");
            continue;
        }
        c.group = g->id;
        if (!c.HasPassword()) {
            errs.push_back("用户 " + c.name + " 没有设置口令");
            continue;
        }
        cleaned.push_back(std::move(c));
    }
    AccessConfig tmp;
    tmp.policy = next.policy;
    tmp.policy.minLength = std::clamp(tmp.policy.minLength,
                                      static_cast<int>(kMinPasswordLength), 64);
    tmp.users = std::move(cleaned);
    if (tmp.EnabledAdminCount() == 0 && !tmp.users.empty()) {
        // 空表是合法的（= 关闭身份校验），但"有用户却没有一个启用中的管理员"
        // 等于保存那一刻就把自己锁在门外 —— 这一条必须在这里拦，不能等连不上再查。
        errs.push_back("至少要保留一个启用中的管理员");
    }
    if (!errs.empty()) {
        err.clear();
        for (const auto& e : errs) {
            if (!err.empty()) err += "；";
            err += e;
        }
        return false;
    }
    out = std::move(tmp);
    return true;
}

}  // namespace ladderapp
