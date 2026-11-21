#include "ZKRibbonCustomizeData.h"
#include "ZKRibbonBar.h"
#include <QDebug>
#include <QObject>
////////////////////////////////////////////////////////////////////////////////////////////////////////
/// ZKRibbonCustomizeData
////////////////////////////////////////////////////////////////////////////////////////////////////////

ZKRibbonCustomizeData::ZKRibbonCustomizeData()
    : indexValue(-1)
    , actionRowProportionValue(ZKRibbonPanelItem::Large)
    , mType(UnknowActionType)
    , mActionsManagerPointer(nullptr)
{
}

ZKRibbonCustomizeData::ZKRibbonCustomizeData(ActionType type, ZKRibbonActionsManager* mgr)
    : indexValue(-1), actionRowProportionValue(ZKRibbonPanelItem::Large), mType(type), mActionsManagerPointer(mgr)
{
}

/**
 * \if ENGLISH
 * @brief Get the action type of the CustomizeData
 * @return Action type
 * \endif
 *
 * \if CHINESE
 * @brief 获取CustomizeData的action type
 * @return 操作类型
 * \endif
 */
ZKRibbonCustomizeData::ActionType ZKRibbonCustomizeData::actionType() const
{
    return (mType);
}

/**
 * \if ENGLISH
 * @brief Set the action type of the CustomizeData
 * @param a Action type to set
 * \endif
 *
 * \if CHINESE
 * @brief 设置CustomizeData的action type
 * @param a 要设置的操作类型
 * \endif
 */
void ZKRibbonCustomizeData::setActionType(ZKRibbonCustomizeData::ActionType a)
{
    mType = a;
}

/**
 * \if ENGLISH
 * @brief Check if this is a valid CustomizeData
 * @details Actual logic: actionType() != UnknowActionType
 * @return true if the CustomizeData is valid
 * \endif
 *
 * \if CHINESE
 * @brief 判断是否是一个正常的CustomizeData
 * @details 实际逻辑actionType() != UnknowActionType
 * @return 有用的CustomizeData返回true
 * \endif
 */
bool ZKRibbonCustomizeData::isValid() const
{
    return (actionType() != UnknowActionType);
}

/**
 * \if ENGLISH
 * @brief Apply ZKRibbonCustomizeData to ZKRibbonBar
 * @param m ZKRibbonBar to apply to
 * @return If application fails, returns false; if actionType==UnknowActionType, directly returns false
 * \endif
 *
 * \if CHINESE
 * @brief 应用ZKRibbonCustomizeData到ZKRibbonBar
 * @param m 要应用到的 ZKRibbonBar
 * @return 如果应用失败，返回false,如果actionType==UnknowActionType直接返回false
 * \endif
 */
