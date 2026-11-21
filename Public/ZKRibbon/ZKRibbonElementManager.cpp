#include "ZKRibbonElementManager.h"

/**
 * \if ENGLISH
 * @brief Constructor for ZKRibbonElementManager
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonElementManager 构造函数
 * \endif
 */
ZKRibbonElementManager::ZKRibbonElementManager()
{
    mFactory.reset(new ZKRibbonElementFactory());
}

/**
 * \if ENGLISH
 * @brief Destructor for ZKRibbonElementManager
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonElementManager 析构函数
 * \endif
 */
ZKRibbonElementManager::~ZKRibbonElementManager()
{
}

/**
 * \if ENGLISH
 * @brief Get the singleton instance of ZKRibbonElementManager
 * @return ZKRibbonElementManager singleton instance
 * \endif
 *
 * \if CHINESE
 * @brief 获取ZKRibbonElementManager的单例实例
 * @return ZKRibbonElementManager单例实例
 * \endif
 */
ZKRibbonElementManager* ZKRibbonElementManager::instance()
{
    static ZKRibbonElementManager s_instance;

    return (&(s_instance));
}

/**
 * \if ENGLISH
 * @brief Get the current ZKRibbonElementFactory
 * @return ZKRibbonElementFactory pointer
 * \endif
 *
 * \if CHINESE
 * @brief 获取当前的ZKRibbonElementFactory
 * @return ZKRibbonElementFactory指针
 * \endif
 */
ZKRibbonElementFactory* ZKRibbonElementManager::factory()
{
    return (mFactory.data());
}

/**
 * \if ENGLISH
 * @brief Setup the ZKRibbonElementFactory
 * @param fac ZKRibbonElementFactory pointer
 * \endif
 *
 * \if CHINESE
 * @brief 设置ZKRibbonElementFactory
 * @param fac ZKRibbonElementFactory指针
 * \endif
 */
void ZKRibbonElementManager::setupFactory(ZKRibbonElementFactory* fac)
{
    mFactory.reset(fac);
}
