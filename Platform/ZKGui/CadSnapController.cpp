#include "CadSnapController_p.h"
#include "CadSnapMarker_p.h"
#include "ProjectSnap_p.h"
#include "ViewportWorkPlane_p.h"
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
    connect(host->m_windowZoom,&QAction::triggered,this,&CadSnapController::cancelCommand);
    connect(host->m_preview,&QAction::triggered,this,[this](bool on) {
        cancelCommand();
        if (!on) return;
        auto* sub=host->currentRenderViewport();
        owner=sub?qobject_cast<RenderViewWidget*>(sub->widget()):nullptr;
        if (!owner || !owner->snapInput() || !owner->snapCamera()) { owner.clear(); return; }
        host->m_preview->setChecked(true);
        command.begin();
        owner->snapInput()->requestActivate();
        host->setStatusText(tr("两点预览 · 指定起点，Esc 取消"));
        cameraWatch.start(50);
    });
    connect(&cameraWatch,&QTimer::timeout,this,[this] {
        if (!owner || !owner->isVisible()) { cancelCommand(); return; }
        if (preview && preview->isVisible() && previewState!=owner->viewState()) preview->hide();
    });
    queued.setSingleShot(true);
    connect(&queued,&QTimer::timeout,this,&CadSnapController::refresh);
    cache.published=[this]{ if (input && cache.current()) refresh(); };
    connect(host->m_snapToggle,&QAction::toggled,this,[this] {
        clear();
        if (preview) preview->hide();
    });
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
    delete preview.data();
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
    cancelCommand();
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
    if (owner==v && commandEvent(v,event)) return true;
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
    if (!camera) { if (preview) preview->hide(); clear(); return; }
    const auto picked=hitAt(view,pos);
    if (owner && owner==view) updateCommand(pos,false,picked);
    if (picked) {
        const auto& hit=*picked;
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


std::optional<ZKCad::SnapCandidate> CadSnapController::hitAt(RenderViewWidget* target,QPointF position)
{
    auto* surface=target->snapInput();
    auto* camera=target->snapCamera();
    if (!surface || !camera || !cache.current()) return {};
    ZKCad::SnapQuery q;
    q.revision=cache.revision();
    q.radius=radius;
    q.kinds=kinds;
    for (int i=0;i<=int(ZKApp::ProjectLayer::Helpers);++i)
        if (!target->isLayerVisible(ProjectSceneAdapter::layer(ZKApp::ProjectLayer(i))))
            q.hiddenLayers.insert(i);
    QElapsedTimer timer;
    timer.start();
    const auto result=ProjectSnap::query(*cache.current(),*camera,surface->size(),position,q);
    surface->setProperty("snapQueryMs",timer.nsecsElapsed()/1.e6);
    surface->setProperty("snapBuilds",cache.builds());
    for (const auto& hit:result.candidates) {
        if (!target->snapAccepts(hit.id) || (!hit.otherId.isEmpty() && !target->snapAccepts(hit.otherId))) continue;
        return hit;
    }
    return {};
}

void CadSnapController::cancelCommand()
{
    clear();
    cameraWatch.stop();
    pressed=false;
    if (preview) preview->hide();
    owner.clear();
    command.cancel();
    host->m_preview->setChecked(false);
}

bool CadSnapController::commandEvent(RenderViewWidget*,QEvent* e)
{
    switch (e->type()) {
    case QEvent::KeyPress:
        if (static_cast<QKeyEvent*>(e)->key()==Qt::Key_Escape) {
            cancelCommand();
            host->setStatusText(tr("已取消预览"));
            return true;
        }
        break;
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        auto* m=static_cast<QMouseEvent*>(e);
        if (m->button()==Qt::RightButton) { cancelCommand(); return true; }
        if (m->button()==Qt::LeftButton) {
            clear();
            pressed=e->type()==QEvent::MouseButtonPress;
            return true;
        }
        break;
    }
    case QEvent::MouseButtonRelease: {
        auto* m=static_cast<QMouseEvent*>(e);
        if (m->button()!=Qt::LeftButton) break;
        if (pressed) updateCommand(m->position(),true);
        pressed=false;
        return true;
    }
    case QEvent::MouseMove: {
        auto* m=static_cast<QMouseEvent*>(e);
        if (pressed) return true;
        if (m->buttons()) { if (preview) preview->hide(); }
        else if (!host->m_snapToggle->isChecked()) updateCommand(m->position(),false);
        break;
    }
    case QEvent::Hide:
    case QEvent::WindowDeactivate:
        cancelCommand();
        break;
    case QEvent::Leave:
    case QEvent::FocusOut:
    case QEvent::Resize:
    case QEvent::Wheel:
        pressed=false;
        if (preview) preview->hide();
        break;
    default: break;
    }
    return false;
}

void CadSnapController::updateCommand(QPointF position,bool commit,std::optional<ZKCad::SnapCandidate> hit)
{
    auto* sub=host->currentRenderViewport();
    auto* doc=host->projectDocumentService()->currentProject();
    auto* camera=owner->snapCamera();
    auto* surface=owner->snapInput();
    auto hide=[this]{ if (preview) preview->hide(); };
    if (commit) hide();
    if (!doc || !sub || sub->widget()!=owner.data() || !camera || !surface ||
        !QRectF(QPointF(),surface->size()).contains(position)) { hide(); return; }
    const auto& scene=doc->scene();
    CadInput::Point p;
    if (host->m_snapToggle->isChecked() && !cache.current()) {
        cache.request(scene);
        if (commit) host->setStatusText(tr("捕捉索引尚未就绪，请稍后重新指定点"));
        return;
    }
    if (commit && host->m_snapToggle->isChecked()) hit=hitAt(owner,position);
    if (hit) {
        p={{hit->world.x,hit->world.y,hit->world.z},hit->id,hit->otherId};
        position={hit->x,hit->y};
    } else if (ProjectWorkPlane::pick(scene,ZKCad::WorkPlane{},*camera,position,surface->size(),p.world)
               !=ZKCad::Status::Ok) {
        hide();
        if (commit) host->setStatusText(tr("当前射线未命中工作面"));
        return;
    }
    if (commit) {
        if (!command.accept(p)) { host->setStatusText(tr("请指定不同的终点")); return; }
        surface->setProperty("cadPoint",QVariantList{p.world.x,p.world.y,p.world.z});
        surface->setProperty("cadSource",p.source);
        if (command.phase()==CadInput::Phase::Complete) {
            const auto d=p.world-command.anchor()->world;
            cancelCommand();
            host->setStatusText(tr("预览完成 · 长度 %1 m（未写入工程）").arg(std::hypot(d.x,d.y,d.z),0,'g',12));
        } else host->setStatusText(tr("两点预览 · 指定终点，Esc 取消"));
        return;
    }
    if (!command.anchor()) return;
    const auto a=ProjectWorkPlane::local(scene,command.anchor()->world);
    const auto clip=camera->projectionMatrix->transform()*camera->viewMatrix->transform()*vsg::dvec4(a.x,a.y,a.z,1.);
    if (!(clip.w>0 && clip.z>=0 && clip.z<=clip.w && std::abs(clip.x)<=clip.w && std::abs(clip.y)<=clip.w)) { hide(); return; }
    const QPointF origin((1+clip.x/clip.w)*surface->width()/2.,(1+clip.y/clip.w)*surface->height()/2.);
    if (!preview || preview->parent()!=surface) {
        delete preview.data();
        preview=new CadPreview(surface);
    }
    previewState=owner->viewState();
    preview->display(origin,position);
}
