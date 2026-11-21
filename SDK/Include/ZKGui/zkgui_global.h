#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKGUI_LIB)
#  define ZKGUI_EXPORT Q_DECL_EXPORT
# else
#  define ZKGUI_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKGUI_EXPORT
#endif
