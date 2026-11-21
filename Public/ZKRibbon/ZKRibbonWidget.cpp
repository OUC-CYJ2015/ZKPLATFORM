#include "ZKRibbonWidget.h"
#include "ZKRibbonBar.h"
#include "ZKRibbonTabBar.h"
#include <QApplication>
#include <QDebug>
#include <QFile>
#include <QScreen>
#include "ZKRibbonUtil.h"
/**
 * @brief The ZKRibbonWidget::PrivateData class
 */
class ZKRibbonWidget::PrivateData
{
	ZK_RIBBON_DECLARE_PUBLIC(ZKRibbonWidget)
public:
	PrivateData(ZKRibbonWidget* p);
	void installFrameless(ZKRibbonWidget* p);

public:
	ZKRibbonTheme mCurrentRibbonTheme { ZKRibbonTheme::RibbonThemeOffice2021Blue };
};

ZKRibbonWidget::PrivateData::PrivateData(ZKRibbonWidget* p) : q_ptr(p)
{
}

//===================================================
// ZKRibbonWidget
//===================================================
/**
 * \if ENGLISH
 * @brief Constructs a ZKRibbonWidget instance
 * @param parent Parent widget
 * \endif
 *
 * \if CHINESE
 * @brief 构造一个 ZKRibbonWidget 实例
 * @param parent 父窗口部件
 * \endif
 */
