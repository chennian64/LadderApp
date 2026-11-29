#ifndef OCRRELAY_H
#define OCRRELAY_H

#include <QByteArray>
#include <QCryptographicHash>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QList>
#include <QMutex>
#include <QMutexLocker>
#include <QString>

/// 视觉转文本中继（Batch 9）：给**非多模态**模型配一副"眼睛"。
///
/// 与 DS Bot images.js 同口径：模型都允许收到图片，但请求真正发往一个读不了图的模型
/// 之前，每张图先用一个**视觉模型**读成文本。文本按图片内容缓存，重复的图不重复读，
/// 且同一段文字反复出现，prompt 缓存仍能命中。
///
/// 本头文件是纯逻辑（无 QObject/moc/网络），可被自检直接编译；真正的网络调用在
/// AIChatDialog（它持有各 provider），把结果写回本文件的缓存。
namespace MVOcr {

/// 发给视觉模型的指令（对齐 DS Bot OCR_PROMPT 的语义）。
inline QString prompt()
{
    return QStringLiteral(
        "Transcribe all text in this image exactly, in its original language, keeping line "
        "breaks and reading order; use Markdown tables for tables.\n"
        "Then add a line starting with \"Image:\" that describes in one sentence what the "
        "image shows (objects, layout, colours) so a reader who cannot see it still "
        "understands it.\nDo not add anything else.");
}

/// 图片内容摘要（原始字节的 Sha256 前 16 位十六进制）：读图缓存键。按**像素字节**算，
/// 因此同一张图无论以 dataUrl 还是落盘文件的形态出现，键都一致。
inline QString keyForBytes(const QByteArray& bytes)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex().left(16));
}

/// 图片的人可读标签：有文件名用文件名（带引号），否则 "sha256:<8 位>"。
inline QString imageLabel(const QString& name, const QString& key)
{
    const QString n = name.trimmed();
    if (!n.isEmpty())
        return QStringLiteral("\"%1\"").arg(n);
    return QStringLiteral("sha256:%1").arg(key.left(8));
}

/// 读图成功时替换图片的文本块。
inline QString readingAsText(const QString& label, const QString& model, const QString& text)
{
    return QStringLiteral(
        "[Image %1. You cannot see images, so %2 read it for you:]\n%3\n[End of image %1]")
        .arg(label,
             model.trimmed().isEmpty() ? QStringLiteral("another model") : model.trimmed(),
             text.trimmed());
}

/// 读图失败/超时（或还没读到时）替换图片的文本块。
inline QString unreadableText(const QString& label)
{
    return QStringLiteral(
        "[Image %1: you cannot see images and it could not be read right now. Ask the user "
        "what it shows if it matters.]").arg(label);
}

/// 从已配置的模型目录里挑一个能读图的模型来当"眼睛"。
///
/// 条目形如 {name, model, url, key, type, vision?...}（AIConfigManager::models()）。
/// `vision` 缺省视为可读图（与 AIChatDialog::modelIsMultimodal 的旧配置兼容口径一致），
/// 显式 false 才排除。必须同时有 model 与 url 才能真的发请求。返回空对象 = 没有可用的
/// 视觉模型。
inline QJsonObject pickVisionModel(const QJsonArray& models, const QString& preferred = QString())
{
    QJsonObject first;
    for (const auto& v : models) {
        const QJsonObject mo = v.toObject();
        if (mo.value(QStringLiteral("vision")).isBool()
            && !mo.value(QStringLiteral("vision")).toBool())
            continue;   // 显式声明读不了图
        if (mo.value(QStringLiteral("model")).toString().trimmed().isEmpty())
            continue;
        if (mo.value(QStringLiteral("url")).toString().trimmed().isEmpty())
            continue;
        if (!preferred.isEmpty() && mo.value(QStringLiteral("name")).toString() == preferred)
            return mo;
        if (first.isEmpty())
            first = mo;
    }
    return first;
}

} // namespace MVOcr

