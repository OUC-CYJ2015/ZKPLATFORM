#pragma once
#include "ChromeActions_p.h"
#include "WorkspacePanels_p.h"
#include "ClassicChrome_p.h"
#include "RibbonIcons_p.h"
#include <QMenu>
#include "CadIcons_p.h"
#include <ZKRibbonQuickAccessBar.h>
#include <QMdiArea>
#include <QTabBar>
#include <QTableWidget>
#include <QHeaderView>
#include <optional>
#include <QDockWidget>
#include <QSplitter>
#include <QTreeWidget>
#include <ZKRibbonBar.h>
#include <ZKRibbonButtonGroupWidget.h>

enum class UiStyle { Classic, ModernIntent };

class TopChromeHost final : public QObject {
    QMainWindow* window;
    ZKRibbonBar* ribbon;
    ActionRegistry registry;
    QSettings prefs{"AiRoad","zCloud_V2026"};
    QString forced=chromeOverride("uiStyle",{"Classic","ModernIntent"});
    QString fixedPin=chromeOverride("ribbonPinned",{"true","false"});
    bool pinned=false;
    UiStyle mode=UiStyle::ModernIntent;
    QToolButton *classic,*modern,*pin;
    QToolBar *compact,*drafting,*rail;
    ToolSets* tools;
    AgentPane* agent;
    QLineEdit* command;
    QAction* toolButtonAction;
    bool showTools=true;
    void syncTools() {
        const bool smart=mode==UiStyle::ModernIntent;
        toolButtonAction->setVisible(smart);
        rail->setVisible(smart && showTools);
    }
    QAction *compactAction,*pinAction;
    QPointer<QWidget> viewport;
    QPointer<QToolBar> micro;
    QTimer idle;
    SelectionKind kind=SelectionKind::None;
    QRect anchor;
    int workspace=0;
    bool dark=true;
    std::optional<bool> appliedSmart;
    void polishChrome() {
        const bool classicMode=mode==UiStyle::Classic;
        const auto t=ClassicChrome::palette(dark);
        const auto base=ChromeTokens::forMode(dark);
        tools->applyTheme(base);
        agent->applyTheme(base);
        command->setStyleSheet(QStringLiteral("QLineEdit {background:%1;color:%2;border:1px solid %3;"
            "padding:2px 7px;}QLineEdit:focus {border-color:%4;}").arg(t.frame,t.text,t.field,t.accent));
        ribbon->setStyleSheet(classicMode?t.ribbon():QStringLiteral(
            "ZKRibbonBar,ZKRibbonTabBar,ZKRibbonButtonGroupWidget,ZKRibbonQuickAccessBar {background:%1;color:%2;}"
            "ZKRibbonTabBar::tab {color:%2;padding:4px 7px;}"
            "ZKRibbonTabBar::tab:selected {border-bottom:2px solid %3;}"
            "ZKRibbonBar QToolButton:checked {background:%4;color:%3;}"
            "ZKRibbonBar QToolButton:hover {border:1px solid %3;}"
            "QToolButton#agentOpen {color:%3;border:1px solid %5;padding:3px 6px;}")
            .arg(base.bar,base.text,base.intent,base.panel,base.border));
        for (auto* dock:window->findChildren<QDockWidget*>(QString(),Qt::FindDirectChildrenOnly))
            if (dock->objectName()=="zk.document.dock" || dock->objectName()=="zk.side.dock")
                dock->setStyleSheet(classicMode?t.dock():QString());
        if (auto* area=window->findChild<QMdiArea*>("zk_workspace"))
            if (auto* tabs=area->findChild<QTabBar*>(QString(),Qt::FindDirectChildrenOnly))
                tabs->setStyleSheet(classicMode?t.tabs():QString());
        if (auto* table=window->findChild<QTableWidget*>("zk.document.property_table")) {
            auto* rows=table->verticalHeader();
            if (classicMode) rows->setDefaultSectionSize(qMax(22,table->fontMetrics().height()+5));
            else rows->resetDefaultSectionSize();
        }
        window->statusBar()->setStyleSheet(classicMode?
            QStringLiteral("QStatusBar {background:%1;color:%2;border-top:1px solid %3;}QStatusBar::item {border:0;}"
                           "QStatusBar QToolBar {background:%1;border:0;spacing:1px;}"
                           "QStatusBar QToolButton {border:1px solid %3;padding:2px 4px;}"
                           "QStatusBar QToolButton:hover {background:%4;}"
                           "QStatusBar QToolButton:checked {background:%5;border-color:%6;}")
                .arg(t.frame,t.text,t.edge,t.hover,t.field,t.accent):QString());
        ribbon->setWindowTitleBackgroundBrush(QBrush(QColor(classicMode?t.frame:base.bar)));
        ribbon->setWindowTitleTextColor(QColor(classicMode?t.text:base.text));
    }

