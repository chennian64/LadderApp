#include "OptionsDialog.h"

#include "EditorSettings.h"
#include "IlHighlighter.h"
#include "OperandSizesDialog.h"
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

    // ---- Sequential Function Chart ----
    auto* sfcBox = new QGroupBox(tr("顺序功能图"), page);
    auto* sfcLay = new QHBoxLayout(sfcBox);
    m_sfcStepTime = new QCheckBox(tr("显示在线步时间"), page);
    // Stable, text-independent probe anchor (captions are translated; tests must not match text).
    m_sfcStepTime->setObjectName(QStringLiteral("owSfcStepTime"));
    m_sfcStepTime->setToolTip(tr("在线时在每个步下方显示累计激活时间（CODESYS ShowOnlineStepTime）；"
                                 "关掉只是不显示，不影响程序与数据"));
    sfcLay->addWidget(m_sfcStepTime);
    sfcLay->addStretch(1);
    lay->addWidget(sfcBox);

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

void OptionsDialog::applyEditorDraft()
{
    if (m_fontFamily == nullptr) return;   // 构造期信号早于控件齐备
    ladderapp::EditorSettings::SetFont(m_fontFamily->currentText(),
                                       m_fontSize->value());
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
            b7(m_sfcStepTime);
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
    }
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

    // 编辑器页：字体/缩进回内置默认并即时生效，配色两套全部回内置默认
    {
        // 同 Load()：灌值期间屏蔽信号，最后统一应用一次
        const QSignalBlocker b1(m_fontFamily), b2(m_fontSize),
            b3(m_tabWidth), b4(m_wrap), b5(m_ldCodesys), b6(m_ldClassic),
            b7(m_sfcStepTime);
        const int fi = m_fontFamily->findText(QStringLiteral("Consolas"));
        m_fontFamily->setCurrentIndex(fi >= 0 ? fi : 0);
        m_fontSize->setValue(10);
        m_tabWidth->setValue(4);
        m_wrap->setChecked(true);
        m_ldCodesys->setChecked(true);   // 内置默认 = CODESYS 式
        m_sfcStepTime->setChecked(true); // built-in default = shown
    }
    ladderapp::EditorSettings::SetLdCodesysStyle(true);
    ladderapp::EditorSettings::SetSfcStepTime(true);
    ladderapp::EditorSettings::ResetAllColors();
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
