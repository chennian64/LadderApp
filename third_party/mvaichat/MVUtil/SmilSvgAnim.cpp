#include "SmilSvgAnim.hpp"

#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QSvgRenderer>
#include <QVector>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>

namespace {

QString num(double v)
{
    QString s = QString::number(v, 'f', 2);
    while (s.endsWith(QLatin1Char('0'))) s.chop(1);
    if (s.endsWith(QLatin1Char('.'))) s.chop(1);
    return s;
}

struct SmilAnim {
    enum Kind { Attr, Translate, Rotate, Scale, Motion } kind = Attr;
    QString attr;                 // Attr：改写属性名；Motion：解析期暂存 mpath 的 id
    QList<QVector<double>> values;
    QList<double> keyTimes;
    QList<double> keyPoints;
    QPainterPath motionPath;
    double durMs = 0;
    double beginMs = 0;
    double auxLen = -1;           // Attr(stroke-dashoffset)：路径实长（pathLength 写入式转换用）
    bool discrete = false;
};

struct SmilNode {
    QString name; // 空串 = 文档根
    QList<QPair<QString, QString>> attrs;
    QString text;
    QList<SmilAnim> anims;
    QList<SmilNode> children;
};

double parseClock(const QString& s) // "6s" / "0.48s" / "900ms" / "-12s"
{
    const QString v = s.trimmed();
    if (v.endsWith(QLatin1String("ms"))) return v.left(v.size() - 2).toDouble();
    if (v.endsWith(QLatin1Char('s'))) return v.left(v.size() - 1).toDouble() * 1000.0;
    return v.toDouble() * 1000.0;
}

QVector<double> parseTuple(const QString& s)
{
    QVector<double> out;
    const auto parts = s.split(QRegularExpression(QStringLiteral("[\\s,]+")), Qt::SkipEmptyParts);
    for (const QString& tok : parts)
        out.append(tok.toDouble());
    return out;
}

SmilAnim animFromAttrs(const QXmlStreamAttributes& at, SmilAnim::Kind kind)
{
    SmilAnim a;
    a.kind = kind;
    a.attr = at.value(QStringLiteral("attributeName")).toString();
    a.durMs = parseClock(at.value(QStringLiteral("dur")).toString());
    if (at.hasAttribute(QStringLiteral("begin")))
        a.beginMs = parseClock(at.value(QStringLiteral("begin")).toString());
    a.discrete = at.value(QStringLiteral("calcMode")) == QLatin1String("discrete");
    const auto values = at.value(QStringLiteral("values")).toString()
                            .split(QLatin1Char(';'), Qt::SkipEmptyParts);
    for (const QString& v : values)
        a.values.append(parseTuple(v));
    if (a.values.isEmpty() && at.hasAttribute(QStringLiteral("from"))
        && at.hasAttribute(QStringLiteral("to"))) { // from/to 简写等价于 values="from;to"
        a.values.append(parseTuple(at.value(QStringLiteral("from")).toString()));
        a.values.append(parseTuple(at.value(QStringLiteral("to")).toString()));
    }
    if (at.hasAttribute(QStringLiteral("keyTimes"))) {
        const auto kts = at.value(QStringLiteral("keyTimes")).toString()
                             .split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (const QString& v : kts)
            a.keyTimes.append(v.toDouble());
    }
    if (at.hasAttribute(QStringLiteral("keyPoints"))) {
        const auto kps = at.value(QStringLiteral("keyPoints")).toString()
                             .split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (const QString& v : kps)
            a.keyPoints.append(v.toDouble());
    }
    return a;
}

// 迷你 SVG path 解析（M/L/H/V/C/Q/Z，绝对/相对），供 animateMotion 的 mpath 取点
QPainterPath pathFromData(const QString& d)
{
    QPainterPath path;
    int i = 0;
    const int len = d.size();
    auto skipSep = [&]() { while (i < len && (d[i].isSpace() || d[i] == QLatin1Char(','))) ++i; };
    auto readNum = [&]() {
        skipSep();
        const int start = i;
        if (i < len && (d[i] == QLatin1Char('-') || d[i] == QLatin1Char('+'))) ++i;
        while (i < len && (d[i].isDigit() || d[i] == QLatin1Char('.'))) ++i;
        if (i < len && (d[i] == QLatin1Char('e') || d[i] == QLatin1Char('E'))) {
            ++i;
            if (i < len && (d[i] == QLatin1Char('-') || d[i] == QLatin1Char('+'))) ++i;
            while (i < len && d[i].isDigit()) ++i;
        }
        return d.mid(start, i - start).toDouble();
    };
    QChar cmd;
    QPointF cur;
    while (i < len) {
        skipSep();
        if (i >= len)
            break;
        if (d[i].isLetter()) {
            cmd = d[i];
            ++i;
            if (cmd.toUpper() == QLatin1Char('Z')) {
                path.closeSubpath();
                continue;
            }
        }
        const bool rel = cmd.isLower();
        auto readPoint = [&]() {
            const double x = readNum(); // 顺序求值，不可直接塞进 QPointF 构造（参数求值顺序未定）
            const double y = readNum();
            return rel ? cur + QPointF(x, y) : QPointF(x, y);
        };
        switch (cmd.toUpper().toLatin1()) {
        case 'M':
            cur = readPoint();
            path.moveTo(cur);
            cmd = rel ? QLatin1Char('l') : QLatin1Char('L'); // 后续坐标隐式 LineTo
            break;
        case 'L':
            cur = readPoint();
            path.lineTo(cur);
            break;
        case 'H': {
            double x = readNum();
            if (rel) x += cur.x();
            cur.setX(x);
            path.lineTo(cur);
            break;
        }
        case 'V': {
            double y = readNum();
            if (rel) y += cur.y();
            cur.setY(y);
            path.lineTo(cur);
            break;
        }
        case 'C': {
            const QPointF c1 = readPoint(), c2 = readPoint(), pt = readPoint();
            path.cubicTo(c1, c2, pt);
            cur = pt;
            break;
        }
        case 'Q': {
            const QPointF c = readPoint(), pt = readPoint();
            path.quadTo(c, pt);
            cur = pt;
            break;
        }
        default: // 不支持的命令：跳到下一个命令字母，避免死循环
            while (i < len && !d[i].isLetter()) ++i;
            break;
        }
    }
    return path;
}

// QtSvg 的 <style> 与 stroke-dasharray 表现属性共存时会整元素丢失，且不支持
// pathLength 归一化；解析期把 CSS 规则烘焙为内联表现属性，绕开这两个坑。
struct CssRule {
    QString sel;
    bool isClass = false;
    QMap<QString, QString> decls;
};

QList<CssRule> parseCss(const QString& css, QString& svgColor)
{
    QList<CssRule> rules;
    const QRegularExpression re(QStringLiteral("([^{}]+)\\{([^{}]*)\\}"));
    auto it = re.globalMatch(css);
    while (it.hasNext()) {
        const auto m = it.next();
        QMap<QString, QString> decls;
        const auto declParts = m.captured(2).split(QLatin1Char(';'), Qt::SkipEmptyParts);
        for (const QString& d : declParts) {
            const int c = d.indexOf(QLatin1Char(':'));
            if (c > 0)
                decls.insert(d.left(c).trimmed(), d.mid(c + 1).trimmed());
        }
        const auto selParts = m.captured(1).split(QLatin1Char(','), Qt::SkipEmptyParts);
        for (const QString& s0 : selParts) {
            const QString s = s0.trimmed();
            if (s.isEmpty())
                continue;
            CssRule r;
            r.isClass = s.startsWith(QLatin1Char('.'));
            r.sel = r.isClass ? s.mid(1) : s;
            r.decls = decls;
            rules.append(r);
        }
    }
    for (const CssRule& r : rules)
        if (!r.isClass && r.sel == QLatin1String("svg") && r.decls.contains(QStringLiteral("color")))
            svgColor = r.decls.value(QStringLiteral("color"));
    return rules;
}

void bakeNode(SmilNode& n, const QList<CssRule>& rules, const QString& color)
{
    if (!n.name.isEmpty()) {
        QStringList classes;
        QList<QPair<QString, QString>> merged;
        for (const auto& at : n.attrs) {
            if (at.first == QLatin1String("class"))
                classes = at.second.split(QLatin1Char(' '), Qt::SkipEmptyParts);
            else
                merged.append(at);
        }
        // CSS 覆盖同名表现属性（规范优先级）；currentColor 用 svg{color} 解析
        auto setProp = [&](const QString& k, QString v) {
            if (v == QLatin1String("currentColor"))
                v = color;
            for (auto& p : merged)
                if (p.first == k) { p.second = v; return; }
            merged.append({ k, v });
        };
        for (const CssRule& r : rules)
            if (!r.isClass && r.sel == n.name)
                for (auto dit = r.decls.begin(); dit != r.decls.end(); ++dit)
                    setProp(dit.key(), dit.value());
        for (const CssRule& r : rules)
            if (r.isClass && classes.contains(r.sel))
                for (auto dit = r.decls.begin(); dit != r.decls.end(); ++dit)
                    setProp(dit.key(), dit.value());
        // pathLength 写入式：记录路径实长，dash 三属性改由序列化时按实长输出
        QString d;
        bool hasPathLength = false;
        for (const auto& at : merged) {
            if (at.first == QLatin1String("d")) d = at.second;
            if (at.first == QLatin1String("pathLength")) hasPathLength = true;
        }
        if (hasPathLength) {
            for (SmilAnim& a : n.anims) {
                if (a.kind == SmilAnim::Attr && a.attr == QLatin1String("stroke-dashoffset")) {
                    const double len = pathFromData(d).length();
                    if (len > 0.0) {
                        a.auxLen = len;
                        merged.erase(std::remove_if(merged.begin(), merged.end(), [](const auto& at) {
                            return at.first == QLatin1String("pathLength")
                                   || at.first == QLatin1String("stroke-dasharray")
                                   || at.first == QLatin1String("stroke-dashoffset");
                        }), merged.end());
                    }
                    break;
                }
            }
        }
        n.attrs = merged;
    }
    for (SmilNode& c : n.children)
        bakeNode(c, rules, color);
}

void resolveMotions(SmilNode& n, const QHash<QString, QString>& paths)
{
    for (SmilAnim& a : n.anims)
        if (a.kind == SmilAnim::Motion)
            a.motionPath = pathFromData(paths.value(a.attr));
    for (SmilNode& c : n.children)
        resolveMotions(c, paths);
}

struct SceneDoc {
    SmilNode root;
    QHash<QString, QString> pathById; // path 元素 id → d（供 animateMotion 的 mpath 引用）
    QString cssText;                  // <style> 内容（解析期烘焙成表现属性，不进序列化）
    QRectF viewBox;
    QSize size;
};

SceneDoc parseScene(const QByteArray& xml)
{
    SceneDoc doc;
    QXmlStreamReader r(xml);
    QList<SmilNode*> stack{ &doc.root };
    while (!r.atEnd()) {
        switch (r.readNext()) {
        case QXmlStreamReader::StartElement: {
            const QString name = r.name().toString();
            if (name == QLatin1String("animate") || name == QLatin1String("animateTransform")) {
                SmilAnim::Kind kind = SmilAnim::Attr;
                if (name == QLatin1String("animateTransform")) {
                    const QString type = r.attributes().value(QStringLiteral("type")).toString();
                    kind = type == QLatin1String("rotate") ? SmilAnim::Rotate
                         : type == QLatin1String("scale") ? SmilAnim::Scale
                                                          : SmilAnim::Translate;
                }
                SmilAnim a = animFromAttrs(r.attributes(), kind);
                if (a.durMs > 0 && a.values.size() >= 2)
                    stack.last()->anims.append(a);
                r.skipCurrentElement();
                break;
            }
            if (name == QLatin1String("animateMotion")) {
                SmilAnim a = animFromAttrs(r.attributes(), SmilAnim::Motion);
                QString href;
                while (!r.atEnd()) {
                    const auto tt = r.readNext();
                    if (tt == QXmlStreamReader::StartElement) {
                        if (r.name() == QLatin1String("mpath"))
                            href = r.attributes().value(QStringLiteral("href")).toString();
                        r.skipCurrentElement();
                    } else if (tt == QXmlStreamReader::EndElement
                               && r.name() == QLatin1String("animateMotion")) {
                        break;
                    }
                }
                a.attr = href.startsWith(QLatin1Char('#')) ? href.mid(1) : href;
                if (a.keyPoints.isEmpty())
                    a.keyPoints << 0.0 << 1.0; // 缺省沿路径匀速跑完
                if (a.durMs > 0 && !a.attr.isEmpty())
                    stack.last()->anims.append(a);
                break;
            }
            SmilNode node;
            node.name = name;
            QString id, pathData;
            const auto atts = r.attributes();
            for (const QXmlStreamAttribute& at : atts) {
                // QtSvg 6.9 会解析 filter 属性但既不做模糊又让绘制慢约 50 倍，直接丢弃
                if (at.name() == QLatin1String("filter"))
                    continue;
                node.attrs.append({ at.qualifiedName().toString(), at.value().toString() });
                if (at.name() == QLatin1String("id")) id = at.value().toString();
                if (at.name() == QLatin1String("d")) pathData = at.value().toString();
            }
            if (name == QLatin1String("svg") && doc.viewBox.isNull()) {
                doc.viewBox = QRectF(0, 0, 0, 0);
                const QString vb = atts.value(QStringLiteral("viewBox")).toString();
                if (!vb.isEmpty()) {
                    const QVector<double> v = parseTuple(vb);
                    if (v.size() == 4)
                        doc.viewBox = QRectF(v[0], v[1], v[2], v[3]);
                }
                const double w = atts.value(QStringLiteral("width")).toString().toDouble();
                const double h = atts.value(QStringLiteral("height")).toString().toDouble();
                if (w > 0 && h > 0)
                    doc.size = QSize(qRound(w), qRound(h));
            }
            if (name == QLatin1String("path") && !id.isEmpty() && !pathData.isEmpty())
                doc.pathById.insert(id, pathData);
            stack.last()->children.append(node);
            stack.append(&stack.last()->children.last());
            break;
        }
        case QXmlStreamReader::Characters:
            stack.last()->text += r.text().toString();
            break;
        case QXmlStreamReader::EndElement: {
            SmilNode* done = stack.last();
            stack.removeLast();
            // <style> 不进入节点树：内容收进 cssText，解析完烘焙为表现属性
            if (done->name == QLatin1String("style") && !stack.isEmpty()
                && !stack.last()->children.isEmpty()) {
                doc.cssText += done->text;
                stack.last()->children.removeLast();
            }
            break;
        }
        default:
            break;
        }
    }
    QString svgColor;
    const QList<CssRule> rules = parseCss(doc.cssText, svgColor);
    bakeNode(doc.root, rules, svgColor);
    resolveMotions(doc.root, doc.pathById);
    return doc;
}

QVector<double> evalAnim(const SmilAnim& a, double t)
{
    const bool motion = a.kind == SmilAnim::Motion;
    const int n = motion ? a.keyPoints.size() : a.values.size();
    if (n == 0 || a.durMs <= 0)
        return {};
    const double local = t - a.beginMs;
    const double p = local <= 0 ? 0.0 : std::fmod(local, a.durMs) / a.durMs;
    QList<double> kt = a.keyTimes;
    if (kt.size() != n) {
        kt.clear();
        for (int i = 0; i < n; ++i)
            kt.append(n > 1 ? double(i) / (n - 1) : 0.0);
    }
    int i = 0;
    while (i + 1 < n && p >= kt[i + 1]) ++i;
    if (i + 1 >= n)
        return motion ? QVector<double>{ a.keyPoints.last() } : a.values.last();
    if (a.discrete)
        return motion ? QVector<double>{ a.keyPoints[i] } : a.values[i];
    const double span = kt[i + 1] - kt[i];
    const double f = span > 0 ? (p - kt[i]) / span : 0.0;
    if (motion)
        return { a.keyPoints[i] + f * (a.keyPoints[i + 1] - a.keyPoints[i]) };
    QVector<double> out = a.values[i];
    const QVector<double>& next = a.values[i + 1];
    for (int k = 0; k < out.size() && k < next.size(); ++k)
        out[k] += f * (next[k] - out[k]);
    return out;
}

void appendAttr(QString& out, const QString& name, const QString& value)
{
    QString v = value; // 属性值里可能来自 CSS（如 font-family 带引号），必须转义
    v.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    v.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    v.replace(QLatin1Char('"'), QStringLiteral("&quot;"));
    out += QLatin1Char(' ') + name + QStringLiteral("=\"") + v + QLatin1Char('"');
}

void serializeNode(const SmilNode& n, double t, QString& out)
{
    if (n.name.isEmpty()) { // 文档根
        for (const SmilNode& c : n.children)
            serializeNode(c, t, out);
        return;
    }
    out += QLatin1Char('<') + n.name;
    for (const auto& at : n.attrs) {
        bool overridden = false;
        for (const SmilAnim& a : n.anims) {
            if (a.kind == SmilAnim::Attr ? (a.attr == at.first)
                                         : (at.first == QLatin1String("transform"))) {
                overridden = true;
                break;
            }
        }
        if (!overridden) appendAttr(out, at.first, at.second);
    }
    // QXmlStreamReader 不暴露 xmlns 声明，补回保证 QSvgRenderer 正常解析
    if (n.name == QLatin1String("svg")) {
        appendAttr(out, QStringLiteral("xmlns"), QStringLiteral("http://www.w3.org/2000/svg"));
        appendAttr(out, QStringLiteral("xmlns:xlink"), QStringLiteral("http://www.w3.org/1999/xlink"));
    }
    for (const SmilAnim& a : n.anims) {
        const QVector<double> v = evalAnim(a, t);
        if (v.isEmpty()) continue;
        switch (a.kind) {
        case SmilAnim::Attr: {
            if (a.auxLen > 0.0 && a.attr == QLatin1String("stroke-dashoffset")) {
                // pathLength 写入式 → 实长 dasharray（QtSvg 不认 pathLength 归一化）
                const double visible = (1.0 - v.value(0)) * a.auxLen;
                if (visible >= a.auxLen - 0.01)
                    break; // 全画出：无 dash 属性即为实线
                if (visible <= 0.01) {
                    appendAttr(out, QStringLiteral("opacity"), QStringLiteral("0"));
                    break;
                }
                appendAttr(out, QStringLiteral("stroke-dasharray"),
                           num(visible) + QStringLiteral(" ") + num(a.auxLen + 1.0));
                break;
            }
            QString val;
            for (double d : v) {
                if (!val.isEmpty()) val += QLatin1Char(' ');
                val += num(d);
            }
            appendAttr(out, a.attr, val);
            break;
        }
        case SmilAnim::Translate:
            appendAttr(out, QStringLiteral("transform"),
                       QStringLiteral("translate(%1 %2)").arg(num(v.value(0)), num(v.value(1))));
            break;
        case SmilAnim::Rotate:
            appendAttr(out, QStringLiteral("transform"),
                       v.size() >= 3
                           ? QStringLiteral("rotate(%1 %2 %3)").arg(num(v[0]), num(v[1]), num(v[2]))
                           : QStringLiteral("rotate(%1)").arg(num(v.value(0))));
            break;
        case SmilAnim::Scale:
            appendAttr(out, QStringLiteral("transform"),
                       v.size() >= 2 ? QStringLiteral("scale(%1 %2)").arg(num(v[0]), num(v[1]))
                                     : QStringLiteral("scale(%1)").arg(num(v.value(0))));
            break;
        case SmilAnim::Motion: {
            const QPointF pt = a.motionPath.pointAtPercent(qBound(0.0, v[0], 1.0));
            appendAttr(out, QStringLiteral("transform"),
                       QStringLiteral("translate(%1 %2)").arg(num(pt.x()), num(pt.y())));
            break;
        }
        }
    }
    if (n.children.isEmpty() && n.text.trimmed().isEmpty()) {
        out += QStringLiteral("/>");
        return;
    }
    out += QLatin1Char('>');
    QString esc = n.text;
    esc.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    esc.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    esc.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    out += esc;
    for (const SmilNode& c : n.children)
        serializeNode(c, t, out);
    out += QStringLiteral("</") + n.name + QLatin1Char('>');
}

} // namespace

