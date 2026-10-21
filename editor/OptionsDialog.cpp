#include "OptionsDialog.h"

#include "EditorSettings.h"
#include "IlHighlighter.h"
#include "OperandSizesDialog.h"
#include "PrintPaginate.h"
#include "StHighlighter.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFontDatabase>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSettings>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

#include "ladderapp/common/IrModel.hpp"

namespace {
// 与 FindReplaceDialog.cpp 里同名的三个键：两处必须一致，否则"选项里设了、
// 查找框打开一看没生效"。
const char kKeyRestoreLayout[] = "ui/restoreLayout";
const char kKeyCase[] = "find/caseSensitive";
const char kKeyWord[] = "find/wholeWords";
const char kKeyRegex[] = "find/regex";
// 与 EditorWindow::askDeclareName 读的那个键同名（B-2）：两处必须一致，
// 否则"选项里关了自动声明、提交新名字时仍被静默声明"。
const char kKeyAutoDeclare[] = "ld/autoDeclare";
// Same three keys EditorWindow::printLadder / exportLadderTo read (print
// pagination): the two sites must agree, or "the option is set but printing
// still uses the old recipe".
const char kKeyPrintFit[] = "print/fitMethod";
const char kKeyPrintAvoidCut[] = "print/avoidElementsCut";
const char kKeyPrintMark[] = "print/markConnections";
}

