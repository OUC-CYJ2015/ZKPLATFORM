#include "CadSnapController_p.h"
#include "CadSnapMarker_p.h"
#include "ProjectSnap_p.h"
#include "ProjectSceneAdapter_p.h"
#include "ProjectDocumentService.h"
#include "RenderViewWidget.h"
#include "ZKMainWindow.h"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QMdiSubWindow>
#include <QMouseEvent>
#include <QPushButton>
#include <QSpinBox>

CadSnapController::CadSnapController(ZKMainWindow* window) : QObject(window),host(window)
{
    queued.setSingleShot(true);
    connect(&queued,&QTimer::timeout,this,&CadSnapController::refresh);
    cache.published=[this]{ if (input && cache.current()) refresh(); };
    connect(host->m_snapToggle,&QAction::toggled,this,&CadSnapController::clear);
    connect(host->m_snapSettings,&QAction::triggered,this,&CadSnapController::configure);
    connect(host->m_selectionFilter,&QAction::triggered,this,&CadSnapController::clear);
    connect(&guard,&QTimer::timeout,this,[this] {
        if (!active() || !marker || !view->snapCamera() || state!=view->viewState() ||
            !view->snapAccepts(marker->property("snapId").toString())) {
            clear();
            return;
        }
        const auto other=marker->property("snapOther").toString();
        if (!other.isEmpty() && !view->snapAccepts(other)) clear();
    });
}

CadSnapController::~CadSnapController()
{
    cache.published={};
    delete marker.data();
}

void CadSnapController::attach(RenderViewWidget* v)
{
    auto* w=v->snapInput();
    if (!w) return;
    views.insert(w,v);
    w->installEventFilter(this);
    connect(w,&QObject::destroyed,this,[this,w] {
        views.remove(w);
        if (!input || input==w) clear();
    });
}

void CadSnapController::clear()
{
    queued.stop();
    guard.stop();
    if (marker) marker->hide();
    input.clear();
    view.clear();
}

void CadSnapController::invalidate()
{
    clear();
    cache.invalidate();
}

bool CadSnapController::active() const
{
    auto* sub=host->currentRenderViewport();
    return view && input && input->isVisible() && sub && sub->widget()==view.data() &&
           host->m_snapToggle->isChecked() && !QApplication::activeModalWidget() &&
           !QApplication::activePopupWidget() && !QApplication::mouseButtons();
}

bool CadSnapController::eventFilter(QObject* obj,QEvent* event)
{
    auto v=views.value(obj);
    if (!v) return false;
    switch (event->type()) {
    case QEvent::ShortcutOverride:
    case QEvent::KeyPress: {
        auto* key=static_cast<QKeyEvent*>(event);
        if (key->key()==Qt::Key_F3 && key->modifiers()==Qt::NoModifier) {
            key->accept();
            if (event->type()==QEvent::KeyPress && !key->isAutoRepeat()) host->m_snapToggle->trigger();
            return true;
        }
        if (event->type()==QEvent::KeyPress) clear();
        break;
    }
    case QEvent::MouseMove: {
        auto* mouse=static_cast<QMouseEvent*>(event);
        if (!host->m_snapToggle->isChecked()) break;
        if (input!=obj) clear();
        view=v;
        input=v->snapInput();
        if (mouse->buttons() || !active()) { clear(); break; }
        pos=mouse->position();
        start.start();
        if (!queued.isActive()) queued.start(0);
        break;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
    case QEvent::Wheel:
    case QEvent::FocusOut:
    case QEvent::WindowDeactivate:
    case QEvent::Leave:
    case QEvent::Hide:
    case QEvent::Resize:
    case QEvent::ScreenChangeInternal:
        if (input==obj) clear();
        break;
    default: break;
    }
    return false;
}

void CadSnapController::refresh()
{
    queued.stop();
    if (!active()) { clear(); return; }
    auto* doc=host->projectDocumentService()->currentProject();
    if (!doc) { clear(); return; }
    if (!cache.current()) {
        cache.request(doc->scene());
        return;
    }
    auto* camera=view->snapCamera();
    if (!camera) { clear(); return; }
    ZKCad::SnapQuery q;
    q.revision=cache.revision();
    q.radius=radius;
    q.kinds=kinds;
    for (int i=0;i<=int(ZKApp::ProjectLayer::Helpers);++i)
        if (!view->isLayerVisible(ProjectSceneAdapter::layer(ZKApp::ProjectLayer(i))))
            q.hiddenLayers.insert(i);
    QElapsedTimer timer;
    timer.start();
    const auto result=ProjectSnap::query(*cache.current(),*camera,input->size(),pos,q);
    input->setProperty("snapQueryMs",timer.nsecsElapsed()/1.e6);
    input->setProperty("snapBuilds",cache.builds());
    for (const auto& hit:result.candidates) {
        if (!view->snapAccepts(hit.id) || (!hit.otherId.isEmpty() && !view->snapAccepts(hit.otherId))) continue;
        if (!marker || marker->parent()!=input.data()) {
            delete marker.data();
            marker=new CadSnapMarker(input.data());
        }
        state=view->viewState();
        marker->display(hit,start);
        if (!guard.isActive()) guard.start(50);
        return;
    }
    clear();
}

void CadSnapController::configure()
{
    clear();
    QDialog dialog(host);
    dialog.setWindowTitle(tr("捕捉设置"));
    QFormLayout form(&dialog);
    QSpinBox distance;
    distance.setRange(1,64);
    distance.setValue(radius);
    form.addRow(tr("半径（逻辑像素）"),&distance);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    auto* ok=buttons.button(QDialogButtonBox::Ok);
    ok->setText(tr("确定"));
    buttons.button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    unsigned selected=kinds;
    unsigned bit=1;
    for (const auto& name:{tr("独立点"),tr("端点"),tr("中点"),tr("交点")}) {
        auto* box=new QCheckBox(name,&dialog);
        box->setObjectName(QString("zk.snap.kind.%1").arg(bit));
        box->setChecked(kinds & bit);
        form.addRow(box);
        connect(box,&QCheckBox::toggled,&dialog,[&,bit](bool on) {
            selected=on ? selected|bit : selected&~bit;
            ok->setEnabled(selected!=0);
        });
        bit<<=1;
    }
    form.addRow(&buttons);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    if (dialog.exec()==QDialog::Accepted && selected) {
        kinds=selected;
        radius=distance.value();
    }
}
