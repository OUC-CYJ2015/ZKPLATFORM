#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKAPP_LIB)
#  define ZKAPP_EXPORT Q_DECL_EXPORT
# else
#  define ZKAPP_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKAPP_EXPORT
#endif
