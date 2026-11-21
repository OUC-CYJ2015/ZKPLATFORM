#ifndef ZKRIBBONGALLERY_H
#define ZKRIBBONGALLERY_H
#include "ZKRibbonGlobal.h"
#include <QFrame>
#include <QToolButton>
#include <QScrollArea>
#include "ZKRibbonGalleryGroup.h"
class QLabel;
class QVBoxLayout;
class QSizeGrip;
class QShowEvent;
class QHideEvent;
class ZKRibbonGalleryViewport;

/**
 * \if ENGLISH
 * @brief Button for ZKRibbonGallery control
 * \endif
 *
 * \if CHINESE
 * @brief 针对ZKRibbonGallery控件的按钮
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonGalleryButton : public QToolButton
{
    Q_OBJECT
public:
    explicit ZKRibbonGalleryButton(QWidget* parent = nullptr);
    ~ZKRibbonGalleryButton();
};

/**
 * \if ENGLISH
 * @brief Gallery control widget
 *
 * The Gallery control consists of a currently active @sa ZKRibbonGalleryGroup and a popup @sa ZKRibbonGalleryViewport.
 *
 * @sa ZKRibbonGalleryGroup inherits from @sa QListView and displays actions through icons.
 *     Related properties can be set according to QListView.
 *
 * @sa ZKRibbonGalleryViewport is a window with an internal vertical layout that displays
 *     all managed ZKRibbonGalleryGroups when popped up.
 *
 * Example usage:
 * @code
 * ZKRibbonGallery* gallery = panel1->addGallery();
 * QList< QAction* > galleryActions;
 * ...create many actions ...
 * ZKRibbonGalleryGroup* group1 = gallery->addCategoryActions(tr("Files"), galleryActions);
 * galleryActions.clear();
 * ...create many actions ...
 * gallery->addCategoryActions(tr("Apps"), galleryActions);
 * gallery->setCurrentViewGroup(group1);
 * @endcode
 * \endif
 *
 * \if CHINESE
 * @brief Gallery控件
 *
 * Gallery控件是由一个当前激活的@sa ZKRibbonGalleryGroup 和弹出的 @sa ZKRibbonGalleryViewport 组成
 *
 * @sa ZKRibbonGalleryGroup 是继承@sa QListView actions通过icon展示出来，相关的属性可以按照QListView设置
 *
 * @sa ZKRibbonGalleryViewport 是一个内部有垂直布局的窗体，在弹出激活时，把管理的ZKRibbonGalleryGroup都展示出来
 *
 * 示例如下：
 * @code
 * ZKRibbonGallery* gallery = panel1->addGallery();
 * QList< QAction* > galleryActions;
 * ...create many actions ...
 * ZKRibbonGalleryGroup* group1 = gallery->addCategoryActions(tr("Files"), galleryActions);
 * galleryActions.clear();
 * ...create many actions ...
 * gallery->addCategoryActions(tr("Apps"), galleryActions);
 * gallery->setCurrentViewGroup(group1);
 * @endcode
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonGallery : public QFrame
{
    Q_OBJECT
    ZK_RIBBON_DECLARE_PRIVATE(ZKRibbonGallery)
public:
    /// Constructor for ZKRibbonGallery
    explicit ZKRibbonGallery(QWidget* parent = nullptr);
    /// Destructor for ZKRibbonGallery
    virtual ~ZKRibbonGallery();
    /// Get a blank ZKRibbonGalleryGroup
    ZKRibbonGalleryGroup* addGalleryGroup();
    /// Add an existing ZKRibbonGalleryGroup to the gallery
    void addGalleryGroup(ZKRibbonGalleryGroup* group);
    /// Quickly add a set of actions as a gallery group
    ZKRibbonGalleryGroup* addCategoryActions(const QString& title, QList< QAction* > actions);
    /// Set the currently displayed gallery group
    void setCurrentViewGroup(ZKRibbonGalleryGroup* group);
    /// Get the currently displayed gallery group
    ZKRibbonGalleryGroup* currentViewGroup() const;
    /// Get the popup viewport widget
    ZKRibbonGalleryViewport* getPopupViewPort() const;

public:
    /// Set the maximum width for gallery control buttons (default 15)
    static void setGalleryButtonMaximumWidth(int w);
Q_SIGNALS:
    /**
     * \if ENGLISH
     * @brief Forwards ZKRibbonGalleryGroup::triggered signal
     * All actions added to ZKRibbonGallery are managed by a QActionGroup
     * @param action Triggered action
     * \endif
     *
     * \if CHINESE
     * @brief 转发管理的ZKRibbonGalleryGroup::triggered信号
     * 所有加入ZKRibbonGallery的action都会被一个QActionGroup管理
     * @param action 被触发的动作
     * \endif
     */
    void triggered(QAction* action);
    /**
     * \if ENGLISH
     * @brief Forwards ZKRibbonGalleryGroup::hovered signal
     * @note This requires ZKRibbonGalleryGroup::setMouseTracking(true)
     * @param action Hovered action
     * \endif
     *
     * \if CHINESE
     * @brief 转发管理的ZKRibbonGalleryGroup::hovered信号
     * @note 此属性需要确保ZKRibbonGalleryGroup::setMouseTracking(true)
     * @param action 悬停的动作
     * \endif
     */
    void hovered(QAction* action);

public Q_SLOTS:
    /// Scroll up one page in the current gallery group
    virtual void pageUp();
    /// Scroll down one page in the current gallery group
    virtual void pageDown();
    /// Show the popup viewport with all gallery groups
    virtual void showMoreDetail();
protected Q_SLOTS:
    /// Slot called when an item in a gallery group is clicked
    void onItemClicked(const QModelIndex& index);
    /// Slot called when an action is triggered from the gallery
    virtual void onTriggered(QAction* action);

private:
    ZKRibbonGalleryViewport* ensureGetPopupViewPort();

protected:
    /// Handle resize events for the gallery
    void resizeEvent(QResizeEvent* event) override;
};

/**
 * \if ENGLISH
 * @brief Viewport class for ZKRibbonGallery
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonGallery的Viewport类
 * \endif
 */
class ZKRibbonGalleryViewport : public QScrollArea
{
    Q_OBJECT
public:
    explicit ZKRibbonGalleryViewport(QWidget* parent);
    // 添加窗口不带标题
    void addWidget(QWidget* w);
    // 添加窗口，带标题
    void addWidget(QWidget* w, const QString& title);
    // 通过ZKRibbonGalleryGroup获取对应的标题，用户可以通过此函数设置QLabel的属性
    QLabel* titleLabel(QWidget* w);
    // 移除窗口
    void removeWidget(QWidget* w);
    // 获取此窗口下所有的ZKRibbonGalleryGroup
    QList< ZKRibbonGalleryGroup* > galleryGroupList() const;
    // 获取gallery的高度
    int galleryHeight() const;
    // 根据宽度计算高度推荐值
    int heightHintForWidth(int w) const;
public Q_SLOTS:
    void onTitleChanged(QWidget* w, const QString& title);

protected:  // 新增
    bool eventFilter(QObject* o, QEvent* e) override;
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    QWidget* m_contentWidget { nullptr };            ///< 滚动区域的内容窗口
    QVBoxLayout* m_layout;                           ///< 内容窗口的布局
    QMap< QWidget*, QLabel* > m_widgetToTitleLabel;  ///< 窗口到标题标签的映射
    QSizeGrip* m_sizeGrip;                           ///< 尺寸调整手柄
};

#endif  // ZKRIBBONGALLERY_H
