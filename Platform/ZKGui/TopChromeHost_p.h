#pragma once
#include "ChromeActions_p.h"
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
    QToolBar* compact;
    QAction *compactAction,*pinAction;
    QPointer<QWidget> viewport;
    QPointer<QToolBar> micro;
    QTimer idle;
    SelectionKind kind=SelectionKind::None;
    QRect anchor;
    int workspace=0;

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
        classic->setChecked(!smart);
        modern->setChecked(smart);
        pinAction->setVisible(smart);
        pin->setChecked(pinned);
        compactAction->setVisible(smart);
        if (ribbon->isMinimumMode()!=(smart && !pinned)) ribbon->setMinimumMode(smart && !pinned);
        if (micro) micro->hide();
        if (smart) positionBar();
        if (focus && focus->isVisible()) focus->setFocus(Qt::OtherFocusReason);
    }
public:
    TopChromeHost(QMainWindow* w,ZKRibbonBar* r):QObject(w),window(w),ribbon(r),registry(w) {
        const bool upgrade=!prefs.contains("chrome/uiStyle") && prefs.contains("mainWindow/state");
        mode=(forced.isEmpty()?prefs.value("chrome/uiStyle",upgrade?"Classic":"ModernIntent").toString():forced)
             =="Classic"?UiStyle::Classic:UiStyle::ModernIntent;
        pinned=fixedPin.isEmpty()?prefs.value("chrome/ribbonPinned",false).toBool():fixedPin=="true";
        r->setRibbonStyle(ZKRibbonBar::RibbonStyleCompactTwoRow);
        r->setTitleBarHeight(40);
        r->setCategoryHeight(80);
        r->setTabDoubleClickToMinimumMode(false);
        auto* group=r->activeRightButtonGroup();
        auto* spaces=new QComboBox;
        spaces->addItems({"建模","审图","算量校核","AI 批处理"});
        group->addWidget(spaces);
        workspace=qBound(0,prefs.value("chrome/workspace",0).toInt(),3);
        spaces->setCurrentIndex(workspace);
        const auto defaults=w->saveState();
        auto layoutKey="chrome/layout/"+QString::number(workspace);
        if (prefs.contains(layoutKey)) w->restoreState(prefs.value(layoutKey).toByteArray());
        connect(spaces,&QComboBox::currentIndexChanged,this,[this,defaults](int index){
            prefs.setValue("chrome/layout/"+QString::number(workspace),window->saveState());
            workspace=index;
            prefs.setValue("chrome/workspace",index);
            const auto key="chrome/layout/"+QString::number(index);
            window->restoreState(prefs.value(key,defaults).toByteArray());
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
        for (auto id:{"save_project","undo","redo"})
            if (auto* a=registry.get(id)) {
                auto* qat=button(a->text());
                qat->setDefaultAction(a);
                qat->setToolButtonStyle(Qt::ToolButtonTextOnly);
            }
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
