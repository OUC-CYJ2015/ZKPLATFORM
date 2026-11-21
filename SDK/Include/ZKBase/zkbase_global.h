#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKBASE_LIB)
#  define ZKBASE_EXPORT Q_DECL_EXPORT
# else
#  define ZKBASE_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKBASE_EXPORT
#endif
