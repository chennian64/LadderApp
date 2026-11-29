#ifndef CHATDB_H
#define CHATDB_H

#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include "MVAIChat_global.h"

/// 会话持久化（SQLite），对齐 ZCode 的 session / message 两级存储：
///   chat_session  一行一个会话（标题、时间、配置、压缩状态、用量等）
///   chat_message  一行一条消息（path + seq 主键，data 列存整条消息 JSON）
///
/// 会话身份沿用旧的聊天文件路径（chats/<project>/chat_*.json），历史 JSON 文件
/// 在首次读取/列目录时自动导入，之后的写入只落 DB，不再重写整份文件。
///
/// 连接按线程各开一份（QSqlDatabase 不是线程安全的），库文件开 WAL，
/// 多线程/多进程读写靠 busy_timeout 串行化。
class MVAICHAT_EXPORT ChatDb
{
public:
    static QString databasePath();

    /// 增量保存：按 (path, seq) 只写新增/被改写的尾部消息；前缀改写（rewind/
    /// 压缩/分支）时整表重写。prefixVersion 由 ChatHistory 提供。
    static bool saveSession(const QString& path, const QJsonObject& chat, qint64 prefixVersion);

    /// 读取完整会话（含 messages）。DB 无记录时尝试导入同路径的旧 JSON 文件。
    static bool loadSession(const QString& path, QJsonObject* chat, qint64* prefixVersion = nullptr);

    /// 只读元数据（不含 messages）：title/updated/config/project*/lastTurnError。
    static QJsonObject sessionMeta(const QString& path);

    /// 只读 core 列（会话里除 messages/config 等已拆列之外的那部分 JSON）。
    /// git checkpoint 元数据在这个字段里：删会话/孤儿清理要读它，但不必载入消息。
    static QJsonObject sessionCore(const QString& path);

    /// chatDir 下所有会话的 core 原文（只做字符串扫描，不解析）。
    static QStringList sessionCores(const QString& chatDir);

    /// 会话列表行（不含 messages），按 updated 倒序。
    static QJsonArray listSessions(const QString& chatDir);

    /// 用量统计行：config / token_usage 已解析成对象。
    static QJsonArray usageRows(const QString& chatDir);

    /// ── 用量台账（chat_usage 表）──
    /// 一次会话落盘只 upsert 一行。原先是 <root>/usage.json 整份读 → 改一条 →
    /// 整份重写，实测 965KB / 407 条，每轮对话都要付一次几十毫秒的解析+序列化。
    /// entry 的键名与旧 usage.json 条目一致（promptTokens / byModel / history ...），
    /// 读取端不必改解析口径。
    static bool upsertUsage(const QString& path, const QJsonObject& entry);

    /// 当前用户的台账全量：{"chats": {path: entry}}（形态同旧 usage.json）。
    /// 首次访问会把同目录的 usage.json 一次性导入（app_meta 打标，幂等）。
    static QJsonObject allUsage();

    /// 指定用户目录下的台账（读"别人"的等级用）。该目录没有 chats.db 时返回空
    /// 对象，调用方据此回落到同目录的 usage.json（老用户尚未迁移的情形）。
    static QJsonObject allUsageForRoot(const QString& userRoot);

    /// 全文检索命中的消息行（data 为未解析的消息 JSON）。
    static QJsonArray searchMessages(const QString& query, const QString& chatDir, int maxRows = 500);

    /// DB 有记录，或同路径旧 JSON 文件还在（尚未导入）。
    static bool sessionExists(const QString& path);
    static bool deleteSession(const QString& path);
    static bool deleteSessionsUnder(const QString& chatDir);
    static bool renameSession(const QString& oldPath, const QString& newPath);
    /// 批量改工程显示名（会话列表的工程分组标题）。projectUri 非空时只认 URI；
    /// 否则只命中"没有远程身份"的本地会话（与删除/分组同一套规则）。
    static bool updateProjectName(const QString& chatDir, const QString& projectDir,
                                  const QString& projectUri, const QString& name);
    static bool updateTitle(const QString& path, const QString& title, bool aiTitled = false);
    static QJsonObject readConfig(const QString& path);

    /// 直接写入一个完整会话对象（分支对话 / zip 导入 / 旧文件迁移）。
    static bool importSession(const QString& path, const QJsonObject& chat);

    /// 把 chatDir 下尚未入库的 chat_*.json 全量导入（幂等，每进程每目录一次）。
    static int importLegacyChats(const QString& chatDir);

private:
    ChatDb() = delete;
};

#endif // CHATDB_H
