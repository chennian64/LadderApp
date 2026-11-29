#include "ChatDb.h"
#include "AIChatHelper.h"
#include "Config.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMutex>
#include <QMutexLocker>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QThread>
#include <QVariant>
#include <atomic>

namespace {

std::atomic<int> s_connSeq{0};

const char* kCreateSession =
    "CREATE TABLE IF NOT EXISTS chat_session ("
    " path TEXT PRIMARY KEY,"
    " id TEXT NOT NULL DEFAULT '',"
    " project_dir TEXT NOT NULL DEFAULT '',"
    " project_uri TEXT NOT NULL DEFAULT '',"
    " project_name TEXT NOT NULL DEFAULT '',"
    " title TEXT NOT NULL DEFAULT '',"
    " updated TEXT NOT NULL DEFAULT '',"
    " first_message_time TEXT NOT NULL DEFAULT '',"
    " last_message_time TEXT NOT NULL DEFAULT '',"
    " config TEXT NOT NULL DEFAULT '{}',"
    " core TEXT NOT NULL DEFAULT '{}',"
    " last_turn_error INTEGER NOT NULL DEFAULT 0,"
    " msg_count INTEGER NOT NULL DEFAULT 0,"
    " prefix_version INTEGER NOT NULL DEFAULT 0,"
    " time_created INTEGER NOT NULL DEFAULT 0,"
    " time_updated INTEGER NOT NULL DEFAULT 0"
    ")";

const char* kCreateMessage =
    "CREATE TABLE IF NOT EXISTS chat_message ("
    " path TEXT NOT NULL,"
    " seq INTEGER NOT NULL,"
    " data TEXT NOT NULL,"
    " PRIMARY KEY (path, seq)"
    ")";

const char* kCreateUpdatedIndex =
    "CREATE INDEX IF NOT EXISTS idx_chat_session_updated ON chat_session(updated)";

/// 库级元信息（键值）。当前只放"某个 chats 目录的遗留会话已完整导入"这类一次性
/// 标记：以前这个状态只存在进程内的静态集合里，于是**每次启动**都要重新做一遍
/// 整树遍历才能确认"没有东西要导"。
const char* kCreateMeta =
    "CREATE TABLE IF NOT EXISTS app_meta ("
    " key TEXT PRIMARY KEY,"
    " value TEXT NOT NULL DEFAULT ''"
    ")";

/// 用量台账（原先是 <root>/usage.json 一份 JSON）。
/// 那份文件的写法是"读整份 → 解析 → 改一条 → 整份序列化 → 原子重写"，
/// 实测 chennian 965KB / 407 条、admin 268KB，每轮对话落盘都要付一次几十毫秒的
/// 解析+序列化，而且条目只增不减。改成一行一会话之后，落盘只写被改的那一行。
/// by_model / history / model_names 仍是 JSON 文本（读出来原样交给统计端）。
const char* kCreateUsage =
    "CREATE TABLE IF NOT EXISTS chat_usage ("
    " path TEXT PRIMARY KEY,"
    " prompt_tokens INTEGER NOT NULL DEFAULT 0,"
    " completion_tokens INTEGER NOT NULL DEFAULT 0,"
    " cache_hit_tokens INTEGER NOT NULL DEFAULT 0,"
    " cache_miss_tokens INTEGER NOT NULL DEFAULT 0,"
    " request_count INTEGER NOT NULL DEFAULT 0,"
    " model TEXT NOT NULL DEFAULT '',"
    " project_dir TEXT NOT NULL DEFAULT '',"
    " bot_id TEXT NOT NULL DEFAULT '',"
    " bot_name TEXT NOT NULL DEFAULT '',"
    " title TEXT NOT NULL DEFAULT '',"
    " updated TEXT NOT NULL DEFAULT '',"
    " by_model TEXT NOT NULL DEFAULT '',"
    " history TEXT NOT NULL DEFAULT '',"
    " model_names TEXT NOT NULL DEFAULT ''"
    ")";

/// 旧库（project_* 列还不存在时建的）补列：CREATE TABLE IF NOT EXISTS 不会改结构。
void ensureSessionColumns(QSqlDatabase& db)
{
    QStringList missing;
    QSet<QString> have;
    QSqlQuery info(db);
    if (info.exec(QStringLiteral("PRAGMA table_info(chat_session)"))) {
        while (info.next())
            have.insert(info.value(1).toString());
    }
    const char* wanted[] = { "project_dir", "project_uri", "project_name" };
    for (const char* col : wanted) {
        const QString name = QString::fromLatin1(col);
        if (!have.contains(name))
            missing.append(name);
    }
    for (const QString& col : missing) {
        QSqlQuery q(db);
        if (!q.exec(QStringLiteral("ALTER TABLE chat_session ADD COLUMN %1 TEXT NOT NULL DEFAULT ''")
                        .arg(col)))
            qWarning() << "[ChatDb] 补列失败:" << col << q.lastError().text();
    }
}

/// 更早版本导入的会话行没有工程身份（当时还存在 folder.json）：一次性回填。
/// 用 user_version 做标记，避免每次开连接都扫一遍。
void backfillProjectIdentity(QSqlDatabase& db)
{
    static QMutex s_mutex;
    QMutexLocker locker(&s_mutex);   // 多线程同时开连接时只跑一次

    QSqlQuery ver(db);
    if (!ver.exec(QStringLiteral("PRAGMA user_version")) || !ver.next())
        return;
    if (ver.value(0).toInt() >= 1)
        return;

    QStringList paths;
    QSqlQuery q(db);
    if (q.exec(QStringLiteral("SELECT path FROM chat_session "
                              "WHERE project_dir='' AND project_uri=''"))) {
        while (q.next())
            paths.append(q.value(0).toString());
    }
    q.finish();

    if (!paths.isEmpty()) {
        QSqlQuery up(db);
        up.prepare(QStringLiteral(
            "UPDATE chat_session SET project_dir=COALESCE(?,''),"
            "project_uri=COALESCE(?,''),project_name=COALESCE(?,'') WHERE path=?"));
        for (const QString& path : paths) {
            QFile ff(QFileInfo(path).absolutePath() + QStringLiteral("/folder.json"));
            if (!ff.open(QIODevice::ReadOnly))
                continue;
            const QJsonObject meta = QJsonDocument::fromJson(ff.readAll()).object();
            ff.close();
            const QString projDir = meta.value(QStringLiteral("projectDir")).toString();
            const QString projUri = meta.value(QStringLiteral("projectUri")).toString();
            if (projDir.isEmpty() && projUri.isEmpty())
                continue;
            up.bindValue(0, projDir);
            up.bindValue(1, projUri);
            up.bindValue(2, meta.value(QStringLiteral("projectName")).toString());
            up.bindValue(3, path);
            up.exec();
        }
    }
    QSqlQuery mark(db);
    mark.exec(QStringLiteral("PRAGMA user_version=1"));
}

QSqlDatabase conn()
{
    // 进程收尾阶段：列表重建/保存池的后台线程可能还在跑，而 QApplication 已经析构。
    // QSqlDatabase 此时建连接必然失败（Qt 自己也会打一条告警），直接放弃。
    if (!QCoreApplication::instance()) {
        qWarning() << "[ChatDb] 无 QCoreApplication（进程收尾），跳过数据库访问:"
                   << QThread::currentThread();
        return QSqlDatabase();
    }

    thread_local QString connName;
    if (connName.isEmpty())
        connName = QStringLiteral("mv_chatdb_%1").arg(s_connSeq.fetch_add(1));
    if (QSqlDatabase::contains(connName))
        return QSqlDatabase::database(connName);

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
    db.setDatabaseName(ChatDb::databasePath());
    db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
    if (!db.open()) {
        qWarning() << "[ChatDb] 打开会话数据库失败:" << ChatDb::databasePath()
                   << db.lastError().text();
        return db;
    }
    QSqlQuery q(db);
    q.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    q.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    q.exec(QStringLiteral("PRAGMA busy_timeout=5000"));
    q.exec(QString::fromLatin1(kCreateSession));
    ensureSessionColumns(db);
    backfillProjectIdentity(db);
    q.exec(QString::fromLatin1(kCreateMessage));
    q.exec(QString::fromLatin1(kCreateUpdatedIndex));
    q.exec(QString::fromLatin1(kCreateMeta));
    q.exec(QString::fromLatin1(kCreateUsage));
    return db;
}

bool beginWrite(QSqlDatabase& db)
{
    QSqlQuery q(db);
    return q.exec(QStringLiteral("BEGIN IMMEDIATE"));
}

bool endWrite(QSqlDatabase& db, bool ok)
{
    if (!ok)
        return false;
    QSqlQuery q(db);
    return q.exec(QStringLiteral("COMMIT"));
}

void rollback(QSqlDatabase& db)
{
    QSqlQuery q(db);
    q.exec(QStringLiteral("ROLLBACK"));
}

QString prefixOf(const QString& dir)
{
    QString clean = QDir::cleanPath(dir);
    if (clean.isEmpty())
        return clean;
    if (!clean.endsWith(QLatin1Char('/')))
        clean += QLatin1Char('/');
    return clean;
}

/// `substr(path,1,N)=prefix` 的等价范围写法。
/// substr() 是表达式，SQLite 用不了 path 上的主键索引 —— 实测查询计划是
/// `SCAN chat_session`，217 行的小表看不出差别，但库里 core 列合计 83MB、
/// 文件 573MB，每次列表刷新都要把整棵 B 树走一遍。换成范围比较后计划变成
/// `SEARCH chat_session USING INDEX sqlite_autoindex_chat_session_1 (path>? AND path<?)`。
/// 上界取 U+FFFF（非字符，真实路径里不会出现），保证包住所有以 prefix 开头的串。
QString prefixUpperBound(const QString& prefix)
{
    return prefix + QChar(0xFFFF);
}

/// 遗留会话是否已在本库完整导入过（见 importLegacyChats 的短路）。
bool legacyImportMarked(QSqlDatabase& db, const QString& dir)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT value FROM app_meta WHERE key=?"));
    q.bindValue(0, QStringLiteral("legacy_import:") + dir);
    if (!q.exec() || !q.next())
        return false;
    return q.value(0).toString() == QStringLiteral("1");
}

