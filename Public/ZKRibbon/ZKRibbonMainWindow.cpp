#include "ZKRibbonMainWindow.h"
#include "ZKRibbonUtil.h"
#include "ZKRibbonBar.h"
#include "ZKRibbonElementManager.h"
#include "ZKRibbonTabBar.h"
#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QHash>
#include <QWindowStateChangeEvent>
#include <QScreen>

#include "ZKRibbonSystemButtonBar.h"
#include "ZKRibbonWidget.h"
#include "ZKRibbonTitleIconWidget.h"
#if ZKRIBBON_USE_3RDPARTY_FRAMELESSHELPER
#include <QWKWidgets/widgetwindowagent.h>
#include "ZKRibbonButtonGroupWidget.h"
#include "ZKRibbonQuickAccessBar.h"
#include "ZKRibbonStackedWidget.h"
#else
#include "ZKFramelessHelper.h"
#endif

/**
 * @brief The ZKRibbonMainWindowPrivate class
 */
class ZKRibbonMainWindow::PrivateData
{
    ZK_RIBBON_DECLARE_PUBLIC(ZKRibbonMainWindow)
public:
    PrivateData(ZKRibbonMainWindow* p);
    void installFrameless(ZKRibbonMainWindow* p);
    bool isUseRibbonBar() const;
    bool isUseRibbonFrame() const;
    bool isUseNativeFrame() const;
    void checkMainWindowFlag();
    static void updateTabBarMargins(ZKRibbonTabBar* tab, ZKRibbonTheme theme);
    static void updateContextColors(ZKRibbonBar* bar, ZKRibbonTheme theme);
    static void updateTabBarBaseLineColor(ZKRibbonBar* bar, ZKRibbonTheme theme);

public:
    ZKRibbonMainWindowStyles mRibbonMainWindowStyle;
    ZKRibbonTheme mCurrentRibbonTheme { ZKRibbonTheme::RibbonThemeOffice2021Blue };
    ZKRibbonSystemButtonBar* mWindowButtonGroup { nullptr };
#if ZKRIBBON_USE_3RDPARTY_FRAMELESSHELPER
    QWK::WidgetWindowAgent* mFramelessHelper { nullptr };
#else
    ZKFramelessHelper* mFramelessHelper { nullptr };
#endif
    ZKRibbonMainWindowEventFilter* mEventFilter { nullptr };
};

ZKRibbonMainWindow::PrivateData::PrivateData(ZKRibbonMainWindow* p) : q_ptr(p)
{
}

void ZKRibbonMainWindow::PrivateData::installFrameless(ZKRibbonMainWindow* p)
{
#if ZKRIBBON_USE_3RDPARTY_FRAMELESSHELPER
    mFramelessHelper = new QWK::WidgetWindowAgent(p);
    mFramelessHelper->setup(p);
#else
    mFramelessHelper = new ZKFramelessHelper(p);
#endif
}

bool ZKRibbonMainWindow::PrivateData::isUseRibbonBar() const
{
    return mRibbonMainWindowStyle.testFlag(ZKRibbonMainWindowStyleFlag::UseRibbonMenuBar);
}

bool ZKRibbonMainWindow::PrivateData::isUseRibbonFrame() const
{
    return mRibbonMainWindowStyle.testFlag(ZKRibbonMainWindowStyleFlag::UseRibbonFrame);
}

bool ZKRibbonMainWindow::PrivateData::isUseNativeFrame() const
{
    return mRibbonMainWindowStyle.testFlag(ZKRibbonMainWindowStyleFlag::UseNativeFrame);
}

/**
 * @brief 检查flag的设置合理性
 */
void ZKRibbonMainWindow::PrivateData::checkMainWindowFlag()
{
    // 如果都没有设置边框样式，默认设置为ribbon边框
    if (!mRibbonMainWindowStyle.testFlag(ZKRibbonMainWindowStyleFlag::UseRibbonFrame)
        && !mRibbonMainWindowStyle.testFlag(ZKRibbonMainWindowStyleFlag::UseNativeFrame)) {
        mRibbonMainWindowStyle.setFlag(ZKRibbonMainWindowStyleFlag::UseRibbonFrame, true);
    }

    // 如果都没有设置MenuBar，默认设置为ribbonbar
    if (!mRibbonMainWindowStyle.testFlag(ZKRibbonMainWindowStyleFlag::UseRibbonMenuBar)
        && !mRibbonMainWindowStyle.testFlag(ZKRibbonMainWindowStyleFlag::UseNativeMenuBar)) {
        mRibbonMainWindowStyle.setFlag(ZKRibbonMainWindowStyleFlag::UseRibbonMenuBar, true);
    }
}