struct SmilSvgAnim::Impl {
    SceneDoc doc;
    bool valid = false;
};

SmilSvgAnim::SmilSvgAnim() : d(new Impl) {}

SmilSvgAnim::~SmilSvgAnim() = default;

bool SmilSvgAnim::load(const QByteArray& xml)
{
    d->doc = parseScene(xml);
    d->valid = !d->doc.root.children.isEmpty() && d->doc.root.children.first().name == QLatin1String("svg");
    return d->valid;
}

bool SmilSvgAnim::isValid() const
{
    return d->valid;
}

QSize SmilSvgAnim::defaultSize() const
{
    if (!d->doc.size.isEmpty())
        return d->doc.size;
    if (d->doc.viewBox.isValid())
        return d->doc.viewBox.size().toSize();
    return QSize(640, 480);
}

QRectF SmilSvgAnim::viewBox() const
{
    if (d->doc.viewBox.isValid())
        return d->doc.viewBox;
    return QRectF(QPointF(0, 0), QSizeF(defaultSize()));
}

void SmilSvgAnim::render(QPainter* painter, const QRectF& target, double tMs) const
{
    if (!d->valid || !painter || target.isEmpty())
        return;
    QString xml;
    xml.reserve(24576);
    serializeNode(d->doc.root, tMs, xml);
    QSvgRenderer renderer(xml.toUtf8());
    if (!renderer.isValid())
        return;
    renderer.render(painter, target);
}

QPixmap SmilSvgAnim::renderPixmap(const QSize& pixelSize, qreal dpr, double tMs) const
{
    QPixmap pm(pixelSize);
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    render(&p, QRectF(QPointF(0, 0), QSizeF(pixelSize.width() / dpr, pixelSize.height() / dpr)), tMs);
    p.end();
    return pm;
}
