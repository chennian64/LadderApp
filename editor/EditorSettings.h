#pragma once
// 编辑器环境设置中枢：ST/IL 文本编辑面共用的字体、缩进与语法配色。
//
// 此前这些参数写死且各存一份（StEditorFont 的 Consolas 10pt、StHighlighter /
// IlHighlighter 各自的深浅两套调色板），收口到这里后：
//   - 持久化走 QSettings（键 editor/*；只写与内置默认不同的项，改内置默认值
//     时老用户也能跟上）；
//   - 颜色按深/浅主题各存一套（TokenRole → QColor），未自定义的角色回落
//     内置默认（即此前硬编码的那两套）；
//   - 字体/缩进/换行改动经监听器广播（NotifyEditors），打开中的编辑器即时
//     生效；颜色改动由宿主调 StHighlighter/IlHighlighter 的 RetuneAll 重刷。
//
// 选项对话框对编辑器页做"实时预览"：改动先落内存态并广播，取消时 Reload()
// 从 QSettings 拉回旧值再广播一次即整体回滚，确定时 Save() 落盘。
#include "Theme.h"

#include <QColor>
#include <QFont>
#include <functional>

class QPlainTextEdit;

namespace ladderapp {

// 语法配色角色。Label 供 IL 标签用；Error 是"未声明变量"红字+波浪线。
enum class TokenRole {
    Keyword,    // 关键字
    Type,       // 数据类型
    Number,     // 数字字面量
    Comment,    // 行/块注释
    String,     // 字符串字面量
    Operator,   // 运算符/分隔符
    Label,      // IL 标签（行首 name:）
    Error,      // 未声明变量（错误提示）
};

int TokenRoleCount();                 // 8（选项页遍历用）
QString TokenRoleName(TokenRole r);   // 中文名（选项页行标签）

namespace EditorSettings {

// ---- 画布配色组（梯形图 / FBD / SFC / 行号栏与调试）----
// 角色表（键名、中文名、深浅默认值）集中在 .cpp；默认值 = 改造前各画布
// 硬编码的现值，未自定义时外观零变化。组内角色索引用下面的具名枚举，
// 顺序必须与 .cpp 表严格一致（有 static_assert 把关）。
namespace Canvas {

enum Group {
    Ld = 0,       // 梯形图（third_party/ladder DrawWidget，经方案表推送）
    Fbd,          // 功能块图画布
    Sfc,          // 顺序功能图画布
    Sidebar,      // 行号栏与调试（ST/IL 侧边栏、暂停行、运行值芯片）
    GroupCount
};

// 梯形图组角色
enum LdRole {
    LdBg = 0, LdDef, LdSelected, LdBus, LdName, LdComment, LdLit, LdRungNum,
    LdBoxFill, LdBoxBorder, LdSimOn, LdSimOff, LdChipBg, LdChipText,
    LdRoleCount
};
// FBD 组角色
enum FbdRole {
    FbdBg = 0, FbdGrid, FbdBody, FbdText, FbdPinName, FbdLabel, FbdVarBody,
    FbdSel, FbdEdge, FbdDragLine, FbdChipBg, FbdChipText, FbdError,
    FbdAccentBool, FbdAccentArith, FbdAccentCmp, FbdAccentOther,
    FbdRoleCount
};
// SFC 组角色
enum SfcRole {
    SfcBg = 0, SfcGrid, SfcStepBody, SfcActBody, SfcActBorder, SfcText,
    SfcSubText, SfcSel, SfcLink, SfcTransition, SfcAccent,
    SfcRoleCount
};
// 行号栏与调试组角色（ST/IL 侧边栏共用）
enum SidebarRole {
    SbLineBg = 0, SbLineText, SbCurText, SbBreakpoint, SbPause, SbChipBg,
    SbChipText,
    SbRoleCount
};

QString GroupName(Group g);            // 中文名（选项页"配置对象"下拉）
int RoleCount(Group g);
QString RoleName(Group g, int role);   // 中文行标签（选项页）
QColor Color(Group g, int role, Theme t);
QColor Color(Group g, int role);       // 当前主题
QColor DefaultColor(Group g, int role, Theme t);
void SetColor(Group g, int role, Theme t, const QColor& c);

} // namespace Canvas

// ---- 读取（均为内存态缓存，首次访问时从 QSettings 懒加载）----
QFont EditorFont();            // 字体族+字号（族缺省 Consolas，带等宽样式回退）
QString FontFamily();
int FontPointSize();
int TabWidth();                // 制表符宽度（空格数）
bool LineWrap();               // 自动换行
bool LdCodesysStyle();         // LD 编辑风格：CODESYS 式（空段=导线、插入点刻线/幽灵）
bool SfcStepTime();            // SFC online step-time display (CODESYS ShowOnlineStepTime; off = no accumulated time on canvas)
bool FbdShowBoxIcon();         // FBD box-type icon in the title band (CODESYS Options.ShowBoxIcon; default on)

// ---- SFC 画布几何（对侧 [E]OptionsHelper 的 StepHeight/StepWidth/QualifierWidth…）----
// 单位是我方画布的像素/场景单位，不是对侧的网格单位（对侧那张图是字符网格上画的，
// 6 个单位宽的步在那里是"6 格"，我方是 120px）。缺省值 = 改造前 SfcEditor.cpp 里
// 硬编码的那五个常量，未自定义时外观零变化。
// qualifierWidth = 0 表示按限定符文本实测留位（改造前的行为）；>0 时动作块右侧
// 固定留出这么多像素给限定符（对侧 QualifierWidth 那一列就是这个作用）。
int SfcStepWidth();
int SfcStepHeight();
int SfcActionHeight();
int SfcTransWidth();
int SfcTransHeight();
int SfcQualifierWidth();

QColor TokenColor(TokenRole r);               // 当前主题下的颜色
QColor TokenColor(TokenRole r, Theme t);      // 指定主题下的颜色
QColor DefaultTokenColor(TokenRole r, Theme t);   // 内置默认（未自定义时的值）

// 把当前环境（字体/制表宽/换行）套到一个文本视图上（StEditor / PouDeclPane
// 的声明文本 / IlEditor 共用；只管这三样，行号栏等由各自重刷）
void ApplyTo(QPlainTextEdit* editor);

// ---- 写入（先落内存态并即时生效；落盘靠 Save()）----
void SetFont(const QString& family, int pointSize);
void SetIndent(int tabWidth, bool lineWrap);
void SetLdCodesysStyle(bool codesys);   // 经 EditorWindow 监听器推给 ladder 库
void SetSfcStepTime(bool on);           // pushed to the SFC scene through the listener (display only, never data)
// SFC 画布几何一组的唯一写入口（选项页一次交整组：实时预览要"改一个数就广播一次"，
// 拆成六个 setter 会让预览连发六遍）。单位=画布像素/场景单位，见读取处的说明。
void SetSfcGeometry(int stepWidth, int stepHeight, int actionHeight,
                    int transWidth, int transHeight, int qualifierWidth);
void SetFbdShowBoxIcon(bool on);        // display only; the FBD canvas repaints through the listener
void SetTokenColor(TokenRole r, Theme t, const QColor& c);
void ResetAllColors();   // 源码高亮 + 全部画布组回内置默认（内存态）

// ---- 持久化 ----
void Save();      // 内存态 → QSettings（只写与默认不同的项）
void Reload();    // QSettings → 内存态（启动懒加载/取消回滚共用）

// ---- 字体/缩进/换行变更的实时应用 ----
// 回调返回 void、无参；持有者析构时必须用返回的 id 注销。
using Listener = std::function<void()>;
int AddListener(Listener cb);
void RemoveListener(int id);
void NotifyEditors();   // 依次调回调（StEditor 重刷字体+行号栏等）

} // namespace EditorSettings
} // namespace ladderapp
