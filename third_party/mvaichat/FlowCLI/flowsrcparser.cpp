#include "flowsrcparser.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>

namespace {

class Reader
{
public:
    explicit Reader(const QString& text) : _text(text) {}

    bool parseDocument(QJsonValue& out)
    {
        skipSpace();
        if (atEnd()) {
            fail(QStringLiteral("文件为空"));
            return false;
        }
        const QChar first = peek();
        if (first == QLatin1Char('{') || first == QLatin1Char('[')) {
            if (!parseValue(out))
                return false;
            skipSpace();
            if (!atEnd()) {
                fail(QStringLiteral("顶层值之后还有内容: %1").arg(preview()));
                return false;
            }
            return true;
        }

        // 顶层的块式键值对(不套大括号): 每行一个 "key: value", 值可以是 {...} / [...]
        QJsonObject object;
        while (true) {
            skipSpace();
            if (atEnd())
                break;
            QString key;
            if (!parseKey(key))
                return false;
            skipSpace();
            if (peek() != QLatin1Char(':')) {
                fail(QStringLiteral("键 '%1' 之后缺少 ':'").arg(key));
                return false;
            }
            advance();
            QJsonValue value;
            if (!parseValue(value))
                return false;
            object.insert(key, value);
            skipSpace();
            if (peek() == QLatin1Char(','))
                advance();
        }
        out = object;
        return true;
    }

    QString errorString() const
    {
        return QStringLiteral("第 %1 行: %2").arg(_line).arg(_error);
    }

private:
    const QString& _text;
    int _index = 0;
    int _line = 1;
    QString _error;

    bool atEnd() const { return _index >= _text.size(); }
    QChar peek(int offset = 0) const
    {
        const int pos = _index + offset;
        return pos < _text.size() ? _text.at(pos) : QChar();
    }
    void advance(int count = 1)
    {
        for (int i = 0; i < count && _index < _text.size(); ++i) {
            if (_text.at(_index) == QLatin1Char('\n'))
                ++_line;
            ++_index;
        }
    }
    void fail(const QString& message)
    {
        if (_error.isEmpty())
            _error = message;
    }
    QString preview() const
    {
        return _text.mid(_index, 24).simplified();
    }

    void skipSpace()
    {
        while (!atEnd()) {
            const QChar c = peek();
            if (c == QLatin1Char('#') && (_index == 0 || _text.at(_index - 1).isSpace())) {
                while (!atEnd() && peek() != QLatin1Char('\n'))
                    advance();
                continue;
            }
            if (c.isSpace()) {
                advance();
                continue;
            }
            break;
        }
    }

    bool parseValue(QJsonValue& out)
    {
        skipSpace();
        if (atEnd()) {
            fail(QStringLiteral("缺少值"));
            return false;
        }
        const QChar c = peek();
        if (c == QLatin1Char('{'))
            return parseObject(out);
        if (c == QLatin1Char('['))
            return parseArray(out);
        if (c == QLatin1Char('"') || c == QLatin1Char('\''))
            return parseScalar(out);
        return parseScalar(out);
    }

    bool parseObject(QJsonValue& out)
    {
        advance();
        QJsonObject object;
        while (true) {
            skipSpace();
            if (atEnd()) {
                fail(QStringLiteral("对象没有闭合的 '}'"));
                return false;
            }
            if (peek() == QLatin1Char('}')) {
                advance();
                break;
            }
            QString key;
            if (!parseKey(key))
                return false;
            skipSpace();
            if (peek() != QLatin1Char(':')) {
                fail(QStringLiteral("键 '%1' 之后缺少 ':'").arg(key));
                return false;
            }
            advance();
            QJsonValue value;
            if (!parseValue(value))
                return false;
            object.insert(key, value);
            skipSpace();
            if (peek() == QLatin1Char(',')) {
                advance();
                continue;
            }
            if (peek() == QLatin1Char('}')) {
                advance();
                break;
            }
            fail(QStringLiteral("对象成员之间缺少 ','"));
            return false;
        }
        out = object;
        return true;
    }