void ZKRibbonMainWindow::PrivateData::updateTabBarMargins(ZKRibbonTabBar* tab, ZKRibbonTheme theme)
{
    static const std::map< ZKRibbonTheme, QMargins > themeMargins = {
        { ZKRibbonTheme::RibbonThemeWindows7, { 5, 0, 0, 0 } },
        { ZKRibbonTheme::RibbonThemeOffice2013, { 5, 0, 0, 0 } },
        { ZKRibbonTheme::RibbonThemeOffice2016Blue, { 5, 0, 0, 0 } },
        { ZKRibbonTheme::RibbonThemeDark, { 5, 0, 0, 0 } },
        { ZKRibbonTheme::RibbonThemeDark2, { 5, 0, 0, 0 } },
        { ZKRibbonTheme::RibbonThemeOffice2021Blue, { 5, 0, 5, 0 } }
    };
    auto it = themeMargins.find(theme);
    if (it != themeMargins.end()) {
        tab->setTabMargin(it->second);
    }
}

void ZKRibbonMainWindow::PrivateData::updateContextColors(ZKRibbonBar* bar, ZKRibbonTheme theme)
{
    static const ZKRibbonBar::FpContextCategoryHighlight cs_darkerHighlight = [](const QColor& c) -> QColor {
        return c.darker();
    };
    static const ZKRibbonBar::FpContextCategoryHighlight cs_vibrantHighlight = [](const QColor& c) -> QColor {
        return ZKRibbon::makeColorVibrant(c);
    };

    switch (theme) {
    case ZKRibbonTheme::RibbonThemeWindows7:
    case ZKRibbonTheme::RibbonThemeOffice2013:
    case ZKRibbonTheme::RibbonThemeDark:
        bar->setContextCategoryColorList({});  // 重置为默认色系
        bar->setContextCategoryColorHighLight(cs_vibrantHighlight);
        break;
    case ZKRibbonTheme::RibbonThemeOffice2016Blue:
        bar->setContextCategoryColorList({ QColor(18, 64, 120) });
        bar->setContextCategoryColorHighLight(cs_darkerHighlight);
        break;
    case ZKRibbonTheme::RibbonThemeOffice2021Blue:
        bar->setContextCategoryColorList({ QColor(209, 207, 209) });
        bar->setContextCategoryColorHighLight([](const QColor& c) -> QColor { return QColor(39, 96, 167); });
        break;
    default:
        break;
    }
}

void ZKRibbonMainWindow::PrivateData::updateTabBarBaseLineColor(ZKRibbonBar* bar, ZKRibbonTheme theme)
{
    if (theme == ZKRibbonTheme::RibbonThemeOffice2013) {
        bar->setTabBarBaseLineColor(QColor(186, 201, 219));
    } else {
        bar->setTabBarBaseLineColor(QColor());
    }
}

//===================================================
// ZKRibbonMainWindow
//===================================================