bool ZKRibbonCustomizeData::apply(ZKRibbonBar* bar) const
{
    if (nullptr == bar) {
        return (false);
    }
    switch (actionType()) {
    case UnknowActionType:
        return (false);

    case AddCategoryActionType: {
        // 添加标签
        ZKRibbonCategory* c = bar->insertCategoryPage(keyValue, indexValue);
        if (nullptr == c) {
            return (false);
        }
        c->setObjectName(categoryObjNameValue);
        ZKRibbonCustomizeData::setCanCustomize(c);
        return (true);
    }

    case AddPanelActionType: {
        // 添加panel
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        ZKRibbonPanel* p = c->insertPanel(keyValue, indexValue);
        p->setObjectName(panelObjNameValue);
        ZKRibbonCustomizeData::setCanCustomize(p);
        return (true);
    }

    case AddActionActionType: {
        if (nullptr == mActionsManagerPointer) {
            return (false);
        }
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        ZKRibbonPanel* panel = c->panelByObjectName(panelObjNameValue);
        if (nullptr == panel) {
            return (false);
        }
        QAction* act = mActionsManagerPointer->action(keyValue);
        if (nullptr == act) {
            return (false);
        }
        ZKRibbonCustomizeData::setCanCustomize(act);
        panel->addAction(act, actionRowProportionValue);
        return (true);
    }

    case RemoveCategoryActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        bar->removeCategory(c);
        return (true);
    }

    case RemovePanelActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        ZKRibbonPanel* panel = c->panelByObjectName(panelObjNameValue);
        if (nullptr == panel) {
            return (false);
        }
        c->removePanel(panel);
        return (true);
    }

    case RemoveActionActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        ZKRibbonPanel* panel = c->panelByObjectName(panelObjNameValue);
        if (nullptr == panel) {
            return (false);
        }
        QAction* act = mActionsManagerPointer->action(keyValue);
        if (nullptr == act) {
            return (false);
        }
        panel->removeAction(act);
        return (true);
    }

    case ChangeCategoryOrderActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        int currentindex = bar->categoryIndex(c);
        if (-1 == currentindex) {
            return (false);
        }
        int toindex = currentindex + indexValue;
        bar->moveCategory(currentindex, toindex);
        return (true);
    }

    case ChangePanelOrderActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        ZKRibbonPanel* panel = c->panelByObjectName(panelObjNameValue);
        if (nullptr == panel) {
            return (false);
        }
        int panelIndex = c->panelIndex(panel);
        if (-1 == panelIndex) {
            return (false);
        }
        c->movePanel(panelIndex, panelIndex + indexValue);
        return (true);
    }

    case ChangeActionOrderActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        ZKRibbonPanel* panel = c->panelByObjectName(panelObjNameValue);
        if (nullptr == panel) {
            return (false);
        }
        QAction* act = mActionsManagerPointer->action(keyValue);
        if (nullptr == act) {
            return (false);
        }
        int actindex = panel->actionIndex(act);
        if (actindex <= -1) {
            return (false);
        }
        panel->moveAction(actindex, actindex + indexValue);
        return (true);
    }

    case RenameCategoryActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        c->setCategoryName(keyValue);
        return (true);
    }

    case RenamePanelActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        ZKRibbonPanel* panel = c->panelByObjectName(panelObjNameValue);
        if (nullptr == panel) {
            return (false);
        }
        panel->setPanelName(keyValue);
        return (true);
    }

    case VisibleCategoryActionType: {
        ZKRibbonCategory* c = bar->categoryByObjectName(categoryObjNameValue);
        if (nullptr == c) {
            return (false);
        }
        if (1 == indexValue) {
            bar->showCategory(c);
        } else {
            bar->hideCategory(c);
        }
        return (true);
    }

    default:
        break;
    }
    return (false);
}

/**
 * \if ENGLISH
 * @brief Get the action manager pointer
 * @return ZKRibbonActionsManager pointer
 * \endif
 *
 * \if CHINESE
 * @brief 获取actionmanager指针
 * @return ZKRibbonActionsManager 指针
 * \endif
 */
ZKRibbonActionsManager* ZKRibbonCustomizeData::actionManager()
{
    return (mActionsManagerPointer);
}

/**
 * \if ENGLISH
 * @brief Set the ActionsManager
 * @param mgr ZKRibbonActionsManager pointer to set
 * \endif
 *
 * \if CHINESE
 * @brief 设置ActionsManager
 * @param mgr 要设置的 ZKRibbonActionsManager 指针
 * \endif
 */
void ZKRibbonCustomizeData::setActionsManager(ZKRibbonActionsManager* mgr)
{
    mActionsManagerPointer = mgr;
}

