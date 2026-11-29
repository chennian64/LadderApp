#ifndef TODOLISTMODEL_H
#define TODOLISTMODEL_H
#include <QObject>
#include <QString>
#include <QList>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonArray>
#include "MVAIChat_global.h"

struct MVAICHAT_EXPORT TodoItem {
    QString id;
    QString title;
    QString status;      // pending | in_progress | completed | cancelled
    QString priority;    // high | medium | low
    int position{0};
    QString createdAt;
    QString updatedAt;
    // ── 谁创建的这个 todo: 主代理=""，子代理=QString::number(sessionKey) ──
    QString ownerKey;
    QJsonObject toJson() const;
    static TodoItem fromJson(const QJsonObject& obj, bool& ok);
};

class MVAICHAT_EXPORT TodoListModel : public QObject {
    Q_OBJECT
public:
    explicit TodoListModel(QObject* parent = nullptr);
    // ownerKey：主代理 ""（默认），子代理 = QString::number(sessionKey)，与 todowrite
    // 工具写入的条目同一口径；前端「+」新增也走这里指定归属。
    Q_INVOKABLE QString addItem(const QString& title, const QString& priority = "medium", const QString& ownerKey = QString());
    Q_INVOKABLE QJsonArray toJsonArray() const;
    Q_INVOKABLE bool removeItem(const QString& id);
    Q_INVOKABLE bool cycleStatus(const QString& id);
    QList<TodoItem> items() const;
    QList<TodoItem> itemsByPriority() const;
    void replaceAll(const QList<TodoItem>& items);
    // ── 仅替换指定 owner 创建的 todos，其余 owner 的不动 ──
    void replaceForOwner(const QString& ownerKey, const QList<TodoItem>& items);
    // ── 删除指定 owner 的全部 todos（子代理结束时调用） ──
    // keepTerminal=true 时保留 completed/cancelled：子代理正常结束要留下它的收尾清单
    // 给用户回看，只丢弃它没做完的（那些不会再有人接着做）。
    void clearForOwner(const QString& ownerKey, bool keepTerminal = false);
    // ── 整张清单全部收尾（无一 pending/in_progress）时整体清除 ──
    // 用户发出新一轮消息时调用：上一轮清单彻底做完才"下一次对话后收起"；
    // 还有未完成项时一张都不删 —— 跨轮跟踪的项要留，已完成项也要留着对进度。
    void clearIfAllTerminal();
    void loadFromFile(const QString& filePath);
    void saveToFile(const QString& filePath);
    void persist();
    // Currently bound todo file (empty = unbound, persist() is a no-op).
    QString filePath() const { return m_filePath; }
Q_SIGNALS:
    void itemAdded(const QString& id);
    void itemRemoved(const QString& id);
    void itemUpdated(const QString& id);
    void modelReset();
private:
    QList<TodoItem> m_items;
    int m_nextPosition{1};
    static constexpr int m_version{1};
    QString m_filePath;
    void atomicWrite(const QString& path, const QJsonDocument& doc);
};
#endif
