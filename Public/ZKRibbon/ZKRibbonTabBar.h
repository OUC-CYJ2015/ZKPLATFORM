#ifndef ZKRIBBONTABBAR_H
#define ZKRIBBONTABBAR_H
#include "zkribbon_global.h"
#include <QTabBar>
#include <QMargins>

/**
 * \if ENGLISH
 * @brief Ribbon tab bar widget for ZKRibbon framework
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbon框架的Ribbon标签栏部件
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonTabBar : public QTabBar
{
	Q_OBJECT
public:
	/// Constructs a ZKRibbonTabBar instance
	explicit ZKRibbonTabBar(QWidget* parent = nullptr);
    /// Destructor
    ~ZKRibbonTabBar();
	/// Gets the tab margin
	const QMargins& tabMargin() const;
	/// Sets the tab margin
	void setTabMargin(const QMargins& tabMargin);

protected:
	/// Estimates the size of a tab
	QSize tabSizeHint(int index) const;

private:
	QMargins m_tabMargin;
};

#endif  // ZKRIBBONTABBAR_H
