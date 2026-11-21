#ifndef ZKRIBBONBARLAYOUT_H
#define ZKRIBBONBARLAYOUT_H

#include "ZKRibbonGlobal.h"
#include "ZKRibbonBar.h"
#include <QLayout>
#include <QPointer>

class ZKRibbonTabBar;
class ZKRibbonStackedWidget;
class ZKRibbonQuickAccessBar;
class ZKRibbonButtonGroupWidget;
class ZKRibbonContextCategory;

/**
 * \if ENGLISH
 * @brief Layout class for ZKRibbonBar
 * @details This class handles the layout of all components in the ribbon bar, including title bar, tab bar, quick access bar, and categories.
 * \endif
 * 
 * \if CHINESE
 * @brief ZKRibbonBar 的布局类
 * @details 此类处理功能区栏中所有组件的布局，包括标题栏、标签栏、快速访问栏和类别。
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonBarLayout : public QLayout
{
	Q_OBJECT
	ZK_RIBBON_DECLARE_PRIVATE(ZKRibbonBarLayout)
public:
	// Constructor for ZKRibbonBarLayout
	explicit ZKRibbonBarLayout(ZKRibbonBar* parent);
	// Destructor for ZKRibbonBarLayout
	virtual ~ZKRibbonBarLayout();

	// QLayout interface implementations
	// Add a layout item
	void addItem(QLayoutItem* item) override;
	// Get the layout item at the specified index
	QLayoutItem* itemAt(int index) const override;
	// Take and remove the layout item at the specified index
	QLayoutItem* takeAt(int index) override;
	// Get the number of layout items
	int count() const override;
	// Get the recommended size for the layout
	QSize sizeHint() const override;
	// Get the minimum size for the layout
	QSize minimumSize() const override;
	// Set the geometry of the layout
	void setGeometry(const QRect& rect) override;

	// Perform the layout
	virtual void doLayout();

	// Style related methods
	// Check if the current style is loose style
	bool isLooseStyle() const;
	// Check if the current style is compact style
	bool isCompactStyle() const;

	// Title rectangle
	// Get the title rectangle
	const QRect& titleRect() const;

	// Calculate minimum TabBar width
	int calcMinTabBarWidth() const;

	// Reset size, called when ribbon mode changes
	void resetSize();

	// Update title rectangle
	void layoutTitleRect();

	// Adjust StackedContainerWidget position
	void layoutStackedContainerWidget();

	// Re-layout category, called when category alignment changes
	void layoutCategory();

	// Set system button size
	void setSystemButtonSize(const QSize& size);

	// Set whether tab is on title bar
	void setTabOnTitle(bool on);
	// Check if tab is on title bar
	bool isTabOnTitle() const;

	// Get main bar height in minimum mode
	int minimumModeMainBarHeight() const;

	// Get main bar height in normal mode
	int normalModeMainBarHeight() const;

	// Ribbon tab bar height
	// Get tab bar height
	int tabBarHeight() const;
	// Set tab bar height
	void setTabBarHeight(int h);

	// Title bar height
	// Get title bar height
	int titleBarHeight() const;
	// Set title bar height
	void setTitleBarHeight(int h);

	// Category height
	// Get category height
	int categoryHeight() const;
	// Set category height
	void setCategoryHeight(int h);

	// Panel title height
	// Get panel title height
	int panelTitleHeight() const;
	// Set panel title height
	void setPanelTitleHeight(int h);

    // Window icon
    // Set window icon
    void setWindowIcon(const QIcon& icon);
    // Get window icon
    QIcon windowIcon() const;

    // Application button vertical expansion
    // Set whether application button is vertically expanded
    void setApplicationButtonVerticalExpansion(bool on = true);
    // Check if application button is vertically expanded
    bool isApplicationButtonVerticalExpansion() const;

	// Get elements
	// Get ribbon bar
	ZKRibbonBar* ribbonBar() const;
	// Get ribbon tab bar
	ZKRibbonTabBar* ribbonTabBar() const;
	// Get stacked container widget
	ZKRibbonStackedWidget* stackedContainerWidget() const;
	// Get quick access bar
	ZKRibbonQuickAccessBar* quickAccessBar() const;
	// Get right button group
	ZKRibbonButtonGroupWidget* rightButtonGroup() const;
	// Get application button
	QAbstractButton* applicationButton() const;
	// Get title icon widget
    ZKRibbonTitleIconWidget* titleIconWidget() const;

protected:
	// Resize in loose style
	void resizeInLooseStyle();
	// Resize in compact style
	void resizeInCompactStyle();

private:
	// Initialize the layout
	void init();
};

#endif  // ZKRIBBONBARLAYOUT_H
