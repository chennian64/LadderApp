#ifndef TOOLSTREAM_H
#define TOOLSTREAM_H
#include <QString>
#include <QJsonObject>
#include <QJsonArray>
#include <QMap>

struct PendingTool {
    QString id;
    QString name;
    QString input;
};

class ToolStream {
public:
    void start(int key, const QString& id, const QString& name, const QString& initialInput = {});
    void appendOrStart(int key, const QString& id, const QString& name, const QString& text);
    void appendExisting(int key, const QString& text);
    QString accumulatedInput(int key) const;
    QJsonObject finish(int key);
    QJsonArray finishAll();
    bool has(int key) const;
    int size() const;
    void clear();

private:
    QMap<int, PendingTool> m_tools;
};
#endif
