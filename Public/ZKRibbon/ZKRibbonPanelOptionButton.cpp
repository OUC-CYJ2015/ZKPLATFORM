#include "ZKRibbonPanelOptionButton.h"
#include <QAction>

/**
 * \if ENGLISH
 * @brief Constructor for ZKRibbonPanelOptionButton
 * @param parent Parent widget
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonPanelOptionButton 构造函数
 * @param parent 父窗口
 * \endif
 */
ZKRibbonPanelOptionButton::ZKRibbonPanelOptionButton(QWidget* parent) : QToolButton(parent)
{
	setAutoRaise(true);
	setCheckable(false);
	setToolButtonStyle(Qt::ToolButtonIconOnly);
	setIconSize(QSize(10, 10));
	static QIcon s_default_icon = QIcon(":/ZKRibbon/image/resource/ribbonPanelOptionButton.png");
	setIcon(s_default_icon);
}

/**
 * \if ENGLISH
 * @brief Destructor for ZKRibbonPanelOptionButton
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonPanelOptionButton 析构函数
 * \endif
 */
ZKRibbonPanelOptionButton::~ZKRibbonPanelOptionButton()
{
}
