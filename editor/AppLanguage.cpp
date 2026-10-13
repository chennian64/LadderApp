// 界面语言中枢实现。见 AppLanguage.h。
//
// 双文件口径（编辑器统管，梯形图库自带的老 LoadLang/cn.qm 保持原样、实际休眠）：
//   zh 模式 → :/i18n/app_zh_CN.qm（英文源串 → 中文：ldmicro 老串迁移 + 编辑器英文源补充）
//   en 模式 → :/i18n/app_en.qm   （全项目中文源串 → 英文）
// 两种模式都只装一个翻译器：源语言那一半不经翻译、原样显示，正是目标语言。
#include "AppLanguage.h"

#include <QCoreApplication>
#include <QLocale>
#include <QSettings>
#include <QTranslator>

namespace ladderapp {

namespace {

QTranslator& AppTranslator()
{
    // 生命周期 = 进程：installTranslator 不接管所有权，必须静态持有。
    static QTranslator translator;
    return translator;
}

bool g_installed = false;
QString g_loadedPath;   // 首次装载的 qm 路径（重复调用仍可报告）

QString PrefCode(UiLanguage pref)
{
    switch (pref) {
    case UiLanguage::Chinese: return QStringLiteral("zh");
    case UiLanguage::English: return QStringLiteral("en");
    case UiLanguage::Auto:
    default: return QStringLiteral("auto");
    }
}

} // namespace

QString UiLanguagePrefCode()
{
    return PrefCode(UiLanguagePref());
}

UiLanguage UiLanguagePrefFromCode(const QString& code)
{
    const QString c = code.trimmed().toLower();
    if (c == QLatin1String("en") || c == QLatin1String("english"))
        return UiLanguage::English;
    if (c == QLatin1String("zh") || c.startsWith(QLatin1String("zh")))
        return UiLanguage::Chinese;
    return UiLanguage::Auto;
}

UiLanguage UiLanguagePref()
{
    // 键 ui/language 与 ui/displayRadix 同库（org LadderApp / app LadderEditor）。
    const QString code =
        QSettings().value(QStringLiteral("ui/language"), QStringLiteral("auto")).toString();
    return UiLanguagePrefFromCode(code);
}

void SetUiLanguagePref(UiLanguage pref)
{
    QSettings().setValue(QStringLiteral("ui/language"), PrefCode(pref));
}

QString ResolveLanguageCode(UiLanguage pref)
{
    if (pref == UiLanguage::Chinese) return QStringLiteral("zh");
    if (pref == UiLanguage::English) return QStringLiteral("en");
    // Auto：跟随系统界面语言。只出简体中文一份，zh*（含 zh_TW 等）统一落 zh。
    return QLocale::system().name().startsWith(QLatin1String("zh")) ? QStringLiteral("zh")
                                                                    : QStringLiteral("en");
}

QString ResolvedLanguageCode()
{
    return ResolveLanguageCode(UiLanguagePref());
}

QString InstallAppTranslators()
{
    if (g_installed) return g_loadedPath;
    const QString path = ResolvedLanguageCode() == QLatin1String("zh")
                             ? QStringLiteral(":/i18n/app_zh_CN.qm")
                             : QStringLiteral(":/i18n/app_en.qm");
    if (!AppTranslator().load(path)) return {};
    QCoreApplication::installTranslator(&AppTranslator());
    g_installed = true;
    g_loadedPath = path;
    return path;
}

} // namespace ladderapp
