#include "WechatBridge.h"
#include "QZXing.h"
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QTimer>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QDir>
#include <QFile>
#include <QRandomGenerator>
#include <QDateTime>
#include <QUuid>
#include <QBuffer>
#include <QFileInfo>
#include <QImage>
#include <QCryptographicHash>
#include <cstring>

// ── AES-128-ECB implementation (FIPS-197) ──────────────────────────
static const quint8 s_sbox[256] = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16
};
static const quint8 s_invSbox[256] = {
    0x52,0x09,0x6a,0xd5,0x30,0x36,0xa5,0x38,0xbf,0x40,0xa3,0x9e,0x81,0xf3,0xd7,0xfb,
    0x7c,0xe3,0x39,0x82,0x9b,0x2f,0xff,0x87,0x34,0x8e,0x43,0x44,0xc4,0xde,0xe9,0xcb,
    0x54,0x7b,0x94,0x32,0xa6,0xc2,0x23,0x3d,0xee,0x4c,0x95,0x0b,0x42,0xfa,0xc3,0x4e,
    0x08,0x2e,0xa1,0x66,0x28,0xd9,0x24,0xb2,0x76,0x5b,0xa2,0x49,0x6d,0x8b,0xd1,0x25,
    0x72,0xf8,0xf6,0x64,0x86,0x68,0x98,0x16,0xd4,0xa4,0x5c,0xcc,0x5d,0x65,0xb6,0x92,
    0x6c,0x70,0x48,0x50,0xfd,0xed,0xb9,0xda,0x5e,0x15,0x46,0x57,0xa7,0x8d,0x9d,0x84,
    0x90,0xd8,0xab,0x00,0x8c,0xbc,0xd3,0x0a,0xf7,0xe4,0x58,0x05,0xb8,0xb3,0x45,0x06,
    0xd0,0x2c,0x1e,0x8f,0xca,0x3f,0x0f,0x02,0xc1,0xaf,0xbd,0x03,0x01,0x13,0x8a,0x6b,
    0x3a,0x91,0x11,0x41,0x4f,0x67,0xdc,0xea,0x97,0xf2,0xcf,0xce,0xf0,0xb4,0xe6,0x73,
    0x96,0xac,0x74,0x22,0xe7,0xad,0x35,0x85,0xe2,0xf9,0x37,0xe8,0x1c,0x75,0xdf,0x6e,
    0x47,0xf1,0x1a,0x71,0x1d,0x29,0xc5,0x89,0x6f,0xb7,0x62,0x0e,0xaa,0x18,0xbe,0x1b,
    0xfc,0x56,0x3e,0x4b,0xc6,0xd2,0x79,0x20,0x9a,0xdb,0xc0,0xfe,0x78,0xcd,0x5a,0xf4,
    0x1f,0xdd,0xa8,0x33,0x88,0x07,0xc7,0x31,0xb1,0x12,0x10,0x59,0x27,0x80,0xec,0x5f,
    0x60,0x51,0x7f,0xa9,0x19,0xb5,0x4a,0x0d,0x2d,0xe5,0x7a,0x9f,0x93,0xc9,0x9c,0xef,
    0xa0,0xe0,0x3b,0x4d,0xae,0x2a,0xf5,0xb0,0xc8,0xeb,0xbb,0x3c,0x83,0x53,0x99,0x61,
    0x17,0x2b,0x04,0x7e,0xba,0x77,0xd6,0x26,0xe1,0x69,0x14,0x63,0x55,0x21,0x0c,0x7d
};
static const quint8 s_rcon[11] = {0x00,0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1b,0x36};

static void aesKeyExpansion(const quint8 key[16], quint8 roundKeys[11][16])
{
    for (int i = 0; i < 16; i++) roundKeys[0][i] = key[i];
    for (int i = 1; i <= 10; i++) {
        for (int j = 0; j < 4; j++) {
            if (j == 0) {
                quint8 t[4] = {roundKeys[i-1][13], roundKeys[i-1][14], roundKeys[i-1][15], roundKeys[i-1][12]};
                for (int k = 0; k < 4; k++) t[k] = s_sbox[t[k]];
                roundKeys[i][0] = roundKeys[i-1][0] ^ t[0] ^ s_rcon[i];
                roundKeys[i][1] = roundKeys[i-1][1] ^ t[1];
                roundKeys[i][2] = roundKeys[i-1][2] ^ t[2];
                roundKeys[i][3] = roundKeys[i-1][3] ^ t[3];
            } else {
                for (int k = 0; k < 4; k++)
                    roundKeys[i][j*4+k] = roundKeys[i-1][j*4+k] ^ roundKeys[i][(j-1)*4+k];
            }
        }
    }
}

static void aesSubBytes(quint8 state[16]) { for (int i = 0; i < 16; i++) state[i] = s_sbox[state[i]]; }
static void aesInvSubBytes(quint8 state[16]) { for (int i = 0; i < 16; i++) state[i] = s_invSbox[state[i]]; }
static void aesShiftRows(quint8 state[16]) {
    // row 1: shift left 1
    quint8 t = state[1]; state[1] = state[5]; state[5] = state[9]; state[9] = state[13]; state[13] = t;
    // row 2: shift left 2
    t = state[2]; state[2] = state[10]; state[10] = t;
    t = state[6]; state[6] = state[14]; state[14] = t;
    // row 3: shift left 3 (= shift right 1)
    t = state[15]; state[15] = state[11]; state[11] = state[7]; state[7] = state[3]; state[3] = t;
}
static void aesInvShiftRows(quint8 state[16]) {
    // row 1: shift right 1
    quint8 t = state[13]; state[13] = state[9]; state[9] = state[5]; state[5] = state[1]; state[1] = t;
    // row 2: shift right 2
    t = state[2]; state[2] = state[10]; state[10] = t;
    t = state[6]; state[6] = state[14]; state[14] = t;
    // row 3: shift right 3
    t = state[3]; state[3] = state[7]; state[7] = state[11]; state[11] = state[15]; state[15] = t;
}
static quint8 gfMul(quint8 a, quint8 b) {
    quint8 r = 0;
    for (int i = 0; i < 8; i++) {
        if (b & 1) r ^= a;
        bool msb = a & 0x80;
        a <<= 1;
        if (msb) a ^= 0x1b;
        b >>= 1;
    }
    return r;
}
static void aesMixColumns(quint8 state[16]) {
    for (int c = 0; c < 4; c++) {
        int i = c * 4;
        quint8 a0 = state[i], a1 = state[i+1], a2 = state[i+2], a3 = state[i+3];
        state[i]   = gfMul(2,a0) ^ gfMul(3,a1) ^ a2 ^ a3;
        state[i+1] = a0 ^ gfMul(2,a1) ^ gfMul(3,a2) ^ a3;
        state[i+2] = a0 ^ a1 ^ gfMul(2,a2) ^ gfMul(3,a3);
        state[i+3] = gfMul(3,a0) ^ a1 ^ a2 ^ gfMul(2,a3);
    }
}
static void aesInvMixColumns(quint8 state[16]) {
    for (int c = 0; c < 4; c++) {
        int i = c * 4;
        quint8 a0 = state[i], a1 = state[i+1], a2 = state[i+2], a3 = state[i+3];
        state[i]   = gfMul(14,a0) ^ gfMul(11,a1) ^ gfMul(13,a2) ^ gfMul(9,a3);
        state[i+1] = gfMul(9,a0) ^ gfMul(14,a1) ^ gfMul(11,a2) ^ gfMul(13,a3);
        state[i+2] = gfMul(13,a0) ^ gfMul(9,a1) ^ gfMul(14,a2) ^ gfMul(11,a3);
        state[i+3] = gfMul(11,a0) ^ gfMul(13,a1) ^ gfMul(9,a2) ^ gfMul(14,a3);
    }
}
static void aesAddRoundKey(quint8 state[16], const quint8 rk[16]) {
    for (int i = 0; i < 16; i++) state[i] ^= rk[i];
}

static void aesEncryptBlock(const quint8 in[16], quint8 out[16], const quint8 roundKeys[11][16])
{
    quint8 state[16];
    memcpy(state, in, 16);
    aesAddRoundKey(state, roundKeys[0]);
    for (int r = 1; r < 10; r++) {
        aesSubBytes(state); aesShiftRows(state); aesMixColumns(state); aesAddRoundKey(state, roundKeys[r]);
    }
    aesSubBytes(state); aesShiftRows(state); aesAddRoundKey(state, roundKeys[10]);
    memcpy(out, state, 16);
}

static void aesDecryptBlock(const quint8 in[16], quint8 out[16], const quint8 roundKeys[11][16])
{
    quint8 state[16];
    memcpy(state, in, 16);
    aesAddRoundKey(state, roundKeys[10]);
    for (int r = 9; r >= 1; r--) {
        aesInvShiftRows(state); aesInvSubBytes(state); aesAddRoundKey(state, roundKeys[r]); aesInvMixColumns(state);
    }
    aesInvShiftRows(state); aesInvSubBytes(state); aesAddRoundKey(state, roundKeys[0]);
    memcpy(out, state, 16);
}

