#include "ZKColorPaletteGridWidget.h"
// Qt
#include <QMenu>
#include <QWidgetAction>
#include <QVBoxLayout>
#include <QColorDialog>
// SA
#include "ZKColorGridWidget.h"
/**
 * \if ENGLISH
 * @brief Private data class for ZKColorPaletteGridWidget
 * \endif
 *
 * \if CHINESE
 * @brief ZKColorPaletteGridWidget的私有数据类
 * \endif
 */
class ZKColorPaletteGridWidget::PrivateData
{
    ZK_COLOR_WIDGETS_DECLARE_PUBLIC(ZKColorPaletteGridWidget)
public:
    /**
     * \if ENGLISH
     * @brief Constructor for PrivateData
     * @param p Parent ZKColorPaletteGridWidget
     * \endif
     *
     * \if CHINESE
     * @brief PrivateData构造函数
     * @param p 父ZKColorPaletteGridWidget
     * \endif
     */
    PrivateData(ZKColorPaletteGridWidget* p);
    
    /**
     * \if ENGLISH
     * @brief Generate color palette
     * @param clrList Color list
     * @return Generated color palette
     * \endif
     *
     * \if CHINESE
     * @brief 生成color palette
     * @param clrList 颜色列表
     * @return 生成的颜色面板
     * \endif
     */
    QList< QColor > makeColorPalette(const QList< QColor >& clrList) const;

public:
    QList< int > mFactor { 180, 160, 140, 75, 50 };  ///< palette的比例因子，将调用QColor的lighter函数执行
    QVBoxLayout* mLayout { nullptr };                ///< 垂直布局
    ZKColorGridWidget* mMainColorList { nullptr };   ///< 这个用于显示标准颜色
    ZKColorGridWidget* mPaletteColorGrid { nullptr };  ///< 这个用于生成3行亮色，2行暗色的palette
};

ZKColorPaletteGridWidget::PrivateData::PrivateData(ZKColorPaletteGridWidget* p) : q_ptr(p)
{
    mLayout = new QVBoxLayout(p);
    p->setLayout(mLayout);
    mMainColorList    = new ZKColorGridWidget(p);
    mPaletteColorGrid = new ZKColorGridWidget(p);
    mLayout->addWidget(mMainColorList);
    mLayout->addWidget(mPaletteColorGrid);
    mLayout->setContentsMargins(1, 1, 1, 1);
    mLayout->setSpacing(8);
    QSizePolicy sizePolicy(QSizePolicy::Maximum, QSizePolicy::Maximum);
    mMainColorList->setSizePolicy(sizePolicy);
    mPaletteColorGrid->setSizePolicy(sizePolicy);
    mMainColorList->setColumnCount(0);
    mPaletteColorGrid->setVerticalSpacing(0);
}

QList< QColor > ZKColorPaletteGridWidget::PrivateData::makeColorPalette(const QList< QColor >& clrList) const
{
    QList< QColor > res;
    for (int f : ZKcolor_as_const(mFactor)) {
        for (const QColor& c : ZKcolor_as_const(clrList)) {
            res.append(c.lighter(f));
        }
    }
    return res;
}
//==============================================================
// ZKColorPaletteGridWidget
//==============================================================

/**
 * \if ENGLISH
 * @brief Constructor for ZKColorPaletteGridWidget with default standard colors
 * @param par Parent widget
 * \endif
 *
 * \if CHINESE
 * @brief 使用默认的标准颜色生成一个color palette
 * @param par 父部件
 * \endif
 */
ZKColorPaletteGridWidget::ZKColorPaletteGridWidget(QWidget* par) : QWidget(par), d_ptr(new PrivateData(this))
{
    init();
    setColorList(ZKRibbon::getStandardColorList());
}

/**
 * \if ENGLISH
 * @brief Constructor for ZKColorPaletteGridWidget with specified colors
 * @param cls Color list
 * @param par Parent widget
 * \endif
 *
 * \if CHINESE
 * @brief 根据指定的颜色生成一个color palette
 * @param cls 颜色列表
 * @param par 父部件
 * \endif
 */
ZKColorPaletteGridWidget::ZKColorPaletteGridWidget(const QList< QColor >& cls, QWidget* par)
    : QWidget(par), d_ptr(new PrivateData(this))
{
    init();
    setColorList(cls);
}

/**
 * \if ENGLISH
 * @brief Destructor for ZKColorPaletteGridWidget
 * \endif
 *
 * \if CHINESE
 * @brief ZKColorPaletteGridWidget析构函数
 * \endif
 */
ZKColorPaletteGridWidget::~ZKColorPaletteGridWidget()
{
}

/**
 * \if ENGLISH
 * @brief Initialize widget
 * \endif
 *
 * \if CHINESE
 * @brief 初始化部件
 * \endif
 */
void ZKColorPaletteGridWidget::init()
{
    connect(d_ptr->mMainColorList, &ZKColorGridWidget::colorClicked, this, &ZKColorPaletteGridWidget::onMainColorClicked);
    connect(d_ptr->mPaletteColorGrid, &ZKColorGridWidget::colorClicked, this, &ZKColorPaletteGridWidget::onPaletteColorClicked);
    QSizePolicy sizePolicy(QSizePolicy::Maximum, QSizePolicy::Maximum);
    setSizePolicy(sizePolicy);
    setColorIconSize(QSize(10, 10));
}

