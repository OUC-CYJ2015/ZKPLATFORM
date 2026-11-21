#include "ZKRibbonElementFactory.h"
#include <QApplication>
#include <QFontMetrics>
#include "ZKRibbonApplicationButton.h"
#include "ZKRibbonBar.h"
#include "ZKRibbonTabBar.h"
#include "ZKRibbonCategory.h"
#include "ZKRibbonContextCategory.h"
#include "ZKRibbonSeparatorWidget.h"
#include "ZKRibbonGallery.h"
#include "ZKRibbonGalleryGroup.h"
#include "ZKRibbonToolButton.h"
#include "ZKRibbonButtonGroupWidget.h"
#include "ZKRibbonStackedWidget.h"
#include "ZKRibbonQuickAccessBar.h"
#include "ZKRibbonPanelOptionButton.h"
#include "ZKRibbonPanelLayout.h"
#include "ZKRibbonSystemButtonBar.h"
#include "ZKRibbonTitleIconWidget.h"

/**
 * \if ENGLISH
 * @brief Constructor for ZKRibbonElementFactory
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonElementFactory 构造函数
 * \endif
 */
ZKRibbonElementFactory::ZKRibbonElementFactory()
{
}

/**
 * \if ENGLISH
 * @brief Destructor for ZKRibbonElementFactory
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonElementFactory 析构函数
 * \endif
 */
