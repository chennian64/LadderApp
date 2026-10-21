// 编辑器环境设置中枢实现。见 EditorSettings.h。
#include "EditorSettings.h"

#include <QFontDatabase>
#include <QFontMetrics>
#include <QMap>
#include <QObject>
#include <QPlainTextEdit>
#include <QSettings>
#include <QVariant>

#include <set>

namespace ladderapp {

int TokenRoleCount()
{
    return 8;
}

QString TokenRoleName(TokenRole r)
{
    switch (r) {
    case TokenRole::Keyword:  return QObject::tr("关键字");
    case TokenRole::Type:     return QObject::tr("数据类型");
    case TokenRole::Number:   return QObject::tr("数字");
    case TokenRole::Comment:  return QObject::tr("注释");
    case TokenRole::String:   return QObject::tr("字符串");
    case TokenRole::Operator: return QObject::tr("运算符");
    case TokenRole::Label:    return QObject::tr("标签（IL）");
    case TokenRole::Error:    return QObject::tr("未声明变量");
    }
    return {};
}

namespace EditorSettings {

namespace {

constexpr int kRoleCount = 8;

// ---- 画布组角色表：默认值 = 改造前各画布硬编码的现值 ----
struct CanvasRoleDef {
    const char* key;    // 持久化键片段（editor/canvas/<组>/<深浅>/<key>）
    const char* name;   // 中文名（选项页行标签）
    QColor dark;
    QColor light;
};

const CanvasRoleDef kLdRoles[] = {
    // 与 third_party/ladder/draw.cpp SetSyntaxHighlightingColours 的两套静态
    // 方案一致（那边是 ladder 独立使用时的兜底；编辑器嵌入后总是由这里推送）
    {"bg",        QT_TRANSLATE_NOOP("QObject", "背景"),       QColor(24, 24, 24),      QColor(255, 255, 255)},
    {"def",       QT_TRANSLATE_NOOP("QObject", "文字/连线"),   QColor(236, 236, 236),   QColor(0, 0, 0)},
    {"selected",  QT_TRANSLATE_NOOP("QObject", "选择"),       QColor(90, 180, 250),    QColor(0, 120, 212)},
    {"bus",       QT_TRANSLATE_NOOP("QObject", "母线"),       QColor(200, 200, 200),   QColor(0, 0, 0)},
    {"name",      QT_TRANSLATE_NOOP("QObject", "元件名"),     QColor(222, 140, 230),   QColor(189, 90, 197)},
    {"comment",   QT_TRANSLATE_NOOP("QObject", "注释"),       QColor(80, 200, 200),    QColor(0, 128, 128)},
    {"lit",       QT_TRANSLATE_NOOP("QObject", "数字"),       QColor(255, 140, 140),   QColor(255, 160, 160)},
    {"rungNum",   QT_TRANSLATE_NOOP("QObject", "梯级号"),     QColor(150, 150, 150),   QColor(130, 130, 130)},
    {"boxFill",   QT_TRANSLATE_NOOP("QObject", "指令盒填充"),  QColor(43, 52, 68),      QColor(0xe9, 0xef, 0xf8)},
    {"boxBorder", QT_TRANSLATE_NOOP("QObject", "指令盒边框"),  QColor(122, 142, 172),   QColor(0x60, 0x76, 0x95)},
    {"simOn",     QT_TRANSLATE_NOOP("QObject", "仿真通电"),    QColor(86, 156, 255),    QColor(0, 0, 255)},
    {"simOff",    QT_TRANSLATE_NOOP("QObject", "仿真断电"),    QColor(110, 110, 110),   QColor(50, 50, 50)},
    {"chipBg",    QT_TRANSLATE_NOOP("QObject", "芯片背景"),    QColor(236, 236, 236),   QColor(0x20, 0x20, 0x20)},
    {"chipText",  QT_TRANSLATE_NOOP("QObject", "芯片文字"),    QColor(24, 24, 24),      QColor(255, 255, 255)},
};

const CanvasRoleDef kFbdRoles[] = {
    {"bg",          QT_TRANSLATE_NOOP("QObject", "画布背景"),   QColor(0x1a, 0x1a, 0x1a), QColor(0xf7, 0xf7, 0xf8)},
    {"grid",        QT_TRANSLATE_NOOP("QObject", "网格"),       QColor(0x23, 0x23, 0x23), QColor(0xe2, 0xe3, 0xe5)},
    {"body",        QT_TRANSLATE_NOOP("QObject", "模块体"),     QColor(0x24, 0x26, 0x2c), QColor(0xff, 0xff, 0xff)},
    {"text",        QT_TRANSLATE_NOOP("QObject", "模块文字"),   QColor(0xec, 0xec, 0xec), QColor(0x1f, 0x1f, 0x1f)},
    {"pinName",     QT_TRANSLATE_NOOP("QObject", "引脚名"),     QColor(0x9a, 0xa6, 0xb4), QColor(0x5a, 0x64, 0x70)},
    {"label",       QT_TRANSLATE_NOOP("QObject", "实例标签"),   QColor(0x77, 0x84, 0x92), QColor(0x8a, 0x8f, 0x96)},
    {"varBody",     QT_TRANSLATE_NOOP("QObject", "变量体"),     QColor(0x20, 0x28, 0x38), QColor(0xe9, 0xf1, 0xfb)},
    {"sel",         QT_TRANSLATE_NOOP("QObject", "选中描边"),   QColor(0xff, 0xff, 0xff), QColor(0x00, 0x66, 0xbf)},
    {"edge",        QT_TRANSLATE_NOOP("QObject", "连线"),       QColor(0x5a, 0xa4, 0xe6), QColor(0x5a, 0xa4, 0xe6)},
    {"dragLine",    QT_TRANSLATE_NOOP("QObject", "拖线预览"),   QColor(0xff, 0xd5, 0x7a), QColor(0xd1, 0x86, 0x00)},
    {"chipBg",      QT_TRANSLATE_NOOP("QObject", "芯片背景"),   QColor(0x1d, 0x3a, 0x28), QColor(0xd8, 0xf0, 0xdc)},
    {"chipText",    QT_TRANSLATE_NOOP("QObject", "芯片文字"),   QColor(0x9f, 0xe6, 0xb4), QColor(0x14, 0x5a, 0x2c)},
    {"error",       QT_TRANSLATE_NOOP("QObject", "错误描边"),   QColor(0xff, 0x40, 0x40), QColor(0xff, 0x40, 0x40)},
    {"accentBool",  QT_TRANSLATE_NOOP("QObject", "布尔类强调"), QColor(0x4f, 0x8c, 0xff), QColor(0x4f, 0x8c, 0xff)},
    {"accentArith", QT_TRANSLATE_NOOP("QObject", "算术类强调"), QColor(0x2f, 0xb3, 0x7e), QColor(0x2f, 0xb3, 0x7e)},
    {"accentCmp",   QT_TRANSLATE_NOOP("QObject", "比较类强调"), QColor(0xe8, 0x8b, 0x3a), QColor(0xe8, 0x8b, 0x3a)},
    {"accentOther", QT_TRANSLATE_NOOP("QObject", "其他类强调"), QColor(0xb0, 0x6c, 0xd8), QColor(0xb0, 0x6c, 0xd8)},
};

const CanvasRoleDef kSfcRoles[] = {
    {"bg",         QT_TRANSLATE_NOOP("QObject", "画布背景"),    QColor(0x1a, 0x1a, 0x1a), QColor(0xf7, 0xf7, 0xf8)},
    {"grid",       QT_TRANSLATE_NOOP("QObject", "网格"),        QColor(0x23, 0x23, 0x23), QColor(0xe2, 0xe3, 0xe5)},
    {"stepBody",   QT_TRANSLATE_NOOP("QObject", "步体"),        QColor(0x20, 0x26, 0x33), QColor(0xe9, 0xf1, 0xfb)},
    {"actBody",    QT_TRANSLATE_NOOP("QObject", "动作块体"),    QColor(0x28, 0x2c, 0x34), QColor(0xdf, 0xe9, 0xf5)},
    {"actBorder",  QT_TRANSLATE_NOOP("QObject", "动作块边框"),  QColor(0x3a, 0x40, 0x4a), QColor(0xc5, 0xcb, 0xd3)},
    {"text",       QT_TRANSLATE_NOOP("QObject", "文字"),        QColor(0xec, 0xec, 0xec), QColor(0x1f, 0x1f, 0x1f)},
    {"subText",    QT_TRANSLATE_NOOP("QObject", "次要文字"),    QColor(0xb8, 0xc4, 0xd0), QColor(0x5a, 0x64, 0x70)},
    {"sel",        QT_TRANSLATE_NOOP("QObject", "选中描边"),    QColor(0xff, 0xff, 0xff), QColor(0x00, 0x66, 0xbf)},
    {"link",       QT_TRANSLATE_NOOP("QObject", "连线"),        QColor(0x66, 0x70, 0x7c), QColor(0xa9, 0xb0, 0xb8)},
    {"transition", QT_TRANSLATE_NOOP("QObject", "转换条"),      QColor(0xe8, 0x8b, 0x3a), QColor(0xe8, 0x8b, 0x3a)},
    {"accent",     QT_TRANSLATE_NOOP("QObject", "步描边"),      QColor(0x4f, 0x8c, 0xff), QColor(0x4f, 0x8c, 0xff)},
};

const CanvasRoleDef kSidebarRoles[] = {
    // ST/IL 侧边栏共用一套（原 IL 底色 0x18/0xf0 与 ST 略有出入，统一取 ST 值）
    {"lineBg",    QT_TRANSLATE_NOOP("QObject", "行号栏背景"), QColor(37, 37, 37),     QColor(240, 240, 240)},
    {"lineText",  QT_TRANSLATE_NOOP("QObject", "行号文字"),   QColor(150, 150, 150),  QColor(110, 110, 110)},
    {"curText",   QT_TRANSLATE_NOOP("QObject", "当前行号文字"), QColor(0xe8, 0xe8, 0xe8), QColor(0x1f, 0x1f, 0x1f)},
    {"breakpoint",QT_TRANSLATE_NOOP("QObject", "断点"),       QColor(229, 57, 53),    QColor(229, 57, 53)},
    {"pause",     QT_TRANSLATE_NOOP("QObject", "暂停行"),     QColor(255, 213, 79),   QColor(255, 213, 79)},
    {"chipBg",    QT_TRANSLATE_NOOP("QObject", "芯片背景"),   QColor(0x20, 0x20, 0x20), QColor(0x20, 0x20, 0x20)},
    {"chipText",  QT_TRANSLATE_NOOP("QObject", "芯片文字"),   QColor(255, 255, 255),  QColor(255, 255, 255)},
};

const struct {
    const char* key;               // 组持久化键片段
    const CanvasRoleDef* roles;
    int roleCount;
} kGroups[] = {
    {"ld",      kLdRoles,      sizeof(kLdRoles) / sizeof(kLdRoles[0])},
    {"fbd",     kFbdRoles,     sizeof(kFbdRoles) / sizeof(kFbdRoles[0])},
    {"sfc",     kSfcRoles,     sizeof(kSfcRoles) / sizeof(kSfcRoles[0])},
    {"sidebar", kSidebarRoles, sizeof(kSidebarRoles) / sizeof(kSidebarRoles[0])},
};

static_assert(sizeof(kGroups) / sizeof(kGroups[0]) == int(Canvas::GroupCount),
              "组表与 Group 枚举必须同步");
static_assert(int(Canvas::LdRoleCount) == int(sizeof(kLdRoles) / sizeof(kLdRoles[0])),
              "LdRoleCount 与表必须同步");
static_assert(int(Canvas::FbdRoleCount) == int(sizeof(kFbdRoles) / sizeof(kFbdRoles[0])),
              "FbdRoleCount 与表必须同步");
static_assert(int(Canvas::SfcRoleCount) == int(sizeof(kSfcRoles) / sizeof(kSfcRoles[0])),
              "SfcRoleCount 与表必须同步");
static_assert(int(Canvas::SbRoleCount) == int(sizeof(kSidebarRoles) / sizeof(kSidebarRoles[0])),
              "SbRoleCount 与表必须同步");

QColor CanvasDefault(Canvas::Group g, int role, Theme t)
{
    const QColor& c = (t == Theme::Dark) ? kGroups[g].roles[role].dark
                                         : kGroups[g].roles[role].light;
    return c;
}

// QSettings 里的角色键名（editor/color/<dark|light>/<key>）
const char* RoleKey(TokenRole r)
{
    switch (r) {
    case TokenRole::Keyword:  return "keyword";
    case TokenRole::Type:     return "type";
    case TokenRole::Number:   return "number";
    case TokenRole::Comment:  return "comment";
    case TokenRole::String:   return "string";
    case TokenRole::Operator: return "operator";
    case TokenRole::Label:    return "label";
    case TokenRole::Error:    return "error";
    }
    return "";
}

// 内置默认 = 此前硬编码在 StHighlighter/IlHighlighter 里的两套调色板。
// （字符串是新增角色：深色取柔和黄、浅色取 VS 经典暗红，与其余角色均可区分。）
QColor DefaultColor(Theme t, TokenRole r)
{
    if (t == Theme::Dark) {
        switch (r) {
        case TokenRole::Keyword:  return QColor(0x56, 0x9c, 0xd6);
        case TokenRole::Type:     return QColor(0x4e, 0xc9, 0xb0);
        case TokenRole::Number:   return QColor(0xb5, 0xce, 0xa8);
        case TokenRole::Comment:  return QColor(0x6a, 0x99, 0x55);
        case TokenRole::String:   return QColor(0xdc, 0xdc, 0xaa);
        case TokenRole::Operator: return QColor(0xce, 0x91, 0x78);
        case TokenRole::Label:    return QColor(0xe8, 0x8b, 0x3a);
        case TokenRole::Error:    return QColor(0xff, 0x6b, 0x6b);
        }
    } else {
        switch (r) {
        case TokenRole::Keyword:  return QColor(0, 0, 139);
        case TokenRole::Type:     return QColor(0, 106, 78);
        case TokenRole::Number:   return QColor(128, 0, 128);
        case TokenRole::Comment:  return QColor(0, 128, 0);
        case TokenRole::String:   return QColor(0xa3, 0x15, 0x15);
        case TokenRole::Operator: return QColor(176, 64, 0);
        case TokenRole::Label:    return QColor(176, 64, 0);
        case TokenRole::Error:    return QColor(0xc0, 0x20, 0x20);
        }
    }
    return {};
}

struct State {
    QString fontFamily = QStringLiteral("Consolas");
    int fontSize = 10;
    int tabWidth = 4;      // 空格数
    bool lineWrap = true;  // 与 QPlainTextEdit 缺省一致（保持 ST 编辑器现状）
    bool ldCodesysStyle = true;   // LD 编辑风格：CODESYS 式（空段=导线+插入点刻线）
    bool sfcStepTime = true;      // SFC online step-time display (built-in default = on, keeps the current look)
    bool fbdShowBoxIcon = true;   // FBD 盒类型图标（CODESYS Options.ShowBoxIcon，默认开）
    // SFC 画布几何（对侧 [E]OptionsHelper 的 StepWidth/StepHeight/QualifierWidth…）。
    // 单位是**我方画布的像素/场景单位**，不是对侧的字符网格单位 —— 对侧那套数字
    // （步宽 6、限定符宽 3）是网格格数，照抄过来画布就没了。缺省值取改造前
    // SfcEditor.cpp 里硬编码的那几个常量：未自定义时外观零变化。
    int sfcStepW = 120;
    int sfcStepH = 40;
    int sfcActH = 20;
    int sfcTransW = 48;
    int sfcTransH = 6;
    int sfcQualW = 0;        // 0 = 按限定符文本实测留位（改造前的行为）
    // SFC 文本字体（对侧 [E]TextOptionsHelper）：空 = 读配置时回落系统定宽字体，
    // 字号缺省 9 与对侧 FontSize 默认值一致。与 fontFamily/fontSize（ST/IL）分开。
    QString sfcFontFamily;
    int sfcFontSize = 9;
    // 对侧 ActionRefMethod 缺省 = 2（每次询问）；BooleanForegroundColor 缺省 = Olive。
    int sfcActionRefMethod = 2;
    QColor sfcBoolColor{0x80, 0x80, 0x00};
    // SFC 属性列：宽度（px，对侧 PropertyWidth 的像素化）与显示开关集合
    // （"Class/Attr/value" / "Class/Attr/name"）。缺省全关 = 外观不变。
    int sfcPropW = 120;
    std::set<QString> sfcShowProps;
    QColor colors[2][kRoleCount];   // [Theme][TokenRole] 源码高亮
    // [Group][role][Theme] 画布组（各组长短不一，按最大组长开）
    QColor canvas[int(Canvas::GroupCount)][32][2];

