#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKRENDER_LIB)
#  define ZKRENDER_EXPORT Q_DECL_EXPORT
# else
#  define ZKRENDER_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKRENDER_EXPORT
#endif