ZKRibbonWidget::ZKRibbonWidget(QWidget* parent) : QWidget(parent), d_ptr(new ZKRibbonWidget::PrivateData(this))
{
	// 直接创建ZKRibbonBar
	QVBoxLayout* verticalLayout = new QVBoxLayout(this);
	verticalLayout->setSpacing(1);
	verticalLayout->setObjectName("verticalLayout");
	verticalLayout->setContentsMargins(0, 0, 0, 0);
	ZKRibbonBar* ribbon = new ZKRibbonBar(this);
	setRibbonBar(ribbon);
	connect(qApp, &QApplication::primaryScreenChanged, this, &ZKRibbonWidget::onPrimaryScreenChanged);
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
ZKRibbonWidget::~ZKRibbonWidget()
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
ZKRibbonBar* ZKRibbonWidget::ribbonBar() const
{
	QLayout* lay = layout();
	if (lay) {
		return qobject_cast< ZKRibbonBar* >(lay->menuBar());
	}
	return nullptr;
}

/**
 * \if ENGLISH
 * @brief Sets the ribbonbar
 * @param bar Pointer to the ZKRibbonBar to set
 * \endif
 *
 * \if CHINESE
 * @brief 设置ribbonbar
 * @param bar 要设置的ZKRibbonBar指针
 * \endif
 */
void ZKRibbonWidget::setRibbonBar(ZKRibbonBar* bar)
{
	QLayout* lay = layout();
	if (lay) {
		lay->setMenuBar(bar);
	}
}

/**
 * \if ENGLISH
 * @brief Sets the ribbon theme
 *
 * Note that setting the theme in the constructor may not take full effect. Use QTimer to put it at the end of the queue:
 * @code
 * QTimer::singleShot(0, this, [ this ]() { this->setRibbonTheme(ZKRibbonMainWindow::RibbonThemeDark); });
 * @endcode
 * @param theme The theme to set
 * \endif
 *
 * \if CHINESE
 * @brief 设置ribbon主题
 *
 * 注意主题在构造函数设置主题会不完全生效，使用QTimer投放到队列最后执行即可
 * @code
 * QTimer::singleShot(0, this, [ this ]() { this->setRibbonTheme(ZKRibbonMainWindow::RibbonThemeDark); });
 * @endcode
 * @param theme 要设置的主题
 * \endif
 */
void ZKRibbonWidget::setRibbonTheme(ZKRibbonTheme theme)
{
    ZKRibbon::setBuiltInRibbonTheme(this, theme);
	d_ptr->mCurrentRibbonTheme = theme;
	if (ZKRibbonBar* bar = ribbonBar()) {
		auto theme = ribbonTheme();
		// 尺寸修正
		switch (theme) {
		case ZKRibbonTheme::RibbonThemeWindows7:
		case ZKRibbonTheme::RibbonThemeOffice2013:
		case ZKRibbonTheme::RibbonThemeOffice2016Blue:
		case ZKRibbonTheme::RibbonThemeDark:
		case ZKRibbonTheme::RibbonThemeDark2: {
			//! 在设置qss后需要针对margin信息重新设置进ZKRibbonTabBar中
			//! office2013.qss的margin信息如下设置
			//! margin-top: 0px;
			//! margin-right: 0px;
			//! margin-left: 5px;
			//! margin-bottom: 0px;
			ZKRibbonTabBar* tab = bar->ribbonTabBar();
			if (!tab) {
				break;
			}
			tab->setTabMargin(QMargins(5, 0, 0, 0));
		} break;
		case ZKRibbonTheme::RibbonThemeOffice2021Blue: {
			ZKRibbonTabBar* tab = bar->ribbonTabBar();
			if (!tab) {
				break;
			}
			//! 在设置qss后需要针对margin信息重新设置进ZKRibbonTabBar中
			//! office2021.qss的margin信息如下设置
			//! margin-top: 0px;
			//! margin-right: 5px;
			//! margin-left: 5px;
			//! margin-bottom: 0px;
			tab->setTabMargin(QMargins(5, 0, 5, 0));
		}
		default:
			break;
		}
		// 上下文标签颜色设置,以及基线颜色设置
		switch (theme) {
		case ZKRibbonTheme::RibbonThemeWindows7:
		case ZKRibbonTheme::RibbonThemeOffice2013:
		case ZKRibbonTheme::RibbonThemeDark:
			bar->setContextCategoryColorList(QList< QColor >());  //< 设置空颜色列表会重置为默认色系
			break;
		case ZKRibbonTheme::RibbonThemeOffice2016Blue:
			bar->setContextCategoryColorList(QList< QColor >() << QColor(18, 64, 120));  //< 设置空颜色列表会重置为默认色系
			break;
		case ZKRibbonTheme::RibbonThemeOffice2021Blue:
			bar->setContextCategoryColorList(QList< QColor >() << QColor(209, 207, 209));  //< 设置空颜色列表会重置为默认色系
			break;
		default:
			break;
		}
		// 基线颜色设置
		if (ZKRibbonTheme::RibbonThemeOffice2013 == theme) {
			bar->setTabBarBaseLineColor(QColor(186, 201, 219));
		} else {
			bar->setTabBarBaseLineColor(QColor());
		}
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
ZKRibbonTheme ZKRibbonWidget::ribbonTheme() const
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
bool ZKRibbonWidget::isUseRibbon() const
{
	return (nullptr != ribbonBar());
}

/**
 * \if ENGLISH
 * @brief Sets the widget
 * @param w Widget pointer
 * @note The ownership of the widget is managed by ZKRibbonWidget
 * @sa widget
 * @note The previously set widget will be deleted
 * \endif
 *
 * \if CHINESE
 * @brief 设置窗口
 * @param w 窗口指针
 * @note 窗口的所有权归ZKRibbonWidget管理
 * @sa widget
 * @note 原来设置的窗口会被delete
 * \endif
 */
void ZKRibbonWidget::setWidget(QWidget* w)
{
	QWidget* oldwidget = takeWidget();
	if (oldwidget) {
		oldwidget->hide();
		oldwidget->deleteLater();
	}
	if (QLayout* lay = layout()) {
		lay->addWidget(w);
	}
}

/**
 * \if ENGLISH
 * @brief Gets the set widget
 * @return The widget, or nullptr if none is set
 * \endif
 *
 * \if CHINESE
 * @brief 获取设置的窗口
 * @return 如果没有，返回nullptr
 * \endif
 */
QWidget* ZKRibbonWidget::widget() const
{
	QLayout* lay = layout();
	if (lay) {
		if (lay->count() == 0) {
			return nullptr;
		}
		return lay->itemAt(0)->widget();
	}
	return nullptr;
}

/**
 * \if ENGLISH
 * @brief Takes the widget from the layout
 * @return The widget that was taken, or nullptr if no widget was found
 * \endif
 *
 * \if CHINESE
 * @brief 从布局中取出窗口
 * @return 被取出的窗口，如果没有找到则返回nullptr
 * \endif
 */
QWidget* ZKRibbonWidget::takeWidget()
{
	QLayout* lay = layout();
	if (nullptr == lay) {
		return nullptr;
	}
	if (lay->count() == 0) {
		return nullptr;
	}
	auto item = lay->itemAt(0);
	if (nullptr == item) {
		return nullptr;
	}
	lay->removeItem(item);
	auto w = item->widget();
	delete item;
	if (!w) {
		return nullptr;
	}
	return w;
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
void ZKRibbonWidget::onPrimaryScreenChanged(QScreen* screen)
{
	Q_UNUSED(screen);
	// 主屏幕切换后，从新计算所有尺寸
	if (ZKRibbonBar* bar = ribbonBar()) {
		qDebug() << "Primary Screen Changed";
		bar->updateRibbonGeometry();
	}
}