/**
 * \if ENGLISH
 * @brief Create an AddCategoryActionType ZKRibbonCustomizeData
 * @param title Category title
 * @param index Position to insert the category
 * @param objName Object name of the category
 * @return ZKRibbonCustomizeData with AddCategoryActionType
 * \endif
 *
 * \if CHINESE
 * @brief 创建一个AddCategoryActionType的ZKRibbonCustomizeData
 * @param title category 的标题
 * @param index category要插入的位置
 * @param objName category的object name
 * @return 返回AddCategoryActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeAddCategoryCustomizeData(const QString& title, int index, const QString& objName)
{
    ZKRibbonCustomizeData d(AddCategoryActionType);

    d.indexValue           = index;
    d.keyValue             = title;
    d.categoryObjNameValue = objName;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create an AddPanelActionType ZKRibbonCustomizeData
 * @param title Panel title
 * @param index Panel index
 * @param categoryobjName Object name of the panel's category
 * @param objName Object name of the panel
 * @return ZKRibbonCustomizeData with AddPanelActionType
 * \endif
 *
 * \if CHINESE
 * @brief 创建一个AddPanelActionType的ZKRibbonCustomizeData
 * @param title panel的标题
 * @param index panel的index
 * @param categoryobjName panel的category的objectname
 * @param objName panel的objname
 * @return 返回AddPanelActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeAddPanelCustomizeData(const QString& title,
                                                                       int index,
                                                                       const QString& categoryobjName,
                                                                       const QString& objName)
{
    ZKRibbonCustomizeData d(AddPanelActionType);

    d.indexValue           = index;
    d.keyValue             = title;
    d.panelObjNameValue    = objName;
    d.categoryObjNameValue = categoryobjName;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Add action
 * @param key Action index key
 * @param mgr Action manager
 * @param rp Define the action's row proportion
 * @param categoryObjName Object name of the category to add action to
 * @param panelObjName Object name of the panel under the category to add action to
 * @return ZKRibbonCustomizeData with AddActionActionType
 * \endif
 *
 * \if CHINESE
 * @brief 添加action
 * @param key action的索引
 * @param mgr action管理器
 * @param rp 定义action的占位情况
 * @param categoryObjName action添加到的category的objname
 * @param panelObjName action添加到的category下的panel的objname
 * @return 返回AddActionActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeAddActionCustomizeData(const QString& key,
                                                                        ZKRibbonActionsManager* mgr,
                                                                        ZKRibbonPanelItem::RowProportion rp,
                                                                        const QString& categoryObjName,
                                                                        const QString& panelObjName)
{
    ZKRibbonCustomizeData d(AddActionActionType, mgr);

    d.keyValue                 = key;
    d.categoryObjNameValue     = categoryObjName;
    d.panelObjNameValue        = panelObjName;
    d.actionRowProportionValue = rp;

    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a RenameCategoryActionType ZKRibbonCustomizeData
 * @param newname New name for the category
 * @param categoryobjName Object name of the category
 * @return ZKRibbonCustomizeData with RenameCategoryActionType
 * \endif
 *
 * \if CHINESE
 * @brief 创建一个RenameCategoryActionType的ZKRibbonCustomizeData
 * @param newname 新名字
 * @param categoryobjName category的object name
 * @return 返回RenameCategoryActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeRenameCategoryCustomizeData(const QString& newname,
                                                                             const QString& categoryobjName)
{
    ZKRibbonCustomizeData d(RenameCategoryActionType);

    if (categoryobjName.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize rename category,"
                                "but get an empty category object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.keyValue             = newname;
    d.categoryObjNameValue = categoryobjName;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a RenamePanelActionType ZKRibbonCustomizeData
 * @param newname New name for the panel
 * @param categoryobjName Object name of the category the panel belongs to
 * @param panelObjName Object name of the panel
 * @return ZKRibbonCustomizeData with RenamePanelActionType
 * \endif
 *
 * \if CHINESE
 * @brief 创建一个RenamePanelActionType的ZKRibbonCustomizeData
 * @param newname panel的名字
 * @param categoryobjName panel对应的category的object name
 * @param panelObjName panel的object name
 * @return 返回RenamePanelActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeRenamePanelCustomizeData(const QString& newname,
                                                                          const QString& categoryobjName,
                                                                          const QString& panelObjName)
{
    ZKRibbonCustomizeData d(RenamePanelActionType);

    if (panelObjName.isEmpty() || categoryobjName.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize rename panel,"
                                "but get an empty category/panel object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.keyValue             = newname;
    d.panelObjNameValue    = panelObjName;
    d.categoryObjNameValue = categoryobjName;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a ChangeCategoryOrderActionType ZKRibbonCustomizeData
 * @param categoryobjName Object name of the category to move
 * @param moveindex Move position, -1 means move up (left) one position, 1 means move down (right) one position
 * @return ZKRibbonCustomizeData with ChangeCategoryOrderActionType
 * \endif
 *
 * \if CHINESE
 * @brief 对应ChangeCategoryOrderActionType
 * @param categoryobjName 需要移动的categoryobjName
 * @param moveindex 移动位置，-1代表向上（向左）移动一个位置，1带表向下（向右）移动一个位置
 * @return 返回ChangeCategoryOrderActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeChangeCategoryOrderCustomizeData(const QString& categoryobjName,
                                                                                  int moveindex)
{
    ZKRibbonCustomizeData d(ChangeCategoryOrderActionType);

    if (categoryobjName.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize change category order,"
                                "but get an empty category object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.categoryObjNameValue = categoryobjName;
    d.indexValue           = moveindex;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a ChangePanelOrderActionType ZKRibbonCustomizeData
 * @param categoryobjName Object name of the category the panel belongs to
 * @param panelObjName Object name of the panel to move
 * @param moveindex Move position, -1 means move up (left) one position, 1 means move down (right) one position
 * @return ZKRibbonCustomizeData with ChangePanelOrderActionType
 * \endif
 *
 * \if CHINESE
 * @brief 对应ChangePanelOrderActionType
 * @param categoryobjName 需要移动的panel对应的categoryobjName
 * @param panelObjName 需要移动的panelObjName
 * @param moveindex 移动位置，-1代表向上（向左）移动一个位置，1带表向下（向右）移动一个位置
 * @return 返回ChangePanelOrderActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeChangePanelOrderCustomizeData(const QString& categoryobjName,
                                                                               const QString& panelObjName,
                                                                               int moveindex)
{
    ZKRibbonCustomizeData d(ChangePanelOrderActionType);

    if (categoryobjName.isEmpty() || panelObjName.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize change panel order,"
                                "but get an empty category/panel object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.categoryObjNameValue = categoryobjName;
    d.panelObjNameValue    = panelObjName;
    d.indexValue           = moveindex;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a ChangeActionOrderActionType ZKRibbonCustomizeData
 * @param categoryobjName Object name of the category the panel belongs to
 * @param panelObjName Object name of the panel the action belongs to
 * @param key Key name managed by ZKRibbonActionsManager
 * @param mgr ZKRibbonActionsManager pointer
 * @param moveindex Move position, -1 means move up (left) one position, 1 means move down (right) one position
 * @return ZKRibbonCustomizeData with ChangeActionOrderActionType
 * \endif
 *
 * \if CHINESE
 * @brief 对应ChangeActionOrderActionType
 * @param categoryobjName 需要移动的panel对应的categoryobjName
 * @param panelObjName 需要移动的panelObjName
 * @param key ZKRibbonActionsManager管理的key名
 * @param mgr ZKRibbonActionsManager指针
 * @param moveindex 移动位置，-1代表向上（向左）移动一个位置，1带表向下（向右）移动一个位置
 * @return 返回ChangeActionOrderActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeChangeActionOrderCustomizeData(const QString& categoryobjName,
                                                                                const QString& panelObjName,
                                                                                const QString& key,
                                                                                ZKRibbonActionsManager* mgr,
                                                                                int moveindex)
{
    ZKRibbonCustomizeData d(ChangeActionOrderActionType, mgr);

    if (categoryobjName.isEmpty() || panelObjName.isEmpty() || key.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize change action order,"
                                "but get an empty category/panel/action object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.categoryObjNameValue = categoryobjName;
    d.panelObjNameValue    = panelObjName;
    d.keyValue             = key;
    d.indexValue           = moveindex;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a RemoveCategoryActionType ZKRibbonCustomizeData
 * @param categoryobjName Object name of the category to remove
 * @return ZKRibbonCustomizeData with RemoveCategoryActionType
 * \endif
 *
 * \if CHINESE
 * @brief 对应RemoveCategoryActionType
 * @param categoryobjName 需要移除的objname
 * @return 返回RemoveCategoryActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeRemoveCategoryCustomizeData(const QString& categoryobjName)
{
    ZKRibbonCustomizeData d(RemoveCategoryActionType);

    if (categoryobjName.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize remove category,"
                                "but get an empty category object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.categoryObjNameValue = categoryobjName;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a RemovePanelActionType ZKRibbonCustomizeData
 * @param categoryobjName Object name of the category the panel belongs to
 * @param panelObjName Object name of the panel to remove
 * @return ZKRibbonCustomizeData with RemovePanelActionType
 * \endif
 *
 * \if CHINESE
 * @brief 对应RemovePanelActionType
 * @param categoryobjName panel对应的category的obj name
 * @param panelObjName panel对应的 obj name
 * @return 返回RemovePanelActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeRemovePanelCustomizeData(const QString& categoryobjName,
                                                                          const QString& panelObjName)
{
    ZKRibbonCustomizeData d(RemovePanelActionType);

    if (categoryobjName.isEmpty() || panelObjName.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize remove panel,"
                                "but get an empty category/panel object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.categoryObjNameValue = categoryobjName;
    d.panelObjNameValue    = panelObjName;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a RemoveActionActionType ZKRibbonCustomizeData
 * @param categoryobjName Object name of the category the panel belongs to
 * @param panelObjName Object name of the panel the action belongs to
 * @param key Key name managed by ZKRibbonActionsManager
 * @param mgr ZKRibbonActionsManager pointer
 * @return ZKRibbonCustomizeData with RemoveActionActionType
 * \endif
 *
 * \if CHINESE
 * @brief 对应RemoveActionActionType
 * @param categoryobjName panel对应的category的obj name
 * @param panelObjName panel对应的 obj name
 * @param key ZKRibbonActionsManager管理的key名
 * @param mgr ZKRibbonActionsManager指针
 * @return 返回RemoveActionActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeRemoveActionCustomizeData(const QString& categoryobjName,
                                                                           const QString& panelObjName,
                                                                           const QString& key,
                                                                           ZKRibbonActionsManager* mgr)
{
    ZKRibbonCustomizeData d(RemoveActionActionType, mgr);

    if (categoryobjName.isEmpty() || panelObjName.isEmpty() || key.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize remove action,"
                                "but get an empty category/panel/action object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.categoryObjNameValue = categoryobjName;
    d.panelObjNameValue    = panelObjName;
    d.keyValue             = key;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Create a VisibleCategoryActionType ZKRibbonCustomizeData
 * @param categoryobjName Object name of the category
 * @param isShow Whether to show the category
 * @return ZKRibbonCustomizeData with VisibleCategoryActionType
 * \endif
 *
 * \if CHINESE
 * @brief 创建一个VisibleCategoryActionType的ZKRibbonCustomizeData
 * @param categoryobjName category的object name
 * @param isShow 是否显示
 * @return 返回VisibleCategoryActionType的ZKRibbonCustomizeData
 * \endif
 */
