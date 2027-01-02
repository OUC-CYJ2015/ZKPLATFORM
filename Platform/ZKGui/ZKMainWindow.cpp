#include "stdafx.h"
#include "CadSnapController_p.h"
#include "CadIcons_p.h"
#include "ZKMainWindow.h"
#include "TopChromeHost_p.h"
#include "ZKViewportInput_p.h"
#include <QSignalBlocker>
#include <QFileDialog>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QComboBox>
#include <QMessageBox>
#include "CommandService.h"
#include "ProjectDocumentService.h"
#include "ZKDocument.h"
#include "ZKApp.h"
#include "ZKRes.h"
#include "ZKRender.h"
#include "SceneModel.h"
#include "RenderViewWidget.h"
#include "ViewCubeSettingsDialog.h"
#include "ZKControlFactory.h"
#include "ZKWidgets.h"
#include "ZKI18n.h"
#include <ZKRibbonCategory.h>
#include <ZKRibbonPanel.h>
#include <QApplication>
#include <QPointer>
#include <QTimer>
#include <QMenuBar>
#include <QDockWidget>
#include <QSplitter>
#include <QTreeWidget>
#include <QTableWidget>
#include <QHeaderView>
#include <QListWidget>
#include <QSettings>
#include <QInputDialog>
#include <QJsonDocument>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QCloseEvent>
#include <QColor>
#include <QBrush>
#include <QTabBar>
#include <QActionGroup>
#include <ZKRibbonSystemButtonBar.h>

ZKMainWindow::ZKMainWindow(QWidget* parent)
	: ZKRibbonMainWindow(parent)
	, m_workspace(new QMdiArea(this))
	, m_projectLabel(new QLabel(tr("工程: 未创建"), this))
	, m_modeLabel(new QLabel(tr("模式: 无工程"), this))
	, m_statusLabel(new QLabel(tr("状态: 就绪"), this))
	, m_projectDocuments(new ZKApp::ProjectDocumentService(this))
	, m_commandService(new ZKApp::CommandService(this))
	, m_actionNew(nullptr)
	, m_actionClose(nullptr)
	, m_actionExit(nullptr)
	, m_actionNewPlanViewport(nullptr)
	, m_actionNewSectionViewport(nullptr)
	, m_actionNew3DViewport(nullptr)
	, m_actionCloseViewport(nullptr)
	, m_actionTileViewports(nullptr)
	, m_actionCascadeViewports(nullptr)
	, m_actionSyncCamera(nullptr)
	, m_actionThemeLight(nullptr)
	, m_actionThemeDark(nullptr)
	, m_actionBackgroundBlack(nullptr)
	, m_actionBackgroundWhite(nullptr)
	, m_actionBackgroundDeepBlueGray(nullptr)
	, m_viewportBackgroundGroup(nullptr)
	, m_actionAtmosphereToggle(nullptr)
	, m_actionCloudToggle(nullptr)
	, m_actionQualityPerformance(nullptr)
	, m_actionQualityBalanced(nullptr)
	, m_actionQualityQuality(nullptr)
	, m_qualityPresetGroup(nullptr)
	, m_actionToggleDocumentDock(nullptr)
	, m_actionResetLayout(nullptr)
	, m_actionViewCubeLocaleZh(nullptr)
	, m_actionViewCubeLocaleEn(nullptr)
	, m_actionViewCubeModeText(nullptr)
	, m_actionViewCubeModeMaterial(nullptr)
	, m_actionViewCubeSettings(nullptr)
	, m_languageMenu(nullptr)
	, m_actionUiLangChinese(nullptr)
	, m_actionUiLangEnglish(nullptr)
	, m_cachedProjectName(tr("未创建"))
	, m_renderViewService(ZKRender::createRenderViewService())
	, m_documentDock(nullptr)
	, m_sideDock(nullptr)
	, m_documentTree(nullptr)
	, m_documentPropertyTable(nullptr)
	, m_layoutRestored(false)
{
	setWindowTitle(tr("zCloud Plateform"));
	resize(1280, 800);
    setWindowIcon(QIcon(":/image/resource/Images/AICivil-logo.png"));	
	m_workspace->setObjectName("zk_workspace");
	m_workspace->setViewMode(QMdiArea::TabbedView);
	m_workspace->setTabsClosable(true);
	m_workspace->setTabsMovable(true);
	m_workspace->setDocumentMode(true);
	setCentralWidget(m_workspace);
	configureWorkspaceTabBar();
	createDockWidgets();
	setupWindowMenu();
	m_defaultMainWindowState = saveState();
	restoreLayoutState();

	statusBar()->addWidget(m_projectLabel);
	statusBar()->addWidget(m_modeLabel);
	m_viewportLabel = new QLabel(this);
	m_viewportLabel->setObjectName(QStringLiteral("zk.status.viewport"));
	statusBar()->addWidget(m_viewportLabel);
    m_statusLabel->setObjectName("zk.status.message");
    m_statusLabel->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
	statusBar()->addPermanentWidget(m_statusLabel, 1);

    // Resolve rollout switches once, before actions are created.
    const QSettings uiPrefs("AiRoad", "zCloud_V2026");
    const bool useDialogs = uiPrefs.value("ui/fluentDialogs", false).toBool();
    const bool useIcons = uiPrefs.value("ui/fluentIcons", false).toBool();
    const bool ready = ZKControlFactory::usesFluent() && (useDialogs || useIcons)
                       && ZKControlFactory::initialize();
    setProperty("zk.fluentDialogs", ready && useDialogs);
    setProperty("zk.fluentIcons", ready && useIcons);
    setupRibbonUi();
	setupConnections();
	ZKViewportInput::installShortcuts(m_workspace);
    m_chrome=new TopChromeHost(this,ribbonBar(),m_agentPane);
    connect(m_renderViewService->scene(),&ZKRender::SceneModel::changed,this,&ZKMainWindow::syncIntent);
    const auto forced=chromeOverride("themeMode",{"Dark","Light"});
    QSettings prefs("AiRoad","zCloud_V2026");
    setTheme((forced.isEmpty()?prefs.value("chrome/themeMode","Dark").toString():forced)!="Light");
    if (!prefs.contains("mainWindow/state")) {
        m_sideDock->hide();
        if (m_chrome->isClassic()) addDockWidget(Qt::LeftDockWidgetArea,m_documentDock);
        resizeDocks({m_documentDock},{280},Qt::Horizontal);
    }
    refreshCommandState();
}

ZKMainWindow::~ZKMainWindow()
{
	m_isShuttingDown = true;
    delete m_snap;
    m_snap=nullptr;
	// 在成员 m_renderViewIds 等析构之前先关闭子窗，使 connected 的 destroyed 槽在合法状态下跑完
	if (m_workspace) {
		m_workspace->closeAllSubWindows();
	}
	if (m_renderViewService) {
		// 不在此处对仍由 MDI 子窗持有生命周期的 view 再 dispose 一遍；子窗 destroyed 槽会 dispose，或 delete RenderViewService 时全量释放
		m_renderViewIds.clear();
		delete m_renderViewService;
		m_renderViewService = nullptr;
	}
}

void ZKMainWindow::setProjectName(const QString& projectName)
{
	m_cachedProjectName = projectName;
    setWindowTitle(tr("zCloud Plateform") + "    " + projectName);
	m_projectLabel->setText(tr("工程: %1").arg(projectName));
}

void ZKMainWindow::setStatusText(const QString& text)
{
	m_statusLabel->setText(tr("状态: %1").arg(text));
}

void ZKMainWindow::setupRibbonUi()
{
	setContentsMargins(1, 0, 1, 0);
	ribbonBar()->setContentsMargins(4, 0, 4, 0);
	setupRibbonFilePage();
	setupRibbonViewPage();
}

void ZKMainWindow::setupRibbonFilePage()
{
	ZKRibbonCategory* pageFile = ribbonBar()->addCategoryPage(tr("文件"));
	pageFile->setObjectName(QStringLiteral("zk.ribbon.file"));

	ZKRibbonPanel* panelProject = pageFile->addPanel(tr("工程"));
	auto* history=pageFile->addPanel(tr("编辑历史"));
    history->setObjectName("zk.file.history");
    auto* session=pageFile->addPanel(tr("关闭"));
    session->setObjectName("zk.file.session");
	panelProject->setObjectName(QStringLiteral("zk.file.project"));

	m_actionNew = new QAction(tr("新建工程"), this);
	m_actionNew->setObjectName(QStringLiteral("zk.action.new_project"));
	panelProject->addLargeAction(m_actionNew);
	auto action = [this](QString title, QString key, QKeySequence shortcut) {
		auto* a = new QAction(title,this);
		a->setObjectName("zk.action." + key);
		a->setShortcut(shortcut);
		addAction(a);
		return a;
	};
	auto* open = action(tr("打开工程"),"open_project",QKeySequence::Open);
	m_save = action(tr("保存"),"save_project",QKeySequence::Save);
	m_saveAs = action(tr("另存为"),"save_as",QKeySequence::SaveAs);
	m_undo = action(tr("撤销"),"undo",QKeySequence::Undo);
	m_redo = action(tr("恢复"),"redo",QKeySequence::Redo);
	for (auto* fileAction:{open,m_save,m_saveAs}) panelProject->addLargeAction(fileAction);
    if (property("zk.fluentIcons").toBool()) {
        for (auto* action : {open, m_save, m_undo})
            ZKIconManager::bind(*action);
    }
    history->addSmallAction(m_undo);
    history->addSmallAction(m_redo);
    connect(open,&QAction::triggered,this,[this] {
		const auto path = QFileDialog::getOpenFileName(this,tr("打开工程"),{},tr("工程文件 (*.zkproj)"));
		if (path.isEmpty() || !confirmProjectChange()) return;
		QString error;
		if (!m_projectDocuments->openProject(path,&error)) QMessageBox::warning(this,tr("打开失败"),error);
	});
	connect(m_save,&QAction::triggered,this,[this] { saveCurrentProject(false); });
	connect(m_saveAs,&QAction::triggered,this,[this] { saveCurrentProject(true); });
	connect(m_undo,&QAction::triggered,this,[this] { if (auto* d=m_projectDocuments->currentProject()) d->undo(); });
	connect(m_redo,&QAction::triggered,this,[this] { if (auto* d=m_projectDocuments->currentProject()) d->redo(); });

	m_actionClose = new QAction(tr("关闭工程"), this);
	m_actionClose->setObjectName(QStringLiteral("zk.action.close_project"));
	session->addSmallAction(m_actionClose);

	m_actionExit = new QAction(tr("退出"), this);
	m_actionExit->setObjectName(QStringLiteral("zk.action.exit"));
	session->addSmallAction(m_actionExit);
}

