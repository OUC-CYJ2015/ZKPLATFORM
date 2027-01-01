#include "CadSnapController_p.h"
#include "CadSnapMarker_p.h"
#include "ProjectSnap_p.h"
#include "ViewportWorkPlane_p.h"
#include "ProjectSceneAdapter_p.h"
#include "ProjectDocumentService.h"
#include "RenderViewWidget.h"
#include "ZKMainWindow.h"
#include <QAction>
#include <QCursor>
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
    for (auto* action:{host->m_preview,host->m_line,host->m_polyline})
    connect(action,&QAction::triggered,this,[this,action](bool on) {
        cancelCommand();
        if (!on) return;
        auto* sub=host->currentRenderViewport();
        owner=sub?qobject_cast<RenderViewWidget*>(sub->widget()):nullptr;
        if (!owner || !owner->snapInput() || !owner->snapCamera()) { owner.clear(); return; }
        action->setChecked(true);
        command.begin(action==host->m_line?CadInput::Mode::Line:
                      action==host->m_polyline?CadInput::Mode::Polyline:CadInput::Mode::Preview);
        owner->snapInput()->requestActivate();
        host->setStatusText(action->text()+tr(" · 指定起点，Esc 取消"));
        lastGlobal=QCursor::pos();
        cameraWatch.start(25);
    });
    connect(&cameraWatch,&QTimer::timeout,this,[this] {
        if (!owner || !owner->isVisible()) { cancelCommand(); return; }
        auto* surface=owner->snapInput();
        if (!surface) { cancelCommand(); return; }
        const bool changed=preview && preview->isVisible() && previewState!=owner->viewState();
        if (changed) preview->hide();
        const QPoint global=QCursor::pos();
        if (!checkLeave && !changed && lastGlobal==global) return;
        lastGlobal=global;
        checkLeave=false;
        const QPoint local=surface->mapFromGlobal(global);
        if (!QRect(QPoint(),surface->size()).contains(local) ||
            QApplication::activeModalWidget() || QApplication::activePopupWidget() ||
            QGuiApplication::applicationState()!=Qt::ApplicationActive) {
            clear();
            if (preview) preview->hide();
            return;
        }
        if (!pressed && !QApplication::mouseButtons()) hoverAt(owner,local);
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
    // Native child overlays can generate Leave while the pointer is still
    // inside the viewport. Confirm against the client area on the next tick.
    if (owner==v && event->type()==QEvent::Leave) {
        checkLeave=true;
        return false;
    }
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
        if (mouse->buttons()) { clear(); break; }
        hoverAt(v,mouse->position());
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

void CadSnapController::hoverAt(RenderViewWidget* v,QPointF position)
{
    if (owner==v) {
        checkLeave=false;
        lastGlobal=QCursor::pos();
        pointer=position.toPoint();
    }
    if (!host->m_snapToggle->isChecked()) {
        if (owner==v) updateCommand(position,false);
        return;
    }
    auto* surface=v->snapInput();
    if (input!=surface) clear();
    view=v;
    input=surface;
    if (!active()) { clear(); return; }
    pos=position;
    start.start();
    if (!queued.isActive()) queued.start(0);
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
        marker->display(hit,start,pos.toPoint());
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
    checkLeave=false;
    pressed=false;
    if (preview) preview->hide();
    owner.clear();
    if (command.phase()!=CadInput::Phase::Idle) host->setStatusText(tr("命令已取消"));
    command.cancel();
    host->m_line->setChecked(false);
    host->m_polyline->setChecked(false);
    host->m_preview->setChecked(false);
}

bool CadSnapController::commandEvent(RenderViewWidget*,QEvent* e)
{
    switch (e->type()) {
    case QEvent::KeyPress:
    {
        auto* key=static_cast<QKeyEvent*>(e);
        if (key->key()==Qt::Key_Escape) { cancelCommand(); return true; }
        if (key->key()==Qt::Key_Backspace) {
            command.back();
            drawPath({});
            host->setStatusText(command.vertices().isEmpty()?tr("指定起点"):tr("已回退，指定下一点"));
            return true;
        }
        if (key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter) {
            if (command.mode()==CadInput::Mode::Polyline && !key->isAutoRepeat()) finishPath();
            return true;
        }
        break;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        auto* m=static_cast<QMouseEvent*>(e);
        if (m->button()==Qt::RightButton) {
            if (command.mode()==CadInput::Mode::Polyline && command.vertices().size()>=2) finishPath();
            else cancelCommand();
            return true;
        }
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
        pointer=m->position().toPoint();
        if (pressed) updateCommand(m->position(),true);
        pressed=false;
        return true;
    }
    case QEvent::MouseMove: {
        auto* m=static_cast<QMouseEvent*>(e);
        if (pressed) return true;
        if (m->buttons()) { if (preview) preview->hide(); }

        break;
    }
    case QEvent::Hide:
    case QEvent::WindowDeactivate:
        cancelCommand();
        break;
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
    if (commit && command.mode()!=CadInput::Mode::Polyline) hide();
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
            if (command.mode()==CadInput::Mode::Line) { finishPath(); return; }
            const auto d=p.world-command.vertices().first().world;
            cancelCommand();
            host->setStatusText(tr("预览完成 · 长度 %1 m（未写入工程）").arg(std::hypot(d.x,d.y,d.z),0,'g',12));
        } else if (command.mode()==CadInput::Mode::Polyline) {
            drawPath({});
            host->setStatusText(tr("连续线 · 已取 %1 点，Enter 或右键完成，退格回退").arg(command.vertices().size()));
        } else host->setStatusText(command.mode()==CadInput::Mode::Line?
            tr("直线 · 指定终点，Esc 取消"):tr("两点预览 · 指定终点，Esc 取消"));
        return;
    }
    drawPath(position);
}

void CadSnapController::finishPath()
{
    auto* doc=host->projectDocumentService()->currentProject();
    const auto object=command.object();
    if (!doc || !object) { host->setStatusText(tr("请至少指定两个点")); return; }
    if (doc->scene().hidden.contains(object->layer) ||
        !owner->isLayerVisible(ProjectSceneAdapter::layer(object->layer))) {
        if (command.mode()==CadInput::Mode::Line) command.back();
        host->setStatusText(tr("请先显示辅助图层"));
        return;
    }
    // commit emits sceneChanged synchronously, which invalidates the command.
    ZKApp::ProjectEdit edit;
    edit.add(*object);
    QString error;
    if (!doc->commit(edit,&error)) {
        if (command.mode()==CadInput::Mode::Line) command.back();
        host->setStatusText(tr("绘图失败 · %1").arg(error));
        return;
    }
    cancelCommand();
    host->renderScene()->select(object->id);
    host->setStatusText(tr("已创建 %1 · %2 个顶点").arg(object->name).arg(object->vertices.size()));
}

void CadSnapController::drawPath(std::optional<QPointF> cursor)
{
    auto* doc=host->projectDocumentService()->currentProject();
    auto* camera=owner->snapCamera();
    auto* surface=owner->snapInput();
    const auto& vertices=command.vertices();
    if (!doc || !camera || !surface || vertices.isEmpty()) {
        if (preview) preview->hide();
        return;
    }
    const auto matrix=camera->projectionMatrix->transform()*camera->viewMatrix->transform();
    auto project=[&](const CadInput::Point& p)->std::optional<QPointF> {
        const auto a=ProjectWorkPlane::local(doc->scene(),p.world);
        const auto c=matrix*vsg::dvec4(a.x,a.y,a.z,1.);
        if (!(c.w>0 && c.z>=0 && c.z<=c.w && std::abs(c.x)<=c.w && std::abs(c.y)<=c.w)) return {};
        return QPointF((1+c.x/c.w)*surface->width()/2.,(1+c.y/c.w)*surface->height()/2.);
    };
    QVector<QLineF> fixed;
    auto last=project(vertices.front());
    for (qsizetype i=1;i<vertices.size();++i) {
        const auto next=project(vertices[i]);
        if (last && next) fixed.append(QLineF(*last,*next));
        last=next;
    }
    std::optional<QLineF> moving;
    if (last && cursor) moving=QLineF(*last,*cursor);
    if (!preview || preview->parent()!=surface) {
        delete preview.data();
        preview=new CadPreview(surface);
    }
    previewState=owner->viewState();
    preview->display(fixed,moving,pointer);
}
