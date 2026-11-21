#ifndef ZKRIBBONAPPLICATIONBUTTON_H
#define ZKRIBBONAPPLICATIONBUTTON_H
#include <QToolButton>
#include "ZKRibbonGlobal.h"

/**
 * @brief The ZKRibbonApplicationButton class
 *
 * 默认的ApplicationButton,可以通过样式指定不一样的ApplicationButton
 */
class ZKRIBBON_EXPORT ZKRibbonApplicationButton : public QToolButton
{
    Q_OBJECT
public:
    explicit ZKRibbonApplicationButton(QWidget* parent = nullptr);
    explicit ZKRibbonApplicationButton(const QString& text, QWidget* parent = nullptr);
    explicit ZKRibbonApplicationButton(const QIcon& icon, const QString& text, QWidget* parent = nullptr);
    ~ZKRibbonApplicationButton();
};

#endif  // ZKRIBBONAPPLICATIONBUTTON_H
