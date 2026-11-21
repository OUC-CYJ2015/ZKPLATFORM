#include "ZKRibbonCustomizeWidget.h"
#include <QDebug>
#include <QtCore/QVariant>
#include <QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QButtonGroup>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QTreeView>
#include <QtWidgets/QListView>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>
#include "ZKRibbonMainWindow.h"
#include "ZKRibbonPanel.h"
#include <QStandardItemModel>
#include <QButtonGroup>
#include <QInputDialog>
#include <QLineEdit>
#include <QDateTime>
#include <QXmlStreamWriter>
#include <QXmlStreamReader>
#include "ZKRibbonCustomizeData.h"
#include "ZKRibbonBar.h"
#include <QFile>
#include <QMessageBox>

////////////////////////////////////////////////////////////////////////////////////////////////////////
/// ZKRibbonCustomizeWidget
////////////////////////////////////////////////////////////////////////////////////////////////////////

bool sa_customize_datas_to_xml(QXmlStreamWriter* xml, const QList< ZKRibbonCustomizeData >& cds)
{
    if (cds.size() <= 0) {
        return (false);
    }

    xml->writeStartElement("sa-ribbon-customize");
    for (const ZKRibbonCustomizeData& d : cds) {
        xml->writeStartElement("customize-data");
        xml->writeAttribute("type", QString::number(d.actionType()));
        xml->writeAttribute("index", QString::number(d.indexValue));
        xml->writeAttribute("key", d.keyValue);
        xml->writeAttribute("category", d.categoryObjNameValue);
        xml->writeAttribute("panel", d.panelObjNameValue);
        xml->writeAttribute("row-prop", QString::number(d.actionRowProportionValue));

        xml->writeEndElement();
    }
    xml->writeEndElement();
    if (xml->hasError()) {
        qWarning() << "write has error";
    }
    return (true);
}

QList< ZKRibbonCustomizeData > sa_customize_datas_from_xml(QXmlStreamReader* xml, ZKRibbonActionsManager* mgr)
{
    // 先找到"sa-ribbon-customize"
    while (!xml->atEnd()) {

        if (xml->isStartElement() && (xml->name().toString() == "sa-ribbon-customize")) {
            break;
        }
        xml->readNext();
    }
    QList< ZKRibbonCustomizeData > res;

    // 开始遍历"customize-data"
    while (!xml->atEnd()) {
        if (xml->isStartElement() && (xml->name().toString() == "customize-data")) {
            // 首先读取属性type
            ZKRibbonCustomizeData d;
            QXmlStreamAttributes attrs = xml->attributes();
            if (!attrs.hasAttribute("type")) {
                // 说明异常，跳过这个
                xml->readNextStartElement();
                continue;
            }
            bool isOk = false;
            int v     = xml->attributes().value("type").toInt(&isOk);
            if (!isOk) {
                // 说明异常，跳过这个
                xml->readNextStartElement();
                continue;
            }
            d.setActionType(static_cast< ZKRibbonCustomizeData::ActionType >(v));
            // 开始读取子对象
            if (attrs.hasAttribute("index")) {
                v = xml->attributes().value("index").toInt(&isOk);
                if (isOk) {
                    d.indexValue = v;
                }
            }
            if (attrs.hasAttribute("key")) {
                d.keyValue = attrs.value("key").toString();
            }
            if (attrs.hasAttribute("category")) {
                d.categoryObjNameValue = attrs.value("category").toString();
            }
            if (attrs.hasAttribute("panel")) {
                d.panelObjNameValue = attrs.value("panel").toString();
            }
            if (attrs.hasAttribute("row-prop")) {
                v = xml->attributes().value("row-prop").toInt(&isOk);
                if (isOk) {
                    d.actionRowProportionValue = static_cast< ZKRibbonPanelItem::RowProportion >(v);
                }
            }
            d.setActionsManager(mgr);
            res.append(d);
        }
        xml->readNext();
    }
    if (xml->hasError()) {
        qWarning() << xml->errorString();
    }
    return (res);
}

int sa_customize_datas_apply(const QList< ZKRibbonCustomizeData >& cds, ZKRibbonBar* bar)
{
    int c = 0;

    for (const ZKRibbonCustomizeData& d : cds) {
        if (d.apply(bar)) {
            ++c;
        }
    }
    return (c);
}

int sa_customize_datas_reverse(const QList< ZKRibbonCustomizeData >& cds, ZKRibbonBar* bar)
{
    int c = 0;
    // todo 支持反向操作
    return (c);
}

bool sa_apply_customize_from_xml_file(const QString& filePath, ZKRibbonBar* bar, ZKRibbonActionsManager* mgr)
{
    QFile f(filePath);

    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return (false);
    }
    f.seek(0);
    QXmlStreamReader xml(&f);

    return (ZKRibbonCustomizeWidget::fromXml(&xml, bar, mgr));
}

/**
 * \if ENGLISH
 * @brief Build the UI for ZKRibbonCustomizeWidget
 * \endif
 *
 * \if CHINESE
 * @brief 构建ZKRibbonCustomizeWidget的Ui
 * \endif
 */
class ZKRibbonCustomizeWidgetUi
{
public:
    QHBoxLayout* horizontalLayoutMain;
    QVBoxLayout* verticalLayoutSelect;
    QLabel* labelSelectAction;
    QHBoxLayout* horizontalLayoutSearch;
    QComboBox* comboBoxActionIndex;
    QLineEdit* lineEditSearchAction;
    QListView* listViewSelect;
    QVBoxLayout* verticalLayoutMidButtons;
    QSpacerItem* verticalSpacerUp;
    QPushButton* pushButtonAdd;
    QPushButton* pushButtonDelete;
    QPushButton* pushButtonReset;
    QSpacerItem* verticalSpacerDown;
    QLabel* labelProportion;
    QComboBox* comboBoxActionProportion;
    QVBoxLayout* verticalLayoutResult;
    QLabel* labelCustomize;
    QHBoxLayout* horizontalLayoutCategorySelect;
    QRadioButton* radioButtonMainCategory;
    QRadioButton* radioButtonAllCategory;
    QButtonGroup* radioButtonGroup;
    QTreeView* treeViewResult;
    QHBoxLayout* horizontalLayoutActionOptBtns;
    QPushButton* pushButtonNewCategory;
    QPushButton* pushButtonNewPanel;
    QPushButton* pushButtonRename;
    QVBoxLayout* verticalLayoutRightButtons;
    QSpacerItem* verticalSpacerUp2;
    QToolButton* toolButtonUp;
    QToolButton* toolButtonDown;
    QSpacerItem* verticalSpacerDown2;