void markLegacyImport(QSqlDatabase& db, const QString& dir)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO app_meta(key,value) VALUES(?,?)"));
    q.bindValue(0, QStringLiteral("legacy_import:") + dir);
    q.bindValue(1, QStringLiteral("1"));
    if (!q.exec())
        qWarning() << "[ChatDb] 写遗留导入标记失败:" << q.lastError().text();
}

QString jsonLikeEscape(const QString& text)
{
    QString out;
    out.reserve(text.size() + 16);
    for (const QChar ch : text) {
        switch (ch.unicode()) {
        case u'\\': out += QLatin1String("\\\\"); break;
        case u'"':  out += QLatin1String("\\\""); break;
        case u'\n': out += QLatin1String("\\n"); break;
        case u'\r': out += QLatin1String("\\r"); break;
        case u'\t': out += QLatin1String("\\t"); break;
        default:    out += ch; break;
        }
    }
    return out;
}

QString likeEscape(const QString& text)
{
    QString out;
    out.reserve(text.size() + 8);
    for (const QChar ch : text) {
        if (ch == QLatin1Char('\\') || ch == QLatin1Char('%') || ch == QLatin1Char('_'))
            out += QLatin1Char('\\');
        out += ch;
    }
    return out;
}

/// 旧聊天文件的工程身份在 folder.json 里（config 里可能没有），导入时合并进
/// config，之后列表/删除/统计都直接读 DB 列，不再回读目录。
void mergeFolderJson(const QString& chatPath, QJsonObject& chat)
{
    QFile ff(QFileInfo(chatPath).absolutePath() + QStringLiteral("/folder.json"));
    if (!ff.open(QIODevice::ReadOnly))
        return;
    const QJsonObject meta = QJsonDocument::fromJson(ff.readAll()).object();
    ff.close();
    const QString projDir = meta.value(QStringLiteral("projectDir")).toString();
    const QString projUri = meta.value(QStringLiteral("projectUri")).toString();
    if (projDir.isEmpty() && projUri.isEmpty())
        return;
    QJsonObject cfg = chat.value(QStringLiteral("config")).toObject();
    cfg[QStringLiteral("projectDir")] = projDir;
    cfg[QStringLiteral("projectUri")] = projUri;
    const QString projName = meta.value(QStringLiteral("projectName")).toString();
    if (!projName.isEmpty())
        cfg[QStringLiteral("projectName")] = projName;
    chat[QStringLiteral("config")] = cfg;
}