/**
 * \if ENGLISH
 * @brief Constructs a ZKRibbonMainWindow instance.
 *
 * This constructor initializes a main window with Ribbon interface style, supporting custom window styles (such as whether to use Ribbon border, menu bar, etc.),
 * and automatically configures window behavior (such as borderless, RibbonBar installation, etc.) according to the style.
 *
 * @param parent Parent widget
 * @param style Window style flags, controlling window appearance and behavior. The following flag combinations are supported:
 *        - @c ZKRibbonMainWindowStyleFlag::UseRibbonFrame: Use Ribbon custom border (enables borderless window) (enabled by default).
 *        - @c ZKRibbonMainWindowStyleFlag::UseNativeFrame: Use system native window border.
 *        - @c ZKRibbonMainWindowStyleFlag::UseRibbonMenuBar: Use Ribbon style menu bar (enabled by default).
 *        - @c ZKRibbonMainWindowStyleFlag::UseNativeMenuBar: Use system native menu bar (non-ribbon).
 *        Flags can be combined using bitwise OR (|), for example: @c ZKRibbonMainWindowStyleFlag::UseRibbonFrame | ZKRibbonMainWindowStyleFlag::UseRibbonMenuBar
 *
 * @param flags Standard Qt window flags
 *
 * @note If @c UseRibbonFrame is enabled, the window will automatically install borderless support.
 *
 * @sa ZKRibbonMainWindowStyleFlag, setRibbonBar(), ribbonTheme()
 * \endif
 *
 * \if CHINESE
 * @brief 构造一个 ZKRibbonMainWindow 实例。
 *
 * 此构造函数初始化一个带有 Ribbon 界面风格的主窗口，支持自定义窗口样式（如是否使用 Ribbon 边框、菜单栏等），
 * 并根据样式自动配置窗口行为（如无边框、RibbonBar 安装等）。
 *
 * @param parent 父窗口部件
 * @param style 窗口样式标志，控制窗口外观和行为。支持以下标志组合：
 *        - @c ZKRibbonMainWindowStyleFlag::UseRibbonFrame：使用Ribbon自定义边框（会启用无边框窗口）（默认启用）。
 *        - @c ZKRibbonMainWindowStyleFlag::UseNativeFrame：使用系统原生窗口边框。
 *        - @c ZKRibbonMainWindowStyleFlag::UseRibbonMenuBar：使用 Ribbon 风格菜单栏（默认启用）。
 *        - @c ZKRibbonMainWindowStyleFlag::UseNativeMenuBar：使用系统原生菜单栏（非ribbon）。
 *        标志可通过位或（|）组合使用，例如：@c ZKRibbonMainWindowStyleFlag::UseRibbonFrame | ZKRibbonMainWindowStyleFlag::UseRibbonMenuBar
 *
 * @param flags 标准 Qt 窗口标志
 *
 * @note 如果启用了 @c UseRibbonFrame，则窗口将自动安装无边框支持。
 *
 * @sa ZKRibbonMainWindowStyleFlag, setRibbonBar(), ribbonTheme()
 * \endif
 */
ZKRibbonMainWindow::ZKRibbonMainWindow(QWidget* parent, ZKRibbonMainWindowStyles style, const Qt::WindowFlags flags)
    : QMainWindow(parent, flags), d_ptr(new ZKRibbonMainWindow::PrivateData(this))
{
    ZK_D(d);
    d->mRibbonMainWindowStyle = style;
    d->checkMainWindowFlag();
    if (d->isUseRibbonBar()) {
        if (d->isUseRibbonFrame()) {
            d->installFrameless(this);
        }
        setRibbonBar(createRibbonBar());
        setRibbonTheme(ribbonTheme());
        setContentsMargins(2, 0, 2, 0);
        if (d->isUseNativeFrame()) {
            // 在ribbon模式下使用本地边框，将隐藏icon，同时默认设置为紧凑模式
            if (ZKRibbonBar* bar = ribbonBar()) {
                // 隐藏icon
                bar->setTitleIconVisible(false);
                // 设置为紧凑模式
                bar->setRibbonStyle(ZKRibbonBar::RibbonStyleCompactThreeRow);
            }
        }
    }
    connect(qApp, &QApplication::primaryScreenChanged, this, &ZKRibbonMainWindow::onPrimaryScreenChanged);
}

/**
 * \if ENGLISH
 * @brief Destructor
 * \endif
 *
 * \if CHINESE
 * @brief 析构函数
 * \endif
 */
ZKRibbonMainWindow::~ZKRibbonMainWindow()
{
}

/**
 * \if ENGLISH
 * @brief Returns the ribbonbar, returns nullptr if not using ribbon mode
 * @return Pointer to the ZKRibbonBar, or nullptr if not using ribbon mode
 * \endif
 *
 * \if CHINESE
 * @brief 返回ribbonbar，如果不是使用ribbon模式，返回nullptr
 * @return 指向ZKRibbonBar的指针，如果不是使用ribbon模式，返回nullptr
 * \endif
 */