    void setupUi(QWidget* customizeWidget)
    {
        if (customizeWidget->objectName().isEmpty()) {
            customizeWidget->setObjectName(QStringLiteral("ZKRibbonCustomizeWidget"));
        }
        customizeWidget->resize(800, 600);
        horizontalLayoutMain = new QHBoxLayout(customizeWidget);
        horizontalLayoutMain->setObjectName(QStringLiteral("horizontalLayoutMain"));
        verticalLayoutSelect = new QVBoxLayout();
        verticalLayoutSelect->setObjectName(QStringLiteral("verticalLayoutSelect"));
        labelSelectAction = new QLabel(customizeWidget);
        labelSelectAction->setObjectName(QStringLiteral("labelSelectAction"));

        verticalLayoutSelect->addWidget(labelSelectAction);

        horizontalLayoutSearch = new QHBoxLayout();
        horizontalLayoutSearch->setObjectName(QStringLiteral("horizontalLayoutSearch"));
        comboBoxActionIndex = new QComboBox(customizeWidget);
        comboBoxActionIndex->setObjectName(QStringLiteral("comboBoxActionIndex"));
        comboBoxActionIndex->setEditable(false);

        horizontalLayoutSearch->addWidget(comboBoxActionIndex);

        lineEditSearchAction = new QLineEdit(customizeWidget);
        lineEditSearchAction->setObjectName(QStringLiteral("lineEditSearchAction"));

        horizontalLayoutSearch->addWidget(lineEditSearchAction);

        verticalLayoutSelect->addLayout(horizontalLayoutSearch);

        listViewSelect = new QListView(customizeWidget);
        listViewSelect->setObjectName(QStringLiteral("listViewSelect"));

        verticalLayoutSelect->addWidget(listViewSelect);

        horizontalLayoutMain->addLayout(verticalLayoutSelect);

        verticalLayoutMidButtons = new QVBoxLayout();
        verticalLayoutMidButtons->setObjectName(QStringLiteral("verticalLayoutMidButtons"));
        verticalSpacerUp = new QSpacerItem(20, 40, QSizePolicy::Minimum, QSizePolicy::Expanding);

        verticalLayoutMidButtons->addItem(verticalSpacerUp);

        pushButtonAdd = new QPushButton(customizeWidget);
        pushButtonAdd->setObjectName(QStringLiteral("pushButtonAdd"));
        pushButtonAdd->setEnabled(false);

        verticalLayoutMidButtons->addWidget(pushButtonAdd);

        pushButtonDelete = new QPushButton(customizeWidget);
        pushButtonDelete->setObjectName(QStringLiteral("pushButtonDelete"));
        pushButtonDelete->setEnabled(false);

        verticalLayoutMidButtons->addWidget(pushButtonDelete);

        verticalSpacerDown = new QSpacerItem(20, 40, QSizePolicy::Minimum, QSizePolicy::Expanding);

        verticalLayoutMidButtons->addItem(verticalSpacerDown);

        labelProportion = new QLabel(customizeWidget);
        labelProportion->setObjectName(QStringLiteral("labelProportion"));
        verticalLayoutMidButtons->addWidget(labelProportion);

        comboBoxActionProportion = new QComboBox(customizeWidget);
        comboBoxActionProportion->setObjectName(QStringLiteral("comboBoxActionProportion"));
        comboBoxActionProportion->setEditable(false);
        verticalLayoutMidButtons->addWidget(comboBoxActionProportion);
        horizontalLayoutMain->addLayout(verticalLayoutMidButtons);

        verticalLayoutResult = new QVBoxLayout();
        verticalLayoutResult->setObjectName(QStringLiteral("verticalLayoutResult"));
        labelCustomize = new QLabel(customizeWidget);
        labelCustomize->setObjectName(QStringLiteral("labelCustomize"));

        verticalLayoutResult->addWidget(labelCustomize);

        horizontalLayoutCategorySelect = new QHBoxLayout();
        horizontalLayoutCategorySelect->setObjectName(QStringLiteral("horizontalLayoutCategorySelect"));
        radioButtonMainCategory = new QRadioButton(customizeWidget);
        radioButtonMainCategory->setObjectName(QStringLiteral("radioButtonMainCategory"));
        radioButtonMainCategory->setChecked(false);

        horizontalLayoutCategorySelect->addWidget(radioButtonMainCategory);

        radioButtonAllCategory = new QRadioButton(customizeWidget);
        radioButtonAllCategory->setObjectName(QStringLiteral("radioButtonAllCategory"));
        radioButtonAllCategory->setChecked(true);

        horizontalLayoutCategorySelect->addWidget(radioButtonAllCategory);

        radioButtonGroup = new QButtonGroup(customizeWidget);
        radioButtonGroup->addButton(radioButtonMainCategory);
        radioButtonGroup->addButton(radioButtonAllCategory);

        verticalLayoutResult->addLayout(horizontalLayoutCategorySelect);

        treeViewResult = new QTreeView(customizeWidget);
        treeViewResult->setObjectName(QStringLiteral("treeViewResult"));
        treeViewResult->setHeaderHidden(true);
        treeViewResult->setSelectionMode(QAbstractItemView::SingleSelection);
        treeViewResult->setAnimated(true);                                   // 支持动画
        treeViewResult->setEditTriggers(QAbstractItemView::NoEditTriggers);  // 不允许直接在item上重命名

        verticalLayoutResult->addWidget(treeViewResult);

        horizontalLayoutActionOptBtns = new QHBoxLayout();
        horizontalLayoutActionOptBtns->setObjectName(QStringLiteral("horizontalLayoutActionOptBtns"));
        pushButtonNewCategory = new QPushButton(customizeWidget);
        pushButtonNewCategory->setObjectName(QStringLiteral("pushButtonNewCategory"));

        horizontalLayoutActionOptBtns->addWidget(pushButtonNewCategory);

        pushButtonNewPanel = new QPushButton(customizeWidget);
        pushButtonNewPanel->setObjectName(QStringLiteral("pushButtonNewPanel"));

        horizontalLayoutActionOptBtns->addWidget(pushButtonNewPanel);

        pushButtonRename = new QPushButton(customizeWidget);
        pushButtonRename->setObjectName(QStringLiteral("pushButtonRename"));

        horizontalLayoutActionOptBtns->addWidget(pushButtonRename);

        pushButtonReset = new QPushButton(customizeWidget);
        pushButtonReset->setObjectName(QStringLiteral("pushButtonReset"));
        horizontalLayoutActionOptBtns->addWidget(pushButtonReset);

        verticalLayoutResult->addLayout(horizontalLayoutActionOptBtns);

        horizontalLayoutMain->addLayout(verticalLayoutResult);

        verticalLayoutRightButtons = new QVBoxLayout();
        verticalLayoutRightButtons->setObjectName(QStringLiteral("verticalLayoutRightButtons"));
        verticalSpacerUp2 = new QSpacerItem(20, 40, QSizePolicy::Minimum, QSizePolicy::Expanding);

        verticalLayoutRightButtons->addItem(verticalSpacerUp2);

        toolButtonUp = new QToolButton(customizeWidget);
        toolButtonUp->setObjectName(QStringLiteral("pushButtonUp"));
        toolButtonUp->setArrowType(Qt::UpArrow);
        toolButtonUp->setAutoRaise(true);

        verticalLayoutRightButtons->addWidget(toolButtonUp);

        toolButtonDown = new QToolButton(customizeWidget);
        toolButtonDown->setObjectName(QStringLiteral("pushButtonDown"));
        toolButtonDown->setArrowType(Qt::DownArrow);
        toolButtonDown->setAutoRaise(true);

        verticalLayoutRightButtons->addWidget(toolButtonDown);

        verticalSpacerDown2 = new QSpacerItem(20, 40, QSizePolicy::Minimum, QSizePolicy::Expanding);

        verticalLayoutRightButtons->addItem(verticalSpacerDown2);

        horizontalLayoutMain->addLayout(verticalLayoutRightButtons);

        retranslateUi(customizeWidget);
    }  // setupUi

    void retranslateUi(QWidget* customizeWidget)
    {
        customizeWidget->setWindowTitle(QApplication::translate("ZKRibbonCustomizeWidget", "Customize Widget", Q_NULLPTR));
        labelSelectAction->setText(QApplication::translate("ZKRibbonCustomizeWidget", "Please Select", Q_NULLPTR));  // cn:请选择
        lineEditSearchAction->setInputMask(QString());
        lineEditSearchAction->setText(QString());
        lineEditSearchAction->setPlaceholderText(
            QApplication::translate("ZKRibbonCustomizeWidget", "Find Command", Q_NULLPTR));               // cn:查找命令
        pushButtonAdd->setText(QApplication::translate("ZKRibbonCustomizeWidget", "Add >>", Q_NULLPTR));  // cn:添加 >>
        pushButtonDelete->setText(QApplication::translate("ZKRibbonCustomizeWidget", "<< Remove", Q_NULLPTR));  // cn:<< 移除
        labelCustomize->setText(
            QApplication::translate("ZKRibbonCustomizeWidget", "Customize the Ribbon", Q_NULLPTR));  // cn:自定义功能区
        radioButtonMainCategory->setText(QApplication::translate("ZKRibbonCustomizeWidget", "Main Category", Q_NULLPTR));  // cn:主选项卡
        radioButtonAllCategory->setText(QApplication::translate("ZKRibbonCustomizeWidget", "All Category", Q_NULLPTR));  // cn:所有选项卡
        pushButtonNewCategory->setText(QApplication::translate("ZKRibbonCustomizeWidget", "New Category", Q_NULLPTR));  // cn:新建选项卡
        pushButtonNewPanel->setText(QApplication::translate("ZKRibbonCustomizeWidget", "New Group", Q_NULLPTR));  // cn:新建组
        pushButtonRename->setText(QApplication::translate("ZKRibbonCustomizeWidget", "Rename", Q_NULLPTR));  // cn:重命名
        pushButtonReset->setText(QApplication::translate("ZKRibbonCustomizeWidget", "reset", Q_NULLPTR));    // cn:重置
        labelProportion->setText(QApplication::translate("ZKRibbonCustomizeWidget", "proportion:", Q_NULLPTR));  // cn:比例
    }  // retranslateUi
};

