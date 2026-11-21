#ifndef ZKRIBBONELEMENTMANAGER_H
#define ZKRIBBONELEMENTMANAGER_H
#include "ZKRibbonElementFactory.h"
#include "ZKRibbonGlobal.h"

/**
 * \if ENGLISH
 * @brief Global singleton class for managing ZKRibbonElementFactory
 * @details If you want to override a component, you first need to create your own ElementFactory
 * @code
 * class MyRibbonElementFactory : public ZKRibbonElementFactory{
 * public:
 *     ...
 *     virtual ZKRibbonPanel* createRibbonPanel(QWidget* parent){
 *         return new MyRibbonPanel(parent);
 *     }
 * };
 * @endcode
 * @details Then you need to set your own ElementFactory before creating the ribbonbar
 * @details This is typically done in the main function
 * @code
 * ZKRibbonElementManager::instance()->setupFactory(new MyRibbonElementFactory);
 * @endcode
 * @details This way, the panel created by ZKRibbon will be your overridden MyRibbonPanel
 * \endif
 *
 * \if CHINESE
 * @brief 此类是一个全局单例，用于管理ZKRibbonElementFactory
 * @details 如果你有自己的某个部件要重写，首先你需要有自己的ElementFactory
 * @code
 * class MyRibbonElementFactory : public ZKRibbonElementFactory{
 * public:
 *     ...
 *     virtual ZKRibbonPanel* createRibbonPanel(QWidget* parent){
 *         return new MyRibbonPanel(parent);
 *     }
 * };
 * @endcode
 * @details 然后，你需要在ribbonbar创建之前把自己的ElementFactory设置进去
 * @details 这个一般会在main函数中进行
 * @code
 * ZKRibbonElementManager::instance()->setupFactory(new MyRibbonElementFactory);
 * @endcode
 * @details 这样，ZKRibbon创建的panel就是你自己重写的MyRibbonPanel
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonElementManager
{
protected:
	/// Constructor for ZKRibbonElementManager
	ZKRibbonElementManager();

public:
	/// Destructor for ZKRibbonElementManager
	virtual ~ZKRibbonElementManager();
	/// Get the singleton instance
	static ZKRibbonElementManager* instance();
	/// Get the current factory
	ZKRibbonElementFactory* factory();
	/// Set the factory
	void setupFactory(ZKRibbonElementFactory* fac);

private:
	QScopedPointer< ZKRibbonElementFactory > mFactory;
};
#ifndef RibbonSubElementMgr
#define RibbonSubElementMgr ZKRibbonElementManager::instance()
#endif
#ifndef RibbonSubElementFactory
#define RibbonSubElementFactory ZKRibbonElementManager::instance()->factory()
#endif

#endif  // ZKRIBBONELEMENTMANAGER_H