static QByteArray aes128EcbImpl(const QByteArray &data, const QByteArray &key, bool encrypt)
{
    if (key.size() != 16) return {};
    quint8 rk[11][16];
    aesKeyExpansion(reinterpret_cast<const quint8*>(key.constData()), rk);

    QByteArray result;
    // PKCS7: pad to 16-byte blocks, each pad byte = pad length
    int padLen = 16 - (data.size() % 16);
    int blocks = (data.size() + padLen) / 16;
    result.resize(blocks * 16);

    for (int b = 0; b < blocks; b++) {
        quint8 in[16];
        for (int i = 0; i < 16; i++) {
            int srcIdx = b * 16 + i;
            if (srcIdx < data.size())
                in[i] = static_cast<quint8>(data.at(srcIdx));
            else
                in[i] = static_cast<quint8>(padLen);
        }
        quint8 out[16];
        if (encrypt)
            aesEncryptBlock(in, out, rk);
        else
            aesDecryptBlock(in, out, rk);
        for (int i = 0; i < 16; i++)
            result[b * 16 + i] = static_cast<char>(out[i]);
    }

    if (!encrypt) {
        // Remove PKCS7 padding
        int lastPad = static_cast<quint8>(result.at(result.size() - 1));
        if (lastPad > 0 && lastPad <= 16)
            result.chop(lastPad);
    }
    return result;
}

static QByteArray wechatAesDecrypt(const QByteArray &data, const QByteArray &rawKey)
{
    return aes128EcbImpl(data, rawKey, false);
}

static QByteArray wechatAesEncrypt(const QByteArray &data, const QByteArray &aesKey)
{
    return aes128EcbImpl(data, aesKey, true);
}
// ── End AES-128-ECB ───────────────────────────────────────────────

/** Shorten a file path for display: "C:/long/path/name.ext" -> ".../name.ext" */
static QString elidePathForDisplay(const QString &filePath)
{
    QString name = QFileInfo(filePath).fileName();
    static const int MAX_NAME = 40;
    if (name.length() > MAX_NAME)
        name = name.left(MAX_NAME - 3) + QStringLiteral("...");
    return QStringLiteral(".../%1").arg(name);
}

/**
 * Parse an AES key from a base64-encoded input, matching the reference
 * pic-decrypt.ts parseAesKey logic:
 *   - Base64 decode → if 16 bytes, use directly
 *   - Base64 decode → if 32 bytes of hex chars, hex-decode to 16 bytes
 */
static QByteArray parseAesKey(const QByteArray &keyBase64)
{
    QByteArray decoded = QByteArray::fromBase64(keyBase64);
    if (decoded.size() == 16)
        return decoded;
    if (decoded.size() == 32) {
        bool allHex = true;
        for (int i = 0; i < 32; i++) {
            char c = decoded.at(i);
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'))) {
                allHex = false;
                break;
            }
        }
        if (allHex) {
            QByteArray hexDecoded = QByteArray::fromHex(decoded);
            if (hexDecoded.size() == 16)
                return hexDecoded;
        }
    }
    return {};
}

// ── End AES-128-ECB ───────────────────────────────────────────────

const QString WechatBridge::FIXED_BASE_URL = QStringLiteral("https://ilinkai.weixin.qq.com");
// 参考 api.ts buildClientVersion: ((major&0xff)<<16) | ((minor&0xff)<<8) | patch
// 当前版本 2.4.4 → (2<<16)|(4<<8)|4 = 132100
// 可通过 ~/.openclaw/openclaw-weixin/app-config.json 的 clientVersion 字段覆盖
const int WechatBridge::POLL_TIMEOUT = 35000;

WechatBridge::WechatBridge(QObject *parent)
    : QObject(parent)
    , m_nam(new QNetworkAccessManager(this))
    , m_pollTimer(new QTimer(this))
    , m_qrPollTimer(new QTimer(this))
{
    m_pollTimer->setSingleShot(true);
    m_qrPollTimer->setSingleShot(true);
    m_baseUrl = FIXED_BASE_URL;
    m_cdnBaseUrl = QStringLiteral("https://novac2c.cdn.weixin.qq.com/c2c");
    m_routeTag = loadRouteTag();
    loadAppConfig();
    connect(m_pollTimer, &QTimer::timeout, this, &WechatBridge::pollLoop);
    connect(m_qrPollTimer, &QTimer::timeout, this, &WechatBridge::pollQRStatus);
}

WechatBridge::~WechatBridge()
{
    stop();
}

QString WechatBridge::stateDir() const
{
    return QDir::homePath() + QStringLiteral("/.openclaw/openclaw-weixin");
}

QString WechatBridge::accountsDir() const
{
    return stateDir() + QStringLiteral("/accounts");
}

QString WechatBridge::bufFilePath(const QString &accountId) const
{
    return stateDir() + QStringLiteral("/buf-%1.json").arg(accountId);
}

void WechatBridge::loadAppConfig()
{
    // 参考 api.ts readPackageJson：从 stateDir 下的 app-config.json 读取 appId/clientVersion
    // 字段：{"appId": "bot", "clientVersion": "132100"}
    QString configFile = stateDir() + QStringLiteral("/app-config.json");
    QFile f(configFile);
    if (!f.open(QIODevice::ReadOnly)) return;
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return;
    QJsonObject obj = doc.object();
    QString aid = obj.value(QStringLiteral("appId")).toString().trimmed();
    if (!aid.isEmpty()) m_appId = aid;
    QString cv = obj.value(QStringLiteral("clientVersion")).toString().trimmed();
    if (!cv.isEmpty()) m_clientVersion = cv;
}

void WechatBridge::setStatus(const QString &s)
{
    if (m_status == s) return;
    m_status = s;
    Q_EMIT statusChanged(s);
}

void WechatBridge::appendLog(const QString &msg)
{
    Q_EMIT logMessage(msg);
}

QNetworkRequest WechatBridge::buildRequest(const QUrl &url, const QString &token) const
{
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("AuthorizationType", "ilink_bot_token");
    quint32 randVal = QRandomGenerator::global()->generate();
    QByteArray uinB64 = QByteArray::number(randVal).toBase64();
    req.setRawHeader("X-WECHAT-UIN", uinB64);
    req.setRawHeader("iLink-App-Id", m_appId.toUtf8());
    req.setRawHeader("iLink-App-ClientVersion", m_clientVersion.toUtf8());
    if (!m_routeTag.isEmpty())
        req.setRawHeader("SKRouteTag", m_routeTag.toUtf8());
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("OpenClaw/2.4.4"));
    if (!token.isEmpty())
        req.setRawHeader("Authorization", ("Bearer " + token).toUtf8());
    return req;
}

QJsonObject WechatBridge::buildBaseInfo() const
{
    QJsonObject info;
    info[QStringLiteral("channel_version")] = QStringLiteral("2.4.4");
    info[QStringLiteral("bot_agent")] = QStringLiteral("OpenClaw");
    return info;
}

QNetworkReply *WechatBridge::apiPost(const QString &baseUrl, const QString &endpoint,
                                      const QJsonObject &body, const QString &token, int timeout)
{
    QString urlStr = baseUrl;
    while (urlStr.endsWith('/')) urlStr.chop(1);
    urlStr += '/' + endpoint;
    QNetworkRequest req = buildRequest(QUrl(urlStr), token);
    QByteArray data = QJsonDocument(body).toJson(QJsonDocument::Compact);
    QNetworkReply *reply = m_nam->post(req, data);

    QTimer *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    timer->start(timeout);

    return reply;
}

QNetworkReply *WechatBridge::apiGet(const QString &baseUrl, const QString &endpoint,
                                     const QString &token, int timeout)
{
    QString urlStr = baseUrl;
    while (urlStr.endsWith('/')) urlStr.chop(1);
    urlStr += '/' + endpoint;
    QNetworkRequest req = buildRequest(QUrl(urlStr), token);
    QNetworkReply *reply = m_nam->get(req);

    QTimer *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    timer->start(timeout);

    return reply;
}

QStringList WechatBridge::listAccountIds() const
{
    QString indexFile = stateDir() + QStringLiteral("/accounts.json");
    QFile f(indexFile);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isArray()) return {};
    QStringList result;
    for (const auto &v : doc.array()) {
        QString s = v.toString().trimmed();
        if (!s.isEmpty()) result << s;
    }
    return result;
}

void WechatBridge::registerAccountId(const QString &id)
{
    QDir().mkpath(stateDir());
    QStringList existing = listAccountIds();
    if (existing.contains(id)) return;
    existing << id;
    QString indexFile = stateDir() + QStringLiteral("/accounts.json");
    QFile f(indexFile);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonArray::fromStringList(existing)).toJson());
        f.close();
    }
}

QString WechatBridge::qrImageToDataUrl(const QString &text, int size)
{
    QImage qrImg = QZXing::encodeData(text,
        QZXing::EncoderFormat_QR_CODE,
        QSize(size, size),
        QZXing::EncodeErrorCorrectionLevel_M,
        true, false);
    if (qrImg.isNull()) return {};
    QByteArray ba;
    QBuffer buf(&ba);
    buf.open(QIODevice::WriteOnly);
    qrImg.save(&buf, "PNG");
    buf.close();
    return QStringLiteral("data:image/png;base64,%1").arg(QString::fromLatin1(ba.toBase64()));
}

QJsonObject WechatBridge::loadAccount(const QString &accountId) const
{
    QString file = accountsDir() + QStringLiteral("/%1.json").arg(accountId);
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return {};
    return doc.object();
}

void WechatBridge::saveAccount(const QString &accountId, const QJsonObject &data)
{
    QDir().mkpath(accountsDir());
    QString file = accountsDir() + QStringLiteral("/%1.json").arg(accountId);
    QFile f(file);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(data).toJson());
        f.close();
    }
}

QString WechatBridge::loadBuf(const QString &accountId) const
{
    QString file = bufFilePath(accountId);
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return {};
    return doc.object()[QStringLiteral("buf")].toString();
}

