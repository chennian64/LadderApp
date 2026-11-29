#ifndef MDDEFINES_H
#define MDDEFINES_H
#include <QtCore/qglobal.h>
#if defined(MDLIB_LIBRARY)
#  define MDLIB_EXPORT Q_DECL_EXPORT
#else
#  define MDLIB_EXPORT Q_DECL_IMPORT
#endif
#endif // MDDEFINES_H
