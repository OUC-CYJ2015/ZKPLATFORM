#ifndef ZKRIBBONELEMENTFACTORY_H
#define ZKRIBBONELEMENTFACTORY_H
#include "ZKRibbonGlobal.h"
#include <QColor>
#include <QMargins>
#include <QSize>
#include <QScopedPointer>
#include "ZKRibbonBar.h"
#include "ZKRibbonPanel.h"
class QWidget;
class ZKRibbonBar;
class ZKRibbonTabBar;
class ZKRibbonApplicationButton;
class ZKRibbonCategory;
class ZKRibbonContextCategory;
class ZKRibbonPanel;
class ZKRibbonSeparatorWidget;
class ZKRibbonGallery;
class ZKRibbonGalleryGroup;
class ZKRibbonToolButton;
class ZKRibbonButtonGroupWidget;
class ZKRibbonStackedWidget;
class ZKRibbonQuickAccessBar;
class ZKRibbonPanelOptionButton;
class ZKRibbonSystemButtonBar;
class ZKRibbonTitleIconWidget;
class ZKRibbonPanelLabel;
/**
 * \if ENGLISH
 * @brief Factory class for creating ZKRibbon sub-elements
 * @details ZKRibbon creates all sub-elements through ZKRibbonElementFactory
 * @details Since ZKRibbonBar is a composite control composed of many sub-windows, some parts need this factory class to handle inheritance
 * @details For example, ZKRibbonCategory can be overloaded by overriding createRibbonCategory to return an instance of the overloaded class
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbon的子元素创建的工厂，ZKRibbon内部创建子元素都通过ZKRibbonElementFactory来创建
 * @details 由于ZKRibbonBar是一个复合控件，很多子窗口组合而成，有些部件的创建如果想继承，那么就需要这个工厂类来处理
 * @details 如ZKRibbonCategory，可以重载此类的createRibbonCategory,返回重载的类的实例
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonElementFactory
{
public:
    /// Constructor for ZKRibbonElementFactory
    ZKRibbonElementFactory();
    /// Destructor for ZKRibbonElementFactory
    virtual ~ZKRibbonElementFactory();
    /// Create ZKRibbonBar
    virtual ZKRibbonBar* createRibbonBar(QWidget* parent);
    /// Create ZKRibbonTabBar
    virtual ZKRibbonTabBar* createRibbonTabBar(QWidget* parent);
    /// Create ZKRibbonApplicationButton
    virtual ZKRibbonApplicationButton* createRibbonApplicationButton(QWidget* parent);
    /// Create ZKRibbonCategory
    virtual ZKRibbonCategory* createRibbonCategory(QWidget* parent);
    /// Create ZKRibbonContextCategory
    virtual ZKRibbonContextCategory* createRibbonContextCategory(QWidget* parent);
    /// Create ZKRibbonPanel
    virtual ZKRibbonPanel* createRibbonPanel(QWidget* parent);
    /// Create ZKRibbonSeparatorWidget
    virtual ZKRibbonSeparatorWidget* createRibbonSeparatorWidget(QWidget* parent);
    /// Create ZKRibbonGallery
    virtual ZKRibbonGallery* createRibbonGallery(QWidget* parent);
    /// Create ZKRibbonGalleryGroup
    virtual ZKRibbonGalleryGroup* createRibbonGalleryGroup(QWidget* parent);
    /// Create ZKRibbonToolButton
    virtual ZKRibbonToolButton* createRibbonToolButton(QWidget* parent);
    /// Create ZKRibbonStackedWidget
    virtual ZKRibbonStackedWidget* createRibbonStackedWidget(ZKRibbonBar* parent);
    /// Create ZKRibbonButtonGroupWidget
    virtual ZKRibbonButtonGroupWidget* createButtonGroupWidget(QWidget* parent);
    /// Create ZKRibbonQuickAccessBar
    virtual ZKRibbonQuickAccessBar* createQuickAccessBar(QWidget* parent);
    /// Create ZKRibbonSystemButtonBar
    virtual ZKRibbonSystemButtonBar* createWindowButtonGroup(QWidget* parent);
    /// Create ZKRibbonPanelOptionButton
    virtual ZKRibbonPanelOptionButton* createRibbonPanelOptionButton(ZKRibbonPanel* panel);
    /// Create ZKRibbonTitleIconWidget
    virtual ZKRibbonTitleIconWidget* createRibbonTitleIconWidget(QWidget* parent);
    /// Create ZKRibbonPanelLabel
    virtual ZKRibbonPanelLabel* createRibbonPanelLabel(QWidget* parent);
};

#endif  // ZKRIBBONELEMENTFACTORY_H