void WechatBridge::saveBuf(const QString &accountId, const QString &buf)
{
    QDir().mkpath(stateDir());
    QString file = bufFilePath(accountId);
    QFile f(file);
    if (f.open(QIODevice::WriteOnly)) {
        QJsonObject obj;
        obj[QStringLiteral("buf")] = buf;
        f.write(QJsonDocument(obj).toJson());
        f.close();
    }
}

void WechatBridge::saveContextToken(const QString &fromUserId, const QString &token)
{
    // 更新内存缓存（参考 inbound.ts：内存为主，磁盘持久化）
    m_contextTokenCache[fromUserId] = token;

    // 新 token 到达，尝试重发该用户的待发送消息
    flushPendingMessages(fromUserId);

    // 持久化到磁盘
    QString ctxFile = accountsDir() + QStringLiteral("/%1.ctx.json").arg(m_accountId);
    QJsonObject ctx;
    for (auto it = m_contextTokenCache.begin(); it != m_contextTokenCache.end(); ++it)
        ctx[it.key()] = it.value();
    QFile cf(ctxFile);
    if (cf.open(QIODevice::WriteOnly)) {
        cf.write(QJsonDocument(ctx).toJson());
        cf.close();
    }
}

void WechatBridge::flushPendingMessages(const QString &userId)
{
    if (m_pendingMessages.isEmpty()) return;
    // 注意：不要用新会话的 context_token 重发旧会话的消息，
    // 否则旧消息会出现在新会话中（用户看到错乱的消息顺序）。
    // 正确做法：丢弃旧消息，因为它们属于已结束的会话。
    int dropped = 0;
    auto it = m_pendingMessages.begin();
    while (it != m_pendingMessages.end()) {
        if (it->toUserId == userId) {
            it = m_pendingMessages.erase(it);
            dropped++;
        } else {
            ++it;
        }
    }
    if (dropped > 0) {
        appendLog(QStringLiteral("flushPendingMessages: dropped %1 stale messages for %2 (old session ended)")
            .arg(dropped).arg(userId));
    }
}

void WechatBridge::restoreContextTokens()
{
    if (m_accountId.isEmpty()) return;
    QString ctxFile = accountsDir() + QStringLiteral("/%1.ctx.json").arg(m_accountId);
    QFile cf(ctxFile);
    if (!cf.open(QIODevice::ReadOnly)) return;
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(cf.readAll(), &err);
    cf.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return;
    QJsonObject obj = doc.object();
    m_contextTokenCache.clear();
    for (auto it = obj.begin(); it != obj.end(); ++it)
        m_contextTokenCache[it.key()] = it.value().toString();
}

QString WechatBridge::getContextToken(const QString &userId) const
{
    auto it = m_contextTokenCache.find(userId);
    return it != m_contextTokenCache.end() ? it.value() : QString();
}

/**
 * Load SKRouteTag from config file ~/.openclaw/openclaw-weixin/route-tag.json
 * 参考 api.ts loadConfigRouteTag()
 */
QString WechatBridge::loadRouteTag() const
{
    QString configFile = stateDir() + QStringLiteral("/route-tag.json");
    QFile f(configFile);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return {};
    return doc.object().value(QStringLiteral("routeTag")).toString();
}

void WechatBridge::tryRestoreSession()
{
    QStringList ids = listAccountIds();
    if (ids.isEmpty()) {
        requestQRCode();
        return;
    }
    QString id = ids.last();
    QJsonObject acct = loadAccount(id);
    if (acct.isEmpty() || !acct.contains(QStringLiteral("token"))) {
        requestQRCode();
        return;
    }
    m_accountId = id;
    m_token = acct[QStringLiteral("token")].toString();
    m_baseUrl = acct.value(QStringLiteral("baseUrl")).toString();
    if (m_baseUrl.isEmpty()) m_baseUrl = FIXED_BASE_URL;
    m_userId = acct.value(QStringLiteral("userId")).toString();
    m_getUpdatesBuf = loadBuf(id);
    m_loggedInUser = id;
    restoreContextTokens();
    setStatus(QStringLiteral("connected"));
    Q_EMIT loginSuccess(id);
    appendLog(QStringLiteral("Restored session for account %1").arg(id));
    startPolling();
    notifyStart();
}

void WechatBridge::requestQRCode()
{
    setStatus(QStringLiteral("connecting"));
    QStringList ids = listAccountIds();
    QJsonArray localTokens;
    for (const auto &id : ids) {
        QJsonObject acct = loadAccount(id);
        QString t = acct.value(QStringLiteral("token")).toString();
        if (!t.isEmpty()) localTokens.append(t);
    }
    QJsonObject body;
    body[QStringLiteral("local_token_list")] = localTokens;

    QNetworkReply *reply = apiPost(m_baseUrl.isEmpty() ? FIXED_BASE_URL : m_baseUrl,
        QStringLiteral("ilink/bot/get_bot_qrcode?bot_type=3"), body, {}, 20000);

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            m_lastError = QStringLiteral("QR request failed: %1").arg(reply->errorString());
            Q_EMIT errorOccurred(m_lastError);
            setStatus(QStringLiteral("error"));
            return;
        }
        QByteArray data = reply->readAll();
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(data, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            m_lastError = QStringLiteral("QR parse error");
            Q_EMIT errorOccurred(m_lastError);
            setStatus(QStringLiteral("error"));
            return;
        }
        QJsonObject resp = doc.object();
        QString qrcodeUrl = resp[QStringLiteral("qrcode_img_content")].toString();
        m_qrcodeKey = resp[QStringLiteral("qrcode")].toString();
        if (qrcodeUrl.isEmpty()) {
            Q_EMIT errorOccurred(QStringLiteral("Failed to get QR code"));
            setStatus(QStringLiteral("error"));
            return;
        }
        QString dataUrl = qrImageToDataUrl(qrcodeUrl, 300);
        if (dataUrl.isEmpty()) dataUrl = qrcodeUrl;
        m_qrcodeData = dataUrl;
        Q_EMIT qrcodeReady(dataUrl);
        setStatus(QStringLiteral("qrcode"));
        m_qrScanned = false;
        m_verifyCode.clear();
        m_qrRefreshCount = 0;
        m_qrPollTimer->start(1000);
        appendLog(QStringLiteral("QR code obtained, polling for scan..."));
    });
}

void WechatBridge::pollQRStatus()
{
    if (m_qrcodeKey.isEmpty()) return;
    QString endpoint = QStringLiteral("ilink/bot/get_qrcode_status?qrcode=%1")
                           .arg(QString::fromUtf8(QUrl::toPercentEncoding(m_qrcodeKey)));
    if (!m_verifyCode.isEmpty())
        endpoint += QStringLiteral("&verify_code=%1")
                        .arg(QString::fromUtf8(QUrl::toPercentEncoding(m_verifyCode)));

    QNetworkReply *reply = apiGet(m_baseUrl, endpoint, {}, POLL_TIMEOUT);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            if (reply->error() == QNetworkReply::OperationCanceledError) {
                m_qrPollTimer->start(1000);
                return;
            }
            m_qrPollTimer->start(3000);
            return;
        }
        QByteArray data = reply->readAll();
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(data, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            m_qrPollTimer->start(3000);
            return;
        }
        QJsonObject resp = doc.object();
        QString s = resp[QStringLiteral("status")].toString();

        if (s == QStringLiteral("confirmed")) {
            m_qrPollTimer->stop();
            m_qrRefreshCount = 0;
            m_accountId = resp[QStringLiteral("ilink_bot_id")].toString();
            m_token = resp[QStringLiteral("bot_token")].toString();
            m_baseUrl = resp.value(QStringLiteral("baseurl")).toString();
            if (m_baseUrl.isEmpty()) m_baseUrl = FIXED_BASE_URL;
            m_userId = resp.value(QStringLiteral("ilink_user_id")).toString();
            m_getUpdatesBuf.clear();
            m_loggedInUser = m_accountId;
            restoreContextTokens();

            saveAccount(m_accountId, QJsonObject{
                {QStringLiteral("token"), m_token},
                {QStringLiteral("baseUrl"), m_baseUrl},
                {QStringLiteral("userId"), m_userId},
                {QStringLiteral("savedAt"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
            });
            registerAccountId(m_accountId);

            setStatus(QStringLiteral("connected"));
            Q_EMIT loginSuccess(m_accountId);
            appendLog(QStringLiteral("Login confirmed"));
            startPolling();
            notifyStart();
        } else if (s == QStringLiteral("scaned")) {
            if (!m_qrScanned) {
                m_qrScanned = true;
                appendLog(QStringLiteral("QR scanned, waiting for confirmation..."));
            }
            m_qrPollTimer->start(1000);
        } else if (s == QStringLiteral("need_verifycode")) {
            Q_EMIT verifyCodeRequired(
                QStringLiteral("Verification code required. Type the code shown on your phone."));
            m_qrPollTimer->start(1000);
        } else if (s == QStringLiteral("verify_code_blocked")) {
            // 参考 login-qr.ts：多次输入错误验证码，刷新二维码
            appendLog(QStringLiteral("Verify code blocked, refreshing QR code"));
            m_verifyCode.clear();
            m_qrRefreshCount++;
            if (m_qrRefreshCount <= 3) {
                QTimer::singleShot(2000, this, [this]() {
                    if (m_qrPollTimer->isActive()) return;
                    requestQRCode();
                });
            } else {
                Q_EMIT errorOccurred(QStringLiteral("Verify code blocked after 3 attempts, please try again"));
                setStatus(QStringLiteral("error"));
            }
        } else if (s == QStringLiteral("expired")) {
            m_qrPollTimer->stop();
            m_qrRefreshCount++;
            if (m_qrRefreshCount <= 3) {
                appendLog(QStringLiteral("QR code expired, refreshing (%1/3)...").arg(m_qrRefreshCount));
                QTimer::singleShot(2000, this, [this]() {
                    if (m_qrPollTimer->isActive()) return; // already polling again
                    requestQRCode();
                });
            } else {
                Q_EMIT errorOccurred(QStringLiteral("QR code expired after 3 refreshes, please try again"));
                setStatus(QStringLiteral("error"));
            }
        } else if (s == QStringLiteral("scaned_but_redirect")) {
            QString redirectHost = resp.value(QStringLiteral("redirect_host")).toString();
            if (!redirectHost.isEmpty()) {
                m_baseUrl = QStringLiteral("https://%1").arg(redirectHost);
                appendLog(QStringLiteral("QR redirect to %1").arg(m_baseUrl));
            }
            m_qrPollTimer->start(1000);
        } else if (s == QStringLiteral("binded_redirect")) {
            m_qrPollTimer->stop();
            Q_EMIT errorOccurred(QStringLiteral("This account is already connected elsewhere"));
            setStatus(QStringLiteral("error"));
        } else {
            m_qrPollTimer->start(1000);
        }
    });
}

