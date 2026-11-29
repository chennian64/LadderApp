#ifndef SVGLOADER_HPP
#define SVGLOADER_HPP
#include <QColor>
#include <QtSvg/QSvgRenderer>
#include <QtXml/QDomDocument>
#include "MVUtilGlobal.hpp"
#include <QPixmap>
class QWidget;
class MVUTIL_EXPORT SVGLoader
{
public:
    SVGLoader(const QColor& color);
    QPixmap changeColor(const QString& fileName);
    QPixmap changeColorOffset(const QString& fileName,const QPointF& offset);
    QPixmap changeColorSize(const QString& fileName,qint32 w,qint32 h);
    QByteArray changeColorContents(const QString& fileName);
    static QPixmap getPixmap(const QString& fileName,const QColor& color);
    static QPixmap getPixmapSystem(const QString& fileName);
    static QPixmap getPixmapOffset(const QString& fileName,
                                           qint32 w,qint32 h,qreal ox,
                                           qreal oy,bool c,const QColor& color);
    static QPixmap getPixmapOffsetSystem(const QString& fileName,
                                           qint32 w,qint32 h,qreal ox=0,
                                           qreal oy=0,bool c=true);
    static QByteArray getSvgFileContents(const QString& fileName,const QColor& color);
    static QByteArray getSvgFileContentsSystem(const QString& fileName);
    static void setSystemColor(const QColor& color){_sysColor=color;}
    static QColor getSystemColor(){return _sysColor;}
    // 主题切换后按控件的 svgPath 属性重新生成图标（无需重建 UI）
    static void refreshIcons(QWidget* root);
private:
    void setAttrRecur(QDomElement &elem,const QString& strattrval);
private:
    QColor _color;
    static QColor _sysColor;
};

// Colour tokens shared between the Qt-drawn window chrome and the React shell.
//
// The rail's background lives in its own token so light mode can step off pure white the way the
// dark theme already steps off its background: --aui-sidebar (dark #262626 / light #f5f5f5, on
// .aui-right-sidebar). --aui-foreground (dark #d1d3db / light #1a1a1a) is what the rail's own
// labels use. The theme sheets paint their chrome with a shade of their own (#1a1a1a / #f8fafc),
// which in the dark theme leaves the title bar one step darker than the rail it sits on top of --
// the strip reads as a separate slab instead of the top of the same window.
//
// Both the start-up path (MVisionAIAgent/main.cpp) and the runtime re-apply path
// (AIChatDialog::applyThemeSheet) must call this. Each of them does a whole-app setStyleSheet, so
// whichever runs last wins: miss one and the theme sheet silently puts its own chrome back.
namespace AIShellTheme {
    inline QString chromeSheet(bool isDark)
    {
        // Every rule is scoped under QDialog#AiShell -- the object name set on the shell's
        // MDialog in AIChatDialog::showDialog. QFrame#DialogFrame and QWidget#TitleBar are
        // generic selectors that every MDialog in the process carries (message boxes included),
        // and those windows must keep the theme sheet's own chrome. Four surfaces take the
        // token here:
        //   - the shell window's own background: it shows around the rounded frame corners,
        //   - the frame: its bg covers the theme's border hairline,
        //   - the title bar: bg and border together, or the sheet's 1px border stays a seam,
        //   - the title label: follows the rail's foreground token.
        // The theme sheet also gives the frame a 2px border + 6px radius and the title bar a
        // 1px border; scoped overrides drop them on the shell only, so the square close button
        // reaches the very top-right corner with no pale seam. Other MDialogs (message boxes)
        // keep the theme's rounded chrome.
        // These are also the places the theme's "main background" (#1a1a1a) kept showing as
        // dark bands after the rest of the shell had been unified.
        // Both values are the *sidebar's* token, not the shell's background: the title bar is
        // the top of the rail (dark #262626 = --aui-card, light #f5f5f5 = --aui-sidebar), so the
        // chrome and the rail read as one column against the lighter/darker editor area.
        return QStringLiteral("QDialog#AiShell{background-color:%1;border-radius:0;}"
                              "QDialog#AiShell QFrame#DialogFrame{background-color:%1;border-color:%1;border:0;border-radius:0;}"
                              "QDialog#AiShell QWidget#TitleBar{background-color:%1;border-color:%1;border:0;}"
                              "QDialog#AiShell QLabel#titleLabel{color:%2;}")
            .arg(isDark ? QStringLiteral("#262626") : QStringLiteral("#f5f5f5"),
                 isDark ? QStringLiteral("#d1d3db") : QStringLiteral("#1a1a1a"));
    }
    // The SVG system colour for the dark themes is #d1d3db rather than pure white so that the
    // Qt-rendered icons match the rail's own icons. Every "is this a dark icon colour" test in the
    // tree compares .value() > 100, which #d1d3db (211) passes exactly like white.
    inline QColor iconColor(bool isDark)
    {
        return QColor(isDark ? QStringLiteral("#d1d3db") : QStringLiteral("#1a1a1a"));
    }
}

#endif // SVGLOADER_HPP
