#pragma once
// 数值进制切换（CODESYS 的"显示模式：十进制/十六进制/二进制"）：
// 在线监控变量表、调试监视表、设备管理器状态/强制页、视图菜单共用这同一份菜单，
// 勾选状态读的是 ladderapp::DisplayRadix()（进程级唯一状态源），选中后回调给宿主
// 面板去刷自己的表 —— 菜单本身不持有任何显示状态，四处菜单才漂移不了。
//
// 前缀口径与 common 的 FormatIntRadix 一致：十进制不给前缀、十六进制 16#…、
// 二进制 2#…（负数给补码位串，不是带符号十进制）。
#include <QMenu>
#include <QActionGroup>
#include <QPoint>
#include <QWidget>
#include <functional>

#include "AppIcons.h"
#include "ladderapp/common/IrModel.hpp"

// 往已有菜单里追加三个互斥单选动作（不建子菜单）
inline void AddRadixActions(QMenu* menu, const std::function<void(int)>& onPick)
{
    auto* group = new QActionGroup(menu);
    group->setExclusive(true);
    const struct {
        int radix;
        const char* text;
        const char* icon;
    } modes[] = {
        {10, QT_TRANSLATE_NOOP("QObject", "十进制显示（默认）"), "radix_dec"},
        {16, QT_TRANSLATE_NOOP("QObject", "十六进制显示（16#…）"), "radix_hex"},
        {2, QT_TRANSLATE_NOOP("QObject", "二进制显示（2#…）"), "radix_bin"},
    };
    const int cur = ladderapp::DisplayRadix();
    for (const auto& m : modes) {
        QAction* a = menu->addAction(QObject::tr(m.text));
        a->setIcon(AppIcons::Get(QLatin1String(m.icon)));
        // iconKey 记在属性上：挂在主窗口菜单栏时随主题刷新一起重取
        a->setProperty("iconKey", QLatin1String(m.icon));
        a->setCheckable(true);
        a->setChecked(m.radix == cur);
        group->addAction(a);
        // checked 由 QActionGroup 保证互斥；再判一次 isChecked 是防程序化触发
        // 时把已被组置反的项再报一次
        QObject::connect(a, &QAction::triggered, menu,
                         [a, radix = m.radix, onPick] {
                             if (onPick && a->isChecked()) onPick(radix);
                         });
    }
}

// 菜单栏/视图菜单：挂一层"显示模式"子菜单
inline void AttachDisplayModeMenu(QMenu* menu,
                                  const std::function<void(int)>& onPick)
{
    QMenu* sub = menu->addMenu(QObject::tr("显示模式"));
    sub->setIcon(AppIcons::Get(QStringLiteral("display_mode")));
    sub->setProperty("iconKey", QStringLiteral("display_mode"));
    AddRadixActions(sub, onPick);
}

// 表格右键：在点击位置弹出平铺菜单（控件右键不该再套一层子菜单）
inline void ShowRadixMenu(QWidget* host, const QPoint& pos,
                          const std::function<void(int)>& onPick)
{
    QMenu menu(host);
    AddRadixActions(&menu, onPick);
    menu.exec(host->mapToGlobal(pos));
}
