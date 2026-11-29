#include "SvgLoader.hpp"
#include <QtXml/QDomElement>
#include <QFile>
#include <QPixmap>
#include <QPainter>
#include <QIcon>
#include <QWidget>
#include <QAbstractButton>
#include <QLabel>
#include <QAction>
#include <QMenu>
#include <QToolBar>
#include <QMenuBar>
#include <QHash>
#include <QMutex>
QColor SVGLoader::_sysColor;
SVGLoader::SVGLoader(const QColor& c):
    _color(c)
{
}
void SVGLoader::setAttrRecur(QDomElement &elem, const QString& strattrval)
{
    auto tagName=elem.tagName();
    if (tagName=="path"||tagName=="polygon"||tagName=="circle"||
            tagName=="ellipse"||tagName=="rect"||tagName=="line"||tagName=="polyline"){
        if(!elem.hasAttribute("class")||elem.hasAttribute("fill"))
            elem.setAttribute("fill",strattrval);
        if(elem.hasAttribute("stroke"))
            elem.setAttribute("stroke",strattrval);
    }
    if(tagName=="text")
        elem.setAttribute("fill",strattrval);
    if(tagName=="style"){
        if(elem.hasChildNodes()){
            auto txtNode=elem.childNodes().at(0).toText();
            auto et=txtNode.toText();
            auto txt=et.data();
            auto ntxt=txt.replace("stroke:#000000",QString("stroke:%1").arg(strattrval));
            ntxt=ntxt.replace("stroke:#000",QString("stroke:%1").arg(strattrval));
            ntxt=ntxt.replace("fill:#000000",QString("fill:%1").arg(strattrval));
            ntxt=ntxt.replace("fill:#000",QString("fill:%1").arg(strattrval));
            et.setData(ntxt);
        }
    }
    auto cNodes=elem.childNodes();
    for (qint32 i=0;i<cNodes.count();i++){
        auto cNode=cNodes.at(i);
        if (!cNode.isElement())
            continue;
        auto elemNext=cNode.toElement();
        setAttrRecur(elemNext,strattrval);
    }
}
QByteArray SVGLoader::changeColorContents(const QString& fileName)
{
    // (颜色,文件) → 换色后 SVG 字节缓存。QDomDocument 全量解析 + setAttrRecur
    // 递归改属性是启动段主线程停顿的大头（每图标 1~3ms，几十个图标累计 ~0.6s），
    // 同一图标会被多个界面重复请求，缓存后仅首次真实解析。key 带颜色：主题切换
    // （setSystemColor 换色）自动 miss 重算；SVG 走 Qt 资源系统只读，无失效问题。
    static QMutex mutex;
    QMutexLocker lock(&mutex);
    static QHash<QString, QByteArray> cache;
    const QString key = _color.name(QColor::HexArgb) + QLatin1Char('|') + fileName;
    auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return it.value();
    QFile file(fileName);
    if(!file.open(QIODevice::ReadOnly))
        return QByteArray();
    QByteArray baData=file.readAll();
    file.close();
    QDomDocument doc;
    doc.setContent(baData);
    auto delem=doc.documentElement();
    setAttrRecur(delem,_color.name());
    const QByteArray out = doc.toByteArray();
    cache.insert(key, out);
    return out;
}
QPixmap SVGLoader::changeColor(const QString& fileName)
{
    QSvgRenderer svgRenderer(changeColorContents(fileName));
    QPixmap pix(svgRenderer.defaultSize());
    pix.fill(Qt::transparent);
    QPainter pixPainter(&pix);
    svgRenderer.render(&pixPainter);
    return pix;
}
QPixmap SVGLoader::changeColorOffset(const QString& fileName,const QPointF& offset)
{
    QSvgRenderer svgRenderer(changeColorContents(fileName));
    QRect vb=svgRenderer.viewBox();
    auto w=vb.width();
    auto h=vb.height();
    vb.setX(vb.x()+offset.x()*w);
    vb.setY(vb.y()+offset.y()*h);
    svgRenderer.setViewBox(vb);
    QPixmap pix(vb.size());
    pix.fill(Qt::transparent);
    QPainter pixPainter(&pix);
    svgRenderer.render(&pixPainter);
    return pix;
}
QPixmap SVGLoader::changeColorSize(const QString& fileName,qint32 w,qint32 h)
{
    QSvgRenderer svgRenderer(changeColorContents(fileName));
    QPixmap pix(QSize(w,h));
    pix.fill(Qt::transparent);
    QPainter pixPainter(&pix);
    svgRenderer.render(&pixPainter);
    return pix;
}
QPixmap SVGLoader::getPixmap(const QString& fileName,const QColor& color)
{
    // (颜色,文件) → 最终位图缓存：省掉同图标的 QSvgRenderer 重复解析与光栅化。
    // QPixmap 隐式共享，调用方仅 setIcon/setPixmap 不改内容，共享安全。
    static QMutex mutex;
    QMutexLocker lock(&mutex);
    static QHash<QString, QPixmap> cache;
    const QString key = color.name(QColor::HexArgb) + QLatin1Char('|') + fileName;
    auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return it.value();
    SVGLoader loader(color);
    QPixmap pix = loader.changeColor(fileName);
    cache.insert(key, pix);
    return pix;
}
QPixmap SVGLoader::getPixmapSystem(const QString& fileName)
{
    return getPixmap(fileName,_sysColor);
}
QPixmap SVGLoader::getPixmapOffset(const QString& fileName,
                                           qint32 w,qint32 h,
                                           qreal ox,qreal oy,
                                           bool c,const QColor& color)
{
    QColor cc;
    if(c)
        cc=color;
    else
        cc=_sysColor;
    // (颜色,文件,偏移,尺寸) → 最终位图缓存，与 getPixmap 同口径：
    // changeColorContents 的字节缓存只省掉 DOM 解析，QSvgRenderer 的解析与
    // 光栅化仍在每次调用里，工具导航器一次重建要渲几百个图标，累积成可见卡顿。
    static QMutex mutex;
    QMutexLocker lock(&mutex);
    static QHash<QString, QPixmap> cache;
    const QString key = cc.name(QColor::HexArgb) + QLatin1Char('|')
        + QString::number(ox) + QLatin1Char(',') + QString::number(oy) + QLatin1Char('|')
        + QString::number(w) + QLatin1Char('x') + QString::number(h) + QLatin1Char('|')
        + fileName;
    auto it = cache.constFind(key);
    if (it != cache.constEnd())
        return it.value();
    SVGLoader loader(cc);
    auto pixmap=loader.changeColorOffset(fileName,QPointF(ox,oy));
    QPixmap pix=QIcon(pixmap).pixmap(w,h);
    cache.insert(key, pix);
    return pix;
}
QPixmap SVGLoader::getPixmapOffsetSystem(const QString& fileName,
                                   qint32 w,qint32 h,
                                   qreal ox,qreal oy,
                                   bool c)
{
    return getPixmapOffset(fileName,w,h,ox,oy,c,_sysColor);
}
QByteArray SVGLoader::getSvgFileContents(const QString& fileName,const QColor& color)
{
    SVGLoader loader(color);
    return loader.changeColorContents(fileName);
}
QByteArray SVGLoader::getSvgFileContentsSystem(const QString& fileName)
{
    return getSvgFileContents(fileName,_sysColor);
}

