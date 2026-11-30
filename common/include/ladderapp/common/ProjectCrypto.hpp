#pragma once
// 工程口令保护与认证加密信封（对齐 CODESYS 工程保护，盘点文档 §4.2）。
//
// 纯 C++17、零第三方加密库依赖，复用本仓已通过官方测试向量校验的 Sha256 /
// HMAC-SHA256 / PBKDF2-HMAC-SHA256：
//   · 每次加密生成独立 16 字节随机 salt + 16 字节随机 nonce；
//   · PBKDF2-HMAC-SHA256 派生 64 字节密钥材料，严格拆分为 32 字节 encKey
//     与 32 字节 macKey；
//   · PRF-CTR 流加密（块 i 的密钥流 = HMAC-SHA256(encKey, nonce || be64(i))）；
//   · Encrypt-then-MAC：HMAC-SHA256(macKey, 域分隔符 || salt || nonce || ciphertext)，
//     解密前先做恒定时间 MAC 校验，任何错口令或单字节篡改均立即拒绝。
#include <string>

namespace ladderapp {

inline constexpr unsigned kProjectCryptoIterations = 20000;
inline constexpr std::size_t kMinProjectPasswordLength = 4;

// 快速判断文本是否为 LadderApp 加密工程信封（JSON 含 "ladderapp_encrypted": 1）
bool IsEncryptedProjectText(const std::string& text);

// 将明文工程 JSON 加密为带完整性认证的 JSON 信封
bool EncryptProjectText(const std::string& plainText,
                        const std::string& password,
                        std::string& outEncrypted,
                        std::string& err,
                        unsigned iterations = kProjectCryptoIterations);

// 校验 MAC 并解密工程信封；错口令或密文篡改时返回 false 并给出明确原因
bool DecryptProjectText(const std::string& encryptedText,
                        const std::string& password,
                        std::string& outPlainText,
                        std::string& err);

}  // namespace ladderapp