void ensureTitle(const QString& chatPath, QJsonObject& chat)
{
    if (!chat.value(QStringLiteral("title")).toString().isEmpty())
        return;
    const QJsonArray messages = chat.value(QStringLiteral("messages")).toArray();
    if (messages.isEmpty())
        return;
    chat[QStringLiteral("title")] =
        AIChatHelper::generateChatTitle(messages, QFileInfo(chatPath).baseName());
}

bool writeSession(const QString& rawPath, const QJsonObject& chatIn,
                  qint64 prefixVersion, bool forceFull);

/// DB 没有这条记录：把同路径的旧 JSON 文件导入一次。
bool importLegacyFile(const QString& rawPath)
{
    if (rawPath.isEmpty() || !QFile::exists(rawPath))
        return false;
    QFile f(rawPath);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject())
        return false;
    QJsonObject obj = doc.object();
    mergeFolderJson(rawPath, obj);
    ensureTitle(rawPath, obj);
    return writeSession(rawPath, obj, 0, true);
}

bool writeSession(const QString& rawPath, const QJsonObject& chatIn,
                  qint64 prefixVersion, bool forceFull)
{
    QSqlDatabase db = conn();
    if (!db.isOpen() || rawPath.isEmpty())
        return false;

    const QString path = QDir::cleanPath(rawPath);
    QJsonObject chat = chatIn;
    const QJsonArray messages = chat.value(QStringLiteral("messages")).toArray();
    const QJsonObject cfg = chat.value(QStringLiteral("config")).toObject();

    const QString id = chat.value(QStringLiteral("id")).toString().isEmpty()
        ? QFileInfo(path).baseName() : chat.value(QStringLiteral("id")).toString();
    const QString title = chat.value(QStringLiteral("title")).toString();
    const QString updated = chat.value(QStringLiteral("updated")).toString();
    const QString firstTime = chat.value(QStringLiteral("first_message_time")).toString();
    const QString lastTime = chat.value(QStringLiteral("last_message_time")).toString();
    const int lastTurnError = chat.value(QStringLiteral("lastTurnError")).toBool() ? 1 : 0;

    QJsonObject core = chat;
    const char* coreStripped[] = {
        "messages", "id", "title", "updated", "first_message_time",
        "last_message_time", "config", "lastTurnError"
    };
    for (const char* key : coreStripped)
        core.remove(QString::fromLatin1(key));

    const QByteArray cfgJson = QJsonDocument(cfg).toJson(QJsonDocument::Compact);
    const QByteArray coreJson = QJsonDocument(core).toJson(QJsonDocument::Compact);
    const qint64 now = QDateTime::currentMSecsSinceEpoch();

    if (!beginWrite(db))
        return false;

    qint64 prevPv = 0;
    qint64 prevCount = 0;
    {
        QSqlQuery r(db);
        r.prepare(QStringLiteral("SELECT prefix_version, msg_count FROM chat_session WHERE path=?"));
        r.bindValue(0, path);
        if (r.exec() && r.next()) {
            prevPv = r.value(0).toLongLong();
            prevCount = r.value(1).toLongLong();
        }
    }

    {
        QSqlQuery w(db);
        w.prepare(QStringLiteral(
            "INSERT INTO chat_session (path,id,project_dir,project_uri,project_name,title,updated,"
            "first_message_time,last_message_time,config,core,last_turn_error,msg_count,"
            "prefix_version,time_created,time_updated) "
            // 旧 chat_*.json 常缺 first_message_time 等键：QJsonValue::toString() 得到
            // null QString，Qt 会按 SQL NULL 绑定，撞上 NOT NULL 约束整条写失败。
            // COALESCE 统一落成空串（默认值同列定义）。
            "VALUES (?,?,COALESCE(?,''),COALESCE(?,''),COALESCE(?,''),COALESCE(?,''),"
            "COALESCE(?,''),COALESCE(?,''),COALESCE(?,''),COALESCE(?,''),COALESCE(?,''),"
            "?,?,?,?,?) "
            "ON CONFLICT(path) DO UPDATE SET id=excluded.id,project_dir=excluded.project_dir,"
            "project_uri=excluded.project_uri,project_name=excluded.project_name,title=excluded.title,"
            "updated=excluded.updated,first_message_time=excluded.first_message_time,"
            "last_message_time=excluded.last_message_time,config=excluded.config,core=excluded.core,"
            "last_turn_error=excluded.last_turn_error,msg_count=excluded.msg_count,"
            "prefix_version=excluded.prefix_version,time_updated=excluded.time_updated"));
        int i = 0;
        w.bindValue(i++, path);
        w.bindValue(i++, id);
        w.bindValue(i++, cfg.value(QStringLiteral("projectDir")).toString());
        w.bindValue(i++, cfg.value(QStringLiteral("projectUri")).toString());
        w.bindValue(i++, cfg.value(QStringLiteral("projectName")).toString());
        w.bindValue(i++, title);
        w.bindValue(i++, updated);
        w.bindValue(i++, firstTime);
        w.bindValue(i++, lastTime);
        w.bindValue(i++, QString::fromUtf8(cfgJson));
        w.bindValue(i++, QString::fromUtf8(coreJson));
        w.bindValue(i++, lastTurnError);
        w.bindValue(i++, messages.size());
        w.bindValue(i++, prefixVersion);
        w.bindValue(i++, now);
        w.bindValue(i++, now);
        if (!w.exec()) {
            qWarning() << "[ChatDb] 写会话失败:" << path << w.lastError().text();
            rollback(db);
            return false;
        }
    }

    // 消息增量：prefixVersion 不变说明 [0, n-2] 未被改写（ChatHistory 的
    // tail-only-growth 契约），只需重写"上次的最后一条"及之后的新尾部。
    const int n = messages.size();
    const bool tailOnly = !forceFull && prevPv == prefixVersion && n >= prevCount;
    const qint64 from = tailOnly ? qMax<qint64>(0, prevCount - 1) : 0;
    {
        QSqlQuery del(db);
        if (tailOnly) {
            del.prepare(QStringLiteral("DELETE FROM chat_message WHERE path=? AND seq>=?"));
            del.bindValue(0, path);
            del.bindValue(1, from);
        } else {
            del.prepare(QStringLiteral("DELETE FROM chat_message WHERE path=?"));
            del.bindValue(0, path);
        }
        if (!del.exec()) {
            rollback(db);
            return false;
        }
    }
    if (from < n) {
        QSqlQuery ins(db);
        ins.prepare(QStringLiteral("INSERT INTO chat_message(path,seq,data) VALUES(?,?,?)"));
        for (qint64 i = from; i < n; ++i) {
            ins.bindValue(0, path);
            ins.bindValue(1, i);
            ins.bindValue(2, QString::fromUtf8(
                QJsonDocument(messages.at(int(i)).toObject()).toJson(QJsonDocument::Compact)));
            if (!ins.exec()) {
                qWarning() << "[ChatDb] 写消息失败:" << path << i << ins.lastError().text();
                rollback(db);
                return false;
            }
        }
    }

    if (!endWrite(db, true)) {
        rollback(db);
        return false;
    }
    return true;
}

