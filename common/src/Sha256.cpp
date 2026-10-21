#include "ladderapp/common/Sha256.hpp"

#include <cstring>

namespace ladderapp {
namespace {

constexpr std::uint32_t kK[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
    0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
    0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
    0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
    0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
    0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};

inline std::uint32_t Rotr(std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

void Sha256Block(std::uint32_t h[8], const std::uint8_t* p)
{
    std::uint32_t w[64];
    for (int i = 0; i < 16; ++i) {
        w[i] = (std::uint32_t(p[i * 4]) << 24) | (std::uint32_t(p[i * 4 + 1]) << 16) |
               (std::uint32_t(p[i * 4 + 2]) << 8) | std::uint32_t(p[i * 4 + 3]);
    }
    for (int i = 16; i < 64; ++i) {
        const std::uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const std::uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
    std::uint32_t e = h[4], f = h[5], g = h[6], k = h[7];
    for (int i = 0; i < 64; ++i) {
        const std::uint32_t s1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
        const std::uint32_t ch = (e & f) ^ ((~e) & g);
        const std::uint32_t t1 = k + s1 + ch + kK[i] + w[i];
        const std::uint32_t s0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
        const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        const std::uint32_t t2 = s0 + maj;
        k = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d;
    h[4] += e; h[5] += f; h[6] += g; h[7] += k;
}

}  // namespace

std::vector<std::uint8_t> Sha256(const std::uint8_t* data, std::size_t len)
{
    std::uint32_t h[8] = {0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                          0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
    const std::size_t full = len / 64;
    for (std::size_t i = 0; i < full; ++i) Sha256Block(h, data + i * 64);

    // 尾块：剩余字节 + 0x80 + 补零 + 64 位大端比特长度（可能跨两个块）
    std::uint8_t tail[128];
    std::memset(tail, 0, sizeof(tail));
    const std::size_t rest = len - full * 64;
    if (rest != 0) std::memcpy(tail, data + full * 64, rest);
    tail[rest] = 0x80;
    const std::size_t tailLen = (rest + 1 + 8 <= 64) ? 64 : 128;
    const std::uint64_t bits = static_cast<std::uint64_t>(len) * 8u;
    for (int i = 0; i < 8; ++i)
        tail[tailLen - 1 - i] = static_cast<std::uint8_t>((bits >> (8 * i)) & 0xFFu);
    Sha256Block(h, tail);
    if (tailLen == 128) Sha256Block(h, tail + 64);

    std::vector<std::uint8_t> out(32);
    for (int i = 0; i < 8; ++i) {
        out[i * 4] = static_cast<std::uint8_t>(h[i] >> 24);
        out[i * 4 + 1] = static_cast<std::uint8_t>(h[i] >> 16);
        out[i * 4 + 2] = static_cast<std::uint8_t>(h[i] >> 8);
        out[i * 4 + 3] = static_cast<std::uint8_t>(h[i]);
    }
    return out;
}

std::vector<std::uint8_t> Sha256(const std::string& text)
{
    return Sha256(reinterpret_cast<const std::uint8_t*>(text.data()), text.size());
}

std::string Sha256Hex(const std::string& text) { return ToHex(Sha256(text)); }

std::vector<std::uint8_t> HmacSha256(const std::vector<std::uint8_t>& key,
                                     const std::vector<std::uint8_t>& msg)
{
    std::vector<std::uint8_t> k = key;
    if (k.size() > 64) k = Sha256(k.data(), k.size());
    k.resize(64, 0);
    std::vector<std::uint8_t> ipad(64), opad(64);
    for (int i = 0; i < 64; ++i) {
        ipad[i] = static_cast<std::uint8_t>(k[i] ^ 0x36u);
        opad[i] = static_cast<std::uint8_t>(k[i] ^ 0x5cu);
    }
    std::vector<std::uint8_t> inner = ipad;
    inner.insert(inner.end(), msg.begin(), msg.end());
    const std::vector<std::uint8_t> ih = Sha256(inner.data(), inner.size());
    std::vector<std::uint8_t> outer = opad;
    outer.insert(outer.end(), ih.begin(), ih.end());
    return Sha256(outer.data(), outer.size());
}

std::vector<std::uint8_t> Pbkdf2HmacSha256(const std::string& password,
                                           const std::vector<std::uint8_t>& salt,
                                           unsigned iterations, std::size_t dkLen)
{
    if (iterations == 0) iterations = 1;
    const std::vector<std::uint8_t> key(password.begin(), password.end());
    std::vector<std::uint8_t> out;
    out.reserve(dkLen);
    for (std::uint32_t block = 1; out.size() < dkLen; ++block) {
        std::vector<std::uint8_t> m = salt;
        m.push_back(static_cast<std::uint8_t>(block >> 24));
        m.push_back(static_cast<std::uint8_t>(block >> 16));
        m.push_back(static_cast<std::uint8_t>(block >> 8));
        m.push_back(static_cast<std::uint8_t>(block));
        std::vector<std::uint8_t> u = HmacSha256(key, m);
        std::vector<std::uint8_t> acc = u;
        for (unsigned i = 1; i < iterations; ++i) {
            u = HmacSha256(key, u);
            for (std::size_t j = 0; j < acc.size(); ++j) acc[j] ^= u[j];
        }
        out.insert(out.end(), acc.begin(), acc.end());
    }
    out.resize(dkLen);
    return out;
}

bool ConstantTimeEqual(const std::string& a, const std::string& b)
{
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (std::size_t i = 0; i < a.size(); ++i)
        diff = static_cast<unsigned char>(diff | (static_cast<unsigned char>(a[i]) ^
                                                 static_cast<unsigned char>(b[i])));
    return diff == 0;
}

std::string ToHex(const std::vector<std::uint8_t>& bytes)
{
    static const char* kHex = "0123456789abcdef";
    std::string s;
    s.reserve(bytes.size() * 2);
    for (std::uint8_t b : bytes) {
        s.push_back(kHex[b >> 4]);
        s.push_back(kHex[b & 0x0F]);
    }
    return s;
}

bool FromHex(const std::string& hex, std::vector<std::uint8_t>& out)
{
    if (hex.size() % 2 != 0) return false;
    auto val = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    out.clear();
    out.reserve(hex.size() / 2);
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        const int hi = val(hex[i]), lo = val(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back(static_cast<std::uint8_t>((hi << 4) | lo));
    }
    return true;
}

}  // namespace ladderapp