namespace MVImageOcr {

/// 一张图的读图结果。
struct Reading {
    QString text;             // 视觉模型的转写（失败/未完成时为空）
    QString model;            // 产出它的模型（用于署名行）
    QString label;            // 附件名（有则用于署名行，否则回落到键摘要）
    bool failed = false;      // true = 已知读不了（不再反复重试）
};

/// 进程级读图缓存：键 = 图片字节摘要。网络调用在 AIChatDialog 里完成，结果写回这里。
/// 可持久化到 <userDataRoot>/ocr.json（由 AIChatDialog 用 setPath 指定），重启后同一张
/// 图不再重读。上限 500 条，超出丢最早的（对齐 DS Bot OCR_CACHE_MAX）。
///
/// 线程：attach 预热与 provider 完成回调在主线程；请求构建期（后台线程）只做只读查询。
/// 因此内部状态一律加锁。
class Cache
{
public:
    static constexpr int kMaxEntries = 500;

    static Cache& self()
    {
        static Cache c;
        return c;
    }

    /// 指定持久化文件；路径变化时重新加载。空串 = 只留内存（自检用）。
    void setPath(const QString& file)
    {
        QMutexLocker lk(&_mx);
        if (_path == file) return;
        _path = file;
        loadLocked();
    }

    bool contains(const QString& key) const
    {
        QMutexLocker lk(&_mx);
        return _map.contains(key);
    }

    Reading get(const QString& key, bool* found = nullptr) const
    {
        QMutexLocker lk(&_mx);
        const auto it = _map.constFind(key);
        const bool has = (it != _map.constEnd());
        if (found) *found = has;
        return has ? it.value() : Reading{};
    }

    /// 占位：标记某张图已入队/在读取（避免同一张图重复入队）。结果回来再覆盖。
    void markPending(const QString& key, const QString& label)
    {
        Reading r;
        r.label = label;
        put(key, r);
    }

    void store(const QString& key, const QString& text, const QString& model, const QString& label)
    {
        Reading r;
        r.text = text;
        r.model = model;
        r.label = label;
        r.failed = false;
        put(key, r);
    }

    void fail(const QString& key, const QString& label)
    {
        Reading r;
        r.label = label;
        r.failed = true;
        put(key, r);
    }

    int count() const
    {
        QMutexLocker lk(&_mx);
        return _map.size();
    }

    void clear()
    {
        QMutexLocker lk(&_mx);
        _map.clear();
        _order.clear();
    }

private:
    Cache() = default;

    void put(const QString& key, const Reading& r)
    {
        if (key.isEmpty()) return;
        QMutexLocker lk(&_mx);
        if (!_map.contains(key))
            _order.append(key);
        _map.insert(key, r);
        while (_order.size() > kMaxEntries)
            _map.remove(_order.takeFirst());
        saveLocked();
    }

    void loadLocked()
    {
        _map.clear();
        _order.clear();
        if (_path.isEmpty()) return;
        QFile f(_path);
        if (!f.open(QIODevice::ReadOnly)) return;
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        const QJsonArray items = root.value(QStringLiteral("items")).toArray();
        for (const auto& v : items) {
            const QJsonObject o = v.toObject();
            const QString key = o.value(QStringLiteral("key")).toString();
            if (key.isEmpty()) continue;
            Reading r;
            r.text = o.value(QStringLiteral("text")).toString();
            r.model = o.value(QStringLiteral("model")).toString();
            r.label = o.value(QStringLiteral("label")).toString();
            r.failed = o.value(QStringLiteral("failed")).toBool(false);
            if (!_map.contains(key)) _order.append(key);
            _map.insert(key, r);
        }
        while (_order.size() > kMaxEntries)
            _map.remove(_order.takeFirst());
    }

    void saveLocked() const
    {
        if (_path.isEmpty()) return;
        QJsonArray items;
        for (const QString& key : _order) {
            const auto it = _map.constFind(key);
            if (it == _map.constEnd()) continue;
            QJsonObject o;
            o[QStringLiteral("key")] = key;
            o[QStringLiteral("text")] = it.value().text;
            o[QStringLiteral("model")] = it.value().model;
            o[QStringLiteral("label")] = it.value().label;
            if (it.value().failed) o[QStringLiteral("failed")] = true;
            items.append(o);
        }
        QJsonObject root;
        root[QStringLiteral("items")] = items;
        QFile f(_path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
        f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }

    mutable QMutex _mx;
    QString _path;
    QHash<QString, Reading> _map;
    QList<QString> _order;
};

} // namespace MVImageOcr

#endif // OCRRELAY_H