QJsonObject rowToMeta(const QSqlQuery& q)
{
    QJsonObject obj;
    obj[QStringLiteral("path")] = q.value(0).toString();
    obj[QStringLiteral("id")] = q.value(1).toString();
    obj[QStringLiteral("title")] = q.value(2).toString();
    obj[QStringLiteral("updated")] = q.value(3).toString();
    obj[QStringLiteral("first_message_time")] = q.value(4).toString();
    obj[QStringLiteral("last_message_time")] = q.value(5).toString();
    obj[QStringLiteral("config")] =
        QJsonDocument::fromJson(q.value(6).toString().toUtf8()).object();
    obj[QStringLiteral("projectDir")] = q.value(7).toString();
    obj[QStringLiteral("projectUri")] = q.value(8).toString();
    obj[QStringLiteral("projectName")] = q.value(9).toString();
    obj[QStringLiteral("lastTurnError")] = q.value(10).toInt() != 0;
    obj[QStringLiteral("msgCount")] = q.value(11).toInt();
    return obj;
}

const char* kMetaSelect =
    "SELECT path,id,title,updated,first_message_time,last_message_time,config,"
    "project_dir,project_uri,project_name,last_turn_error,msg_count FROM chat_session";

// ── 用量台账（chat_usage）─────────────────────────────────────────────────
// 写：一次会话落盘 = 一行 upsert（原来是整份 JSON 读改写）。
// 读：键名保持原 usage.json 的 camelCase，读取端不必改解析代码。

const char* kUpsertUsage =
    "INSERT INTO chat_usage(path,prompt_tokens,completion_tokens,cache_hit_tokens,"
    "cache_miss_tokens,request_count,model,project_dir,bot_id,bot_name,title,updated,"
    "by_model,history,model_names) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?)"
    " ON CONFLICT(path) DO UPDATE SET"
    " prompt_tokens=excluded.prompt_tokens,"
    " completion_tokens=excluded.completion_tokens,"
    " cache_hit_tokens=excluded.cache_hit_tokens,"
    " cache_miss_tokens=excluded.cache_miss_tokens,"
    " request_count=excluded.request_count,"
    " model=excluded.model,"
    " project_dir=excluded.project_dir,"
    " bot_id=excluded.bot_id,"
    " bot_name=excluded.bot_name,"
    " title=excluded.title,"
    " updated=excluded.updated,"
    " by_model=excluded.by_model,"
    " history=excluded.history,"
    " model_names=excluded.model_names";

const char* kSelectUsage =
    "SELECT path,prompt_tokens,completion_tokens,cache_hit_tokens,cache_miss_tokens,"
    "request_count,model,project_dir,bot_id,bot_name,title,updated,"
    "by_model,history,model_names FROM chat_usage";

/// 把 by_model / history / model_names 这类"整块 JSON"压成文本列。
QString jsonColumn(const QJsonValue& v)
{
    if (v.isObject())
        return QString::fromUtf8(QJsonDocument(v.toObject()).toJson(QJsonDocument::Compact));
    if (v.isArray())
        return QString::fromUtf8(QJsonDocument(v.toArray()).toJson(QJsonDocument::Compact));
    return QStringLiteral("");
}

QJsonValue parseJsonColumn(const QString& text)
{
    if (text.isEmpty())
        return QJsonValue();
    const QJsonDocument doc = QJsonDocument::fromJson(text.toUtf8());
    if (doc.isObject())
        return doc.object();
    if (doc.isArray())
        return doc.array();
    return QJsonValue();
}

/// 文本列必须绑非 null 的 QString：QJsonValue::toString() 对缺失键返回 null，
/// Qt 的 SQLite 驱动会把 null QString 绑成 SQL NULL，撞上 chat_usage 的
/// NOT NULL 约束（2026-11-05 日志里每轮对话刷一次的 bot_id 失败）。
QString textColumn(const QJsonValue& v)
{
    const QString s = v.toString();
    return s.isNull() ? QStringLiteral("") : s;
}

void bindUsage(QSqlQuery& q, const QString& path, const QJsonObject& e)
{
    const auto num = [&e](const char* key) {
        return e.value(QLatin1String(key)).toVariant().toLongLong();
    };
    int i = 0;
    q.bindValue(i++, QDir::cleanPath(path));
    q.bindValue(i++, num("promptTokens"));
    q.bindValue(i++, num("completionTokens"));
    q.bindValue(i++, num("cacheHitTokens"));
    q.bindValue(i++, num("cacheMissTokens"));
    q.bindValue(i++, num("requestCount"));
    q.bindValue(i++, textColumn(e.value(QStringLiteral("model"))));
    q.bindValue(i++, textColumn(e.value(QStringLiteral("projectDir"))));
    q.bindValue(i++, textColumn(e.value(QStringLiteral("botId"))));
    q.bindValue(i++, textColumn(e.value(QStringLiteral("botName"))));
    q.bindValue(i++, textColumn(e.value(QStringLiteral("title"))));
    q.bindValue(i++, textColumn(e.value(QStringLiteral("updated"))));
    q.bindValue(i++, jsonColumn(e.value(QStringLiteral("byModel"))));
    q.bindValue(i++, jsonColumn(e.value(QStringLiteral("history"))));
    q.bindValue(i++, jsonColumn(e.value(QStringLiteral("modelNames"))));
}

