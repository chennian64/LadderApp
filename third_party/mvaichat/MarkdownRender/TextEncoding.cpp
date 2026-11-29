#include "TextEncoding.h"

#include <QStringDecoder>
#include <QStringEncoder>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#endif

namespace TextEnc {

namespace {

constexpr int kCodePageGb2312 = 20936;
constexpr int kCodePageGbk = 936;
constexpr int kCodePageGb18030 = 54936;

const char kUtf8Bom[] = "\xEF\xBB\xBF";
const char kUtf16LeBom[] = "\xFF\xFE";

int bomLength(const Detected& info)
{
    if (!info.hasBom)
        return 0;
    return info.kind == Kind::Utf8 ? 3 : 2;
}

// Binary heuristic from ZCode looksLikeBinary: a NUL byte anywhere, or more
// than 30% control bytes, means "not text".
bool looksLikeBinary(const QByteArray& bytes)
{
    if (bytes.isEmpty())
        return false;
    int controlBytes = 0;
    for (char raw : bytes) {
        const auto byte = static_cast<unsigned char>(raw);
        if (byte == 0)
            return true;
        if (byte < 0x09 || (byte > 0x0d && byte < 0x20))
            ++controlBytes;
    }
    return static_cast<double>(controlBytes) / bytes.size() > 0.3;
}

int codePageFor(Kind kind)
{
    switch (kind) {
    case Kind::Gb2312:  return kCodePageGb2312;
    case Kind::Gbk:     return kCodePageGbk;
    case Kind::Gb18030: return kCodePageGb18030;
    default:            return 0;
    }
}

QString decodeBody(const QByteArray& body, Kind kind)
{
    switch (kind) {
    case Kind::Utf8:
        return QString::fromUtf8(body);
    case Kind::Utf16LE: {
        QStringDecoder decoder(QStringConverter::Utf16LE);
        return decoder(body);
    }
    default:
        return decodeCodePage(body, codePageFor(kind));
    }
}

QByteArray encodeBody(const QString& text, Kind kind, bool* ok)
{
    if (ok)
        *ok = true;
    switch (kind) {
    case Kind::Utf8:
        return text.toUtf8();
    case Kind::Utf16LE: {
        QStringEncoder encoder(QStringConverter::Utf16LE);
        return encoder(text);
    }
    default: {
#ifdef Q_OS_WIN
        const int codePage = codePageFor(kind);
        if (text.isEmpty())
            return QByteArray("");
        const int size = WideCharToMultiByte(codePage, 0,
                                             reinterpret_cast<const wchar_t*>(text.utf16()),
                                             text.size(), nullptr, 0, nullptr, nullptr);
        if (size <= 0) {
            if (ok)
                *ok = false;
            return {};
        }
        QByteArray out(size, Qt::Uninitialized);
        WideCharToMultiByte(codePage, 0,
                            reinterpret_cast<const wchar_t*>(text.utf16()),
                            text.size(), out.data(), size, nullptr, nullptr);
        return out;
#else
        Q_UNUSED(text);
        if (ok)
            *ok = false;
        return {};
#endif
    }
    }
}

// Round-trip probe used by detection. A 4096-byte sample can end inside a
// multi-byte character, so up to three trailing bytes may be dropped — same
// tolerance as ZCode roundTripsWithOptionalTrailingDrop.
bool roundTripsWithOptionalTrailingDrop(const QByteArray& bytes, int codePage)
{
    if (bytes.isEmpty())
        return true;
#ifdef Q_OS_WIN
    for (int drop = 0; drop <= 3 && drop < bytes.size(); ++drop) {
        const QByteArray candidate = bytes.left(bytes.size() - drop);
        if (candidate.isEmpty())
            continue;
        const QString decoded = decodeCodePage(candidate, codePage);
        if (decoded.isNull())
            continue;
        bool ok = false;
        const int size = WideCharToMultiByte(codePage, 0,
                                             reinterpret_cast<const wchar_t*>(decoded.utf16()),
                                             decoded.size(), nullptr, 0, nullptr, nullptr);
        if (size <= 0)
            continue;
        QByteArray reencoded(size, Qt::Uninitialized);
        WideCharToMultiByte(codePage, 0,
                            reinterpret_cast<const wchar_t*>(decoded.utf16()),
                            decoded.size(), reencoded.data(), size, nullptr, nullptr);
        ok = (reencoded == candidate);
        if (ok)
            return true;
    }
    return false;
#else
    Q_UNUSED(codePage);
    return false;
#endif
}

} // namespace

int utf8CompletionBytes(const QByteArray& buffer)
{
    if (buffer.isEmpty())
        return 0;

    // Walk back over continuation bytes (at most enough for a 4-byte
    // sequence) to find the lead byte of the tail sequence.
    int start = buffer.size() - 1;
    const int earliestStart = qMax(0, buffer.size() - 4);
    while (start > earliestStart
           && (static_cast<unsigned char>(buffer.at(start)) & 0xc0) == 0x80)
        --start;

    const auto lead = static_cast<unsigned char>(buffer.at(start));
    int sequenceBytes = 0;
    if (lead >= 0xc2 && lead <= 0xdf)
        sequenceBytes = 2;
    else if (lead >= 0xe0 && lead <= 0xef)
        sequenceBytes = 3;
    else if (lead >= 0xf0 && lead <= 0xf4)
        sequenceBytes = 4;
    return qMax(0, sequenceBytes - (buffer.size() - start));
}

bool isValidUtf8(const QByteArray& bytes)
{
    const auto* data = reinterpret_cast<const unsigned char*>(bytes.constData());
    const int size = bytes.size();
    int i = 0;
    while (i < size) {
        const unsigned char lead = data[i];
        if (lead <= 0x7f) {
            ++i;
            continue;
        }

        int needed = 0;
        unsigned char low = 0x80;
        unsigned char high = 0xbf;
        if (lead >= 0xc2 && lead <= 0xdf) {
            needed = 1;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            needed = 2;
            if (lead == 0xe0)
                low = 0xa0;
            else if (lead == 0xed)
                high = 0x9f;   // reject UTF-16 surrogate range
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            needed = 3;
            if (lead == 0xf0)
                low = 0x90;
            else if (lead == 0xf4)
                high = 0x8f;
        } else {
            return false;
        }

        if (i + needed >= size)
            return false;   // truncated tail is not valid for a complete buffer
        if (data[i + 1] < low || data[i + 1] > high)
            return false;
        for (int k = 2; k <= needed; ++k) {
            if (data[i + k] < 0x80 || data[i + k] > 0xbf)
                return false;
        }
        i += needed + 1;
    }
    return true;
}

QString decodeCodePage(const QByteArray& bytes, int codePage)
{
#ifdef Q_OS_WIN
    if (codePage <= 0)
        return {};
    if (bytes.isEmpty())
        return QString();
    int size = MultiByteToWideChar(codePage, MB_ERR_INVALID_CHARS, bytes.constData(),
                                   bytes.size(), nullptr, 0);
    UINT flags = MB_ERR_INVALID_CHARS;
    if (size <= 0) {
        // Invalid sequences exist: fall back to replacement characters so a
        // partially corrupt file still opens instead of failing outright.
        size = MultiByteToWideChar(codePage, 0, bytes.constData(), bytes.size(), nullptr, 0);
        flags = 0;
    }
    if (size <= 0)
        return {};
    QString out;
    out.resize(size);
    MultiByteToWideChar(codePage, flags, bytes.constData(), bytes.size(),
                        reinterpret_cast<wchar_t*>(out.data()), size);
    return out;
#else
    Q_UNUSED(bytes);
    Q_UNUSED(codePage);
    return {};
#endif
}

bool detect(const QByteArray& bytes, Detected* out, QString* error)
{
    if (!out)
        return false;

    Detected result;
    if (bytes.size() >= 3 && bytes.startsWith(QByteArray(kUtf8Bom, 3))) {
        result.kind = Kind::Utf8;
        result.hasBom = true;
        *out = result;
        return true;
    }
    if (bytes.size() >= 2 && bytes.startsWith(QByteArray(kUtf16LeBom, 2))) {
        result.kind = Kind::Utf16LE;
        result.hasBom = true;
        *out = result;
        return true;
    }
    if (looksLikeBinary(bytes)) {
        if (error)
            *error = QStringLiteral("Unsupported or binary file content");
        return false;
    }
    if (isValidUtf8(bytes)) {
        result.kind = Kind::Utf8;
        *out = result;
        return true;
    }

#ifdef Q_OS_WIN
    // Ordered from the narrowest table to the widest, so a GB2312-only file is
    // reported as gb2312 and a GBK extension char promotes it to gbk.
    const struct { Kind kind; int codePage; } legacy[] = {
        { Kind::Gb2312,  kCodePageGb2312  },
        { Kind::Gbk,     kCodePageGbk     },
        { Kind::Gb18030, kCodePageGb18030 },
    };
    for (const auto& candidate : legacy) {
        if (roundTripsWithOptionalTrailingDrop(bytes, candidate.codePage)) {
            result.kind = candidate.kind;
            *out = result;
            return true;
        }
    }
#endif

    if (error)
        *error = QStringLiteral("Unsupported or binary file content");
    return false;
}

QString decode(const QByteArray& bytes, const Detected& info)
{
    const int skip = bomLength(info);
    return decodeBody(bytes.mid(skip), info.kind);
}

QByteArray encode(const QString& text, const Detected& info, QString* error)
{
    bool ok = true;
    QByteArray body = encodeBody(text, info.kind, &ok);
    if (!ok) {
        if (error)
            *error = QStringLiteral("Content cannot be encoded as the file's original encoding");
        return {};
    }
    if (info.isLegacyChinese()) {
        // Never silently replace unrepresentable characters with '?'.
        if (decodeBody(body, info.kind) != text) {
            if (error)
                *error = QStringLiteral("Content cannot be encoded as the file's original encoding");
            return {};
        }
    }
    if (info.hasBom) {
        body.prepend(info.kind == Kind::Utf8 ? QByteArray(kUtf8Bom, 3)
                                             : QByteArray(kUtf16LeBom, 2));
    }
    return body;
}

LineDecoder::LineDecoder(const Detected& info)
    : m_info(info)
{
}

QStringList LineDecoder::feed(const QByteArray& chunk)
{
    m_pending.append(chunk);

    if (m_firstChunk) {
        const int skip = bomLength(m_info);
        if (skip > 0) {
            if (m_pending.size() < skip)
                return {};
            m_pending.remove(0, skip);
        }
        m_firstChunk = false;
    }

    int cut = 0;
    if (m_info.kind == Kind::Utf16LE) {
        const int start = (m_pending.size() - 2) & ~1;
        for (int i = start; i >= 0; i -= 2) {
            if (static_cast<unsigned char>(m_pending.at(i)) == 0x0a
                && m_pending.at(i + 1) == 0x00) {
                cut = i + 2;
                break;
            }
        }
    } else {
        cut = m_pending.lastIndexOf('\n') + 1;
    }
    if (cut <= 0)
        return {};

    const QByteArray complete = m_pending.left(cut);
    m_pending.remove(0, cut);
    return take(complete);
}

QStringList LineDecoder::finish()
{
    QStringList lines;
    if (!m_pending.isEmpty()) {
        QByteArray rest = m_pending;
        m_pending.clear();
        if (m_firstChunk) {
            const int skip = bomLength(m_info);
            if (skip > 0 && rest.size() >= skip)
                rest.remove(0, skip);
            m_firstChunk = false;
        }
        lines = take(rest);
    }
    if (!m_partial.isEmpty()) {
        QString last = m_partial;
        m_partial.clear();
        if (last.endsWith(QLatin1Char('\r')))
            last.chop(1);
        lines.append(last);
    }
    return lines;
}

QStringList LineDecoder::take(const QByteArray& bytes)
{
    QString text = decodeBody(bytes, m_info.kind);
    text.prepend(m_partial);
    QStringList parts = text.split(QLatin1Char('\n'));
    m_partial = parts.takeLast();
    for (QString& line : parts) {
        if (line.endsWith(QLatin1Char('\r')))
            line.chop(1);
    }
    return parts;
}

} // namespace TextEnc
