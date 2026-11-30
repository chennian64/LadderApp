#include "ladderapp/common/ProjectCrypto.hpp"

#include "ladderapp/common/Sha256.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>
#include <random>
#include <vector>

namespace ladderapp {
namespace {

constexpr const char* kDomainTag = "LADDERAPP-PROJ-V1|";

std::vector<std::uint8_t> RandomBytes(std::size_t n)
{
    std::vector<std::uint8_t> out(n);
    std::random_device rd;
    const auto now = static_cast<std::uint64_t>(
        std::chrono::high_resolution_clock::now().time_since_epoch().count());
    std::seed_seq seq{rd(), rd(), rd(), rd(),
                      static_cast<unsigned>(now & 0xFFFFFFFFu),
                      static_cast<unsigned>(now >> 32)};
    std::mt19937_64 rng(seq);
    for (std::size_t i = 0; i < n; ++i) {
        out[i] = static_cast<std::uint8_t>(rng() & 0xFFu);
    }
    return out;
}

void XorKeystream(const std::vector<std::uint8_t>& encKey,
                  const std::vector<std::uint8_t>& nonce,
                  const std::uint8_t* in,
                  std::size_t len,
                  std::vector<std::uint8_t>& out)
{
    out.resize(len);
    std::vector<std::uint8_t> blockIn(nonce.size() + 8);
    for (std::size_t i = 0; i < nonce.size(); ++i) blockIn[i] = nonce[i];

    std::size_t offset = 0;
    std::uint64_t counter = 0;
    while (offset < len) {
        for (int b = 0; b < 8; ++b) {
            blockIn[nonce.size() + static_cast<std::size_t>(b)] =
                static_cast<std::uint8_t>((counter >> (56 - 8 * b)) & 0xFFu);
        }
        const std::vector<std::uint8_t> ks = HmacSha256(encKey, blockIn);
        const std::size_t chunk = (len - offset < ks.size()) ? (len - offset) : ks.size();
        for (std::size_t i = 0; i < chunk; ++i) {
            out[offset + i] = static_cast<std::uint8_t>(in[offset + i] ^ ks[i]);
        }
        offset += chunk;
        ++counter;
    }
}

std::vector<std::uint8_t> ComputeEnvelopeMac(const std::vector<std::uint8_t>& macKey,
                                             unsigned iterations,
                                             const std::vector<std::uint8_t>& salt,
                                             const std::vector<std::uint8_t>& nonce,
                                             const std::vector<std::uint8_t>& cipher)
{
    std::vector<std::uint8_t> msg;
    const std::string prefix = std::string(kDomainTag) + std::to_string(iterations) + "|";
    msg.reserve(prefix.size() + salt.size() + nonce.size() + cipher.size());
    msg.insert(msg.end(), prefix.begin(), prefix.end());
    msg.insert(msg.end(), salt.begin(), salt.end());
    msg.insert(msg.end(), nonce.begin(), nonce.end());
    msg.insert(msg.end(), cipher.begin(), cipher.end());
    return HmacSha256(macKey, msg);
}

}  // namespace

bool IsEncryptedProjectText(const std::string& text)
{
    if (text.find("\"ladderapp_encrypted\"") == std::string::npos) return false;
    try {
        const nlohmann::json j = nlohmann::json::parse(text);
        return j.is_object() && j.value("ladderapp_encrypted", 0) == 1;
    } catch (...) {
        return false;
    }
}

bool EncryptProjectText(const std::string& plainText,
                        const std::string& password,
                        std::string& outEncrypted,
                        std::string& err,
                        unsigned iterations)
{
    if (password.size() < kMinProjectPasswordLength) {
        err = "工程口令长度不能少于 4 个字符";
        return false;
    }
    if (iterations < 1) iterations = 1;

    const std::vector<std::uint8_t> salt = RandomBytes(16);
    const std::vector<std::uint8_t> nonce = RandomBytes(16);
    const std::vector<std::uint8_t> dk = Pbkdf2HmacSha256(password, salt, iterations, 64);
    const std::vector<std::uint8_t> encKey(dk.begin(), dk.begin() + 32);
    const std::vector<std::uint8_t> macKey(dk.begin() + 32, dk.end());

    std::vector<std::uint8_t> cipher;
    XorKeystream(encKey, nonce,
                 reinterpret_cast<const std::uint8_t*>(plainText.data()),
                 plainText.size(), cipher);

    const std::vector<std::uint8_t> mac =
        ComputeEnvelopeMac(macKey, iterations, salt, nonce, cipher);

    nlohmann::json env;
    env["ladderapp_encrypted"] = 1;
    env["kdf"] = "pbkdf2-hmac-sha256";
    env["iterations"] = iterations;
    env["cipher"] = "sha256-ctr+hmac-sha256";
    env["salt"] = ToHex(salt);
    env["nonce"] = ToHex(nonce);
    env["mac"] = ToHex(mac);
    env["ciphertext"] = ToHex(cipher);
    outEncrypted = env.dump(2);
    return true;
}

bool DecryptProjectText(const std::string& encryptedText,
                        const std::string& password,
                        std::string& outPlainText,
                        std::string& err)
{
    if (password.empty()) {
        err = "工程口令不能为空";
        return false;
    }
    nlohmann::json env;
    try {
        env = nlohmann::json::parse(encryptedText);
    } catch (const std::exception& ex) {
        err = std::string("加密工程文件 JSON 解析失败: ") + ex.what();
        return false;
    }
    if (!env.is_object() || env.value("ladderapp_encrypted", 0) != 1) {
        err = "不是受支持的加密工程格式";
        return false;
    }

    const unsigned iterations = env.value("iterations", 0u);
    if (iterations < 1 || iterations > 5000000u) {
        err = "加密工程迭代参数非法";
        return false;
    }

    std::vector<std::uint8_t> salt, nonce, cipher;
    const std::string saltHex = env.value("salt", std::string());
    const std::string nonceHex = env.value("nonce", std::string());
    const std::string macHex = env.value("mac", std::string());
    const std::string cipherHex = env.value("ciphertext", std::string());
    if (!FromHex(saltHex, salt) || salt.size() != 16 ||
        !FromHex(nonceHex, nonce) || nonce.size() != 16 ||
        !FromHex(cipherHex, cipher) || macHex.size() != 64) {
        err = "加密工程信封字段缺失或损坏";
        return false;
    }

    const std::vector<std::uint8_t> dk = Pbkdf2HmacSha256(password, salt, iterations, 64);
    const std::vector<std::uint8_t> encKey(dk.begin(), dk.begin() + 32);
    const std::vector<std::uint8_t> macKey(dk.begin() + 32, dk.end());

    const std::string expectedMacHex =
        ToHex(ComputeEnvelopeMac(macKey, iterations, salt, nonce, cipher));
    if (!ConstantTimeEqual(expectedMacHex, macHex)) {
        err = "口令错误或工程文件已被篡改";
        return false;
    }

    std::vector<std::uint8_t> plain;
    XorKeystream(encKey, nonce, cipher.data(), cipher.size(), plain);
    outPlainText.assign(reinterpret_cast<const char*>(plain.data()), plain.size());
    return true;
}

}  // namespace ladderapp
