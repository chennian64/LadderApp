#include "PartialJsonParser.h"
#include <QJsonParseError>
#include <QRegularExpression>
#include <QJSEngine>

QJsonDocument PartialJsonParser::parse(const QString& rawJson)
{
    return QJsonDocument::fromJson(rawJson.trimmed().toUtf8());
}

QJsonDocument PartialJsonParser::parseWithRepair(const QString& rawJson, QString& outFixedRaw)
{
    QString rawArgs = rawJson.trimmed();
    outFixedRaw = rawArgs;

    QJsonParseError parseErr;
    QJsonDocument jsonDoc = QJsonDocument::fromJson(rawArgs.toUtf8(), &parseErr);
    if (!jsonDoc.isNull()) {
        outFixedRaw = rawArgs;
        return jsonDoc;
    }

    if (!rawArgs.isEmpty() && !rawArgs.endsWith('}') && !rawArgs.endsWith(']')) {
        jsonDoc = QJsonDocument::fromJson((rawArgs + '}').toUtf8());
        if (!jsonDoc.isNull()) {
            outFixedRaw = rawArgs + '}';
            return jsonDoc;
        }
    }

    {
        QString fixed = rawArgs;
        fixed.remove('\r');
        fixed.remove('\n');
        jsonDoc = QJsonDocument::fromJson(fixed.toUtf8());
        if (!jsonDoc.isNull()) {
            outFixedRaw = fixed;
            return jsonDoc;
        }
    }

    {
        QString trimmed = rawArgs;
        while (trimmed.endsWith('}')) trimmed.chop(1);
        QString wrapped = "{" + trimmed + "}";
        jsonDoc = QJsonDocument::fromJson(wrapped.toUtf8());
        if (!jsonDoc.isNull()) {
            outFixedRaw = wrapped;
            return jsonDoc;
        }
    }

    // === 最后手段的修复尝试：正则替换 ===
    // 已知风险：可能破坏 JSON 语义（如字符串内包含匹配模式时会产生误替换）。
    // 此处仅作为兜底逻辑使用，不应依赖其结果作为合法 JSON。
    {
        QString fixed = rawArgs;
        fixed.replace(QRegularExpression("\"\\s*\"(\\w+)\"\\s*:"), "\",\"\\1\":");
        fixed.replace(QRegularExpression("(\\d)\\s*\"(\\w+)\"\\s*:"), "\\1,\"\\2\":");
        jsonDoc = QJsonDocument::fromJson(fixed.toUtf8());
        if (!jsonDoc.isNull()) {
            outFixedRaw = fixed;
            return jsonDoc;
        }
    }

    {
        QString fixed = rawArgs;
        QRegularExpression pathRe(":\\s*((?:[A-Za-z]:|/)(?:[^\"\\s,:}\\]]+))");
        fixed.replace(pathRe, ": \"\\1\"");
        QRegularExpression identRe(":\\s*([a-zA-Z_][-a-zA-Z0-9_]*)\\s*([,\\}])");
        fixed.replace(identRe, ": \"\\1\"\\2");
        jsonDoc = QJsonDocument::fromJson(fixed.toUtf8());
        if (!jsonDoc.isNull()) {
            outFixedRaw = fixed;
            return jsonDoc;
        }
    }

    {
        static QJSEngine jsEngine;
        static QJSValue jsParse;
        static bool jsInitialized = false;
        if (!jsInitialized) {
            QString partialJsonCode = QStringLiteral(
                "var exports={};"
                "exports.STR=1;exports.NUM=2;exports.ARR=4;exports.OBJ=8;"
                "exports.NULL=16;exports.BOOL=32;exports.NAN=64;exports.INFINITY=128;exports._INFINITY=256;"
                "exports.ALL=511;"
                "function parseJSON(s){"
                "var i=0,L=s.length;"
                "function skip(){while(i<L&&' \\n\\r\\t'.includes(s[i]))i++;}"
                "function parseStr(){"
                "var start=i;var esc=false;i++;"
                "while(i<L&&(s[i]!=='\"'||esc)){esc=s[i]==='\\\\'?!esc:false;i++;}"
                "if(s[i]=='\"'){i++;try{return JSON.parse(s.substring(start,i));}catch(e){}}"
                "try{return JSON.parse(s.substring(start,i)+'\"');}catch(e){}"
                "return JSON.parse(s.substring(start,s.lastIndexOf('\\\\'))+'\"');"
                "}"
                "function parseAny(){"
                "skip();if(i>=L)throw Error('partial');"
                "if(s[i]=='\"')return parseStr();"
                "if(s[i]=='{')return parseObj();"
                "if(s[i]=='[')return parseArr();"
                "if(s.indexOf('null',i)==i){i+=4;return null;}"
                "if(s.indexOf('true',i)==i){i+=4;return true;}"
                "if(s.indexOf('false',i)==i){i+=5;return false;}"
                "return parseNum();"
                "}"
                "function parseObj(){"
                "i++;var o={};"
                "while(i<L&&s[i]!=='}'){"
                "skip();if(i>=L)return o;"
                "var k=parseStr();skip();i++;"
                "try{o[k]=parseAny();}catch(e){return o;}"
                "skip();if(s[i]==',')i++;"
                "}"
                "i++;return o;"
                "}"
                "function parseArr(){"
                "i++;var a=[];"
                "while(i<L&&s[i]!==']'){"
                "a.push(parseAny());skip();if(s[i]==',')i++;"
                "}"
                "i++;return a;"
                "}"
                "function parseNum(){"
                "var start=i;"
                "if(s[i]=='-')i++;"
                "while(i<L&&',]}'.indexOf(s[i])==-1)i++;"
                "return JSON.parse(s.substring(start,i));"
                "}"
                "return JSON.stringify(parseAny());"
                "}"
            );
            jsEngine.evaluate(partialJsonCode);
            auto parseFnVal = jsEngine.evaluate("(function(s){try{return parseJSON(s);}catch(e){return null;}})");
            if (parseFnVal.isCallable()) {
                jsParse = parseFnVal;
            }
            jsInitialized = true;
        }
        if (jsParse.isCallable()) {
            QJSValue result = jsParse.call({QJSValue(rawArgs)});
            if (!result.isNull() && result.isString()) {
                QString parsed = result.toString();
                jsonDoc = QJsonDocument::fromJson(parsed.toUtf8());
                if (!jsonDoc.isNull()) {
                    outFixedRaw = parsed;
                    return jsonDoc;
                }
            }
        }
    }

    return QJsonDocument();
}
