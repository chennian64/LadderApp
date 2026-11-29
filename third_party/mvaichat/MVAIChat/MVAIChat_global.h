#pragma once

#include <QtCore/QtGlobal>

#if defined(MVAICHAT_LIBRARY)
#  define MVAICHAT_EXPORT Q_DECL_EXPORT
#else
#  define MVAICHAT_EXPORT Q_DECL_IMPORT
#endif