ZKRibbonCustomizeData ZKRibbonCustomizeData::makeVisibleCategoryCustomizeData(const QString& categoryobjName, bool isShow)
{
    ZKRibbonCustomizeData d(VisibleCategoryActionType);

    if (categoryobjName.isEmpty()) {
        qDebug() << QObject::tr("ZKRibbon Warning !!! customize visible category,"
                                "but get an empty category object name,"
                                "if you want to customize ZKRibbon,"
                                "please make sure every element has been set object name.");
    }
    d.categoryObjNameValue = categoryobjName;
    d.indexValue           = isShow ? 1 : 0;
    return (d);
}

/**
 * \if ENGLISH
 * @brief Check the external property whether customization is allowed
 * @param obj Object to check
 * @return true if customization is allowed
 * \endif
 *
 * \if CHINESE
 * @brief 判断外置属性，是否允许自定义
 * @param obj 要检查的对象
 * @return 如果允许自定义返回true
 * \endif
 */
bool ZKRibbonCustomizeData::isCanCustomize(QObject* obj)
{
    QVariant v = obj->property(ZK_RIBBON_BAR_PROP_CAN_CUSTOMIZE);

    if (v.isValid()) {
        return (v.toBool());
    }
    return (false);
}

/**
 * \if ENGLISH
 * @brief Set the external property to allow customization
 * @param obj Object to set
 * @param canbe Whether to allow customization
 * \endif
 *
 * \if CHINESE
 * @brief 设置外置属性允许自定义
 * @param obj 要设置的对象
 * @param canbe 是否允许自定义
 * \endif
 */
