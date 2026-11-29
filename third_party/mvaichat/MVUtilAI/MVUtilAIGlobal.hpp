#pragma once
#include <QtCore/QtGlobal>

#if defined(MVUTILAI_LIBRARY)
#  define MVUTILAI_EXPORT Q_DECL_EXPORT
#else
#  define MVUTILAI_EXPORT Q_DECL_IMPORT
#endif
