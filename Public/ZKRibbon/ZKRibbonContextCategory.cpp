#include "ZKRibbonContextCategory.h"
#include <QList>
#include <QVariant>
#include "ZKRibbonElementManager.h"
#include <QDebug>

/**
 * \if ENGLISH
 * @brief Data class for storing ZKRibbonCategory information
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonCategoryData 类
 * \endif
 */
class ZKPrivateRibbonCategoryData
{
public:
    ZKRibbonCategory* categoryPage;
};

/**
 * \if ENGLISH
 * @brief Private data class for ZKRibbonContextCategory
 * @details This class holds private data for ZKRibbonContextCategory to implement the PIMPL idiom.
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonContextCategoryPrivate 类
 * @details 此类持有 ZKRibbonContextCategory 的私有数据，实现 PIMPL 设计模式。
 * \endif
 */
class ZKRibbonContextCategory::PrivateData
{
    ZK_RIBBON_DECLARE_PUBLIC(ZKRibbonContextCategory)
public:
    PrivateData(ZKRibbonContextCategory* p);

public:
    QList< ZKPrivateRibbonCategoryData > mCategoryDataList;
    QVariant mContextID;
    QColor mContextColor;
    QString mContextTitle;
};
ZKRibbonContextCategory::PrivateData::PrivateData(ZKRibbonContextCategory* p) : q_ptr(p)
{
}

//===================================================
// ZKRibbonContextCategory
//===================================================
ZKRibbonContextCategory::ZKRibbonContextCategory(QWidget* parent)
    : QObject(parent), d_ptr(new ZKRibbonContextCategory::PrivateData(this))
{
}

ZKRibbonContextCategory::~ZKRibbonContextCategory()
{
}

/**
 * \if ENGLISH
 * @brief Add a category page
 * @param title Category name
 * @return Created ZKRibbonCategory object
 * \endif
 *
 * \if CHINESE
 * @brief 添加标签
 * @param title 标签名字
 * @return 创建的 ZKRibbonCategory 对象
 * \endif
 */
ZKRibbonCategory* ZKRibbonContextCategory::addCategoryPage(const QString& title)
{
    ZKRibbonCategory* category = RibbonSubElementFactory->createRibbonCategory(parentWidget());
    category->setCategoryName(title);
    addCategoryPage(category);
    return (category);
}

/**
 * \if ENGLISH
 * @brief Add a category page
 * @param category ZKRibbonCategory object to add
 * \endif
 *
 * \if CHINESE
 * @brief 添加标签
 * @param category 要添加的 ZKRibbonCategory 对象
 * \endif
 */
void ZKRibbonContextCategory::addCategoryPage(ZKRibbonCategory* category)
{
    if (isHaveCategory(category)) {
        // cn:ZKRibbonContextCategory已经持有标签：%1，将跳过
        qWarning() << tr("ZKRibbonContextCategory have category %1,will skip").arg(category->categoryName());
        return;
    }
    category->markIsContextCategory(true);
    connect(category, &ZKRibbonCategory::categoryNameChanged, this, &ZKRibbonContextCategory::onCategoryTitleChanged);
    ZKPrivateRibbonCategoryData catData;
    catData.categoryPage = category;
    d_ptr->mCategoryDataList.append(catData);
    category->installEventFilter(this);
    Q_EMIT categoryPageAdded(category);
}

int ZKRibbonContextCategory::categoryCount() const
{
    return (d_ptr->mCategoryDataList.count());
}

void ZKRibbonContextCategory::setId(const QVariant& id)
{
    d_ptr->mContextID = id;
}

QVariant ZKRibbonContextCategory::id() const
{
    return (d_ptr->mContextID);
}

void ZKRibbonContextCategory::setContextColor(const QColor color)
{
    d_ptr->mContextColor = color;
}

QColor ZKRibbonContextCategory::contextColor() const
{
    return (d_ptr->mContextColor);
}

QWidget* ZKRibbonContextCategory::parentWidget() const
{
    return (qobject_cast< QWidget* >(parent()));
}

bool ZKRibbonContextCategory::eventFilter(QObject* watched, QEvent* e)
{
    if (nullptr == watched) {
        return (false);
    }
    switch (e->type()) {
    case QEvent::Close: {
        ZKRibbonCategory* c = qobject_cast< ZKRibbonCategory* >(watched);
        if (c) {
#ifdef ZK_RIBBON_DEBUG_HELP_DRAW
            qDebug() << " -----------> close event";
#endif
            takeCategory(c);
        }
    } break;

    default:
        break;
    }
    return (false);
}

/**
 * \if ENGLISH
 * @brief Get the context category title
 * @return Context title
 * \endif
 *
 * \if CHINESE
 * @brief 获取上下文标签的标题
 * @return 上下文标题
 * \endif
 */
QString ZKRibbonContextCategory::contextTitle() const
{
    return (d_ptr->mContextTitle);
}

