#ifndef ZKRIBBONCUSTOMIZEDIALOG_H
#define ZKRIBBONCUSTOMIZEDIALOG_H
#include "ZKRibbonGlobal.h"
#include <QDialog>
#include "ZKRibbonCustomizeWidget.h"
class ZKRibbonActionsManager;
class ZKRibbonCustomizeDialogUi;
class QXmlStreamWriter;


/**
 * \if ENGLISH
 * @brief Dialog wrapper for ZKRibbonCustomizeWidget
 * @details This function depends on @ref ZKRibbonActionsManager. ZKRibbonActionsManager is recommended to be a member variable of mainwindow.
 *          ZKRibbonActionsManager can quickly bind all QActions, see ZKRibbonActionsManager documentation for details.
 * @note ZKRibbon customization is step-based. If @ref sa_apply_customize_from_xml_file or similar functions are called before the window is generated,
 *       you need to call @ref ZKRibbonCustomizeDialog::fromXml before the dialog is generated to synchronize the configuration file,
 *       so that the modified configuration file is consistent.
 * \endif
 *
 * \if CHINESE
 * @brief ZKRibbonCustomizeWidget的对话框封装
 * @details 此功能依赖于@ref ZKRibbonActionsManager ，ZKRibbonActionsManager建议作为mianwindow的成员变量，
 *          ZKRibbonActionsManager可以快速绑定所有QAction，详细见ZKRibbonActionsManager的说明
 * @note ZKRibbon的自定义是基于步骤的，如果在窗口生成前调用了@ref sa_apply_customize_from_xml_file 类似函数
 *       那么在对话框生成前为了保证同步需要调用@ref ZKRibbonCustomizeDialog::fromXml 同步配置文件，这样再次修改后的配置文件就一致
 * \endif
 */
class ZKRIBBON_EXPORT ZKRibbonCustomizeDialog : public QDialog
{
    Q_OBJECT
public:
    /// Constructor for ZKRibbonCustomizeDialog
    explicit ZKRibbonCustomizeDialog(ZKRibbonMainWindow *ribbonWindow, QWidget *p = nullptr, Qt::WindowFlags f = Qt::WindowFlags());
    /// Destructor for ZKRibbonCustomizeDialog
    ~ZKRibbonCustomizeDialog();
    /// Set the action manager
    void setupActionsManager(ZKRibbonActionsManager *mgr);

	/// Check if there is content to store, corresponding to save action
	bool isApplied() const;

	/// Check if there are modified contents, corresponding to apply action
	bool isCached() const;

    /// Apply all settings
    bool applys();

    /// Clear all actions
    void clear();

    /// Convert to XML
    bool toXml(QXmlStreamWriter *xml) const;
    /// Convert to XML file
    bool toXml(const QString& xmlpath) const;

    /// Load from XML, for file-based settings, it is recommended to call this function before the dialog is displayed
    void fromXml(QXmlStreamReader *xml);
    /// Load from XML file
    void fromXml(const QString& xmlpath);

    /// Return the ZKRibbonCustomizeWidget pointer
    ZKRibbonCustomizeWidget *customizeWidget() const;

private:
    void initConnection();

    ZKRibbonCustomizeDialogUi *ui;
};

#endif // ZKRIBBONCUSTOMIZEDIALOG_H