ZKRibbonBar* ZKRibbonMainWindow::ribbonBar() const
{
    return qobject_cast< ZKRibbonBar* >(menuWidget());
}

/**
 * \if ENGLISH
 * @brief Sets the ribbonbar
 * @param ribbon Pointer to the ZKRibbonBar to set
 * \endif
 *
 * \if CHINESE
 * @brief 设置ribbonbar
 * @param ribbon 要设置的ZKRibbonBar指针
 * \endif
 */
void ZKRibbonMainWindow::setRibbonBar(ZKRibbonBar* ribbon)
{
    Q_ASSERT(ribbon != nullptr);
    QWidget* old = QMainWindow::menuWidget();
    if (old) {
        // 如果之前已经设置了menubar，要把之前的删除
        old->deleteLater();
    }
    QMainWindow::setMenuWidget(ribbon);
    ribbon->setMainWindowStyles(d_ptr->mRibbonMainWindowStyle);
    const int th = ribbon->titleBarHeight();
    // 先提升ribbon，避免被别的窗口覆盖
    ribbon->raise();
    if (d_ptr->isUseRibbonFrame()) {
        // 设置window按钮
        if (nullptr == d_ptr->mWindowButtonGroup) {
            d_ptr->mWindowButtonGroup = RibbonSubElementFactory->createWindowButtonGroup(this);
            d_ptr->mWindowButtonGroup->setObjectName(QStringLiteral("objZKRibbonSystemButtonBar"));
            d_ptr->mWindowButtonGroup->setIconSize(QSize(18, 18));
            // ZKRibbonSystemButtonBar的eventfilter捕获mainwindow的事件
            // 通过eventerfilter来处理mainwindow的事件，避免用户错误的继承resizeEvent导致systembar的位置异常
            installEventFilter(d_ptr->mWindowButtonGroup);
        }

        ZKRibbonSystemButtonBar* sysBar = d_ptr->mWindowButtonGroup;
        sysBar->setWindowStates(windowState());
        sysBar->setWindowTitleHeight(th);
        // 确保sysbar在最顶层，避免第二次设置ribbonbar的时候，被ribbonbar覆盖了sysbar
        sysBar->raise();
        sysBar->show();

        // 图标
        ribbon->titleIconWidget()->setIcon(windowIcon());
#if ZKRIBBON_USE_3RDPARTY_FRAMELESSHELPER
        auto helper = d_ptr->mFramelessHelper;
        helper->setTitleBar(ribbon);
        // 以下这些窗口，需要允许点击
        helper->setHitTestVisible(sysBar);                         // IMPORTANT!
        helper->setHitTestVisible(ribbon->ribbonTabBar());         // IMPORTANT!
        helper->setHitTestVisible(ribbon->rightButtonGroup());     // IMPORTANT!
        helper->setHitTestVisible(ribbon->applicationButton());    // IMPORTANT!
        helper->setHitTestVisible(ribbon->quickAccessBar());       // IMPORTANT!
        helper->setHitTestVisible(ribbon->ribbonStackedWidget());  // IMPORTANT!
        helper->setHitTestVisible(ribbon->titleIconWidget());      // IMPORTANT!
#if ZKRIBBON_ENABLE_SNAP_LAYOUT
        if (sysBar->closeButton()) {
            helper->setSystemButton(QWK::WindowAgentBase::Close, sysBar->closeButton());
        }
        if (sysBar->minimizeButton()) {
            helper->setSystemButton(QWK::WindowAgentBase::Minimize, sysBar->minimizeButton());
        }
        if (sysBar->maximizeButton()) {
            helper->setSystemButton(QWK::WindowAgentBase::Maximize, sysBar->maximizeButton());
        }
#endif
#else
        // 捕获ribbonbar的事件
        ribbon->installEventFilter(this);
        // 设置窗体的标题栏高度
        d_ptr->mFramelessHelper->setTitleHeight(th);
        d_ptr->mFramelessHelper->setRubberBandOnResize(false);
#endif
        // 最后要提升，否则新加入的会被覆盖
        if (d_ptr->mWindowButtonGroup) {
            d_ptr->mWindowButtonGroup->raise();
        }
    }
    if (!d_ptr->mEventFilter) {
        d_ptr->mEventFilter = new ZKRibbonMainWindowEventFilter(this);
        installEventFilter(d_ptr->mEventFilter);
    }
}