void WechatBridge::startPolling()
{
    if (m_pollRunning) return;
    appendLog(QStringLiteral("[diag] startPolling: begin"));
    m_pollRunning = true;
    m_pollCount = 0;
    m_consecutiveFailures = 0;
    m_pollTimer->start(0);
    appendLog(QStringLiteral("[diag] startPolling: done, timer scheduled"));
}

void WechatBridge::stopPolling()
{
    appendLog(QStringLiteral("[diag] stopPolling: pollRunning=%1 activeReply=%2")
        .arg(m_pollRunning).arg(m_activeReply ? 1 : 0));
    m_pollTimer->stop();
    m_pollRunning = false;
    if (m_activeReply) {
        m_activeReply->abort();
        m_activeReply = nullptr;
    }
    appendLog(QStringLiteral("[diag] stopPolling: done"));
}

void WechatBridge::pollLoop()
{
    if (!m_pollRunning) {
        appendLog(QStringLiteral("[diag] pollLoop: skipped (not running)"));
        return;
    }

    // ── 参考 session-guard.ts：检查 1 小时暂停期 ──
    if (m_sessionPauseUntil > 0) {
        qint64 remaining = m_sessionPauseUntil - QDateTime::currentMSecsSinceEpoch();
        if (remaining > 0) {
            appendLog(QStringLiteral("[diag] pollLoop: session paused, %1s remaining")
                .arg(remaining / 1000));
            // 仍在暂停中，等暂停结束再发请求
            if (m_pollRunning)
                m_pollTimer->start(qMin(remaining, (qint64)5000));
            return;
        }
        m_sessionPauseUntil = 0;
        m_consecutiveFailures = 0;
        appendLog(QStringLiteral("Session pause expired, resuming polling"));
    }

    m_pollCount++;
    if (m_pollCount % 10 == 0)
        appendLog(QStringLiteral("heartbeat: %1 polls").arg(m_pollCount));

    QJsonObject body;
    body[QStringLiteral("get_updates_buf")] = m_getUpdatesBuf;
    body[QStringLiteral("base_info")] = buildBaseInfo();

    QNetworkReply *reply = apiPost(m_baseUrl, QStringLiteral("ilink/bot/getupdates"),
                                    body, m_token, m_nextPollTimeoutMs);
    m_activeReply = reply;

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (m_activeReply == reply) m_activeReply = nullptr;
        if (!m_pollRunning) return;

        // ── 处理网络层错误（超时/断连等） ──
        if (reply->error() != QNetworkReply::NoError) {
            if (reply->error() == QNetworkReply::OperationCanceledError) {
                // 长轮询正常超时：服务器在约定时间内无新消息返回。
                // 参考实现将 AbortError 视为正常事件返回空响应，继续 poll 循环。
                // 同时重置连续失败计数（与 TS 参考一致：超时不视为失败）
                appendLog(QStringLiteral("[diag] poll timeout (#%1), failures=%2, nextTimeout=%3ms")
                    .arg(m_pollCount).arg(m_consecutiveFailures).arg(m_nextPollTimeoutMs));
                m_consecutiveFailures = 0;
                m_pollTimer->start(50);
                return;
            }
            // 其他网络错误：参考 monitor.ts 的 catch 分支
            appendLog(QStringLiteral("pollError(#%1): %2 (failures=%3/%4)")
                .arg(m_pollCount).arg(reply->errorString()).arg(m_consecutiveFailures + 1).arg(MAX_CONSECUTIVE_FAILURES));
            m_consecutiveFailures++;
            if (m_consecutiveFailures >= MAX_CONSECUTIVE_FAILURES) {
                appendLog(QStringLiteral("[diag] backoff 30s after %1 failures").arg(MAX_CONSECUTIVE_FAILURES));
                m_consecutiveFailures = 0;
                m_pollTimer->start(BACKOFF_DELAY_MS);
            } else {
                m_pollTimer->start(RETRY_DELAY_MS);
            }
            return;
        }

        // ── 解析响应 JSON ──
        QByteArray data = reply->readAll();
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(data, &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            appendLog(QStringLiteral("[diag] poll JSON parse error: %1 (data=%2bytes)")
                .arg(err.errorString()).arg(data.size()));
            m_consecutiveFailures++;
            if (m_consecutiveFailures >= MAX_CONSECUTIVE_FAILURES) {
                m_consecutiveFailures = 0;
                m_pollTimer->start(BACKOFF_DELAY_MS);
            } else {
                m_pollTimer->start(RETRY_DELAY_MS);
            }
            return;
        }
        QJsonObject resp = doc.object();

        // ── 参考 monitor.ts：统一的 ret/errcode 检查 ──
        int errcode = resp.value(QStringLiteral("errcode")).toInt(0);
        int ret = resp.value(QStringLiteral("ret")).toInt(0);
        bool isApiError = (ret != 0) || (errcode != 0);

        if (isApiError) {
            bool isSessionExpired = (errcode == -14 || ret == -14);
            if (isSessionExpired) {
                // 参考 session-guard.ts：暂停 1 小时冷却期，不反复重试
                appendLog(QStringLiteral("[diag] session expired (errcode=%1 ret=%2), pause 1h").arg(errcode).arg(ret));
                m_sessionPauseUntil = QDateTime::currentMSecsSinceEpoch() + SESSION_PAUSE_DURATION_MS;
                m_consecutiveFailures = 0;
                appendLog(QStringLiteral("Session expired (errcode=-14), pausing bot for %1 min")
                    .arg(SESSION_PAUSE_DURATION_MS / 60000));
                // 5 秒后检查暂停是否结束（实际会等 1 小时）
                m_pollTimer->start(5000);
                return;
            }
            // 其他 API 错误：连续失败计数 + 退避
            appendLog(QStringLiteral("[diag] API error: ret=%1 errcode=%2 (failures=%3/%4)")
                .arg(ret).arg(errcode).arg(m_consecutiveFailures + 1).arg(MAX_CONSECUTIVE_FAILURES));
            m_consecutiveFailures++;
            appendLog(QStringLiteral("poll ret=%1 errcode=%2 (%3/%4)")
                .arg(ret).arg(errcode).arg(m_consecutiveFailures).arg(MAX_CONSECUTIVE_FAILURES));
            if (m_consecutiveFailures >= MAX_CONSECUTIVE_FAILURES) {
                m_consecutiveFailures = 0;
                m_pollTimer->start(BACKOFF_DELAY_MS);
            } else {
                m_pollTimer->start(RETRY_DELAY_MS);
            }
            return;
        }

        // ── 成功路径 ──
        m_consecutiveFailures = 0;
        m_lastEventAt = QDateTime::currentMSecsSinceEpoch();

        if (resp.contains(QStringLiteral("get_updates_buf"))) {
            m_getUpdatesBuf = resp[QStringLiteral("get_updates_buf")].toString();
            saveBuf(m_accountId, m_getUpdatesBuf);
        }

        // Respect server-suggested long-poll timeout (5s~120s 安全区间)
        if (resp.contains(QStringLiteral("longpolling_timeout_ms"))) {
            int serverTimeout = resp[QStringLiteral("longpolling_timeout_ms")].toInt();
            if (serverTimeout > 5000 && serverTimeout <= 120000)
                m_nextPollTimeoutMs = serverTimeout;
        }

        QJsonArray msgList = resp.value(QStringLiteral("messages")).toArray();
        if (msgList.isEmpty())
            msgList = resp.value(QStringLiteral("msgs")).toArray();

        if (msgList.isEmpty()) {
            appendLog(QStringLiteral("[diag] poll success (#%1): no msgs, next timeout %2ms")
                .arg(m_pollCount).arg(m_nextPollTimeoutMs));
        } else {
            appendLog(QStringLiteral("[diag] poll success (#%1): %2 msgs")
                .arg(m_pollCount).arg(msgList.size()));
            for (const auto &mv : msgList) {
                QJsonObject msg = mv.toObject();
                auto fromId = msg[QStringLiteral("from_user_id")].toString();
                if (fromId == m_userId && fromId == msg.value(QStringLiteral("to_user_id")).toString())
                    continue;

                QString text;
                int mediaType = 0;
                bool hasAttachment = false;
                QJsonArray itemList = msg.value(QStringLiteral("item_list")).toArray();
                for (const auto &iv : itemList) {
                    QJsonObject item = iv.toObject();
                    int type = item[QStringLiteral("type")].toInt();
                    if (type == 1) {
                        QString t = item.value(QStringLiteral("text_item"))
                                       .toObject()
                                       .value(QStringLiteral("text"))
                                       .toString();
                        if (!t.isEmpty()) text += (text.isEmpty() ? QString() : QStringLiteral("\n")) + t;
                    } else if (type >= 2 && type <= 5) {
                        hasAttachment = true;
                        mediaType = type;
                    }
                }
                if (text.isEmpty() && !hasAttachment)
                    text = msg.value(QStringLiteral("content")).toString();

                // Helper: resolve sender display name with fallback (nickname → name → ID)
                auto resolveFromName = [&]() -> QString {
                    QString n = msg.value(QStringLiteral("from_user_nickname")).toString();
                    if (!n.isEmpty()) return n;
                    n = msg.value(QStringLiteral("from_user_name")).toString();
                    if (!n.isEmpty()) return n;
                    return msg[QStringLiteral("from_user_id")].toString();
                };

                // Process attachments asynchronously (download from CDN, decrypt, save to temp)
                if (hasAttachment) {
                    QString resolvedFrom = resolveFromName();
                    bool textAlreadyEmitted = !text.isEmpty();
                    for (const auto &iv : itemList) {
                        QJsonObject item = iv.toObject();
                        int type = item[QStringLiteral("type")].toInt();
                        if (type >= 2 && type <= 5)
                            processAttachmentItem(item,
                                msg[QStringLiteral("from_user_id")].toString(),
                                resolvedFrom,
                                msg.value(QStringLiteral("room_name")).toString(),
                                msg.value(QStringLiteral("room_id")).toString(),
                                msg.value(QStringLiteral("create_time")).toInteger(QDateTime::currentMSecsSinceEpoch()),
                                textAlreadyEmitted);
                    }
                    // Save context token before proceeding
                    if (msg.contains(QStringLiteral("context_token")))
                        saveContextToken(msg[QStringLiteral("from_user_id")].toString(),
                                         msg[QStringLiteral("context_token")].toString());
                    // If message has text AND attachment, emit the text part now.
                    // The CDN callback will separately emit the file reference.
                    // For pure-attachment (no text), skip here — CDN callback handles it.
                    if (text.isEmpty())
                        continue;
                }

                if (msg.contains(QStringLiteral("context_token")))
                    saveContextToken(msg[QStringLiteral("from_user_id")].toString(),
                                     msg[QStringLiteral("context_token")].toString());

                // 异步获取 typing_ticket，用于后续发送"对方正在输入"指示
                if (msg.contains(QStringLiteral("from_user_id"))) {
                    QString uid = msg[QStringLiteral("from_user_id")].toString();
                    QString ctoken = msg.value(QStringLiteral("context_token")).toString();
                    fetchUserConfig(uid, ctoken);
                }

                Q_EMIT messageReceived(
                    msg.value(QStringLiteral("from_user_nickname")).toString().isEmpty()
                        ? msg.value(QStringLiteral("from_user_name")).toString().isEmpty()
                              ? msg[QStringLiteral("from_user_id")].toString()
                              : msg.value(QStringLiteral("from_user_name")).toString()
                        : msg.value(QStringLiteral("from_user_nickname")).toString(),
                    msg[QStringLiteral("from_user_id")].toString(),
                    text,
                    msg.value(QStringLiteral("room_name")).toString(),
                    msg.value(QStringLiteral("room_id")).toString(),
                    msg.value(QStringLiteral("create_time")).toInteger(QDateTime::currentMSecsSinceEpoch()),
                    msg.value(QStringLiteral("context_token")).toString());
            }
        }

        m_pollTimer->start(500);
    });
}