    void positionBar() {
        if (!micro || !viewport || kind==SelectionKind::None || mode==UiStyle::Classic) return;
        micro->adjustSize();
        const auto size=micro->size();
        if (viewport->width()<size.width()+8 || viewport->height()<size.height()+8) return micro->hide();
        int y=anchor.bottom()+14;
        if (y+size.height()>viewport->height()-4) y=anchor.top()-size.height()-14;
        micro->move(qBound(4,anchor.left(),viewport->width()-size.width()-4),
                    qBound(4,y,viewport->height()-size.height()-4));
        micro->show();
        micro->raise();
    }
    bool eventFilter(QObject* obj,QEvent* e) override {
        if (viewport && micro && (obj==viewport || obj==viewport->windowHandle() ||
            (qobject_cast<QWindow*>(obj) && viewport->windowHandle() &&
             viewport->windowHandle()->isAncestorOf(static_cast<QWindow*>(obj))))) {
            if (e->type()==QEvent::Wheel || e->type()==QEvent::Resize ||
                (e->type()==QEvent::MouseMove && static_cast<QMouseEvent*>(e)->buttons())) {
                micro->hide();
                idle.start(140);
            }
        }
        return false;
    }
    void apply() {
        QPointer<QWidget> focus=QApplication::focusWidget();
        const bool smart=mode==UiStyle::ModernIntent;
        if (!appliedSmart || *appliedSmart!=smart) {
            ribbon->setRibbonStyle(smart?ZKRibbonBar::RibbonStyleCompactTwoRow:ZKRibbonBar::RibbonStyleLooseTwoRow);
            ribbon->setTitleBarHeight(smart?40:30,false);
            ribbon->setTabBarHeight(smart?32:26,false);
            ribbon->setEnableShowPanelTitle(!smart);
            ribbon->setPanelTitleHeight(16);
            ribbon->setCategoryHeight(smart?80:74);
            if (!appliedSmart && !smart)
                if (auto* page=ribbon->categoryByObjectName("zk.ribbon.cad")) ribbon->raiseCategory(page);
            appliedSmart=smart;
            polishChrome();
        }
        classic->setChecked(!smart);
        modern->setChecked(smart);
        pinAction->setVisible(smart);
        pin->setChecked(pinned);
        compactAction->setVisible(smart);
        drafting->setVisible(!smart);
        command->setVisible(!smart);
        syncTools();
        if (ribbon->isMinimumMode()!=(smart && !pinned)) ribbon->setMinimumMode(smart && !pinned);
        if (micro) micro->hide();
        if (smart) positionBar();
        if (focus && focus->isVisible()) focus->setFocus(Qt::OtherFocusReason);
    }
public:
    TopChromeHost(QMainWindow* w,ZKRibbonBar* r,AgentPane* pane):QObject(w),window(w),ribbon(r),registry(w),agent(pane) {
        const bool upgrade=!prefs.contains("chrome/uiStyle") && prefs.contains("mainWindow/state");
        mode=(forced.isEmpty()?prefs.value("chrome/uiStyle",upgrade?"Classic":"ModernIntent").toString():forced)
             =="Classic"?UiStyle::Classic:UiStyle::ModernIntent;
        pinned=fixedPin.isEmpty()?prefs.value("chrome/ribbonPinned",false).toBool():fixedPin=="true";
        r->setTabDoubleClickToMinimumMode(false);
        auto* group=r->activeRightButtonGroup();
        auto* spaces=new QComboBox;
        spaces->addItems({"建模","审图","算量校核","AI 批处理"});
        group->addWidget(spaces);
        workspace=qBound(0,prefs.value("chrome/workspace",0).toInt(),3);
        spaces->setCurrentIndex(workspace);
        rail=new QToolBar(tr("绘图工具集"),w);
        rail->setObjectName("zk.modern.tools");
        rail->setMovable(false);
        rail->setFloatable(false);
        rail->setContextMenuPolicy(Qt::PreventContextMenu);
        tools=new ToolSets(registry);
        rail->addWidget(tools);
        w->addToolBar(Qt::LeftToolBarArea,rail);
        rail->toggleViewAction()->setVisible(false);
        showTools=prefs.value("chrome/showTools",true).toBool();
        const auto defaults=w->saveState();
        auto layoutKey="chrome/layout/"+QString::number(workspace);
        if (prefs.contains(layoutKey)) w->restoreState(prefs.value(layoutKey).toByteArray());
        connect(spaces,&QComboBox::currentIndexChanged,this,[this,defaults](int index){
            prefs.setValue("chrome/layout/"+QString::number(workspace),window->saveState());
            workspace=index;
            prefs.setValue("chrome/workspace",index);
            const auto key="chrome/layout/"+QString::number(index);
            window->restoreState(prefs.value(key,defaults).toByteArray());
            syncTools();
            if (!prefs.contains(key)) {
                if (auto* side=window->findChild<QDockWidget*>("zk.side.dock")) side->setVisible(index==1 || index==2);
                if (auto* panel=window->findChild<QDockWidget*>("zk.document.dock")) panel->show();
            }
            if (auto* modeBox=window->findChild<QComboBox*>("zk.agent.mode"))
                modeBox->setCurrentIndex(index==3?2:0);
        });
        auto button=[group](QString text){
            auto* b=new QToolButton;
            b->setText(text);
            b->setFocusPolicy(Qt::NoFocus);
            b->setCheckable(true);
            group->addWidget(b);
            return b;
        };
        auto* toggle=button(tr("工具"));
        toolButtonAction=group->actions().last();
        toggle->setChecked(showTools);
        connect(toggle,&QToolButton::clicked,this,[this](bool checked){
            showTools=checked;
            prefs.setValue("chrome/showTools",checked);
            syncTools();
        });
        auto* quick=r->activeQuickAccessBar();
        quick->setIconSize({18,18});
        quick->setToolButtonStyle(Qt::ToolButtonIconOnly);
        for (auto id:{"new_project","open_project","save_project","undo","redo"})
            if (auto* a=registry.get(id)) quick->addAction(a);
        auto* more=new QToolButton;
        more->setObjectName("zk.project.more");
        more->setArrowType(Qt::DownArrow);
        more->setToolTip(tr("更多工程命令"));
        more->setAccessibleName(more->toolTip());
        more->setPopupMode(QToolButton::InstantPopup);
        auto* menu=new QMenu(more);
        for (auto id:{"save_as","close_project","exit"})
            if (auto* action=registry.get(id)) menu->addAction(action);
        more->setMenu(menu);
        quick->addWidget(more);
        command=new QLineEdit;
        command->setObjectName("zk.classic.command");
        command->setPlaceholderText(tr("›  输入命令或关键词"));
        command->setClearButtonEnabled(true);
        auto* escape=new QShortcut(QKeySequence(Qt::Key_Escape),command);
        escape->setContext(Qt::WidgetShortcut);
        connect(escape,&QShortcut::activated,this,[this]{
            command->clear();
            if (viewport) viewport->setFocus();
            else command->clearFocus();
        });
        command->setMinimumWidth(70);
        command->setMaximumWidth(360);
        w->statusBar()->addWidget(command,2);
        connect(command,&QLineEdit::returnPressed,this,[this]{
            const auto query=command->text().trimmed();
            command->clear();
            command->clearFocus();
            CommandRouter::search(window,registry,query);
        });
        drafting=new QToolBar;
        drafting->setObjectName("zk.classic.drafting");
        drafting->setIconSize({16,16});
        drafting->setMovable(false);
        for (auto id:{"cad_ortho","snap_toggle","snap_settings","cad_preview"})
            if (auto* a=registry.get(id)) drafting->addAction(a);
        w->statusBar()->addPermanentWidget(drafting);
        compact=new QToolBar;
        compact->setObjectName("CompactTopBar");
        compact->setIconSize({18,18});
        compact->setFixedWidth(348);
        for (auto id:{"cad_line","cad_polyline","cad_rectangle","cad_circle","cad_threepoint","cad_arcthrough",
                     "cad_arccenter","snap_toggle","snap_settings","cad_ortho","cad_preview","cad_finish","cad_back","cad_cancel"})
            if (auto* a=registry.get(id)) compact->addAction(a);
        compactAction=group->addWidget(compact);
        auto* search=button("Ctrl+K");
        search->setCheckable(false);
        auto* shortcut=new QShortcut(QKeySequence("Ctrl+K"),w);
        connect(shortcut,&QShortcut::activated,search,&QToolButton::click);
        connect(search,&QToolButton::clicked,this,[this]{ CommandRouter::search(window,registry); });
        auto* openAgent=button("Agent");
        openAgent->setObjectName("agentOpen");
        openAgent->setCheckable(false);
        openAgent->setToolTip(tr("打开智能体对话  Ctrl+Alt+I"));
        connect(new QShortcut(QKeySequence("Ctrl+Alt+I"),w),&QShortcut::activated,openAgent,&QToolButton::click);
        connect(openAgent,&QToolButton::clicked,this,[this]{
            auto* dock=window->findChild<QDockWidget*>("zk.document.dock");
            dock->show();
            dock->raise();
            dock->findChild<QComboBox*>("zk.agent.mode")->setCurrentIndex(1);
            agent->focusComposer();
        });
        pin=button("钉住");
        pinAction=group->actions().last();
        classic=button("经典");
        modern=button("智能");
        classic->setEnabled(forced.isEmpty());
        modern->setEnabled(forced.isEmpty());
        pin->setEnabled(fixedPin.isEmpty());
        connect(pin,&QToolButton::clicked,this,&TopChromeHost::setRibbonPinned);
        connect(classic,&QToolButton::clicked,this,[this]{setStyle(UiStyle::Classic);});
        connect(modern,&QToolButton::clicked,this,[this]{setStyle(UiStyle::ModernIntent);});
        connect(new QShortcut(QKeySequence("Ctrl+Alt+M"),w),&QShortcut::activated,this,[this]{
            setStyle(mode==UiStyle::Classic?UiStyle::ModernIntent:UiStyle::Classic);
        });
        idle.setSingleShot(true);
        connect(&idle,&QTimer::timeout,this,&TopChromeHost::positionBar);
        qApp->installEventFilter(this);
        apply();
        if (!upgrade && !prefs.contains("chrome/uiStyle"))
            prefs.setValue("chrome/uiStyle","ModernIntent");
        if (upgrade) {
            prefs.setValue("chrome/uiStyle","Classic");
            if (forced.isEmpty()) w->statusBar()->showMessage("Ctrl+Alt+M 切换智能风格，释放 80px 视口",10000);
        }
    }
    bool isDark() const { return dark; }
    bool isClassic() const { return mode==UiStyle::Classic; }
    void applyTheme(bool darkMode) {
        dark=darkMode;
        auto icon=[this](const QString& id,CadIcons::Shape shape) {
            if (auto* a=registry.get(id)) a->setIcon(CadIcons::make(shape,dark));
        };
        icon("new_project",CadIcons::NewFile);
        icon("open_project",CadIcons::Folder);
        icon("save_project",CadIcons::Save);
        icon("undo",CadIcons::Undo);
        icon("redo",CadIcons::Redo);
        icon("previous_view",CadIcons::Undo);
        icon("next_view",CadIcons::Redo);
        using Shape=RibbonIcons::Shape;
        const std::pair<const char*,Shape> actions[]={
            {"save_as",Shape::SaveAs},{"close_project",Shape::Close},{"exit",Shape::Exit},
            {"new_plan_viewport",Shape::Plan},{"new_section_viewport",Shape::Section},
            {"new_3d_viewport",Shape::Cube},{"scene_example",Shape::Example},
            {"close_viewport",Shape::Close},{"tile_viewports",Shape::Tile},
            {"cascade_viewports",Shape::Cascade},{"sync_camera",Shape::Sync},
            {"reset_camera",Shape::Target},{"fit_scene",Shape::Fit},{"zoom_window",Shape::Zoom},
            {"fit_selection",Shape::Target},{"selection_filter",Shape::Filter},
            {"mouse_navigation",Shape::Mouse},{"orthographic",Shape::Parallel},
            {"theme_light",Shape::Sun},{"theme_dark",Shape::Moon},
            {"atmosphere_toggle",Shape::Sky},{"cloud_toggle",Shape::Cloud},
            {"graphics_settings",Shape::Graphics},{"path_plan",Shape::Translate},{"batch",Shape::Rename}
        };
        for (auto [id,shape]:actions)
            if (auto* a=registry.get(id)) a->setIcon(RibbonIcons::make(shape,dark));
        const std::pair<const char*,Shape> menus[]={
            {"zk.menu.standard_views",Shape::Plan},{"zk.menu.viewcube",Shape::Cube},
            {"zk.menu.bookmarks",Shape::Bookmark},{"zk.menu.backgrounds",Shape::Background},
            {"zk.menu.quality",Shape::Quality}
        };
        for (auto [id,shape]:menus)
            if (auto* menu=window->findChild<QMenu*>(id)) menu->setIcon(RibbonIcons::make(shape,dark));
        polishChrome();
    }
    void saveLayout() {
        prefs.setValue("chrome/layout/"+QString::number(workspace),window->saveState());
    }
    void setStyle(UiStyle value) {
        if (!forced.isEmpty()) return;
        mode=value;
        prefs.setValue("chrome/uiStyle",mode==UiStyle::Classic?"Classic":"ModernIntent");
        apply();
    }
    void setRibbonPinned(bool value) {
        if (!fixedPin.isEmpty()) return;
        pinned=value;
        prefs.setValue("chrome/ribbonPinned",value);
        apply();
    }
    void setViewport(QWidget* view) {
        if (viewport==view) return;
        idle.stop();
        delete micro.data();
        viewport=view;
        kind=SelectionKind::None;
        if (!view) return;
        micro=new QToolBar(view);
        micro->setObjectName("IntentBar");
        micro->setAttribute(Qt::WA_DontCreateNativeAncestors);
        micro->setAttribute(Qt::WA_NativeWindow);
        micro->hide();
    }
    void setContextSelection(SelectionKind value,const QRect& rect) {
        if (!micro) return;
        anchor=rect;
        if (kind!=value) {
            kind=value;
            micro->clear();
            for (const auto& cmd:registry.commands)
                if (cmd.action && (cmd.contextMask & int(kind))) micro->addAction(cmd.action);
        }
        micro->hide();
        if (kind!=SelectionKind::None) idle.start(70);
    }
};
