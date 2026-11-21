#ifndef ZKRIBBONSEPARATORWIDGET_H
#define ZKRIBBONSEPARATORWIDGET_H
#include "ZKRibbonGlobal.h"
#include <QFrame>
#include <QStyleOption>

/**
 * \if ENGLISH
 * @brief Used to display separator lines
 * \endif
 *
 * \if CHINESE
 * @brief 用于显示分割线
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonSeparatorWidget : public QFrame
{
    Q_OBJECT
public:
    /// Constructor for ZKRibbonSeparatorWidget
    explicit ZKRibbonSeparatorWidget(QWidget* parent = nullptr);
    /// Destructor for ZKRibbonSeparatorWidget
    ~ZKRibbonSeparatorWidget();
};

#endif  // ZKRIBBONSEPARATORWIDGET_H