QString WechatBridge::tempDir() const
{
    QString dir = QDir::tempPath() + QStringLiteral("/wechat-attachments");
    QDir().mkpath(dir);
    return dir;
}

QString WechatBridge::saveAttachmentToTemp(const QByteArray &data, const QString &fileName)
{
    QString path = tempDir() + QStringLiteral("/") + fileName;
    // Avoid overwriting existing files
    QFileInfo fi(path);
    if (fi.exists()) {
        int n = 1;
        while (QFileInfo(fi.absolutePath() + QStringLiteral("/") +
                         fi.completeBaseName() + QStringLiteral("_%1.").arg(n) + fi.suffix()).exists())
            n++;
        path = fi.absolutePath() + QStringLiteral("/") +
               fi.completeBaseName() + QStringLiteral("_%1.").arg(n) + fi.suffix();
    }
    QFile f(path);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(data);
        f.close();
        appendLog(QStringLiteral("Saved attachment: %1 (%2 bytes)").arg(path).arg(data.size()));
    }
    return path;
}

void WechatBridge::processAttachmentItem(const QJsonObject &item, const QString &fromUserId,
                                          const QString &fromName, const QString &roomName,
                                          const QString &roomId, qint64 timestamp,
                                          bool textAlreadyEmitted)
{
    int type = item[QStringLiteral("type")].toInt();
    QString typeName;
    QString encryptQueryParam;
    QString fullUrl;
    QByteArray aesKey;
    QString fileName;

    QJsonObject media;
    if (type == MediaImage) {
        QJsonObject imgItem = item.value(QStringLiteral("image_item")).toObject();
        media = imgItem.value(QStringLiteral("media")).toObject();
        encryptQueryParam = media.value(QStringLiteral("encrypt_query_param")).toString();
        fullUrl = media.value(QStringLiteral("full_url")).toString();
        // image_item.aeskey (hex) takes precedence over media.aes_key (base64).
        // Normalize to base64 and use parseAesKey (matching reference pic-decrypt.ts).
        QString imgAesKey = imgItem.value(QStringLiteral("aeskey")).toString();
        if (!imgAesKey.isEmpty())
            aesKey = parseAesKey(QByteArray::fromHex(imgAesKey.toLatin1()).toBase64());
        else
            aesKey = parseAesKey(media.value(QStringLiteral("aes_key")).toString().toLatin1());
        fileName = QStringLiteral("image_%1.png").arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
        typeName = QStringLiteral("image");
    } else if (type == MediaFile) {
        QJsonObject fileItem = item.value(QStringLiteral("file_item")).toObject();
        media = fileItem.value(QStringLiteral("media")).toObject();
        encryptQueryParam = media.value(QStringLiteral("encrypt_query_param")).toString();
        fullUrl = media.value(QStringLiteral("full_url")).toString();
        aesKey = parseAesKey(media.value(QStringLiteral("aes_key")).toString().toLatin1());
        if (aesKey.isEmpty())
            appendLog(QStringLiteral("File attachment has empty/invalid aes_key, download may fail"));
        // Sanitize: strip directory components to prevent path traversal
        QString rawFileName = fileItem.value(QStringLiteral("file_name")).toString();
        fileName = QFileInfo(rawFileName).fileName();
        if (fileName.isEmpty())
            fileName = QStringLiteral("file_%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
        typeName = QStringLiteral("file");
    } else if (type == MediaVoice) {
        QJsonObject voiceItem = item.value(QStringLiteral("voice_item")).toObject();
        media = voiceItem.value(QStringLiteral("media")).toObject();
        encryptQueryParam = media.value(QStringLiteral("encrypt_query_param")).toString();
        fullUrl = media.value(QStringLiteral("full_url")).toString();
        aesKey = parseAesKey(media.value(QStringLiteral("aes_key")).toString().toLatin1());
        if (aesKey.isEmpty())
            appendLog(QStringLiteral("Voice attachment has empty/invalid aes_key, download may fail"));
        fileName = QStringLiteral("voice_%1.silk").arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
        typeName = QStringLiteral("voice");
    } else if (type == MediaVideo) {
        QJsonObject videoItem = item.value(QStringLiteral("video_item")).toObject();
        media = videoItem.value(QStringLiteral("media")).toObject();
        encryptQueryParam = media.value(QStringLiteral("encrypt_query_param")).toString();
        fullUrl = media.value(QStringLiteral("full_url")).toString();
        aesKey = parseAesKey(media.value(QStringLiteral("aes_key")).toString().toLatin1());
        if (aesKey.isEmpty())
            appendLog(QStringLiteral("Video attachment has empty/invalid aes_key, download may fail"));
        fileName = QStringLiteral("video_%1.mp4").arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
        typeName = QStringLiteral("video");
    }

    if (encryptQueryParam.isEmpty() && fullUrl.isEmpty()) {
        appendLog(QStringLiteral("Attachment %1 has no encrypt_query_param or full_url, skipping").arg(typeName));
        return;
    }

    appendLog(QStringLiteral("Downloading %1 attachment...").arg(typeName));
    downloadCdnContent(encryptQueryParam, fullUrl, aesKey, fileName, type,
                       fromUserId, fromName, roomName, roomId, timestamp,
                       textAlreadyEmitted);
}

void WechatBridge::downloadCdnContent(const QString &encryptQueryParam, const QString &fullUrl,
                                       const QByteArray &aesKey,
                                       const QString &fileName, int mediaType,
                                       const QString &fromUserId, const QString &fromName,
                                       const QString &roomName, const QString &roomId, qint64 timestamp,
                                       bool suppressMessageReceived)
{
    // Per official pic-decrypt.ts: use full_url if provided, otherwise construct from cdnBaseUrl
    QString cdnUrl;
    if (!fullUrl.isEmpty()) {
        cdnUrl = fullUrl;
    } else if (!encryptQueryParam.isEmpty()) {
        cdnUrl = m_cdnBaseUrl + QStringLiteral("/download?encrypted_query_param=")
                 + QUrl::toPercentEncoding(encryptQueryParam);
    } else {
        appendLog(QStringLiteral("CDN download: both fullUrl and encryptQueryParam are empty"));
        Q_EMIT attachmentReceived(fromUserId, QString(), fileName, mediaType);
        Q_EMIT messageReceived(fromName, fromUserId,
            QStringLiteral("[%1]").arg(mediaType == MediaImage ? tr("Image")
                : mediaType == MediaVideo ? tr("Video")
                : mediaType == MediaVoice ? tr("Voice")
                : tr("File")),
            roomName, roomId, timestamp, QString());
        return;
    }

    QNetworkRequest req{QUrl(cdnUrl)};
    // Per official pic-decrypt.ts: CDN download is a plain fetch, no auth headers

    QNetworkReply *reply = m_nam->get(req);

    QTimer *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    timer->start(30000);

    connect(reply, &QNetworkReply::finished, this, [this, reply, aesKey, fileName, mediaType,
                                                     fromUserId, fromName, roomName, roomId, timestamp,
                                                     suppressMessageReceived]() {
        reply->deleteLater();

        // Read HTTP status code and response body for detailed error logging
        int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray respBody = reply->readAll();

        if (reply->error() != QNetworkReply::NoError) {
            QString errDetail = QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(reply->errorString());
            if (!respBody.isEmpty())
                errDetail += QStringLiteral(" body=%3").arg(QString::fromUtf8(respBody.left(500)));
            appendLog(QStringLiteral("CDN download failed: %1").arg(errDetail));
            Q_EMIT attachmentReceived(fromUserId, QString(), fileName, mediaType);
            if (!suppressMessageReceived) {
                QString fallbackText;
                if (mediaType == MediaImage)      fallbackText = tr("[Image receive failed]");
                else if (mediaType == MediaVideo)  fallbackText = tr("[Video receive failed]");
                else if (mediaType == MediaVoice)  fallbackText = tr("[Voice receive failed]");
                else                               fallbackText = tr("[File receive failed]");
                Q_EMIT messageReceived(fromName, fromUserId, fallbackText, roomName, roomId, timestamp, QString());
            }
            return;
        }

        // Check HTTP status code for non-2xx responses (QNetworkAccessManager may not set error for some 4xx/5xx)
        if (httpStatus >= 400) {
            QString errDetail = QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(QString::fromUtf8(respBody.left(500)));
            appendLog(QStringLiteral("CDN download failed: %1").arg(errDetail));
            Q_EMIT attachmentReceived(fromUserId, QString(), fileName, mediaType);
            if (!suppressMessageReceived) {
                Q_EMIT messageReceived(fromName, fromUserId,
                    mediaType == MediaImage ? tr("[Image receive failed]") : tr("[File receive failed]"),
                    roomName, roomId, timestamp, QString());
            }
            return;
        }

        QByteArray encryptedData = respBody;
        QByteArray decryptedData = encryptedData;

        if (!aesKey.isEmpty() && aesKey.size() == 16) {
            decryptedData = wechatAesDecrypt(encryptedData, aesKey);
            if (decryptedData.isEmpty()) {
                appendLog(QStringLiteral("AES decrypt failed, using raw data"));
                decryptedData = encryptedData;
            }
        }

        QString savedPath = saveAttachmentToTemp(decryptedData, fileName);
        appendLog(QStringLiteral("Attachment saved: %1 (%2 bytes)").arg(savedPath).arg(decryptedData.size()));

        Q_EMIT attachmentReceived(fromUserId, savedPath, fileName, mediaType);
        if (!suppressMessageReceived) {
            Q_EMIT messageReceived(fromName, fromUserId,
                QStringLiteral("[%1: %2]")
                    .arg(mediaType == MediaImage ? tr("Image")
                        : mediaType == MediaVideo ? tr("Video")
                        : mediaType == MediaVoice ? tr("Voice")
                        : tr("File"),
                        elidePathForDisplay(savedPath)),
                roomName, roomId, timestamp, QString());
        }
    });
}

void WechatBridge::sendFileMessage(const QString &toUserId, const QString &filePath, const QString &fileName, const QString &contextToken)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        appendLog(QStringLiteral("sendFileMessage: cannot open %1").arg(filePath));
        return;
    }
    QByteArray fileData = f.readAll();
    f.close();

    QString name = fileName.isEmpty() ? QFileInfo(filePath).fileName() : fileName;
    QByteArray md5Raw = QCryptographicHash::hash(fileData, QCryptographicHash::Md5);
    QString md5Hex = QString::fromLatin1(md5Raw.toHex());

    // Determine media type from extension
    QString ext = QFileInfo(name).suffix().toLower();
    static const QSet<QString> imgExts = {"png","jpg","jpeg","gif","bmp","webp","tiff","tif"};
    static const QSet<QString> videoExts = {"mp4","avi","mov","wmv","flv","mkv","webm"};
    int mediaType = imgExts.contains(ext) ? MediaImage
                  : videoExts.contains(ext) ? MediaVideo
                  : MediaFile;

    // Build file info for getUploadUrl request
    // Map MessageItemType -> UploadMediaType: IMAGE(2)->1, VIDEO(5)->2, FILE(4)->3
    int uploadMediaType = mediaType == MediaImage ? 1
                        : mediaType == MediaVideo ? 2
                        : 3;
    QByteArray filekeyBytes(16, '\0');
    for (int i = 0; i < 16; i++)
        filekeyBytes[i] = static_cast<char>(QRandomGenerator::global()->bounded(256));
    QJsonObject fileInfo;
    fileInfo[QStringLiteral("filekey")] = QString::fromLatin1(filekeyBytes.toHex());
    fileInfo[QStringLiteral("media_type")] = uploadMediaType;
    fileInfo[QStringLiteral("to_user_id")] = toUserId;
    fileInfo[QStringLiteral("rawsize")] = fileData.size();
    fileInfo[QStringLiteral("rawfilemd5")] = md5Hex;

    requestUploadUrl(toUserId, filePath, name, fileData, mediaType, fileInfo, contextToken);
}