void ZKRibbonCustomizeData::setCanCustomize(QObject* obj, bool canbe)
{
    obj->setProperty(ZK_RIBBON_BAR_PROP_CAN_CUSTOMIZE, canbe);
}

QList< ZKRibbonCustomizeData > remove_indexs(const QList< ZKRibbonCustomizeData >& csd, const QList< int >& willremoveIndex);

QList< ZKRibbonCustomizeData > remove_indexs(const QList< ZKRibbonCustomizeData >& csd, const QList< int >& willremoveIndex)
{
    QList< ZKRibbonCustomizeData > res;

    for (int i = 0; i < csd.size(); ++i) {
        if (!willremoveIndex.contains(i)) {
            res << csd[ i ];
        }
    }
    return (res);
}

/**
 * @brief 对QList<ZKRibbonCustomizeData>进行简化操作
 *
 * 此函数会执行如下操作：
 * 1、针对同一个category/panel连续出现的添加和删除操作进行移除（前一步添加，后一步删除）
 *
 * 2、针对VisibleCategoryActionType，对于连续出现的操作只保留最后一步
 *
 * 3、针对RenameCategoryActionType和RenamePanelActionType操作，只保留最后一个
 *
 * 4、针对连续的ChangeCategoryOrderActionType，ChangePanelOrderActionType，ChangeActionOrderActionType进行合并为一个动作，
 * 如果合并后原地不动，则删除
 *
 * @param csd
 * @return 返回简化的QList<ZKRibbonCustomizeData>
 */