// 主题切换后重刷图标：遍历 root 及其子控件，把带 svgPath 属性的 QAbstractButton
// 用当前系统色重新生成图标。比照每个按钮逐个重建 UI 更省事，覆盖文件树工具栏等场景。
void SVGLoader::refreshIcons(QWidget* root)
{
    const auto refrAction = [](QAction* a) {
        const QString path = a->property("svgPath").toString();
        if (!path.isEmpty()) a->setIcon(QIcon(getPixmapSystem(path)));
    };
    const auto apply = [&refrAction](QObject* o) {
        auto* w = qobject_cast<QWidget*>(o);
        if (!w) return;
        const QString path = w->property("svgPath").toString();
        if (!path.isEmpty()) {
            if (auto* btn = qobject_cast<QAbstractButton*>(w))
                btn->setIcon(QIcon(getPixmapSystem(path)));
            else if (auto* lbl = qobject_cast<QLabel*>(w))
                lbl->setPixmap(getPixmapSystem(path));
        }
        if (auto* tb = qobject_cast<QToolBar*>(w))
            for (QAction* a : tb->actions()) refrAction(a);
        else if (auto* m = qobject_cast<QMenu*>(w))
            for (QAction* a : m->actions()) refrAction(a);
        else if (auto* mb = qobject_cast<QMenuBar*>(w))
            for (QAction* a : mb->actions()) refrAction(a);
    };
    if (!root) return;
    apply(root);
    for (QWidget* w : root->findChildren<QWidget*>(QString(), Qt::FindChildrenRecursively))
        apply(w);
}