/**
 * \if ENGLISH
 * @brief Set the context category title
 * @param contextTitle Context title to set
 * @note The title is only displayed in Office mode @ref ZKRibbonBar::RibbonStyle
 * @note This function will emit the contextTitleChanged signal
 * \endif
 *
 * \if CHINESE
 * @brief 设置上下文标签的标题，标题仅在office模式下显示 @ref ZKRibbonBar::RibbonStyle
 * @param contextTitle 要设置的上下文标题
 * @note 此函数会触发信号@sa contextTitleChanged
 * \endif
 */
void ZKRibbonContextCategory::setContextTitle(const QString& contextTitle)
{
    d_ptr->mContextTitle = contextTitle;
    Q_EMIT contextTitleChanged(contextTitle);
}

/**
 * \if ENGLISH
 * @brief Get the corresponding tab page
 * @param index Index of the category page
 * @return ZKRibbonCategory at the specified index
 * \endif
 *
 * \if CHINESE
 * @brief 获取对应的tab页
 * @param index 标签页的索引
 * @return 指定索引处的 ZKRibbonCategory
 * \endif
 */
ZKRibbonCategory* ZKRibbonContextCategory::categoryPage(int index)
{
    return (d_ptr->mCategoryDataList[ index ].categoryPage);
}

/**
 * \if ENGLISH
 * @brief Get all ZKRibbonCategory objects
 * @return List of ZKRibbonCategory pointers
 * \endif
 *
 * \if CHINESE
 * @brief 获取所有的ZKRibbonCategory*
 * @return ZKRibbonCategory 指针列表
 * \endif
 */
QList< ZKRibbonCategory* > ZKRibbonContextCategory::categoryList() const
{
    QList< ZKRibbonCategory* > res;

    for (const ZKPrivateRibbonCategoryData& c : zk_as_const(d_ptr->mCategoryDataList)) {
        res.append(c.categoryPage);
    }
    return (res);
}

/**
 * \if ENGLISH
 * @brief Remove this category, ZKRibbonContextCategory will no longer manage this category
 * @param category ZKRibbonCategory to remove
 * @return true if removal was successful
 * \endif
 *
 * \if CHINESE
 * @brief 移除这个category，这时ZKRibbonContextCategory不再管理这个category
 * @param category 要移除的 ZKRibbonCategory
 * @return 成功移除返回true
 * \endif
 */
bool ZKRibbonContextCategory::takeCategory(ZKRibbonCategory* category)
{
    for (int i = 0; i < d_ptr->mCategoryDataList.size(); ++i) {
        if (d_ptr->mCategoryDataList[ i ].categoryPage == category) {
            d_ptr->mCategoryDataList.takeAt(i);
            return (true);
        }
    }
    return (false);
}

/**
 * \if ENGLISH
 * @brief Check if the context maintains this ZKRibbonCategory
 * @param category ZKRibbonCategory to check
 * @return true if the context maintains this category
 * \endif
 *
 * \if CHINESE
 * @brief 判断上下文是否维护了此ZKRibbonCategory
 * @param category 要检查的 ZKRibbonCategory
 * @return 如果上下文维护此category则返回true
 * \endif
 */
bool ZKRibbonContextCategory::isHaveCategory(ZKRibbonCategory* category) const
{
    for (int i = 0; i < d_ptr->mCategoryDataList.size(); ++i) {
        if (d_ptr->mCategoryDataList[ i ].categoryPage == category) {
            return (true);
        }
    }
    return (false);
}

/**
 * \if ENGLISH
 * @brief Hide the context category
 * @details This method is equivalent to:
 * @code
 * ribbon->hideContextCategory(this);
 * @endcode
 * \endif
 *
 * \if CHINESE
 * @brief hide contextCategory/隐藏上下文标签
 * @details 此方法等同于：
 * @code
 * ribbon->hideContextCategory(this);
 * @endcode
 * \endif
 */
void ZKRibbonContextCategory::hide()
{
    if (ZKRibbonBar* ribbon = qobject_cast< ZKRibbonBar* >(parent())) {
        ribbon->hideContextCategory(this);
    }
}

/**
 * \if ENGLISH
 * @brief Show the context category
 * @details This method is equivalent to:
 * @code
 * ribbon->showContextCategory(this);
 * @endcode
 * \endif
 *
 * \if CHINESE
 * @brief show contextCategory/显示上下文标签
 * @details 此方法等同于：
 * @code
 * ribbon->showContextCategory(this);
 * @endcode
 * \endif
 */
void ZKRibbonContextCategory::show()
{
    if (ZKRibbonBar* ribbon = qobject_cast< ZKRibbonBar* >(parent())) {
        ribbon->showContextCategory(this);
    }
}

void ZKRibbonContextCategory::onCategoryTitleChanged(const QString& title)
{
    ZKRibbonCategory* category = qobject_cast< ZKRibbonCategory* >(sender());
    if (category) {
        Q_EMIT categoryTitleChanged(category, title);
    }
}