/// 列顺序必须与 kSelectUsage 一致。
QJsonObject usageRowToEntry(const QSqlQuery& q)
{
    QJsonObject e;
    e[QStringLiteral("promptTokens")] = q.value(1).toLongLong();
    e[QStringLiteral("completionTokens")] = q.value(2).toLongLong();
    e[QStringLiteral("cacheHitTokens")] = q.value(3).toLongLong();
    e[QStringLiteral("cacheMissTokens")] = q.value(4).toLongLong();
    e[QStringLiteral("requestCount")] = q.value(5).toLongLong();
    // 空串不下发：与旧 JSON 的写法保持一致（省略等价于空）
    const struct { int col; const char* key; } kText[] = {
        { 6, "model" }, { 7, "projectDir" }, { 8, "botId" },
        { 9, "botName" }, { 10, "title" }, { 11, "updated" },
    };
    for (const auto& t : kText) {
        const QString v = q.value(t.col).toString();
        if (!v.isEmpty())
            e[QString::fromLatin1(t.key)] = v;
    }
    const struct { int col; const char* key; } kBlob[] = {
        { 12, "byModel" }, { 13, "history" }, { 14, "modelNames" },
    };
    for (const auto& b : kBlob) {
        const QJsonValue v = parseJsonColumn(q.value(b.col).toString());
        if (!v.isNull() && !v.isUndefined())
            e[QString::fromLatin1(b.key)] = v;
    }
    return e;
}

QJsonObject readUsageTable(QSqlDatabase& db)
{
    QJsonObject chats;
    QSqlQuery q(db);
    if (!q.exec(QString::fromLatin1(kSelectUsage)))
        return chats;
    while (q.next())
        chats.insert(q.value(0).toString(), usageRowToEntry(q));
    return chats;
}

void markUsageImported(QSqlDatabase& db, const QString& key)
{
    QSqlQuery q(db);
    q.prepare(QStringLiteral("INSERT OR REPLACE INTO app_meta(key,value) VALUES(?,?)"));
    q.bindValue(0, key);
    q.bindValue(1, QStringLiteral("1"));
    if (!q.exec())
        qWarning() << "[ChatDb] 写台账迁移标记失败:" << q.lastError().text();
}

/// 老版本的台账是 <root>/usage.json（读整份 → 改一条 → 整份重写）。
/// 升级后第一次访问该库时整份导入一次，app_meta 打标保证幂等。
/// 文件保留不删：迁移失败或读不到 DB 时，读取端仍能回落到它。
void ensureUsageImported(QSqlDatabase& db, const QString& root)
{
    if (root.isEmpty())
        return;
    // 迁移是"读 1MB JSON + 400 次 insert"的一次性动作。不加锁时保存池和统计线程
    // 会在首次访问时同时判定"未打标"并各跑一遍；加了之后只有一个线程真跑，
    // 另一个进来时标记已经写好，直接返回。
    static QMutex s_importMutex;
    QMutexLocker importLocker(&s_importMutex);

    const QString markKey = QStringLiteral("usage_import:v1");
    {
        QSqlQuery q(db);
        q.prepare(QStringLiteral("SELECT value FROM app_meta WHERE key=?"));
        q.bindValue(0, markKey);
        if (q.exec() && q.next())
            return;
    }

    const QString usagePath = root + QStringLiteral("/usage.json");
    QFile f(usagePath);
    if (!f.open(QIODevice::ReadOnly)) {
        // 没有旧文件可导：照样打标，免得每次启动都去 stat 一遍
        markUsageImported(db, markKey);
        return;
    }
    const QJsonObject chats = QJsonDocument::fromJson(f.readAll())
                                  .object().value(QStringLiteral("chats")).toObject();
    f.close();

    if (!chats.isEmpty()) {
        if (!beginWrite(db)) {
            // 库被别的进程占着：不打标，下次再试；旧文件还在，读取端有兜底
            return;
        }
        bool ok = true;
        QSqlQuery ins(db);
        ins.prepare(QString::fromLatin1(kUpsertUsage));
        for (auto it = chats.constBegin(); ok && it != chats.constEnd(); ++it) {
            const QJsonObject e = it.value().toObject();
            if (e.isEmpty())
                continue;
            bindUsage(ins, it.key(), e);
            ok = ins.exec();
        }
        if (!ok || !endWrite(db, true)) {
            rollback(db);
            qWarning() << "[ChatDb] 台账迁移失败，保留 usage.json 待下次重试:" << usagePath;
            return;
        }
        qInfo() << "[ChatDb] 用量台账已迁移到 SQLite:" << chats.size() << usagePath;
    }
    markUsageImported(db, markKey);
}

} // namespace

QString ChatDb::databasePath()
{
    static const QString path = [] {
        QString root = Configuration::userDataRoot();
        if (root.isEmpty())
            root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        return QDir::cleanPath(root) + QStringLiteral("/chats.db");
    }();
    return path;
}

bool ChatDb::upsertUsage(const QString& path, const QJsonObject& entry)
{
    if (path.isEmpty() || entry.isEmpty())
        return false;
    QSqlDatabase db = conn();
    if (!db.isOpen())
        return false;
    ensureUsageImported(db, QFileInfo(databasePath()).absolutePath());

    QSqlQuery q(db);
    q.prepare(QString::fromLatin1(kUpsertUsage));
    bindUsage(q, path, entry);
    if (!q.exec()) {
        qWarning() << "[ChatDb] 写用量台账失败:" << path << q.lastError().text();
        return false;
    }
    return true;
}

QJsonObject ChatDb::allUsage()
{
    QSqlDatabase db = conn();
    if (!db.isOpen())
        return {};
    ensureUsageImported(db, QFileInfo(databasePath()).absolutePath());
    QJsonObject root;
    root[QStringLiteral("chats")] = readUsageTable(db);
    return root;
}

QJsonObject ChatDb::allUsageForRoot(const QString& userRoot)
{
    const QString root = QDir::cleanPath(userRoot);
    if (root.isEmpty())
        return {};
    // 当前用户的库就是 conn() 连的那个，走同一条线程本地连接，不另开
    if (QFileInfo(databasePath()).absolutePath() == root)
        return allUsage();

    const QString dbPath = root + QStringLiteral("/chats.db");
    if (!QFileInfo::exists(dbPath))
        return {};   // 调用方据此回落到该用户的旧 usage.json

    // 读别人的台账：conn() 只连当前用户的库，这里单开一条临时连接。
    // QSqlDatabase 必须在 removeDatabase 之前析构，所以查询全放内层作用域。
    const QString connName = QStringLiteral("mv_usage_%1").arg(s_connSeq.fetch_add(1));
    QJsonObject rootObj;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connName);
        db.setDatabaseName(dbPath);
        db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
        if (db.open()) {
            QSqlQuery setup(db);
            setup.exec(QStringLiteral("PRAGMA busy_timeout=5000"));
            setup.exec(QString::fromLatin1(kCreateUsage));
            ensureUsageImported(db, root);
            rootObj[QStringLiteral("chats")] = readUsageTable(db);
            db.close();
        }
    }
    QSqlDatabase::removeDatabase(connName);
    return rootObj;
}