ZKRibbonElementFactory::~ZKRibbonElementFactory()
{
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonBar
 * @param parent Parent widget
 * @return ZKRibbonBar pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonBar
 * @param parent 父窗口
 * @return ZKRibbonBar指针
 * \endif
 */
ZKRibbonBar* ZKRibbonElementFactory::createRibbonBar(QWidget* parent)
{
    return (new ZKRibbonBar(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonTabBar
 * @param parent Parent widget
 * @return ZKRibbonTabBar pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonTabBar
 * @param parent 父窗口
 * @return ZKRibbonTabBar指针
 * \endif
 */
ZKRibbonTabBar* ZKRibbonElementFactory::createRibbonTabBar(QWidget* parent)
{
    return (new ZKRibbonTabBar(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonApplicationButton
 * @param parent Parent widget
 * @return ZKRibbonApplicationButton pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonApplicationButton
 * @param parent 父窗口
 * @return ZKRibbonApplicationButton指针
 * \endif
 */
ZKRibbonApplicationButton* ZKRibbonElementFactory::createRibbonApplicationButton(QWidget* parent)
{
    return (new ZKRibbonApplicationButton(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonCategory
 * @param parent Parent widget
 * @return ZKRibbonCategory pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonCategory
 * @param parent 父窗口
 * @return ZKRibbonCategory指针
 * \endif
 */
ZKRibbonCategory* ZKRibbonElementFactory::createRibbonCategory(QWidget* parent)
{
    return (new ZKRibbonCategory(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonContextCategory
 * @param parent Parent widget
 * @return ZKRibbonContextCategory pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonContextCategory
 * @param parent 父窗口
 * @return ZKRibbonContextCategory指针
 * \endif
 */
ZKRibbonContextCategory* ZKRibbonElementFactory::createRibbonContextCategory(QWidget* parent)
{
    return (new ZKRibbonContextCategory(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonPanel
 * @param parent Parent widget
 * @return ZKRibbonPanel pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonPanel
 * @param parent 父窗口
 * @return ZKRibbonPanel指针
 * \endif
 */
ZKRibbonPanel* ZKRibbonElementFactory::createRibbonPanel(QWidget* parent)
{
    return (new ZKRibbonPanel(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonSeparatorWidget
 * @param parent Parent widget
 * @return ZKRibbonSeparatorWidget pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonSeparatorWidget
 * @param parent 父窗口
 * @return ZKRibbonSeparatorWidget指针
 * \endif
 */
ZKRibbonSeparatorWidget* ZKRibbonElementFactory::createRibbonSeparatorWidget(QWidget* parent)
{
    return (new ZKRibbonSeparatorWidget(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonGallery
 * @param parent Parent widget
 * @return ZKRibbonGallery pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonGallery
 * @param parent 父窗口
 * @return ZKRibbonGallery指针
 * \endif
 */
ZKRibbonGallery* ZKRibbonElementFactory::createRibbonGallery(QWidget* parent)
{
    return (new ZKRibbonGallery(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonGalleryGroup
 * @param parent Parent widget
 * @return ZKRibbonGalleryGroup pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonGalleryGroup
 * @param parent 父窗口
 * @return ZKRibbonGalleryGroup指针
 * \endif
 */
ZKRibbonGalleryGroup* ZKRibbonElementFactory::createRibbonGalleryGroup(QWidget* parent)
{
    return (new ZKRibbonGalleryGroup(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonToolButton
 * @param parent Parent widget
 * @return ZKRibbonToolButton pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonToolButton
 * @param parent 父窗口
 * @return ZKRibbonToolButton指针
 * \endif
 */
ZKRibbonToolButton* ZKRibbonElementFactory::createRibbonToolButton(QWidget* parent)
{
    return (new ZKRibbonToolButton(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonStackedWidget
 * @param parent ZKRibbonBar parent
 * @return ZKRibbonStackedWidget pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonStackedWidget
 * @param parent ZKRibbonBar父窗口
 * @return ZKRibbonStackedWidget指针
 * \endif
 */
ZKRibbonStackedWidget* ZKRibbonElementFactory::createRibbonStackedWidget(ZKRibbonBar* parent)
{
    return (new ZKRibbonStackedWidget(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonButtonGroupWidget
 * @param parent Parent widget
 * @return ZKRibbonButtonGroupWidget pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonButtonGroupWidget
 * @param parent 父窗口
 * @return ZKRibbonButtonGroupWidget指针
 * \endif
 */
ZKRibbonButtonGroupWidget* ZKRibbonElementFactory::createButtonGroupWidget(QWidget* parent)
{
    return (new ZKRibbonButtonGroupWidget(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonQuickAccessBar
 * @param parent Parent widget
 * @return ZKRibbonQuickAccessBar pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonQuickAccessBar
 * @param parent 父窗口
 * @return ZKRibbonQuickAccessBar指针
 * \endif
 */
ZKRibbonQuickAccessBar* ZKRibbonElementFactory::createQuickAccessBar(QWidget* parent)
{
    return (new ZKRibbonQuickAccessBar(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonSystemButtonBar
 * @param parent Parent widget
 * @return ZKRibbonSystemButtonBar pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonSystemButtonBar
 * @param parent 父窗口
 * @return ZKRibbonSystemButtonBar指针
 * \endif
 */
ZKRibbonSystemButtonBar* ZKRibbonElementFactory::createWindowButtonGroup(QWidget* parent)
{
    return (new ZKRibbonSystemButtonBar(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonPanelOptionButton
 * @param panel Associated panel
 * @return ZKRibbonPanelOptionButton pointer
 * @sa ZKRibbonPanelOptionButton
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonPanelOptionButton
 * @param panel 附属的panel
 * @return ZKRibbonPanelOptionButton指针
 * @sa ZKRibbonPanelOptionButton
 * \endif
 */
ZKRibbonPanelOptionButton* ZKRibbonElementFactory::createRibbonPanelOptionButton(ZKRibbonPanel* panel)
{
    return (new ZKRibbonPanelOptionButton(panel));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonTitleIconWidget
 * @param parent Parent widget
 * @return ZKRibbonTitleIconWidget pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonTitleIconWidget
 * @param parent 父窗口
 * @return ZKRibbonTitleIconWidget指针
 * \endif
 */
ZKRibbonTitleIconWidget* ZKRibbonElementFactory::createRibbonTitleIconWidget(QWidget* parent)
{
    return (new ZKRibbonTitleIconWidget(parent));
}

/**
 * \if ENGLISH
 * @brief Create ZKRibbonPanelLabel
 * @param parent Parent widget
 * @return ZKRibbonPanelLabel pointer
 * \endif
 *
 * \if CHINESE
 * @brief 创建ZKRibbonPanelLabel
 * @param parent 父窗口
 * @return ZKRibbonPanelLabel指针
 * \endif
 */
ZKRibbonPanelLabel* ZKRibbonElementFactory::createRibbonPanelLabel(QWidget* parent)
{
    return (new ZKRibbonPanelLabel(parent));
}
