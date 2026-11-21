#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKPLUGIN_LIB)
#  define ZKPLUGIN_EXPORT Q_DECL_EXPORT
# else
#  define ZKPLUGIN_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKPLUGIN_EXPORT
#endif