bool ChatDb::saveSession(const QString& path, const QJsonObject& chat, qint64 prefixVersion)
{
    return writeSession(path, chat, prefixVersion, false);
}

bool ChatDb::importSession(const QString& path, const QJsonObject& chat)
{
    QJsonObject obj = chat;
    mergeFolderJson(path, obj);
    ensureTitle(path, obj);
    return writeSession(path, obj, 0, true);
}

bool ChatDb::loadSession(const QString& rawPath, QJsonObject* chat, qint64* prefixVersion)
{
    if (rawPath.isEmpty()) return false;
    QSqlDatabase db = conn();
    if (!db.isOpen()) return false;

    const QString path = QDir::cleanPath(rawPath);
    QSqlQuery q(db);
    const QString sql = QStringLiteral(
        "SELECT id,title,updated,first_message_time,last_message_time,config,core,"
        "last_turn_error,prefix_version,project_dir,project_uri,project_name "
        "FROM chat_session WHERE path=?");
    q.prepare(sql);
    q.bindValue(0, path);
    if (!q.exec())
        return false;
    if (!q.next()) {
        if (!importLegacyFile(path))
            return false;
        q.prepare(sql);
        q.bindValue(0, path);
        if (!q.exec() || !q.next())
            return false;
    }

    QJsonObject obj = QJsonDocument::fromJson(q.value(6).toString().toUtf8()).object();
    obj[QStringLiteral("id")] = q.value(0).toString();
    obj[QStringLiteral("title")] = q.value(1).toString();
    obj[QStringLiteral("updated")] = q.value(2).toString();
    obj[QStringLiteral("first_message_time")] = q.value(3).toString();
    obj[QStringLiteral("last_message_time")] = q.value(4).toString();
    // 工程身份以 project_* 列为准（folder.json 已废弃）：config 里缺的字段用列值补齐，
    // 旧数据导入时两份一致，读取端只需看 config
    QJsonObject cfg = QJsonDocument::fromJson(q.value(5).toString().toUtf8()).object();
    const QString projDir = q.value(9).toString();
    const QString projUri = q.value(10).toString();
    const QString projName = q.value(11).toString();
    if (cfg.value(QStringLiteral("projectDir")).toString().isEmpty() && !projDir.isEmpty())
        cfg[QStringLiteral("projectDir")] = projDir;
    if (cfg.value(QStringLiteral("projectUri")).toString().isEmpty() && !projUri.isEmpty())
        cfg[QStringLiteral("projectUri")] = projUri;
    if (cfg.value(QStringLiteral("projectName")).toString().isEmpty() && !projName.isEmpty())
        cfg[QStringLiteral("projectName")] = projName;
    obj[QStringLiteral("config")] = cfg;
    if (q.value(7).toInt() != 0)
        obj[QStringLiteral("lastTurnError")] = true;
    const qint64 pv = q.value(8).toLongLong();
    q.finish();

    QJsonArray messages;
    QSqlQuery m(db);
    m.prepare(QStringLiteral("SELECT data FROM chat_message WHERE path=? ORDER BY seq"));
    m.bindValue(0, path);
    if (m.exec()) {
        while (m.next())
            messages.append(QJsonDocument::fromJson(m.value(0).toString().toUtf8()).object());
    }
    obj[QStringLiteral("messages")] = messages;

    if (chat) *chat = obj;
    if (prefixVersion) *prefixVersion = pv;
    return true;
}

QJsonObject ChatDb::sessionMeta(const QString& rawPath)
{
    if (rawPath.isEmpty()) return {};
    QSqlDatabase db = conn();
    if (!db.isOpen()) return {};

    const QString path = QDir::cleanPath(rawPath);
    QSqlQuery q(db);
    const QString sql = QString::fromLatin1(kMetaSelect)
        + QStringLiteral(" WHERE path=?");
    q.prepare(sql);
    q.bindValue(0, path);
    if (!q.exec())
        return {};
    if (!q.next()) {
        if (!importLegacyFile(path))
            return {};
        q.prepare(sql);
        q.bindValue(0, path);
        if (!q.exec() || !q.next())
            return {};
    }
    return rowToMeta(q);
}

QJsonObject ChatDb::sessionCore(const QString& rawPath)
{
    if (rawPath.isEmpty()) return {};
    QSqlDatabase db = conn();
    if (!db.isOpen()) return {};

    // 旧 JSON 还没导入时同样先导入，口径与 sessionMeta 一致
    const QString path = QDir::cleanPath(rawPath);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT core FROM chat_session WHERE path=?"));
    q.bindValue(0, path);
    if (!q.exec() || !q.next()) {
        if (!importLegacyFile(path)) return {};
        q.prepare(QStringLiteral("SELECT core FROM chat_session WHERE path=?"));
        q.bindValue(0, path);
        if (!q.exec() || !q.next()) return {};
    }
    return QJsonDocument::fromJson(q.value(0).toString().toUtf8()).object();
}

QStringList ChatDb::sessionCores(const QString& chatDir)
{
    QStringList out;
    if (chatDir.isEmpty()) return out;
    QSqlDatabase db = conn();
    if (!db.isOpen()) return out;

    const QString prefix = prefixOf(chatDir);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT core FROM chat_session WHERE path>=? AND path<?"));
    q.bindValue(0, prefix);
    q.bindValue(1, prefixUpperBound(prefix));
    if (!q.exec()) return out;
    while (q.next()) out.append(q.value(0).toString());
    return out;
}

