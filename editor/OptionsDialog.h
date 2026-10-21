#pragma once
// 工具→选项：把散在视图/工具菜单里的进程级设置收口到一处（CODESYS 的 工具→选项…）。
//
// 三个页签：
//   常规   — 语言 / 主题 / 数值进制 / 窗口布局 / 查找默认 / 自动声明（只收"已有权威状态源"的项）：
//             language -> QSettings ui/language (AppLanguage; applied on restart, host prompts)
//             主题     → ladderapp::CurrentTheme()/SwitchTheme()（Theme.cpp）
//             数值进制 → ladderapp::DisplayRadix()/SetDisplayRadix()（IrModel）
//             窗口布局 → QSettings 的 ui/restoreLayout（EditorWindow 存取 state 时读）
//             查找默认 → QSettings 的 find/*（与 FindReplaceDialog 同一份键）
//             自动声明 → QSettings 的 ld/autoDeclare（EditorWindow::askDeclareName 读）
//   编辑器 — ST/IL 编辑环境（EditorSettings）：字体、缩进、深浅两套语法配色。
//             与常规页"确定才生效"不同，这页**实时应用**（改了立刻刷到所有打开
//             的编辑器，所见即所得）；取消/关闭时 reject() 从 QSettings 重载并
//             再广播一次即整体回滚，确定时宿主调 EditorSettings::Save() 落盘。
//   快捷键 — 只读的现状清单，由宿主把菜单栏里真实的 QAction 递进来
//            （见 SetShortcutRows）：可编辑的键位映射是另一件事，这里不假装支持，
//            但把"哪个命令占着哪个键"一次看全是有价值的 —— 尤其 LD/FBD 菜单挂进来
//            会因撞键被摘掉快捷键的时候。
#include "MDialog.h"

#include "AppLanguage.h"
#include "Theme.h"

#include <QPair>
#include <QString>
#include <QVector>

class QCheckBox;
class QComboBox;
class QGridLayout;   // 画布配色的色块网格（编辑器页）
class QPushButton;
class QRadioButton;
class QSpinBox;
class QTableWidget;

class OptionsDialog : public MDialog
{
    Q_OBJECT
public:
    // 收口后的设置值（点"确定"时由宿主取走并应用；编辑器页不在其中，
    // 那一页实时应用，宿主只需在 Accepted 后调 EditorSettings::Save()）
    struct Values {
        ladderapp::UiLanguage language{ ladderapp::UiLanguage::Auto };  // applied on restart
        ladderapp::Theme theme{ ladderapp::Theme::Dark };
        int radix{ 10 };              // 10 / 16 / 2
        bool restoreLayout{ true };   // 启动时恢复上次窗口布局
        bool findCase{ false };
        bool findWord{ false };
        bool findRegex{ false };
        // 自动声明未声明变量（B-2，键 ld/autoDeclare）：勾上后图形语言属性框/就地
        // 编辑提交新名字时不再弹三选一，直接按槽类型提示落声明。**默认关** = 未声明
        // The name pops a dialog for the user to set and only enters the variable table once confirmed in
        // "add variable" (CODESYS' on-the-spot declaration semantics).
        bool autoDeclare{ false };
        // Input-assistant switch group (the user-visible subset of CODESYS'
        // IAdapterInputAssistant; the keys live in the QSettings group "ld",
        // written by the host on OK and read by the DLL when the dialog opens):
        bool iaAddressColumn{ true };    // show the address column when the candidates carry addresses
        bool iaSeparateScopes{ false };  // group candidates by local/global (CODESYS default: off)
        bool iaKeywords{ true };         // mix ST keywords into the variable candidates
        bool iaPouCategory{ true };      // the catalog assistant gets a separate "POU" category
        // Keywords form their own group even when local/global are not split (CODESYS
        // InputAssistantUseKeywordsInVariables / InputAssistantKeywordsCategory are
        // independent of InputAssistantSeparateLocalAndGlobalVars; default true).
        bool iaKeywordCategory{ true };
        // Print pagination (the user-visible subset of CODESYS' PrintFitMethod /
        // PrintAvoidElementsCut / PrintMarkConnections; the keys live in the
        // QSettings group "print" and are read when print/PDF export paints -
        // like CODESYS, only OK applies them):
        int printFit{ 1 };                  // 0 = Poster (1:1 tiling) / 1 = Shrink (default, vertical continuation)
        bool printAvoidCut{ false };        // Poster only: nudge page cuts onto gaps within a +/-5% window
        bool printMarkConnections{ false }; // draw page-edge marks where a cut crosses content
    };

    explicit OptionsDialog(QWidget* parent = nullptr);

    // 从 QSettings 与进程当前状态灌进控件（每次打开前调用，别拿旧值显示；
    // 同时丢弃上一次打开遗留的编辑器实时草稿）
    void Load();
    Values Get() const;

    // 快捷键页：{ 命令名, 快捷键 }（宿主按菜单栏实际顺序生成）
    void SetShortcutRows(const QList<QPair<QString, QString>>& rows);

