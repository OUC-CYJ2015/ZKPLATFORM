#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKI18N_LIB)
#  define ZKI18N_EXPORT Q_DECL_EXPORT
# else
#  define ZKI18N_EXPORT Q_DECL_IMPORT
# endif
#else
#  define ZKI18N_EXPORT
#endif
