#pragma once

#include <QJsonValue>
#include <QString>

// .flowsrc 语法: YAML 的流式风格子集(等价于宽松 JSON)。
//   nodes: {
//     start: {type: Start},
//     blob:  {type: ThresholdBlob, params: {MinThreshold: 100}}
//   }
// 支持注释(#)、裸键/裸标量、尾随逗号、跨行。块式缩进写法会明确报错而不是猜。
class FlowSrcParser
{
public:
    static bool parse(const QString& text, QJsonValue& out, QString& error);
    static QString write(const QJsonValue& value);
};
