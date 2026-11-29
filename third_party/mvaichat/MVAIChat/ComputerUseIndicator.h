#pragma once

#include <QString>

class QJsonArray;
class FileToolEngine;

// 计算机使用类工具（screenshot / mouse_* / keyboard_type / key_press）执行期间的
// 全局置顶提示条。AI 在前台操作其他应用（聊天窗口被遮挡或在后台）时，用户必须
// 能在屏幕最前方看到"程序正在操作你的电脑"。
//
// 渲染在专属线程：主代理的工具在 GUI 线程同步执行（SendInput 前后 msleep、
// grabWindow），主线程阻塞期间 Qt 派发不了 paint 事件——横幅若建在主线程，会
// 等操作结束之后才画出来。独立线程 + 点击穿透（Qt::WindowTransparentForInput）
// 保证提示条不挡 AI 的点击落点、不抢焦点、不进任务栏/Alt-Tab。
namespace ComputerUseIndicator {

// 鼠标/键盘操作开始：引用计数 +1，横幅置顶常驻（异步投递，不阻塞调用方）
void pushActivity(const QString& toolName);

// 截图前提示：显示"AI 正在截取屏幕"，等横幅绘制完成并短暂停留后自动隐藏
// （阻塞直至隐藏完成），保证 grabWindow 拍到的画面不含提示条
void pushCaptureNotice(const QString& toolName);

// 操作结束：引用计数 -1，归零后延迟撤下（连续"截图→点击"操作间不闪烁）
void popActivity();

// 截屏前暂时隐藏提示条（阻塞直至隐藏生效，不改引用计数）——提示条常驻屏幕
// 顶部，若不隐藏会被 grabWindow 拍进发给模型的截图里，污染模型视野。
// 提示条未显示时为空操作。
void concealForCapture();

// 截屏后恢复显示（仅当仍有活动操作引用时）
void restoreAfterCapture();

// 动作后自动状态截图：截屏并把结果并入 post_action_state 字段，返回新的工具结果 JSON 串。
// 内部完成"隐藏提示条 → 截屏 → 恢复"的完整时序。失败、非主线程或结果不是 JSON 对象时
// 原样返回（动作本身可能已生效，不应因截屏失败而视为动作失败）。
// screenIndex < 0 时按结果里的 "screen" 字段选屏（鼠标/键盘动作落在光标所在屏）。
// 主代理（ToolExecutionDispatcher）与子代理（SubagentSession）共用此实现 —— 此前子代理
// 各写各的，漏掉了这一步，导致 system_computer_use.txt 承诺的"附带截图"不存在。
QString captureAndMergePostActionState(FileToolEngine* engine,
                                       const QString& toolName,
                                       const QString& resultJson,
                                       int screenIndex,
                                       QJsonArray* imagesOut);

} // namespace ComputerUseIndicator
