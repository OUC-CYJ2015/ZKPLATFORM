#include "ChromeActions_p.h"
#include <QInputDialog>
#include <QMessageBox>
#include "ZKDocument.h"

#include "SceneModel.h"
#include "CadSnapController_p.h"
#include "CadCoordinates_p.h"
#include "CurveDetail_p.h"
#include "CadEntryFocus_p.h"
#include "CadShortcut_p.h"
#include "ZKApp.h"
#include <QLineEdit>
#include <QLabel>
#include <QToolButton>
#include <QMenu>
#include <QStatusBar>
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
    auto* shortcut=new CadSnapShortcut(host,host->m_snapToggle,this);
    if (qEnvironmentVariableIntValue("ZK_CAD_KEY_TRACE")==1) {
        shortcut->trace=[](const QString& message) { ZKApp::zkLog(message,"CadKey"); };
        shortcut->trace(QStringLiteral("F3 trace enabled"));
        connect(host->m_snapToggle,&QAction::toggled,this,[](bool on){
            ZKApp::zkLog(QStringLiteral("snap=%1").arg(on),"CadKey");
        });
    }
    readout=new QLabel(host);
    readout->setObjectName("zk.cad.position");
    readout->setTextFormat(Qt::PlainText);
    readout->setContextMenuPolicy(Qt::CustomContextMenu);
    readout->setToolTip(tr("右键打开命令菜单，也可在视口按 Shift + 右键"));
    host->statusBar()->addPermanentWidget(readout);
    readout->hide();
    menu=new QMenu(host);
    menu->setObjectName("zk.cad.menu");
    menu->addActions({host->m_cadFinish,host->m_cadBack,host->m_cadCancel});
    menu->addSeparator();
    menu->addActions({host->m_snapToggle,host->m_ortho});
    connect(readout,&QWidget::customContextMenuRequested,this,[this](QPoint p){
        if (owner) menu->popup(readout->mapToGlobal(p));
    });
    host->m_cadFinish->setToolTip(tr("完成连续线 (Enter)"));
    host->m_cadBack->setToolTip(tr("回退一个顶点 (Backspace)"));
    host->m_cadCancel->setToolTip(tr("取消当前命令 (Esc)"));
    connect(host->m_cadFinish,&QAction::triggered,this,&CadSnapController::finishPath);
    connect(host->m_cadCancel,&QAction::triggered,this,&CadSnapController::cancelCommand);
    connect(host->m_cadBack,&QAction::triggered,this,&CadSnapController::back);
    for (auto* action:{host->m_snapToggle,host->m_ortho}) {
        auto* button=new QToolButton(host);
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonTextOnly);
        const bool snap=action==host->m_snapToggle;
        button->setObjectName(snap?"zk.status.snap":"zk.status.ortho");
        auto update=[button,action,snap] {
            button->setText(QString(snap?"F3 %1":"F8 %1").arg(action->isChecked()?tr("开"):tr("关")));
        };
        connect(action,&QAction::changed,button,update);
        update();
        host->statusBar()->addPermanentWidget(button);
    }
    entry=new QLineEdit(host);
    entry->setObjectName("zk.cad.coordinates");
    entry->setPlaceholderText(tr("X,Y[,Z]   @ΔX,ΔY[,ΔZ]   @距离<角度"));
    entry->setMinimumWidth(235);
    entry->setMaxLength(160);
    host->statusBar()->addPermanentWidget(entry);
    entry->hide();
    connect(entry,&QLineEdit::textChanged,this,&CadSnapController::syncControls);
    entry->installEventFilter(this);
    new CadInput::EntryFocus(entry);
    // An embedded native window deactivates when the status bar takes
    // keyboard focus. Track application loss separately, including while
    // the coordinate editor already owns the keyboard.
    connect(qApp,&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState state) {
        if (state!=Qt::ApplicationActive && owner) cancelCommand();
    });
    connect(entry,&QLineEdit::returnPressed,this,&CadSnapController::submitCoordinates);
    connect(host->m_ortho,&QAction::toggled,this,[this](bool on){
        host->setStatusText(on?tr("正交开启 · X / Y"):tr("正交关闭"));
        if (owner) {
            drawPath({});
            checkLeave=true;
        }
    });
    connect(host->m_windowZoom,&QAction::triggered,this,&CadSnapController::cancelCommand);
    for (auto* action:{host->m_preview,host->m_line,host->m_polyline,
                       host->m_rectangle,host->m_circle,host->m_threePoint,host->m_arcThrough,host->m_arcCenter})
    connect(action,&QAction::triggered,this,[this,action](bool on) {
        cancelCommand();
        if (!on) return;
        auto* sub=host->currentRenderViewport();
        owner=sub?qobject_cast<RenderViewWidget*>(sub->widget()):nullptr;
        if (!owner || !owner->snapInput() || !owner->snapCamera()) { owner.clear(); return; }
        action->setChecked(true);
        currentAction=action;
        command.begin(action==host->m_arcThrough?CadInput::Mode::ArcThrough:
                      action==host->m_arcCenter?CadInput::Mode::ArcCenter:
                      action==host->m_rectangle?CadInput::Mode::Rectangle:
                      action==host->m_circle?CadInput::Mode::Circle:
                      action==host->m_threePoint?CadInput::Mode::ThreePoint:
                      action==host->m_line?CadInput::Mode::Line:
                      action==host->m_polyline?CadInput::Mode::Polyline:CadInput::Mode::Preview);
        entry->show();
        readout->show();
        syncControls();
        owner->snapInput()->requestActivate();
        host->setStatusText(action->text()+(action==host->m_circle || action==host->m_arcCenter?tr(" · 指定圆心"):tr(" · 指定起点，Esc 取消")));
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
    if (obj==entry && owner && event->type()==QEvent::KeyPress) {
        const auto* key=static_cast<QKeyEvent*>(event);
        if (key->isAutoRepeat() && (key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter)) return true;
        if (key->key()==Qt::Key_Escape ||
            (entry->text().isEmpty() && key->key()==Qt::Key_Backspace))
            return commandEvent(owner,event);
    }
    auto v=views.value(obj);
    if (!v) return false;
    // Native child overlays can generate Leave while the pointer is still
    // inside the viewport. Confirm against the client area on the next tick.
    if (owner==v && event->type()==QEvent::Leave) {
        checkLeave=true;
        return false;
    }
    if (!owner && repeat && event->type()==QEvent::KeyPress && repeat->isEnabled()) {
        auto* key=static_cast<QKeyEvent*>(event);
        auto* sub=host->currentRenderViewport();
        if (sub && sub->widget()==v.data() && key->modifiers()==Qt::NoModifier &&
            (key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter)) {
            if (!key->isAutoRepeat()) repeat->trigger();
            return true;
        }
    }
    if (owner==v && commandEvent(v,event)) return true;
    switch (event->type()) {
    case QEvent::ShortcutOverride:
    case QEvent::KeyPress: {
        auto* key=static_cast<QKeyEvent*>(event);
        if (key->key()==Qt::Key_F8 && key->modifiers()==Qt::NoModifier) {
            key->accept();
            if (event->type()==QEvent::KeyPress && !key->isAutoRepeat())
                host->m_ortho->trigger();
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
    if (!camera) {
        if (preview) preview->hide();
        if (marker) marker->hide();
        // A status-bar layout change or undo can temporarily leave the
        // viewport one frame behind. Keep the latest hover, never a hit.
        if (owner && owner==view && start.elapsed()<1000) queued.start(16);
        else clear();
        return;
    }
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
    for (const auto& name:{tr("独立点"),tr("端点"),tr("中点"),tr("交点"),tr("圆心"),tr("象限点")}) {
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

void CadSnapController::viewportActivated(QWidget* widget)
{
    // MDI may announce the same child again on focus handoff. A hidden
    // viewport or a closed document cancels through Hide or invalidate().
    if (owner && widget && widget!=owner.data()) cancelCommand();
    else if (!owner || !widget) clear();
}

void CadSnapController::cancelCommand()
{
    clear();
    cameraWatch.stop();
    checkLeave=false;
    pressed=false;
    if (preview) preview->hide();
    owner.clear();
    menu->hide();
    readout->hide();
    if (command.phase()!=CadInput::Phase::Idle) host->setStatusText(tr("命令已取消"));
    entry->clear();
    entry->hide();
    command.cancel();
    syncControls();
    if (currentAction) currentAction->setChecked(false);
    currentAction=nullptr;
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
        if (key->key()==Qt::Key_Backspace && !entry->text().isEmpty()) {
            entry->backspace();
            return true;
        }
        if (key->text().size()==1 && QStringLiteral("0123456789@+-.eE,<").contains(key->text()) &&
            !(key->modifiers() & (Qt::ControlModifier|Qt::AltModifier))) {
            CadInput::focusEntry(entry,Qt::ShortcutFocusReason);
            if (owner && entry->isVisible()) entry->insert(key->text());
            return true;
        }
        if (key->key()==Qt::Key_Backspace) {
            back();
            return true;
        }
        if (key->key()==Qt::Key_Return || key->key()==Qt::Key_Enter) {
            if (!key->isAutoRepeat()) submitCoordinates();
            return true;
        }
        break;
    }
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick: {
        auto* m=static_cast<QMouseEvent*>(e);
        if (m->button()==Qt::RightButton) {
            if (m->modifiers().testFlag(Qt::ShiftModifier)) {
                menu->popup(m->globalPosition().toPoint());
                return true;
            }
            if (!entry->text().trimmed().isEmpty()) {
                host->setStatusText(tr("请先确认坐标或按 Esc 取消命令"));
                return true;
            }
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
        cancelCommand();
        break;
    case QEvent::WindowDeactivate:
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
    if (commit && !entry->text().trimmed().isEmpty()) {
        host->setStatusText(tr("请先回车确认坐标或清空输入"));
        return;
    }
    if (commit && host->m_snapToggle->isChecked()) hit=hitAt(owner,position);
    const bool constrain=command.mode()!=CadInput::Mode::Rectangle && host->m_ortho->isChecked() && !command.vertices().isEmpty() && !hit;
    ZKCad::WorkPlane plane;
    if (constrain || (command.primitive() && !command.vertices().isEmpty())) {
        const double z=command.vertices().last().world.z-scene.origin.z;
        if (ZKCad::WorkPlane::create({0,0,z},{1,0,0},{0,1,0},plane)!=ZKCad::Status::Ok) return;
    }
    if (hit) {
        p={{hit->world.x,hit->world.y,hit->world.z},hit->id,hit->otherId};
        position={hit->x,hit->y};
    } else if (ProjectWorkPlane::pick(scene,plane,*camera,position,surface->size(),p.world)
               !=ZKCad::Status::Ok) {
        hide();
        if (commit) host->setStatusText(tr("当前射线未命中工作面"));
        return;
    }
    if (constrain) {
        const auto base=command.vertices().last().world;
        p.world=CadInput::orthogonal(base,p.world);
        const auto a=ProjectWorkPlane::local(scene,p.world);
        const auto c=camera->projectionMatrix->transform()*camera->viewMatrix->transform()*
                     vsg::dvec4(a.x,a.y,a.z,1.);
        if (!(c.w>0 && c.z>=0 && c.z<=c.w && std::abs(c.x)<=c.w && std::abs(c.y)<=c.w)) {
            hide();
            return;
        }
        position={(1+c.x/c.w)*surface->width()/2.,(1+c.y/c.w)*surface->height()/2.};
        const auto delta=p.world-base;
        const bool x=delta.y==0;
        if (!commit && entry->text().isEmpty())
            host->setStatusText(tr("正交 %1 · %2 m").arg(x?"X":"Y").arg(x?delta.x:delta.y,0,'g',12));
    } else if (hit && !commit && host->m_ortho->isChecked() && entry->text().isEmpty())
        host->setStatusText(tr("对象捕捉优先"));
    showPosition(p);
    if (commit) acceptPoint(p);
    else drawPath(position,&p);
}

void CadSnapController::submitCoordinates()
{
    if (!owner) return;
    auto* doc=host->projectDocumentService()->currentProject();
    if (!doc) return;
    if (entry->text().trimmed().isEmpty()) {
        if (command.mode()==CadInput::Mode::Polyline) finishPath();
        return;
    }
    std::optional<CadInput::Position> base;
    if (!command.vertices().isEmpty()) base=command.vertices().last().world;
    if (base && command.mode()==CadInput::Mode::Circle && !entry->text().contains(',')
        && !entry->text().startsWith('@')) {
        bool ok=false;
        const double r=entry->text().trimmed().toDouble(&ok);
        if (!ok || !(r>1e-9 && r<=1e12)) {
            entry->selectAll();
            host->setStatusText(tr("请输入有效的正半径"));
            return;
        }
        acceptPoint({{base->x+r,base->y,base->z},{},{},r});
        return;
    }
    auto origin=doc->scene().origin;
    if (command.primitive() && base) origin.z=base->z;
    const auto point=CadInput::parseCoordinates(entry->text(),origin,base);
    if (!point) {
        host->setStatusText(tr("坐标无效 · 相对输入需先指定起点"));
        entry->selectAll();
        return;
    }
    clear();
    if (preview) preview->hide();
    acceptPoint({*point,{},{}});
}

void CadSnapController::acceptPoint(const CadInput::Point& p)
{
    auto* surface=owner->snapInput();
    if (!surface) return;
    if (!command.accept(p)) {
        entry->selectAll();
        host->setStatusText(command.primitive()?tr("请在同一高度指定有效点，矩形宽高须非零，三点不能共线，弧须有有效扫角"):tr("请指定不同的终点"));
        return;
    }
    entry->clear();
    syncControls();
    surface->setProperty("cadPoint",QVariantList{p.world.x,p.world.y,p.world.z});
    surface->setProperty("cadSource",p.source);
    if (command.phase()==CadInput::Phase::Complete) {
        if (command.mode()!=CadInput::Mode::Preview) { finishPath(); return; }
        const auto d=p.world-command.vertices().first().world;
        cancelCommand();
        host->setStatusText(tr("预览完成 · 长度 %1 m（未写入工程）").arg(std::hypot(d.x,d.y,d.z),0,'g',12));
    } else if (command.primitive()) {
        drawPath({});
        host->setStatusText(command.mode()==CadInput::Mode::Rectangle?tr("指定对角点或输入 @宽,高"):
            command.mode()==CadInput::Mode::Circle?tr("指定圆周点或输入半径"):
            command.mode()==CadInput::Mode::ArcCenter?
                (command.vertices().size()==1?tr("指定弧起点"):tr("指定终点方向（逆时针）")):
            command.mode()==CadInput::Mode::ArcThrough?
                (command.vertices().size()==1?tr("指定弧上经过点"):tr("指定弧终点")):
            command.vertices().size()==1?tr("指定第二点"):tr("指定第三点"));
    } else if (command.mode()==CadInput::Mode::Polyline) {
        drawPath({});
        host->setStatusText(tr("连续线 · 已取 %1 点，Enter 或右键完成，退格回退").arg(command.vertices().size()));
    } else host->setStatusText(command.mode()==CadInput::Mode::Line?
        tr("直线 · 指定终点，Esc 取消"):tr("两点预览 · 指定终点，Esc 取消"));
}

void CadSnapController::syncControls()
{
    const bool active=owner && owner->isVisible() && host->m_line->isEnabled();
    const auto& points=command.vertices();
    const bool available=active && entry->text().trimmed().isEmpty();
    host->m_cadCancel->setEnabled(active);
    host->m_cadBack->setEnabled(available && !points.isEmpty());
    host->m_cadFinish->setEnabled(available && command.mode()==CadInput::Mode::Polyline && points.size()>=2);
    if (active && currentAction) {
        entry->setPlaceholderText(command.mode()==CadInput::Mode::Circle && !points.isEmpty()
                                  ?tr("半径或圆周点 X,Y"):tr("X,Y[,Z]   @ΔX,ΔY[,ΔZ]   @距离<角度"));
        if (points.isEmpty()) readout->setText(currentAction->text());
        else showPosition(points.last());
    }
}

void CadSnapController::showPosition(const CadInput::Point& p)
{
    const auto& w=p.world;
    const auto label=currentAction->text();
    readout->setText(QStringLiteral("%1 · X %2  Y %3  Z %4").arg(label)
                     .arg(w.x,0,'f',3).arg(w.y,0,'f',3).arg(w.z,0,'f',3));
}

void CadSnapController::back()
{
    command.back();
    syncControls();
    drawPath({});
    host->setStatusText(command.vertices().isEmpty()?tr("指定起点"):tr("已回退，指定下一点"));
}

void CadSnapController::finishPath()
{
    auto* doc=host->projectDocumentService()->currentProject();
    const auto object=command.object();
    const bool polyline=command.mode()==CadInput::Mode::Polyline;
    if (!owner || !doc || !object) { host->setStatusText(tr("请至少指定两个点")); return; }
    if (doc->scene().hidden.contains(object->layer) ||
        !owner->isLayerVisible(ProjectSceneAdapter::layer(object->layer))) {
        if (!polyline) back();
        host->setStatusText(tr("请先显示辅助图层"));
        return;
    }
    // commit emits sceneChanged synchronously, which invalidates the command.
    auto* committed=currentAction;
    QPointer<QWindow> surface=owner->snapInput();
    ZKApp::ProjectEdit edit;
    edit.add(*object);
    QString error;
    if (!doc->commit(edit,&error)) {
        if (!polyline) back();
        host->setStatusText(tr("绘图失败 · %1").arg(error));
        return;
    }
    repeat=committed;
    cancelCommand();
    host->renderScene()->select(object->id);
    if (surface && surface->isVisible() && !QApplication::activeModalWidget())
        surface->requestActivate();
    host->setStatusText(object->attributes.contains("cad")?tr("已创建 %1").arg(object->name):tr("已创建 %1 · %2 个顶点").arg(object->name).arg(object->vertices.size()));
}

void CadSnapController::drawPath(std::optional<QPointF> cursor,const CadInput::Point* candidate)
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
    if (candidate && command.primitive()) {
        auto points=vertices;
        points.append(*candidate);
        if (auto shape=CadInput::Primitive::solve(command.mode(),points)) {
            fixed.clear();
            std::optional<QPointF> previous;
            const auto center=ProjectWorkPlane::local(doc->scene(),shape->origin);
            const auto vp=camera->getViewport();
            const int resolution=ZKRender::curveResolution(matrix,vp.width,vp.height,
                {center.x,center.y,center.z},shape->radius);
            for (auto vertex:shape->outline(resolution)) {
                const auto next=project({vertex,{},{}});
                if (previous && next) fixed.append(QLineF(*previous,*next));
                previous=next;
            }
        }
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

void CadSnapController::previewPathEdit()
{
    auto* sub=host->currentRenderViewport();
    QPointer<RenderViewWidget> view=sub?qobject_cast<RenderViewWidget*>(sub->widget()):nullptr;
    QPointer<ZKApp::ZKDocument> doc=host->projectDocumentService()->currentProject();
    auto* model=host->m_renderViewService->scene();
    const auto ids=model->selectedIds();
    if (!view || !doc || ids.size()!=1 || !doc->scene().objects.contains(ids.first())) {
        host->setStatusText(tr("请在渲染视口选择一条直线或连续线"));
        return;
    }
    const auto original=doc->scene().objects.value(ids.first());
    if ((original.type!="cad.line" && original.type!="cad.polyline") ||
        original.geometry!=ZKApp::GeometryKind::Polyline || original.vertices.size()<2) {
        host->setStatusText(tr("改线预览只支持 CAD 直线和连续线"));
        return;
    }
    const QStringList modes={tr("复制"),tr("平移"),tr("删除")};
    const int op=modes.indexOf(QInputDialog::getItem(host,tr("改线方案"),original.name,modes,0,false));
    if (op<0) return;
    bool ok=true;
    const double dx=op==2?0:QInputDialog::getDouble(host,modes[op],tr("工程 X 方向偏移 (m)"),1,-1e8,1e8,6,&ok);
    if (!ok || (op!=2 && dx==0)) return;
    auto current=[&] {
        return doc && view && host->projectDocumentService()->currentProject()==doc &&
               host->currentRenderViewport() && host->currentRenderViewport()->widget()==view &&
               model->selectedIds()==ids && doc->scene().objects.contains(original.id) &&
               doc->scene().objects.value(original.id)==original;
    };
    if (!current()) return;
    auto next=original;
    for (auto& point:next.vertices) point.x+=dx;
    if (!doc->scene().canUpdate(next)) {
        host->setStatusText(tr("几何校验失败"));
        return;
    }
    ZKApp::ProjectEdit edit;
    if (op==0) {
        next.id=QUuid::createUuid().toString(QUuid::WithoutBraces);
        next.name+=tr(" 副本");
        edit.add(next);
    } else if (op==1) edit.update(next);
    else {
        for (const auto& object:doc->scene().objects)
            if (object.parentId==original.id) {
                host->setStatusText(tr("对象包含子构件，禁止单项删除"));
                return;
            }
        edit.removeSubtree(original.id);
    }

    const auto* camera=view->snapCamera();
    QPointer<QWindow> surface=view->snapInput();
    if (!camera || !camera->projectionMatrix || !camera->viewMatrix || !surface) return;
    const auto state=view->viewState();
    const auto size=surface->size();
    const auto matrix=camera->projectionMatrix->transform()*camera->viewMatrix->transform();
    QVector<QLineF> lines;
    std::optional<QPointF> last;
    for (const auto& point:next.vertices) {
        const auto p=doc->scene().local(point);
        const auto c=matrix*vsg::dvec4(p.x,p.y,p.z,1.);
        if (!(c.w>0 && c.z>=0 && c.z<=c.w && std::abs(c.x)<=c.w && std::abs(c.y)<=c.w)) {
            host->setStatusText(tr("请缩小视图以完整显示预览范围"));
            return;
        }
        QPointF pixel((1+c.x/c.w)*size.width()/2.,(1+c.y/c.w)*size.height()/2.);
        if (last) lines.append(QLineF(*last,pixel));
        last=pixel;
    }
    const auto tokens=ChromeTokens::forMode(host->palette().window().color().lightness()<128);
    QColor ink(op==0?tokens.added:op==1?tokens.modified:tokens.conflict);
    ink.setAlpha(175);
    QPointer<CadPreview> ghost=new CadPreview(surface,ink);
    ghost->display(lines,{});
    if (!ghost->isVisible()) {
        delete ghost.data();
        host->setStatusText(tr("无法显示预览，已取消"));
        return;
    }
    QMessageBox gate(QMessageBox::Question,tr("待确认变更"),
        tr("%1 · %2\n对象 %3\n影响 1 个构件，%4 个顶点，ΔX = %5 m")
        .arg(modes[op],original.name,next.id).arg(lines.size()+1).arg(dx,0,'f',6),
        QMessageBox::Ok|QMessageBox::Cancel,host);
    gate.setTextFormat(Qt::PlainText);
    gate.setDefaultButton(QMessageBox::Cancel);
    connect(doc,&ZKApp::ZKDocument::sceneChanged,&gate,&QDialog::reject);
    connect(surface,&QObject::destroyed,&gate,&QDialog::reject);
    gate.move(host->mapToGlobal(QPoint(12,host->height()/3)));
    const bool confirmed=gate.exec()==QMessageBox::Ok;
    delete ghost.data();
    if (!confirmed || !current() || !surface || surface->size()!=size || view->viewState()!=state) return;
    QString error;
    if (!doc->commit(edit,&error)) QMessageBox::warning(host,tr("提交失败"),error);
    else host->setStatusText(tr("已提交改线方案，可使用撤销回滚"));
}
