#pragma once

#include <QtCore/QtGlobal>

#if defined(MVUTIL_LIBRARY)
#  define MVUTIL_EXPORT Q_DECL_EXPORT
#else
#  define MVUTIL_EXPORT Q_DECL_IMPORT
#endif
