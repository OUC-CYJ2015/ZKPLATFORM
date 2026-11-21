#ifndef ZKCOLORWIDGETSGLOBAL_H
#define ZKCOLORWIDGETSGLOBAL_H

#include "../zkribbon_global.h"
#include <QScopedPointer>

/**
 * @def color-widgets的数字版本 MAJ.MIN.PAT
 */
#ifndef ZK_COLOR_WIDGETS_VERSION_MAJ
#define ZK_COLOR_WIDGETS_VERSION_MAJ 0
#endif
/**
 * @def color-widgets的数字版本 MAJ.MIN.PAT
 */
#ifndef ZK_COLOR_WIDGETS_VERSION_MIN
#define ZK_COLOR_WIDGETS_VERSION_MIN 1
#endif
/**
 * @def color-widgets的数字版本 MAJ.MIN.PAT
 */
#ifndef ZK_COLOR_WIDGETS_VERSION_PAT
#define ZK_COLOR_WIDGETS_VERSION_PAT 0
#endif

/**
 * @def   模仿Q_DECLARE_PRIVATE，但不用前置声明而是作为一个内部类
 */
#ifndef ZK_COLOR_WIDGETS_DECLARE_PRIVATE
#define ZK_COLOR_WIDGETS_DECLARE_PRIVATE(classname)                                                                    \
    class PrivateData;                                                                                                 \
    friend class classname::PrivateData;                                                                               \
    QScopedPointer< PrivateData > d_ptr;
#endif
/**
 * @def   模仿Q_DECLARE_PUBLIC
 */
#ifndef ZK_COLOR_WIDGETS_DECLARE_PUBLIC
#define ZK_COLOR_WIDGETS_DECLARE_PUBLIC(classname)                                                                     \
    friend class classname;                                                                                            \
    classname* q_ptr { nullptr };
#endif

#if (__cplusplus >= 201703L) || (defined(_MSVC_LANG) && _MSVC_LANG >= 201703L)
#ifndef ZKcolor_as_const
#define ZKcolor_as_const std::as_const
#endif
#else
// C++14 及以下版本使用 Qt 的 qwt_as_const
#ifndef ZKcolor_as_const
#define ZKcolor_as_const qAsConst
#endif
#endif

#endif  // ZKCOLORWIDGETSGLOBAL_H
