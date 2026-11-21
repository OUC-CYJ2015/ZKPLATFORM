#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKGEOM_LIB)
#  define ZKGEOM_EXPORT Q_DECL_EXPORT
# else
#  define ZKGEOM_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKGEOM_EXPORT
#endif