/**
 * \if ENGLISH
 * @brief Manage the business logic of ZKRibbonCustomizeWidget
 * \endif
 *
 * \if CHINESE
 * @brief 管理ZKRibbonCustomizeWidget的业务逻辑
 * \endif
 */
class ZKRibbonCustomizeWidget::PrivateData
{
    ZK_RIBBON_DECLARE_PUBLIC(ZKRibbonCustomizeWidget)
public:
    ZKRibbonCustomizeWidget::RibbonTreeShowType mShowType { ZKRibbonCustomizeWidget::ShowAllCategory };  ///< 显示类型
    ZKRibbonBar* mRibbonBar { nullptr };                   ///< 保存ZKRibbonMainWindow的指针
    ZKRibbonActionsManager* mActionMgr { nullptr };        ///< action管理器
    ZKRibbonActionsManagerModel* mAcionModel { nullptr };  ///< action管理器对应的model
    QStandardItemModel* mRibbonModel { nullptr };          ///< 用于很成ribbon的树
    int mCustomizeCategoryCount { 0 };                     ///< 记录自定义Category的个数
    int mCustomizePanelCount { 0 };                        ///< 记录自定义Panel的个数
public:
    PrivateData(ZKRibbonCustomizeWidget* p);
    void updateModel();

    QList< ZKRibbonCustomizeData > mCustomizeDatasCache;    ///< 缓存记录所有的自定义动作
    QList< ZKRibbonCustomizeData > mCustomizeDatasApplied;  ///< 应用后的所有的自定义动作
    QList< ZKRibbonCustomizeData > mOldCustomizeDatas;      ///< 记录旧的自定义动作,本地文件缓存
    // 创建一个随机id，形如：pre_QDateTime::currentMSecsSinceEpoch_suf
    static QString makeRandomObjName(const QString& pre);

    int itemLevel(QStandardItem* item) const;

    //
    bool isCustomizeItem(QStandardItem* item) const;

    // 把item转换为category
    ZKRibbonCategory* itemToCategory(QStandardItem* item) const;

    // 把item转换为ZKRibbonPanel
    ZKRibbonPanel* itemToPanel(QStandardItem* item) const;

    // 获取item对应的object name
    QString itemObjectName(QStandardItem* item) const;

    // 判断是否可以自定义
    bool isItemCanCustomize(QStandardItem* item) const;

    // 从item转为action
    QAction* itemToAction(QStandardItem* item) const;
};

ZKRibbonCustomizeWidget::PrivateData::PrivateData(ZKRibbonCustomizeWidget* p)
    : q_ptr(p), mAcionModel(new ZKRibbonActionsManagerModel(p)), mRibbonModel(new QStandardItemModel(p))
{
}

void ZKRibbonCustomizeWidget::PrivateData::updateModel()
{
    if (mRibbonBar == nullptr) {
        return;
    }
    mRibbonModel->clear();
    ZKRibbonBar* ribbonbar               = mRibbonBar;
    QList< ZKRibbonCategory* > categorys = ribbonbar->categoryPages();

    for (const ZKRibbonCategory* c : zk_as_const(categorys)) {
        if ((mShowType == ZKRibbonCustomizeWidget::ShowMainCategory) && c->isContextCategory()) {
            // 如果是只显示主内容，如果是上下文标签就忽略
            continue;
        }
        QStandardItem* ci = new QStandardItem();
        if (c->isContextCategory()) {
            ci->setText(QString("[%1]").arg(c->categoryName()));
        } else {
            ci->setText(c->categoryName());
        }
        if (c->isCanCustomize() && !c->isContextCategory()) {
            // 上下文标签不做显示隐藏处理
            ci->setCheckable(true);
            ci->setCheckState(ribbonbar->isCategoryVisible(c) ? Qt::Checked : Qt::Unchecked);
            ci->setData(true, ZKRibbonCustomizeWidget::CanCustomizeRole);  // 标记这个是可以自定义的
        }
        ci->setData(0, ZKRibbonCustomizeWidget::LevelRole);
        ci->setData(QVariant::fromValue< qintptr >(qintptr(c)), ZKRibbonCustomizeWidget::PointerRole);
        QList< ZKRibbonPanel* > panels = c->panelList();
        for (const ZKRibbonPanel* p : zk_as_const(panels)) {
            QStandardItem* pi = new QStandardItem(p->panelName());
            pi->setData(1, ZKRibbonCustomizeWidget::LevelRole);
            pi->setData(QVariant::fromValue< qintptr >(qintptr(p)), ZKRibbonCustomizeWidget::PointerRole);
            if (p->isCanCustomize()) {
                pi->setData(true, ZKRibbonCustomizeWidget::CanCustomizeRole);  // 标记这个是可以自定义的
            }
            ci->appendRow(pi);
            const QList< ZKRibbonPanelItem* >& items = p->ribbonPanelItem();
            for (ZKRibbonPanelItem* i : zk_as_const(items)) {
                if (i->action->isSeparator()) {
                    continue;
                }
                QStandardItem* ii = new QStandardItem();
                //                if (i->customWidget) {
                //                    //如果是自定义窗口
                //                    if (i->widget()->windowTitle().isEmpty() && i->widget()->windowIcon().isNull()) {
                //                        delete ii;
                //                        continue;  //如果窗口啥也没有，就跳过
                //                    }
                //                    ii->setText(i->widget()->windowTitle());
                //                    ii->setIcon(i->widget()->windowIcon());
                //                    if (ZKRibbonCustomizeData::isCanCustomize(i->widget())) {
                //                        ii->setData(true, ZKRibbonCustomizeWidget::CanCustomizeRole); //标记这个是可以自定义的
                //                    }
                //                } else {
                //                    //不是自定义，说明是action
                //                    ii->setText(i->action->text());
                //                    ii->setIcon(i->action->icon());
                //                    if (ZKRibbonCustomizeData::isCanCustomize(i->action)) {
                //                        ii->setData(true, ZKRibbonCustomizeWidget::CanCustomizeRole); //标记这个是可以自定义的
                //                    }
                //                }
                ii->setText(i->action->text());
                ii->setIcon(i->action->icon());
                if (ZKRibbonCustomizeData::isCanCustomize(i->action)) {
                    ii->setData(true, ZKRibbonCustomizeWidget::CanCustomizeRole);  // 标记这个是可以自定义的
                }
                ii->setData(2, ZKRibbonCustomizeWidget::LevelRole);
                ii->setData(QVariant::fromValue< qintptr >(qintptr(i)), ZKRibbonCustomizeWidget::PointerRole);
                pi->appendRow(ii);
            }
        }
        mRibbonModel->appendRow(ci);
    }
}

/**
 * \if ENGLISH
 * @brief Create a random ID in the format: pre_QDateTime::currentMSecsSinceEpoch
 * @param pre Prefix
 * @return Random object name
 * \endif
 *
 * \if CHINESE
 * @brief 创建一个随机id，形如：pre_QDateTime::currentMSecsSinceEpoch
 * @param pre 前缀
 * @return 随机对象名称
 * \endif
 */
QString ZKRibbonCustomizeWidget::PrivateData::makeRandomObjName(const QString& pre)
{
    return (QString("%1_%2").arg(pre).arg(QDateTime::currentMSecsSinceEpoch()));
}

/**
 * \if ENGLISH
 * @brief Get the level of the item
 * @param item QStandardItem to check
 * @return Level of the item
 * \endif
 *
 * \if CHINESE
 * @brief 获取item的level
 * @param item 要检查的项
 * @return 项的层级
 * \endif
 */
int ZKRibbonCustomizeWidget::PrivateData::itemLevel(QStandardItem* item) const
{
    return (item->data(ZKRibbonCustomizeWidget::LevelRole).toInt());
}

/**
 * \if ENGLISH
 * @brief Check if item is a customize item
 * @details Customize items have CustomizeRole role set
 * @param item QStandardItem to check
 * @return true if the item is a customize item
 * \endif
 *
 * \if CHINESE
 * @brief 判断itemn为自定义的item，自定义的item都带有CustomizeRole角色
 * @param item 要检查的项
 * @return 如果是自定义item返回true
 * \endif
 */
bool ZKRibbonCustomizeWidget::PrivateData::isCustomizeItem(QStandardItem* item) const
{
    if (nullptr == item) {
        return (false);
    }
    return (item->data(ZKRibbonCustomizeWidget::CustomizeRole).isValid());
}

/**
 * \if ENGLISH
 * @brief Convert item to category
 * @param item QStandardItem to convert
 * @return ZKRibbonCategory pointer, nullptr if conversion fails
 * \endif
 *
 * \if CHINESE
 * @brief 把item转换为category
 * @param item 要转换的项
 * @return 无法转换返回nullptr
 * \endif
 */