void ZKMainWindow::setupRibbonViewPage()
{
	ZKRibbonCategory* pageView = ribbonBar()->addCategoryPage(tr("视图"));
	pageView->setObjectName(QStringLiteral("zk.ribbon.view"));

	ZKRibbonPanel* panelViewport = pageView->addPanel(tr("视口"));
	panelViewport->setObjectName(QStringLiteral("zk.view.viewport"));

	m_actionNewPlanViewport = new QAction(tr("平面视口"), this);
	m_actionNewPlanViewport->setObjectName(QStringLiteral("zk.action.new_plan_viewport"));
	panelViewport->addLargeAction(m_actionNewPlanViewport);

	m_actionNewSectionViewport = new QAction(tr("剖面视口"), this);
	m_actionNewSectionViewport->setObjectName(QStringLiteral("zk.action.new_section_viewport"));
	panelViewport->addLargeAction(m_actionNewSectionViewport);

	m_actionNew3DViewport = new QAction(tr("三维视口"), this);
	m_actionNew3DViewport->setObjectName(QStringLiteral("zk.action.new_3d_viewport"));
	panelViewport->addLargeAction(m_actionNew3DViewport);
	m_sceneExample = new QAction(tr("加载示例场景"), this);
	m_sceneExample->setObjectName(QStringLiteral("zk.action.scene_example"));
	m_sceneExample->setEnabled(false);
	panelViewport->addSmallAction(m_sceneExample);

	m_actionCloseViewport = new QAction(tr("关闭当前视口"), this);
	m_actionCloseViewport->setObjectName(QStringLiteral("zk.action.close_viewport"));
	panelViewport->addSmallAction(m_actionCloseViewport);

	ZKRibbonPanel* panelLayout = pageView->addPanel(tr("布局"));
	panelLayout->setObjectName(QStringLiteral("zk.view.layout"));

	m_actionTileViewports = new QAction(tr("平铺视口"), this);
	m_actionTileViewports->setObjectName(QStringLiteral("zk.action.tile_viewports"));
	panelLayout->addSmallAction(m_actionTileViewports);

	m_actionCascadeViewports = new QAction(tr("层叠视口"), this);
	m_actionCascadeViewports->setObjectName(QStringLiteral("zk.action.cascade_viewports"));
	panelLayout->addSmallAction(m_actionCascadeViewports);

	m_actionSyncCamera = new QAction(tr("同步视图"), this);
	m_actionSyncCamera->setObjectName(QStringLiteral("zk.action.sync_camera"));
	m_actionSyncCamera->setToolTip(tr("将当前视角和缩放一次性复制到其他三维视口"));
    panelLayout->addLargeAction(m_actionSyncCamera);
    auto* navigation=pageView->addPanel(tr("三维导航"));
    if (auto* views=findChild<QMenu*>("zk.menu.standard_views")) navigation->addSmallMenu(views);
    if (auto* cube=findChild<QMenu*>("zk.menu.viewcube")) navigation->addSmallMenu(cube);

    auto* saved=pageView->addPanel(tr("视图记录"));
    m_previousView=new QAction(tr("上一视图"),this);
    m_previousView->setObjectName("zk.action.previous_view");
    saved->addSmallAction(m_previousView);
    m_nextView=new QAction(tr("下一视图"),this);
    m_nextView->setObjectName("zk.action.next_view");
    saved->addSmallAction(m_nextView);
    m_bookmarks=new QMenu(tr("视图书签"),this);
    m_bookmarks->setObjectName("zk.menu.bookmarks");
    saved->addSmallMenu(m_bookmarks);
    connect(m_bookmarks,&QMenu::aboutToShow,this,&ZKMainWindow::populateBookmarks);
    auto* mouse=new QAction(tr("鼠标设置"),this);
    mouse->setObjectName("zk.action.mouse_navigation");
    navigation->addSmallAction(mouse);
    connect(mouse,&QAction::triggered,this,&ZKMainWindow::configureMouseNavigation);

    m_parallel=new QAction(tr("正交投影"),this);
    m_parallel->setObjectName("zk.action.orthographic");
    m_parallel->setCheckable(true);
    m_parallel->setToolTip(tr("勾选使用正交投影，取消勾选恢复透视投影"));
    navigation->addSmallAction(m_parallel);
    m_windowZoom=new QAction(tr("框选缩放"),this);
    m_windowZoom->setObjectName("zk.action.zoom_window");
    m_windowZoom->setToolTip(tr("在当前三维视口拖出矩形，右键或 Esc 取消"));
    navigation->addSmallAction(m_windowZoom);
    m_fitSelection=new QAction(tr("定位选中对象"),this);
    m_fitSelection->setObjectName("zk.action.fit_selection");
    m_fitSelection->setToolTip(tr("保持观察方向，将当前选中的可见对象放到视口中心"));
    navigation->addSmallAction(m_fitSelection);
    m_selectionFilter=new QAction(tr("选择过滤"),this);
    m_selectionFilter->setObjectName("zk.action.selection_filter");
    navigation->addSmallAction(m_selectionFilter);
    m_snapToggle=new QAction(tr("对象捕捉 (F3)"),this);
    m_snapToggle->setObjectName("zk.action.snap_toggle");
    m_snapToggle->setCheckable(true);
    m_snapToggle->setAutoRepeat(false);
    addAction(m_snapToggle);
    m_snapSettings=new QAction(tr("捕捉设置"),this);
    m_snapSettings->setObjectName("zk.action.snap_settings");
    m_preview=new QAction(tr("两点预览"),this);
    m_preview->setObjectName("zk.action.cad_preview");
    m_preview->setCheckable(true);
    auto* cad=ribbonBar()->addCategoryPage(tr("绘图"));
    cad->setObjectName("zk.ribbon.cad");
    auto* drawing=cad->addPanel(tr("基本绘图"));
    auto* edit=cad->addPanel(tr("修改"));
    edit->setObjectName("zk.cad.modify");
    auto* pathPlan=new QAction(tr("改线预览"),this);
    pathPlan->setObjectName("zk.action.path_plan");
    connect(pathPlan,&QAction::triggered,this,[this]{ if (m_snap) m_snap->previewPathEdit(); });
    auto* batch=new QAction(tr("批量重命名"),this);
    batch->setObjectName("zk.action.batch");
    connect(batch,&QAction::triggered,this,&ZKMainWindow::previewRename);
    edit->addLargeAction(pathPlan);
    edit->addSmallAction(batch);
    edit->addSmallAction(m_selectionFilter);
    auto* aids=cad->addPanel(tr("绘图辅助"));
    auto* controls=cad->addPanel(tr("命令控制"));
    auto* measure=cad->addPanel(tr("测量预览"));
    drawing->setObjectName("zk.cad.basic");
    aids->setObjectName("zk.cad.aids");
    controls->setObjectName("zk.cad.controls");
    measure->setObjectName("zk.cad.measure");
    aids->addLargeAction(m_snapToggle);
    measure->addLargeAction(m_preview);
    m_cadFinish=new QAction(tr("完成"),this);
    m_cadBack=new QAction(tr("回退"),this);
    m_cadCancel=new QAction(tr("取消"),this);
    m_cadFinish->setObjectName("zk.action.cad_finish");
    m_cadBack->setObjectName("zk.action.cad_back");
    m_cadCancel->setObjectName("zk.action.cad_cancel");
    for (auto* control:{m_cadFinish,m_cadBack,m_cadCancel}) {
        control->setEnabled(false);
        controls->addSmallAction(control);
    }
    m_ortho=new QAction(tr("正交 (F8)"),this);
    m_ortho->setObjectName("zk.action.cad_ortho");
    m_ortho->setCheckable(true);
    m_ortho->setShortcut(QKeySequence(Qt::Key_F8));
    m_ortho->setAutoRepeat(false);
    addAction(m_ortho);
    aids->addSmallAction(m_ortho);
    aids->addSmallAction(m_snapSettings);
    m_line=new QAction(tr("直线"),this);
    m_rectangle=new QAction(tr("矩形"),this);
    m_rectangle->setObjectName("zk.action.cad_rectangle");
    m_circle=new QAction(tr("圆心半径圆"),this);
    m_circle->setObjectName("zk.action.cad_circle");
    m_threePoint=new QAction(tr("三点圆"),this);
    m_threePoint->setObjectName("zk.action.cad_threepoint");
    m_arcThrough=new QAction(tr("三点圆弧"),this);
    m_arcThrough->setObjectName("zk.action.cad_arcthrough");
    m_arcCenter=new QAction(tr("圆心起终点弧"),this);
    m_arcCenter->setObjectName("zk.action.cad_arccenter");
    m_polyline=new QAction(tr("连续线"),this);
    m_line->setObjectName("zk.action.cad_line");
    m_polyline->setObjectName("zk.action.cad_polyline");
    for (auto* action:{m_line,m_polyline,m_circle,m_arcThrough,m_rectangle,m_threePoint,m_arcCenter}) {
        action->setCheckable(true);
        if (action==m_threePoint || action==m_arcCenter) drawing->addSmallAction(action);
        else drawing->addLargeAction(action);
    }

    auto* locate=cad->addPanel(tr("视图定位"));
    locate->setObjectName("zk.cad.locate");
    locate->addSmallAction(m_windowZoom);
    locate->addSmallAction(m_fitSelection);

    m_resetCamera = new QAction(tr("视图复位"), this);
    m_resetCamera->setObjectName(QStringLiteral("zk.action.reset_camera"));
    m_resetCamera->setToolTip(tr("恢复初始相机（视口内 Home）"));
    panelLayout->addSmallAction(m_resetCamera);
    m_fitScene = new QAction(tr("全景显示"), this);
    m_fitScene->setObjectName(QStringLiteral("zk.action.fit_scene"));
    m_fitScene->setToolTip(tr("保持观察方向并显示全部可见工程对象（视口内 Shift+Home）"));
    panelLayout->addSmallAction(m_fitScene);

	ZKRibbonPanel* panelTheme = pageView->addPanel(tr("主题"));
	panelTheme->setObjectName(QStringLiteral("zk.view.theme"));

	m_actionThemeLight = new QAction(tr("明亮主题"), this);
	m_actionThemeLight->setObjectName(QStringLiteral("zk.action.theme_light"));
	auto* themes=new QActionGroup(this);
    themes->setExclusive(true);
    m_actionThemeLight->setCheckable(true);
    themes->addAction(m_actionThemeLight);
    panelTheme->addLargeAction(m_actionThemeLight);

	m_actionThemeDark = new QAction(tr("暗黑主题"), this);
	m_actionThemeDark->setObjectName(QStringLiteral("zk.action.theme_dark"));
	m_actionThemeDark->setCheckable(true);
    themes->addAction(m_actionThemeDark);
    panelTheme->addLargeAction(m_actionThemeDark);

	auto* backgrounds=new QMenu(tr("视口背景"),this);
    backgrounds->setObjectName("zk.menu.backgrounds");
    panelTheme->addLargeMenu(backgrounds);
    m_actionBackgroundBlack = new QAction(tr("视口背景-黑色"), this);
	m_actionBackgroundBlack->setObjectName(QStringLiteral("zk.action.viewport_bg_black"));
	m_actionBackgroundBlack->setCheckable(true);
	backgrounds->addAction(m_actionBackgroundBlack);

	m_actionBackgroundWhite = new QAction(tr("视口背景-白色"), this);
	m_actionBackgroundWhite->setObjectName(QStringLiteral("zk.action.viewport_bg_white"));
	m_actionBackgroundWhite->setCheckable(true);
	backgrounds->addAction(m_actionBackgroundWhite);

	m_actionBackgroundDeepBlueGray = new QAction(tr("视口背景-深蓝灰"), this);
	m_actionBackgroundDeepBlueGray->setObjectName(QStringLiteral("zk.action.viewport_bg_deep_blue_gray"));
	m_actionBackgroundDeepBlueGray->setCheckable(true);
	backgrounds->addAction(m_actionBackgroundDeepBlueGray);

	m_viewportBackgroundGroup = new QActionGroup(this);
	m_viewportBackgroundGroup->setExclusive(true);
	m_viewportBackgroundGroup->addAction(m_actionBackgroundBlack);
	m_viewportBackgroundGroup->addAction(m_actionBackgroundWhite);
	m_viewportBackgroundGroup->addAction(m_actionBackgroundDeepBlueGray);
	m_actionBackgroundBlack->setChecked(true);

	ZKRibbonPanel* panelSky = pageView->addPanel(tr("显示与质量"));
	panelSky->setObjectName(QStringLiteral("zk.view.skycloud"));
	m_actionAtmosphereToggle = new QAction(tr("大气背景"), this);
	m_actionAtmosphereToggle->setObjectName(QStringLiteral("zk.action.atmosphere_toggle"));
	m_actionAtmosphereToggle->setCheckable(true);
	m_actionAtmosphereToggle->setChecked(true);
	panelSky->addSmallAction(m_actionAtmosphereToggle);
	m_actionCloudToggle = new QAction(tr("体积云"), this);
	m_actionCloudToggle->setObjectName(QStringLiteral("zk.action.cloud_toggle"));
	m_actionCloudToggle->setCheckable(true);
	m_actionCloudToggle->setChecked(true);
	panelSky->addSmallAction(m_actionCloudToggle);
	auto* quality=new QMenu(tr("渲染质量"),this);
    quality->setObjectName("zk.menu.quality");
    panelSky->addLargeMenu(quality);
    m_actionQualityAuto = new QAction(tr("自动"),this);
    m_actionQualityAuto->setObjectName("zk.action.quality_auto");
    m_actionQualityAuto->setCheckable(true);
    quality->addAction(m_actionQualityAuto);
    m_actionQualityPerformance = new QAction(tr("低"), this);
	m_actionQualityPerformance->setObjectName(QStringLiteral("zk.action.quality_performance"));
	m_actionQualityPerformance->setCheckable(true);
	quality->addAction(m_actionQualityPerformance);
	m_actionQualityBalanced = new QAction(tr("中"), this);
	m_actionQualityBalanced->setObjectName(QStringLiteral("zk.action.quality_balanced"));
	m_actionQualityBalanced->setCheckable(true);
	quality->addAction(m_actionQualityBalanced);
	m_actionQualityQuality = new QAction(tr("高"), this);
	m_actionQualityQuality->setObjectName(QStringLiteral("zk.action.quality_quality"));
	m_actionQualityQuality->setCheckable(true);
	quality->addAction(m_actionQualityQuality);
	m_actionQualityUltra = new QAction(tr("超高"),this);
    m_actionQualityUltra->setObjectName("zk.action.quality_ultra");
    m_actionQualityUltra->setCheckable(true);
    quality->addAction(m_actionQualityUltra);
    m_actionGraphicsSettings = new QAction(tr("显卡设置"),this);
    m_actionGraphicsSettings->setObjectName("zk.action.graphics_settings");
    panelSky->addLargeAction(m_actionGraphicsSettings);
    connect(m_actionGraphicsSettings,&QAction::triggered,this,[this] {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("图形设备与启动质量"));
        QFormLayout form(&dialog);
        QComboBox gpu, level;
        gpu.addItems({tr("自动"),tr("优先集成显卡"),tr("优先独立显卡")});
        level.addItems({tr("自动推荐"),tr("低 · 1×"),tr("中 · 1×"),tr("高 · 最高 2×"),tr("超高 · 最高 4×")});
        const QStringList devices{"auto","integrated","discrete"}, levels{"auto","low","medium","high","ultra"};
        QSettings settings(QStringLiteral("AiRoad"),QStringLiteral("zCloud_V2026"));
        auto load = [&](QComboBox& box,const QStringList& options,const QString& key) {
            int index = options.indexOf(settings.value(key).toString());
            box.setCurrentIndex(index<0 ? 0 : index);
        };
        load(gpu,devices,"render/ZK_RENDER_GPU");
        load(level,levels,"render/ZK_RENDER_QUALITY");
        if (auto* sub = currentRenderViewport()) {
            if (auto* v = qobject_cast<RenderViewWidget*>(sub->widget())) {
                form.addRow(new QLabel(tr("当前设备 %1，MSAA %2×").arg(v->deviceName()).arg(v->sampleCount())));
                form.addRow(new QLabel(tr("推荐档位 %1").arg(level.itemText(int(v->recommendation())+1))));
            }
        }
        form.addRow(tr("图形设备"),&gpu);
        form.addRow(tr("启动质量"),&level);
        form.addRow(new QLabel(tr("重启后生效。环境变量优先，设备不支持时自动回退。")));
        QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
        form.addRow(&buttons);
        connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
        connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
        if (dialog.exec()!=QDialog::Accepted) return;
        settings.setValue("render/ZK_RENDER_GPU",devices.at(gpu.currentIndex()));
        settings.setValue("render/ZK_RENDER_QUALITY",levels.at(level.currentIndex()));
        settings.sync();
        setStatusText(settings.status()==QSettings::NoError ? tr("图形设置将在重启后生效") : tr("图形设置保存失败"));
    });
    m_qualityPresetGroup = new QActionGroup(this);
    m_qualityPresetGroup->addAction(m_actionQualityAuto);
    m_qualityPresetGroup->addAction(m_actionQualityUltra);
	m_qualityPresetGroup->setExclusive(true);
	m_qualityPresetGroup->addAction(m_actionQualityPerformance);
	m_qualityPresetGroup->addAction(m_actionQualityBalanced);
	m_qualityPresetGroup->addAction(m_actionQualityQuality);
	connect(m_actionQualityAuto,&QAction::triggered,this,[this] {
        applyActiveViewportQualityPreset(RenderQualityPreset::Automatic);
    });
    connect(m_actionQualityUltra,&QAction::triggered,this,[this] {
        applyActiveViewportQualityPreset(RenderQualityPreset::Ultra);
    });
}

