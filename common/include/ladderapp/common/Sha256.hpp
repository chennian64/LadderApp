#pragma once
// SHA-256 / HMAC-SHA256 / PBKDF2-HMAC-SHA256（纯 C++17，无第三方依赖）。
//
// 为什么要自己写：设备侧用户口令**不能明文落盘**，而本仓不能为了一个哈希去拉
// OpenSSL（runtimecore 要能在没有包管理的机器上一次编出来）。SHA-256 是 FIPS 180-4
// 里最短、最容易用已知向量钉死的一个，判据可以写成"官方测试向量逐条相等"，
// 不像自己发明的混淆算法那样无从验证。
//
// 用途只有一个：`AccessControl` 里存口令的 PBKDF2 派生值（每用户独立盐）。
// **不要**拿它当通用加密库用 —— 没有 AEAD、没有恒定时间比较之外的任何防护。
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ladderapp {

// 原始摘要（32 字节）
std::vector<std::uint8_t> Sha256(const std::uint8_t* data, std::size_t len);
std::vector<std::uint8_t> Sha256(const std::string& text);

// 小写十六进制（64 字符）
std::string Sha256Hex(const std::string& text);

// HMAC-SHA256（RFC 2104）；key 超过 64 字节时先做一次 SHA-256
std::vector<std::uint8_t> HmacSha256(const std::vector<std::uint8_t>& key,
                                     const std::vector<std::uint8_t>& msg);

// PBKDF2-HMAC-SHA256（RFC 8018），输出 dkLen 字节。
// iterations 会被夹到 >= 1：0 轮不是"更快"，是"没有派生"。
std::vector<std::uint8_t> Pbkdf2HmacSha256(const std::string& password,
                                           const std::vector<std::uint8_t>& salt,
                                           unsigned iterations, std::size_t dkLen);

// 恒定时间比较（长度不同直接 false，但**不提前返回**在长度相同的情形下）：
// 口令校验用 == 比较派生值，会把"前几个字节对了"泄漏成时间差。
bool ConstantTimeEqual(const std::string& a, const std::string& b);

std::string ToHex(const std::vector<std::uint8_t>& bytes);
bool FromHex(const std::string& hex, std::vector<std::uint8_t>& out);

}  // namespace ladderapp