QJsonArray ChatDb::listSessions(const QString& chatDir)
{
    QJsonArray out;
    if (chatDir.isEmpty()) return out;
    importLegacyChats(chatDir);

    QSqlDatabase db = conn();
    if (!db.isOpen()) return out;

    const QString prefix = prefixOf(chatDir);
    QSqlQuery q(db);
    q.prepare(QString::fromLatin1(kMetaSelect)
              + QStringLiteral(" WHERE path>=? AND path<? ORDER BY updated DESC"));
    q.bindValue(0, prefix);
    q.bindValue(1, prefixUpperBound(prefix));
    if (!q.exec()) {
        qWarning() << "[ChatDb] 查会话列表失败:" << chatDir << q.lastError().text();
        return out;
    }
    while (q.next())
        out.append(rowToMeta(q));
    return out;
}

QJsonArray ChatDb::usageRows(const QString& chatDir)
{
    QJsonArray out;
    if (chatDir.isEmpty()) return out;
    importLegacyChats(chatDir);

    QSqlDatabase db = conn();
    if (!db.isOpen()) return out;

    const QString prefix = prefixOf(chatDir);
    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT path,id,title,updated,last_message_time,config,core FROM chat_session "
        "WHERE path>=? AND path<? ORDER BY updated DESC"));
    q.bindValue(0, prefix);
    q.bindValue(1, prefixUpperBound(prefix));
    if (!q.exec())
        return out;

    while (q.next()) {
        QJsonObject row;
        row[QStringLiteral("path")] = q.value(0).toString();
        row[QStringLiteral("id")] = q.value(1).toString();
        row[QStringLiteral("title")] = q.value(2).toString();
        row[QStringLiteral("updated")] = q.value(3).toString();
        row[QStringLiteral("lastMessageTime")] = q.value(4).toString();
        row[QStringLiteral("config")] =
            QJsonDocument::fromJson(q.value(5).toString().toUtf8()).object();
        const QJsonObject core =
            QJsonDocument::fromJson(q.value(6).toString().toUtf8()).object();
        row[QStringLiteral("tokenUsage")] =
            core.value(QStringLiteral("token_usage")).toObject();
        out.append(row);
    }
    return out;
}

QJsonArray ChatDb::searchMessages(const QString& query, const QString& chatDir, int maxRows)
{
    QJsonArray out;
    if (query.isEmpty() || chatDir.isEmpty()) return out;
    importLegacyChats(chatDir);

    QSqlDatabase db = conn();
    if (!db.isOpen()) return out;

    const QString prefix = prefixOf(chatDir);
    const QString pattern = QStringLiteral("%")
        + likeEscape(jsonLikeEscape(query)) + QStringLiteral("%");

    QSqlQuery q(db);
    q.prepare(QStringLiteral(
        "SELECT m.path,s.title,s.project_name,m.seq,m.data FROM chat_message m "
        "JOIN chat_session s ON s.path=m.path "
        "WHERE substr(m.path,1,?)=? AND m.data LIKE ? ESCAPE '\\' "
        "ORDER BY s.updated DESC, m.seq ASC LIMIT ?"));
    q.bindValue(0, prefix.size());
    q.bindValue(1, prefix);
    q.bindValue(2, pattern);
    q.bindValue(3, qMax(1, maxRows));
    if (!q.exec())
        return out;

    while (q.next()) {
        QJsonObject row;
        row[QStringLiteral("path")] = q.value(0).toString();
        row[QStringLiteral("title")] = q.value(1).toString();
        row[QStringLiteral("projectName")] = q.value(2).toString();
        row[QStringLiteral("seq")] = q.value(3).toInt();
        row[QStringLiteral("data")] = q.value(4).toString();
        out.append(row);
    }
    return out;
}

bool ChatDb::sessionExists(const QString& rawPath)
{
    if (rawPath.isEmpty()) return false;
    QSqlDatabase db = conn();
    if (!db.isOpen()) return QFile::exists(rawPath);

    const QString path = QDir::cleanPath(rawPath);
    QSqlQuery q(db);
    q.prepare(QStringLiteral("SELECT 1 FROM chat_session WHERE path=? LIMIT 1"));
    q.bindValue(0, path);
    if (q.exec() && q.next())
        return true;
    return QFile::exists(rawPath);
}

bool ChatDb::deleteSession(const QString& rawPath)
{
    if (rawPath.isEmpty()) return false;
    QSqlDatabase db = conn();
    if (!db.isOpen()) return false;

    const QString path = QDir::cleanPath(rawPath);
    if (!beginWrite(db))
        return false;
    bool ok = true;
    {
        QSqlQuery m(db);
        m.prepare(QStringLiteral("DELETE FROM chat_message WHERE path=?"));
        m.bindValue(0, path);
        ok = m.exec();
    }
    if (ok) {
        QSqlQuery s(db);
        s.prepare(QStringLiteral("DELETE FROM chat_session WHERE path=?"));
        s.bindValue(0, path);
        ok = s.exec();
    }
    if (!ok || !endWrite(db, true)) {
        rollback(db);
        return false;
    }
    // 旧 JSON 还在的话，下次列目录会被当成"未导入"重新导回来 —— 一起删掉。
    if (QFile::exists(path))
        QFile::remove(path);
    return true;
}

bool ChatDb::deleteSessionsUnder(const QString& chatDir)
{
    if (chatDir.isEmpty()) return false;
    QSqlDatabase db = conn();
    if (!db.isOpen()) return false;

    const QString prefix = prefixOf(chatDir);
    if (!beginWrite(db))
        return false;
    bool ok = true;
    {
        QSqlQuery m(db);
        m.prepare(QStringLiteral("DELETE FROM chat_message WHERE substr(path,1,?)=?"));
        m.bindValue(0, prefix.size());
        m.bindValue(1, prefix);
        ok = m.exec();
    }
    if (ok) {
        QSqlQuery s(db);
        s.prepare(QStringLiteral("DELETE FROM chat_session WHERE substr(path,1,?)=?"));
        s.bindValue(0, prefix.size());
        s.bindValue(1, prefix);
        ok = s.exec();
    }
    if (!ok || !endWrite(db, true)) {
        rollback(db);
        return false;
    }
    // DELETE 只把页标进 freelist，文件不会缩小（现场实测清空后 97% 是空闲页、603MB
    // 只装着 18MB 数据）。本函数只服务于"清空全部会话"，是明确的回收时机，直接
    // VACUUM 重写；顺带 TRUNCATE 掉重写期间涨起来的 WAL。
    QSqlQuery v(db);
    if (!v.exec(QStringLiteral("VACUUM")))
        qWarning() << "[ChatDb] VACUUM 失败，库文件暂不收缩:" << v.lastError().text();
    QSqlQuery ck(db);
    ck.exec(QStringLiteral("PRAGMA wal_checkpoint(TRUNCATE)"));
    return true;
}