void ZKMainWindow::setupWindowMenu()
{
	QMenu* viewMenu = menuBar()->addMenu(tr("视图(&V)"));
	viewMenu->setObjectName(QStringLiteral("zk.menu.view"));

	if (!m_actionToggleDocumentDock) {
		m_actionToggleDocumentDock = m_documentDock ? m_documentDock->toggleViewAction() : nullptr;
	}
	if (m_actionToggleDocumentDock) {
		m_actionToggleDocumentDock->setText(tr("文档窗口"));
		m_actionToggleDocumentDock->setObjectName(QStringLiteral("zk.action.toggle_document_dock"));
		viewMenu->addAction(m_actionToggleDocumentDock);
	}
	if (m_sideDock) {
		QAction* sideAction = m_sideDock->toggleViewAction();
		sideAction->setText(tr("侧边窗口"));
		sideAction->setObjectName(QStringLiteral("zk.action.toggle_side_dock"));
		viewMenu->addAction(sideAction);
	}
	viewMenu->addSeparator();
	m_actionResetLayout = new QAction(tr("重置默认布局"), this);
	m_actionResetLayout->setObjectName(QStringLiteral("zk.action.reset_layout"));
	viewMenu->addAction(m_actionResetLayout);

    auto* views=viewMenu->addMenu(tr("标准视图"));
    views->setObjectName(QStringLiteral("zk.menu.standard_views"));
    auto addView=[this,views](const QString& label,int x,int y,int z) {
        auto* action=views->addAction(label);
        connect(action,&QAction::triggered,this,[this,x,y,z] {
            auto* sub=currentRenderViewport();
            if (auto* view=sub ? qobject_cast<RenderViewWidget*>(sub->widget()) : nullptr)
                view->standardView(x,y,z);
        });
    };
    addView(tr("俯视"),0,0,1);
    addView(tr("仰视"),0,0,-1);
    addView(tr("前视"),0,-1,0);
    addView(tr("后视"),0,1,0);
    addView(tr("左视"),-1,0,0);
    addView(tr("右视"),1,0,0);
    views->addSeparator();
    addView(tr("西南等轴测"),-1,-1,1);
    addView(tr("东南等轴测"),1,-1,1);
    addView(tr("东北等轴测"),1,1,1);
    addView(tr("西北等轴测"),-1,1,1);

    QMenu* viewCubeMenu = viewMenu->addMenu(tr("ViewCube"));
	viewCubeMenu->setObjectName(QStringLiteral("zk.menu.viewcube"));
	m_actionViewCubeLocaleZh = new QAction(tr("语言: 中文"), this);
	m_actionViewCubeLocaleZh->setObjectName(QStringLiteral("zk.action.viewcube_locale_zh"));
	m_actionViewCubeLocaleEn = new QAction(tr("语言: English"), this);
	m_actionViewCubeLocaleEn->setObjectName(QStringLiteral("zk.action.viewcube_locale_en"));
	m_actionViewCubeModeText = new QAction(tr("渲染: 文字"), this);
	m_actionViewCubeModeText->setObjectName(QStringLiteral("zk.action.viewcube_mode_text"));
	m_actionViewCubeModeMaterial = new QAction(tr("渲染: 渐变材质"), this);
	m_actionViewCubeModeMaterial->setObjectName(QStringLiteral("zk.action.viewcube_mode_material"));
	m_actionViewCubeSettings = new QAction(tr("设置..."), this);
	m_actionViewCubeSettings->setObjectName(QStringLiteral("zk.action.viewcube_settings"));
	viewCubeMenu->addAction(m_actionViewCubeLocaleZh);
	viewCubeMenu->addAction(m_actionViewCubeLocaleEn);
	viewCubeMenu->addSeparator();
	viewCubeMenu->addAction(m_actionViewCubeModeText);
	viewCubeMenu->addAction(m_actionViewCubeModeMaterial);
	viewCubeMenu->addSeparator();
	viewCubeMenu->addAction(m_actionViewCubeSettings);

	setupLanguageMenu(viewMenu);
}

void ZKMainWindow::setupLanguageMenu(QMenu* viewMenu)
{
	if (!viewMenu) {
		return;
	}
	m_languageMenu = viewMenu->addMenu(tr("界面语言"));
	m_languageMenu->setObjectName(QStringLiteral("zk.menu.language"));
	m_actionUiLangChinese = m_languageMenu->addAction(tr("中文"));
	m_actionUiLangChinese->setObjectName(QStringLiteral("zk.action.ui_lang_zh"));
	m_actionUiLangEnglish = m_languageMenu->addAction(tr("English"));
	m_actionUiLangEnglish->setObjectName(QStringLiteral("zk.action.ui_lang_en"));
}

void ZKMainWindow::changeEvent(QEvent* event)
{
	ZKRibbonMainWindow::changeEvent(event);
	if (event->type() == QEvent::LanguageChange) {
		retranslateUi();
	}
}

void ZKMainWindow::retranslateUi()
{
	setWindowTitle(tr("zCloud Plateform"));
	setProjectName(m_cachedProjectName);

	if (auto* pageFile = findChild<ZKRibbonCategory*>(QStringLiteral("zk.ribbon.file"))) {
		pageFile->setCategoryName(tr("文件"));
	}
	if (auto* panelProject = findChild<ZKRibbonPanel*>(QStringLiteral("zk.file.project"))) {
		panelProject->setPanelName(tr("工程"));
	}
	if (auto* pageView = findChild<ZKRibbonCategory*>(QStringLiteral("zk.ribbon.view"))) {
		pageView->setCategoryName(tr("视图"));
	}
	if (auto* panelViewport = findChild<ZKRibbonPanel*>(QStringLiteral("zk.view.viewport"))) {
		panelViewport->setPanelName(tr("视口"));
	}
	if (auto* panelLayout = findChild<ZKRibbonPanel*>(QStringLiteral("zk.view.layout"))) {
		panelLayout->setPanelName(tr("布局"));
	}
	if (auto* panelTheme = findChild<ZKRibbonPanel*>(QStringLiteral("zk.view.theme"))) {
		panelTheme->setPanelName(tr("主题"));
	}
	if (auto* panelSky = findChild<ZKRibbonPanel*>(QStringLiteral("zk.view.skycloud"))) {
		panelSky->setPanelName(tr("显示与质量"));
	}

	if (auto* panel=findChild<ZKRibbonPanel*>("zk.file.history")) panel->setPanelName(tr("编辑历史"));
    if (auto* panel=findChild<ZKRibbonPanel*>("zk.file.session")) panel->setPanelName(tr("关闭"));
    if (auto* panel=findChild<ZKRibbonPanel*>("zk.cad.modify")) panel->setPanelName(tr("修改"));
    if (auto* panel=findChild<ZKRibbonPanel*>("zk.cad.locate")) panel->setPanelName(tr("视图定位"));
    if (auto* menu=findChild<QMenu*>("zk.menu.backgrounds")) menu->setTitle(tr("视口背景"));
    if (auto* menu=findChild<QMenu*>("zk.menu.quality")) menu->setTitle(tr("渲染质量"));
    if (auto* a=findChild<QAction*>("zk.action.path_plan")) a->setText(tr("改线预览"));
    if (auto* a=findChild<QAction*>("zk.action.batch")) a->setText(tr("批量重命名"));
    if (m_actionNew) m_actionNew->setText(tr("新建工程"));
	if (m_actionClose) m_actionClose->setText(tr("关闭工程"));
	if (m_actionExit) m_actionExit->setText(tr("退出"));
	if (m_actionNewPlanViewport) m_actionNewPlanViewport->setText(tr("平面视口"));
	if (m_actionNewSectionViewport) m_actionNewSectionViewport->setText(tr("剖面视口"));
	if (m_actionNew3DViewport) m_actionNew3DViewport->setText(tr("三维视口"));
	if (m_actionCloseViewport) m_actionCloseViewport->setText(tr("关闭当前视口"));
	if (m_actionTileViewports) m_actionTileViewports->setText(tr("平铺视口"));
	if (m_actionCascadeViewports) m_actionCascadeViewports->setText(tr("层叠视口"));
	if (m_resetCamera) m_resetCamera->setText(tr("视图复位"));
    if (m_parallel) m_parallel->setText(tr("正交投影"));
    if (m_windowZoom) m_windowZoom->setText(tr("框选缩放"));
    if (m_selectionFilter) m_selectionFilter->setText(tr("选择过滤"));
    if (m_snapToggle) m_snapToggle->setText(tr("对象捕捉 (F3)"));
    if (m_snapSettings) m_snapSettings->setText(tr("捕捉设置"));
    if (m_preview) m_preview->setText(tr("两点预览"));
    if (auto* cad=findChild<ZKRibbonCategory*>("zk.ribbon.cad")) cad->setCategoryName(tr("绘图"));
    if (auto* panel=findChild<ZKRibbonPanel*>("zk.cad.basic")) panel->setPanelName(tr("基本绘图"));
    if (auto* panel=findChild<ZKRibbonPanel*>("zk.cad.aids")) panel->setPanelName(tr("绘图辅助"));
    if (auto* panel=findChild<ZKRibbonPanel*>("zk.cad.controls")) panel->setPanelName(tr("命令控制"));
    if (auto* panel=findChild<ZKRibbonPanel*>("zk.cad.measure")) panel->setPanelName(tr("测量预览"));
    if (m_cadFinish) m_cadFinish->setText(tr("完成"));
    if (m_cadBack) m_cadBack->setText(tr("回退"));
    if (m_cadCancel) m_cadCancel->setText(tr("取消"));
    if (m_line) m_line->setText(tr("直线"));
    if (m_rectangle) m_rectangle->setText(tr("矩形"));
    if (m_circle) m_circle->setText(tr("圆心半径圆"));
    if (m_threePoint) m_threePoint->setText(tr("三点圆"));
    if (m_arcThrough) m_arcThrough->setText(tr("三点圆弧"));
    if (m_arcCenter) m_arcCenter->setText(tr("圆心起终点弧"));
    if (m_polyline) m_polyline->setText(tr("连续线"));
    if (m_ortho) m_ortho->setText(tr("正交 (F8)"));
    if (m_fitSelection) m_fitSelection->setText(tr("定位选中对象"));
    if (m_fitScene) m_fitScene->setText(tr("全景显示"));
    if (m_actionSyncCamera) m_actionSyncCamera->setText(tr("同步视图"));
	if (m_actionThemeLight) m_actionThemeLight->setText(tr("明亮主题"));
	if (m_actionThemeDark) m_actionThemeDark->setText(tr("暗黑主题"));
	if (m_actionBackgroundBlack) m_actionBackgroundBlack->setText(tr("视口背景-黑色"));
	if (m_actionBackgroundWhite) m_actionBackgroundWhite->setText(tr("视口背景-白色"));
	if (m_actionBackgroundDeepBlueGray) m_actionBackgroundDeepBlueGray->setText(tr("视口背景-深蓝灰"));
	if (m_actionAtmosphereToggle) m_actionAtmosphereToggle->setText(tr("大气背景"));
	if (m_actionCloudToggle) m_actionCloudToggle->setText(tr("体积云"));
	if (m_actionQualityAuto) m_actionQualityAuto->setText(tr("自动"));
    if (m_actionQualityUltra) m_actionQualityUltra->setText(tr("超高"));
    if (m_actionGraphicsSettings) m_actionGraphicsSettings->setText(tr("显卡设置"));
    if (m_actionQualityPerformance) m_actionQualityPerformance->setText(tr("低"));
	if (m_actionQualityBalanced) m_actionQualityBalanced->setText(tr("中"));
	if (m_actionQualityQuality) m_actionQualityQuality->setText(tr("高"));
	if (m_actionToggleDocumentDock) m_actionToggleDocumentDock->setText(tr("文档窗口"));
	if (m_actionResetLayout) m_actionResetLayout->setText(tr("重置默认布局"));
	if (m_actionViewCubeLocaleZh) m_actionViewCubeLocaleZh->setText(tr("语言: 中文"));
	if (m_actionViewCubeLocaleEn) m_actionViewCubeLocaleEn->setText(tr("语言: English"));
	if (m_actionViewCubeModeText) m_actionViewCubeModeText->setText(tr("渲染: 文字"));
	if (m_actionViewCubeModeMaterial) m_actionViewCubeModeMaterial->setText(tr("渲染: 渐变材质"));
	if (m_actionViewCubeSettings) m_actionViewCubeSettings->setText(tr("设置..."));
	if (m_actionUiLangChinese) m_actionUiLangChinese->setText(tr("中文"));
	if (m_actionUiLangEnglish) m_actionUiLangEnglish->setText(tr("English"));

	if (auto* viewMenu = findChild<QMenu*>(QStringLiteral("zk.menu.view"))) {
		viewMenu->setTitle(tr("视图(&V)"));
	}
	if (m_languageMenu) {
		m_languageMenu->setTitle(tr("界面语言"));
	}
	if (auto* viewCubeMenu = findChild<QMenu*>(QStringLiteral("zk.menu.viewcube"))) {
		viewCubeMenu->setTitle(tr("ViewCube"));
	}
	if (m_sideDock) {
		if (QAction* sideAction = m_sideDock->toggleViewAction()) {
			sideAction->setText(tr("侧边窗口"));
		}
		m_sideDock->setWindowTitle(tr("侧边窗口"));
		if (auto* sideList = m_sideDock->findChild<QListWidget*>(QStringLiteral("zk.side.list"))) {
			if (sideList->count() >= 3) {
				sideList->item(0)->setText(tr("项目结构"));
				sideList->item(1)->setText(tr("图层管理"));
				sideList->item(2)->setText(tr("资源浏览"));
			}
		}
	}
	if (m_documentDock) {
		m_documentDock->setWindowTitle(tr("文档窗口"));
	}
	if (m_documentTree) {
		m_documentTree->setHeaderLabel(tr("文档结构"));
	}
	if (m_documentPropertyTable) {
		m_documentPropertyTable->setHorizontalHeaderLabels(QStringList() << tr("属性") << tr("值"));
	}

	refreshDocumentContextUi();
	if (m_viewportLabel && m_qualityPresetGroup) refreshCommandState();
}

