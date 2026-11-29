#ifndef CHATHISTORY_H
#define CHATHISTORY_H

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QDateTime>
#include <atomic>
#include "MVAIChat_global.h"
#include "CompactionPoint.h"

/// 不可变版本化的消息历史
/// 每次修改递增 _version，用于检测前端是否需要全量刷新
class MVAICHAT_EXPORT ChatHistory : public QObject
{
    Q_OBJECT
public:
    explicit ChatHistory(QObject *parent = nullptr) : QObject(parent) {}

    // ── 基本访问 ──
    const QJsonArray& messages() const { return _messages; }
    int size() const { return _messages.size(); }
    bool isEmpty() const { return _messages.isEmpty(); }
    QJsonObject at(int i) const { return _messages[i].toObject(); }
    QJsonObject first() const { return _messages.first().toObject(); }
    QJsonObject last() const { return _messages.last().toObject(); }
    int version() const { return _version; }
    /// 持久化用的"前缀修订号"：任何可能改写 [0, size-1) 的操作递增，
    /// 纯尾部追加 / 改写最后一条不递增。ChatDb 据此判断能否只写消息尾部。
    /// 加载会话后由 seedPrefixVersion() 对齐 DB 里存的值，保证跨进程一致。
    qint64 prefixVersion() const { return _prefixVersion; }
    void seedPrefixVersion(qint64 v) { _prefixVersion = v; }
    /// 修订号指针：交给 AIChatRender::setMessagesRevision 后，前端可先取修订号、
    /// 仅在变化时才全量拉取 getMessages（避免每个信号都跨进程传输整个历史）。
    /// 指针生命周期 = 本对象（由 ChatManager 持有，与会话同生命周期）。
    const int* versionPtr() const { return &_version; }

    /// 自上次 ackTailOnlyGrowth() 以来，前缀 [0, size-1) 是否保证未被改写。
    ///
    /// Semantics: "the prefix except the last entry is untouched". The frontend pulls
    /// incrementally with from = size-1 (one entry BACK from the previously synced
    /// count, not AT it), so both a pure append and a rewrite of the last entry are
    /// covered by a single getMessagesFrom(from) call.
    ///
    /// Kept true by: append/appendAll (tail grows), replaceLast / replaceAt(last)
    /// (only the last entry changes).
    /// Cleared by everything that can touch the prefix: removeAt/truncateTo/insertAt/
    /// replaceAt(non-last)/removeLast/setMessages/clear. The frontend then falls back to
    /// the full getMessagesCompressed path and calls ackTailOnlyGrowth() afterwards.
    ///
    /// ⚠️ The frontend MUST use from = count-1 for this contract to hold. A minimal
    /// from = syncedCount pull would silently miss last-entry rewrites; that pairing is
    /// exactly why these two sides have to ship together.
    bool isTailOnlyGrowth() const { return _tailOnlyGrowth; }
    void ackTailOnlyGrowth() { _tailOnlyGrowth = true; }
    /// 指针交给 AIChatRender::setTailOnlyGrowthSource，风格与 versionPtr() 一致
    /// （指针生命周期 = 本对象，由 ChatManager 持有，与会话同生命周期）
    const bool* tailOnlyGrowthPtr() const { return &_tailOnlyGrowth; }

    // ── 消息 id ──
    //
    // 每条消息带一个稳定 id（ZCode messageID 同义）。前端回退/引用消息时传 id 而不是
    // 数组下标 —— 下标在压缩重建、删消息、多会话切换后都会错位，id 不会。
    // 只在写入历史的入口（append/appendAll/insertAt/setMessages）补，读路径零成本；
    // 替换（replaceLast/replaceAt）沿用被替换消息的 id，否则流式 delta 每帧换一个 id。
    static QString newMessageId() {
        static std::atomic<qint64> counter{0};
        return QStringLiteral("msg_%1_%2")
            .arg(QDateTime::currentMSecsSinceEpoch())
            .arg(++counter);
    }

    /// 补齐 id（已有则原样保留）
    static QJsonObject withId(QJsonObject msg) {
        if (msg.contains(QStringLiteral("id")))
            return msg;
        msg[QStringLiteral("id")] = newMessageId();
        return msg;
    }

    /// 替换时沿用旧消息的 id
    static QJsonObject inheritId(const QJsonObject& msg, const QJsonObject& old) {
        if (msg.contains(QStringLiteral("id")))
            return msg;
        const QString id = old.value(QStringLiteral("id")).toString();
        if (id.isEmpty())
            return withId(msg);
        QJsonObject m = msg;
        m[QStringLiteral("id")] = id;
        return m;
    }

    // ── 修改操作（每次修改递增 _version 并发出 historyChanged） ──

    /// 追加一条消息，返回插入后的索引
    int append(const QJsonObject& msg) {
        _messages.append(withId(msg));
        _version++;
        Q_EMIT historyChanged();
        return _messages.size() - 1;
    }

    /// 批量追加
    void appendAll(const QJsonArray& msgs) {
        for (const auto& m : msgs) _messages.append(withId(m.toObject()));
        _version++;
        Q_EMIT historyChanged();
    }

    /// 移除最后一条
    void removeLast() {
        if (!_messages.isEmpty()) {
            _messages.removeLast();
            _version++;
            _prefixVersion++;
            _tailOnlyGrowth = false;
            Q_EMIT historyChanged();
        }
    }

