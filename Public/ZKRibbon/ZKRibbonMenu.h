#ifndef ZKRIBBONMENU_H
#define ZKRIBBONMENU_H
#include "ZKRibbonGlobal.h"
#include <QMenu>

/**
 * \if ENGLISH
 * @brief Menu used in Ribbon interface
 * Can be styled via StyleSheet without affecting QMenu
 * \endif
 *
 * \if CHINESE
 * @brief 用在ribbon的menu
 * 可以通过StyleSheet设置样式而不影响QMenu
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonMenu : public QMenu
{
    Q_OBJECT
public:
    /// Constructor for ZKRibbonMenu
    explicit ZKRibbonMenu(QWidget* parent = nullptr);
    /// Constructor for ZKRibbonMenu with title
    explicit ZKRibbonMenu(const QString& title, QWidget* parent = nullptr);
    /// Destructor for ZKRibbonMenu
    ~ZKRibbonMenu();
    /// Add a submenu to this menu
    QAction* addRibbonMenu(ZKRibbonMenu* menu);
    /// Create and add a submenu with the given title
    ZKRibbonMenu* addRibbonMenu(const QString& title);
    /// Create and add a submenu with the given icon and title
    ZKRibbonMenu* addRibbonMenu(const QIcon& icon, const QString& title);
    /// Add a custom widget to the menu
    QAction* addWidget(QWidget* w);
};

#endif  // ZKRIBBONMENU_H
