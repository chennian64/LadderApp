#pragma once
// 主题模块：深色/浅色两套 QPalette + QSS（dark.qss / light.qss）。
// 切换经 QApplication::setPalette 全局换调色板：Qt 6 的 ApplicationPaletteChange
// 在 QWidget::event() 内部被 resolvePalette() 消化、不进 changeEvent()，
// 各自绘部件（标题栏图标 / FBD·SFC 画布 / 行号栏）改听 resolve 后补发的
// PaletteChange 自行换色。
class QApplication;

namespace ladderapp {

enum class Theme { Dark, Light };

// 当前主题（ApplySavedTheme 之后有效；未调用前缺省 Dark）
Theme CurrentTheme();

// 启动时调用一次：Fusion 风格 + 读取 QSettings 保存的主题并应用（缺省深色）。
// 同时安装菜单圆角过滤器：QSS 给 QMenu 画的圆角之外的区域没有像素填充，
// 弹窗不透明时 DWM 也不裁切圆角，四角会露出黑色楔形。把菜单弹窗设成逐像素
// 半透明（WA_TranslucentBackground + FramelessWindowHint，后者是 Qt 6 Windows
// 平台插件建分层窗口的必要条件），圆角外才是真正的透明。Polish 在原生窗口
// 创建之前，标志此时落定才生效。
void ApplySavedTheme(QApplication& app);

// 运行期切换主题：应用调色板 + 样式表并持久化到 QSettings。
void SwitchTheme(Theme t);

} // namespace ladderapp