ZKRibbonCategory* ZKRibbonCustomizeWidget::PrivateData::itemToCategory(QStandardItem* item) const
{
    int level = item->data(ZKRibbonCustomizeWidget::LevelRole).toInt();

    if (level != 0) {
        return (nullptr);
    }
    qintptr p = item->data(ZKRibbonCustomizeWidget::PointerRole).value< qintptr >();

    return (reinterpret_cast< ZKRibbonCategory* >(p));
}

/**
 * \if ENGLISH
 * @brief Convert item to panel
 * @param item QStandardItem to convert
 * @return ZKRibbonPanel pointer, nullptr if conversion fails
 * \endif
 *
 * \if CHINESE
 * @brief 把item转换为panel
 * @param item 要转换的项
 * @return 无法转换返回nullptr
 * \endif
 */
ZKRibbonPanel* ZKRibbonCustomizeWidget::PrivateData::itemToPanel(QStandardItem* item) const
{
    int level = item->data(ZKRibbonCustomizeWidget::LevelRole).toInt();

    if (level != 1) {
        return (nullptr);
    }
    qintptr p = item->data(ZKRibbonCustomizeWidget::PointerRole).value< qintptr >();

    return (reinterpret_cast< ZKRibbonPanel* >(p));
}

/**
 * \if ENGLISH
 * @brief Get the object name corresponding to the item
 * @param item QStandardItem to get object name from
 * @return Object name, empty QString if unable to get
 * \endif
 *
 * \if CHINESE
 * @brief 获取item对应的objectname
 * @param item 要获取的项
 * @return 如果无法获取，返回一个空的QString
 * \endif
 */
QString ZKRibbonCustomizeWidget::PrivateData::itemObjectName(QStandardItem* item) const
{
    QString objName;

    if (isCustomizeItem(item)) {
        // 说明是自定义的
        objName = item->data(ZKRibbonCustomizeWidget::CustomizeObjNameRole).toString();
    } else {
        // 说明这个是非自定义的
        int level = itemLevel(item);
        if (0 == level) {
            ZKRibbonCategory* category = itemToCategory(item);
            if (category) {
                objName = category->objectName();
            }
        } else if (1 == level) {
            ZKRibbonPanel* panel = itemToPanel(item);
            if (panel) {
                objName = panel->objectName();
            }
        }
    }
    return (objName);
}

/**
 * \if ENGLISH
 * @brief Check if item can be customized
 * @param item QStandardItem to check
 * @return true if the item can be customized
 * \endif
 *
 * \if CHINESE
 * @brief 判断item是否可自定义
 * @param item 要检查的项
 * @return 是否可自定义
 * \endif
 */
bool ZKRibbonCustomizeWidget::PrivateData::isItemCanCustomize(QStandardItem* item) const
{
    if (nullptr == item) {
        return (false);
    }
    QVariant v = item->data(ZKRibbonCustomizeWidget::CanCustomizeRole);

    if (v.isValid()) {
        return (v.toBool());
    }
    return (false);
}

/**
 * \if ENGLISH
 * @brief Convert item to action
 * @param item QStandardItem to convert
 * @return QAction pointer, nullptr if conversion fails
 * \endif
 *
 * \if CHINESE
 * @brief 从item 转为action
 * @param item 要转换的项
 * @return QAction指针
 * \endif
 */
QAction* ZKRibbonCustomizeWidget::PrivateData::itemToAction(QStandardItem* item) const
{
    if (2 != itemLevel(item)) {
        return (nullptr);
    }
    // 这里要非常注意，ZKRibbonCustomizeWidget::CustomizeRole为true时，说明这个是自定义的内容，
    // 这时PointerRole里存放的是action指针，不是ZKRibbonPanelItem
    QAction* act = nullptr;

    if (item->data(ZKRibbonCustomizeWidget::CustomizeRole).toBool()) {
        act = reinterpret_cast< QAction* >(item->data(ZKRibbonCustomizeWidget::PointerRole).value< qintptr >());
    } else {
        ZKRibbonPanelItem* pi =
            reinterpret_cast< ZKRibbonPanelItem* >(item->data(ZKRibbonCustomizeWidget::PointerRole).value< qintptr >());
        act = (pi->action);
    }
    return (act);
}

//===================================================
// ZKRibbonCustomizeWidget
//===================================================
/**
 * \if ENGLISH
 * @brief Constructor for ZKRibbonCustomizeWidget
 * @param ribbonWindow ZKRibbonMainWindow pointer to manage
 * @param parent Parent widget for UI generation, can be the same as ZKRibbonMainWindow
 * @param f Window flags, same as QWidget::QWidget second parameter
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonCustomizeWidget构造函数
 * @param ribbonWindow 传入需要管理的ZKRibbonMainWindow指针
 * @param parent 用于界面生成的parent，可以和ZKRibbonMainWindow一样
 * @param f 同QWidget::QWidget的第二个参数
 * \endif
 */
ZKRibbonCustomizeWidget::ZKRibbonCustomizeWidget(ZKRibbonMainWindow* ribbonWindow, QWidget* parent, Qt::WindowFlags f)
    : QWidget(parent, f), d_ptr(new ZKRibbonCustomizeWidget::PrivateData(this)), ui(new ZKRibbonCustomizeWidgetUi)
{
    init(ribbonWindow->ribbonBar());
}

ZKRibbonCustomizeWidget::ZKRibbonCustomizeWidget(ZKRibbonBar* ribbonbar, QWidget* parent, Qt::WindowFlags f)
    : QWidget(parent, f), d_ptr(new ZKRibbonCustomizeWidget::PrivateData(this)), ui(new ZKRibbonCustomizeWidgetUi)
{
    init(ribbonbar);
}

void ZKRibbonCustomizeWidget::init(ZKRibbonBar* ribbonbar)
{
    d_ptr->mRibbonBar = ribbonbar;
    ui->setupUi(this);
    ui->listViewSelect->setModel(d_ptr->mAcionModel);
    ui->treeViewResult->setModel(d_ptr->mRibbonModel);
    initConnection();
    updateModel();
}

ZKRibbonCustomizeWidget::~ZKRibbonCustomizeWidget()
{
    delete ui;
}

void ZKRibbonCustomizeWidget::initConnection()
{
    //    这个需要qt5.8以上支持
    //    connect(ui->comboBoxActionIndex, QOverload<int>::of(&QComboBox::currentIndexChanged)
    //        , this, &ZKRibbonCustomizeWidget::onComboBoxActionIndexCurrentIndexChanged);
    connect(ui->comboBoxActionIndex,
            static_cast< void (QComboBox::*)(int) >(&QComboBox::currentIndexChanged),
            this,
            &ZKRibbonCustomizeWidget::onComboBoxActionIndexCurrentIndexChanged);
    //    这个需要qt5.8以上支持
    //    connect(ui->radioButtonGroup, QOverload<QAbstractButton *>::of(&QButtonGroup::buttonClicked)
    //        , this, &ZKRibbonCustomizeWidget::onRadioButtonGroupButtonClicked);
    connect(ui->radioButtonGroup,
            static_cast< void (QButtonGroup::*)(QAbstractButton*) >(&QButtonGroup::buttonClicked),
            this,
            &ZKRibbonCustomizeWidget::onRadioButtonGroupButtonClicked);
    connect(ui->pushButtonNewCategory, &QPushButton::clicked, this, &ZKRibbonCustomizeWidget::onPushButtonNewCategoryClicked);
    connect(ui->pushButtonNewPanel, &QPushButton::clicked, this, &ZKRibbonCustomizeWidget::onPushButtonNewPanelClicked);
    connect(ui->pushButtonRename, &QPushButton::clicked, this, &ZKRibbonCustomizeWidget::onPushButtonRenameClicked);
    connect(ui->pushButtonAdd, &QPushButton::clicked, this, &ZKRibbonCustomizeWidget::onPushButtonAddClicked);
    connect(ui->pushButtonDelete, &QPushButton::clicked, this, &ZKRibbonCustomizeWidget::onPushButtonDeleteClicked);
    connect(ui->listViewSelect, &QAbstractItemView::clicked, this, &ZKRibbonCustomizeWidget::onListViewSelectClicked);
    connect(ui->treeViewResult, &QAbstractItemView::clicked, this, &ZKRibbonCustomizeWidget::onTreeViewResultClicked);
    connect(ui->toolButtonUp, &QToolButton::clicked, this, &ZKRibbonCustomizeWidget::onToolButtonUpClicked);
    connect(ui->toolButtonDown, &QToolButton::clicked, this, &ZKRibbonCustomizeWidget::onToolButtonDownClicked);
    connect(d_ptr->mRibbonModel, &QStandardItemModel::itemChanged, this, &ZKRibbonCustomizeWidget::onItemChanged);
    connect(ui->lineEditSearchAction, &QLineEdit::textEdited, this, &ZKRibbonCustomizeWidget::onLineEditSearchActionTextEdited);
    connect(ui->pushButtonReset, &QPushButton::clicked, this, &ZKRibbonCustomizeWidget::onPushButtonResetClicked);
}

