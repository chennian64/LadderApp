#include "TodoListModel.h"
#include <QFile>
#include <QSaveFile>
#include <QDateTime>
#include <QRandomGenerator>
#include <QUuid>
#include <algorithm>

QJsonObject TodoItem::toJson() const
{
    return QJsonObject{
        {"id",id},{"title",title},{"status",status},{"priority",priority},
        {"position",position},{"createdAt",createdAt},{"updatedAt",updatedAt},
        {"ownerKey",ownerKey}
    };
}

TodoItem TodoItem::fromJson(const QJsonObject& obj, bool& ok)
{
    ok = true;
    TodoItem item;
    item.id = obj["id"].toString();
    item.title = obj["title"].toString();
    item.status = obj["status"].toString();
    item.priority = obj["priority"].toString();
    item.position = obj["position"].toInt(0);
    item.createdAt = obj["createdAt"].toString();
    item.updatedAt = obj["updatedAt"].toString();
    item.ownerKey = obj["ownerKey"].toString();
    if(item.id.isEmpty() || item.title.isEmpty()) ok = false;
    static const QStringList validStatuses = {"pending","in_progress","completed","cancelled"};
    if(!validStatuses.contains(item.status)) item.status = "pending";
    static const QStringList validPriorities = {"high","medium","low"};
    if(!validPriorities.contains(item.priority)) item.priority = "medium";
    return item;
}

TodoListModel::TodoListModel(QObject* parent) : QObject(parent) {}

QString TodoListModel::addItem(const QString& title, const QString& priority, const QString& ownerKey)
{
    TodoItem item;
    item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    item.title = title;
    item.status = "pending";
    item.priority = priority;
    if(item.priority != "high" && item.priority != "medium" && item.priority != "low")
        item.priority = "medium";
    item.ownerKey = ownerKey;
    item.position = m_nextPosition++;
    item.createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
    item.updatedAt = item.createdAt;
    m_items.append(item);
    persist();
    Q_EMIT itemAdded(item.id);
    return item.id;
}

bool TodoListModel::removeItem(const QString& id)
{
    for(int i = 0; i < m_items.size(); i++){
        if(m_items[i].id == id){
            m_items.removeAt(i);
            persist();
            Q_EMIT itemRemoved(id);
            return true;
        }
    }
    return false;
}

bool TodoListModel::cycleStatus(const QString& id)
{
    // Cycle: pending → in_progress → completed → cancelled → pending
    // completed no longer loops back to pending — it goes to cancelled instead
    static const QStringList cycle = {"pending","in_progress","completed","cancelled","pending"};
    for(auto& item : m_items){
        if(item.id == id){
            int idx = cycle.indexOf(item.status);
            if(idx < 0) idx = 0;
            item.status = cycle[(idx + 1) % cycle.size()];
            item.updatedAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
            persist();
            Q_EMIT itemUpdated(id);
            return true;
        }
    }
    return false;
}

QList<TodoItem> TodoListModel::items() const { return m_items; }

QJsonArray TodoListModel::toJsonArray() const
{
    QJsonArray arr;
    for (const auto& item : itemsByPriority())
        arr.append(item.toJson());
    return arr;
}

QList<TodoItem> TodoListModel::itemsByPriority() const
{
    QList<TodoItem> sorted = m_items;
    static const QStringList prioOrder = {"high","medium","low"};
    std::sort(sorted.begin(), sorted.end(), [](const TodoItem& a, const TodoItem& b){
        int pa = prioOrder.indexOf(a.priority);
        int pb = prioOrder.indexOf(b.priority);
        if(pa != pb) return pa < pb;
        return a.position < b.position;
    });
    return sorted;
}

void TodoListModel::replaceAll(const QList<TodoItem>& items)
{
    m_items = items;
    m_nextPosition = items.size() + 1;
    persist();
    Q_EMIT modelReset();
}