void WechatBridge::requestUploadUrl(const QString &toUserId, const QString &filePath,
                                     const QString &fileName, const QByteArray &fileData,
                                     int mediaType, const QJsonObject &fileInfo,
                                     const QString &contextToken)
{
    // Generate AES key before getUploadUrl so we can pass it in the request
    QByteArray aesKey(16, '\0');
    for (int i = 0; i < 16; i++)
        aesKey[i] = static_cast<char>(QRandomGenerator::global()->bounded(256));

    QJsonObject body;
    body[QStringLiteral("filekey")] = fileInfo[QStringLiteral("filekey")];
    body[QStringLiteral("media_type")] = fileInfo[QStringLiteral("media_type")];
    body[QStringLiteral("to_user_id")] = fileInfo[QStringLiteral("to_user_id")];
    body[QStringLiteral("rawsize")] = fileInfo[QStringLiteral("rawsize")];
    body[QStringLiteral("rawfilemd5")] = fileInfo[QStringLiteral("rawfilemd5")];

    int encryptedSize = ((fileData.size() + 1 + 15) / 16) * 16;
    body[QStringLiteral("filesize")] = encryptedSize;
    body[QStringLiteral("aeskey")] = QString::fromLatin1(aesKey.toHex());
    body[QStringLiteral("no_need_thumb")] = true;

    body[QStringLiteral("base_info")] = buildBaseInfo();

    appendLog(QStringLiteral("Requesting upload URL for %1 (type=%2, size=%3, encrypted=%4)")
                  .arg(fileName).arg(mediaType).arg(fileData.size()).arg(encryptedSize));


    QNetworkReply *reply = apiPost(m_baseUrl, QStringLiteral("ilink/bot/getuploadurl"),
                                    body, m_token, 20000);

    connect(reply, &QNetworkReply::finished, this, [this, reply, toUserId, filePath, fileName,
                                                     fileData, mediaType, aesKey, fileInfo, contextToken]() {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            appendLog(QStringLiteral("getUploadUrl failed: %1").arg(reply->errorString()));
            return;
        }
        QByteArray respRaw = reply->readAll();
        appendLog(QStringLiteral("getUploadUrl response: %1").arg(QString::fromUtf8(respRaw.left(1000))));
        QJsonDocument doc = QJsonDocument::fromJson(respRaw);
        if (!doc.isObject()) {
            appendLog(QStringLiteral("getUploadUrl: invalid JSON response"));
            return;
        }
        QJsonObject resp = doc.object();
        QString uploadParam = resp[QStringLiteral("upload_param")].toString();
        QString uploadFullUrl = resp[QStringLiteral("upload_full_url")].toString();
        QString thumbUploadParam = resp.value(QStringLiteral("thumb_upload_param")).toString();

        if (uploadParam.isEmpty() && uploadFullUrl.isEmpty()) {
            appendLog(QStringLiteral("getUploadUrl: no upload_param or upload_full_url in response"));
            return;
        }
        QString trimmedFullUrl = uploadFullUrl.trimmed();
        appendLog(QStringLiteral("getUploadUrl: uploadFullUrl=%1 uploadParam=%2")
            .arg(trimmedFullUrl.left(80), uploadParam.left(80)));

        QByteArray encryptedData = wechatAesEncrypt(fileData, aesKey);

        QString filekey = fileInfo[QStringLiteral("filekey")].toString();
        doUploadAndSendFile(toUserId, filePath, fileName, encryptedData, aesKey,
                            mediaType, trimmedFullUrl, uploadParam, thumbUploadParam, fileData.size(),
                            filekey, contextToken);
    });
}

