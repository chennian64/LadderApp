#pragma once
// 主题模块：深色/浅色两套 QPalette + QSS（dark.qss / light.qss）。
// 切换经 QApplication::setPalette 全局换调色板：Qt 6 的 ApplicationPaletteChange
// 在 QWidget::event() 内部被 resolvePalette() 消化、不进 changeEvent()，
// 各自绘部件（标题栏图标 / FBD·SFC 画布 / 行号栏）改听 resolve 后补发的
// PaletteChange 自行换色。
class QApplication;
class QColor;
class QString;
class QWidget;

namespace ladderapp {

enum class Theme { Dark, Light };

// 跨深浅主题的语义色角色（均保证深浅背景下 WCAG 对比度达标，避免内联硬编码色在浅色/深色下发糊）
enum class SemanticRole {
    Success,      // 运行中 / 已连接 / ON
    Warning,      // 警告 / 暂停 / 占用 / 过滤激活
    Error,        // 错误 / 故障 / 停止 / 危险提示
    Muted,        // 离线 / 停用 / 次要文本
    Info,         // 信息 / 强调色
    SearchHitBg,  // 表格搜索命中底色
    ErrorRowBg,   // 未确认错误行底色
};

// 当前主题（ApplySavedTheme 之后有效；未调用前缺省 Dark）
Theme CurrentTheme();
void SetCurrentTheme(Theme t);

// 取当前主题下的高对比度语义色 / "#rrggbb" 十六进制串
QColor SemanticColor(SemanticRole role);
QString SemanticHex(SemanticRole role);

// 启动时调用一次：Fusion 风格 + 读取 QSettings 保存的主题并应用（缺省深色）。
// 同时安装圆角弹窗过滤器（QMenu + QComboBox 下拉）：QSS 给弹窗画的圆角之外的
// 区域没有像素填充，弹窗不透明时 DWM 也不裁切圆角，四角会露出黑色楔形。把弹窗
// 设成逐像素半透明（WA_TranslucentBackground + FramelessWindowHint，后者是 Qt 6
// Windows 平台插件建分层窗口的必要条件），圆角外才是真正的透明。Polish 在原生
// 窗口创建之前，标志此时落定才生效。
// QComboBox 下拉另外还要拦掉容器自己的 Paint：它那层直角底板是 Fusion 在
// QComboBoxPrivateContainer::paintEvent 里单独画的，QSS 命中不到这个私有类。
// 非可编辑的 combo 还会把默认的菜单式项委托换成自定义 QStyledItemDelegate：否则
// 行是按 CE_MenuItem 画的，只有一圈直角描边，QSS 的 ::item 圆角/选中色都不生效；
// 同时该委托会摘掉 State_HasFocus，避免弹窗吃焦点后在选中行里多画一块浅色小方框。
void ApplySavedTheme(QApplication& app);

// 运行期切换主题：应用调色板 + 样式表并持久化到 QSettings。
void SwitchTheme(Theme t);

// 仅对指定根控件（及子树）应用调色板与 QSS，不污染外部 Qt 宿主的 qApp 全局样式。
void ApplyThemeToWidget(QWidget* root, Theme t);

} // namespace ladderapp