void TodoListModel::replaceForOwner(const QString& ownerKey, const QList<TodoItem>& items)
{
    // 只替换 ownerKey 匹配的 todos；其他 owner 的保留原样。
    // ponytail: 简单的全表过滤+追加，N<1000 完全够用。
    QList<TodoItem> kept;
    kept.reserve(m_items.size());
#ifdef QT_DEBUG
    int othersBefore = 0;
    for (const auto& it : m_items)
        if (it.ownerKey != ownerKey) ++othersBefore;
#endif
    for (const auto& it : m_items) {
        if (it.ownerKey != ownerKey) kept.append(it);
    }
    for (const auto& it : items) {
        TodoItem copy = it;
        copy.ownerKey = ownerKey;
        kept.append(copy);
    }
    m_items = kept;
    m_nextPosition = m_items.size() + 1;
#ifdef QT_DEBUG
    // 不变量：替换后，所有其他 owner 的项数量不变（隔离性）
    int othersAfter = 0;
    for (const auto& it : m_items)
        if (it.ownerKey != ownerKey) ++othersAfter;
    Q_ASSERT_X(othersBefore == othersAfter, "TodoListModel::replaceForOwner",
               "replaceForOwner must NOT touch todos owned by other agents");
#endif
    persist();
    Q_EMIT modelReset();
}

void TodoListModel::clearForOwner(const QString& ownerKey, bool keepTerminal)
{
    const int before = m_items.size();
    m_items.erase(std::remove_if(m_items.begin(), m_items.end(),
        [&](const TodoItem& it){
            if (it.ownerKey != ownerKey) return false;
            if (!keepTerminal) return true;
            return it.status != QStringLiteral("completed") && it.status != QStringLiteral("cancelled");
        }), m_items.end());
    if (m_items.size() == before) return;
    persist();
    Q_EMIT modelReset();
}

void TodoListModel::clearIfAllTerminal()
{
    if (m_items.isEmpty()) return;
    // 全部 completed/cancelled 才整体清除；仍有未完成项时原样保留。
    // 逐项删已完成项会把"大部分做完、剩几项跨轮跟踪"的清单越吃越少，
    // 用户回看时对不上进度（按单项删是收口前的行为）。
    for (const auto& it : m_items) {
        if (it.status != QStringLiteral("completed") && it.status != QStringLiteral("cancelled"))
            return;
    }
    m_items.clear();
    persist();
    Q_EMIT modelReset();
}

void TodoListModel::loadFromFile(const QString& filePath)
{
    m_filePath = filePath;
    QFile f(filePath);
    if(!f.open(QIODevice::ReadOnly)) return;
    auto doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if(doc.isNull()){
        // Same rename rule as atomicWrite: clear a stale backup first, or the
        // broken file would stay in place and keep failing on every open.
        const QString bakPath = filePath + QStringLiteral(".bak");
        QFile::remove(bakPath);
        QFile::rename(filePath, bakPath);
        return;
    }
    auto obj = doc.object();
    auto arr = obj["items"].toArray();
    m_items.clear();
    for(const auto& v : arr){
        bool ok;
        auto item = TodoItem::fromJson(v.toObject(), ok);
        if(ok) m_items.append(item);
    }
    m_nextPosition = obj["nextPosition"].toInt(m_items.size() + 1);
    Q_EMIT modelReset();
}

void TodoListModel::saveToFile(const QString& filePath)
{
    m_filePath = filePath;
    persist();
}

void TodoListModel::persist()
{
    if(m_filePath.isEmpty()) return;

    // 全部持久化（含 completed/cancelled）：上一轮的收尾清单要能在重新打开会话时显示出来。
    // 清单的收敛点是"用户发出下一轮消息且清单已全部完成"
    //（ChatSession::sendMessage → clearIfAllTerminal），所以文件不会随对话轮次无限增长。
    if (m_items.isEmpty()) {
        if (QFile::exists(m_filePath)) {
            QFile::remove(m_filePath);
        }
        return;
    }

    QJsonObject doc;
    doc["version"] = m_version;
    QJsonArray arr;
    for(const auto& item : m_items) arr.append(item.toJson());
    doc["items"] = arr;
    doc["nextPosition"] = m_nextPosition;
    atomicWrite(m_filePath, QJsonDocument(doc));
}

void TodoListModel::atomicWrite(const QString& path, const QJsonDocument& doc)
{
    // QSaveFile instead of the old hand-rolled tmp + QFile::rename: on Windows a
    // QFile::rename() REFUSES to replace an existing target (measured on this Qt
    // 6.9.1 build: 1st rename -> true, 2nd over the same path -> false), so every
    // save after the very first one was silently dropped -- reopening the app
    // showed the first-write snapshot again (todo statuses reverting to pending).
    // QSaveFile commits via the platform's atomic replace (renameOverwrite),
    // keeping the crash-safety the tmp file provided.
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(doc.toJson(QJsonDocument::Compact));
    f.commit();
}
