#ifndef ZKRIBBONCATEGORYLAYOUT_H
#define ZKRIBBONCATEGORYLAYOUT_H
#include "ZKRibbonGlobal.h"
#include <QLayout>
#include <QList>
#include <QMap>
#include "ZKRibbonCategory.h"

class ZKRibbonPanel;
class ZKRibbonCategoryLayoutItem;
class ZKRibbonSeparatorWidget;

/**
 * \if ENGLISH
 * @brief Layout class for ZKRibbonCategory
 * @details This class handles the layout of panels in a ZKRibbonCategory, including scrolling and animation support
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonCategory 的布局类
 * @details 此类处理 ZKRibbonCategory 中面板的布局，包括滚动和动画支持
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonCategoryLayout : public QLayout
{
    Q_OBJECT
    ZK_RIBBON_DECLARE_PRIVATE(ZKRibbonCategoryLayout)
public:
    Q_PROPERTY(int scrollPosition READ scrollPosition WRITE setScrollPosition)
public:
    /// Constructor for ZKRibbonCategoryLayout
    explicit ZKRibbonCategoryLayout(ZKRibbonCategory* parent);
    /// Destructor for ZKRibbonCategoryLayout
    ~ZKRibbonCategoryLayout();

    /// Get the parent ZKRibbonCategory
    ZKRibbonCategory* ribbonCategory() const;

    /// Add a layout item (overridden from QLayout)
    virtual void addItem(QLayoutItem* item) override;
    /// Get the layout item at the specified index (overridden from QLayout)
    virtual QLayoutItem* itemAt(int index) const override;
    /// Take the layout item at the specified index (overridden from QLayout)
    virtual QLayoutItem* takeAt(int index) override;
    /// Take the panel item at the specified index
    ZKRibbonCategoryLayoutItem* takePanelItem(int index);
    /// Take the panel item for the specified panel
    ZKRibbonCategoryLayoutItem* takePanelItem(ZKRibbonPanel* panel);
    /// Remove a panel and its separator
    bool takePanel(ZKRibbonPanel* panel);
    /// Get the number of layout items (overridden from QLayout)
    virtual int count() const override;
    /// Set the geometry of the layout (overridden from QLayout)
    void setGeometry(const QRect& rect) override;
    /// Get the size hint of the layout (overridden from QLayout)
    QSize sizeHint() const override;
    /// Get the minimum size of the layout (overridden from QLayout)
    QSize minimumSize() const override;
    /// Get the expanding directions of the layout (overridden from QLayout)
    Qt::Orientations expandingDirections() const override;
    /// Invalidate the layout (overridden from QLayout)
    void invalidate() override;
    /// Add a panel to the layout
    void addPanel(ZKRibbonPanel* panel);
    /// Insert a panel at the specified index
    void insertPanel(int index, ZKRibbonPanel* panel);
    /// Get the content size of the category
    QSize categoryContentSize() const;
    /// Update geometry of the layout
    void updateGeometryArr();

    /// Execute layout adjustment
    void doLayout();

    /// Get all panels in the layout
    QList< ZKRibbonPanel* > panels() const;

    /// Find a panel by its object name
    ZKRibbonPanel* panelByObjectName(const QString& objname) const;
    /// Find a panel by its name
    ZKRibbonPanel* panelByName(const QString& panelname) const;
    /// Find a panel by its index
    ZKRibbonPanel* panelByIndex(int i) const;
    /// Move a panel from one position to another
    void movePanel(int from, int to);
    /// Get the number of panels
    int panelCount() const;
    /// Find the index of a panel
    int panelIndex(ZKRibbonPanel* p) const;
    /// Get all panels in the layout
    QList< ZKRibbonPanel* > panelList() const;
    /// Execute scrolling
    void scroll(int px);
    /// Scroll to a specified position
    void scrollTo(int targetX);
    /// Animate scrolling by a specified distance
    void scrollByAnimate(int px);
    /// Animate scrolling to a specified position
    void scrollToByAnimate(int targetX);
    /// Get the current scroll position
    int scrollPosition() const;
    /// Set the scroll position
    void setScrollPosition(int pos);
    /// Check if scrolling animation is in progress
    bool isAnimatingScroll() const;
    /// Check if the layout has been scrolled
    bool isScrolled() const;
    /// Get the total width of the content
    int categoryTotalWidth() const;
    /// Set the alignment of the category
    void setCategoryAlignment(ZKRibbonAlignment al);
    /// Get the alignment of the category
    ZKRibbonAlignment categoryAlignment() const;
    /// Set the duration of the animation
    void setAnimationDuration(int duration);
    /// Get the duration of the animation
    int animationDuration() const;
private Q_SLOTS:
    void onLeftScrollButtonClicked();
    void onRightScrollButtonClicked();

private:
    void setupAnimateScroll();
};

/**
 * \if ENGLISH
 * @brief Layout item for ZKRibbonCategoryLayout
 * @details This class is used to identify items in ZKRibbonCategoryLayout, including panels and their associated separators
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonCategoryLayoutItem，用于标识ZKRibbonCategoryLayout的item
 * @details 此类用于标识 ZKRibbonCategoryLayout 中的项目，包括面板及其关联的分隔符
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonCategoryLayoutItem : public QWidgetItem
{
public:
    /// Constructor for ZKRibbonCategoryLayoutItem
    explicit ZKRibbonCategoryLayoutItem(ZKRibbonPanel* w);
    /// Destructor for ZKRibbonCategoryLayoutItem
    ~ZKRibbonCategoryLayoutItem();
    ZKRibbonSeparatorWidget* separatorWidget;
    /// Convert the internal widget to a ZKRibbonPanel
    ZKRibbonPanel* toPanelWidget();
    QRect mWillSetGeometry;           ///< panel将要设置的Geometry
    QRect mWillSetSeparatorGeometry;  ///< panel将要设置的Separator的Geometry
};
#endif  // ZKRIBBONCATEGORYLAYOUT_H
