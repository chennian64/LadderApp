// CoE 邮箱服务实现（快速/分段 SDO 下载与上传 + 中止）。
#include "ladderapp/ethercatsim/CoeServer.hpp"

#include <algorithm>
#include <cstring>

#include "ladderapp/ethercatsim/EcFrame.hpp"

namespace ladderapp {
namespace ecsim {

namespace {

constexpr std::uint32_t kAbortNotExist = 0x06040043;   // 对象不存在
constexpr std::uint32_t kAbortReadOnly = 0x06010002;   // 试图写只读对象
constexpr std::uint32_t kAbortGeneral = 0x08000000;    // 通用错误
constexpr std::size_t kUpChunk = 64;                   // 每段上传字节数

std::uint8_t Lo8(std::uint16_t v) { return static_cast<std::uint8_t>(v & 0xFF); }
std::uint8_t Hi8(std::uint16_t v) { return static_cast<std::uint8_t>(v >> 8); }

void PutU16(std::vector<std::uint8_t>& v, std::uint16_t x) {
    v.push_back(Lo8(x));
    v.push_back(Hi8(x));
}
void PutU32(std::vector<std::uint8_t>& v, std::uint32_t x) {
    v.push_back(static_cast<std::uint8_t>(x & 0xFF));
    v.push_back(static_cast<std::uint8_t>((x >> 8) & 0xFF));
    v.push_back(static_cast<std::uint8_t>((x >> 16) & 0xFF));
    v.push_back(static_cast<std::uint8_t>((x >> 24) & 0xFF));
}

}  // namespace

std::vector<std::uint8_t> CoeServer::Wrap(const std::vector<std::uint8_t>& coe,
                                          std::uint8_t counter) const {
    std::vector<std::uint8_t> out;
    out.reserve(6 + coe.size());
    PutU16(out, static_cast<std::uint16_t>(coe.size()));  // length：头之后的字节数
    PutU16(out, 0x0000);                                  // address
    out.push_back(0x00);                                  // priority
    out.push_back(static_cast<std::uint8_t>(kMbxTypeCoe | (counter << 4)));
    out.insert(out.end(), coe.begin(), coe.end());
    return out;
}

std::vector<std::uint8_t> CoeServer::Abort(std::uint16_t idx, std::uint8_t sub,
                                           std::uint32_t code,
                                           std::uint8_t counter) const {
    std::vector<std::uint8_t> coe;
    PutU16(coe, static_cast<std::uint16_t>(kSvcSdoRes << 12));
    coe.push_back(0x80);  // client/server command specifier = abort
    PutU16(coe, idx);
    coe.push_back(sub);
    PutU32(coe, code);
    return Wrap(coe, counter);
}

std::vector<std::uint8_t> CoeServer::HandleMailbox(const std::uint8_t* mbx, std::size_t len) {
    // 3 字节是最短可能的 CoE 负载（canopen 2 + 命令 1），分段请求就只有这么长
    if (mbx == nullptr || len < 6 + 3) return {};
    const std::uint16_t payloadLen = RdU16(mbx);
    const std::uint8_t mbxType = mbx[5];
    if ((mbxType & 0x0F) != kMbxTypeCoe) return {};  // 非 CoE 邮箱（FoE/SoE…）
    const std::uint8_t counter = static_cast<std::uint8_t>(mbxType >> 4);
    std::size_t coeLen = payloadLen;
    if (coeLen + 6 > len) coeLen = len - 6;
    if (coeLen < 3) coeLen = 3;
    const std::uint8_t* coe = mbx + 6;

    const std::uint16_t head = RdU16(coe);
    const std::uint16_t service = static_cast<std::uint16_t>(head >> 12);
    if (service != kSvcSdoReq) return {};  // 不是给我们的 SDO

    const std::uint8_t cmd = coe[2];
    // index/subindex 只在起始帧里有；不足时按 0 处理（分段帧用不到它们）
    const std::uint16_t idx = coeLen >= 6 ? RdU16(coe + 3) : static_cast<std::uint16_t>(0);
    const std::uint8_t sub = coeLen >= 6 ? coe[5] : static_cast<std::uint8_t>(0);

    // ---- 下载：主站写对象 ----
    if ((cmd & 0xE0) == 0x20) {  // ccs=1 initiate download
        const bool expedited = (cmd & 0x02) != 0;
        std::vector<std::uint8_t> value;
        std::size_t remainingTotal = 0;
        if (expedited) {
            const std::size_t n = static_cast<std::size_t>(4 - ((cmd >> 2) & 0x03));
            const std::size_t avail = coeLen > 6 ? coeLen - 6 : 0;
            value.assign(coe + 6, coe + 6 + (n < avail ? n : avail));
            remainingTotal = 0;
        } else {
            if (coeLen < 10) return Abort(idx, sub, kAbortGeneral, counter);
            remainingTotal = RdU32(coe + 6);
            const std::size_t avail = coeLen > 10 ? coeLen - 10 : 0;
            const std::size_t take = std::min<std::size_t>(avail, remainingTotal);
            value.assign(coe + 10, coe + 10 + take);
            remainingTotal -= take;
        }
        if (remainingTotal == 0) {
            if (!host_.OdWrite(idx, sub, value)) return Abort(idx, sub, kAbortReadOnly, counter);
            sess_.active = false;
        } else {
            // 还有分段没到：开会话累积，等最后一段再落对象
            sess_.active = true;
            sess_.download = true;
            sess_.index = idx;
            sess_.subindex = sub;
            sess_.total = remainingTotal + value.size();
            sess_.buffer = std::move(value);
            sess_.offset = sess_.buffer.size();
            sess_.toggle = 0;
        }
        std::vector<std::uint8_t> res;
        PutU16(res, static_cast<std::uint16_t>(kSvcSdoRes << 12));
        res.push_back(0x60);  // initiate download response
        PutU16(res, idx);
        res.push_back(sub);
        PutU32(res, 0);
        return Wrap(res, counter);
    }
    // ccs=0 download segment（toggle 在 bit4，末段在 bit0）
    if ((cmd & 0xE0) == 0x00) {
        const bool last = (cmd & 0x01) != 0;
        const std::size_t avail = coeLen > 3 ? coeLen - 3 : 0;
        if (sess_.active && sess_.download)
            sess_.buffer.insert(sess_.buffer.end(), coe + 3, coe + 3 + avail);
        if (last) {
            if (sess_.active && sess_.download &&
                !host_.OdWrite(sess_.index, sess_.subindex, sess_.buffer))
                return Abort(sess_.index, sess_.subindex, kAbortReadOnly, counter);
            sess_.active = false;
        }
        std::vector<std::uint8_t> res;
        PutU16(res, static_cast<std::uint16_t>(kSvcSdoRes << 12));
        res.push_back(static_cast<std::uint8_t>(0x20 | (cmd & 0x10)));  // 带回 toggle
        return Wrap(res, counter);
    }
    // ---- 上传：主站读对象 ----
    if ((cmd & 0xE0) == 0x40) {  // ccs=2 initiate upload
        std::vector<std::uint8_t> value;
        if (!host_.OdRead(idx, sub, value)) return Abort(idx, sub, kAbortNotExist, counter);
        std::vector<std::uint8_t> res;
        PutU16(res, static_cast<std::uint16_t>(kSvcSdoRes << 12));
        if (value.size() <= 4) {  // 快速应答：4 字节以内直接带回来
            const std::size_t pad = 4 - value.size();
            res.push_back(static_cast<std::uint8_t>(0x43 | ((pad << 2) & 0x0C)));
            PutU16(res, idx);
            res.push_back(sub);
            const std::uint8_t zeros[4] = {0, 0, 0, 0};
            res.insert(res.end(), value.begin(), value.end());
            res.insert(res.end(), zeros, zeros + pad);
            sess_.active = false;
            return Wrap(res, counter);
        }
        // 分段上传起始：只给长度，让主站走分段路径（>4 字节的对象都这样）
        res.push_back(0x41);  // e=0 s=1：后跟 4 字节总长度
        PutU16(res, idx);
        res.push_back(sub);
        PutU32(res, static_cast<std::uint32_t>(value.size()));
        sess_.active = true;
        sess_.download = false;
        sess_.index = idx;
        sess_.subindex = sub;
        sess_.buffer = std::move(value);
        sess_.offset = 0;
        sess_.toggle = 0;
        return Wrap(res, counter);
    }
    if ((cmd & 0xE0) == 0x60) {  // ccs=3 upload segment
        if (!sess_.active || sess_.download)
            return Abort(idx, sub, kAbortGeneral, counter);
        const std::size_t remaining = sess_.buffer.size() - sess_.offset;
        const std::size_t chunk = std::min<std::size_t>(remaining, kUpChunk);
        const bool last = (sess_.offset + chunk) >= sess_.buffer.size();
        std::uint8_t respCmd = static_cast<std::uint8_t>(cmd & 0x10);  // 带回 toggle
        if (last) {
            respCmd |= 0x01;
            if (chunk < 7) respCmd |= static_cast<std::uint8_t>((7 - chunk) << 1);  // 末段无效字节数
        }
        std::vector<std::uint8_t> res;
        PutU16(res, static_cast<std::uint16_t>(kSvcSdoRes << 12));
        res.push_back(respCmd);
        res.insert(res.end(), sess_.buffer.begin() + sess_.offset,
                   sess_.buffer.begin() + sess_.offset + chunk);
        sess_.offset += chunk;
        if (last) sess_.active = false;
        return Wrap(res, counter);
    }
    return Abort(idx, sub, kAbortGeneral, counter);
}

}  // namespace ecsim
}  // namespace ladderapp