/**
 * \if ENGLISH
 * @brief Set the action manager
 * @param mgr ZKRibbonActionsManager pointer
 * \endif
 *
 * \if CHINESE
 * @brief 设置action管理器
 * @param mgr ZKRibbonActionsManager 指针
 * \endif
 */
void ZKRibbonCustomizeWidget::setupActionsManager(ZKRibbonActionsManager* mgr)
{
    d_ptr->mActionMgr = mgr;
    if (d_ptr->mActionMgr) {
        d_ptr->mAcionModel->uninstallActionsManager();
    }
    d_ptr->mAcionModel->setupActionsManager(mgr);
    // 更新左边复选框
    QList< int > tags = mgr->actionTags();

    ui->comboBoxActionIndex->clear();
    for (int tag : zk_as_const(tags)) {
        if (mgr->tagName(tag).isEmpty())
            continue;
        ui->comboBoxActionIndex->addItem(mgr->tagName(tag), tag);
    }
}

/**
 * \if ENGLISH
 * @brief Check if there is content to store, corresponding to save action
 * @return true if there is content to save
 * \endif
 *
 * \if CHINESE
 * @brief 判断用户是否有要存储的内容，对应save动作
 * @return 是否有内容可保存
 * \endif
 */
bool ZKRibbonCustomizeWidget::isApplied() const
{
    return (d_ptr->mCustomizeDatasApplied.size() > 0);
}

/**
 * \if ENGLISH
 * @brief Check if there are modified contents, corresponding to apply action
 * @return true if there are cached changes
 * \endif
 *
 * \if CHINESE
 * @brief 判断用户是否有改动内容，对应apply动作
 * @return 是否有缓存的改动
 * \endif
 */
bool ZKRibbonCustomizeWidget::isCached() const
{
    return (d_ptr->mCustomizeDatasCache.size() > 0);
}

/**
 * \if ENGLISH
 * @brief Get the model
 * @return QStandardItemModel pointer
 * \endif
 *
 * \if CHINESE
 * @brief 获取model
 * @return QStandardItemModel指针
 * \endif
 */
const QStandardItemModel* ZKRibbonCustomizeWidget::model() const
{
    return (d_ptr->mRibbonModel);
}

/**
 * \if ENGLISH
 * @brief Update the model based on current radiobutton selection
 * \endif
 *
 * \if CHINESE
 * @brief 根据当前的radiobutton选项来更新model
 * \endif
 */
void ZKRibbonCustomizeWidget::updateModel()
{
    updateModel(ui->radioButtonAllCategory->isChecked() ? ShowAllCategory : ShowMainCategory);
    if (d_ptr->mRibbonBar) {
        ZKRibbonBar* bar = d_ptr->mRibbonBar;
        if (bar) {
            ui->comboBoxActionProportion->clear();
            if (bar->isTwoRowStyle()) {
                ui->comboBoxActionProportion->addItem(tr("large"), ZKRibbonPanelItem::Large);
                ui->comboBoxActionProportion->addItem(tr("small"), ZKRibbonPanelItem::Small);
            } else {
                ui->comboBoxActionProportion->addItem(tr("large"), ZKRibbonPanelItem::Large);
                ui->comboBoxActionProportion->addItem(tr("medium"), ZKRibbonPanelItem::Medium);
                ui->comboBoxActionProportion->addItem(tr("small"), ZKRibbonPanelItem::Small);
            }
        }
    }
}

/**
 * \if ENGLISH
 * @brief Update the model with specified type
 * @param type RibbonTreeShowType to use
 * \endif
 *
 * \if CHINESE
 * @brief 更新model
 * @param type 显示类型
 * \endif
 */
void ZKRibbonCustomizeWidget::updateModel(RibbonTreeShowType type)
{
    d_ptr->mShowType = type;
    d_ptr->updateModel();
}

/**
 * \if ENGLISH
 * @brief Apply all settings
 * @return true if any setting applied successfully
 * @note Returns true if any setting is applied successfully
 * \endif
 *
 * \if CHINESE
 * @brief 应用所有设定
 * @return 应用成功返回true
 * @note 所有设定有一个应用成功都会返回true
 * \endif
 */
bool ZKRibbonCustomizeWidget::applys()
{
    simplify();
    if (sa_customize_datas_apply(d_ptr->mCustomizeDatasCache, d_ptr->mRibbonBar) > 0) {
        // 将临时操作存入已应用操作，并清空临时操作
        makeActionsApplied();
        clearCache();
        return true;
    } else {
        return false;
    }
}

/**
 * \if ENGLISH
 * @brief Convert to XML
 * @details This function only writes elements, not document related content.
 *          If you need to write document, call QXmlStreamWriter::writeStartDocument() before this function,
 *          and call QXmlStreamWriter::writeEndDocument() after this function.
 * @note Before passing QXmlStreamWriter, you need to set the encoding to utf-8: xml->setCodec("utf-8");
 * @note Since QXmlStreamWriter does not support encoding when QString is used as io, and this cannot guarantee
 *       that Chinese characters will not appear in the customization process, QXmlStreamWriter should not be
 *       constructed through QString. If you need to use string, you need to construct through QByteArray.
 * @return false if exception occurs, also returns false if there is no customization data
 * @see sa_customize_datas_to_xml
 * \endif
 *
 * \if CHINESE
 * @brief 转换为xml
 * @details 此函数仅会写element，不会写document相关内容，因此如果需要写document，
 *          需要在此函数前调用QXmlStreamWriter::writeStartDocument(),在此函数后调用QXmlStreamWriter::writeEndDocument()
 * @note 注意，在传入QXmlStreamWriter之前，需要设置编码为utf-8:xml->setCodec("utf-8");
 * @note 由于QXmlStreamWriter在QString作为io时，是不支持编码的，而此又无法保证自定义过程不出现中文字符，
 *       因此，QXmlStreamWriter不应该通过QString进行构造，如果需要用到string，也需要通过QByteArray构造
 * @return 如果出现异常，返回false,如果没有自定义数据也会返回false
 * @see sa_customize_datas_to_xml
 * \endif
 */
bool ZKRibbonCustomizeWidget::toXml(QXmlStreamWriter* xml) const
{
    QList< ZKRibbonCustomizeData > res = d_ptr->mOldCustomizeDatas;

    if (isApplied())
        res << d_ptr->mCustomizeDatasApplied;
    if (isCached())
        res << d_ptr->mCustomizeDatasCache;

    res = ZKRibbonCustomizeData::simplify(res);
    return (sa_customize_datas_to_xml(xml, res));
}

/**
 * \if ENGLISH
 * @brief Write configuration to file
 * @param xmlpath XML file path
 * @return true if successful
 * \endif
 *
 * \if CHINESE
 * @brief 把配置写入文件中
 * @param xmlpath XML文件路径
 * @return 是否成功
 * \endif
 */
bool ZKRibbonCustomizeWidget::toXml(const QString& xmlpath) const
{
    QFile f(xmlpath);

    if (!f.open(QIODevice::ReadWrite | QIODevice::Truncate | QIODevice::Text)) {
        return (false);
    }
    QXmlStreamWriter xml(&f);

    xml.setAutoFormatting(true);
    xml.setAutoFormattingIndent(2);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)  // QXmlStreamWriter always encodes XML in UTF-8.
    xml.setCodec("utf-8");                  // 在writeStartDocument之前指定编码
#endif
    xml.writeStartDocument();
    bool isOK = toXml(&xml);

    xml.writeEndDocument();
    f.close();
    return (isOK);
}

