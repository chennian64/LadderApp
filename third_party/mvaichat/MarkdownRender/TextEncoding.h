#ifndef TEXTENCODING_H
#define TEXTENCODING_H

#include <QByteArray>
#include <QString>
#include <QStringList>

// Text encoding detection and lossless round-trip, mirroring ZCode's
// packages/adapters/src/fs/text-metadata.ts:
//
//   UTF-8 BOM -> utf8
//   UTF-16LE BOM -> utf16le
//   binary (NUL or >30% control bytes) -> error
//   strict UTF-8 validation -> utf8
//   gb2312 / gbk / gb18030 round-trip -> that encoding
//   otherwise -> error
//
// The model never sees any of this: tools speak Unicode text only, and the
// detected encoding is carried in metadata so edit/write can write it back
// byte-identically.
namespace TextEnc {

enum class Kind {
    Utf8,
    Utf16LE,
    Gb2312,
    Gbk,
    Gb18030,
};

struct Detected {
    Kind kind = Kind::Utf8;
    bool hasBom = false;

    bool isLegacyChinese() const
    {
        return kind == Kind::Gb2312 || kind == Kind::Gbk || kind == Kind::Gb18030;
    }
};

// `bytes` may be a prefix of the file, but it must end on a character
// boundary. Callers sampling a fixed-size head extend the sample with
// utf8CompletionBytes() before calling this (same contract as ZCode).
// Returns false and fills `error` when the content is binary or no supported
// encoding round-trips.
bool detect(const QByteArray& bytes, Detected* out, QString* error);

// Number of extra bytes needed to complete a UTF-8 sequence cut at the end of
// `buffer` (ZCode getUtf8CompletionBytes). Returns 0 when the tail is complete:
// ASCII, a full character, or a lead byte that cannot start UTF-8. A non-zero
// result means the caller should read that many more real bytes and re-detect;
// it does not by itself confirm the buffer is UTF-8.
int utf8CompletionBytes(const QByteArray& buffer);

// Decode to Unicode logical text. The BOM, if any, is stripped; line endings
// are preserved as-is (callers normalize on their own).
QString decode(const QByteArray& bytes, const Detected& info);

// Encode back with the detected encoding and BOM policy. Legacy Chinese
// encodings are round-trip verified: characters that cannot be represented
// make this return a null QByteArray plus `error` instead of silently writing
// '?' (ZCode assertLegacyEncodingRoundTrip).
QByteArray encode(const QString& text, const Detected& info, QString* error);

// Strict UTF-8 check for a complete buffer: a truncated trailing sequence is
// NOT valid here (ZCode TextDecoder with fatal:true).
bool isValidUtf8(const QByteArray& bytes);

// Decode a complete buffer with a Windows code page (936 / 54936 / 932 / ...).
// Returns a null QString on non-Windows or when the code page is unknown.
QString decodeCodePage(const QByteArray& bytes, int codePage);

// Incremental line splitter. Chunks are cut at the last newline byte, so a
// multi-byte character is never split across decodes. Returns complete lines
// without the trailing "\n" (and without "\r").
class LineDecoder
{
public:
    explicit LineDecoder(const Detected& info);

    QStringList feed(const QByteArray& chunk);
    QStringList finish();

private:
    QStringList take(const QByteArray& bytes);
    QByteArray m_pending;
    QString m_partial;
    Detected m_info;
    bool m_firstChunk = true;
};

} // namespace TextEnc

#endif // TEXTENCODING_H
