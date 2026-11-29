//-----------------------------------------------------------------------------
// Copyright 2007 Jonathan Westhues
//
// This file is part of LDmicro.
// 
// LDmicro is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// 
// LDmicro is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// 
// You should have received a copy of the GNU General Public License
// along with LDmicro.  If not, see <http://www.gnu.org/licenses/>.
//------
//
// Multiple language support. For every non-English language, we have a 
// table that maps the English strings to the translated strings. An
// internationalized version of the program will attempt to translate any
// string that is passed, using the appropriate (selected by a #define)
// table. If it fails then it just returns the English.
// Jonathan Westhues, Apr 2007
//
// i18n rework (2026-10-11): LDmicro's compile-time static language table retired; everything goes
// through the Qt translator (context = "Lang", provided by :/i18n/app_*.qm installed at editor
// startup; extraction chain: lupdate's -tr-function-alias "tr+=Tr"). With no translator installed
// or no match, the input string is returned as-is -- identical to the historical behavior.
// Translations are cached in a thread_local QMap -- node addresses survive later insertions, so
// returned values stay stable for the process lifetime; language switching is "restart to apply",
// so in-process caches never need invalidation.
//-----------------------------------------------------------------------------
#include "linuxUI.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <QByteArray>
#include <QCoreApplication>
#include <QMap>
#include "ldmicro.h"

namespace {

// 提取 printf 格式串里的转换序列（只留转换字符，顺序敏感；%% 是字面量不算）。
// 非法的 % 序列（中文里单独一个百分号、Qt 的 %1 占位符等）跳过那个 %，不当作转换。
QByteArray PrintfConversions(const QByteArray& s)
{
    static const char kConv[] = "diouxXeEfgGaAcspn";
    QByteArray out;
    const int n = s.size();
    for (int i = 0; i < n; ++i) {
        if (s.at(i) != '%')
            continue;
        int j = i + 1;
        while (j < n && (s.at(j) == '-' || s.at(j) == '+' || s.at(j) == ' ' ||
                         s.at(j) == '#' || s.at(j) == '0'))
            ++j;
        while (j < n && s.at(j) >= '0' && s.at(j) <= '9')
            ++j;
        if (j < n && s.at(j) == '.') {
            ++j;
            while (j < n && s.at(j) >= '0' && s.at(j) <= '9')
                ++j;
        }
        while (j < n && (s.at(j) == 'h' || s.at(j) == 'l' || s.at(j) == 'L' ||
                         s.at(j) == 'q' || s.at(j) == 'j' || s.at(j) == 'z' ||
                         s.at(j) == 't'))
            ++j;
        if (j >= n)
            break;
        if (s.at(j) == '%') {   // "%%"
            i = j;
            continue;
        }
        if (strchr(kConv, s.at(j)) != nullptr) {
            out.append(s.at(j));
            i = j;
        }
    }
    return out;
}

} // namespace

char *Lang::Tr(const char *in)
{
    if (!in)
        return const_cast<char *>("");
    static thread_local QMap<QByteArray, QByteArray> cache;
    const QByteArray key(in);
    QMap<QByteArray, QByteArray>::const_iterator it = cache.constFind(key);
    if (it == cache.constEnd()) {
        QByteArray translated = QCoreApplication::translate("Lang", in).toUtf8();
        // 译文随后会被 LdUtil::Error / Fatal 当 **printf 格式串**直接喂给 vsnprintf
        // （165 处调用点的历史约定）。译文多一个 %s 就会把整型实参当指针读，少一个则
        // 静默丢参数 —— 转换序列不一致时退回原文：显示英文好过崩溃或错诊断。
        // 只校验转换字符与顺序，不管宽度/精度（那两者变了不会读错实参）。
        if (PrintfConversions(translated) != PrintfConversions(key))
            translated = key;
        cache.insert(key, translated);
        it = cache.constFind(key);
    }
    return const_cast<char *>(it.value().constData());
}