/**
 * \if ENGLISH
 * @brief Load QList<ZKRibbonCustomizeData> from XML
 * @details For file-based settings, it is recommended to call this function before the dialog is displayed
 *          to ensure correct recording of stacked settings
 * @param xml XML stream reader
 * @note This function should be called after @ref setupActionsManager
 * \endif
 *
 * \if CHINESE
 * @brief 从xml中加载QList<ZKRibbonCustomizeData>
 * @details 对于基于配置文件的设置，对话框显示前建议调用此函数，保证叠加设置的正确记录
 * @param xml XML流读取器
 * @note 此函数要在@ref setupActionsManager 函数之后调用
 * \endif
 */
void ZKRibbonCustomizeWidget::fromXml(QXmlStreamReader* xml)
{
    QList< ZKRibbonCustomizeData > cds = sa_customize_datas_from_xml(xml, d_ptr->mActionMgr);

    d_ptr->mOldCustomizeDatas = cds;
}

/**
 * \if ENGLISH
 * @brief Load QList<ZKRibbonCustomizeData> from XML file
 * @details For file-based settings, it is recommended to call this function before the dialog is displayed
 *          to ensure correct recording of stacked settings
 * @param xmlpath XML file path
 * @note This function should be called after @ref setupActionsManager
 * @note If the program loads custom configuration after startup, you need to call this function when calling this window
 *       to load the original configuration. The old actions will be saved when generating new actions,
 *       but this loaded action will not be called when applys is called.
 * \endif
 *
 * \if CHINESE
 * @brief 从xml中加载QList<ZKRibbonCustomizeData>
 * @details 对于基于配置文件的设置，对话框显示前建议调用此函数，保证叠加设置的正确记录
 * @param xmlpath XML文件路径
 * @note 此函数要在@ref setupActionsManager 函数之后调用
 * @note 如果程序启动后加载了自定义配置，再调用此窗口时需要调用此函数，把原来的配置加载进来，
 *       在生成新动作时会把旧动作保存，但在调用applys时不会调用此加载的动作
 * \endif
 */
void ZKRibbonCustomizeWidget::fromXml(const QString& xmlpath)
{
    QFile f(xmlpath);

    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }
    f.seek(0);
    QXmlStreamReader xml(&f);

    fromXml(&xml);
}

/**
 * \if ENGLISH
 * @brief Apply XML configuration
 * @note Repeating loading a configuration file will cause exceptions. To avoid this, generally use a variable to ensure it is only loaded once.
 * @param xml XML stream reader
 * @param bar ZKRibbonBar pointer
 * @param mgr ZKRibbonActionsManager pointer
 * @return Returns true if any setting is applied successfully
 * @see sa_customize_datas_from_xml sa_customize_datas_apply sa_apply_customize_from_xml_file
 * \endif
 *
 * \if CHINESE
 * @brief 应用xml配置
 * @note 重复加载一个配置文件会发生异常，为了避免此类事件发生，一般通过一个变量保证只加载一次
 * @param xml XML流读取器
 * @param bar ZKRibbonBar指针
 * @param mgr ZKRibbonActionsManager指针
 * @return 所有设定有一个应用成功都会返回true
 * @see sa_customize_datas_from_xml sa_customize_datas_apply sa_apply_customize_from_xml_file
 * \endif
 */
bool ZKRibbonCustomizeWidget::fromXml(QXmlStreamReader* xml, ZKRibbonBar* bar, ZKRibbonActionsManager* mgr)
{
    // 先找到sa-ribbon-customize标签
    QList< ZKRibbonCustomizeData > cds = sa_customize_datas_from_xml(xml, mgr);

    return (sa_customize_datas_apply(cds, bar) > 0);
}

/**
 * \if ENGLISH
 * @brief Make actions applied
 * \endif
 *
 * \if CHINESE
 * @brief 清除已应用的动作
 * \endif
 */
void ZKRibbonCustomizeWidget::makeActionsApplied()
{
    d_ptr->mCustomizeDatasApplied << d_ptr->mCustomizeDatasCache;
}

/**
 * \if ENGLISH
 * @brief Clear applied actions
 * @note Need to clear applied actions after cancel operation
 * \endif
 *
 * \if CHINESE
 * @brief 清除applied的动作
 * @note cancel操作后需要清空已应用的动作
 * \endif
 */
void ZKRibbonCustomizeWidget::clearApplied()
{
    d_ptr->mCustomizeDatasApplied.clear();
}

/**
 * \if ENGLISH
 * @brief Clear cached actions
 * @note After executing applys function, if you want to continue calling, you should clear, otherwise it will cause exceptions
 * \endif
 *
 * \if CHINESE
 * @brief 清除缓存动作
 * @note 在执行applys函数后，如果要继续调用，应该clear，否则会导致异常
 * \endif
 */
void ZKRibbonCustomizeWidget::clearCache()
{
    d_ptr->mCustomizeDatasCache.clear();
}

/**
 * \if ENGLISH
 * @brief Clear all actions, excluding locally read data
 * \endif
 *
 * \if CHINESE
 * @brief 清除所有动作，不包含本地读取的数据
 * \endif
 */
void ZKRibbonCustomizeWidget::clear()
{
    clearApplied();
    clearCache();
}

/**
 * \if ENGLISH
 * @brief Simplify customize data
 * \endif
 *
 * \if CHINESE
 * @brief 精简
 * \endif
 */
void ZKRibbonCustomizeWidget::simplify()
{
    d_ptr->mCustomizeDatasCache = ZKRibbonCustomizeData::simplify(d_ptr->mCustomizeDatasCache);
}

/**
 * \if ENGLISH
 * @brief Get the row proportion selected in the current interface
 * @return ZKRibbonPanelItem::RowProportion
 * \endif
 *
 * \if CHINESE
 * @brief 获取当前界面选中的行属性
 * @return 行比例
 * \endif
 */
ZKRibbonPanelItem::RowProportion ZKRibbonCustomizeWidget::selectedRowProportion() const
{
    return (static_cast< ZKRibbonPanelItem::RowProportion >(ui->comboBoxActionProportion->currentData().toInt()));
}

/**
 * \if ENGLISH
 * @brief Get the action selected in listview
 * @return Returns nullptr if no action is selected
 * @note To get the action selected in treeview, use @ref itemToAction function
 * \endif
 *
 * \if CHINESE
 * @brief 获取listview中选中的action
 * @return 如果没有选中action，返回nullptr
 * @note 如果要获取treeview选中的action，使用@ref itemToAction 函数
 * \endif
 */
QAction* ZKRibbonCustomizeWidget::selectedAction() const
{
    QItemSelectionModel* m = ui->listViewSelect->selectionModel();

    if ((nullptr == m) || !m->hasSelection()) {
        return (nullptr);
    }
    QModelIndex i = m->currentIndex();

    return (d_ptr->mAcionModel->indexToAction(i));
}

/**
 * \if ENGLISH
 * @brief Convert item to action
 * @param item QStandardItem to convert
 * @return Returns nullptr if no action can be converted
 * \endif
 *
 * \if CHINESE
 * @brief 把item转换为action
 * @param item 要转换的项
 * @return 如果没有action可转换，返回nullptr
 * \endif
 */
QAction* ZKRibbonCustomizeWidget::itemToAction(QStandardItem* item) const
{
    return (d_ptr->itemToAction(item));
}

/**
 * \if ENGLISH
 * @brief Get the selected item in ribbon tree
 * @return Selected QStandardItem pointer
 * \endif
 *
 * \if CHINESE
 * @brief 获取ribbon tree选中的item
 * @return 选中的项
 * \endif
 */
QStandardItem* ZKRibbonCustomizeWidget::selectedItem() const
{
    QItemSelectionModel* m = ui->treeViewResult->selectionModel();

    if ((nullptr == m) || !m->hasSelection()) {
        return (nullptr);
    }
    QModelIndex i = m->currentIndex();

    return (d_ptr->mRibbonModel->itemFromIndex(i));
}

/**
 * \if ENGLISH
 * @brief Get the level of selected ribbon tree item
 * @return -1 for abnormal selection, 0 for category selected, 1 for panel selected, 2 for action selected
 * \endif
 *
 * \if CHINESE
 * @brief 获取选中的ribbon tree 的level
 * @return -1为选中异常，0代表选中了category 1代表选中了panel 2代表选中了action
 * \endif
 */
int ZKRibbonCustomizeWidget::selectedRibbonLevel() const
{
    QStandardItem* item = selectedItem();

    if (item) {
        return (itemLevel(item));
    }
    return (-1);
}

/**
 * \if ENGLISH
 * @brief Get the level of StandardItem
 * @param item QStandardItem to check
 * @return Level of the item
 * \endif
 *
 * \if CHINESE
 * @brief 获取StandardItem 的level
 * @param item 要检查的项
 * @return 项的层级
 * \endif
 */