void ZKMainWindow::applyUiLanguage(const QString& languageTag, bool persist)
{
	const QString normalized = ZKI18n::normalizeLanguageTag(languageTag);
	if (!ZKI18n::switchLanguage(normalized)) {
		setStatusText(tr("界面语言切换失败"));
		return;
	}
	if (persist) {
		QSettings settings(QStringLiteral("AiRoad"), QStringLiteral("zCloud_V2026"));
		settings.setValue(QStringLiteral("language"), normalized);
		settings.sync();
	}
	setStatusText(normalized.startsWith(QStringLiteral("en"))
		? tr("界面语言已切换为 English")
		: tr("界面语言已切换为中文"));
}

void ZKMainWindow::createDockWidgets()
{
	m_documentDock = new QDockWidget(tr("文档窗口"), this);
	m_documentDock->setObjectName(QStringLiteral("zk.document.dock"));
	m_documentDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea | Qt::BottomDockWidgetArea);
	m_documentDock->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
	m_documentDock->setMinimumSize(280, 220);
	QSplitter* documentPanel = new QSplitter(Qt::Vertical, m_documentDock);
	documentPanel->setObjectName(QStringLiteral("zk.document.panel"));
	m_documentTree = new QTreeWidget(documentPanel);
	m_documentTree->setObjectName(QStringLiteral("zk.document.tree"));
    m_documentTree->setProperty("zkProjectTree",true);
    // Single-line rows share their height. Avoid measuring every expanded
    // sibling on the first scroll to the primary selection.
    m_documentTree->setUniformRowHeights(true);
	m_documentTree->setHeaderLabel(tr("文档结构"));
	QTreeWidgetItem* placeholderItem = new QTreeWidgetItem(QStringList() << tr("当前暂无文档"));
	m_documentTree->addTopLevelItem(placeholderItem);
	m_documentTree->setMinimumHeight(140);

	m_documentPropertyTable = new QTableWidget(0, 2, documentPanel);
	m_documentPropertyTable->setObjectName(QStringLiteral("zk.document.property_table"));
	m_documentPropertyTable->setHorizontalHeaderLabels(QStringList() << tr("属性") << tr("值"));
	m_documentPropertyTable->horizontalHeader()->setStretchLastSection(true);
	m_documentPropertyTable->verticalHeader()->setVisible(false);
	m_documentPropertyTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_documentPropertyTable->setSelectionMode(QAbstractItemView::NoSelection);
	m_documentPropertyTable->setFocusPolicy(Qt::NoFocus);
	m_documentPropertyTable->setMinimumHeight(80);
	documentPanel->setStretchFactor(0, 2);
	documentPanel->setStretchFactor(1, 1);
	m_agentPane=new AgentPane(documentPanel);
    m_agentPane->setVisible(QSettings("AiRoad","zCloud_V2026").value("chrome/workspace",0).toInt()==3);
    documentPanel->setStretchFactor(2,3);
    m_documentDock->setWidget(documentPanel);
    auto* panels=new QComboBox;
    panels->addItems({tr("属性"),tr("Agent"),tr("分屏")});
    panels->setCurrentIndex(m_agentPane->isHidden()?0:2);
    auto* title=new QWidget;
    auto* header=new QHBoxLayout(title);
    header->setContentsMargins(4,1,4,1);
    header->addWidget(new QLabel(tr("文档")));
    header->addStretch();
    header->addWidget(panels);
    auto* closePanel=new QToolButton;
    closePanel->setText("×");
    header->addWidget(closePanel);
    connect(closePanel,&QToolButton::clicked,m_documentDock,&QDockWidget::hide);
    m_documentDock->setTitleBarWidget(title);
    panels->setObjectName("zk.agent.mode");
    connect(panels,&QComboBox::currentIndexChanged,this,[this](int index){
        m_documentTree->setVisible(index!=1);
        m_documentPropertyTable->setVisible(index!=1);
        m_agentPane->setVisible(index!=0);
    });
	addDockWidget(Qt::RightDockWidgetArea, m_documentDock);

	m_sideDock = new QDockWidget(tr("侧边窗口"), this);
	m_sideDock->setObjectName(QStringLiteral("zk.side.dock"));
	m_sideDock->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
	m_sideDock->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable | QDockWidget::DockWidgetFloatable);
	QListWidget* sideList = new QListWidget(m_sideDock);
	sideList->setObjectName(QStringLiteral("zk.side.list"));
	sideList->addItem(tr("项目结构"));
	sideList->addItem(tr("图层管理"));
	sideList->addItem(tr("资源浏览"));
	sideList->addItems({tr("AI 识别结果"),tr("问题定位")});
    auto* side=new QSplitter(Qt::Vertical);
    side->addWidget(sideList);
    auto* filter=new QLineEdit;
    filter->setPlaceholderText(tr("名称 / 规范条款 / 变更批次"));
    side->addWidget(filter);
    auto* matches=new QListWidget;
    side->addWidget(matches);
    side->setStretchFactor(2,1);
    m_sideDock->setWidget(side);
    auto* model=m_renderViewService->scene();
    auto rebuild=[this,model,sideList,matches,filter] {
        if (m_isShuttingDown || !m_sideDock->isVisible()) return;
        matches->clear();
        const int index=sideList->currentRow();
        for (const auto& object:model->objects()) {
            const auto& attrs=object.attributes;
            auto clause=attrs.value("clause").toString();
            auto batch=attrs.value("batch").toString();
            auto ai=attrs.value("aiResult").toString();
            if ((index==3 && ai.isEmpty()) || (index==4 && clause.isEmpty())) continue;
            auto text=object.name+"  "+clause+" "+batch+" "+ai;
            if (index==1) text=QString::number(int(object.layer))+" · "+text;
            if (!text.contains(filter->text(),Qt::CaseInsensitive)) continue;
            auto* item=new QListWidgetItem(text.trimmed(),matches);
            item->setData(Qt::UserRole,object.id);
            item->setToolTip(attrs.value("limit").toString());
        }
    };
    auto* delay=new QTimer(side);
    delay->setSingleShot(true);
    connect(delay,&QTimer::timeout,this,rebuild);
    connect(model,&ZKRender::SceneModel::changed,side,[delay]{delay->start(180);});
    connect(m_sideDock,&QDockWidget::visibilityChanged,this,rebuild);
    connect(filter,&QLineEdit::textChanged,this,rebuild);
    connect(sideList,&QListWidget::currentRowChanged,this,rebuild);
    connect(matches,&QListWidget::itemClicked,this,[this,model](QListWidgetItem* item){
        auto id=item->data(Qt::UserRole).toString();
        model->select(id);
        if (model->selectedId()==id && m_fitSelection) m_fitSelection->trigger();
    });
	addDockWidget(Qt::LeftDockWidgetArea, m_sideDock);
}

void ZKMainWindow::restoreLayoutState()
{
	if (m_layoutRestored) 
	{
		return;
	}

	QSettings settings(QStringLiteral("AiRoad"), QStringLiteral("zCloud_V2026"));
	const QByteArray geometry = settings.value(QStringLiteral("mainWindow/geometry")).toByteArray();
	const QByteArray state = settings.value(QStringLiteral("mainWindow/state")).toByteArray();
	const bool restoredGeometry = !geometry.isEmpty() && restoreGeometry(geometry);
	bool restoredState = false;

	if (!state.isEmpty()) 
	{
		restoredState = restoreState(state);
	}

	if (!restoredState && !m_defaultMainWindowState.isEmpty()) 
	{
		restoreState(m_defaultMainWindowState);
	}

	m_layoutRestored = true;
	if (restoredGeometry || restoredState) 
	{
		setStatusText(tr("已恢复窗口布局"));
	}
	else 
	{
		setStatusText(tr("已使用默认窗口布局"));
	}
}

void ZKMainWindow::resetLayoutToDefault()
{
	if (!m_defaultMainWindowState.isEmpty()) 
	{
		restoreState(m_defaultMainWindowState);
	}
	showDocumentPanelPlaceholder();
	setStatusText(tr("已重置为默认布局"));
}

void ZKMainWindow::persistLayoutState() const
{
	QSettings settings(QStringLiteral("AiRoad"), QStringLiteral("zCloud_V2026"));
	if (m_chrome) m_chrome->saveLayout();
    settings.setValue(QStringLiteral("mainWindow/geometry"), saveGeometry());
	settings.setValue(QStringLiteral("mainWindow/state"), saveState());
	settings.sync();
}

void ZKMainWindow::applyFrameTheme(bool darkMode)
{
    if (m_line) m_line->setIcon(CadIcons::make(CadIcons::Line,darkMode));
    if (m_rectangle) m_rectangle->setIcon(CadIcons::make(CadIcons::RectangleShape,darkMode));
    if (m_circle) m_circle->setIcon(CadIcons::make(CadIcons::Circle,darkMode));
    if (m_threePoint) m_threePoint->setIcon(CadIcons::make(CadIcons::ThreePoint,darkMode));
    if (m_arcThrough) m_arcThrough->setIcon(CadIcons::make(CadIcons::ArcThrough,darkMode));
    if (m_arcCenter) m_arcCenter->setIcon(CadIcons::make(CadIcons::ArcCenter,darkMode));
    if (m_polyline) m_polyline->setIcon(CadIcons::make(CadIcons::Polyline,darkMode));
    if (m_snapToggle) m_snapToggle->setIcon(CadIcons::make(CadIcons::Snap,darkMode));
    if (m_snapSettings) m_snapSettings->setIcon(CadIcons::make(CadIcons::Settings,darkMode));
    if (m_ortho) m_ortho->setIcon(CadIcons::make(CadIcons::Ortho,darkMode));
    if (m_cadFinish) m_cadFinish->setIcon(CadIcons::make(CadIcons::Finish,darkMode));
    if (m_cadBack) m_cadBack->setIcon(CadIcons::make(CadIcons::Back,darkMode));
    if (m_cadCancel) m_cadCancel->setIcon(CadIcons::make(CadIcons::Cancel,darkMode));
    if (m_preview) m_preview->setIcon(CadIcons::make(CadIcons::Measure,darkMode));

	if (!ribbonBar()) 
	{
		return;
	}

	const auto t=ChromeTokens::forMode(darkMode);
    ribbonBar()->setWindowTitleTextColor(QColor(t.text));
    ribbonBar()->setWindowTitleBackgroundBrush(QBrush(QColor(t.bar)));
    m_workspace->setBackground(QBrush(QColor(t.canvas)));
    setStyleSheet(styleSheet()+QStringLiteral(
        "QDockWidget {background:%1;color:%2;}"
        "QToolBar#CompactTopBar,QToolBar#IntentBar {background:%3;border:1px solid %4;spacing:0px;}"
        "QToolBar#IntentBar QToolButton {color:%5;}"
        "QToolBar#CompactTopBar QToolButton {padding:1px;border-radius:1px;}")
        .arg(t.panel,t.text,t.bar,t.border,t.intent));
    ribbonBar()->update();
	if (windowButtonBar()) 
	{
		windowButtonBar()->update();
	}
}

