#include "ZKRibbonCustomizeDialog.h"
#include <QApplication>
#include <QPushButton>
#include <QVBoxLayout>
#include <QSpacerItem>

/**
 * \if ENGLISH
 * @brief UI class for ZKRibbonCustomizeDialog
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonCustomizeDialogUi 类
 * \endif
 */
class ZKRibbonCustomizeDialogUi
{
public:
    ZKRibbonCustomizeWidget* customWidget;
    QVBoxLayout* verticalLayoutMain;
    QHBoxLayout* horizontalLayoutButtonGroup;
    QPushButton* pushButtonCancel;
    QPushButton* pushButtonOk;
    QSpacerItem* spacerItemleft;
    void setupUi(ZKRibbonMainWindow* ribbonWindow, QWidget* customizeDialog)
    {
        if (customizeDialog->objectName().isEmpty()) {
            customizeDialog->setObjectName(QStringLiteral("ZKRibbonCustomizeDialog"));
        }
        customizeDialog->resize(800, 600);
        verticalLayoutMain = new QVBoxLayout(customizeDialog);
        verticalLayoutMain->setObjectName(QStringLiteral("verticalLayoutMain"));

        customWidget = new ZKRibbonCustomizeWidget(ribbonWindow, customizeDialog);
        customWidget->setObjectName(QStringLiteral("customWidget"));
        verticalLayoutMain->addWidget(customWidget);

        horizontalLayoutButtonGroup = new QHBoxLayout();
        horizontalLayoutButtonGroup->setObjectName(QStringLiteral("horizontalLayoutButtonGroup"));

        spacerItemleft = new QSpacerItem(40, 20, QSizePolicy::Expanding, QSizePolicy::Minimum);
        horizontalLayoutButtonGroup->addItem(spacerItemleft);

        pushButtonCancel = new QPushButton(customizeDialog);
        pushButtonCancel->setObjectName(QStringLiteral("pushButtonCancel"));
        horizontalLayoutButtonGroup->addWidget(pushButtonCancel);

        pushButtonOk = new QPushButton(customizeDialog);
        pushButtonOk->setObjectName(QStringLiteral("pushButtonCancel"));
        horizontalLayoutButtonGroup->addWidget(pushButtonOk);
        verticalLayoutMain->addItem(horizontalLayoutButtonGroup);
        retranslateUi(customizeDialog);
    }

    void retranslateUi(QWidget* customizeDialog)
    {
        customizeDialog->setWindowTitle(QApplication::translate("ZKRibbonCustomizeDialog", "Customize Dialog", Q_NULLPTR));
        pushButtonCancel->setText(QApplication::translate("ZKRibbonCustomizeDialog", "Cancel", Q_NULLPTR));
        pushButtonOk->setText(QApplication::translate("ZKRibbonCustomizeDialog", "OK", Q_NULLPTR));
    }
};

////////////////////////////////////////////////////////////////////

ZKRibbonCustomizeDialog::ZKRibbonCustomizeDialog(ZKRibbonMainWindow* ribbonWindow, QWidget* p, Qt::WindowFlags f)
    : QDialog(p, f), ui(new ZKRibbonCustomizeDialogUi)
{
    ui->setupUi(ribbonWindow, this);
    initConnection();
}

/**
 * \if ENGLISH
 * @brief Set the action manager
 * @details Equivalent to @ref ZKRibbonCustomizeWidget::setupActionsManager
 * @param mgr ZKRibbonActionsManager pointer
 * \endif
 *
 * \if CHINESE
 * @brief 设置action管理器
 * @details 等同@ref ZKRibbonCustomizeWidget::setupActionsManager
 * @param mgr ZKRibbonActionsManager 指针
 * \endif
 */