int ZKRibbonCustomizeWidget::itemLevel(QStandardItem* item) const
{
    return (d_ptr->itemLevel(item));
}

/**
 * \if ENGLISH
 * @brief Set an item to be selected
 * @param item QStandardItem to select
 * @param ensureVisible Whether to ensure the item is visible
 * \endif
 *
 * \if CHINESE
 * @brief 设置某个item被选中
 * @param item 要选中的项
 * @param ensureVisible 是否确保项可见
 * \endif
 */
void ZKRibbonCustomizeWidget::setSelectItem(QStandardItem* item, bool ensureVisible)
{
    QItemSelectionModel* m = ui->treeViewResult->selectionModel();

    if (nullptr == m) {
        return;
    }
    if (m) {
        m->clearSelection();
        m->setCurrentIndex(item->index(), QItemSelectionModel::SelectCurrent);
    }
    if (ensureVisible) {
        ui->treeViewResult->scrollTo(item->index());
    }
}

/**
 * \if ENGLISH
 * @brief Check if item can be customized
 * @param item QStandardItem to check
 * @return true if the item can be customized
 * \endif
 *
 * \if CHINESE
 * @brief 判断itemn能否改动，可以改动返回true
 * @param item 要检查的项
 * @return 是否可自定义
 * \endif
 */
bool ZKRibbonCustomizeWidget::isItemCanCustomize(QStandardItem* item) const
{
    return (d_ptr->isItemCanCustomize(item));
}

bool ZKRibbonCustomizeWidget::isSelectedItemCanCustomize() const
{
    return (isItemCanCustomize(selectedItem()));
}

/**
 * \if ENGLISH
 * @brief Check if item is a customize item
 * @param item QStandardItem to check
 * @return true if the item is a customize item
 * \endif
 *
 * \if CHINESE
 * @brief 判断itemn能否改动，可以改动返回true
 * @param item 要检查的项
 * @return 是否是自定义项
 * \endif
 */
bool ZKRibbonCustomizeWidget::isCustomizeItem(QStandardItem* item) const
{
    return (d_ptr->isCustomizeItem(item));
}

bool ZKRibbonCustomizeWidget::isSelectedItemIsCustomize() const
{
    return (isCustomizeItem(selectedItem()));
}

void ZKRibbonCustomizeWidget::removeItem(QStandardItem* item)
{
    if (item->parent()) {
        item->parent()->removeRow(item->row());
    } else {
        d_ptr->mRibbonModel->removeRow(item->row());
    }
}

void ZKRibbonCustomizeWidget::onComboBoxActionIndexCurrentIndexChanged(int index)
{
    int tag = ui->comboBoxActionIndex->itemData(index).toInt();

    d_ptr->mAcionModel->setFilter(tag);
}

void ZKRibbonCustomizeWidget::onRadioButtonGroupButtonClicked(QAbstractButton* b)
{
    updateModel(b == ui->radioButtonAllCategory ? ShowAllCategory : ShowMainCategory);
}

void ZKRibbonCustomizeWidget::onPushButtonNewCategoryClicked()
{
    int row                = d_ptr->mRibbonModel->rowCount();
    QItemSelectionModel* m = ui->treeViewResult->selectionModel();

    if (m && m->hasSelection()) {
        QModelIndex i = m->currentIndex();
        while (i.parent().isValid()) {
            i = i.parent();
        }
        // 获取选中的最顶层item
        row = i.row() + 1;
    }
    QStandardItem* ni = new QStandardItem(tr("new category[customize]%1").arg(++(d_ptr->mCustomizeCategoryCount)));

    ni->setData(0, ZKRibbonCustomizeWidget::LevelRole);
    d_ptr->mRibbonModel->insertRow(row, ni);
    // 设置新增的为选中
    setSelectItem(ni);
    // 把动作插入动作列表中
    ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeAddCategoryCustomizeData(
        ni->text(), ni->row(), ZKRibbonCustomizeWidget::PrivateData::makeRandomObjName("category"));

    d_ptr->mCustomizeDatasCache.append(d);
    ni->setData(true, ZKRibbonCustomizeWidget::CanCustomizeRole);  // 有CustomizeRole，必有CanCustomizeRole
    ni->setData(true, ZKRibbonCustomizeWidget::CustomizeRole);
    ni->setData(d.categoryObjNameValue, ZKRibbonCustomizeWidget::CustomizeObjNameRole);
}

void ZKRibbonCustomizeWidget::onPushButtonNewPanelClicked()
{
    QStandardItem* item = selectedItem();

    if (nullptr == item) {
        return;
    }
    int level = selectedRibbonLevel();

    QStandardItem* ni = new QStandardItem(tr("new panel[customize]%1").arg(++(d_ptr->mCustomizePanelCount)));

    ni->setData(1, ZKRibbonCustomizeWidget::LevelRole);

    if (0 == level) {
        // 说明是category,插入到最后
        item->appendRow(ni);
    } else if (1 == level) {
        // 说明选择的是panel，插入到此panel之后
        QStandardItem* categoryItem = item->parent();
        if (nullptr == categoryItem) {
            return;
        }
        categoryItem->insertRow(item->row() + 1, ni);
    } else {
        // 不符合就删除退出
        delete ni;
        ni = nullptr;
        return;
    }
    // 查找category的object name
    QStandardItem* categoryItem = ni->parent();
    QString categoryObjName     = "";

    categoryObjName         = d_ptr->itemObjectName(categoryItem);
    ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeAddPanelCustomizeData(
        ni->text(), ni->row(), categoryObjName, ZKRibbonCustomizeWidget::PrivateData::makeRandomObjName("panel"));

    d_ptr->mCustomizeDatasCache.append(d);
    ni->setData(true, ZKRibbonCustomizeWidget::CanCustomizeRole);  // 有CustomizeRole，必有CanCustomizeRole
    ni->setData(true, ZKRibbonCustomizeWidget::CustomizeRole);
    ni->setData(d.panelObjNameValue, ZKRibbonCustomizeWidget::CustomizeObjNameRole);
    setSelectItem(ni);
}

void ZKRibbonCustomizeWidget::onPushButtonRenameClicked()
{
    QStandardItem* item = selectedItem();

    if (nullptr == item) {
        return;
    }
    bool ok;
    QString text = "";

    text = QInputDialog::getText(this, tr("rename"), tr("name:"), QLineEdit::Normal, item->text(), &ok);

    if (!ok || text.isEmpty()) {
        return;
    }
    int level = itemLevel(item);

    if (0 == level) {
        // 改Category名
        QString cateObjName     = d_ptr->itemObjectName(item);
        ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeRenameCategoryCustomizeData(text, cateObjName);
        d_ptr->mCustomizeDatasCache.append(d);
    } else if (1 == level) {
        QString cateObjName     = d_ptr->itemObjectName(item->parent());
        QString panelObjName    = d_ptr->itemObjectName(item);
        ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeRenamePanelCustomizeData(text, cateObjName, panelObjName);
        d_ptr->mCustomizeDatasCache.append(d);
    } else {
        // action 不允许改名
        return;
    }
    item->setText(text);
}

void ZKRibbonCustomizeWidget::onPushButtonAddClicked()
{
    QAction* act        = selectedAction();
    QStandardItem* item = selectedItem();

    if ((nullptr == act) || (nullptr == item)) {
        return;
    }
    int level = itemLevel(item);

    if (0 == level) {
        // 选中category不进行操作
        return;
    } else if (2 == level) {
        // 选中action，添加到这个action之后,把item设置为panel
        item = item->parent();
    }
    QString panelObjName    = d_ptr->itemObjectName(item);
    QString categoryObjName = d_ptr->itemObjectName(item->parent());
    QString key             = d_ptr->mActionMgr->key(act);

    ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeAddActionCustomizeData(
        key, d_ptr->mActionMgr, selectedRowProportion(), categoryObjName, panelObjName);

    d_ptr->mCustomizeDatasCache.append(d);

    QStandardItem* actItem = new QStandardItem(act->icon(), act->text());

    actItem->setData(2, ZKRibbonCustomizeWidget::LevelRole);
    actItem->setData(true, ZKRibbonCustomizeWidget::CanCustomizeRole);  // 有CustomizeRole，必有CanCustomizeRole
    actItem->setData(true, ZKRibbonCustomizeWidget::CustomizeRole);
    actItem->setData(act->objectName(), ZKRibbonCustomizeWidget::CustomizeObjNameRole);
    actItem->setData(qintptr(act), ZKRibbonCustomizeWidget::PointerRole);  // 把action指针传入
    item->appendRow(actItem);
}