void ZKMainWindow::setupConnections()
{
    m_snap=new CadSnapController(this);
	setupScenePanel();
	connect(m_actionNew, &QAction::triggered, this, [this]() {
		if (confirmProjectChange()) m_commandService->execute(QStringLiteral("new_project"));
	});

	connect(m_actionClose, &QAction::triggered, this, [this]() {
		if (confirmProjectChange()) m_commandService->execute(QStringLiteral("close_project"));
	});

	connect(m_actionExit, &QAction::triggered, this, [this]() {
		close();
	});

	connect(m_actionNewPlanViewport, &QAction::triggered, this, [this]() {
		createViewport(ZKViewportManager::ViewportType::Plan);
	});

	connect(m_actionNewSectionViewport, &QAction::triggered, this, [this]() {
		createViewport(ZKViewportManager::ViewportType::Section);
	});

	connect(m_actionNew3DViewport, &QAction::triggered, this, [this]() {
		createViewport(ZKViewportManager::ViewportType::View3D);
	});

	connect(m_actionCloseViewport, &QAction::triggered, this, [this]() {
		closeCurrentViewport();
	});

	connect(m_actionTileViewports, &QAction::triggered, this, [this]() {
		m_workspace->tileSubWindows();
		setStatusText(tr("已平铺全部视口"));
	});

	connect(m_actionCascadeViewports, &QAction::triggered, this, [this]() {
		m_workspace->cascadeSubWindows();
		setStatusText(tr("已层叠全部视口"));
	});

	connect(m_resetCamera, &QAction::triggered, this, [this] {
        auto* sub = currentRenderViewport();
        if (auto* view = sub ? qobject_cast<RenderViewWidget*>(sub->widget()) : nullptr)
            view->resetCamera();
    });
    auto active3D=[this]() -> RenderViewWidget* {
        auto* sub=currentRenderViewport();
        return sub ? qobject_cast<RenderViewWidget*>(sub->widget()) : nullptr;
    };
    auto step=[this,active3D](int delta) {
        if (auto* view=active3D()) {
            if (!view->stepView(delta)) setStatusText(delta<0 ? tr("已到最早视图") : tr("已到最新视图"));
            else setStatusText(delta<0 ? tr("已恢复上一视图") : tr("已恢复下一视图"));
            m_parallel->setChecked(view->isOrthographic());
        }
    };
    connect(m_previousView,&QAction::triggered,this,[step]{ step(-1); });
    connect(m_nextView,&QAction::triggered,this,[step]{ step(1); });
    connect(m_parallel,&QAction::triggered,this,[this,active3D](bool enabled) {
        auto* view=active3D();
        if (!view || !view->setOrthographic(enabled)) {
            m_parallel->setChecked(view && view->isOrthographic());
            setStatusText(tr("当前视口无法切换投影"));
        } else setStatusText(enabled ? tr("正交投影") : tr("透视投影"));
    });
    connect(m_windowZoom,&QAction::triggered,this,[active3D] {
        if (auto* view=active3D()) view->beginWindowZoom();
    });
    connect(m_selectionFilter,&QAction::triggered,this,[active3D] {
        if (auto* view=active3D()) view->configureSelectionFilter();
    });
    connect(m_fitSelection,&QAction::triggered,this,[this,active3D] {
        if (auto* view=active3D())
            setStatusText(view->fitSelection() ? tr("已定位选中对象") : tr("请先选择可见对象，或等待场景更新完成"));
    });
    connect(m_fitScene, &QAction::triggered, this, [this] {
        auto* sub = currentRenderViewport();
        if (auto* view = sub ? qobject_cast<RenderViewWidget*>(sub->widget()) : nullptr)
            if (!view->fitScene()) setStatusText(tr("暂无可见工程对象或场景正在更新"));
    });
    connect(m_actionSyncCamera, &QAction::triggered, this, [this]() {
        auto* sub=currentRenderViewport();
        auto* source=sub ? qobject_cast<RenderViewWidget*>(sub->widget()) : nullptr;
        if (!source) return;
        int copied=0;
        for (auto* other : m_workspace->subWindowList()) {
            if (other==sub) continue;
            auto* view=qobject_cast<RenderViewWidget*>(other->widget());
            if (view && view->copyCameraFrom(*source)) ++copied;
        }
        setStatusText(tr("已将当前相机复制到 %1 个三维视口").arg(copied));
	});

	connect(m_actionThemeLight,&QAction::triggered,this,[this]{ setTheme(false); });
    connect(m_actionThemeDark,&QAction::triggered,this,[this]{ setTheme(true); });
    connect(m_actionBackgroundBlack, &QAction::triggered, this, [this]() {
		applyActiveViewportBackgroundPreset(RenderBackgroundPreset::Black);
	});
	connect(m_actionBackgroundWhite, &QAction::triggered, this, [this]() {
		applyActiveViewportBackgroundPreset(RenderBackgroundPreset::White);
	});
	connect(m_actionBackgroundDeepBlueGray, &QAction::triggered, this, [this]() {
		applyActiveViewportBackgroundPreset(RenderBackgroundPreset::DeepBlueGray);
	});
	if (m_actionAtmosphereToggle) {
		connect(m_actionAtmosphereToggle, &QAction::toggled, this, [this](bool checked) {
			applyActiveViewportAtmosphereEnabled(checked);
		});
	}
	if (m_actionCloudToggle) {
		connect(m_actionCloudToggle, &QAction::toggled, this, [this](bool checked) {
			applyActiveViewportCloudEnabled(checked);
		});
	}
	if (m_actionQualityPerformance) {
		connect(m_actionQualityPerformance, &QAction::triggered, this, [this]() {
			applyActiveViewportQualityPreset(RenderQualityPreset::Performance);
		});
	}
	if (m_actionQualityBalanced) {
		connect(m_actionQualityBalanced, &QAction::triggered, this, [this]() {
			applyActiveViewportQualityPreset(RenderQualityPreset::Balanced);
		});
	}
	if (m_actionQualityQuality) {
		connect(m_actionQualityQuality, &QAction::triggered, this, [this]() {
			applyActiveViewportQualityPreset(RenderQualityPreset::Quality);
		});
	}
	if (m_actionResetLayout) {
		connect(m_actionResetLayout, &QAction::triggered, this, [this]() {
			resetLayoutToDefault();
		});
	}
	if (m_actionViewCubeLocaleZh) {
		connect(m_actionViewCubeLocaleZh, &QAction::triggered, this, [this]() {
			ViewCubeSettingsData settings = loadViewCubeSettings();
			settings.locale = QStringLiteral("zh-CN");
			saveViewCubeSettings(settings);
			int okCount = 0;
			for (auto it = m_renderViewIds.constBegin(); it != m_renderViewIds.constEnd(); ++it) {
				if (m_renderViewService && m_renderViewService->setViewCubeLocale(it.value(), QStringLiteral("zh-CN"))) {
					++okCount;
				}
			}
			setStatusText(okCount > 0 ? tr("ViewCube 已切换为中文") : tr("当前无可切换的 ViewCube"));
		});
	}
	if (m_actionViewCubeLocaleEn) {
		connect(m_actionViewCubeLocaleEn, &QAction::triggered, this, [this]() {
			ViewCubeSettingsData settings = loadViewCubeSettings();
			settings.locale = QStringLiteral("en");
			saveViewCubeSettings(settings);
			int okCount = 0;
			for (auto it = m_renderViewIds.constBegin(); it != m_renderViewIds.constEnd(); ++it) {
				if (m_renderViewService && m_renderViewService->setViewCubeLocale(it.value(), QStringLiteral("en"))) {
					++okCount;
				}
			}
			setStatusText(okCount > 0 ? tr("ViewCube has switched to English") : tr("当前无可切换的 ViewCube"));
		});
	}
	if (m_actionViewCubeModeText) {
		connect(m_actionViewCubeModeText, &QAction::triggered, this, [this]() {
			ViewCubeSettingsData settings = loadViewCubeSettings();
			settings.renderMode = QStringLiteral("text");
			saveViewCubeSettings(settings);
			int okCount = 0;
			for (auto it = m_renderViewIds.constBegin(); it != m_renderViewIds.constEnd(); ++it) {
				if (m_renderViewService && m_renderViewService->setViewCubeRenderMode(it.value(), QStringLiteral("text"))) {
					++okCount;
				}
			}
			setStatusText(okCount > 0 ? tr("ViewCube 已切换为文字渲染") : tr("当前无可切换的 ViewCube"));
		});
	}
	if (m_actionViewCubeModeMaterial) {
		connect(m_actionViewCubeModeMaterial, &QAction::triggered, this, [this]() {
			ViewCubeSettingsData settings = loadViewCubeSettings();
			settings.renderMode = QStringLiteral("material");
			saveViewCubeSettings(settings);
			int okCount = 0;
			for (auto it = m_renderViewIds.constBegin(); it != m_renderViewIds.constEnd(); ++it) {
				if (m_renderViewService && m_renderViewService->setViewCubeRenderMode(it.value(), QStringLiteral("material"))) {
					++okCount;
				}
			}
			setStatusText(okCount > 0 ? tr("ViewCube 已切换为材质渲染") : tr("ViewCube 材质渲染未就绪，已回退文字模式"));
		});
	}
	if (m_actionViewCubeSettings) {
		connect(m_actionViewCubeSettings, &QAction::triggered, this, [this]() {
			openViewCubeSettingsDialog();
		});
	}
	if (m_actionUiLangChinese) {
		connect(m_actionUiLangChinese, &QAction::triggered, this, [this]() {
			applyUiLanguage(QStringLiteral("zh-CN"), true);
		});
	}
	if (m_actionUiLangEnglish) {
		connect(m_actionUiLangEnglish, &QAction::triggered, this, [this]() {
			applyUiLanguage(QStringLiteral("en-US"), true);
		});
	}

	if (m_documentDock) {
		connect(m_documentDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
			setStatusText(visible ? tr("文档窗口已显示") : tr("文档窗口已隐藏"));
		});
		connect(m_documentDock, &QDockWidget::topLevelChanged, this, [this](bool floating) {
			setStatusText(floating ? tr("文档窗口已切换为浮动") : tr("文档窗口已停靠"));
		});
	}

	connect(m_projectDocuments, &ZKApp::DocumentManager::documentCreated, this, [this](ZKApp::ZKDocument* doc) {
		// 不在这里再 close：替换工程时 documentClosed 已关光视口，避免二次清空造成长时间“中央区全空 + 无反馈”。
		m_default3DViewportPending = true;
		setProjectName(doc->name());
		setStatusText(tr("已创建工程，正在初始化三维视口…"));
		updateDocumentPanelForProject(doc->name(), doc->id());
		bindDocumentSignals(doc);
		refreshCommandState();
		// 推迟到下一事件循环再创建：先让本帧完成 Ribbon/状态栏/MDI 布局刷新，再卡 OpenGL 首建。
		const QPointer<ZKMainWindow> me(this);
		QTimer::singleShot(0, this, [this, me, project = QPointer<ZKApp::ZKDocument>(doc)]() {
			if (!me || !project || m_projectDocuments->currentProject() != project) {
				return;
			}
			m_default3DViewportPending = false;
			if (!m_projectDocuments->hasActiveProject()) {
				return;
			}
			QApplication::setOverrideCursor(Qt::WaitCursor);
			struct WaitCursorGuard {
				~WaitCursorGuard()
				{
					QApplication::restoreOverrideCursor();
				}
			} cursorGuard;
			(void)cursorGuard;
			createViewport(ZKViewportManager::ViewportType::View3D);
		});
	});

	connect(m_projectDocuments, &ZKApp::DocumentManager::documentActivated, this, [this](ZKApp::ZKDocument* doc) {
        if (m_snap) m_snap->invalidate();
		if (!doc) {
			m_default3DViewportPending = false;
			setProjectName(tr("未创建"));
			setStatusText(tr("无激活工程"));
			showDocumentPanelPlaceholder();
			bindDocumentSignals(nullptr);
			refreshCommandState();
			return;
		}
		setProjectName(doc->name());
		updateDocumentPanelForProject(doc->name(), doc->id());
		bindDocumentSignals(doc);
		if (m_default3DViewportPending) {
			// 与 newDocument 同一拍内发出时，用合并文案，避免把“正在初始化视口”刷成“当前工程”后用户无任何加载提示
			setStatusText(tr("当前工程: %1 — 正在打开默认三维视口…").arg(doc->id()));
		} else {
			setStatusText(tr("当前工程: %1").arg(doc->id()));
		}
		refreshCommandState();
	});

	connect(m_projectDocuments, &ZKApp::DocumentManager::documentClosed, this, [this](const QString& docId) {
        if (m_snap) m_snap->invalidate();
		closeAllViewports();
		m_renderViewService->scene()->clear();
		bindDocumentSignals(nullptr);
		setStatusText(tr("工程已关闭: %1").arg(docId));
		showDocumentPanelPlaceholder();
		refreshCommandState();
	});

	connect(m_workspace, &QMdiArea::subWindowActivated, this, [this](QMdiSubWindow* active) {
        if (m_snap) m_snap->viewportActivated(active ? active->widget() : nullptr);
		if (m_isShuttingDown) return;
        for (auto* sub : m_workspace->subWindowList()) {
            if (sub==active) continue;
            if (auto* view=qobject_cast<RenderViewWidget*>(sub->widget()))
                view->cancelPendingSelection();
        }
		configureWorkspaceTabBar();
		refreshCommandState();
	});
	auto selectViewport = [this](QTreeWidgetItem* item, int) {
		const QString id = item ? item->data(0, Qt::UserRole).toString() : QString();
		if (id.isEmpty()) return;
		for (auto* sub : m_workspace->subWindowList()) {
			if (m_viewportManager.viewportInfo(sub).id != id) continue;
			if (sub->isMinimized()) sub->showNormal();
			m_workspace->setActiveSubWindow(sub);
			break;
		}
	};
	connect(m_documentTree, &QTreeWidget::itemClicked, this, selectViewport);
	connect(m_documentTree, &QTreeWidget::itemActivated, this, selectViewport);

	bindDocumentSignals(nullptr);
}

void ZKMainWindow::configureWorkspaceTabBar()
{
	if (!m_workspace) {
		return;
	}
	QTabBar* tabBar = m_workspace->findChild<QTabBar*>();
	if (!tabBar) {
		return;
	}
	tabBar->setExpanding(false);
	tabBar->setUsesScrollButtons(true);
	tabBar->setElideMode(Qt::ElideRight);
	tabBar->setMovable(true);
	tabBar->setTabsClosable(true);
}

void ZKMainWindow::refreshDocumentContextUi()
{
	if (!m_modeLabel) {
		return;
	}
	ZKApp::ZKDocument* d = m_projectDocuments->currentProject();
    if (m_agentPane && !m_isShuttingDown)
        m_agentPane->setContext(d?d->id():QString(),d?d->name():tr("未打开工程"),
                                m_renderViewService->scene()->selectedIds().size());
    if (!m_save) return;
	m_save->setEnabled(d != nullptr);
	m_saveAs->setEnabled(d != nullptr);
	m_undo->setEnabled(d && d->canUndo());
	m_redo->setEnabled(d && d->canRedo());
	if (!d) {
		m_modeLabel->setText(tr("模式: 无工程"));
		return;
	}
	m_modeLabel->setText(d->isDirty() ? tr("模式: 已修改") : tr("模式: 编辑"));
}

void ZKMainWindow::bindDocumentSignals(ZKApp::ZKDocument* doc)
{
	if (m_documentChangeConn) {
		disconnect(m_documentChangeConn);
		m_documentChangeConn = {};
	}
	if (!doc) {
		refreshDocumentContextUi();
		return;
	}
	m_documentChangeConn = connect(doc, &ZKApp::ZKDocument::changed, this, &ZKMainWindow::refreshDocumentContextUi);
	refreshDocumentContextUi();
}

void ZKMainWindow::refreshCommandState()
{
	if (m_isShuttingDown) {
		return;
	}
	const bool hasDoc = m_projectDocuments->hasActiveProject();
	const bool hasAnyViewport = m_viewportManager.hasViewport();
	const bool hasActiveViewport = currentViewport() != nullptr;
	if (m_actionClose) {
		m_actionClose->setEnabled(hasDoc);
	}
	if (m_actionNewPlanViewport) {
		m_actionNewPlanViewport->setEnabled(hasDoc);
	}
	if (m_actionNewSectionViewport) {
		m_actionNewSectionViewport->setEnabled(hasDoc);
	}
	if (m_actionNew3DViewport) {
		m_actionNew3DViewport->setEnabled(hasDoc);
	}
	if (m_actionCloseViewport) {
		m_actionCloseViewport->setEnabled(hasDoc && hasActiveViewport);
	}
	if (m_actionTileViewports) {
		m_actionTileViewports->setEnabled(hasDoc && hasAnyViewport);
	}
	if (m_actionCascadeViewports) {
		m_actionCascadeViewports->setEnabled(hasDoc && hasAnyViewport);
	}
	if (m_actionSyncCamera) {
		m_actionSyncCamera->setEnabled(hasDoc && currentRenderViewport() && m_renderViewIds.size()>1);
	}
	syncViewportUi();
}