bool ChatDb::renameSession(const QString& oldRaw, const QString& newRaw)
{
    if (oldRaw.isEmpty() || newRaw.isEmpty()) return false;
    QSqlDatabase db = conn();
    if (!db.isOpen()) return false;

    const QString oldPath = QDir::cleanPath(oldRaw);
    const QString newPath = QDir::cleanPath(newRaw);
    if (oldPath == newPath) return true;
    if (sessionExists(newPath)) return false;

    if (!beginWrite(db))
        return false;
    bool ok = true;
    {
        QSqlQuery s(db);
        s.prepare(QStringLiteral("UPDATE chat_session SET path=?, id=? WHERE path=?"));
        s.bindValue(0, newPath);
        s.bindValue(1, QFileInfo(newPath).baseName());
        s.bindValue(2, oldPath);
        ok = s.exec() && s.numRowsAffected() > 0;
    }
    if (ok) {
        QSqlQuery m(db);
        m.prepare(QStringLiteral("UPDATE chat_message SET path=? WHERE path=?"));
        m.bindValue(0, newPath);
        m.bindValue(1, oldPath);
        ok = m.exec();
    }
    if (!ok || !endWrite(db, true)) {
        rollback(db);
        return false;
    }
    if (QFile::exists(oldPath))
        QFile::rename(oldPath, newPath);
    return true;
}

bool ChatDb::updateProjectName(const QString& chatDir, const QString& projectDir,
                               const QString& projectUri, const QString& name)
{
    if (chatDir.isEmpty() || name.isEmpty()) return false;
    QSqlDatabase db = conn();
    if (!db.isOpen()) return false;

    const QString prefix = prefixOf(chatDir);
    QSqlQuery q(db);
    if (!projectUri.isEmpty()) {
        q.prepare(QStringLiteral(
            "UPDATE chat_session SET project_name=COALESCE(?,'') "
            "WHERE substr(path,1,?)=? AND project_uri=?"));
        q.bindValue(0, name);
        q.bindValue(1, prefix.size());
        q.bindValue(2, prefix);
        q.bindValue(3, projectUri);
    } else {
        q.prepare(QStringLiteral(
            "UPDATE chat_session SET project_name=COALESCE(?,'') WHERE substr(path,1,?)=? "
            "AND project_uri='' AND (project_dir=? OR (project_dir='' AND ?='default'))"));
        q.bindValue(0, name);
        q.bindValue(1, prefix.size());
        q.bindValue(2, prefix);
        q.bindValue(3, projectDir);
        q.bindValue(4, projectDir);
    }
    return q.exec();
}

bool ChatDb::updateTitle(const QString& rawPath, const QString& title, bool aiTitled)
{
    if (rawPath.isEmpty() || title.isEmpty()) return false;
    QSqlDatabase db = conn();
    if (!db.isOpen()) return false;

    const QString path = QDir::cleanPath(rawPath);
    if (!sessionExists(path))
        return false;

    QJsonObject cfg;
    if (aiTitled) {
        QSqlQuery c(db);
        c.prepare(QStringLiteral("SELECT config FROM chat_session WHERE path=?"));
        c.bindValue(0, path);
        if (c.exec() && c.next())
            cfg = QJsonDocument::fromJson(c.value(0).toString().toUtf8()).object();
        cfg[QStringLiteral("aiTitled")] = true;
    }

    QSqlQuery s(db);
    if (aiTitled) {
        s.prepare(QStringLiteral(
            "UPDATE chat_session SET title=?, config=? WHERE path=?"));
        s.bindValue(0, title);
        s.bindValue(1, QString::fromUtf8(QJsonDocument(cfg).toJson(QJsonDocument::Compact)));
        s.bindValue(2, path);
    } else {
        s.prepare(QStringLiteral("UPDATE chat_session SET title=? WHERE path=?"));
        s.bindValue(0, title);
        s.bindValue(1, path);
    }
    return s.exec();
}

QJsonObject ChatDb::readConfig(const QString& path)
{
    return sessionMeta(path).value(QStringLiteral("config")).toObject();
}

int ChatDb::importLegacyChats(const QString& chatDir)
{
    static QMutex s_mutex;
    static QSet<QString> s_done;

    if (chatDir.isEmpty()) return 0;
    const QString dir = QDir::cleanPath(chatDir);

    // 整个导入过程持锁：列表/用量/搜索各自在后台线程里调用本函数，并发时后来者
    // 必须等导入做完再查库。否则会读到"导了一半"的库，历史列表整片空掉。
    QMutexLocker locker(&s_mutex);
    if (s_done.contains(dir))
        return 0;

    QSqlDatabase db = conn();
    if (!db.isOpen())
        return 0;   // 库打不开：不记账，下次调用再试

    // 已经完整导入过就直接收工 —— 标记落在 app_meta 里随库持久化，不是进程内状态。
    // 省掉的是**每次启动一次**的整树遍历：这个 chats 目录下有 446 个子目录 /
    // 9950 个文件 / 2.6GB，而这里只认文件名形如 chat_*.json 的条目（其中 132 个），
    // 冷启动实测 6858ms、热 701ms。它的唯一目的是把"新出现的遗留文件"补进库，
    // 而遗留文件只在没有数据库的老版本里产生，首次迁移之后就恒为空。
    if (legacyImportMarked(db, dir)) {
        s_done.insert(dir);
        return 0;
    }

    QSet<QString> known;
    {
        QSqlQuery q(db);
        if (q.exec(QStringLiteral("SELECT path FROM chat_session"))) {
            while (q.next())
                known.insert(q.value(0).toString());
        }
    }

    int imported = 0;
    QDirIterator it(dir, {QStringLiteral("chat_*.json")}, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString file = QDir::cleanPath(it.next());
        if (known.contains(file) || !QFile::exists(file))
            continue;
        if (importLegacyFile(file))
            ++imported;
    }
    // 走完整棵树才算完成：中途崩溃不留标记，下次启动重import（`known` 去重，幂等）。
    markLegacyImport(db, dir);
    s_done.insert(dir);
    return imported;
}
