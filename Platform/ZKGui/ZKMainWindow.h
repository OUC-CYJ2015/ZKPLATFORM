#pragma once

#include <QString>
#include <QHash>
#include <QSet>
#include <QByteArray>
#include <QPointer>
#include <zkgui_global.h>
#include <ZKRibbonMainWindow.h>
#include <IRenderViewService.h>
#include <functional>
#include "ZKViewportManager.h"
class AgentPane;
class TopChromeHost;
class CadSnapController;
class QLabel;
class QMdiArea;
class QAction;
class QMdiSubWindow;
class QDockWidget;
class QTreeWidget;
class QTreeWidgetItem;
class QTableWidget;
class QCloseEvent;
class QEvent;
class QMenu;
class QTabBar;
class QActionGroup;
struct ViewCubeSettingsData;
class RenderViewWidget;

namespace ZKApp
{
	class CommandService;
	class ProjectDocumentService;
	class ZKDocument;
}
class IRenderViewService;

class ZKGUI_EXPORT ZKMainWindow
	: public ZKRibbonMainWindow
{
public:
	explicit ZKMainWindow(QWidget* parent = nullptr);
	~ZKMainWindow() override;

    using ViewObserver = std::function<void(const QString&, RenderViewWidget*)>;
    ZKRender::SceneModel* renderScene() const { return m_renderViewService->scene(); }
    void setHostHooks(ViewObserver observer, std::function<bool()> beforeClose);

	void setProjectName(const QString& projectName);
	void setStatusText(const QString& text);

	ZKApp::ProjectDocumentService* projectDocumentService() const { return m_projectDocuments; }
	ZKApp::CommandService* commandService() const { return m_commandService; }

private:
	void setupRibbonUi();
	void setupRibbonFilePage();
	void setupRibbonViewPage();
	void setupWindowMenu();
	void setupLanguageMenu(QMenu* viewMenu);
	void retranslateUi();
	void applyUiLanguage(const QString& languageTag, bool persist);
	void setupConnections();
    TopChromeHost* m_chrome=nullptr;
    AgentPane* m_agentPane=nullptr;
    void syncIntent();
    void previewRename();
    void setTheme(bool dark);
	void refreshCommandState();
	void refreshDocumentContextUi();
	void bindDocumentSignals(ZKApp::ZKDocument* doc);
	void createViewport(ZKViewportManager::ViewportType type);
	void closeCurrentViewport();
	void closeAllViewports();
	void createDockWidgets();
	void restoreLayoutState();
	void resetLayoutToDefault();
	void persistLayoutState() const;
	void applyFrameTheme(bool darkMode);
	void applyActiveViewportBackgroundPreset(RenderBackgroundPreset preset);
	void applyActiveViewportAtmosphereEnabled(bool enabled);
	void applyActiveViewportCloudEnabled(bool enabled);
	void applyActiveViewportQualityPreset(RenderQualityPreset preset);
	void openViewCubeSettingsDialog();
	void applyViewCubeSettingsToAllRenderViews();
	void applyViewCubeSettingsToRenderView(RenderViewWidget* view);
	ViewCubeSettingsData loadViewCubeSettings() const;
	void saveViewCubeSettings(const ViewCubeSettingsData& settings) const;
	void updateDocumentPanelForProject(const QString& projectName, const QString& projectId);
	void showDocumentPanelPlaceholder();
	void highlightActiveViewportInDocumentTree(QMdiSubWindow* subWindow);
	void configureWorkspaceTabBar();
	QMdiSubWindow* currentViewport() const;
	QMdiSubWindow* currentRenderViewport() const;
	void syncViewportUi();
	void setupScenePanel();
	bool confirmProjectChange();
	bool saveCurrentProject(bool saveAs);
	QAction *m_save = nullptr, *m_saveAs = nullptr, *m_undo = nullptr, *m_redo = nullptr;
	void syncScenePanel();
	void showSceneProperties();
protected:
	void changeEvent(QEvent* event) override;
	void closeEvent(QCloseEvent* event) override;

private:
	QMdiArea* m_workspace;
	QLabel* m_projectLabel;
	QLabel* m_modeLabel;
	QLabel* m_statusLabel;
	ZKApp::ProjectDocumentService* m_projectDocuments;
	ZKApp::CommandService* m_commandService;
	QMetaObject::Connection m_documentChangeConn;
	QAction* m_actionNew;
	QAction* m_actionClose;
	QAction* m_actionExit;
	QAction* m_actionNewPlanViewport;
	QAction* m_actionNewSectionViewport;
	QAction* m_actionNew3DViewport;
	QAction* m_sceneExample = nullptr;
	bool m_sceneRefreshPending = false;
	bool m_fullTreeSync = true;
	QSet<QString> m_dirtyItems;
	QHash<QString,QTreeWidgetItem*> m_sceneItems;
	QAction* m_actionCloseViewport;
	QAction* m_actionTileViewports;
	QAction* m_actionCascadeViewports;
	QAction* m_actionSyncCamera;
    QAction* m_resetCamera = nullptr;
    QAction* m_fitScene = nullptr;
    QAction* m_previousView=nullptr;
    QAction* m_nextView=nullptr;
    QMenu* m_bookmarks=nullptr;
    void populateBookmarks();
    void configureMouseNavigation();
    QAction* m_parallel = nullptr;
    QAction* m_windowZoom = nullptr;
    friend class CadSnapController;
    CadSnapController* m_snap=nullptr;
    QAction* m_snapToggle=nullptr;
    QAction* m_line=nullptr;
    QAction* m_cadFinish=nullptr;
    QAction* m_cadBack=nullptr;
    QAction* m_cadCancel=nullptr;
    QAction* m_ortho=nullptr;
    QAction *m_arcThrough=nullptr, *m_arcCenter=nullptr;
    QAction *m_rectangle=nullptr, *m_circle=nullptr, *m_threePoint=nullptr;
    QAction* m_polyline=nullptr;
    QAction* m_preview=nullptr;
    QAction* m_snapSettings=nullptr;
    QAction* m_selectionFilter = nullptr;
    QAction* m_fitSelection = nullptr;
	QAction* m_actionThemeLight;
	QAction* m_actionThemeDark;
	QAction* m_actionBackgroundBlack;
	QAction* m_actionBackgroundWhite;
	QAction* m_actionBackgroundDeepBlueGray;
	QActionGroup* m_viewportBackgroundGroup;
	QAction* m_actionAtmosphereToggle;
	QAction* m_actionCloudToggle;
	QAction* m_actionQualityPerformance;
	QAction* m_actionQualityBalanced;
	QAction* m_actionQualityQuality;
    QAction* m_actionQualityAuto = nullptr;
    QAction* m_actionQualityUltra = nullptr;
    QAction* m_actionGraphicsSettings = nullptr;
	QActionGroup* m_qualityPresetGroup;
	QAction* m_actionToggleDocumentDock;
	QAction* m_actionResetLayout;
	QAction* m_actionViewCubeLocaleZh;
	QAction* m_actionViewCubeLocaleEn;
	QAction* m_actionViewCubeModeText;
	QAction* m_actionViewCubeModeMaterial;
	QAction* m_actionViewCubeSettings;
	QMenu* m_languageMenu;
	QAction* m_actionUiLangChinese;
	QAction* m_actionUiLangEnglish;
	QString m_cachedProjectName;
	ZKViewportManager m_viewportManager;
	IRenderViewService* m_renderViewService;
    ViewObserver m_viewObserver;
    std::function<bool()> m_beforeClose;
	QHash<QMdiSubWindow*, QString> m_renderViewIds;
	QHash<QMdiSubWindow*, RenderBackgroundPreset> m_backgrounds;
	QLabel* m_viewportLabel = nullptr;
	QDockWidget* m_documentDock;
	QDockWidget* m_sideDock;
	QTreeWidget* m_documentTree;
	QTableWidget* m_documentPropertyTable;
	bool m_layoutRestored;
	QByteArray m_defaultMainWindowState;
	/** 新建/替换工程后即将异步创建默认三维视口；为 true 时与 documentActivated 的默认状态栏句合并。 */
	bool m_default3DViewportPending = false;
	/** 析构阶段标记：避免在对象树拆解中继续刷新 UI 状态。 */
	bool m_isShuttingDown = false;
};