    // 编辑器页是实时应用的：取消/关闭（Esc、标题栏 X、uitest 的 d->reject()
    // 都走这里）先把磁盘上的值拉回来再广播，打开中的编辑器回到改动前样子
    void reject() override;

Q_SIGNALS:
    // "操作数尺寸…"子对话框确定且值真变了：宿主据此作废各 LD 画布的布局
    // 缓存（库侧 LdSetOperandSizes 已落盘，这里只发"该重算了"的信号）
    void ldOperandSizesChanged();

private:
    void buildGeneralPage(QWidget* page);
    void buildEditorPage(QWidget* page);
    // 色块网格按"配置对象"组重建（源码高亮/梯形图/FBD/SFC/行号栏与调试，
    // 各组角色数不同）；updateSwatches 只按当前组刷色块与色名
    void RebuildSwatchGrid();
    void updateSwatches();       // 按当前编辑中的主题刷新色块按钮
    void applyEditorDraft();     // 控件 → EditorSettings 内存态 → 广播
    void applySfcGeometry();     // SFC 画布几何六个数整组交回（改一个也交整组）
    ladderapp::Theme editingTheme() const;
    // 当前"配置对象"组下的第 role 个角色：取值/写值（组 0=源码高亮走
    // TokenRole，组 1..4=画布组走 Canvas API）
    QColor colorValue(int role) const;
    void setColorValue(int role, const QColor& c);

    // ---- 常规页 ----
    QComboBox* m_lang{ nullptr };
    QRadioButton* m_dark{ nullptr };
    QRadioButton* m_light{ nullptr };
    QComboBox* m_radix{ nullptr };
    QCheckBox* m_restoreLayout{ nullptr };
    QCheckBox* m_findCase{ nullptr };
    QCheckBox* m_findWord{ nullptr };
    QCheckBox* m_findRegex{ nullptr };
    QCheckBox* m_autoDeclare{ nullptr };

    // ---- editor page - input-assistant switches ----
    QCheckBox* m_iaAddressColumn{ nullptr };
    QCheckBox* m_iaSeparateScopes{ nullptr };
    QCheckBox* m_iaKeywords{ nullptr };
    QCheckBox* m_iaPouCategory{ nullptr };
    QCheckBox* m_iaKeywordCategory{ nullptr };

    // ---- editor page - print pagination ----
    QComboBox* m_printFit{ nullptr };
    QCheckBox* m_printAvoidCut{ nullptr };
    QCheckBox* m_printMarkConnections{ nullptr };

    // ---- 编辑器页 ----
    QComboBox* m_fontFamily{ nullptr };
    QSpinBox* m_fontSize{ nullptr };
    QSpinBox* m_tabWidth{ nullptr };
    QCheckBox* m_wrap{ nullptr };
    QRadioButton* m_ldCodesys{ nullptr };  // LD 编辑风格（推给 ladder 库绘制层）
    QRadioButton* m_ldClassic{ nullptr };
    QCheckBox* m_sfcStepTime{ nullptr };   // SFC online step-time display (pushed to the SFC scene)
    // SFC 文本字体（对侧 [E]TextOptionsHelper：独立于 ST/IL 编辑器字体）
    QComboBox* m_sfcFontFamily{ nullptr };
    QSpinBox* m_sfcFontSize{ nullptr };
    // 动作插入方式（ActionRefMethod）与布尔字面量前景色（BooleanForegroundColor）
    QComboBox* m_sfcActionRefMethod{ nullptr };
    QPushButton* m_sfcBoolColor{ nullptr };
    void updateSfcBoolColor();
    // 属性列（对侧 PropertyWidth + Show.<类>.<属性>.Name/Value）：宽度一个数，
    // 每个可显示属性一行两个勾。行序与 EditorSettings::SfcPropertyDefs() 对齐。
    QSpinBox* m_sfcPropW{ nullptr };
    QVector<QCheckBox*> m_sfcShowName;
    QVector<QCheckBox*> m_sfcShowValue;
    // SFC 画布几何那六个数（对侧 [E]OptionsHelper 的 StepWidth/StepHeight/…；单位
    // 是我方画布像素）。改一个就整组交回 EditorSettings 并广播，打开中的画布即时换装
    QSpinBox* m_sfcStepW{ nullptr };
    QSpinBox* m_sfcStepH{ nullptr };
    QSpinBox* m_sfcActH{ nullptr };
    QSpinBox* m_sfcTransW{ nullptr };
    QSpinBox* m_sfcTransH{ nullptr };
    QSpinBox* m_sfcQualW{ nullptr };
    QCheckBox* m_fbdShowBoxIcon{ nullptr }; // FBD box-type icon (CODESYS Options.ShowBoxIcon, default on)
    QComboBox* m_cfgGroup{ nullptr };      // 正在配置哪块 UI（源码/各画布）
    QRadioButton* m_palDark{ nullptr };    // 正在编辑哪一套配色
    QRadioButton* m_palLight{ nullptr };
    QWidget* m_swatchHost{ nullptr };      // 色块网格宿主（切组时整格重建）
    QGridLayout* m_swatchGrid{ nullptr };
    QVector<QPushButton*> m_swatches;      // 当前组的色块按钮，按角色顺序

    // ---- 快捷键页 ----
    QTableWidget* m_keys{ nullptr };

    void restoreDefaults();
};
