#include "ZKRibbonMenu.h"
#include <QWidgetAction>

/**
 * \if ENGLISH
 * @brief Constructor for ZKRibbonMenu
 * @param parent Parent widget
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonMenu 构造函数
 * @param parent 父窗口
 * \endif
 */
ZKRibbonMenu::ZKRibbonMenu(QWidget *parent) : QMenu(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

/**
 * \if ENGLISH
 * @brief Constructor for ZKRibbonMenu with title
 * @param title Menu title
 * @param parent Parent widget
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonMenu 构造函数（带标题）
 * @param title 菜单标题
 * @param parent 父窗口
 * \endif
 */
ZKRibbonMenu::ZKRibbonMenu(const QString& title, QWidget *parent) : QMenu(title, parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

/**
 * \if ENGLISH
 * @brief Destructor for ZKRibbonMenu
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonMenu 析构函数
 * \endif
 */
ZKRibbonMenu::~ZKRibbonMenu()
{
}

/**
 * \if ENGLISH
 * @brief Add a ZKRibbonMenu
 * @param menu ZKRibbonMenu pointer
 * @return QAction pointer
 * \endif
 *
 * \if CHINESE
 * @brief 添加一个ZKRibbonMenu
 * @param menu ZKRibbonMenu指针
 * @return QAction指针
 * \endif
 */
QAction *ZKRibbonMenu::addRibbonMenu(ZKRibbonMenu *menu)
{
    return (QMenu::addMenu(menu));
}

/**
 * \if ENGLISH
 * @brief Add a ZKRibbonMenu with title
 * @param title Menu title
 * @return ZKRibbonMenu pointer
 * \endif
 *
 * \if CHINESE
 * @brief 添加一个带标题的ZKRibbonMenu
 * @param title 菜单标题
 * @return ZKRibbonMenu指针
 * \endif
 */
ZKRibbonMenu *ZKRibbonMenu::addRibbonMenu(const QString& title)
{
    ZKRibbonMenu *menu = new ZKRibbonMenu(title, this);

    return (menu);
}

/**
 * \if ENGLISH
 * @brief Add a ZKRibbonMenu with icon and title
 * @param icon Menu icon
 * @param title Menu title
 * @return ZKRibbonMenu pointer
 * \endif
 *
 * \if CHINESE
 * @brief 添加一个带图标和标题的ZKRibbonMenu
 * @param icon 菜单图标
 * @param title 菜单标题
 * @return ZKRibbonMenu指针
 * \endif
 */
ZKRibbonMenu *ZKRibbonMenu::addRibbonMenu(const QIcon& icon, const QString& title)
{
    ZKRibbonMenu *menu = new ZKRibbonMenu(title, this);

    menu->setIcon(icon);
    return (menu);
}

/**
 * \if ENGLISH
 * @brief Add a widget to the menu
 * @param w Widget to add
 * @return QAction pointer
 * \endif
 *
 * \if CHINESE
 * @brief 向菜单添加一个部件
 * @param w 要添加的部件
 * @return QAction指针
 * \endif
 */
QAction *ZKRibbonMenu::addWidget(QWidget *w)
{
    QWidgetAction *action = new QWidgetAction(this);

    action->setDefaultWidget(w);
    addAction(action);
    return (action);
}