void ZKRibbonCustomizeWidget::onPushButtonDeleteClicked()
{
    QStandardItem* item = selectedItem();

    if (nullptr == item) {
        return;
    }
    if (!isItemCanCustomize(item)) {
        return;
    }
    int level = itemLevel(item);

    if (0 == level) {
        // 删除category
        ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeRemoveCategoryCustomizeData(d_ptr->itemObjectName(item));
        d_ptr->mCustomizeDatasCache.append(d);
    } else if (1 == level) {
        // 删除panel
        QString catObjName      = d_ptr->itemObjectName(item->parent());
        QString panelObjName    = d_ptr->itemObjectName(item);
        ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeRemovePanelCustomizeData(catObjName, panelObjName);
        d_ptr->mCustomizeDatasCache.append(d);
    } else if (2 == level) {
        // 删除Action
        QString catObjName   = d_ptr->itemObjectName(item->parent()->parent());
        QString panelObjName = d_ptr->itemObjectName(item->parent());
        QAction* act         = itemToAction(item);
        QString key          = d_ptr->mActionMgr->key(act);
        if (key.isEmpty() || catObjName.isEmpty() || panelObjName.isEmpty()) {
            return;
        }

        ZKRibbonCustomizeData d =
            ZKRibbonCustomizeData::makeRemoveActionCustomizeData(catObjName, panelObjName, key, d_ptr->mActionMgr);
        d_ptr->mCustomizeDatasCache.append(d);
    }
    // 执行删除操作
    removeItem(item);
    // 删除后重新识别
    ui->pushButtonAdd->setEnabled(selectedAction() && isSelectedItemIsCustomize() && selectedRibbonLevel() > 0);
    ui->pushButtonDelete->setEnabled(isSelectedItemIsCustomize());
}

void ZKRibbonCustomizeWidget::onListViewSelectClicked(const QModelIndex& index)
{
    // 每次点击，判断是否可以进行操作，决定pushButtonAdd和pushButtonDelete的显示状态
    // 点击了listview，判断treeview的状态
    Q_UNUSED(index);
    ui->pushButtonAdd->setEnabled(isSelectedItemCanCustomize() && selectedRibbonLevel() > 0);
    ui->pushButtonDelete->setEnabled(isSelectedItemCanCustomize());
}

void ZKRibbonCustomizeWidget::onTreeViewResultClicked(const QModelIndex& index)
{
    Q_UNUSED(index);
    // 每次点击，判断是否可以进行操作，决定pushButtonAdd和pushButtonDelete的显示状态
    QStandardItem* item = selectedItem();

    if (nullptr == item) {
        return;
    }
    int level = itemLevel(item);

    ui->pushButtonAdd->setEnabled(selectedAction() && (level > 0) && isItemCanCustomize(item));
    ui->pushButtonDelete->setEnabled(isItemCanCustomize(item));  // 有CustomizeRole，必有CanCustomizeRole
    ui->pushButtonRename->setEnabled(
        level != 2 || isItemCanCustomize(item));  // QAction 不能改名 ， 有CustomizeRole，必有CanCustomizeRole
}

void ZKRibbonCustomizeWidget::onToolButtonUpClicked()
{
    QStandardItem* item = selectedItem();

    if ((nullptr == item) || (0 == item->row())) {
        return;
    }
    int level = itemLevel(item);

    if (0 == level) {
        // 移动category
        ZKRibbonCustomizeData d =
            ZKRibbonCustomizeData::makeChangeCategoryOrderCustomizeData(d_ptr->itemObjectName(item), -1);
        d_ptr->mCustomizeDatasCache.append(d);
        int r = item->row();
        item  = d_ptr->mRibbonModel->takeItem(r);
        d_ptr->mRibbonModel->removeRow(r);
        d_ptr->mRibbonModel->insertRow(r - 1, item);
    } else if (1 == level) {
        QStandardItem* paritem  = item->parent();
        ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeChangePanelOrderCustomizeData(
            d_ptr->itemObjectName(paritem), d_ptr->itemObjectName(item), -1);
        d_ptr->mCustomizeDatasCache.append(d);
        int r = item->row();
        item  = paritem->takeChild(r);
        paritem->removeRow(r);
        paritem->insertRow(r - 1, item);
    } else if (2 == level) {
        QStandardItem* panelItem    = item->parent();
        QStandardItem* categoryItem = panelItem->parent();
        QAction* act                = itemToAction(item);
        if (!act) {
            return;
        }
        QString key             = d_ptr->mActionMgr->key(act);
        ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeChangeActionOrderCustomizeData(
            d_ptr->itemObjectName(categoryItem), d_ptr->itemObjectName(panelItem), key, d_ptr->mActionMgr, -1);
        d_ptr->mCustomizeDatasCache.append(d);
        int r = item->row();
        item  = panelItem->takeChild(r);
        panelItem->removeRow(r);
        panelItem->insertRow(r - 1, item);
    }

    // 保持焦点，方便连续操作
    setSelectItem(item);
    onTreeViewResultClicked(item->index());
}

void ZKRibbonCustomizeWidget::onToolButtonDownClicked()
{
    QStandardItem* item = selectedItem();

    if (item == nullptr) {
        return;
    }
    int count = 0;

    if (item->parent()) {
        count = item->parent()->rowCount();
    } else {
        count = d_ptr->mRibbonModel->rowCount();
    }
    if ((nullptr == item) || ((count - 1) == item->row())) {
        return;
    }
    int level = itemLevel(item);

    if (0 == level) {
        // 移动category
        ZKRibbonCustomizeData d =
            ZKRibbonCustomizeData::makeChangeCategoryOrderCustomizeData(d_ptr->itemObjectName(item), 1);
        d_ptr->mCustomizeDatasCache.append(d);
        int r = item->row();
        item  = d_ptr->mRibbonModel->takeItem(item->row());
        d_ptr->mRibbonModel->removeRow(r);
        d_ptr->mRibbonModel->insertRow(r + 1, item);
    } else if (1 == level) {
        QStandardItem* paritem  = item->parent();
        ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeChangePanelOrderCustomizeData(
            d_ptr->itemObjectName(paritem), d_ptr->itemObjectName(item), 1);
        d_ptr->mCustomizeDatasCache.append(d);
        int r = item->row();
        item  = paritem->takeChild(r);
        paritem->removeRow(r);
        paritem->insertRow(r + 1, item);
    } else if (2 == level) {
        QStandardItem* panelItem    = item->parent();
        QStandardItem* categoryItem = panelItem->parent();
        QAction* act                = itemToAction(item);
        if (!act) {
            return;
        }
        QString key             = d_ptr->mActionMgr->key(act);
        ZKRibbonCustomizeData d = ZKRibbonCustomizeData::makeChangeActionOrderCustomizeData(
            d_ptr->itemObjectName(categoryItem), d_ptr->itemObjectName(panelItem), key, d_ptr->mActionMgr, -1);
        d_ptr->mCustomizeDatasCache.append(d);
        int r = item->row();
        item  = panelItem->takeChild(r);
        panelItem->removeRow(r);
        panelItem->insertRow(r + 1, item);
    }

    // 保持焦点，方便连续操作
    setSelectItem(item);
    onTreeViewResultClicked(item->index());
}

void ZKRibbonCustomizeWidget::onItemChanged(QStandardItem* item)
{
    if (item == nullptr) {
        return;
    }
    int level = itemLevel(item);

    if (0 == level) {
        if (item->isCheckable()) {
            QString objname = d_ptr->itemObjectName(item);
            ZKRibbonCustomizeData d =
                ZKRibbonCustomizeData::makeVisibleCategoryCustomizeData(objname, item->checkState() == Qt::Checked);
            d_ptr->mCustomizeDatasCache.append(d);
        }
    }
}

void ZKRibbonCustomizeWidget::onLineEditSearchActionTextEdited(const QString& text)
{
    d_ptr->mAcionModel->search(text);
}

void ZKRibbonCustomizeWidget::onPushButtonResetClicked()
{
    int btn = QMessageBox::warning(this,
                                   tr("Warning"),
                                   tr("Are you sure reset all customize setting?"),
                                   QMessageBox::Yes | QMessageBox::No,
                                   QMessageBox::No);

    if (btn == QMessageBox::Yes) {
        clear();
    }
}