void WechatBridge::doUploadAndSendFile(const QString &toUserId, const QString &filePath,
                                        const QString &fileName, const QByteArray &encryptedData,
                                        const QByteArray &aesKey, int mediaType,
                                        const QString &uploadFullUrl, const QString &uploadParam,
                                        const QString &thumbUploadParam, int rawSize,
                                        const QString &filekey,
                                        const QString &contextToken)
{
    Q_UNUSED(filePath)
    Q_UNUSED(thumbUploadParam)

    // Per official cdn-upload.ts: upload_full_url takes precedence, otherwise construct from upload_param
    QString cdnUrl;
    if (!uploadFullUrl.isEmpty()) {
        cdnUrl = uploadFullUrl;
    } else if (!uploadParam.isEmpty()) {
        // Per official cdn-url.ts: cdnBaseUrl/upload?encrypted_query_param=encodeURIComponent(uploadParam)&filekey=...
        cdnUrl = m_cdnBaseUrl + QStringLiteral("/upload?encrypted_query_param=")
                 + QUrl::toPercentEncoding(uploadParam)
                 + QStringLiteral("&filekey=") + QUrl::toPercentEncoding(filekey);
    } else {
        appendLog(QStringLiteral("CDN upload URL missing (need upload_full_url or upload_param)"));
        return;
    }

    appendLog(QStringLiteral("CDN POST url=%1 ciphertextSize=%2").arg(cdnUrl).arg(encryptedData.size()));

    // Per official cdn-upload.ts: CDN POST with retry (up to 3 attempts, skip 4xx client errors)
    startCdnUploadWithRetry(cdnUrl, encryptedData, toUserId, fileName, aesKey, mediaType, rawSize, 0, contextToken);
}

void WechatBridge::startCdnUploadWithRetry(const QString &cdnUrl,
                                            const QByteArray &encryptedData,
                                            const QString &toUserId, const QString &fileName,
                                            const QByteArray &aesKey, int mediaType,
                                            int rawSize, int retryCount,
                                            const QString &contextToken)
{
    // Per official cdn-upload.ts: client errors (4xx) abort immediately, server errors retry
    QNetworkRequest req{QUrl(cdnUrl)};
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/octet-stream"));

    QNetworkReply *reply = m_nam->post(req, encryptedData);

    QTimer *timer = new QTimer(reply);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, reply, &QNetworkReply::abort);
    timer->start(60000);

    const int maxRetries = 3;
    const QString ctxToken = contextToken.isEmpty() ? getContextToken(toUserId) : contextToken;
    connect(reply, &QNetworkReply::finished, this, [this, reply, cdnUrl, encryptedData,
                                                     toUserId, fileName, aesKey, mediaType,
                                                     rawSize, retryCount, ctxToken]() {
        reply->deleteLater();

        int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        QByteArray respBody = reply->readAll();
        bool isClientError = (httpStatus >= 400 && httpStatus < 500);

        if (reply->error() != QNetworkReply::NoError || httpStatus >= 400) {
            QString errDetail = QStringLiteral("HTTP %1: %2").arg(httpStatus).arg(reply->errorString());
            if (!respBody.isEmpty())
                errDetail += QStringLiteral(" body=%3").arg(QString::fromUtf8(respBody.left(500)));
            appendLog(QStringLiteral("CDN upload failed: %1").arg(errDetail));

            // Retry on server errors (5xx) or network errors, not on client errors (4xx)
            if (!isClientError && retryCount < maxRetries) {
                int delay = 1000 * (retryCount + 1);
                appendLog(QStringLiteral("CDN upload retry %1/%2 in %3ms...")
                              .arg(retryCount + 1).arg(maxRetries).arg(delay));
                QTimer::singleShot(delay, this, [this, cdnUrl, encryptedData,
                                                  toUserId, fileName, aesKey, mediaType,
                                                  rawSize, retryCount, ctxToken]() {
                    startCdnUploadWithRetry(cdnUrl, encryptedData, toUserId, fileName,
                                            aesKey, mediaType, rawSize, retryCount + 1, ctxToken);
                });
            }
            return;
        }

        // Per official cdn-upload.ts: download param comes from x-encrypted-param header
        QString downloadParam = QString::fromUtf8(reply->rawHeader("x-encrypted-param"));
        if (downloadParam.isEmpty()) {
            appendLog(QStringLiteral("CDN upload response missing x-encrypted-param header"));
            return;
        }

        appendLog(QStringLiteral("CDN upload success, downloadParam=%1").arg(downloadParam.left(40)));
        QJsonObject cdnMedia;
        cdnMedia[QStringLiteral("encrypt_query_param")] = downloadParam;
        // TypeScript参考实现: Buffer.from(aeskey.toString("hex")).toString("base64")
        // 先转hex字符串(32字符)，再对这个hex字符串做base64编码(44字符)
        // 微信客户端对文件类型期望的是 base64(hex字符串) 格式
        cdnMedia[QStringLiteral("aes_key")] = QString::fromLatin1(aesKey.toHex().toBase64());
        cdnMedia[QStringLiteral("encrypt_type")] = 1;

        // Build MessageItem per official send.ts
        QJsonObject item;
        item[QStringLiteral("type")] = mediaType;
        if (mediaType == MediaImage) {
            QJsonObject imageItem;
            imageItem[QStringLiteral("media")] = cdnMedia;
            imageItem[QStringLiteral("mid_size")] = encryptedData.size();
            item[QStringLiteral("image_item")] = imageItem;
        } else if (mediaType == MediaVideo) {
            QJsonObject videoItem;
            videoItem[QStringLiteral("media")] = cdnMedia;
            videoItem[QStringLiteral("video_size")] = encryptedData.size();
            item[QStringLiteral("video_item")] = videoItem;
        } else {
            QJsonObject fileItem;
            fileItem[QStringLiteral("media")] = cdnMedia;
            fileItem[QStringLiteral("file_name")] = fileName;
            fileItem[QStringLiteral("len")] = QString::number(rawSize);
            item[QStringLiteral("file_item")] = fileItem;
        }

        // Build sendMessage request per official send.ts
        // ctxToken already captured from outer scope (pre-computed before lambda)

        QJsonObject msg;
        msg[QStringLiteral("from_user_id")] = QStringLiteral("");
        msg[QStringLiteral("to_user_id")] = toUserId;
        msg[QStringLiteral("client_id")] = QStringLiteral("openclaw-weixin-%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(12));
        msg[QStringLiteral("message_type")] = 2;
        msg[QStringLiteral("message_state")] = 2;
        msg[QStringLiteral("item_list")] = QJsonArray{item};
        if (!ctxToken.isEmpty())
            msg[QStringLiteral("context_token")] = ctxToken;

        QJsonObject body;
        body[QStringLiteral("msg")] = msg;
        body[QStringLiteral("base_info")] = buildBaseInfo();

        appendLog(QStringLiteral("sendMessage body: %1").arg(QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact)).left(2000)));

        QNetworkReply *sendReply = apiPost(m_baseUrl, QStringLiteral("ilink/bot/sendmessage"),
                                            body, m_token, 15000);
        connect(sendReply, &QNetworkReply::finished, this, [this, sendReply, toUserId, fileName]() {
            sendReply->deleteLater();
            if (sendReply->error() != QNetworkReply::NoError) {
                QByteArray respBody = sendReply->readAll();
                appendLog(QStringLiteral("sendFileMessage error: %1 body=%2")
                    .arg(sendReply->errorString(), QString::fromUtf8(respBody.left(500))));
                return;
            }
            QByteArray respBody = sendReply->readAll();
            appendLog(QStringLiteral("File sent: %1 -> %2 response=%3")
                .arg(fileName, toUserId, QString::fromUtf8(respBody.left(500))));
        });
    });
}