    bool parseArray(QJsonValue& out)
    {
        advance();
        QJsonArray array;
        while (true) {
            skipSpace();
            if (atEnd()) {
                fail(QStringLiteral("数组没有闭合的 ']'"));
                return false;
            }
            if (peek() == QLatin1Char(']')) {
                advance();
                break;
            }
            QJsonValue value;
            if (!parseValue(value))
                return false;
            array.append(value);
            skipSpace();
            if (peek() == QLatin1Char(',')) {
                advance();
                continue;
            }
            if (peek() == QLatin1Char(']')) {
                advance();
                break;
            }
            fail(QStringLiteral("数组元素之间缺少 ','"));
            return false;
        }
        out = array;
        return true;
    }

    bool parseKey(QString& out)
    {
        skipSpace();
        const QChar c = peek();
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            QJsonValue value;
            if (!parseScalar(value))
                return false;
            out = value.toString();
            return true;
        }
        out = readBare(true);
        if (out.isEmpty()) {
            fail(QStringLiteral("缺少键名"));
            return false;
        }
        return true;
    }

    bool parseScalar(QJsonValue& out)
    {
        const QChar c = peek();
        if (c == QLatin1Char('"') || c == QLatin1Char('\'')) {
            QString text;
            if (!parseString(text))
                return false;
            out = text;
            return true;
        }
        const QString bare = readBare(false);
        out = scalarFromBare(bare);
        if (bare.isEmpty()) {
            fail(QStringLiteral("缺少值"));
            return false;
        }
        return true;
    }

    bool parseString(QString& out)
    {
        const QChar quote = peek();
        advance();
        QString text;
        while (!atEnd()) {
            const QChar c = peek();
            if (c == quote) {
                advance();
                out = text;
                return true;
            }
            if (c == QLatin1Char('\\')) {
                advance();
                if (atEnd())
                    break;
                const QChar escaped = peek();
                advance();
                switch (escaped.unicode()) {
                case 'n': text += QLatin1Char('\n'); break;
                case 't': text += QLatin1Char('\t'); break;
                case 'r': text += QLatin1Char('\r'); break;
                default: text += escaped; break;
                }
                continue;
            }
            text += c;
            advance();
        }
        fail(QStringLiteral("字符串没有闭合"));
        return false;
    }

    QString readBare(bool forKey)
    {
        QString text;
        while (!atEnd()) {
            const QChar c = peek();
            if (c == QLatin1Char('\n') || c == QLatin1Char(',') ||
                c == QLatin1Char('}') || c == QLatin1Char(']') ||
                c == QLatin1Char('#'))
                break;
            if (forKey && c == QLatin1Char(':'))
                break;
            text += c;
            advance();
        }
        text = text.trimmed();
        if (!forKey && text.startsWith(QLatin1Char('-')) && text.size() > 1 &&
            text.at(1).isSpace()) {
            // "wires: - a -> b" 这种块式序列不支持, 给出明确指引
            fail(QStringLiteral("不支持块式序列('- ' 开头), 请写成 [a -> b, c -> d]"));
            return QString();
        }
        return text;
    }

    static QJsonValue scalarFromBare(const QString& text)
    {
        if (text.isEmpty())
            return QJsonValue();
        if (text == QLatin1String("true") || text == QLatin1String("True"))
            return QJsonValue(true);
        if (text == QLatin1String("false") || text == QLatin1String("False"))
            return QJsonValue(false);
        if (text == QLatin1String("null") || text == QLatin1String("~"))
            return QJsonValue(QJsonValue::Null);
        static const QRegularExpression numberPattern(
            QStringLiteral("^-?(?:\\d+(?:\\.\\d*)?|\\.\\d+)(?:[eE][-+]?\\d+)?$"));
        if (numberPattern.match(text).hasMatch()) {
            bool ok = false;
            const double number = text.toDouble(&ok);
            if (ok)
                return QJsonValue(number);
        }
        return QJsonValue(text);
    }
};

bool needsQuote(const QString& text)
{
    if (text.isEmpty())
        return true;
    if (text != text.trimmed())
        return true;
    for (const QChar c : text) {
        if (QStringLiteral("{}[],:#").contains(c))
            return true;
    }
    if (text.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0 ||
        text.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0 ||
        text.compare(QLatin1String("null"), Qt::CaseInsensitive) == 0)
        return true;
    static const QRegularExpression numberPattern(
        QStringLiteral("^-?(?:\\d+(?:\\.\\d*)?|\\.\\d+)(?:[eE][-+]?\\d+)?$"));
    return numberPattern.match(text).hasMatch();
}

