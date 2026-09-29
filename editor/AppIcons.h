#pragma once
// 内联 SVG 图标库：设备树 / 工具箱 / 工具条共用。
// Get(key) 用 QSvgRenderer 渲染 16/32/64 三档位图并缓存；未知 key 返回空 QIcon，
// 调用方可用 QIcon() 的空态兜底（树控件显示无图标而非崩溃）。
// 图形全部为 path/rect/circle（不使用 <text>，避免字体差异）。
// 图标里的前景线（墨线）按当前主题取色：浅色主题深板岩、深色主题亮线。
#include <QIcon>
#include <QString>

namespace AppIcons {
QIcon Get(const QString& key);
// 切换主题后调用：清空图标缓存，之后重新 Get 会按新主题取墨线色。
// 已持有旧图标的控件需要自行再取一次（见 EditorWindow::refreshToolBarIcons）。
void RetuneAll();
}
