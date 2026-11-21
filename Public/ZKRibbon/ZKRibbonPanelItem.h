#ifndef ZKRIBBONPANELITEM_H
#define ZKRIBBONPANELITEM_H
#include "ZKRibbonGlobal.h"
#include <QWidgetItem>
#include <QAction>
class ZKRibbonToolButton;
/**
 * \if ENGLISH
 * @brief Abstraction for all child windows of the panel, reference Qt's toolbar
 * @details Reference Qt's toolbar, all child window content of the panel is abstracted through QAction, including gallery windows, which are also abstracted through QAction
 * @details QAction will eventually be converted to ZKRibbonPanelItem, each ZKRibbonPanelItem contains a widget, and the layout of ZKRibbonPanel
 * @details is based on ZKRibbonPanelItem
 * @details Action without window will generate a ZKRibbonToolButton internally
 * \endif
 *
 * \if CHINESE
 * @brief 是对panel所有子窗口的抽象，参考qt的toolbar
 * @details 参考qt的toolbar，panel所有子窗口内容都通过QAction进行抽象，包括gallery这些窗口，也是通过QAction进行抽象
 * @details QAction最终会转换为ZKRibbonPanelItem，每个ZKRibbonPanelItem都含有一个widget，ZKRibbonPanel的布局
 * @details 就基于ZKRibbonPanelItem
 * @details 无窗口的action会在内部生成一个ZKRibbonToolButton
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonPanelItem : public QWidgetItem
{
public:
	/**
	 * \if ENGLISH
	 * @brief Defines the row proportion, there are three types of proportions in ribbon: large, medium and small
	 * \endif
	 *
	 * \if CHINESE
	 * @brief 定义了行的占比，ribbon中有large，media和small三种占比
	 * \endif
	 */
	enum RowProportion
	{
		None,  ///< Undefined proportion, at this time it will be judged based on expandingDirections, if there is Qt::Vertical, it is equivalent to Large, otherwise it is Small
		Large,   ///< Large proportion, the height of a widget will fill the entire panel
		Medium,  ///< Medium proportion, only works when @ref ZKRibbonPanel::panelLayoutMode is @ref ZKRibbonPanel::ThreeRowMode, and when both in the same column are Medium, they will occupy two rows in three rows
		Small  ///< Small proportion, occupies one row of ZKRibbonPanel, Medium will also become Small when conditions are not met, but will not become Large
	};
	/// Constructor for ZKRibbonPanelItem
	explicit ZKRibbonPanelItem(QWidget* widget);
	/// Destructor for ZKRibbonPanelItem
	~ZKRibbonPanelItem();

	/// Check if the item is empty
	bool isEmpty() const Q_DECL_OVERRIDE;

	short rowIndex;             ///< Record which row the current item belongs to, -1 in hide mode
	int columnIndex;            ///< Record which column the current item belongs to, -1 in hide mode
	QRect itemWillSetGeometry;  ///< This will be updated when calling ZKRibbonPanelLayout::updateGeomArray, the actual setting will use QWidgetItem::setGeometry to set Geometry
	QAction* action;            /// < Record action, reference QToolBarLayoutItem
	bool customWidget;  ///< For action without window, there will actually be a ZKRibbonToolButton, which needs to be deleted during destruction
	ZKRibbonPanelItem::RowProportion rowProportion;  ///< Row proportion, there are three types of proportions in ribbon: large, medium and small, see @ref RowProportion
};
#ifndef ZK_ActionPropertyName_RowProportion
#define ZK_ActionPropertyName_RowProportion "_zk_RowProportion"
#endif
#ifndef ZK_ActionPropertyName_ToolButtonPopupMode
#define ZK_ActionPropertyName_ToolButtonPopupMode "_zk_ToolButtonPopupMode"
#endif
#ifndef ZK_ActionPropertyName_ToolButtonStyle
#define ZK_ActionPropertyName_ToolButtonStyle "_zk_ToolButtonStyle"
#endif
#endif  // ZKRIBBONPANELITEM_H
