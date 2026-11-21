#ifndef ZKRIBBONWIDGET_H
#define ZKRIBBONWIDGET_H
#include "ZKRibbonGlobal.h"
#include <QWidget>

class ZKRibbonBar;
class QScreen;
/**
 * @brief 带ZKRibbonBar的Widget
 *
 * @note 注意，ZKRibbonWidget利用了布局来把ribbonbar放到最顶部，不要给此widget添加布局，否则会导致布局异常，
 * 正确的做法是把布局的窗口通过setWidget设置进ZKRibbonWidget
 *
 */
class ZKRIBBON_EXPORT ZKRibbonWidget : public QWidget
{
	Q_OBJECT
	ZK_RIBBON_DECLARE_PRIVATE(ZKRibbonWidget)
	friend class ZKRibbonBar;
	Q_PROPERTY(ZKRibbonTheme ribbonTheme READ ribbonTheme WRITE setRibbonTheme)

public:
	explicit ZKRibbonWidget(QWidget* parent = nullptr);
	~ZKRibbonWidget();
	// 返回ZKRibbonBar
	ZKRibbonBar* ribbonBar() const;
	// 设置ribbonbar
	void setRibbonBar(ZKRibbonBar* bar);

	// 注意主题在构造函数设置主题会不完全生效，使用QTimer投放到队列最后执行即可
    // QTimer::singleShot(0, this, [ this ]() { this->setRibbonTheme(ZKRibbonTheme::RibbonThemeDark); });
	void setRibbonTheme(ZKRibbonTheme theme);
	ZKRibbonTheme ribbonTheme() const;
	// 判断当前是否使用ribbon模式
	bool isUseRibbon() const;
    // 设置窗口
	void setWidget(QWidget* w);
	QWidget* widget() const;
    //
    QWidget* takeWidget();
private Q_SLOTS:
	void onPrimaryScreenChanged(QScreen* screen);
};

#endif  // ZKRIBBONWIDGET_H
