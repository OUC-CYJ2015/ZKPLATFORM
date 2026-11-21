#pragma once

#include <QtCore/qglobal.h>

#ifndef BUILD_STATIC
# if defined(ZKUICONTROLS_LIB)
#  define ZKUICONTROLS_EXPORT Q_DECL_EXPORT
# else
#  define ZKUICONTROLS_EXPORT Q_DECL_IMPORT
# endif
#else
# define ZKUICONTROLS_EXPORT
#endif