    State() { ResetColors(); }

    void ResetColors()
    {
        for (int t = 0; t < 2; ++t)
            for (int r = 0; r < kRoleCount; ++r)
                colors[t][r] = DefaultColor(static_cast<Theme>(t),
                                            static_cast<TokenRole>(r));
        for (int g = 0; g < int(Canvas::GroupCount); ++g) {
            const int n = kGroups[g].roleCount;
            for (int r = 0; r < n; ++r)
                for (int t = 0; t < 2; ++t)
                    canvas[g][r][t] = CanvasDefault(static_cast<Canvas::Group>(g),
                                                    r, static_cast<Theme>(t));
        }
    }
};

// 对侧 FontFamily.GenericMonospace 的等价物：系统定宽字体（Windows 通常是
// Courier New）。空族名只会来自脏配置，回落 Consolas 保证画布有可用字体。
QString DefaultSfcFontFamily()
{
    const QString f = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    return f.isEmpty() ? QStringLiteral("Consolas") : f;
}

// 属性列开关在内存态/配置里的键：Class/Attr/value|name。类名与属性名都与
// 对侧的属性标识符一致（"Step"/"Comment"…），落盘时展开成每个属性一个键，
// 以后加属性不需要改键格式。
QString SfcPropMemoryKey(const QString& cls, const QString& attr, bool name)
{
    return cls + QLatin1Char('/') + attr +
           (name ? QStringLiteral("/name") : QStringLiteral("/value"));
}

QString SfcPropSettingsKey(const QString& cls, const QString& attr, bool name)
{
    return QStringLiteral("editor/sfcProp/%1/%2/%3")
        .arg(cls, attr, name ? QStringLiteral("name") : QStringLiteral("value"));
}

void LoadState(State& s)
{
    const QSettings settings;
    s.fontFamily = settings.value(QStringLiteral("editor/fontFamily"),
                                  QStringLiteral("Consolas")).toString();
    s.fontSize = qBound(6, settings.value(QStringLiteral("editor/fontSize"), 10).toInt(), 32);
    s.tabWidth = qBound(2, settings.value(QStringLiteral("editor/tabWidth"), 4).toInt(), 8);
    s.lineWrap = settings.value(QStringLiteral("editor/lineWrap"), true).toBool();
    s.ldCodesysStyle = settings.value(QStringLiteral("editor/ldCodesysStyle"),
                                      true).toBool();
    s.sfcStepTime = settings.value(QStringLiteral("editor/sfcStepTime"), true).toBool();
    s.fbdShowBoxIcon = settings.value(QStringLiteral("editor/fbdShowBoxIcon"), true).toBool();
    // SFC 几何：qBound 收一手，脏值（老版本写坏的、手改配置文件的）不至于把画布
    // 压成零宽步或负高动作行
    s.sfcStepW = qBound(60, settings.value(QStringLiteral("editor/sfcStepWidth"), 120).toInt(), 400);
    s.sfcStepH = qBound(20, settings.value(QStringLiteral("editor/sfcStepHeight"), 40).toInt(), 200);
    s.sfcActH = qBound(10, settings.value(QStringLiteral("editor/sfcActionHeight"), 20).toInt(), 60);
    s.sfcTransW = qBound(20, settings.value(QStringLiteral("editor/sfcTransWidth"), 48).toInt(), 200);
    s.sfcTransH = qBound(2, settings.value(QStringLiteral("editor/sfcTransHeight"), 6).toInt(), 20);
    s.sfcQualW = qBound(0, settings.value(QStringLiteral("editor/sfcQualifierWidth"), 0).toInt(), 200);
    s.sfcFontFamily = settings.value(QStringLiteral("editor/sfcFontFamily"),
                                     DefaultSfcFontFamily()).toString().trimmed();
    if (s.sfcFontFamily.isEmpty()) s.sfcFontFamily = DefaultSfcFontFamily();
    s.sfcFontSize = qBound(6, settings.value(QStringLiteral("editor/sfcFontSize"), 9).toInt(), 32);
    s.sfcActionRefMethod =
        qBound(0, settings.value(QStringLiteral("editor/sfcActionRefMethod"), 2).toInt(), 2);
    const QColor boolColor(settings.value(QStringLiteral("editor/sfcBooleanColor"),
                                          QStringLiteral("#808000")).toString());
    if (boolColor.isValid()) s.sfcBoolColor = boolColor;
    s.sfcPropW = qBound(40, settings.value(QStringLiteral("editor/sfcPropertyWidth"), 120).toInt(), 400);
    s.sfcShowProps.clear();
    for (const auto& d : SfcPropertyDefs()) {
        const QString cls = QLatin1String(d.cls);
        const QString attr = QLatin1String(d.attr);
        if (settings.value(SfcPropSettingsKey(cls, attr, false), false).toBool())
            s.sfcShowProps.insert(SfcPropMemoryKey(cls, attr, false));
        if (settings.value(SfcPropSettingsKey(cls, attr, true), false).toBool())
            s.sfcShowProps.insert(SfcPropMemoryKey(cls, attr, true));
    }
    s.ResetColors();
    for (int t = 0; t < 2; ++t) {
        const QString themeKey = (t == 0) ? QStringLiteral("dark")
                                          : QStringLiteral("light");
        for (int r = 0; r < kRoleCount; ++r) {
            const QVariant v = settings.value(QStringLiteral("editor/color/%1/%2")
                                                  .arg(themeKey,
                                                       QLatin1String(RoleKey(
                                                           static_cast<TokenRole>(r)))));
            if (!v.isValid()) continue;
            const QColor c(v.toString());
            if (c.isValid()) s.colors[t][r] = c;
        }
        for (int g = 0; g < int(Canvas::GroupCount); ++g) {
            const QString gk = QLatin1String(kGroups[g].key);
            const int n = kGroups[g].roleCount;
            for (int r = 0; r < n; ++r) {
                const QVariant v = settings.value(
                    QStringLiteral("editor/canvas/%1/%2/%3")
                        .arg(gk, themeKey,
                             QLatin1String(kGroups[g].roles[r].key)));
                if (!v.isValid()) continue;
                const QColor c(v.toString());
                if (c.isValid()) s.canvas[g][r][t] = c;
            }
        }
    }
}

State& S()
{
    static State s = [] {
        State t;
        LoadState(t);
        return t;
    }();
    return s;
}

QMap<int, std::function<void()>>& Listeners()
{
    static QMap<int, std::function<void()>> m;
    return m;
}

} // namespace

QFont EditorFont()
{
    const State& s = S();
    QFont f(s.fontFamily);
    f.setStyleHint(QFont::Monospace);   // 换台没有该字族的机器时回退到等宽
    f.setFixedPitch(true);
    f.setPointSize(qBound(6, s.fontSize, 32));
    return f;
}

QString FontFamily() { return S().fontFamily; }
int FontPointSize() { return S().fontSize; }
int TabWidth() { return S().tabWidth; }
bool LineWrap() { return S().lineWrap; }
bool LdCodesysStyle() { return S().ldCodesysStyle; }
bool SfcStepTime() { return S().sfcStepTime; }
bool FbdShowBoxIcon() { return S().fbdShowBoxIcon; }

int SfcStepWidth() { return S().sfcStepW; }
int SfcStepHeight() { return S().sfcStepH; }
int SfcActionHeight() { return S().sfcActH; }
int SfcTransWidth() { return S().sfcTransW; }
int SfcTransHeight() { return S().sfcTransH; }
int SfcQualifierWidth() { return S().sfcQualW; }

QString SfcFontFamily() { return S().sfcFontFamily; }
int SfcFontPointSize() { return S().sfcFontSize; }

QFont SfcTextFont()
{
    QFont f(S().sfcFontFamily);
    f.setPointSize(S().sfcFontSize);
    // 对侧那份是 GenericMonospace：族名找不到时也让 Qt 选一个定宽回退，
    // 而不是落回比例字体把画布文字挤歪。
    f.setStyleHint(QFont::Monospace);
    return f;
}

void SetSfcFont(const QString& family, int pointSize)
{
    const QString f = family.trimmed();
    S().sfcFontFamily = f.isEmpty() ? DefaultSfcFontFamily() : f;
    S().sfcFontSize = qBound(6, pointSize, 32);
}

int SfcActionRefMethod() { return S().sfcActionRefMethod; }

void SetSfcActionRefMethod(int method)
{
    S().sfcActionRefMethod = qBound(0, method, 2);
}

QColor SfcBooleanColor() { return S().sfcBoolColor; }

void SetSfcBooleanColor(const QColor& c)
{
    if (c.isValid()) S().sfcBoolColor = c;
}

const std::vector<SfcPropertyDef>& SfcPropertyDefs()
{
    // 只列我方模型里真实存在、且对侧 EditorVisibilityHint=true 的属性
    // （[O]SFCAttributeFactory.cs 的 Create*Attribute：Comment/MinTime/MaxTime/
    // MainAction/EntryAction/ExitAction；MainAction 在我方是动作挂接表，没有
    // 单值字段，故不列）。顺序 = 选项页表格顺序。
    static const std::vector<SfcPropertyDef> defs = {
        {"Step", "Comment"},     {"Step", "MinTime"},  {"Step", "MaxTime"},
        {"Step", "EntryAction"}, {"Step", "ExitAction"}, {"Transition", "Comment"},
    };
    return defs;
}

int SfcPropertyWidth() { return S().sfcPropW; }

void SetSfcPropertyWidth(int px) { S().sfcPropW = qBound(40, px, 400); }

bool SfcShowPropertyValue(const QString& cls, const QString& attr)
{
    return S().sfcShowProps.count(SfcPropMemoryKey(cls, attr, false)) > 0;
}

bool SfcShowPropertyName(const QString& cls, const QString& attr)
{
    return S().sfcShowProps.count(SfcPropMemoryKey(cls, attr, true)) > 0;
}

void SetSfcShowProperty(const QString& cls, const QString& attr, bool showName,
                        bool showValue)
{
    State& s = S();
    const auto put = [&s, &cls, &attr](bool name, bool on) {
        const QString k = SfcPropMemoryKey(cls, attr, name);
        if (on) s.sfcShowProps.insert(k);
        else s.sfcShowProps.erase(k);
    };
    put(false, showValue);
    put(true, showName);
}


QColor TokenColor(TokenRole r)
{
    return TokenColor(r, CurrentTheme());
}

QColor TokenColor(TokenRole r, Theme t)
{
    return S().colors[static_cast<int>(t)][static_cast<int>(r)];
}

QColor DefaultTokenColor(TokenRole r, Theme t)
{
    return DefaultColor(t, r);
}

void ApplyTo(QPlainTextEdit* editor)
{
    if (editor == nullptr) return;
    const QFont f = EditorFont();
    editor->setFont(f);
    const QFontMetrics fm(f);
    editor->setTabStopDistance(fm.horizontalAdvance(QLatin1Char(' ')) *
                               qMax(1, TabWidth()));
    editor->setLineWrapMode(LineWrap() ? QPlainTextEdit::WidgetWidth
                                       : QPlainTextEdit::NoWrap);
}

void SetFont(const QString& family, int pointSize)
{
    State& s = S();
    if (!family.isEmpty()) s.fontFamily = family;
    s.fontSize = qBound(6, pointSize, 32);
}

void SetIndent(int tabWidth, bool lineWrap)
{
    State& s = S();
    s.tabWidth = qBound(2, tabWidth, 8);
    s.lineWrap = lineWrap;
}

void SetLdCodesysStyle(bool codesys)
{
    S().ldCodesysStyle = codesys;
}

void SetSfcStepTime(bool on)
{
    S().sfcStepTime = on;
}

void SetFbdShowBoxIcon(bool on)
{
    S().fbdShowBoxIcon = on;
}

void SetSfcGeometry(int stepWidth, int stepHeight, int actionHeight,
                    int transWidth, int transHeight, int qualifierWidth)
{
    State& s = S();
    s.sfcStepW = qBound(60, stepWidth, 400);
    s.sfcStepH = qBound(20, stepHeight, 200);
    s.sfcActH = qBound(10, actionHeight, 60);
    s.sfcTransW = qBound(20, transWidth, 200);
    s.sfcTransH = qBound(2, transHeight, 20);
    s.sfcQualW = qBound(0, qualifierWidth, 200);
}

void SetTokenColor(TokenRole r, Theme t, const QColor& c)
{
    if (c.isValid()) S().colors[static_cast<int>(t)][static_cast<int>(r)] = c;
}

void ResetAllColors()
{
    S().ResetColors();
}

} // namespace EditorSettings

namespace EditorSettings {
namespace Canvas {

QString GroupName(Group g)
{
    switch (g) {
    case Ld:      return QObject::tr("梯形图（LD）");
    case Fbd:     return QObject::tr("功能块图（FBD）");
    case Sfc:     return QObject::tr("顺序功能图（SFC）");
    case Sidebar: return QObject::tr("行号栏与调试");
    case GroupCount: break;
    }
    return {};
}

int RoleCount(Group g)
{
    return kGroups[g].roleCount;
}

QString RoleName(Group g, int role)
{
    if (g < 0 || g >= GroupCount || role < 0 || role >= kGroups[g].roleCount)
        return {};
    return QObject::tr(kGroups[g].roles[role].name);
}

QColor Color(Group g, int role, Theme t)
{
    return S().canvas[g][role][static_cast<int>(t)];
}

QColor Color(Group g, int role)
{
    return Color(g, role, CurrentTheme());
}

QColor DefaultColor(Group g, int role, Theme t)
{
    return CanvasDefault(g, role, t);
}

void SetColor(Group g, int role, Theme t, const QColor& c)
{
    if (c.isValid()) S().canvas[g][role][static_cast<int>(t)] = c;
}

} // namespace Canvas
// 这里不关 EditorSettings：Save/Reload/NotifyEditors 等仍属于它（由文件末尾
// 统一收口）。此前多写了一个右花括号，这些函数被甩到命名空间外，于是匿名
// namespace 里的 State / S() 都不可见（C2065/C3861）。

void Save()
{
    const State& s = S();
    QSettings settings;
    // 只落盘与内置默认不同的项：以后调整内置默认值时，没自定义过的用户能跟上
    const auto put = [&settings](const QString& key, const QVariant& cur,
                                 const QVariant& def) {
        if (cur == def)
            settings.remove(key);
        else
            settings.setValue(key, cur);
    };
    put(QStringLiteral("editor/fontFamily"), s.fontFamily,
        QStringLiteral("Consolas"));
    put(QStringLiteral("editor/fontSize"), s.fontSize, 10);
    put(QStringLiteral("editor/tabWidth"), s.tabWidth, 4);
    put(QStringLiteral("editor/lineWrap"), s.lineWrap, true);
    put(QStringLiteral("editor/ldCodesysStyle"), s.ldCodesysStyle, true);
    put(QStringLiteral("editor/sfcStepTime"), s.sfcStepTime, true);
    put(QStringLiteral("editor/fbdShowBoxIcon"), s.fbdShowBoxIcon, true);
    put(QStringLiteral("editor/sfcStepWidth"), s.sfcStepW, 120);
    put(QStringLiteral("editor/sfcStepHeight"), s.sfcStepH, 40);
    put(QStringLiteral("editor/sfcActionHeight"), s.sfcActH, 20);
    put(QStringLiteral("editor/sfcTransWidth"), s.sfcTransW, 48);
    put(QStringLiteral("editor/sfcTransHeight"), s.sfcTransH, 6);
    put(QStringLiteral("editor/sfcQualifierWidth"), s.sfcQualW, 0);
    put(QStringLiteral("editor/sfcFontFamily"), s.sfcFontFamily,
        DefaultSfcFontFamily());
    put(QStringLiteral("editor/sfcFontSize"), s.sfcFontSize, 9);
    put(QStringLiteral("editor/sfcActionRefMethod"), s.sfcActionRefMethod, 2);
    put(QStringLiteral("editor/sfcBooleanColor"), s.sfcBoolColor.name(),
        QStringLiteral("#808000"));
    put(QStringLiteral("editor/sfcPropertyWidth"), s.sfcPropW, 120);
    for (const auto& d : SfcPropertyDefs()) {
        const QString cls = QLatin1String(d.cls);
        const QString attr = QLatin1String(d.attr);
        put(SfcPropSettingsKey(cls, attr, false),
            s.sfcShowProps.count(SfcPropMemoryKey(cls, attr, false)) > 0, false);
        put(SfcPropSettingsKey(cls, attr, true),
            s.sfcShowProps.count(SfcPropMemoryKey(cls, attr, true)) > 0, false);
    }
    for (int t = 0; t < 2; ++t) {
        const QString themeKey = (t == 0) ? QStringLiteral("dark")
                                          : QStringLiteral("light");
        for (int r = 0; r < kRoleCount; ++r) {
            const TokenRole role = static_cast<TokenRole>(r);
            put(QStringLiteral("editor/color/%1/%2")
                    .arg(themeKey, QLatin1String(RoleKey(role))),
                s.colors[t][r], DefaultColor(static_cast<Theme>(t), role));
        }
        for (int g = 0; g < int(Canvas::GroupCount); ++g) {
            const int n = kGroups[g].roleCount;
            for (int r = 0; r < n; ++r) {
                put(QStringLiteral("editor/canvas/%1/%2/%3")
                        .arg(QLatin1String(kGroups[g].key), themeKey,
                             QLatin1String(kGroups[g].roles[r].key)),
                    s.canvas[g][r][t],
                    CanvasDefault(static_cast<Canvas::Group>(g), r,
                                  static_cast<Theme>(t)));
            }
        }
    }
}

void Reload()
{
    State t;
    LoadState(t);
    S() = t;
}

int AddListener(Listener cb)
{
    static int nextId = 0;
    const int id = ++nextId;
    Listeners().insert(id, std::move(cb));
    return id;
}

void RemoveListener(int id)
{
    Listeners().remove(id);
}

void NotifyEditors()
{
    const auto listeners = Listeners();   // 拷贝：回调里可能增删监听者
    for (const auto& cb : listeners)
        cb();
}

} // namespace EditorSettings
} // namespace ladderapp
