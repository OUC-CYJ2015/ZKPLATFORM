#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKRES_LIB)
#  define ZKRES_EXPORT Q_DECL_EXPORT
# else
#  define ZKRES_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKRES_EXPORT
#endif