QList< ZKRibbonCustomizeData > ZKRibbonCustomizeData::simplify(const QList< ZKRibbonCustomizeData >& csd)
{
    int size = csd.size();

    if (size <= 1) {
        return (csd);
    }
    QList< ZKRibbonCustomizeData > res;
    QList< int > willremoveIndex;  // 记录要删除的index

    //! 首先针对连续出现的添加和删除操作进行优化
    for (int i = 1; i < size; ++i) {
        if ((csd[ i - 1 ].actionType() == AddCategoryActionType) && (csd[ i ].actionType() == RemoveCategoryActionType)) {
            if (csd[ i - 1 ].categoryObjNameValue == csd[ i ].categoryObjNameValue) {
                willremoveIndex << i - 1 << i;
            }
        } else if ((csd[ i - 1 ].actionType() == AddPanelActionType) && (csd[ i ].actionType() == RemovePanelActionType)) {
            if ((csd[ i - 1 ].panelObjNameValue == csd[ i ].panelObjNameValue)
                && (csd[ i - 1 ].categoryObjNameValue == csd[ i ].categoryObjNameValue)) {
                willremoveIndex << i - 1 << i;
            }
        } else if ((csd[ i - 1 ].actionType() == AddActionActionType) && (csd[ i ].actionType() == RemoveActionActionType)) {
            if ((csd[ i - 1 ].keyValue == csd[ i ].keyValue) && (csd[ i - 1 ].panelObjNameValue == csd[ i ].panelObjNameValue)
                && (csd[ i - 1 ].categoryObjNameValue == csd[ i ].categoryObjNameValue)) {
                willremoveIndex << i - 1 << i;
            }
        }
    }
    res = remove_indexs(csd, willremoveIndex);
    willremoveIndex.clear();

    //! 筛选VisibleCategoryActionType，对于连续出现的操作只保留最后一步
    size = res.size();
    for (int i = 1; i < size; ++i) {
        if ((res[ i - 1 ].actionType() == VisibleCategoryActionType)
            && (res[ i ].actionType() == VisibleCategoryActionType)) {
            if (res[ i - 1 ].categoryObjNameValue == res[ i ].categoryObjNameValue) {
                // 要保证操作的是同一个内容
                willremoveIndex << i - 1;  // 删除前一个只保留最后一个
            }
        }
    }
    res = remove_indexs(res, willremoveIndex);
    willremoveIndex.clear();

    //! 针对RenameCategoryActionType和RenamePanelActionType操作，只需保留最后一个
    size = res.size();
    for (int i = 0; i < size; ++i) {
        if (res[ i ].actionType() == RenameCategoryActionType) {
            // 向后查询，如果查询到有同一个Category改名，把这个索引加入删除队列
            for (int j = i + 1; j < size; ++j) {
                if ((res[ j ].actionType() == RenameCategoryActionType)
                    && (res[ i ].categoryObjNameValue == res[ j ].categoryObjNameValue)) {
                    willremoveIndex << i;
                }
            }
        } else if (res[ i ].actionType() == RenamePanelActionType) {
            // 向后查询，如果查询到有同一个panel改名，把这个索引加入删除队列
            for (int j = i + 1; j < size; ++j) {
                if ((res[ j ].actionType() == RenamePanelActionType)
                    && (res[ i ].panelObjNameValue == res[ j ].panelObjNameValue)
                    && (res[ i ].categoryObjNameValue == res[ j ].categoryObjNameValue)) {
                    willremoveIndex << i;
                }
            }
        }
    }
    res = remove_indexs(res, willremoveIndex);
    willremoveIndex.clear();

    //! 针对连续的ChangeCategoryOrderActionType，ChangePanelOrderActionType，ChangeActionOrderActionType进行合并
    size = res.size();
    for (int i = 1; i < size; ++i) {
        if ((res[ i - 1 ].actionType() == ChangeCategoryOrderActionType)
            && (res[ i ].actionType() == ChangeCategoryOrderActionType)
            && (res[ i - 1 ].categoryObjNameValue == res[ i ].categoryObjNameValue)) {
            // 说明连续两个顺序调整，把前一个indexvalue和后一个indexvalue相加，前一个删除
            res[ i ].indexValue += res[ i - 1 ].indexValue;
            willremoveIndex << i - 1;
        } else if ((res[ i - 1 ].actionType() == ChangePanelOrderActionType)
                   && (res[ i ].actionType() == ChangePanelOrderActionType)
                   && (res[ i - 1 ].panelObjNameValue == res[ i ].panelObjNameValue)
                   && (res[ i - 1 ].categoryObjNameValue == res[ i ].categoryObjNameValue)) {
            // 说明连续两个顺序调整，把前一个indexvalue和后一个indexvalue相加，前一个删除
            res[ i ].indexValue += res[ i - 1 ].indexValue;
            willremoveIndex << i - 1;
        } else if ((res[ i - 1 ].actionType() == ChangeActionOrderActionType)
                   && (res[ i ].actionType() == ChangeActionOrderActionType) && (res[ i - 1 ].keyValue == res[ i ].keyValue)
                   && (res[ i - 1 ].panelObjNameValue == res[ i ].panelObjNameValue)
                   && (res[ i - 1 ].categoryObjNameValue == res[ i ].categoryObjNameValue)) {
            // 说明连续两个顺序调整，把前一个indexvalue和后一个indexvalue相加，前一个删除
            res[ i ].indexValue += res[ i - 1 ].indexValue;
            willremoveIndex << i - 1;
        }
    }
    res = remove_indexs(res, willremoveIndex);
    willremoveIndex.clear();

    //! 上一步操作可能会产生indexvalue为0的情况，此操作把indexvalue为0的删除
    size = res.size();
    for (int i = 0; i < size; ++i) {
        if ((res[ i ].actionType() == ChangeCategoryOrderActionType) || (res[ i ].actionType() == ChangePanelOrderActionType)
            || (res[ i ].actionType() == ChangeActionOrderActionType)) {
            if (0 == res[ i ].indexValue) {
                willremoveIndex << i;
            }
        }
    }
    res = remove_indexs(res, willremoveIndex);
    willremoveIndex.clear();
    return (res);
}