#if ZKRIBBON_USE_3RDPARTY_FRAMELESSHELPER

/**
 * \if ENGLISH
 * @brief If there are custom windows in the ribbon added to non-clickable areas such as the title bar, and you want them to be clickable, you need to call this interface to inform that they are clickable
 * @param w The widget to set as clickable
 * @param visible Whether the widget should be clickable
 * \endif
 *
 * \if CHINESE
 * @brief 如果ribbon中有自定义的窗口在标题栏等非点击区域加入后，想能点击，需要调用此接口告知可点击
 * @param w 要设置为可点击的窗口部件
 * @param visible 窗口部件是否应该可点击
 * \endif
 */
void ZKRibbonMainWindow::setFramelessHitTestVisible(QWidget* w, bool visible)
{
    auto helper = d_ptr->mFramelessHelper;
    helper->setHitTestVisible(const_cast< QWidget* >(w), visible);
}
#else

/**
 * \if ENGLISH
 * @brief Borderless helper object
 * @return Pointer to the ZKFramelessHelper
 * \endif
 *
 * \if CHINESE
 * @brief 无边框辅助对象
 * @return 指向ZKFramelessHelper的指针
 * \endif
 */
ZKFramelessHelper* ZKRibbonMainWindow::framelessHelper() const
{
    return (d_ptr->mFramelessHelper);
}

/**
 * \if ENGLISH
 * @brief Sets whether to enable "rubber band" indication mode during scaling.
 *
 * When enabled, the window does not immediately redraw its content during drag scaling, but first uses a semi-transparent rectangle (rubber band)
 * to display the target size, and only completes the resize once the user releases the mouse. This mode can significantly reduce
 * CPU/GPU consumption during high-frequency resize operations for heavy-load applications such as CAD, 3D rendering, and large charts.
 *
 * @param on  true  Enable rubber band scaling indication;
 *             false Disable rubber band, use real-time redrawing (default behavior).
 *
 * @see isRubberBandOnResize(), ZKFramelessHelper::setRubberBandOnResize()
 * \endif
 *
 * \if CHINESE
 * @brief 设置在缩放时是否启用“橡皮筋”示意模式。
 *
 * 当启用时，窗口在拖拽缩放过程中不会立即重绘内容，而是先用一个半透明矩形框（橡皮筋）
 * 显示目标尺寸，待用户释放鼠标后才一次性完成resize。此模式可显著降低
 * CAD、三维渲染、大型图表等重负载应用在高频resize时的CPU/GPU消耗。
 *
 * @param on  true  启用橡皮筋缩放示意；
 *             false 禁用橡皮筋，采用实时重绘（默认行为）。
 *
 * @see isRubberBandOnResize(), ZKFramelessHelper::setRubberBandOnResize()
 * \endif
 */
void ZKRibbonMainWindow::setRubberBandOnResize(bool on)
{
    if (ZKFramelessHelper* fl = framelessHelper()) {
        fl->setRubberBandOnResize(on);
    }
}

/**
 * \if ENGLISH
 * @brief Returns whether the rubber band scaling indication mode is currently enabled.
 *
 * @return true  Rubber band mode is enabled;
 *         false Rubber band mode is not enabled
 *
 * @see setRubberBandOnResize(), ZKFramelessHelper::rubberBandOnResize()
 * \endif
 *
 * \if CHINESE
 * @brief 返回当前是否启用了橡皮筋缩放示意模式。
 *
 * @return true  橡皮筋模式已启用；
 *         false 橡皮筋模式未启用
 *
 * @see setRubberBandOnResize(), ZKFramelessHelper::rubberBandOnResize()
 * \endif
 */
bool ZKRibbonMainWindow::isRubberBandOnResize() const
{
    if (ZKFramelessHelper* fl = framelessHelper()) {
        return fl->rubberBandOnResisze();
    }
    return false;
}
#endif