    /// 移除指定索引的消息
    void removeAt(int idx) {
        if (idx >= 0 && idx < _messages.size()) {
            _messages.removeAt(idx);
            _version++;
            _prefixVersion++;
            _tailOnlyGrowth = false;
            Q_EMIT historyChanged();
        }
    }

    /// 截断到指定索引（保留 [0, idx)）
    void truncateTo(int idx) {
        if (idx < 0) idx = 0;
        if (idx < _messages.size()) {
            while (_messages.size() > idx) _messages.removeLast();
            _version++;
            _prefixVersion++;
            _tailOnlyGrowth = false;
            Q_EMIT historyChanged();
        }
    }

    /// 替换指定索引的消息
    void replaceAt(int idx, const QJsonObject& msg) {
        if (idx >= 0 && idx < _messages.size()) {
            _messages.replace(idx, inheritId(msg, _messages[idx].toObject()));
            _version++;
            if (idx != _messages.size() - 1) _prefixVersion++;
            // Rewriting the LAST entry leaves the prefix [0, size-1) intact, so the
            // incremental pull (which starts at size-1) still covers it -- see replaceLast.
            if (idx != _messages.size() - 1) _tailOnlyGrowth = false;
            Q_EMIT historyChanged();
        }
    }

    /// 在指定索引处插入一条消息
    void insertAt(int idx, const QJsonObject& msg) {
        if (idx >= 0 && idx <= _messages.size()) {
            _messages.insert(idx, withId(msg));
            _version++;
            _prefixVersion++;
            _tailOnlyGrowth = false;
            Q_EMIT historyChanged();
        }
    }

    /// 替换最后一条消息（用于追加 timing 等）
    /// Deliberately does NOT clear _tailOnlyGrowth: the prefix [0, size-1) is untouched,
    /// and the frontend's incremental pull now starts one entry earlier (size-1), so a
    /// rewritten last entry is still picked up.
    ///
    /// This is the hottest write during streaming (every content/thinking delta rewrites
    /// the last assistant message). Clearing the flag here made the frontend fall back to
    /// a full getMessagesCompressed round-trip on every push: GUI-thread
    /// QJsonDocument::toJson(whole history) + qCompress + toBase64 = 700 ms of pure CPU
    /// per call (measured 2026-09-27), which starved QtWebEngine's frame scheduling
    /// (frameGap 1.5-2 s, pointer interaction 0.4-0.7 s, guiStall drift 1.3-2.4 s).
    void replaceLast(const QJsonObject& msg) {
        if (!_messages.isEmpty()) {
            _messages.replace(_messages.size() - 1, inheritId(msg, _messages.last().toObject()));
            _version++;
            Q_EMIT historyChanged();
        }
    }

    /// 直接设置整个消息列表（用于加载会话 / 分支等），缺 id 的补上
    void setMessages(const QJsonArray& msgs) {
        _messages = QJsonArray();
        for (const auto& m : msgs) _messages.append(withId(m.toObject()));
        _version++;
        _prefixVersion++;
        _tailOnlyGrowth = false;
        Q_EMIT historyChanged();
    }

    /// 清空所有消息
    void clear() {
        if (!_messages.isEmpty()) {
            _messages = QJsonArray();
            _version++;
            _prefixVersion++;
            _tailOnlyGrowth = false;
            Q_EMIT historyChanged();
        }
    }

    // ── 摘要对检测 ──

    /// 查找末尾的摘要对，返回摘要对的起始索引（末尾第一对 user+assistant 包含摘要标记）
    /// 若未找到返回 -1
    int findSummaryPairEnd() const {
        if (_messages.size() < 2) return -1;
        int end = _messages.size();
        auto lastU = _messages[end - 2].toObject();
        auto lastA = _messages[end - 1].toObject();
        if (lastU["role"].toString() == QStringLiteral("user") &&
            lastA["role"].toString() == QStringLiteral("assistant") &&
            CompactionMarker::contains(lastU["content"].toString())) {
            return end - 2;  // 返回摘要 user 消息的索引
        }
        return -1;
    }

    /// 跳过末尾摘要对后的有效消息数量
    int effectiveSize() const {
        int idx = findSummaryPairEnd();
        return idx >= 0 ? idx : _messages.size();
    }

    // ── 便捷消息构建 ──
    static QJsonObject makeUserMsg(const QString& content) {
        return QJsonObject{
            {"role", QStringLiteral("user")},
            {"content", content},
            {"timestamp", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")}
        };
    }

    static QJsonObject makeAssistantMsg(const QString& content) {
        return QJsonObject{
            {"role", QStringLiteral("assistant")},
            {"content", content},
            {"timestamp", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")}
        };
    }

    static QJsonObject makeAssistantMsgWithThink(const QString& content, const QString& thinking) {
        QJsonObject obj{
            {"role", QStringLiteral("assistant")},
            {"content", content},
            {"timestamp", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")}
        };
        if (!thinking.isEmpty()) obj["reasoning_content"] = thinking;
        return obj;
    }

Q_SIGNALS:
    void historyChanged();

private:
    QJsonArray _messages;
    int _version{0};
    qint64 _prefixVersion{0};
    /// 见 isTailOnlyGrowth()：仅在尾部追加（append/appendAll）时保持 true，
    /// 任何改写型修改置 false，前端全量拉取完成后经 ackTailOnlyGrowth() 复位
    bool _tailOnlyGrowth{true};
};

#endif // CHATHISTORY_H