QMdiSubWindow* ZKMainWindow::currentViewport() const
{
	if (m_isShuttingDown || !m_projectDocuments->hasActiveProject()) return nullptr;
	auto* sub = ZKViewportInput::current(m_workspace);
	return m_viewportManager.hasActiveViewport(sub) ? sub : nullptr;
}

QMdiSubWindow* ZKMainWindow::currentRenderViewport() const
{
	auto* sub = currentViewport();
	if (!sub || !m_renderViewService) return nullptr;
	const auto id = m_renderViewIds.value(sub);
	return !id.isEmpty() && m_renderViewService->widget(id) == sub->widget() ? sub : nullptr;
}

void ZKMainWindow::setHostHooks(ViewObserver observer, std::function<bool()> beforeClose)
{
    m_viewObserver = std::move(observer);
    m_beforeClose = std::move(beforeClose);
    if (m_viewObserver) syncViewportUi();
}

void ZKMainWindow::syncViewportUi()
{
	auto* sub = currentViewport();
	const auto info = m_viewportManager.viewportInfo(sub);
	const auto title = sub ? QStringLiteral("%1 (%2)").arg(info.name, info.id) : tr("无");
	m_viewportLabel->setText(tr("当前视口: %1").arg(title));
	if (sub) highlightActiveViewportInDocumentTree(sub);
	else if (m_documentTree->currentItem() &&
	         !m_documentTree->currentItem()->data(0, Qt::UserRole).toString().isEmpty())
		m_documentTree->setCurrentItem(nullptr);
	if (m_documentPropertyTable->rowCount() >= 2) {
		m_documentPropertyTable->setRowCount(3);
		m_documentPropertyTable->setItem(2, 0, new QTableWidgetItem(tr("当前视口")));
		m_documentPropertyTable->setItem(2, 1, new QTableWidgetItem(title));
	}

	showSceneProperties();
	auto* target = currentRenderViewport();
	m_sceneExample->setEnabled(target && m_renderViewService->scene()->objects().isEmpty());
	auto* view = target ? qobject_cast<RenderViewWidget*>(target->widget()) : nullptr;
	syncIntent();
    if (m_viewObserver) m_viewObserver(m_renderViewIds.value(target), view);
    m_resetCamera->setEnabled(view != nullptr);
    m_fitScene->setEnabled(view != nullptr);
    m_previousView->setEnabled(view!=nullptr);
    m_nextView->setEnabled(view!=nullptr);
    m_bookmarks->setEnabled(view!=nullptr);
    m_parallel->setEnabled(view != nullptr);
    m_parallel->setChecked(view && view->isOrthographic());
    m_windowZoom->setEnabled(view != nullptr);
    m_fitSelection->setEnabled(view != nullptr);
    m_selectionFilter->setEnabled(view != nullptr);
    m_snapToggle->setEnabled(view != nullptr);
    m_snapSettings->setEnabled(view != nullptr);
    m_preview->setEnabled(view != nullptr);
    m_line->setEnabled(view != nullptr);
    m_rectangle->setEnabled(view != nullptr);
    m_circle->setEnabled(view != nullptr);
    m_threePoint->setEnabled(view != nullptr);
    m_arcThrough->setEnabled(view != nullptr);
    m_arcCenter->setEnabled(view != nullptr);
    m_polyline->setEnabled(view != nullptr);
    m_ortho->setEnabled(view != nullptr);
    if (m_snap) m_snap->syncControls();
    if (m_actionSyncCamera) m_actionSyncCamera->setEnabled(view && m_renderViewIds.size()>1);
    if (auto* views=findChild<QMenu*>("zk.menu.standard_views")) views->setEnabled(view!=nullptr);
    const auto preset = m_backgrounds.value(target, RenderBackgroundPreset::Black);
	for (auto* action : m_viewportBackgroundGroup->actions()) action->setEnabled(view != nullptr);
    for (auto id:{"zk.menu.backgrounds","zk.menu.quality"})
        if (auto* menu=findChild<QMenu*>(id)) menu->setEnabled(view!=nullptr);
	m_actionBackgroundBlack->setChecked(view && preset == RenderBackgroundPreset::Black);
	m_actionBackgroundWhite->setChecked(view && preset == RenderBackgroundPreset::White);
	m_actionBackgroundDeepBlueGray->setChecked(view && preset == RenderBackgroundPreset::DeepBlueGray);
	const auto syncLayer = [view](QAction* action, ZKRender::SceneLayer layer) {
		const QSignalBlocker block(action);
		const bool available = view && view->hasLayerContent(layer);
		action->setEnabled(available);
		action->setChecked(available && view->isLayerVisible(layer));
	};
	syncLayer(m_actionAtmosphereToggle, ZKRender::SceneLayer::Atmosphere);
	syncLayer(m_actionCloudToggle, ZKRender::SceneLayer::Clouds);
	m_qualityPresetGroup->setEnabled(view!=nullptr);
    const auto quality = view ? view->quality() : RenderQualityPreset::Automatic;
    m_actionQualityAuto->setChecked(view && quality==RenderQualityPreset::Automatic);
    m_actionQualityPerformance->setChecked(view && quality==RenderQualityPreset::Performance);
    m_actionQualityBalanced->setChecked(view && quality==RenderQualityPreset::Balanced);
    m_actionQualityQuality->setChecked(view && quality==RenderQualityPreset::Quality);
    m_actionQualityUltra->setChecked(view && quality==RenderQualityPreset::Ultra);
    const QStringList labels{tr("低"),tr("中"),tr("高"),tr("超高")};
    m_actionQualityAuto->setToolTip(view ? tr("%1，推荐%2，实际采样 %3×")
        .arg(view->deviceName(),labels.at(int(view->recommendation()))).arg(view->sampleCount()) : tr("自动推荐"));
}

void ZKMainWindow::applyActiveViewportBackgroundPreset(RenderBackgroundPreset preset)
{
	if (!m_workspace || !m_renderViewService) {
		return;
	}
	QMdiSubWindow* target = currentRenderViewport();
	if (!target) {
		setStatusText(tr("当前视口不支持背景预设"));
		return;
	}
	const QString renderViewId = m_renderViewIds.value(target);
	if (m_renderViewService->setBackgroundPreset(renderViewId, preset)) {
		m_backgrounds.insert(target, preset);
		syncViewportUi();
		switch (preset) {
		case RenderBackgroundPreset::White:
			setStatusText(tr("已设置视口背景: 白色"));
			break;
		case RenderBackgroundPreset::DeepBlueGray:
			setStatusText(tr("已设置视口背景: 深蓝灰"));
			break;
		case RenderBackgroundPreset::Black:
		default:
			setStatusText(tr("已设置视口背景: 黑色"));
			break;
		}
	}
	else {
		syncViewportUi();
		setStatusText(tr("视口背景设置失败"));
	}
}

void ZKMainWindow::applyActiveViewportAtmosphereEnabled(bool enabled)
{
	if (!m_workspace || !m_renderViewService) {
		return;
	}
	QMdiSubWindow* target = currentRenderViewport();
	if (!target) {
		setStatusText(tr("当前视口不支持大气背景"));
		return;
	}
	const QString renderViewId = m_renderViewIds.value(target);
	if (m_renderViewService->setAtmosphereEnabled(renderViewId, enabled)) {
		setStatusText(enabled ? tr("已开启大气背景") : tr("已关闭大气背景"));
	}
	else {
		syncViewportUi();
		setStatusText(tr("大气背景设置失败"));
	}
}

void ZKMainWindow::applyActiveViewportCloudEnabled(bool enabled)
{
	if (!m_workspace || !m_renderViewService) {
		return;
	}
	QMdiSubWindow* target = currentRenderViewport();
	if (!target) {
		setStatusText(tr("当前视口不支持体积云"));
		return;
	}
	const QString renderViewId = m_renderViewIds.value(target);
	if (m_renderViewService->setCloudEnabled(renderViewId, enabled)) {
		setStatusText(enabled ? tr("已开启体积云") : tr("已关闭体积云"));
	}
	else {
		syncViewportUi();
		setStatusText(tr("体积云设置失败"));
	}
}

void ZKMainWindow::applyActiveViewportQualityPreset(RenderQualityPreset preset)
{
	if (!m_workspace || !m_renderViewService) {
		return;
	}
	QMdiSubWindow* target = currentRenderViewport();
	if (!target) {
		setStatusText(tr("当前视口不支持质量档"));
		return;
	}
	const QString renderViewId = m_renderViewIds.value(target);
	if (m_renderViewService->setRenderQualityPreset(renderViewId, preset)) {
        auto* view = qobject_cast<RenderViewWidget*>(target->widget());
        const QStringList labels{tr("低"),tr("中"),tr("高"),tr("超高")};
        auto effective = preset==RenderQualityPreset::Automatic ? view->recommendation() : preset;
        setStatusText(tr("当前质量 %1，实际采样 %2×，采样率可在显卡设置中调整")
            .arg(labels.at(int(effective))).arg(view->sampleCount()));
    } else setStatusText(tr("质量档设置失败"));
    refreshCommandState();
}

void ZKMainWindow::openViewCubeSettingsDialog()
{
    auto settings = loadViewCubeSettings();
    if (!ViewCubeSettingsDialog::edit(this, settings, property("zk.fluentDialogs").toBool()))
        return;
	saveViewCubeSettings(settings);
	applyViewCubeSettingsToAllRenderViews();
	setStatusText(tr("ViewCube 设置已应用"));
}

void ZKMainWindow::applyViewCubeSettingsToAllRenderViews()
{
	if (!m_renderViewService) {
		return;
	}
	for (auto it = m_renderViewIds.constBegin(); it != m_renderViewIds.constEnd(); ++it) {
		QWidget* widget = m_renderViewService->widget(it.value());
		RenderViewWidget* renderView = qobject_cast<RenderViewWidget*>(widget);
		if (renderView) {
			applyViewCubeSettingsToRenderView(renderView);
		}
	}
}