QString quoted(const QString& text)
{
    if (!needsQuote(text))
        return text;
    QString escaped = text;
    escaped.replace(QLatin1Char('\\'), QLatin1String("\\\\"));
    escaped.replace(QLatin1Char('"'), QLatin1String("\\\""));
    escaped.replace(QLatin1Char('\n'), QLatin1String("\\n"));
    return QStringLiteral("\"%1\"").arg(escaped);
}

QString indentation(int depth)
{
    return QString(depth * 2, QLatin1Char(' '));
}

void writeValue(QString& out, const QJsonValue& value, int depth);

void writeScalar(QString& out, const QJsonValue& value)
{
    switch (value.type()) {
    case QJsonValue::Bool:
        out += value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
        return;
    case QJsonValue::Null:
        out += QStringLiteral("null");
        return;
    case QJsonValue::Double: {
        const double number = value.toDouble();
        const bool integral = qFuzzyCompare(number, qRound64(number) * 1.0);
        out += integral ? QString::number(static_cast<qint64>(qRound64(number)))
                        : QString::number(number, 'g', 10);
        return;
    }
    case QJsonValue::String:
        out += quoted(value.toString());
        return;
    default:
        out += QStringLiteral("null");
        return;
    }
}

bool isInlineFriendly(const QJsonValue& value)
{
    if (value.isObject()) {
        for (auto it = value.toObject().constBegin(); it != value.toObject().constEnd(); ++it) {
            if (!it.value().isString() && !it.value().isDouble() && !it.value().isBool())
                return false;
        }
        return true;
    }
    if (value.isArray()) {
        for (const auto& item : value.toArray()) {
            if (!item.isString() && !item.isDouble() && !item.isBool())
                return false;
        }
        return true;
    }
    return true;
}

void writeObject(QString& out, const QJsonObject& object, int depth)
{
    if (object.isEmpty()) {
        out += QStringLiteral("{}");
        return;
    }
    const bool inlineMode = isInlineFriendly(object) && object.size() <= 4;
    out += QStringLiteral("{");
    bool first = true;
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        if (!first)
            out += QStringLiteral(",");
        first = false;
        if (inlineMode) {
            out += QStringLiteral(" ");
        } else {
            out += QStringLiteral("\n") + indentation(depth + 1);
        }
        out += quoted(it.key()) + QStringLiteral(": ");
        writeValue(out, it.value(), depth + 1);
    }
    if (inlineMode)
        out += QStringLiteral(" ");
    else
        out += QStringLiteral("\n") + indentation(depth);
    out += QStringLiteral("}");
}

void writeArray(QString& out, const QJsonArray& array, int depth)
{
    if (array.isEmpty()) {
        out += QStringLiteral("[]");
        return;
    }
    const bool inlineMode = isInlineFriendly(array) && array.size() <= 6;
    out += QStringLiteral("[");
    for (int i = 0; i < array.size(); ++i) {
        if (i > 0)
            out += QStringLiteral(",");
        out += inlineMode ? QStringLiteral(" ")
                          : QStringLiteral("\n") + indentation(depth + 1);
        writeValue(out, array.at(i), depth + 1);
    }
    out += inlineMode ? QStringLiteral(" ")
                      : QStringLiteral("\n") + indentation(depth);
    out += QStringLiteral("]");
}

void writeValue(QString& out, const QJsonValue& value, int depth)
{
    if (value.isObject())
        writeObject(out, value.toObject(), depth);
    else if (value.isArray())
        writeArray(out, value.toArray(), depth);
    else
        writeScalar(out, value);
}

} // namespace

bool FlowSrcParser::parse(const QString& text, QJsonValue& out, QString& error)
{
    Reader reader(text);
    if (!reader.parseDocument(out)) {
        error = reader.errorString();
        return false;
    }
    return true;
}

QString FlowSrcParser::write(const QJsonValue& value)
{
    QString out;
    writeValue(out, value, 0);
    return out + QStringLiteral("\n");
}