/**
 * \if ENGLISH
 * @brief Event filter for handling events from the ribbon bar
 *
 * This event filter is used to pass events from the ribbon bar to the main window and then to the frameless helper.
 * Since the ribbon bar may cover the frameless area, causing the frameless helper to fail to capture these messages,
 * it is necessary to call ribbonBar()->installEventFilter(this).
 *
 * @param obj The object that is sending the event
 * @param e The event being sent
 * @return true if the event was handled, false otherwise
 * \endif
 *
 * \if CHINESE
 * @brief 用于处理来自ribbon bar的事件的事件过滤器
 *
 * 此事件过滤器用于将ribbon bar上的事件传递到mainwindow，再传递到frameless helper。
 * 由于ribbonbar会遮挡掉frameless的区域，导致frameless无法捕获这些消息，
 * 因此必须调用ribbonBar()->installEventFilter(this)。
 *
 * @param obj 发送事件的对象
 * @param e 正在发送的事件
 * @return 如果事件已处理则返回true，否则返回false
 * \endif
 */
bool ZKRibbonMainWindow::eventFilter(QObject* obj, QEvent* e)
{
#if ZKRIBBON_USE_3RDPARTY_FRAMELESSHELPER
#else
    // 这个过滤是为了把ribbonBar上的动作传递到mainwindow，再传递到frameless，
    // 由于ribbonbar会遮挡掉frameless的区域，导致frameless无法捕获这些消息
    // 因此必须ribbonBar()->installEventFilter(this);

    if (obj == ribbonBar()) {
        switch (e->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseMove:
        case QEvent::Leave:
        case QEvent::HoverMove:
        case QEvent::MouseButtonDblClick: {
            QApplication::sendEvent(this, e);
        } break;
        default:
            break;
        }
    }
#endif
    return (QMainWindow::eventFilter(obj, e));
}

/**
 * \if ENGLISH
 * @brief Gets the system button group, you can add other buttons based on this
 * @return Pointer to the ZKRibbonSystemButtonBar
 * \endif
 *
 * \if CHINESE
 * @brief 获取系统按钮组，可以在此基础上添加其他按钮
 * @return 指向ZKRibbonSystemButtonBar的指针
 * \endif
 */
ZKRibbonSystemButtonBar* ZKRibbonMainWindow::windowButtonBar() const
{
    return d_ptr->mWindowButtonGroup;
}

/**
 * \if ENGLISH
 * @brief Gets the current style of the ribbon main window
 * @return The current ZKRibbonMainWindowStyles
 * \endif
 *
 * \if CHINESE
 * @brief 获取当前ribbonMainWidow的样式
 * @return 当前的ZKRibbonMainWindowStyles
 * \endif
 */
ZKRibbonMainWindowStyles ZKRibbonMainWindow::ribbonMainwindowStyle() const
{
    return d_ptr->mRibbonMainWindowStyle;
}

/**
 * \if ENGLISH
 * @brief This function is only used to control the display of minimize, maximize, and close buttons
 * @param flags The window flags to update
 * \endif
 *
 * \if CHINESE
 * @brief 此函数仅用于控制最小最大化和关闭按钮的显示
 * @param flags 要更新的窗口标志
 * \endif
 */
void ZKRibbonMainWindow::updateWindowFlag(Qt::WindowFlags flags)
{
    if (d_ptr->isUseRibbonFrame()) {
        if (ZKRibbonSystemButtonBar* g = d_ptr->mWindowButtonGroup) {
            g->updateWindowFlag(flags);
        }
    }
}

/**
 * \if ENGLISH
 * @brief Sets the ribbon theme
 *
 * Note that in some versions of Qt, setting the theme in the constructor may not take full effect. You can use QTimer to put it at the end of the queue, like:
 * @code
 * QTimer::singleShot(0, this, [ this ]() { this->setRibbonTheme(ZKRibbonMainWindow::RibbonThemeDark); });
 * @endcode
 *
 * @param theme The theme to set
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonMainWindow::setRibbonTheme
 *
 * 注意某些版本的qt，在构造函数设置主题会不完全生效，可以使用QTimer投放到队列最后执行，如：
 * @code
 * QTimer::singleShot(0, this, [ this ]() { this->setRibbonTheme(ZKRibbonMainWindow::RibbonThemeDark); });
 * @endcode
 *
 * @param theme 要设置的主题
 * \endif
 */
