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
#include <QByteArray>
#include <QCoreApplication>
#include <QMap>
#include "ldmicro.h"

char *Lang::Tr(const char *in)
{
    if (!in)
        return const_cast<char *>("");
    static thread_local QMap<QByteArray, QByteArray> cache;
    const QByteArray key(in);
    QMap<QByteArray, QByteArray>::const_iterator it = cache.constFind(key);
    if (it == cache.constEnd()) {
        cache.insert(key, QCoreApplication::translate("Lang", in).toUtf8());
        it = cache.constFind(key);
    }
    return const_cast<char *>(it.value().constData());
}