/**
 * \if ENGLISH
 * @brief Set color list, the number of colors determines the number of main color cards
 * @details Palette color cards will be generated based on factor
 * @param cls Color list
 * \endif
 *
 * \if CHINESE
 * @brief 设置颜色系列，颜色系列的个数决定了主色卡的数量，palette色卡会根据factor进行生成
 * @param cls 颜色列表
 * \endif
 */
void ZKColorPaletteGridWidget::setColorList(const QList< QColor >& cls)
{
    d_ptr->mMainColorList->setColumnCount(0);
    d_ptr->mMainColorList->setColorList(cls);
    d_ptr->mPaletteColorGrid->setColumnCount(cls.size());
    d_ptr->mPaletteColorGrid->setColorList(d_ptr->makeColorPalette(cls));
}

/**
 * \if ENGLISH
 * @brief Get color list
 * @return Color list
 * \endif
 *
 * \if CHINESE
 * @brief 获取颜色系列
 * @return 颜色列表
 * \endif
 */
QList< QColor > ZKColorPaletteGridWidget::colorList() const
{
    return d_ptr->mMainColorList->getColorList();
}

/**
 * \if ENGLISH
 * @brief Set color shade factor, factor determines the number of palette rows
 * @details Default factor is { 180, 160, 140, 75, 50 }, which will generate 5 rows
 * @details Each factor will apply QColor::lighter operation to standard colors
 * @param factor Factor list
 * \endif
 *
 * \if CHINESE
 * @brief 设置颜色深浅比例factor，factor决定了palette的行数，factor有5个，就有5行
 * @details 默认为{ 180, 160, 140, 75, 50 },相当于会有5行，每个系数会对标准颜色执行QColor::lighter操作
 * @param factor 因子列表
 * \endif
 */
void ZKColorPaletteGridWidget::setFactor(const QList< int >& factor)
{
    d_ptr->mFactor = factor;
    d_ptr->mPaletteColorGrid->setColorList(d_ptr->makeColorPalette(d_ptr->mMainColorList->getColorList()));
}

/**
 * \if ENGLISH
 * @brief Get factor list
 * @return Factor list
 * \endif
 *
 * \if CHINESE
 * @brief 获取色卡
 * @return 因子列表
 * \endif
 */
QList< int > ZKColorPaletteGridWidget::factor() const
{
    return d_ptr->mFactor;
}

/**
 * \if ENGLISH
 * @brief Set color icon size, default is 10*10
 * @param s Icon size
 * \endif
 *
 * \if CHINESE
 * @brief 设置颜色块的尺寸，默认为10*10
 * @param s 图标大小
 * \endif
 */
void ZKColorPaletteGridWidget::setColorIconSize(const QSize& s)
{
    d_ptr->mMainColorList->setColorIconSize(s);
    d_ptr->mPaletteColorGrid->setColorIconSize(s);
}

/**
 * \if ENGLISH
 * @brief Get color icon size
 * @return Icon size
 * \endif
 *
 * \if CHINESE
 * @brief 获取颜色块尺寸
 * @return 图标大小
 * \endif
 */
QSize ZKColorPaletteGridWidget::colorIconSize() const
{
    return d_ptr->mMainColorList->colorIconSize();
}

/**
 * \if ENGLISH
 * @brief Set whether color blocks are checkable
 * @param on Checkable state
 * \endif
 *
 * \if CHINESE
 * @brief 设置颜色块是否能被checked
 * @param on 可选中状态
 * \endif
 */
void ZKColorPaletteGridWidget::setColorCheckable(bool on)
{
    d_ptr->mMainColorList->setColorCheckable(on);
    d_ptr->mPaletteColorGrid->setColorCheckable(on);
}

/**
 * \if ENGLISH
 * @brief Check if color blocks are checkable
 * @return Checkable state
 * \endif
 *
 * \if CHINESE
 * @brief 检查颜色块是否可选中
 * @return 可选中状态
 * \endif
 */
bool ZKColorPaletteGridWidget::isColorCheckable() const
{
    return d_ptr->mMainColorList->isColorCheckable();
}

/**
 * \if ENGLISH
 * @brief Handle main color clicked
 * @param c Clicked color
 * \endif
 *
 * \if CHINESE
 * @brief 处理主颜色点击
 * @param c 点击的颜色
 * \endif
 */
void ZKColorPaletteGridWidget::onMainColorClicked(const QColor& c)
{
    d_ptr->mPaletteColorGrid->clearCheckedState();
    Q_EMIT colorClicked(c);
}

/**
 * \if ENGLISH
 * @brief Handle palette color clicked
 * @param c Clicked color
 * \endif
 *
 * \if CHINESE
 * @brief 处理调色板颜色点击
 * @param c 点击的颜色
 * \endif
 */
void ZKColorPaletteGridWidget::onPaletteColorClicked(const QColor& c)
{
    d_ptr->mMainColorList->clearCheckedState();
    Q_EMIT colorClicked(c);
}