void ZKRibbonMainWindow::setRibbonTheme(ZKRibbonTheme theme)
{
    ZKRibbon::setBuiltInRibbonTheme(this, theme);
    d_ptr->mCurrentRibbonTheme = theme;
    if (ZKRibbonBar* bar = ribbonBar()) {
        // 1. tab bar的间距
        if (ZKRibbonTabBar* tab = bar->ribbonTabBar()) {
            ZKRibbonMainWindow::PrivateData::updateTabBarMargins(tab, theme);
        }
        // 2. 上下文颜色设置
        ZKRibbonMainWindow::PrivateData::updateContextColors(bar, theme);
        // 3. tabbar的基线颜色
        ZKRibbonMainWindow::PrivateData::updateTabBarBaseLineColor(bar, theme);
    }
}

/**
 * \if ENGLISH
 * @brief Gets the current ribbon theme
 * @return The current ZKRibbonTheme
 * \endif
 *
 * \if CHINESE
 * @brief 获取当前的ribbon主题
 * @return 当前的ZKRibbonTheme
 * \endif
 */
ZKRibbonTheme ZKRibbonMainWindow::ribbonTheme() const
{
    return (d_ptr->mCurrentRibbonTheme);
}

/**
 * \if ENGLISH
 * @brief Checks if ribbon is being used
 * @return true if ribbon is being used, false otherwise
 * \endif
 *
 * \if CHINESE
 * @brief 检查是否使用ribbon
 * @return 如果使用ribbon则返回true，否则返回false
 * \endif
 */
bool ZKRibbonMainWindow::isUseRibbon() const
{
    return (nullptr != ribbonBar());
}

/**
 * \if ENGLISH
 * @brief Factory function for creating ribbon bar
 *
 * If the user has overridden ZKRibbonBar, they can return their own Ribbon instance by overriding this virtual function
 * @return Pointer to the created ZKRibbonBar
 * \endif
 *
 * \if CHINESE
 * @brief 创建ribbonbar的工厂函数
 *
 * 用户如果重写了ZKRibbonBar，可以通过重新此虚函数返回自己的Ribbon实例
 * @return 指向创建的ZKRibbonBar的指针
 * \endif
 */
ZKRibbonBar* ZKRibbonMainWindow::createRibbonBar()
{
    ZKRibbonBar* bar = RibbonSubElementFactory->createRibbonBar(this);
    return bar;
}

/**
 * \if ENGLISH
 * @brief Signal triggered when the primary screen changes
 * @param screen The new primary screen
 * \endif
 *
 * \if CHINESE
 * @brief 主屏幕切换触发的信号
 * @param screen 新的主屏幕
 * \endif
 */
void ZKRibbonMainWindow::onPrimaryScreenChanged(QScreen* screen)
{
    Q_UNUSED(screen);
    // 主屏幕切换后，从新计算所有尺寸
    if (ZKRibbonBar* bar = ribbonBar()) {
        qDebug() << "Primary Screen Changed";
        bar->updateRibbonGeometry();
    }
}

//----------------------------------------------------
// ZKRibbonMainWindowEventFilter
//----------------------------------------------------
ZKRibbonMainWindowEventFilter::ZKRibbonMainWindowEventFilter(QObject* par) : QObject(par)
{
}

ZKRibbonMainWindowEventFilter::~ZKRibbonMainWindowEventFilter()
{
}

bool ZKRibbonMainWindowEventFilter::eventFilter(QObject* obj, QEvent* e)
{
    if (e && obj) {
        if (e->type() == QEvent::Resize) {
            if (ZKRibbonMainWindow* m = qobject_cast< ZKRibbonMainWindow* >(obj)) {
                if (ZKRibbonBar* ribbon = m->ribbonBar()) {
                    QMargins mg = m->contentsMargins();
                    ribbon->setFixedWidth(m->size().width() - mg.left() - mg.right());
                }
            }
        }
    }
    return QObject::eventFilter(obj, e);
}