OptionsDialog::OptionsDialog(QWidget* parent) : MDialog(parent)
{
    setWindowTitle(tr("选项"));
    // 页内容（尤其「编辑器」页的语法配色网格，角色最多的组有 6 行）比这个
    // 默认尺寸高；窗口不够高时以前靠 Qt 硬压布局 —— 条目被压到小于最小值，
    // 组框内容互相越界叠在一起。除了给足默认高度，三页统一套滚动区兜底，
    // 再小的窗口也只是滚，不再叠压。
    resize(640, 680);

    auto* tabs = new QTabWidget(this);
    auto* generalPage = new QWidget(tabs);
    auto* editorPage = new QWidget(tabs);
    auto* keysPage = new QWidget(tabs);
    buildGeneralPage(generalPage);
    buildEditorPage(editorPage);

    // ---- 快捷键 ----
    auto* keysLay = new QVBoxLayout(keysPage);
    auto* keyBox = new QGroupBox(tr("快捷键（当前映射，只读）"), keysPage);
    auto* keyLay = new QVBoxLayout(keyBox);
    m_keys = new QTableWidget(0, 2, keyBox);
    m_keys->setHorizontalHeaderLabels({ tr("命令"), tr("快捷键") });
    m_keys->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_keys->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_keys->verticalHeader()->setVisible(false);
    m_keys->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_keys->setSelectionBehavior(QAbstractItemView::SelectRows);
    keyLay->addWidget(m_keys);
    auto* keyTip = new QLabel(
        tr("本表按菜单栏的实际 QAction 生成，改不了也无需改：条目不在表里就是"
           "没有快捷键；LD/FBD 菜单里被摘掉快捷键的命令（与主窗口撞键）也不会出现。"),
        keyBox);
    keyTip->setObjectName(QStringLiteral("hintLabel"));
    keyTip->setWordWrap(true);
    keyLay->addWidget(keyTip);
    keysLay->addWidget(keyBox);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    // QDialogButtonBox 的默认文案是英文（本程序没挂翻译器）：与其余对话框统一成中文
    buttons->button(QDialogButtonBox::Ok)->setText(tr("确定"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* defaults = new QPushButton(tr("恢复默认"), this);
    connect(defaults, &QPushButton::clicked, this, &OptionsDialog::restoreDefaults);
    buttons->addButton(defaults, QDialogButtonBox::ResetRole);

    // 页套滚动区再进标签页：与 DeviceManager::buildSystemPage 同一做法
    // （widgetResizable + 无框）。QTabWidget 会把页面压到它自己的最小尺寸
    // 以下，套了滚动区后任何窗口高度都只滚不叠。
    auto wrapScroll = [](QWidget* page) {
        auto* sa = new QScrollArea;
        sa->setWidgetResizable(true);
        sa->setFrameShape(QFrame::NoFrame);
        sa->setWidget(page);
        return sa;
    };
    tabs->addTab(wrapScroll(generalPage), tr("常规"));
    tabs->addTab(wrapScroll(editorPage), tr("编辑器"));
    tabs->addTab(wrapScroll(keysPage), tr("快捷键"));

    auto* lay = new QVBoxLayout;
    lay->addWidget(tabs);
    lay->addWidget(buttons);
    setContentLayout(lay);
}

void OptionsDialog::buildGeneralPage(QWidget* page)
{
    auto* lay = new QVBoxLayout(page);

    // ---- 界面 ----
    auto* uiBox = new QGroupBox(tr("界面"), page);
    auto* uiLay = new QVBoxLayout(uiBox);
    // Language: the tri-state preference persists to ui/language; "auto" follows the system language.
    // Takes effect after restart (same as CODESYS); the host prompts for a restart on OK.
    auto* langRow = new QHBoxLayout;
    langRow->addWidget(new QLabel(tr("语言"), page));
    m_lang = new QComboBox(page);
    m_lang->addItem(tr("自动（跟随系统）"), int(ladderapp::UiLanguage::Auto));
    m_lang->addItem(QObject::tr("简体中文"), int(ladderapp::UiLanguage::Chinese));
    m_lang->addItem(QStringLiteral("English"), int(ladderapp::UiLanguage::English));
    m_lang->setToolTip(tr("界面语言（简体中文 / English）。修改后需重启编辑器生效。"));
    langRow->addWidget(m_lang, 1);
    uiLay->addLayout(langRow);

    auto* themeRow = new QHBoxLayout;
    themeRow->addWidget(new QLabel(tr("主题"), page));
    m_dark = new QRadioButton(tr("深色"), page);
    m_light = new QRadioButton(tr("浅色"), page);
    themeRow->addWidget(m_dark);
    themeRow->addWidget(m_light);
    themeRow->addStretch();
    uiLay->addLayout(themeRow);

    auto* radixRow = new QHBoxLayout;
    radixRow->addWidget(new QLabel(tr("数值显示进制"), page));
    m_radix = new QComboBox(page);
    m_radix->addItem(tr("十进制"), 10);
    m_radix->addItem(tr("十六进制（16#…）"), 16);
    m_radix->addItem(tr("二进制（2#…）"), 2);
    radixRow->addWidget(m_radix, 1);
    uiLay->addLayout(radixRow);

    m_restoreLayout = new QCheckBox(tr("启动时恢复上次关闭时的窗口布局"), page);
    m_restoreLayout->setToolTip(tr("关掉后每次启动都回到默认排布（左设备树 / 底消息 / 右工具箱）"));
    uiLay->addWidget(m_restoreLayout);
    lay->addWidget(uiBox);

    // ---- 查找与替换 ----
    auto* findBox = new QGroupBox(tr("查找与替换（新打开查找框时的默认匹配方式）"), page);
    auto* findLay = new QVBoxLayout(findBox);
    m_findCase = new QCheckBox(tr("区分大小写"), page);
    m_findWord = new QCheckBox(tr("全字匹配"), page);
    m_findRegex = new QCheckBox(tr("把查找内容当作正则表达式"), page);
    findLay->addWidget(m_findCase);
    findLay->addWidget(m_findWord);
    findLay->addWidget(m_findRegex);
    auto* findTip = new QLabel(
        tr("查找框里的勾选会即时记住：这里改的是默认值，"
           "在查找框中临时改过的以查找框为准。"),
        page);
    findTip->setObjectName(QStringLiteral("hintLabel"));
    findTip->setWordWrap(true);
    findLay->addWidget(findTip);
    lay->addWidget(findBox);

    // ---- 智能编码 ----
    auto* smartBox = new QGroupBox(tr("智能编码"), page);
    auto* smartLay = new QVBoxLayout(smartBox);
    m_autoDeclare = new QCheckBox(
        tr("自动声明未声明的变量（提交新名字时直接按槽类型建声明，不再逐条弹窗）"),
        page);
    m_autoDeclare->setToolTip(
        tr("与 CODESYS 智能编码的「自动声明」同口径：触点/线圈/RS 等位槽声明成 "
           "BOOL，数学/比较/定时值等字槽声明成 INT。\n"
           "默认关：未声明的名字先弹窗问（添加变量… / 仍使用这个名字 / 回去改名），"
           "在\"添加变量\"里设好类别/地址/类型才算新增。"));
    smartLay->addWidget(m_autoDeclare);
    auto* smartTip = new QLabel(
        tr("关（默认）＝ 未声明的名字先弹窗问，在\"添加变量\"里设好才算新增；"
           "开＝连续输入或批量拖放不再被逐条弹窗拦停，代价是拼错的名字会被静默建槽。"),
        page);
    smartTip->setObjectName(QStringLiteral("hintLabel"));
    smartTip->setWordWrap(true);
    smartLay->addWidget(smartTip);
    lay->addWidget(smartBox);
    lay->addStretch(1);
}

void OptionsDialog::buildEditorPage(QWidget* page)
{
    auto* lay = new QVBoxLayout(page);

    // ---- 字体 ----
    auto* fontBox = new QGroupBox(tr("字体（ST / IL 源码编辑器）"), page);
    auto* fontLay = new QHBoxLayout(fontBox);
    fontLay->addWidget(new QLabel(tr("字体族"), page));
    m_fontFamily = new QComboBox(page);
    // 只列固定宽度字族：源码对齐靠它，比例字体会让行号栏/代码列错位
    const QStringList families = QFontDatabase::families();
    for (const QString& f : families) {
        if (QFontDatabase::isFixedPitch(f))
            m_fontFamily->addItem(f);
    }
    m_fontFamily->setCurrentIndex(-1);   // Load() 里再定位，避免停在首项
    fontLay->addWidget(m_fontFamily, 1);
    fontLay->addWidget(new QLabel(tr("字号"), page));
    m_fontSize = new QSpinBox(page);
    m_fontSize->setRange(6, 32);
    m_fontSize->setSuffix(tr(" pt"));
    fontLay->addWidget(m_fontSize);
    lay->addWidget(fontBox);

    // ---- 缩进与显示 ----
    auto* indentBox = new QGroupBox(tr("缩进与显示"), page);
    auto* indentLay = new QHBoxLayout(indentBox);
    indentLay->addWidget(new QLabel(tr("制表符宽度"), page));
    m_tabWidth = new QSpinBox(page);
    m_tabWidth->setRange(2, 8);
    m_tabWidth->setSuffix(tr(" 空格"));
    indentLay->addWidget(m_tabWidth);
    m_wrap = new QCheckBox(tr("自动换行"), page);
    indentLay->addWidget(m_wrap);
    indentLay->addStretch(1);
    lay->addWidget(indentBox);

    // ---- 梯形图 ----
    auto* ldBox = new QGroupBox(tr("梯形图"), page);
    auto* ldLay = new QHBoxLayout(ldBox);
    ldLay->addWidget(new QLabel(tr("编辑风格"), page));
    m_ldCodesys = new QRadioButton(tr("CODESYS 式（空段为导线，插入点/幽灵预览）"), page);
    m_ldClassic = new QRadioButton(tr("经典（空段显示 --）"), page);
    m_ldCodesys->setToolTip(tr("只改观感：插入/拖放/撤销等行为两种风格完全一致，工程文件通用"));
    ldLay->addWidget(m_ldCodesys);
    ldLay->addWidget(m_ldClassic);
    ldLay->addStretch(1);
    // 操作数格尺寸（CODESYS OptionControl 的"编辑操作数尺寸…"按钮 → OperandSizesDialog）
    auto* sizesBtn = new QPushButton(tr("操作数尺寸…"), page);
    sizesBtn->setObjectName(QStringLiteral("owLdOperandSizes"));
    sizesBtn->setToolTip(tr("调梯形图操作数格的宽/高（字符栅格口径），对所有梯形图页生效"));
    connect(sizesBtn, &QPushButton::clicked, this, [this] {
        OperandSizesDialog dlg(this);
        if (MDialog::Exec(&dlg) == QDialog::Accepted && dlg.changed())
            emit ldOperandSizesChanged();
    });
    ldLay->addWidget(sizesBtn);
    lay->addWidget(ldBox);

    // ---- Input assistant ----
    auto* iaBox = new QGroupBox(tr("输入助手"), page);
    auto* iaLay = new QVBoxLayout(iaBox);
    m_iaAddressColumn = new QCheckBox(tr("显示地址列"), page);
    m_iaAddressColumn->setObjectName(QStringLiteral("owIaAddressColumn"));
    m_iaAddressColumn->setToolTip(tr("操作数助手候选带直接地址（%MW100 这类）时多一列"));
    iaLay->addWidget(m_iaAddressColumn);
    m_iaSeparateScopes = new QCheckBox(tr("局部/全局分离"), page);
    m_iaSeparateScopes->setObjectName(QStringLiteral("owIaSeparateScopes"));
    m_iaSeparateScopes->setToolTip(tr("候选按作用域分两组（局部变量 / 全局变量），"
                                      "不勾则平铺（CODESYS 默认口径）\n"
                                      "关键字那一档由「关键字单列一档」单独管"));
    iaLay->addWidget(m_iaSeparateScopes);
    m_iaKeywords = new QCheckBox(tr("变量候选中包含关键字"), page);
    m_iaKeywords->setObjectName(QStringLiteral("owIaKeywords"));
    m_iaKeywords->setToolTip(tr("候选里混入 ST 关键字（与源码编辑器的补全池子同一份词表）"));
    iaLay->addWidget(m_iaKeywords);
    m_iaPouCategory = new QCheckBox(tr("目录助手单列 POU 分类"), page);
    m_iaPouCategory->setObjectName(QStringLiteral("owIaPouCategory"));
    m_iaPouCategory->setToolTip(tr("插入助手的类别列表把工程自建 FB/FUNCTION 单列一档"));
    iaLay->addWidget(m_iaPouCategory);
    m_iaKeywordCategory = new QCheckBox(tr("关键字单列一档"), page);
    m_iaKeywordCategory->setObjectName(QStringLiteral("owIaKeywordCategory"));
    m_iaKeywordCategory->setToolTip(
        tr("操作数助手把关键字候选摆成独立的一组（与「局部/全局分离」无关；"
           "CODESYS 的关键字档本就恒独立）\n不勾则关键字混在候选里"));
    iaLay->addWidget(m_iaKeywordCategory);
    lay->addWidget(iaBox);

    // ---- Sequential Function Chart ----
    auto* sfcBox = new QGroupBox(tr("顺序功能图"), page);
    auto* sfcLay = new QVBoxLayout(sfcBox);
    auto* sfcTop = new QHBoxLayout();
    m_sfcStepTime = new QCheckBox(tr("显示在线步时间"), page);
    // Stable, text-independent probe anchor (captions are translated; tests must not match text).
    m_sfcStepTime->setObjectName(QStringLiteral("owSfcStepTime"));
    m_sfcStepTime->setToolTip(tr("在线时在每个步下方显示累计激活时间（CODESYS ShowOnlineStepTime）；"
                                 "关掉只是不显示，不影响程序与数据"));
    sfcTop->addWidget(m_sfcStepTime);
    sfcTop->addStretch(1);
    sfcLay->addLayout(sfcTop);

    // 画布几何那六个数。对侧 [E]OptionsHelper 存的是字符网格格数（步宽 6、限定符宽
    // 3），我方画布是像素，所以这里给的是像素档、缺省取改造前硬编码的现值 —— 不改
    // 就一个字的外观都不动。限定符留位填 0 = 按文本实测（也是改造前的行为）。
    auto* geo = new QGridLayout();
    auto addSpin = [&](int row, const QString& title, const QString& objName,
                       int lo, int hi, int val, QSpinBox** out, const QString& tip) {
        geo->addWidget(new QLabel(title, page), row, 0);
        auto* sp = new QSpinBox(page);
        sp->setObjectName(objName);
        sp->setRange(lo, hi);
        sp->setValue(val);
        sp->setSuffix(QStringLiteral(" px"));
        sp->setToolTip(tip);
        geo->addWidget(sp, row, 1);
        *out = sp;
    };
    addSpin(0, tr("步宽"), QStringLiteral("owSfcStepWidth"), 60, 400,
            ladderapp::EditorSettings::SfcStepWidth(), &m_sfcStepW,
            tr("步框的宽度（缺省 120）"));
    addSpin(1, tr("步高"), QStringLiteral("owSfcStepHeight"), 20, 200,
            ladderapp::EditorSettings::SfcStepHeight(), &m_sfcStepH,
            tr("步框的高度（缺省 40）；动作块接着往下长，一行占「动作行高」"));
    addSpin(2, tr("动作行高"), QStringLiteral("owSfcActionHeight"), 10, 60,
            ladderapp::EditorSettings::SfcActionHeight(), &m_sfcActH,
            tr("一步挂的每个动作块那一行的高度（缺省 20）"));
    addSpin(3, tr("转换宽"), QStringLiteral("owSfcTransWidth"), 20, 200,
            ladderapp::EditorSettings::SfcTransWidth(), &m_sfcTransW,
            tr("转换那根横杠的宽度（缺省 48）"));
    addSpin(4, tr("转换高"), QStringLiteral("owSfcTransHeight"), 2, 20,
            ladderapp::EditorSettings::SfcTransHeight(), &m_sfcTransH,
            tr("转换那根横杠的粗细（缺省 6）；并行分支画两根，间距跟着它走"));
    addSpin(5, tr("限定符留位"), QStringLiteral("owSfcQualifierWidth"), 0, 200,
            ladderapp::EditorSettings::SfcQualifierWidth(), &m_sfcQualW,
            tr("动作块右侧给限定符（N/P/S/R/SD…）留的宽度（缺省 0 = 按文字实测）。"
               "对侧 QualifierWidth 就是这一列的列宽，填大一点能让各行动作对齐"));
    sfcLay->addLayout(geo);

    // SFC 文本字体：对侧 [E]TextOptionsHelper 独立于源码编辑器字体（默认
    // FontFamily.GenericMonospace / 9pt）。与上面六个几何数一样实时预览，
    // 取消时随 EditorSettings::Reload 一起回滚。
    auto* sfcFontRow = new QHBoxLayout();
    sfcFontRow->addWidget(new QLabel(tr("字体族"), page));
    m_sfcFontFamily = new QComboBox(page);
    m_sfcFontFamily->setObjectName(QStringLiteral("owSfcFontFamily"));
    // 只列固定宽度字族：对侧缺省就是 GenericMonospace；比例字体会让动作块
    // 里的动作名与限定符按字符格对齐的观感失真（与上面 ST/IL 字族列表同口径）。
    const QStringList sfcFamilies = QFontDatabase::families();
    for (const QString& f : sfcFamilies) {
        if (QFontDatabase::isFixedPitch(f))
            m_sfcFontFamily->addItem(f);
    }
    m_sfcFontFamily->setCurrentIndex(-1);   // Load() 里再定位
    sfcFontRow->addWidget(m_sfcFontFamily, 1);
    sfcFontRow->addWidget(new QLabel(tr("字号"), page));
    m_sfcFontSize = new QSpinBox(page);
    m_sfcFontSize->setObjectName(QStringLiteral("owSfcFontSize"));
    m_sfcFontSize->setRange(6, 32);
    m_sfcFontSize->setSuffix(tr(" pt"));
    sfcFontRow->addWidget(m_sfcFontSize);
    sfcLay->addLayout(sfcFontRow);

    // 动作插入方式（对侧 OptionsHelper.StepActionsDefaultInsertionMethod /
    // "ActionRefMethod"：0=链接、1=内嵌、2=每次询问，缺省 2）。只影响之后往
    // 步里加动作时的默认流程；已有的挂接一行都不改。
    auto* sfcActMethodRow = new QHBoxLayout();
    sfcActMethodRow->addWidget(new QLabel(tr("添加动作时"), page));
    m_sfcActionRefMethod = new QComboBox(page);
    m_sfcActionRefMethod->setObjectName(QStringLiteral("owSfcActionRefMethod"));
    m_sfcActionRefMethod->addItem(tr("链接已有动作"), 0);
    m_sfcActionRefMethod->addItem(tr("内嵌动作"), 1);
    m_sfcActionRefMethod->addItem(tr("每次询问"), 2);
    m_sfcActionRefMethod->setToolTip(
        tr("往步里添加动作块时的默认插入方式（CODESYS ActionRefMethod）：\n"
           "链接 = 引用动作定义；内嵌 = 直接写体；询问 = 每次弹窗选（缺省）。"));
    sfcActMethodRow->addWidget(m_sfcActionRefMethod, 1);
    sfcLay->addLayout(sfcActMethodRow);

    // 布尔字面量前景色（对侧 TextOptionsHelper.BooleanForegroundColor，缺省
    // Olive #808000）。只作用于转换条件恰为 TRUE/FALSE 的文本；对侧的背景色/
    // 字体样式两个键在 3.4.2.0 的 UpdateProperties 里没有接线，故不开放。
    auto* sfcBoolRow = new QHBoxLayout();
    sfcBoolRow->addWidget(new QLabel(tr("布尔字面量颜色"), page));
    m_sfcBoolColor = new QPushButton(page);
    m_sfcBoolColor->setObjectName(QStringLiteral("owSfcBoolColor"));
    m_sfcBoolColor->setFixedWidth(92);
    m_sfcBoolColor->setToolTip(
        tr("转换条件恰为 TRUE / FALSE 时的文字颜色（CODESYS BooleanForegroundColor，"
           "缺省 Olive #808000）。"));
    connect(m_sfcBoolColor, &QPushButton::clicked, this, [this] {
        const QColor cur = ladderapp::EditorSettings::SfcBooleanColor();
        const QColor picked = QColorDialog::getColor(
            cur, this, tr("选择颜色"), QColorDialog::DontUseNativeDialog);
        if (!picked.isValid() || picked == cur) return;
        ladderapp::EditorSettings::SetSfcBooleanColor(picked);
        updateSfcBoolColor();
        ladderapp::EditorSettings::NotifyEditors();   // 打开中的 SFC 画布即时重绘
    });
    sfcBoolRow->addWidget(m_sfcBoolColor);
    sfcBoolRow->addStretch(1);
    sfcLay->addLayout(sfcBoolRow);

    // 属性列（对侧 OptionsHelper.PropertyWidth + Show.<类>.<属性>.Name/Value）。
    // 口径：Value 是主开关（Value 关 = 不建这一格，Name 也不生效），Name 只决定
    // 格里是否带"属性名: "前缀。只列我方模型里真实存在的属性。
    auto* sfcPropRow = new QHBoxLayout();
    sfcPropRow->addWidget(new QLabel(tr("属性列宽"), page));
    m_sfcPropW = new QSpinBox(page);
    m_sfcPropW->setObjectName(QStringLiteral("owSfcPropertyWidth"));
    m_sfcPropW->setRange(40, 400);
    m_sfcPropW->setSuffix(QStringLiteral(" px"));
    m_sfcPropW->setToolTip(
        tr("元素右侧属性列的宽度（CODESYS PropertyWidth，缺省 120 px）。"
           "只在该元素确有要显示的属性时占位。"));
    sfcPropRow->addWidget(m_sfcPropW);
    sfcPropRow->addStretch(1);
    sfcLay->addLayout(sfcPropRow);

    auto* propGrid = new QGridLayout();
    propGrid->addWidget(new QLabel(tr("显示属性（元素右侧属性列）"), page), 0, 0, 1, 3);
    propGrid->addWidget(new QLabel(tr("名称"), page), 1, 1);
    propGrid->addWidget(new QLabel(tr("值"), page), 1, 2);
    int propRow = 2;
    for (const auto& def : ladderapp::EditorSettings::SfcPropertyDefs()) {
        const QString cls = QString::fromLatin1(def.cls);
        const QString attr = QString::fromLatin1(def.attr);
        // 中文行名 + 对侧属性标识符（对侧 Show 表也是"属性标识符"这一档，
        // 标出来用户才分得清 Step/Transition 两个同名的 Comment）。
        QString label;
        if (cls == QLatin1String("Step") && attr == QLatin1String("Comment"))
            label = tr("步注释 (Comment)");
        else if (cls == QLatin1String("Step") && attr == QLatin1String("MinTime"))
            label = tr("最小激活时间 (MinTime)");
        else if (cls == QLatin1String("Step") && attr == QLatin1String("MaxTime"))
            label = tr("步超时 (MaxTime)");
        else if (cls == QLatin1String("Step") && attr == QLatin1String("EntryAction"))
            label = tr("入口动作 (EntryAction)");
        else if (cls == QLatin1String("Step") && attr == QLatin1String("ExitAction"))
            label = tr("出口动作 (ExitAction)");
        else if (cls == QLatin1String("Transition") && attr == QLatin1String("Comment"))
            label = tr("转换注释 (Comment)");
        else
            label = cls + QLatin1Char('.') + attr;
        propGrid->addWidget(new QLabel(label, page), propRow, 0);
        auto* showName = new QCheckBox(page);
        showName->setObjectName(QStringLiteral("owSfcShow_") + cls +
                                 QLatin1Char('_') + attr + QStringLiteral("_Name"));
        auto* showValue = new QCheckBox(page);
        showValue->setObjectName(QStringLiteral("owSfcShow_") + cls +
                                  QLatin1Char('_') + attr + QStringLiteral("_Value"));
        showName->setToolTip(tr("在属性值前加「属性名: 」前缀（仅在勾选「值」时生效）"));
        showValue->setToolTip(tr("在元素右侧显示该属性的值（主开关）"));
        propGrid->addWidget(showName, propRow, 1);
        propGrid->addWidget(showValue, propRow, 2);
        m_sfcShowName.push_back(showName);
        m_sfcShowValue.push_back(showValue);
        ++propRow;
    }
    sfcLay->addLayout(propGrid);
    // CalcActiveTransOnly 不在这里：它改生成码、随 SFC POU 存盘，入口在
    // SFC 工具栏的「SFC 选项…」（见 SfcChart::calcActiveTransOnly）。
    lay->addWidget(sfcBox);

    // ---- Function Block Diagram ----
    // CODESYS Options.ShowBoxIcon（默认开）：FBD 盒标题带左槽画块类型图标。
    // 纯显示属性，不落工程文件；后端四件套（EditorSettings 的读/写/默认/广播）早就齐了，
    // 这一行补的是入口 —— 没有它用户只能改注册表才能关掉图标。
    auto* fbdBox = new QGroupBox(tr("功能块图"), page);
    auto* fbdLay = new QHBoxLayout(fbdBox);
    m_fbdShowBoxIcon = new QCheckBox(tr("盒标题带显示类型图标"), page);
    // Stable, text-independent probe anchor (captions are translated; tests must not match text).
    m_fbdShowBoxIcon->setObjectName(QStringLiteral("owFbdShowBoxIcon"));
    m_fbdShowBoxIcon->setToolTip(tr("在 FBD 功能块标题带左槽画块类型图标（CODESYS ShowBoxIcon）；"
                                    "关掉只是不画图标，不影响引脚、程序与数据"));
    fbdLay->addWidget(m_fbdShowBoxIcon);
    fbdLay->addStretch(1);
    lay->addWidget(fbdBox);

    // ---- Print pagination ----
    // Shared by print and PDF export (EditorWindow::PaintGraphPages reads the
    // three keys when it paints); the algorithm lives in editor/PrintPaginate.h
    // and the defaults reproduce the historic output.
    auto* printBox = new QGroupBox(tr("打印分幅"), page);
    auto* printLay = new QVBoxLayout(printBox);
    auto* fitRow = new QHBoxLayout;
    fitRow->addWidget(new QLabel(tr("缩放方式"), page));
    m_printFit = new QComboBox(page);
    // data matches CODESYS' PrintFitMethod values (0 = Poster / 1 = Shrink)
    m_printFit->addItem(tr("海报式（1:1 实际尺寸，超出页面自动拼页）"),
                        int(ladderapp::PrintFit::Poster));
    m_printFit->addItem(tr("适应页宽（按页宽等比缩放，超长纵向续页）"),
                        int(ladderapp::PrintFit::Shrink));
    m_printFit->setToolTip(
        tr("海报式按 96dpi 基准 1:1 出图，内容比一页大就分幅拼页（CODESYS 的默认）；"
           "适应页宽是历史口径（超长梯级分多页，不整幅缩到一页上小到看不清）"));
    fitRow->addWidget(m_printFit, 1);
    printLay->addLayout(fitRow);
    m_printAvoidCut = new QCheckBox(tr("避免在元素中间分页（仅海报式）"), page);
    m_printAvoidCut->setObjectName(QStringLiteral("owPrintAvoidCut"));
    m_printAvoidCut->setToolTip(
        tr("分页切点在 ±5% 页边窗口内平移到最近的空白处，避免把元件/文本切成两半；"
           "窗口内没有空白就保持原位，并在页缘如实画连接标记"));
    printLay->addWidget(m_printAvoidCut);
    m_printMarkConnections =
        new QCheckBox(tr("分页切断内容时在页缘画连接标记"), page);
    m_printMarkConnections->setObjectName(QStringLiteral("owPrintMarkConnections"));
    m_printMarkConnections->setToolTip(
        tr("切口切断内容（导线/元件跨页）时，相邻两页的页缘各画一个指向邻页的"
           "红色三角，提示\"此边的内容接邻页\""));
    printLay->addWidget(m_printMarkConnections);
    lay->addWidget(printBox);
    // Enablement chain as in CODESYS (OptionControl.cs:145-147): avoidCut is
    // only checkable under Poster; markConnections hangs below avoidCut - but
    // our Shrink mode cuts content by nature, so that mode stays open too
    // (the relaxation sits at the tail, the reference shape is untouched).
    const auto updatePrintEnabled = [this] {
        const bool poster =
            m_printFit->currentData().toInt() == int(ladderapp::PrintFit::Poster);
        m_printAvoidCut->setEnabled(poster);
        m_printMarkConnections->setEnabled(!poster || m_printAvoidCut->isChecked());
    };
    connect(m_printFit, &QComboBox::currentIndexChanged, this,
            [updatePrintEnabled](int) { updatePrintEnabled(); });
    connect(m_printAvoidCut, &QCheckBox::toggled, this,
            [updatePrintEnabled](bool) { updatePrintEnabled(); });
    updatePrintEnabled();

    // ---- 语法配色 ----
    auto* colorBox = new QGroupBox(tr("语法配色"), page);
    auto* colorLay = new QVBoxLayout(colorBox);
    auto* cfgRow = new QHBoxLayout;
    cfgRow->addWidget(new QLabel(tr("配置对象"), page));
    m_cfgGroup = new QComboBox(page);
    // data：<0 = 源码高亮（TokenRole）；0..3 = EditorSettings::Canvas 的画布组
    m_cfgGroup->addItem(tr("源码高亮（ST / IL）"), -1);
    m_cfgGroup->addItem(tr("梯形图（LD）"), int(ladderapp::EditorSettings::Canvas::Ld));
    m_cfgGroup->addItem(tr("功能块图（FBD）"), int(ladderapp::EditorSettings::Canvas::Fbd));
    m_cfgGroup->addItem(tr("顺序功能图（SFC）"), int(ladderapp::EditorSettings::Canvas::Sfc));
    m_cfgGroup->addItem(tr("行号栏与调试"), int(ladderapp::EditorSettings::Canvas::Sidebar));
    cfgRow->addWidget(m_cfgGroup, 1);
    colorLay->addLayout(cfgRow);

    auto* palRow = new QHBoxLayout;
    palRow->addWidget(new QLabel(tr("正在编辑"), page));
    m_palDark = new QRadioButton(tr("深色主题配色"), page);
    m_palLight = new QRadioButton(tr("浅色主题配色"), page);
    palRow->addWidget(m_palDark);
    palRow->addWidget(m_palLight);
    palRow->addStretch(1);
    colorLay->addLayout(palRow);

    // 色块网格按组生成（各组角色数不同，切组时整格重建）；色块按钮即取色入口
    m_swatchHost = new QWidget(page);
    m_swatchGrid = new QGridLayout(m_swatchHost);
    m_swatchGrid->setHorizontalSpacing(12);
    colorLay->addWidget(m_swatchHost);
    RebuildSwatchGrid();
    auto* colorTip = new QLabel(
        tr("深/浅主题各存一套，随「主题」切换自动换用；未改过的角色用内置默认。"
           "改动即时生效，点「取消」可整体回退。"
           "梯形图/画布字体与像素网格、固定盒尺寸强耦合，不在此开放。"),
        page);
    colorTip->setObjectName(QStringLiteral("hintLabel"));
    colorTip->setWordWrap(true);
    colorLay->addWidget(colorTip);
    lay->addWidget(colorBox);
    lay->addStretch(1);

    // 深浅切换只换"正在编辑"的是哪一套，不动应用主题；切组重建色块网格
    connect(m_palDark, &QRadioButton::toggled, this,
            [this](bool on) { if (on) updateSwatches(); });
    connect(m_palLight, &QRadioButton::toggled, this,
            [this](bool on) { if (on) updateSwatches(); });
    connect(m_cfgGroup, &QComboBox::currentIndexChanged, this,
            [this](int) { RebuildSwatchGrid(); });

    // 字体/缩进/换行任一变化都即时生效（颜色在色块点击处单独处理）
    connect(m_fontFamily, &QComboBox::currentIndexChanged, this,
            [this](int) { applyEditorDraft(); });
    connect(m_fontSize, &QSpinBox::valueChanged, this,
            [this](int) { applyEditorDraft(); });
    connect(m_tabWidth, &QSpinBox::valueChanged, this,
            [this](int) { applyEditorDraft(); });
    connect(m_wrap, &QCheckBox::toggled, this, [this](bool) { applyEditorDraft(); });
    // LD 风格切换：写内存态后经既有广播链推给 EditorWindow → ladder 库绘制层
    connect(m_ldCodesys, &QRadioButton::toggled, this, [this](bool on) {
        if (!on) return;
        ladderapp::EditorSettings::SetLdCodesysStyle(true);
        ladderapp::EditorSettings::NotifyEditors();
    });
    connect(m_ldClassic, &QRadioButton::toggled, this, [this](bool on) {
        if (!on) return;
        ladderapp::EditorSettings::SetLdCodesysStyle(false);
        ladderapp::EditorSettings::NotifyEditors();
    });
    // SFC step-time display: memory state + the same broadcast chain down to the SFC scene.
    connect(m_sfcStepTime, &QCheckBox::toggled, this, [this](bool on) {
        ladderapp::EditorSettings::SetSfcStepTime(on);
        ladderapp::EditorSettings::NotifyEditors();
    });
    // SFC 画布几何六个数：改一个就整组交回去 + 广播一次（实时预览，与配色同一条链）
    for (QSpinBox* sp : {m_sfcStepW, m_sfcStepH, m_sfcActH,
                         m_sfcTransW, m_sfcTransH, m_sfcQualW})
        connect(sp, qOverload<int>(&QSpinBox::valueChanged), this,
                [this] { applySfcGeometry(); });
    // SFC 文本字体：与几何同一条实时预览链（改字号/字族立刻刷画布文本）
    connect(m_sfcFontFamily, &QComboBox::currentIndexChanged, this,
            [this](int) { applyEditorDraft(); });
    connect(m_sfcFontSize, &QSpinBox::valueChanged, this,
            [this](int) { applyEditorDraft(); });
    // 动作插入方式只落在内存态，下次开步属性对话框时读；不需要重绘画布，
    // 所以不走 NotifyEditors（与几何/字体那组区分开）。
    connect(m_sfcActionRefMethod, &QComboBox::currentIndexChanged, this,
            [this](int) {
                ladderapp::EditorSettings::SetSfcActionRefMethod(
                    m_sfcActionRefMethod->currentData().toInt());
            });
    // 属性列：宽度/每个 Show 开关都是实时预览（打开中的 SFC 画布立刻换装）。
    connect(m_sfcPropW, &QSpinBox::valueChanged, this, [this](int px) {
        ladderapp::EditorSettings::SetSfcPropertyWidth(px);
        ladderapp::EditorSettings::NotifyEditors();
    });
    {
        const auto& defs = ladderapp::EditorSettings::SfcPropertyDefs();
        for (size_t i = 0; i < defs.size() && i < size_t(m_sfcShowValue.size()); ++i) {
            const QString cls = QString::fromLatin1(defs[i].cls);
            const QString attr = QString::fromLatin1(defs[i].attr);
            auto apply = [this, i, cls, attr] {
                ladderapp::EditorSettings::SetSfcShowProperty(
                    cls, attr, m_sfcShowName[int(i)]->isChecked(),
                    m_sfcShowValue[int(i)]->isChecked());
                ladderapp::EditorSettings::NotifyEditors();
            };
            connect(m_sfcShowName[int(i)], &QCheckBox::toggled, this,
                    [apply](bool) { apply(); });
            connect(m_sfcShowValue[int(i)], &QCheckBox::toggled, this,
                    [apply](bool) { apply(); });
        }
    }
    // FBD box-type icon: memory state + the same broadcast chain down to the FBD canvas.
    connect(m_fbdShowBoxIcon, &QCheckBox::toggled, this, [this](bool on) {
        ladderapp::EditorSettings::SetFbdShowBoxIcon(on);
        ladderapp::EditorSettings::NotifyEditors();
    });
}

ladderapp::Theme OptionsDialog::editingTheme() const
{
    return m_palLight->isChecked() ? ladderapp::Theme::Light
                                   : ladderapp::Theme::Dark;
}

QColor OptionsDialog::colorValue(int role) const
{
    const int g = m_cfgGroup->currentData().toInt();
    if (g < 0) {
        return ladderapp::EditorSettings::TokenColor(
            static_cast<ladderapp::TokenRole>(role), editingTheme());
    }
    return ladderapp::EditorSettings::Canvas::Color(
        static_cast<ladderapp::EditorSettings::Canvas::Group>(g), role,
        editingTheme());
}

void OptionsDialog::setColorValue(int role, const QColor& c)
{
    const int g = m_cfgGroup->currentData().toInt();
    if (g < 0) {
        ladderapp::EditorSettings::SetTokenColor(
            static_cast<ladderapp::TokenRole>(role), editingTheme(), c);
        return;
    }
    ladderapp::EditorSettings::Canvas::SetColor(
        static_cast<ladderapp::EditorSettings::Canvas::Group>(g), role,
        editingTheme(), c);
}

void OptionsDialog::RebuildSwatchGrid()
{
    const int groupData = m_cfgGroup->currentData().toInt();
    const int roleCount =
        groupData < 0
            ? ladderapp::TokenRoleCount()
            : ladderapp::EditorSettings::Canvas::RoleCount(
                  static_cast<ladderapp::EditorSettings::Canvas::Group>(
                      groupData));

    // 清空旧格：布局 takeAt 只摘不管删，控件还挂在宿主上会按旧几何残留，
    // 与新网格叠影 —— 这里同步 delete（调用栈不在任何色块自己的槽里，安全）
    while (m_swatchGrid->count() > 0) {
        QLayoutItem* it = m_swatchGrid->takeAt(0);
        delete it->widget();
        delete it;
    }
    m_swatches.clear();

    for (int i = 0; i < roleCount; ++i) {
        const QString name =
            groupData < 0
                ? ladderapp::TokenRoleName(static_cast<ladderapp::TokenRole>(i))
                : ladderapp::EditorSettings::Canvas::RoleName(
                      static_cast<ladderapp::EditorSettings::Canvas::Group>(
                          groupData), i);
        auto* label = new QLabel(name, m_swatchHost);
        auto* swatch = new QPushButton(m_swatchHost);
        swatch->setFixedWidth(92);
        swatch->setToolTip(tr("点击修改颜色"));
        connect(swatch, &QPushButton::clicked, this, [this, i] {
            const QColor cur = colorValue(i);
            // 非原生对话框：跟 app 的深浅壳一致（原生 Windows 取色器不套 QSS）
            const QColor picked = QColorDialog::getColor(
                cur, this, tr("选择颜色"),
                QColorDialog::DontUseNativeDialog);
            if (!picked.isValid() || picked == cur) return;
            setColorValue(i, picked);
            updateSwatches();
            ladderapp::EditorSettings::NotifyEditors();   // LD/FBD/SFC/侧边栏换装
            StHighlighter::RetuneAll();
            IlHighlighter::RetuneAll();
        });
        m_swatches.append(swatch);
        m_swatchGrid->addWidget(label, i / 2, (i % 2) * 2);
        m_swatchGrid->addWidget(swatch, i / 2, (i % 2) * 2 + 1);
    }
    updateSwatches();
}

void OptionsDialog::updateSwatches()
{
    for (int i = 0; i < m_swatches.size(); ++i) {
        const QColor c = colorValue(i);
        m_swatches[i]->setText(c.name().toUpper());
        // 底色即色样，文字取对比色保证色名可读
        m_swatches[i]->setStyleSheet(QStringLiteral(
            "QPushButton{background:%1;color:%2;border:1px solid rgba(128,128,128,0.5);"
            "border-radius:3px;padding:1px 6px;}")
            .arg(c.name(),
                 c.lightness() < 140 ? QStringLiteral("white")
                                     : QStringLiteral("black")));
    }
}

// 与上面色块同一套画法：按钮底色即当前布尔字面量颜色，文字用对比色显示色名。
void OptionsDialog::updateSfcBoolColor()
{
    if (m_sfcBoolColor == nullptr) return;
    const QColor c = ladderapp::EditorSettings::SfcBooleanColor();
    m_sfcBoolColor->setText(c.name().toUpper());
    m_sfcBoolColor->setStyleSheet(QStringLiteral(
        "QPushButton{background:%1;color:%2;border:1px solid rgba(128,128,128,0.5);"
        "border-radius:3px;padding:1px 6px;}")
        .arg(c.name(),
             c.lightness() < 140 ? QStringLiteral("white")
                                 : QStringLiteral("black")));
}

// SFC 画布几何：控件六个数整组交回内存态并广播 —— 打开中的 SFC 画布在
// ApplyCanvasSettings 里重报图元边界，改一个数字就能看到步框真的变宽变高。
// 整组交（而不是六个各自 setter）是因为一次改动只该广播一次。
void OptionsDialog::applySfcGeometry()
{
    ladderapp::EditorSettings::SetSfcGeometry(
        m_sfcStepW->value(), m_sfcStepH->value(), m_sfcActH->value(),
        m_sfcTransW->value(), m_sfcTransH->value(), m_sfcQualW->value());
    ladderapp::EditorSettings::NotifyEditors();
}

void OptionsDialog::applyEditorDraft()
{
    if (m_fontFamily == nullptr) return;   // 构造期信号早于控件齐备
    ladderapp::EditorSettings::SetFont(m_fontFamily->currentText(),
                                       m_fontSize->value());
    ladderapp::EditorSettings::SetSfcFont(m_sfcFontFamily->currentText(),
                                          m_sfcFontSize->value());
    ladderapp::EditorSettings::SetIndent(m_tabWidth->value(),
                                         m_wrap->isChecked());
    ladderapp::EditorSettings::NotifyEditors();
    StHighlighter::RetuneAll();
    IlHighlighter::RetuneAll();
}

void OptionsDialog::Load()
{
    m_lang->setCurrentIndex(
        qMax(0, m_lang->findData(int(ladderapp::UiLanguagePref()))));
    m_dark->setChecked(ladderapp::CurrentTheme() == ladderapp::Theme::Dark);
    m_light->setChecked(ladderapp::CurrentTheme() == ladderapp::Theme::Light);
    const int radix = ladderapp::DisplayRadix();
    const int idx = m_radix->findData(radix);
    m_radix->setCurrentIndex(idx >= 0 ? idx : 0);

    // 编辑器页：先丢掉上次打开可能遗留的实时草稿（未点确定过的），再灌控件。
    // 屏蔽信号没必要——控件值此刻才等于内存态，重刷一遍编辑器是幂等的。
    ladderapp::EditorSettings::Reload();

    const QString family = ladderapp::EditorSettings::FontFamily();
    {
        // 灌值期间屏蔽信号：setCurrentIndex 会触发 applyEditorDraft，把控件
        // 此刻还停在初始位（字号下限 6 / 制表符 2 / 不换行）的值写回内存态，
        // 后面 setValue 再读回来就成了被污染的值（点"确定"还会落盘）。
        const QSignalBlocker b1(m_fontFamily), b2(m_fontSize),
            b3(m_tabWidth), b4(m_wrap), b5(m_ldCodesys), b6(m_ldClassic),
            b7(m_sfcStepTime), b8(m_fbdShowBoxIcon),
            b9(m_sfcStepW), b10(m_sfcStepH), b11(m_sfcActH),
            b12(m_sfcTransW), b13(m_sfcTransH), b14(m_sfcQualW),
            b15(m_sfcFontFamily), b16(m_sfcFontSize),
            b17(m_sfcActionRefMethod), b18(m_sfcPropW);
        int fi = m_fontFamily->findText(family);
        if (fi < 0) {   // 用户手改过注册表/字族不在固定宽度列表里：补进去保真显示
            m_fontFamily->addItem(family);
            fi = m_fontFamily->count() - 1;
        }
        m_fontFamily->setCurrentIndex(fi);
        m_fontSize->setValue(ladderapp::EditorSettings::FontPointSize());
        m_tabWidth->setValue(ladderapp::EditorSettings::TabWidth());
        m_wrap->setChecked(ladderapp::EditorSettings::LineWrap());
        (ladderapp::EditorSettings::LdCodesysStyle() ? m_ldCodesys : m_ldClassic)
            ->setChecked(true);
        m_sfcStepTime->setChecked(ladderapp::EditorSettings::SfcStepTime());
        m_fbdShowBoxIcon->setChecked(ladderapp::EditorSettings::FbdShowBoxIcon());
        m_sfcStepW->setValue(ladderapp::EditorSettings::SfcStepWidth());
        m_sfcStepH->setValue(ladderapp::EditorSettings::SfcStepHeight());
        m_sfcActH->setValue(ladderapp::EditorSettings::SfcActionHeight());
        m_sfcTransW->setValue(ladderapp::EditorSettings::SfcTransWidth());
        m_sfcTransH->setValue(ladderapp::EditorSettings::SfcTransHeight());
        m_sfcQualW->setValue(ladderapp::EditorSettings::SfcQualifierWidth());
        const QString sfcFamily = ladderapp::EditorSettings::SfcFontFamily();
        int sfi = m_sfcFontFamily->findText(sfcFamily);
        if (sfi < 0) {   // 系统定宽族/手改配置里的族不在固定宽度列表：补进去保真
            m_sfcFontFamily->addItem(sfcFamily);
            sfi = m_sfcFontFamily->count() - 1;
        }
        m_sfcFontFamily->setCurrentIndex(sfi);
        m_sfcFontSize->setValue(ladderapp::EditorSettings::SfcFontPointSize());
        const int ami = m_sfcActionRefMethod->findData(
            ladderapp::EditorSettings::SfcActionRefMethod());
        m_sfcActionRefMethod->setCurrentIndex(ami >= 0 ? ami : 2);
        m_sfcPropW->setValue(ladderapp::EditorSettings::SfcPropertyWidth());
        const auto& propDefs = ladderapp::EditorSettings::SfcPropertyDefs();
        for (size_t i = 0; i < propDefs.size() && i < size_t(m_sfcShowValue.size()); ++i) {
            const QString cls = QString::fromLatin1(propDefs[i].cls);
            const QString attr = QString::fromLatin1(propDefs[i].attr);
            const QSignalBlocker bn(m_sfcShowName[int(i)]);
            const QSignalBlocker bv(m_sfcShowValue[int(i)]);
            m_sfcShowName[int(i)]->setChecked(
                ladderapp::EditorSettings::SfcShowPropertyName(cls, attr));
            m_sfcShowValue[int(i)]->setChecked(
                ladderapp::EditorSettings::SfcShowPropertyValue(cls, attr));
        }
    }
    updateSfcBoolColor();
    // 默认编辑当前主题那一套（另一套随时可切过去改）
    (ladderapp::CurrentTheme() == ladderapp::Theme::Dark ? m_palDark : m_palLight)
        ->setChecked(true);
    updateSwatches();

    const QSettings s;
    m_restoreLayout->setChecked(
        s.value(QLatin1String(kKeyRestoreLayout), true).toBool());
    m_findCase->setChecked(s.value(QLatin1String(kKeyCase), false).toBool());
    m_findWord->setChecked(s.value(QLatin1String(kKeyWord), false).toBool());
    m_findRegex->setChecked(s.value(QLatin1String(kKeyRegex), false).toBool());
    m_autoDeclare->setChecked(s.value(QLatin1String(kKeyAutoDeclare), false).toBool());
    // Input-assistant switches (the same keys the DLL-side insertassistant.cpp
    // reads; both sites must share the defaults)
    m_iaAddressColumn->setChecked(
        s.value(QStringLiteral("ld/iaAddressColumn"), true).toBool());
    m_iaSeparateScopes->setChecked(
        s.value(QStringLiteral("ld/iaSeparateScopes"), false).toBool());
    m_iaKeywords->setChecked(
        s.value(QStringLiteral("ld/iaKeywords"), true).toBool());
    m_iaPouCategory->setChecked(
        s.value(QStringLiteral("ld/iaPouCategory"), true).toBool());
    m_iaKeywordCategory->setChecked(
        s.value(QStringLiteral("ld/iaKeywordCategory"), true).toBool());
    // Print pagination (read when print/export paints; both sites default to
    // Shrink with both switches off)
    {
        const int fit = s.value(QLatin1String(kKeyPrintFit),
                                int(ladderapp::PrintFit::Shrink))
                            .toInt();
        const int fi = m_printFit->findData(fit);
        m_printFit->setCurrentIndex(
            fi >= 0 ? fi
                    : qMax(0, m_printFit->findData(int(ladderapp::PrintFit::Shrink))));
        m_printAvoidCut->setChecked(
            s.value(QLatin1String(kKeyPrintAvoidCut), false).toBool());
        m_printMarkConnections->setChecked(
            s.value(QLatin1String(kKeyPrintMark), false).toBool());
    }
}

OptionsDialog::Values OptionsDialog::Get() const
{
    Values v;
    v.language = static_cast<ladderapp::UiLanguage>(m_lang->currentData().toInt());
    v.theme = m_light->isChecked() ? ladderapp::Theme::Light
                                   : ladderapp::Theme::Dark;
    v.radix = m_radix->currentData().toInt();
    v.restoreLayout = m_restoreLayout->isChecked();
    v.findCase = m_findCase->isChecked();
    v.findWord = m_findWord->isChecked();
    v.findRegex = m_findRegex->isChecked();
    v.autoDeclare = m_autoDeclare->isChecked();
    v.iaAddressColumn = m_iaAddressColumn->isChecked();
    v.iaSeparateScopes = m_iaSeparateScopes->isChecked();
    v.iaKeywords = m_iaKeywords->isChecked();
    v.iaPouCategory = m_iaPouCategory->isChecked();
    v.iaKeywordCategory = m_iaKeywordCategory->isChecked();
    v.printFit = m_printFit->currentData().toInt();
    v.printAvoidCut = m_printAvoidCut->isChecked();
    v.printMarkConnections = m_printMarkConnections->isChecked();
    return v;
}

void OptionsDialog::restoreDefaults()
{
    m_lang->setCurrentIndex(
        qMax(0, m_lang->findData(int(ladderapp::UiLanguage::Auto))));
    m_dark->setChecked(true);
    m_radix->setCurrentIndex(0);
    m_restoreLayout->setChecked(true);
    m_findCase->setChecked(false);
    m_findWord->setChecked(false);
    m_findRegex->setChecked(false);
    m_autoDeclare->setChecked(false);  // 内置默认 = 关（未声明名先弹窗问，确认才新增）
    // Input-assistant switches back to the built-in defaults (matching the
    // DLL-side Ia* defaults)
    m_iaAddressColumn->setChecked(true);
    m_iaSeparateScopes->setChecked(false);
    m_iaKeywords->setChecked(true);
    m_iaPouCategory->setChecked(true);
    // Print pagination back to the built-in defaults: Shrink (historic
    // recipe) + both switches off
    m_printFit->setCurrentIndex(
        qMax(0, m_printFit->findData(int(ladderapp::PrintFit::Shrink))));
    m_printAvoidCut->setChecked(false);
    m_printMarkConnections->setChecked(false);

    // 编辑器页：字体/缩进回内置默认并即时生效，配色两套全部回内置默认
    {
        // 同 Load()：灌值期间屏蔽信号，最后统一应用一次
        const QSignalBlocker b1(m_fontFamily), b2(m_fontSize),
            b3(m_tabWidth), b4(m_wrap), b5(m_ldCodesys), b6(m_ldClassic),
            b7(m_sfcStepTime), b8(m_fbdShowBoxIcon),
            b9(m_sfcStepW), b10(m_sfcStepH), b11(m_sfcActH),
            b12(m_sfcTransW), b13(m_sfcTransH), b14(m_sfcQualW),
            b15(m_sfcFontFamily), b16(m_sfcFontSize),
            b17(m_sfcActionRefMethod), b18(m_sfcPropW);
        const int fi = m_fontFamily->findText(QStringLiteral("Consolas"));
        m_fontFamily->setCurrentIndex(fi >= 0 ? fi : 0);
        m_fontSize->setValue(10);
        m_tabWidth->setValue(4);
        m_wrap->setChecked(true);
        m_ldCodesys->setChecked(true);   // 内置默认 = CODESYS 式
        m_sfcStepTime->setChecked(true); // built-in default = shown
        m_fbdShowBoxIcon->setChecked(true);  // CODESYS ShowBoxIcon default = on
        m_sfcStepW->setValue(120);
        m_sfcStepH->setValue(40);
        m_sfcActH->setValue(20);
        m_sfcTransW->setValue(48);
        m_sfcTransH->setValue(6);
        m_sfcQualW->setValue(0);      // 0 = 按限定符文本实测留位
        // SFC 文本字体回对侧缺省：系统定宽族 + 9pt（TextOptionsHelper 默认值）
        QString sfcDefFamily =
            QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
        if (sfcDefFamily.isEmpty()) sfcDefFamily = QStringLiteral("Consolas");
        int sfi = m_sfcFontFamily->findText(sfcDefFamily);
        if (sfi < 0) {
            m_sfcFontFamily->addItem(sfcDefFamily);
            sfi = m_sfcFontFamily->count() - 1;
        }
        m_sfcFontFamily->setCurrentIndex(sfi);
        m_sfcFontSize->setValue(9);
        const int defAmi = m_sfcActionRefMethod->findData(2);   // 对侧缺省 = 询问
        m_sfcActionRefMethod->setCurrentIndex(defAmi >= 0 ? defAmi : 2);
        m_sfcPropW->setValue(120);             // 对侧 PropertyWidth 缺省档
        for (size_t i = 0; i < size_t(m_sfcShowValue.size()); ++i) {
            const QSignalBlocker bn(m_sfcShowName[int(i)]);
            const QSignalBlocker bv(m_sfcShowValue[int(i)]);
            m_sfcShowName[int(i)]->setChecked(false);
            m_sfcShowValue[int(i)]->setChecked(false);
        }
    }
    ladderapp::EditorSettings::SetSfcPropertyWidth(120);
    for (const auto& def : ladderapp::EditorSettings::SfcPropertyDefs())
        ladderapp::EditorSettings::SetSfcShowProperty(
            QString::fromLatin1(def.cls), QString::fromLatin1(def.attr), false, false);
    ladderapp::EditorSettings::SetLdCodesysStyle(true);
    ladderapp::EditorSettings::SetSfcStepTime(true);
    ladderapp::EditorSettings::SetSfcGeometry(120, 40, 20, 48, 6, 0);
    ladderapp::EditorSettings::SetSfcActionRefMethod(2);
    ladderapp::EditorSettings::SetSfcBooleanColor(QColor(0x80, 0x80, 0x00));
    ladderapp::EditorSettings::SetFbdShowBoxIcon(true);
    ladderapp::EditorSettings::ResetAllColors();
    updateSfcBoolColor();
    updateSwatches();
    applyEditorDraft();
}

void OptionsDialog::reject()
{
    // 编辑器页是实时应用的：取消/关闭（Esc、标题栏 X 同路）先把磁盘上的值
    // 拉回来再广播一次，打开中的编辑器回到改动前的样子
    ladderapp::EditorSettings::Reload();
    ladderapp::EditorSettings::NotifyEditors();
    StHighlighter::RetuneAll();
    IlHighlighter::RetuneAll();
    MDialog::reject();
}

void OptionsDialog::SetShortcutRows(const QList<QPair<QString, QString>>& rows)
{
    m_keys->setRowCount(rows.size());
    for (int i = 0; i < rows.size(); ++i) {
        m_keys->setItem(i, 0, new QTableWidgetItem(rows[i].first));
        m_keys->setItem(i, 1, new QTableWidgetItem(rows[i].second));
    }
}