ZKRibbonCustomizeDialog::~ZKRibbonCustomizeDialog()
{
}
void ZKRibbonCustomizeDialog::setupActionsManager(ZKRibbonActionsManager* mgr)
{
    ui->customWidget->setupActionsManager(mgr);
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
bool ZKRibbonCustomizeDialog::isApplied() const
{
    return ui->customWidget->isApplied();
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
bool ZKRibbonCustomizeDialog::isCached() const
{
    return ui->customWidget->isCached();
}

void ZKRibbonCustomizeDialog::initConnection()
{
    connect(ui->pushButtonOk, &QPushButton::clicked, this, &QDialog::accept);
    connect(ui->pushButtonCancel, &QPushButton::clicked, this, &QDialog::reject);
}

/**
 * \if ENGLISH
 * @brief Equivalent to ZKRibbonCustomizeWidget::applys
 * @return true if apply succeeded
 * \endif
 *
 * \if CHINESE
 * @brief 等同ZKRibbonCustomizeWidget::applys
 * @return 应用是否成功
 * \endif
 */
bool ZKRibbonCustomizeDialog::applys()
{
    return ui->customWidget->applys();
}

/**
 * \if ENGLISH
 * @brief Clear all actions
 * \endif
 *
 * \if CHINESE
 * @brief 清除所有动作
 * \endif
 */
void ZKRibbonCustomizeDialog::clear()
{
    ui->customWidget->clear();
}

/**
 * \if ENGLISH
 * @brief Convert to XML
 * @param xml XML stream writer
 * @return true if conversion succeeded
 * \endif
 *
 * \if CHINESE
 * @brief 转换为xml
 * @param xml XML 流写入器
 * @return 转换是否成功
 * \endif
 */
bool ZKRibbonCustomizeDialog::toXml(QXmlStreamWriter* xml) const
{
    return (ui->customWidget->toXml(xml));
}

/**
 * \if ENGLISH
 * @brief Equivalent to ZKRibbonCustomizeWidget::toXml
 * @param xmlpath XML file path
 * @return true if conversion succeeded
 * \endif
 *
 * \if CHINESE
 * @brief 等同ZKRibbonCustomizeWidget::toXml
 * @param xmlpath XML 文件路径
 * @return 转换是否成功
 * \endif
 */
bool ZKRibbonCustomizeDialog::toXml(const QString& xmlpath) const
{
    return (ui->customWidget->toXml(xmlpath));
}

/**
 * \if ENGLISH
 * @brief Equivalent to ZKRibbonCustomizeWidget::fromXml
 * @param xml XML stream reader
 * \endif
 *
 * \if CHINESE
 * @brief 等同ZKRibbonCustomizeWidget::fromXml
 * @param xml XML 流读取器
 * \endif
 */
void ZKRibbonCustomizeDialog::fromXml(QXmlStreamReader* xml)
{
    ui->customWidget->fromXml(xml);
}

/**
 * \if ENGLISH
 * @brief Equivalent to ZKRibbonCustomizeWidget::fromXml
 * @param xmlpath XML file path
 * \endif
 *
 * \if CHINESE
 * @brief 等同ZKRibbonCustomizeWidget::fromXml
 * @param xmlpath XML 文件路径
 * \endif
 */
void ZKRibbonCustomizeDialog::fromXml(const QString& xmlpath)
{
    ui->customWidget->fromXml(xmlpath);
}

/**
 * \if ENGLISH
 * @brief Return the ZKRibbonCustomizeWidget pointer
 * @details Through ZKRibbonCustomizeWidget, you can operate more content
 * @return ZKRibbonCustomizeWidget pointer
 * \endif
 *
 * \if CHINESE
 * @brief 返回ZKRibbonCustomizeWidget窗口指针
 * @details 通过ZKRibbonCustomizeWidget窗口可以操作更多的内容
 * @return ZKRibbonCustomizeWidget指针
 * \endif
 */
ZKRibbonCustomizeWidget* ZKRibbonCustomizeDialog::customizeWidget() const
{
    return (ui->customWidget);
}