void ZKMainWindow::populateBookmarks()
{
    m_bookmarks->clear();
    auto* doc=m_projectDocuments->currentProject();
    auto* sub=currentRenderViewport();
    QPointer<RenderViewWidget> view=sub ? qobject_cast<RenderViewWidget*>(sub->widget()) : nullptr;
    if (!doc || !view) return;
    const auto key=QStringLiteral("navigation/bookmarks/")+doc->projectId().toUtf8().toHex();
    QSettings prefs("AiRoad","zCloud_V2026");
    const auto bytes=prefs.value(key).toByteArray();
    const auto json=QJsonDocument::fromJson(bytes);
    if (!bytes.isEmpty() && !json.isObject()) {
        m_bookmarks->addAction(tr("书签数据无法读取"))->setEnabled(false);
        return;
    }
    const auto entries=json.object();
    auto save=[this,key,bytes](const QJsonObject& next) {
        QSettings store("AiRoad","zCloud_V2026");
        store.sync();
        if (store.value(key).toByteArray()!=bytes) {
            setStatusText(tr("书签已变更，请重新打开菜单"));
            return;
        }
        store.setValue(key,QJsonDocument(next).toJson(QJsonDocument::Compact));
        store.sync();
        setStatusText(store.status()==QSettings::NoError ? tr("已更新本机工程书签") : tr("书签保存失败"));
    };
    auto* add=m_bookmarks->addAction(tr("保存当前视图…"));
    add->setObjectName("zk.bookmark.add");
    connect(add,&QAction::triggered,this,[this,view,entries,save] {
        if (!view) return;
        const auto pose=view->viewState();
        if (pose.isEmpty()) return;
        const auto title=QInputDialog::getText(this,tr("保存当前视图"),tr("书签名称")).trimmed();
        if (title.isEmpty()) return;
        if (entries.contains(title) && QMessageBox::question(this,tr("同名书签"),
            tr("覆盖已有书签“%1”？").arg(title),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
        auto next=entries;
        next.insert(title,pose);
        save(next);
    });
    if (entries.isEmpty()) return;
    auto* rename=m_bookmarks->addMenu(tr("重命名"));
    auto* remove=m_bookmarks->addMenu(tr("删除"));
    m_bookmarks->addSeparator();
    for (const auto& title:entries.keys()) {
        const auto label=QString(title).replace("&","&&");
        const auto pose=entries.value(title).toObject();
        connect(m_bookmarks->addAction(label),&QAction::triggered,this,[this,view,pose] {
            if (!view || !view->restoreView(pose)) { setStatusText(tr("无法恢复该书签")); return; }
            m_parallel->setChecked(view->isOrthographic());
            setStatusText(tr("已恢复书签视图"));
        });
        connect(rename->addAction(label),&QAction::triggered,this,[this,title,entries,save] {
            auto name=QInputDialog::getText(this,tr("重命名"),tr("书签名称"),QLineEdit::Normal,title).trimmed();
            if (name.isEmpty() || name==title) return;
            if (entries.contains(name)) { setStatusText(tr("该名称已存在")); return; }
            auto next=entries;
            next.insert(name,next.take(title));
            save(next);
        });
        connect(remove->addAction(label),&QAction::triggered,this,[this,title,entries,save] {
            if (QMessageBox::question(this,tr("删除书签"),tr("删除“%1”？").arg(title),
                QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) return;
            auto next=entries;
            next.remove(title);
            save(next);
        });
    }
}

void ZKMainWindow::configureMouseNavigation()
{
    QSettings prefs("AiRoad","zCloud_V2026");
    QDialog dialog(this);
    dialog.setWindowTitle(tr("鼠标导航设置"));
    auto* form=new QFormLayout(&dialog);
    auto* style=new QComboBox(&dialog);
    // Never reuse the retired chord preset's ID for a different gesture.
    style->addItem(tr("CAD"),1);
    style->addItem(tr("Revit"),3);
    style->setCurrentIndex(prefs.value("navigation/style",1).toInt()==3 ? 1 : 0);
    form->addRow(tr("操作方式"),style);
    auto* hint=new QLabel(&dialog);
    auto explain=[this,hint](int index) {
        const auto orbit=index==1 ? tr("优先绕选中对象旋转，未选择时绕视图中心旋转")
                                  : tr("优先绕光标命中点旋转，未命中时绕视图中心旋转");
        hint->setText(orbit+tr("\nShift + 中键旋转，中键平移，双击中键全景显示"
                               "\n左键单击选择，滚轮缩放，右键拖动缩放"));
    };
    explain(style->currentIndex());
    connect(style,&QComboBox::currentIndexChanged,&dialog,explain);
    form->addRow(hint);
    auto* speed=new QDoubleSpinBox(&dialog);
    speed->setRange(.25,3.);
    speed->setSingleStep(.25);
    speed->setSuffix(QStringLiteral(" ×"));
    speed->setValue(prefs.value("navigation/speed",1.).toDouble());
    form->addRow(tr("滚轮灵敏度"),speed);
    auto* reverse=new QCheckBox(tr("反转滚轮缩放方向"),&dialog);
    reverse->setChecked(prefs.value("navigation/reverse",false).toBool());
    form->addRow(reverse);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);
    form->addRow(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if (dialog.exec()!=QDialog::Accepted) return;
    prefs.setValue("navigation/style",style->currentData().toInt());
    prefs.setValue("navigation/speed",speed->value());
    prefs.setValue("navigation/reverse",reverse->isChecked());
    prefs.sync();
    for (auto* sub:m_workspace->subWindowList())
        if (auto* view=qobject_cast<RenderViewWidget*>(sub->widget()))
            view->setMouseNavigation(style->currentData().toInt(),reverse->isChecked(),speed->value());
    setStatusText(prefs.status()==QSettings::NoError ? tr("鼠标设置已应用") : tr("已应用，未能保存到本机"));
}

static QSettings viewCubeSettingsStore();

void ZKMainWindow::applyViewCubeSettingsToRenderView(RenderViewWidget* view)
{
    if (!view) {
		return;
	}
	const ViewCubeSettingsData settings = loadViewCubeSettings();
    QSettings prefs("AiRoad","zCloud_V2026");
    view->setMouseNavigation(prefs.value("navigation/style",1).toInt(),
                             prefs.value("navigation/reverse",false).toBool(),
                             prefs.value("navigation/speed",1.).toDouble());
    (void)view->setViewCubeLocale(settings.locale);
    (void)view->setViewCubeRenderMode(settings.renderMode);
    ZKRender::ViewCubeOptions options;
    options.corner=settings.screenPosition;
    options.sizePercent=settings.sizeAuto ? 0 : settings.sizePercent;
    options.inactiveOpacity=settings.inactiveOpacity;
    options.snap=settings.dragCaptureNearest;
    options.fit=settings.clickZoomToFit;
    options.upright=settings.keepSceneUpright;
    options.compass=settings.showCompassBelow;
    options.compassHoverOnly=settings.compassHoverOnly;
    options.showFrame=settings.showUcsMenu;

    auto store=viewCubeSettingsStore();
    const auto prefix=view->property("zk.navigation.scope").toString();
    const auto homeKey=prefix+"home";
    const auto frameKey=prefix+"frame";
    const auto rotationKey=prefix+"rotation";
    options.homeState=QJsonDocument::fromJson(store.value(homeKey).toByteArray()).object();
    options.frameNames=QStringList{QStringLiteral("WCS")};
    const auto rotation=store.value(rotationKey).value<QQuaternion>();
    if (store.contains(rotationKey) && qAbs(rotation.length()-1.f)<.001f) {
        options.frameNames.append(QStringLiteral("UCS"));
        if (store.value(frameKey).toString()=="UCS") {
            options.frameName="UCS";
            options.frameRotation=rotation.normalized();
        }
    }
    const QPointer<RenderViewWidget> target(view);
    const QPointer<ZKMainWindow> owner(this);
    auto refresh=[target,owner] {
        if (owner && target) owner->applyViewCubeSettingsToRenderView(target);
    };
    options.saveHome=[target,owner,homeKey,refresh](bool save) {
        if (!target || !owner) return;
        auto prefs=viewCubeSettingsStore();
        if (save) {
            const auto state=target->viewState();
            if (state.isEmpty()) return;
            prefs.setValue(homeKey,QJsonDocument(state).toJson(QJsonDocument::Compact));
        } else prefs.remove(homeKey);
        prefs.sync();
        if (prefs.status()!=QSettings::NoError) {
            owner->setStatusText(tr("主视图保存失败"));
            return;
        }
        refresh();
        owner->setStatusText(save ? tr("当前视图已设为主视图") : tr("已恢复默认主视图"));
    };
    options.projectionChanged=[target,owner](bool parallel) {
        if (!owner || !target) return;
        auto* sub=owner->currentRenderViewport();
        if (sub && sub->widget()==target.data()) owner->m_parallel->setChecked(parallel);
    };
    options.parallel=[target]{return target && target->isOrthographic();};
    options.setParallel=[target,owner](bool enabled) {
        if (!target || !owner) return;
        if (!target->setOrthographic(enabled)) owner->setStatusText(tr("当前视口无法切换投影"));
        owner->m_parallel->setChecked(target->isOrthographic());
    };
    options.setCompass=[owner](bool enabled) {
        if (!owner) return;
        auto data=owner->loadViewCubeSettings();
        data.showCompassBelow=enabled;
        owner->saveViewCubeSettings(data);
        owner->applyViewCubeSettingsToAllRenderViews();
    };
    options.settings=[owner]{ if (owner) owner->openViewCubeSettingsDialog(); };
    options.requestFrame=[frameKey,refresh](const QString& name) {
        auto prefs=viewCubeSettingsStore();
        prefs.setValue(frameKey,name);
        prefs.sync();
        refresh();
    };
    options.defineFrame=[rotationKey,frameKey,refresh](QQuaternion q) {
        if (!(qAbs(q.length()-1.f)<.001f)) return;
        auto prefs=viewCubeSettingsStore();
        prefs.setValue(rotationKey,QVariant::fromValue(q.normalized()));
        prefs.setValue(frameKey,"UCS");
        prefs.sync();
        refresh();
    };
    view->configureViewCube(options);
}

// Allow a private settings file for isolated, cross-process UI tests.
static QSettings viewCubeSettingsStore()
{
    const QString file=qApp->property("zk.viewcube.settingsFile").toString();
    if (!file.isEmpty()) return QSettings(file,QSettings::IniFormat);
    return QSettings(QStringLiteral("AiRoad"),QStringLiteral("zCloud_V2026"));
}

ViewCubeSettingsData ZKMainWindow::loadViewCubeSettings() const
{
	auto settingsStore=viewCubeSettingsStore();
	ViewCubeSettingsData settings;
	settings.screenPosition = settingsStore.value(QStringLiteral("viewcube/screenPosition"), settings.screenPosition).toString();
	settings.sizeAuto = settingsStore.value(QStringLiteral("viewcube/sizeAuto"), settings.sizeAuto).toBool();
	settings.sizePercent = settingsStore.value(QStringLiteral("viewcube/sizePercent"), settings.sizePercent).toInt();
	settings.inactiveOpacity = settingsStore.value(QStringLiteral("viewcube/inactiveOpacity"), settings.inactiveOpacity).toFloat();
	settings.showUcsMenu = settingsStore.value(QStringLiteral("viewcube/showUcsMenu"), settings.showUcsMenu).toBool();
	settings.dragCaptureNearest = settingsStore.value(QStringLiteral("viewcube/dragCaptureNearest"), settings.dragCaptureNearest).toBool();
	settings.clickZoomToFit = settingsStore.value(QStringLiteral("viewcube/clickZoomToFit"), settings.clickZoomToFit).toBool();
	settings.clickUseViewportContext = settingsStore.value(QStringLiteral("viewcube/clickUseViewportContext"), settings.clickUseViewportContext).toBool();
	settings.clickAlignUcs = settingsStore.value(QStringLiteral("viewcube/clickAlignUcs"), settings.clickAlignUcs).toBool();
	settings.keepSceneUpright = settingsStore.value(QStringLiteral("viewcube/keepSceneUpright"), settings.keepSceneUpright).toBool();
	settings.compassHoverOnly = settingsStore.value("viewcube/compassHoverOnly",false).toBool();
	settings.showCompassBelow = settingsStore.value(QStringLiteral("viewcube/showCompassBelow"), settings.showCompassBelow).toBool();
    settings.locale = settingsStore.value(QStringLiteral("viewcube/locale"), settings.locale).toString();
    settings.renderMode = settingsStore.value(QStringLiteral("viewcube/renderMode"), settings.renderMode).toString();
	return settings;
}

void ZKMainWindow::saveViewCubeSettings(const ViewCubeSettingsData& settings) const
{
	auto settingsStore=viewCubeSettingsStore();
	settingsStore.setValue(QStringLiteral("viewcube/screenPosition"), settings.screenPosition);
	settingsStore.setValue(QStringLiteral("viewcube/sizeAuto"), settings.sizeAuto);
	settingsStore.setValue(QStringLiteral("viewcube/sizePercent"), settings.sizePercent);
	settingsStore.setValue(QStringLiteral("viewcube/inactiveOpacity"), settings.inactiveOpacity);
	settingsStore.setValue(QStringLiteral("viewcube/showUcsMenu"), settings.showUcsMenu);
	settingsStore.setValue(QStringLiteral("viewcube/dragCaptureNearest"), settings.dragCaptureNearest);
	settingsStore.setValue(QStringLiteral("viewcube/clickZoomToFit"), settings.clickZoomToFit);
	settingsStore.setValue(QStringLiteral("viewcube/clickUseViewportContext"), settings.clickUseViewportContext);
	settingsStore.setValue(QStringLiteral("viewcube/clickAlignUcs"), settings.clickAlignUcs);
	settingsStore.setValue(QStringLiteral("viewcube/keepSceneUpright"), settings.keepSceneUpright);
	settingsStore.setValue("viewcube/compassHoverOnly",settings.compassHoverOnly);
	settingsStore.setValue(QStringLiteral("viewcube/showCompassBelow"), settings.showCompassBelow);
    settingsStore.setValue(QStringLiteral("viewcube/locale"), settings.locale);
    settingsStore.setValue(QStringLiteral("viewcube/renderMode"), settings.renderMode);
	settingsStore.sync();
}

void ZKMainWindow::createViewport(ZKViewportManager::ViewportType type)
{
	if (!m_projectDocuments->hasActiveProject()) {
		setStatusText(tr("请先新建工程，再创建视口"));
		return;
	}

	QWidget* page = nullptr;
	const QString viewportName = QStringLiteral("%1视口").arg(ZKViewportManager::typeName(type));
	QString renderViewId;
	if (type == ZKViewportManager::ViewportType::View3D) {
		if (m_renderViewService) {
			renderViewId = m_renderViewService->create();
			page = m_renderViewService->widget(renderViewId);
		}
		if (!page) {
			setStatusText(tr("无法创建三维视口，请检查 Vulkan 设备和渲染日志"));
			return;
		}
	} else {
		page = new QWidget();
	}
	page->setAttribute(Qt::WA_DeleteOnClose);
	if (type != ZKViewportManager::ViewportType::View3D) {
		page->setStyleSheet(QStringLiteral("background-color:#1f1f1f;"));
	}

	if (type != ZKViewportManager::ViewportType::View3D) {
		QVBoxLayout* layout = new QVBoxLayout(page);
		QLabel* title = new QLabel(tr("M2 视口占位"), page);
		title->setStyleSheet("color:#f0f0f0;font-size:16px;");
		QLabel* viewportLabel = new QLabel(tr("Viewport Type: %1").arg(ZKViewportManager::typeName(type)), page);
		viewportLabel->setStyleSheet("color:#8fd3ff;font-size:12px;");
		layout->addStretch();
		layout->addWidget(title, 0, Qt::AlignCenter);
		layout->addWidget(viewportLabel, 0, Qt::AlignCenter);
		layout->addStretch();
	}

	QMdiSubWindow* subWindow = m_workspace->addSubWindow(page);
	const ZKViewportManager::ViewportInfo info = m_viewportManager.registerViewport(subWindow, type, viewportName);
	subWindow->setWindowTitle(QStringLiteral("%1-%2").arg(info.name, info.id));
	subWindow->resize(960, 600);
	subWindow->setAttribute(Qt::WA_DeleteOnClose);
	if (!renderViewId.isEmpty()) {
		m_renderViewIds.insert(subWindow, renderViewId);
		m_renderViewService->resize(renderViewId, subWindow->size());
		if (RenderViewWidget* renderViewWidget = qobject_cast<RenderViewWidget*>(page)) {
			const auto* document=m_projectDocuments->currentProject();
            const auto project=document ? document->projectId() : QStringLiteral("standalone");
            // The host has no persistent viewport GUID. Assign the first free
            // 3D slot in this project; plan/section windows do not consume one.
            const auto root=QStringLiteral("navigation/viewcube/%1/")
                .arg(QString::fromLatin1(project.toUtf8().toHex()));
            int slot=1;
            const auto occupied=[&](const QString& key) {
                for (auto* pane:m_workspace->subWindowList())
                    if (pane->widget() && pane->widget()->property("zk.navigation.scope").toString()==key)
                        return true;
                return false;
            };
            while (occupied(root+QString::number(slot)+"/")) ++slot;
            renderViewWidget->setProperty("zk.navigation.scope",root+QString::number(slot)+"/");
            renderViewWidget->installInputEventFilter(new ZKViewportInput(subWindow));
            m_snap->attach(renderViewWidget);
			applyViewCubeSettingsToRenderView(renderViewWidget);
		}
	}
	connect(subWindow, &QObject::destroyed, this, [this, subWindow, viewportId = info.id]() {
		if (m_isShuttingDown) return;
		m_backgrounds.remove(subWindow);
		if (m_renderViewIds.contains(subWindow) && m_renderViewService) {
			const QString renderViewId = m_renderViewIds.take(subWindow);
			m_renderViewService->dispose(renderViewId);
		}
		// A deferred deletion from the previous project may reuse the same display ID.
		if (!m_viewportManager.unregisterViewport(subWindow)) return;
		if (m_documentTree) {
			for (int i = 0; i < m_documentTree->topLevelItemCount(); ++i) {
				QTreeWidgetItem* root = m_documentTree->topLevelItem(i);
				if (!root) {
					continue;
				}
				QList<QTreeWidgetItem*> stack;
				stack.append(root);
				while (!stack.isEmpty()) {
					QTreeWidgetItem* item = stack.takeLast();
					for (int childIndex = item->childCount() - 1; childIndex >= 0; --childIndex) {
						QTreeWidgetItem* child = item->child(childIndex);
						if (child && child->data(0, Qt::UserRole).toString() == viewportId) {
							delete item->takeChild(childIndex);
						}
						else if (child) {
							stack.append(child);
						}
					}
				}
			}
		}
		refreshCommandState();
	});
	subWindow->showMaximized();
	page->show();
	if (!renderViewId.isEmpty() && m_renderViewService) {
		m_renderViewService->show(renderViewId);
	}
	m_workspace->setActiveSubWindow(subWindow);
	if (m_documentTree) {
		QTreeWidgetItem* viewportRoot = nullptr;
		for (int i = 0; i < m_documentTree->topLevelItemCount() && !viewportRoot; ++i) {
			QTreeWidgetItem* root = m_documentTree->topLevelItem(i);
			if (!root) {
				continue;
			}
			for (int childIndex = 0; childIndex < root->childCount(); ++childIndex) {
				QTreeWidgetItem* child = root->child(childIndex);
				if (child && child->text(0) == tr("视口列表")) {
					viewportRoot = child;
					break;
				}
			}
		}
		if (viewportRoot) {
			for (int childIndex = viewportRoot->childCount() - 1; childIndex >= 0; --childIndex) {
				QTreeWidgetItem* child = viewportRoot->child(childIndex);
				if (child && child->data(0, Qt::UserRole).toString().isEmpty() && child->text(0) == tr("暂无视口")) {
					delete viewportRoot->takeChild(childIndex);
				}
			}
			QTreeWidgetItem* item = new QTreeWidgetItem(QStringList() << QStringLiteral("%1 (%2)").arg(info.name, info.id));
			item->setData(0, Qt::UserRole, info.id);
			viewportRoot->addChild(item);
			viewportRoot->setExpanded(true);
			if (renderScene()->selectedIds().isEmpty()) m_documentTree->setCurrentItem(item);
		}
	}
	refreshCommandState();
	setStatusText(tr("已创建%1(%2)").arg(info.name, info.id));
}

void ZKMainWindow::closeCurrentViewport()
{
	if (QMdiSubWindow* sub = currentViewport()) {
		sub->close();
		setStatusText(tr("当前视口已关闭"));
	}
	else {
		setStatusText(tr("当前无可关闭视口"));
	}
}

void ZKMainWindow::closeAllViewports()
{
	m_backgrounds.clear();
	m_workspace->closeAllSubWindows();
	m_viewportManager.clear();
}

void ZKMainWindow::updateDocumentPanelForProject(const QString& projectName, const QString& projectId)
{
	if (m_documentTree) {
		m_sceneItems.clear();
		m_dirtyItems.clear();
		m_fullTreeSync = true;
		m_documentTree->clear();
		QTreeWidgetItem* root = new QTreeWidgetItem(QStringList() << QStringLiteral("%1 (%2)").arg(projectName, projectId));
		QTreeWidgetItem* viewportRoot = new QTreeWidgetItem(QStringList() << tr("视口列表"));
		root->addChild(viewportRoot);
		viewportRoot->addChild(new QTreeWidgetItem(QStringList() << tr("暂无视口")));
		root->addChild(new QTreeWidgetItem(QStringList() << tr("工程资源")));
		auto* scene = new QTreeWidgetItem(root, QStringList{tr("场景对象")});
		scene->setData(0, Qt::UserRole + 3, true);
		scene->setExpanded(true);
		root->setExpanded(true);
		viewportRoot->setExpanded(true);
		m_documentTree->addTopLevelItem(root);
	}
	if (m_documentPropertyTable) {
		m_documentPropertyTable->setRowCount(2);
		m_documentPropertyTable->setItem(0, 0, new QTableWidgetItem(tr("工程名")));
		m_documentPropertyTable->setItem(0, 1, new QTableWidgetItem(projectName));
		m_documentPropertyTable->setItem(1, 0, new QTableWidgetItem(tr("工程ID")));
		m_documentPropertyTable->setItem(1, 1, new QTableWidgetItem(projectId));
	}
	syncScenePanel();
}

void ZKMainWindow::showDocumentPanelPlaceholder()
{
	if (m_documentTree) {
		m_sceneItems.clear();
		m_dirtyItems.clear();
		m_fullTreeSync = true;
		m_documentTree->clear();
		m_documentTree->addTopLevelItem(new QTreeWidgetItem(QStringList() << tr("当前暂无文档")));
	}
	if (m_documentPropertyTable) {
		m_documentPropertyTable->clearContents();
		m_documentPropertyTable->setRowCount(0);
	}
}

void ZKMainWindow::highlightActiveViewportInDocumentTree(QMdiSubWindow* subWindow)
{
	if (!m_documentTree || !subWindow) {
		return;
	}
	const auto selected = m_renderViewService->scene()->selectedId();
	if (auto* item = m_sceneItems.value(selected)) {
		m_documentTree->setCurrentItem(item,0,QItemSelectionModel::NoUpdate);
		return;
	}
	const ZKViewportManager::ViewportInfo info = m_viewportManager.viewportInfo(subWindow);
	if (info.id.isEmpty()) {
		return;
	}
	for (int i = 0; i < m_documentTree->topLevelItemCount(); ++i) {
		QTreeWidgetItem* root = m_documentTree->topLevelItem(i);
		if (!root) {
			continue;
		}
		QList<QTreeWidgetItem*> stack;
		stack.append(root);
		while (!stack.isEmpty()) {
			QTreeWidgetItem* item = stack.takeLast();
			if (item->data(0, Qt::UserRole + 3).toBool()) continue;
			const bool match = selected.isEmpty()
				? item->data(0, Qt::UserRole).toString() == info.id
				: item->data(0, Qt::UserRole + 1).toString() == selected;
			if (match) {
				m_documentTree->setCurrentItem(item);
				return;
			}
			for (int childIndex = 0; childIndex < item->childCount(); ++childIndex) {
				stack.append(item->child(childIndex));
			}
		}
	}
}

void ZKMainWindow::closeEvent(QCloseEvent* event)
{
	if (!confirmProjectChange()) { event->ignore(); return; }
    if (m_beforeClose && !m_beforeClose()) { event->ignore(); return; }
	persistLayoutState();
	ZKRibbonMainWindow::closeEvent(event);
}

bool ZKMainWindow::confirmProjectChange()
{
	auto* doc = m_projectDocuments->currentProject();
	if (!doc || !doc->isDirty()) return true;
	auto answer = QMessageBox::question(this,tr("工程已修改"),tr("是否保存当前工程的修改？"),
		QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
	return answer == QMessageBox::Discard || (answer == QMessageBox::Save && saveCurrentProject(false));
}

bool ZKMainWindow::saveCurrentProject(bool saveAs)
{
	auto* doc = m_projectDocuments->currentProject();
	if (!doc) return false;
	auto path = doc->filePath();
    auto format = ZKApp::ProjectFormat::Automatic;
	if (saveAs || path.isEmpty()) {
		const auto indexed = tr("索引工程 v2 (*.zkproj)");
        const auto legacy = tr("兼容工程 JSON v1 (*.zkproj)");
        QFileDialog dialog(this,tr("保存工程"),path);
        dialog.setNameFilters({tr("工程文件（自动） (*.zkproj)"),indexed,legacy});
		dialog.setAcceptMode(QFileDialog::AcceptSave);
		dialog.setDefaultSuffix("zkproj");
		if (!dialog.exec()) return false;
		path = dialog.selectedFiles().value(0);
        if (dialog.selectedNameFilter()==indexed) format = ZKApp::ProjectFormat::IndexedV2;
        if (dialog.selectedNameFilter()==legacy) format = ZKApp::ProjectFormat::JsonV1;
	}
	QString error;
	if (!m_projectDocuments->saveProjectAs(path,format,&error)) {
		QMessageBox::warning(this,tr("保存失败"),error);
		return false;
	}
	setStatusText(tr("已保存 %1").arg(path));
	return true;
}


void ZKMainWindow::setTheme(bool dark)
{
    const auto forced=chromeOverride("themeMode",{"Dark","Light"});
    if (!forced.isEmpty()) dark=forced=="Dark";
    if (!ZKRes::applyTheme(dark?ZKRes::ThemeMode::Dark:ZKRes::ThemeMode::Light)) {
        if (m_chrome->isDark()) m_actionThemeDark->setChecked(true);
        else m_actionThemeLight->setChecked(true);
        setStatusText(tr("主题切换失败"));
        return;
    }
    setRibbonTheme(dark?ZKRibbonTheme::RibbonThemeDark2:ZKRibbonTheme::RibbonThemeOffice2021Blue);
    if (property("zk.fluentDialogs").toBool() || property("zk.fluentIcons").toBool())
        ZKThemeManager::syncHostTheme(dark);
    applyFrameTheme(dark);
    m_chrome->applyTheme(dark);
    m_actionThemeDark->setChecked(dark);
    m_actionThemeLight->setChecked(!dark);
    if (forced.isEmpty()) QSettings("AiRoad","zCloud_V2026").setValue("chrome/themeMode",dark?"Dark":"Light");
}

void ZKMainWindow::syncIntent()
{
    if (!m_chrome || m_isShuttingDown) return;
    auto* sub=currentRenderViewport();
    auto* view=sub?sub->widget():nullptr;
    m_chrome->setViewport(view);
    auto* model=m_renderViewService->scene();
    auto* project=m_projectDocuments->currentProject();
    m_agentPane->setContext(project?project->id():QString(),project?project->name():tr("未打开工程"),model->selectedIds().size());
    if (!view) return;
    auto it=model->objects().constFind(model->selectedId());
    auto kind=SelectionKind::None;
    if (it!=model->objects().cend()) {
        kind=it->primitive==ZKRender::Primitive::Polyline?SelectionKind::Route:SelectionKind::Component;
        auto* doc=m_projectDocuments->currentProject();
        if (doc) {
            const auto object=doc->scene().objects.constFind(it->id);
            if (object!=doc->scene().objects.cend()) {
                if (object->type=="pipe") kind=SelectionKind::Pipe;
                if (object->type=="pier") kind=SelectionKind::Pier;
                if (object->attributes.contains("clause")) kind=SelectionKind::Issue;
            }
        }
    }
    QPoint pos=view->mapFromGlobal(QCursor::pos());
    if (!view->rect().contains(pos)) pos=view->rect().center();
    m_chrome->setContextSelection(kind,QRect(pos,QSize(1,1)));
}

void ZKMainWindow::previewRename()
{
    QPointer<ZKApp::ZKDocument> doc=m_projectDocuments->currentProject();
    auto* model=m_renderViewService->scene();
    const auto ids=model->selectedIds();
    if (!doc || ids.isEmpty()) {
        setStatusText(tr("请先选择工程构件"));
        return;
    }
    const auto prefix=QInputDialog::getText(this,tr("批量重命名"),tr("在选中构件名称前添加")).trimmed();
    if (prefix.isEmpty() || !doc || doc!=m_projectDocuments->currentProject() || ids!=model->selectedIds()) return;
    ZKApp::ProjectEdit plan;
    QDialog preview(this);
    preview.setWindowTitle(tr("待确认变更 · %1 个构件").arg(ids.size()));
    auto* layout=new QVBoxLayout(&preview);
    auto* diff=new QTreeWidget;
    diff->setHeaderLabels({tr("对象 ID"),tr("原名称"),tr("新名称")});
    layout->addWidget(diff);
    for (const auto& id:ids) {
        const auto it=doc->scene().objects.constFind(id);
        if (it==doc->scene().objects.cend()) {
            setStatusText(tr("选区包含非工程对象，已中止"));
            return;
        }
        auto next=*it;
        next.name.prepend(prefix);
        plan.update(next);
        auto* row=new QTreeWidgetItem(diff,{id,it->name,next.name});
        row->setForeground(2,QColor(ChromeTokens::forMode(palette().window().color().lightness()<128).modified));
    }
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    layout->addWidget(new QLabel(tr("确认后可使用一次撤销回滚整批变更")));
    layout->addWidget(buttons);
    connect(buttons,&QDialogButtonBox::accepted,&preview,&QDialog::accept);
    connect(buttons,&QDialogButtonBox::rejected,&preview,&QDialog::reject);
    connect(doc,&ZKApp::ZKDocument::sceneChanged,&preview,&QDialog::reject);
    preview.resize(620,360);
    auto* tasks=m_documentDock->findChild<QTreeWidget*>("zk.agent.tasks");
    auto* task=new QTreeWidgetItem(tasks,{tr("批量重命名 · 待确认")});
    new QTreeWidgetItem(task,{tr("读取选区 · %1 个构件").arg(ids.size())});
    new QTreeWidgetItem(task,{tr("校验对象 ID · 前缀 %1").arg(prefix)});
    task->setExpanded(true);
    if (!preview.exec() || !doc || doc!=m_projectDocuments->currentProject() || ids!=model->selectedIds()) {
        task->setText(0,tr("批量重命名 · 已取消"));
        return;
    }
    QString error;
    const bool committed=doc->commit(plan,&error);
    task->setText(0,committed?tr("批量重命名 · 已提交"):tr("批量重命名 · 失败"));
    new QTreeWidgetItem(task,{committed?tr("ProjectEdit · 已提交到文档历史"):error});
    if (!committed) QMessageBox::warning(this,tr("提交失败"),error);
    else setStatusText(tr("已更新 %1 个构件").arg(ids.size()));
}
