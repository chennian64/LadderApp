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
#include <vector>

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

// ---- SFC 文本字体（对侧 [E]TextOptionsHelper 的独立一组，存 SFC_SUB_KEY）----
// 与 ST/IL 编辑器字体分开：对侧缺省是 FontFamily.GenericMonospace / 9pt，
// 不跟源码编辑器字体走。只作用于 SFC 画布文本（步名/转换条件/动作块/限定符），
// 画布几何常量（步宽/步高…）不动。
QString SfcFontFamily();       // 空配置时回落系统定宽字体
int SfcFontPointSize();        // 缺省 9（对侧 FontSize 默认值）
QFont SfcTextFont();           // 合成好的 QFont（定宽 style hint）
void SetSfcFont(const QString& family, int pointSize);

// ---- SFC 选项页剩余两项（对侧 OptionControl 同一页）----
// 动作插入方式（对侧 OptionsHelper.StepActionsDefaultInsertionMethod，键
// "ActionRefMethod"）：0 = 链接已有动作，1 = 内嵌动作，2 = 每次询问（对侧默认 2）。
// 只在"添加动作块/插入动作行"时读一次；不动已有挂接。
int SfcActionRefMethod();
void SetSfcActionRefMethod(int method);
// 布尔字面量前景色（对侧 TextOptionsHelper.BooleanForegroundColor，默认 Olive）。
// 只作用于转换条件文本恰为 TRUE/FALSE（trim + 大小写不敏感，对侧
// [E]SFCCellLayouter.cs:499-503 的同一判据）。对侧的 BackgroundColor/FontStyle
// 两个键在 3.4.2.0 的 SFCGfxAdapter.UpdateProperties 里没有接线（背景取公共
// BackColor、字体取公共字体），所以本端不造这两个空壳。
QColor SfcBooleanColor();
void SetSfcBooleanColor(const QColor& c);

// 属性列（对侧 [E]OptionsHelper.PropertyWidth + Show.<类>.<属性>.Name/Value）。
// 对侧在元素右侧留一条 property text cell 列（[E]SFCCellGenerator.cs:32-68），
// 每个可显示属性占一格；Show.Value 是**主开关**（Value 关时 Name 不生效 ——
// 对侧只有 Value 为真才创建 cell），Show.Name 只决定格里是否带属性标题。
// 只列我方模型里真实存在的属性：步的 Comment/MinTime/MaxTime(我们的
// timeout)/EntryAction/ExitAction，转换的 Comment；主名字格（步名/转换条件）
// 不是 property cell，不在此列。缺省全关、宽度 120px（对侧 6 格 × 我方约
// 20px 的网格，与步宽 120 同量级）。PropertyWidth 只在有属性显示时占位。
// 注：CalcActiveTransOnly **不在这里** —— 它改变生成码、必须随 SFC POU 存盘，
// 见 SfcChart::calcActiveTransOnly 与 SFC 工具栏的「SFC 选项…」。
struct SfcPropertyDef {
    const char* cls;    // "Step" / "Transition"
    const char* attr;   // 对侧属性标识符
};
const std::vector<SfcPropertyDef>& SfcPropertyDefs();
int SfcPropertyWidth();
void SetSfcPropertyWidth(int px);
bool SfcShowPropertyValue(const QString& cls, const QString& attr);
bool SfcShowPropertyName(const QString& cls, const QString& attr);
void SetSfcShowProperty(const QString& cls, const QString& attr, bool showName,
                        bool showValue);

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