void WechatBridge::sendMessage(const QString &toUserId, const QString &text,
                                const QString &contextToken)
{
    // contextToken: 如果调用方传入非空则使用传入的（参考 TS 版本 deliver 闭包捕获），
    // 否则从全局缓存取（兼容斜杠命令等无绑定 token 的场景）
    QString token = contextToken.isEmpty() ? getContextToken(toUserId) : contextToken;

    QJsonObject textItem;
    textItem[QStringLiteral("text")] = text;
    QJsonObject item;
    item[QStringLiteral("type")] = 1;
    item[QStringLiteral("text_item")] = textItem;
    QJsonArray itemList = QJsonArray{item};

    QJsonObject msg;
    msg[QStringLiteral("from_user_id")] = QStringLiteral("");
    msg[QStringLiteral("to_user_id")] = toUserId;
    msg[QStringLiteral("client_id")] = QStringLiteral("cli-%1").arg(QUuid::createUuid().toString(QUuid::Id128).left(8));
    msg[QStringLiteral("message_type")] = 2;
    msg[QStringLiteral("message_state")] = 2;
    msg[QStringLiteral("item_list")] = itemList;
    if (!token.isEmpty())
        msg[QStringLiteral("context_token")] = token;

    QJsonObject body;
    body[QStringLiteral("msg")] = msg;
    body[QStringLiteral("base_info")] = buildBaseInfo();

    QNetworkReply *reply = apiPost(m_baseUrl, QStringLiteral("ilink/bot/sendmessage"),
                                    body, m_token, 15000);
    connect(reply, &QNetworkReply::finished, this, [this, reply, toUserId, text]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            QByteArray respBody = reply->readAll();
            QString errMsg = reply->errorString();
            appendLog(QStringLiteral("sendMessage error: %1 body=%2")
                .arg(errMsg, QString::fromUtf8(respBody.left(500))));

            // 检查是否为 context_token 过期（HTTP 400 时可能返回 errcode=-14 或 ret=-2）
            bool tokenInvalid = false;
            if (reply->error() == QNetworkReply::ProtocolInvalidOperationError) {
                QJsonParseError pe;
                QJsonDocument errDoc = QJsonDocument::fromJson(respBody, &pe);
                if (pe.error == QJsonParseError::NoError && errDoc.isObject()) {
                    int errcode = errDoc.object().value(QStringLiteral("errcode")).toInt(0);
                    int ret = errDoc.object().value(QStringLiteral("ret")).toInt(0);
                    if (errcode == -14 || ret == -14 || ret == -2) {
                        tokenInvalid = true;
                        appendLog(QStringLiteral("sendMessage: token invalid (errcode=%1 ret=%2), queuing message for %3")
                            .arg(errcode).arg(ret).arg(toUserId));
                        m_contextTokenCache.remove(toUserId);
                    }
                }
            }

            // token 无效时缓存消息，等新 token 到达后丢弃（flushPendingMessages 只丢弃不重发，
            // 因为用新会话的 token 重发旧消息会出现在新会话中）
            // 上限保护：每个用户最多缓存 5 条待发送消息，防止内存无限增长
            if (tokenInvalid) {
                int userPending = 0;
                for (const auto& pm : m_pendingMessages)
                    if (pm.toUserId == toUserId) userPending++;
                if (userPending < 5) {
                    m_pendingMessages.append({toUserId, text});
                } else {
                    appendLog(QStringLiteral("sendMessage: pending messages limit reached for %1, dropping message").arg(toUserId));
                }
                return;
            }

            Q_EMIT messageSendFailed(toUserId, text, errMsg);
            return;
        }

        // 检查 HTTP 200 但 API 返回错误的情况
        // 官方错误码：ret=-2（参数错误，通常是 context_token 无效/过期）、errcode=-14（会话过期）
        // 参考 CSDN 博文：缺少 context_token 时消息静默丢失（HTTP 200 空响应），
        // 无效 context_token 时返回 ret=-2。因此不能"不带 token 重试"。
        // 正确做法：缓存消息，等下次 getUpdates 带来新 token 后重发。
        QByteArray respBody = reply->readAll();
        QJsonParseError pe;
        QJsonDocument doc = QJsonDocument::fromJson(respBody, &pe);
        if (pe.error == QJsonParseError::NoError && doc.isObject()) {
            QJsonObject resp = doc.object();
            int errcode = resp.value(QStringLiteral("errcode")).toInt(0);
            int ret = resp.value(QStringLiteral("ret")).toInt(0);

            if (errcode == -14 || ret == -14) {
                // 会话过期：清除缓存，缓存消息等新 token
                appendLog(QStringLiteral("sendMessage: session expired (errcode=%1 ret=%2), queuing message for %3")
                    .arg(errcode).arg(ret).arg(toUserId));
                m_contextTokenCache.remove(toUserId);
                m_pendingMessages.append({toUserId, text});
                return;
            } else if (ret == -2) {
                // ret=-2 = context_token 无效/过期：清除缓存，缓存消息等新 token
                appendLog(QStringLiteral("sendMessage: invalid context_token (ret=-2), queuing message for %1")
                    .arg(toUserId));
                m_contextTokenCache.remove(toUserId);
                m_pendingMessages.append({toUserId, text});
                return;
            }

            // 非 -14/-2 的其他错误，记录日志但不视为发送失败
            if (errcode != 0 || ret != 0) {
                appendLog(QStringLiteral("sendMessage: API warning ret=%1 errcode=%2 body=%3")
                    .arg(ret).arg(errcode).arg(QString::fromUtf8(respBody.left(500))));
            }
        }

    });
}

void WechatBridge::fetchUserConfig(const QString &ilinkUserId, const QString &contextToken)
{
    // ── 缓存检查（参考 config-cache.ts） ──
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    auto cit = m_typingTicketCache.find(ilinkUserId);
    if (cit != m_typingTicketCache.end() && now < cit->nextFetchAt) {
        return;
    }

    QJsonObject body;
    body[QStringLiteral("ilink_user_id")] = ilinkUserId;
    if (!contextToken.isEmpty())
        body[QStringLiteral("context_token")] = contextToken;
    body[QStringLiteral("base_info")] = buildBaseInfo();

    auto *reply = apiPost(m_baseUrl, QStringLiteral("ilink/bot/getconfig"),
                           body, m_token, 10000);
    connect(reply, &QNetworkReply::finished, this, [this, reply, ilinkUserId]() {
        reply->deleteLater();
        qint64 now = QDateTime::currentMSecsSinceEpoch();

        // ── Helper: 失败时指数退避更新缓存 ──
        auto applyBackoff = [&]() {
            auto it = m_typingTicketCache.find(ilinkUserId);
            if (it != m_typingTicketCache.end()) {
                it->retryDelayMs = qMin(it->retryDelayMs * 2, CONFIG_CACHE_MAX_RETRY_MS);
                it->nextFetchAt = now + it->retryDelayMs;
            } else {
                m_typingTicketCache[ilinkUserId] = {
                    QString(), now + CONFIG_CACHE_INITIAL_RETRY_MS,
                    CONFIG_CACHE_INITIAL_RETRY_MS, false
                };
            }
        };

        if (reply->error() != QNetworkReply::NoError) {
            applyBackoff();
            return;
        }
        QJsonParseError err;
        QJsonDocument doc = QJsonDocument::fromJson(reply->readAll(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            applyBackoff();
            return;
        }
        QJsonObject resp = doc.object();
        if (resp.value(QStringLiteral("ret")).toInt() != 0) {
            applyBackoff();
            return;
        }
        // ── 成功：24h 随机 TTL ──
        QString ticket = resp.value(QStringLiteral("typing_ticket")).toString();
        qint64 ttl = static_cast<qint64>(
            QRandomGenerator::global()->generateDouble() * CONFIG_CACHE_TTL_MS);
        m_typingTicketCache[ilinkUserId] = {ticket, now + ttl, CONFIG_CACHE_INITIAL_RETRY_MS, true};
    });
}

void WechatBridge::sendTypingIndicator(const QString &toUserId, int status)
{
    // 先确保缓存已加载（可能触发异步请求，但下一次 timer 触发时会用上）
    fetchUserConfig(toUserId, QString());

    QString ticket = m_typingTicketCache.value(toUserId).ticket;
    if (ticket.isEmpty()) {
        // 还没有 typing_ticket，下次 timer 再试（5s 后）
        return;
    }
    QJsonObject body;
    body[QStringLiteral("ilink_user_id")] = toUserId;
    body[QStringLiteral("typing_ticket")] = ticket;
    body[QStringLiteral("status")] = status;
    body[QStringLiteral("base_info")] = buildBaseInfo();

    QNetworkReply *reply = apiPost(m_baseUrl, QStringLiteral("ilink/bot/sendtyping"),
                                    body, m_token, 10000);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            appendLog(QStringLiteral("sendTypingIndicator failed (ignored): %1").arg(reply->errorString()));
        }
    });
}

void WechatBridge::notifyStart()
{
    QJsonObject body;
    body[QStringLiteral("base_info")] = buildBaseInfo();

    QNetworkReply *reply = apiPost(m_baseUrl, QStringLiteral("ilink/bot/msg/notifystart"),
                                    body, m_token, 10000);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            appendLog(QStringLiteral("notifyStart failed (ignored): %1").arg(reply->errorString()));
        }
    });
}

void WechatBridge::notifyStop()
{
    if (m_token.isEmpty()) return;
    QJsonObject body;
    body[QStringLiteral("base_info")] = buildBaseInfo();

    QNetworkReply *reply = apiPost(m_baseUrl, QStringLiteral("ilink/bot/msg/notifystop"),
                                    body, m_token, 10000);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            appendLog(QStringLiteral("notifyStop failed (ignored): %1").arg(reply->errorString()));
        }
    });
}

void WechatBridge::start()
{
    setStatus(QStringLiteral("connecting"));
    tryRestoreSession();
}

void WechatBridge::stop()
{
    notifyStop();
    stopPolling();
    m_qrPollTimer->stop();
    setStatus(QStringLiteral("off"));
    m_loggedInUser.clear();
    m_qrcodeData.clear();
    m_token.clear();
    m_accountId.clear();
    m_pendingMessages.clear();
}

void WechatBridge::login()
{
    stopPolling();
    m_qrPollTimer->stop();
    m_token.clear();
    m_accountId.clear();
    m_qrcodeData.clear();
    requestQRCode();
}

void WechatBridge::logout()
{
    stopPolling();
    m_qrPollTimer->stop();

    QString indexFile = stateDir() + QStringLiteral("/accounts.json");
    QFile f(indexFile);
    if (f.open(QIODevice::WriteOnly)) {
        f.write("[]");
        f.close();
    }

    if (!m_accountId.isEmpty()) {
        QString acctFile = accountsDir() + QStringLiteral("/%1.json").arg(m_accountId);
        QFile af(acctFile);
        if (af.open(QIODevice::WriteOnly)) { af.write("{}"); af.close(); }

        QString ctxFile = accountsDir() + QStringLiteral("/%1.ctx.json").arg(m_accountId);
        QFile cf(ctxFile);
        if (cf.open(QIODevice::WriteOnly)) { cf.write("{}"); cf.close(); }

        QString bufFile = bufFilePath(m_accountId);
        QFile bf(bufFile);
        if (bf.open(QIODevice::WriteOnly)) { bf.write("{}"); bf.close(); }
    }

    appendLog(QStringLiteral("Logged out, accounts cleared"));
    setStatus(QStringLiteral("off"));
    m_loggedInUser.clear();
    m_qrcodeData.clear();
    m_token.clear();
    m_accountId.clear();
    m_pendingMessages.clear();
}
