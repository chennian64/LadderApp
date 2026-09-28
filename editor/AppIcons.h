#pragma once
// 内联 SVG 图标库（深色主题扁平风）：设备树 / 工具箱共用。
// Get(key) 用 QSvgRenderer 渲染 16/32/64 三档位图并缓存；未知 key 返回空 QIcon，
// 调用方可用 QIcon() 的空态兜底（树控件显示无图标而非崩溃）。
// 图形全部为 path/rect/circle（不使用 <text>，避免字体差异）。
#include <QIcon>
#include <QString>

namespace AppIcons {
QIcon Get(const QString& key);
}
