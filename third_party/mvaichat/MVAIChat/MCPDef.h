#ifndef MCPDEF_H
#define MCPDEF_H
#include <QString>
#include <QStringList>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include "MVAIChat_global.h"

// MCP（Model Context Protocol）服务器配置项
// 扩展为支持完整的 MCP 客户端协议（通过 Node.js 侧车进程）
struct MVAICHAT_EXPORT MCPDef {
    // 唯一标识名，约束：^[a-zA-Z0-9_-]{1,64}$
    QString name;
    // 描述（必填，<=2048 字符）
    QString description;
    // 连接类型：local（stdio）/ remote（http/sse）
    QString type{QStringLiteral("local")};
    // 传输方式（local 时为 stdio，remote 时为 http/sse）
    QString transport{QStringLiteral("stdio")};
    // stdio 模式下的可执行命令
    QString command;
    // stdio 模式下的命令行参数
    QStringList args;
    // stdio 模式下的环境变量（key -> value）
    QJsonObject env;
    // http / sse 模式下的服务器 URL
    QString url;
    // http / sse 模式下的请求头
    QJsonObject headers;
    // OAuth 配置
    struct OAuth {
        QString clientId;
        QString clientSecret;
        QString scope;
        QString redirectUri;
        bool enabled = false;
    };
    OAuth oauth;
    // 是否启用
    bool enabled{true};
    // 是否在应用启动时自动连接
    bool autoStart{false};
    // 调用超时（毫秒）
    int timeoutMs{30000};

    QJsonObject toJson() const {
        QJsonObject obj;
        obj["name"] = name;
        obj["description"] = description;
        obj["type"] = type;
        obj["transport"] = transport;
        obj["command"] = command;
        obj["args"] = QJsonArray::fromStringList(args);
        obj["env"] = env;
        obj["url"] = url;
        obj["headers"] = headers;
        if (oauth.enabled) {
            QJsonObject o;
            o["clientId"] = oauth.clientId;
            o["clientSecret"] = oauth.clientSecret;
            o["scope"] = oauth.scope;
            o["redirectUri"] = oauth.redirectUri;
            obj["oauth"] = o;
        } else {
            obj["oauth"] = QJsonValue(false);
        }
        obj["enabled"] = enabled;
        obj["autoStart"] = autoStart;
        obj["timeoutMs"] = timeoutMs;
        return obj;
    }

    static MCPDef fromJson(const QJsonObject& obj, bool& ok) {
        ok = false;
        MCPDef m;
        m.name = obj["name"].toString();
        m.description = obj["description"].toString();
        m.type = obj.value("type").toString(QStringLiteral("local"));
        m.transport = obj.value("transport").toString(QStringLiteral("stdio"));
        m.command = obj.value("command").toString();
        const QJsonArray a = obj.value("args").toArray();
        m.args.clear();
        for (const auto& v : a) m.args.append(v.toString());
        m.env = obj.value("env").toObject();
        m.url = obj.value("url").toString();
        m.headers = obj.value("headers").toObject();
        // OAuth
        const QJsonValue oauthVal = obj.value("oauth");
        if (oauthVal.isObject()) {
            const QJsonObject o = oauthVal.toObject();
            m.oauth.enabled = true;
            m.oauth.clientId = o["clientId"].toString();
            m.oauth.clientSecret = o["clientSecret"].toString();
            m.oauth.scope = o["scope"].toString();
            m.oauth.redirectUri = o["redirectUri"].toString();
        } else {
            m.oauth.enabled = false;
        }
        m.enabled = obj.value("enabled").toBool(true);
        m.autoStart = obj.value("autoStart").toBool(false);
        m.timeoutMs = obj.value("timeoutMs").toInt(30000);
        ok = m.isValid();
        return m;
    }

    bool isValid() const {
        static const QRegularExpression re(QStringLiteral("^[a-zA-Z0-9_-]{1,64}$"));
        if (!re.match(name).hasMatch()) return false;
        if (description.size() > 2048) return false;
        const QString t = type.toLower();
        if (t != QStringLiteral("local") && t != QStringLiteral("remote"))
            return false;
        if (t == QStringLiteral("local")) {
            if (command.trimmed().isEmpty()) return false;
        } else {
            if (!url.startsWith(QStringLiteral("http"))) return false;
        }
        return true;
    }

    // 转换为侧车进程需要的配置格式
    QJsonObject toSidecarConfig() const {
        QJsonObject cfg;
        if (type.toLower() == QStringLiteral("local") || transport.toLower() == QStringLiteral("stdio")) {
            cfg["type"] = QStringLiteral("local");
            QJsonArray cmd;
            cmd.append(command);
            for (const auto& a : args) cmd.append(a);
            cfg["command"] = cmd;
            if (!env.isEmpty()) cfg["environment"] = env;
        } else {
            cfg["type"] = QStringLiteral("remote");
            cfg["url"] = url;
            if (!headers.isEmpty()) cfg["headers"] = headers;
            if (oauth.enabled) {
                QJsonObject o;
                o["clientId"] = oauth.clientId;
                o["clientSecret"] = oauth.clientSecret;
                o["scope"] = oauth.scope;
                if (!oauth.redirectUri.isEmpty())
                    o["redirectUri"] = oauth.redirectUri;
                cfg["oauth"] = o;
            } else {
                cfg["oauth"] = QJsonValue(false);
            }
        }
        cfg["enabled"] = enabled;
        cfg["timeout"] = timeoutMs;
        return cfg;
    }
};
#endif
