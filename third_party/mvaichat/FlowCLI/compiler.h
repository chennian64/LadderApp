#pragma once

#include "catalog.h"

#include <QHash>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

struct Diagnostic
{
    QString path;    // IR 路径, 如 /nodes/blob/params/MinThreshold
    QString code;    // UNKNOWN_TYPE / UNKNOWN_PARAM / OUT_OF_RANGE / TYPE_MISMATCH ...
    QString message;
    QStringList allowed;
    bool isWarning = false;

    QJsonObject toJson() const;
};

struct BuildResult
{
    QJsonObject flow;
    QVector<Diagnostic> diagnostics;
    bool hasErrors = false;
};

// .flowsrc(IR) <-> .flow 编译器。
// check 与 build 共用同一条代码路径, 保证 "check 通过 = build 能落盘"。
class FlowCompiler
{
public:
    explicit FlowCompiler(const Catalog& catalog) : _catalog(catalog) {}

    BuildResult build(const QJsonObject& ir);
    QVector<Diagnostic> check(const QJsonObject& ir);

    bool toIr(const QJsonObject& flow, const QString& flowName, QJsonObject& ir,
              QString& error) const;

    // 剔除 uuid/坐标/描述等易变字段, 用于往返比对(端口统一按序号比较)
    QJsonObject normalize(const QJsonObject& flow) const;

    static bool readJsonFile(const QString& path, QJsonObject& object, QString& error);
    static bool writeJsonFile(const QJsonObject& object, const QString& path, QString& error);

private:
    const Catalog& _catalog;
};
