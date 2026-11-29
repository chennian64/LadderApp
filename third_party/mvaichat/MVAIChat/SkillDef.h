#ifndef SKILLDEF_H
#define SKILLDEF_H
#include <QString>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QRegularExpression>
#include "MVAIChat_global.h"

struct MVAICHAT_EXPORT SkillDef {
    QString name;
    QString description;
    QJsonArray tools;
    QString extraPrompt;
    bool enabled{true};
    QString sourcePath;
    bool recorded{false};   // 录制宏生成的技能（前端徽标用）

    QJsonObject toJson() const {
        QJsonObject obj;
        obj["name"] = name;
        obj["description"] = description;
        obj["tools"] = tools;
        obj["extraPrompt"] = extraPrompt;
        obj["enabled"] = enabled;
        obj["sourcePath"] = sourcePath;
        obj["recorded"] = recorded;
        return obj;
    }

    static SkillDef fromJson(const QJsonObject& obj, bool& ok) {
        ok = false;
        SkillDef s;
        s.name = obj["name"].toString();
        s.description = obj["description"].toString();
        s.tools = obj["tools"].toArray();
        s.extraPrompt = obj["extraPrompt"].toString();
        s.enabled = obj["enabled"].toBool(true);
        s.sourcePath = obj["sourcePath"].toString();
        s.recorded = obj["recorded"].toBool(false);
        ok = s.isValid();
        return s;
    }

    bool isValid() const {
        // C++17 inline const 确保只初始化一次且全局唯一；
        // match() 为 const 方法，多线程并发只读访问安全。
        static const QRegularExpression re(QStringLiteral("^[a-zA-Z0-9_-]{1,64}$"));
        if (!re.match(name).hasMatch()) return false;
        if (description.isEmpty() || description.size() > 2048) return false;
        return true;
    }

    int toolCount() const {
        return tools.size();
    }
};
#endif
