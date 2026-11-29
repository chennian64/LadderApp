#pragma once

#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QVector>

struct PortSpec
{
    QString name;     // 稳定端口名(参数名), 连线存档用它
    QString caption;  // 本地化显示名
    QString type;     // NodeDataType.id
    int index = 0;
};

struct ParamSpec
{
    QString name;
    QString displayName;
    QString typeId;
    QString defaultValue;
    QJsonValue data;
    QJsonObject raw;   // 目录里的原始参数对象, 生成 .flow 时按它还原
    QStringList options;
    bool isInput = false;
    bool visible = true;
    int flag = 1;
};

struct NodeSpec
{
    QString saveName;
    QString registryName;
    QString caption;
    QString category;
    QString description;
    QVector<PortSpec> inputs;
    QVector<PortSpec> outputs;
    QVector<ParamSpec> params;

    const PortSpec* inputPort(const QString& key) const;
    const PortSpec* outputPort(const QString& key) const;
    const ParamSpec* param(const QString& key) const;
    bool isRoiModel() const { return !params.isEmpty(); }
};

// 节点目录: 由 MVisionFlow --dump-catalog 从 DataModelRegistry 导出, 是 flowc 的唯一真相源。
class Catalog
{
public:
    bool load(const QString& path, QString& error);

    // 接受 save_name / 注册名 / caption, 大小写不敏感
    const NodeSpec* byType(const QString& key) const;
    QVector<const NodeSpec*> all() const;
    QString version() const { return _version; }
    bool isEmpty() const { return _bySave.isEmpty(); }

private:
    QHash<QString, NodeSpec> _bySave;
    QHash<QString, QString> _aliasToSave;
    QString _version;
};
