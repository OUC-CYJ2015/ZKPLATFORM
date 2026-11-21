#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKRIBBON_LIB)
#  define ZKRIBBON_EXPORT Q_DECL_EXPORT
# else
#  define ZKRIBBON_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKRIBBON_EXPORT
#endif
