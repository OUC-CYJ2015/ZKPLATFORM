#include "ZKMainWindow.h"
#include <QCheckBox>
#include <QInputDialog>
#include <algorithm>
#include "ProjectFixture.h"
#include "SceneModel.h"
#include "Selection_p.h"
#include <QComboBox>
#include <QDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include "ProjectDocumentService.h"
#include "RenderViewWidget.h"
#include "IRenderViewService.h"
#include <QAction>
#include <QApplication>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QLabel>
#include <QMenu>
#include <QToolButton>
#include <QLineEdit>
#include <QKeyEvent>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QPointer>
#include <QProcess>
#include <cmath>
#include <QTableWidget>
#include <QTimer>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QWindow>
#include <QScreen>
#include <QPixmap>
#include <cstdio>
#include <QCursor>
#include "../performance/HighlightProbe.h"

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed at %d: %s\n", __LINE__, #x); return 1; } } while (false)

static void pump()
{
    QEventLoop loop;
    QTimer::singleShot(100, &loop, &QEventLoop::quit);
    loop.exec();
}

template<class Predicate>
static bool waitFor(Predicate ready)
{
    QElapsedTimer timeout;
    timeout.start();
    while (!ready() && timeout.elapsed() < 4000) pump();
    return ready();
}

static void sendMouse(QWindow* window, QEvent::Type type, QPointF pos, Qt::MouseButton button = Qt::LeftButton,
                      Qt::KeyboardModifiers modifiers = Qt::NoModifier)
{
    const bool move = type == QEvent::MouseMove;
    QMouseEvent event(type, pos, window->mapToGlobal(pos.toPoint()),
                      move ? Qt::NoButton : button,
                      type == QEvent::MouseButtonRelease ? Qt::NoButton : button,
                      modifiers);
    QCoreApplication::sendEvent(window, &event);
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    QTemporaryDir settingsDir;
    const bool saveEnglish=app.arguments().contains("--save-cube-en");
    if (saveEnglish) {
        CHECK(app.arguments().size()==3 && !app.arguments().last().isEmpty());
        app.setProperty("zk.viewcube.settingsFile",app.arguments().last());
    } else if (app.arguments().contains("--navigation")) {
        CHECK(settingsDir.isValid());
        const auto path=settingsDir.filePath("cube.ini");
        QProcess writer;
        writer.setProcessChannelMode(QProcess::ForwardedChannels);
        writer.start(app.applicationFilePath(),{"--save-cube-en",path});
        CHECK(writer.waitForFinished(20000) && writer.exitStatus()==QProcess::NormalExit && writer.exitCode()==0);
        app.setProperty("zk.viewcube.settingsFile",path);
    }
    ZKMainWindow frame;
    frame.show();
    auto* area = frame.findChild<QMdiArea*>("zk_workspace");
    auto* label = frame.findChild<QLabel*>("zk.status.viewport");
    auto* table = frame.findChild<QTableWidget*>("zk.document.property_table");
    auto* tree = frame.findChild<QTreeWidget*>("zk.document.tree");
    auto* add = frame.findChild<QAction*>("zk.action.new_3d_viewport");
    auto* plan = frame.findChild<QAction*>("zk.action.new_plan_viewport");
    auto* white = frame.findChild<QAction*>("zk.action.viewport_bg_white");
    auto* black = frame.findChild<QAction*>("zk.action.viewport_bg_black");
    CHECK(area && label && table && tree && add && plan && white && black);
    CHECK(!white->isEnabled());
    if (app.arguments().contains("--cad-lifecycle")) {
        CHECK(frame.findChild<QObject*>("zk.ribbon.cad"));
        for (auto name:{"cad_line","cad_polyline","cad_arcthrough","cad_arccenter","cad_rectangle","cad_circle","cad_threepoint","cad_preview","snap_toggle","snap_settings",
                       "cad_ortho","cad_cancel","cad_back","cad_finish"}) {
            auto* action=frame.findChild<QAction*>(QStringLiteral("zk.action.")+name);
            CHECK(action && !action->isEnabled() && !action->icon().isNull());
        }
    }
    frame.projectDocumentService()->newProject("Viewport regression");
    pump();
    CHECK(area->subWindowList().size() == 1);
    QPointer<QMdiSubWindow> first = area->currentSubWindow();
    CHECK(first && qobject_cast<RenderViewWidget*>(first->widget()));
    if (saveEnglish) {
        auto* english=frame.findChild<QAction*>("zk.action.viewcube_locale_en");
        CHECK(english && english->isEnabled());
        english->trigger();
        CHECK(qobject_cast<RenderViewWidget*>(first->widget())->viewCubeLocale()=="en");
        return 0;
    }
    QPointer<QWindow> input;
    for (auto* w : app.allWindows())
        if (w->objectName() == QStringLiteral("zk.render.input")) input = w;
    CHECK(input);
    add->trigger();
    pump();
    auto* second = area->currentSubWindow();
    CHECK(second && first != second);
    area->setViewMode(QMdiArea::SubWindowView);
    area->tileSubWindows();
    pump();
    if (app.arguments().contains("--snap") || (app.arguments().contains("--cad-command") || app.arguments().contains("--cad-desktop"))) {
        auto* a=qobject_cast<RenderViewWidget*>(first->widget());
        auto* b=qobject_cast<RenderViewWidget*>(second->widget());
        auto* toggle=frame.findChild<QAction*>("zk.action.snap_toggle");
        auto* settings=frame.findChild<QAction*>("zk.action.snap_settings");
        auto* doc=frame.projectDocumentService()->currentProject();
        QPointer<QWindow> other;
        for (auto* w:app.allWindows())
            if (w!=input && w->objectName()=="zk.render.input") other=w;
        CHECK(a && b && other && toggle && settings && doc && !toggle->isChecked());
        ZKApp::ProjectScene data;
        ZKApp::ProjectObject obj;
        obj.id="snap.point";
        obj.name="Snap point";
        obj.vertices={{0,0,0}};
        data.objects.insert(obj.id,obj);
        CHECK(doc->applyScene(data));
        const auto revision=frame.renderScene()->revision();
        const auto history=doc->historyBytes();
        area->setActiveSubWindow(first);
        CHECK(waitFor([&]{ return a->isReady() && b->isReady() &&
            a->sceneRevision()==revision && b->sceneRevision()==revision; }));
        CHECK(a->fitScene() && b->fitScene());
        pump();
        auto hover=[](QWindow* w,int offset=0){
            sendMouse(w,QEvent::MouseMove,{w->width()*.5+offset,w->height()*.5},Qt::NoButton);
        };
        auto marker=[](QWindow* w){ return w->findChild<QWindow*>("zk.snap.marker"); };
        QKeyEvent f3(QEvent::KeyPress,Qt::Key_F3,Qt::NoModifier);
        QCoreApplication::sendEvent(input,&f3);
        CHECK(toggle->isChecked());
        hover(input);
        CHECK(waitFor([&]{ return marker(input) && marker(input)->isVisible() &&
            marker(input)->property("snapPaintSerial").toInt()>0; }));
        QPointer<QWindow> mark=marker(input);
        CHECK(mark->property("snapId").toString()==obj.id);
        if ((app.arguments().contains("--cad-command") || app.arguments().contains("--cad-desktop"))) {
            auto* action=frame.findChild<QAction*>("zk.action.cad_preview");
            CHECK(action && action->isEnabled());
            auto click=[&](QPointF p) {
                sendMouse(input,QEvent::MouseButtonPress,p);
                sendMouse(input,QEvent::MouseButtonRelease,p);
            };
            const QPointF center(input->width()*.5,input->height()*.5);
            if (app.arguments().contains("--cad-desktop")) {
                // Explicit opt-in only. Exercise native pointer transitions and
                // require visible desktop pixels, not just a successful paint.
                const QPoint saved=QCursor::pos();
                const auto restore=qScopeGuard([saved]{QCursor::setPos(saved);});
                frame.raise();
                frame.activateWindow();
                pump();
                const QPoint c=center.toPoint();
                CHECK(input->width()>190 && input->height()>150);
                auto move=[&](QPoint p) {
                    QCursor::setPos(input->mapToGlobal(p));
                    pump();
                    return (input->mapFromGlobal(QCursor::pos())-p).manhattanLength()<=2;
                };
                QRect bounds;
                auto verify=[&](const char* name,QRect first,QRect second,bool shown,bool green=false) {
                    int stable=0;
                    for (int i=0;i<12;++i) {
                        pump();
                        const auto image=Benchmark::desktopSample(*input,bounds);
                        auto count=[&](QRect box,bool snap=false) {
                            const double sx=double(image.width())/input->width();
                            const double sy=double(image.height())/input->height();
                            const QRect pixels=QRectF(box.x()*sx,box.y()*sy,box.width()*sx,box.height()*sy)
                                .toAlignedRect().intersected(image.rect());
                            int hits=0;
                            for (int y=pixels.top();y<=pixels.bottom();++y)
                                for (int x=pixels.left();x<=pixels.right();++x) {
                                    auto color=image.pixelColor(x,y);
                                    if (snap ? color.green()>210 && color.red()<110 && color.blue()<180 :
                                        color.red()>225 && color.green()>150 && color.green()<220 && color.blue()<100)
                                        ++hits;
                                }
                            return hits;
                        };
                        const int body=count(first),tip=count(second);
                        const int glyph=count(QRect(c-QPoint(10,10),QSize(21,21)),true);
                        std::printf("desktop %s body=%d tip=%d green=%d\n",name,body,tip,glyph);
                        const bool ok=shown ? body>=12 && tip>=6 && (!green || glyph>=8) : !body && !tip;
                        stable=ok?stable+1:0;
                        if (stable==3) return true;
                    }
                    return false;
                };
                auto cancel=[&] {
                    QKeyEvent esc(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
                    QCoreApplication::sendEvent(input,&esc);
                };
                const QPoint end=c+QPoint(72,0);
                const QRect body(c+QPoint(14,-4),QSize(44,9));
                const QRect tip(end-QPoint(3,11),QSize(7,23));
                try {
                    CHECK(move(c));
                    CHECK(verify("baseline",body,tip,false));
                    for (bool snap:{true,false}) {
                        if (toggle->isChecked()!=snap) toggle->trigger();
                        action->trigger();
                        CHECK(move(c));
                        click(c);
                        CHECK(move(c+QPoint(32,0)) && move(end));
                        QEvent leave(QEvent::Leave);
                        QCoreApplication::sendEvent(input,&leave);
                        CHECK(verify(snap?"snap-free":"free",body,tip,true));
                        cancel();
                        CHECK(verify("cleared",body,tip,false));
                    }
                    auto* poly=frame.findChild<QAction*>("zk.action.cad_polyline");
                    CHECK(poly);
                    poly->trigger();
                    CHECK(move(c));
                    click(c);
                    CHECK(move(end));
                    click(end);
                    CHECK(move(end+QPoint(0,54)));
                    CHECK(verify("polyline",body,QRect(end+QPoint(-4,10),QSize(9,34)),true));
                    toggle->trigger();
                    CHECK(move(c));
                    CHECK(verify("snap-point",body,QRect(c+QPoint(13,-4),QSize(28,9)),true,true));
                    cancel();
                    CHECK(verify("cancel",body,tip,false));
                    CHECK(frame.renderScene()->revision()==revision && doc->historyBytes()==history);
                } catch (const std::exception& ex) {
                    std::fprintf(stderr,"desktop capture failed: %s\n",ex.what());
                    return 1;
                }
                return 0;
            }
            action->trigger();
            CHECK(action->isChecked());
            click(center+QPointF(2,0));
            CHECK(input->property("cadSource").toString()==obj.id);
            CHECK(input->property("cadPoint").toList().at(0).toDouble()==0.);
            hover(input,32);
            auto line=[&]{ return input->findChild<QWindow*>("zk.cad.preview"); };
            CHECK(waitFor([&]{return line() && line()->isVisible();}));
            click(center+QPointF(32,0));
            CHECK(!action->isChecked() && !line()->isVisible());
            CHECK(input->property("cadSource").toString().isEmpty());
            const auto xyz=input->property("cadPoint").toList();
            CHECK(xyz.size()==3 && std::abs(xyz[2].toDouble())<1e-8);
            action->trigger();
            click(center);
            hover(input,40);
            CHECK(waitFor([&]{return line()->isVisible();}));
            QKeyEvent cancel(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
            QCoreApplication::sendEvent(input,&cancel);
            CHECK(!line()->isVisible() && !action->isChecked());
            toggle->trigger();
            CHECK(!toggle->isChecked());
            const auto painted=line()->property("paintCount").toInt();
            action->trigger();
            click(center);
            hover(input,80);
            CHECK(waitFor([&]{return line()->isVisible() && line()->property("paintCount").toInt()>painted;}));
            CHECK(line()->mask().contains(center.toPoint()+QPoint(20,0)-line()->position()));
            auto right=[&] {
                sendMouse(input,QEvent::MouseButtonPress,center,Qt::RightButton);
                sendMouse(input,QEvent::MouseButtonRelease,center,Qt::RightButton);
            };
            right();
            auto* status=frame.findChild<QLabel*>("zk.status.message");
            CHECK(!action->isChecked() && !line()->isVisible() && status && !status->text().contains("指定终点"));
            action->trigger();
            area->setActiveSubWindow(second);
            pump();
            CHECK(!action->isChecked());
            CHECK(frame.renderScene()->revision()==revision && doc->historyBytes()==history);
            area->setActiveSubWindow(first);
            pump();
            auto* segment=frame.findChild<QAction*>("zk.action.cad_line");
            auto* path=frame.findChild<QAction*>("zk.action.cad_polyline");
            CHECK(segment && path);
            auto synced=[&] { return a->sceneRevision()==frame.renderScene()->revision() &&
                                      b->sceneRevision()==frame.renderScene()->revision(); };
            auto key=[&](int value) {
                QKeyEvent ev(QEvent::KeyPress,value,Qt::NoModifier);
                QCoreApplication::sendEvent(input,&ev);
            };
            auto* field=frame.findChild<QLineEdit*>("zk.cad.coordinates");
            auto* ortho=frame.findChild<QAction*>("zk.action.cad_ortho");
            CHECK(field && ortho && !ortho->isChecked());
            if (app.arguments().contains("--cad-lifecycle")) {
                auto* finish=frame.findChild<QAction*>("zk.action.cad_finish");
                auto* back=frame.findChild<QAction*>("zk.action.cad_back");
                auto* cancelAction=frame.findChild<QAction*>("zk.action.cad_cancel");
                auto* info=frame.findChild<QLabel*>("zk.cad.position");
                auto* menu=frame.findChild<QMenu*>("zk.cad.menu");
                auto* f3=frame.findChild<QToolButton*>("zk.status.snap");
                auto* f8=frame.findChild<QToolButton*>("zk.status.ortho");
                CHECK(finish && back && cancelAction && info && menu && f3 && f8);
                CHECK(f3->defaultAction()==toggle && f8->defaultAction()==ortho);
                CHECK(!finish->isEnabled() && !back->isEnabled() && !cancelAction->isEnabled());
                f3->click(); f8->click();
                CHECK(toggle->isChecked() && ortho->isChecked());
                f3->click(); f8->click();
                CHECK(!toggle->isChecked() && !ortho->isChecked());
                const auto initial=doc->scene().objects;
                path->trigger();
                CHECK(cancelAction->isEnabled() && !finish->isEnabled());
                hover(input,20);
                CHECK(info->isVisible() && info->text().contains("X "));
                sendMouse(input,QEvent::MouseButtonPress,center,Qt::RightButton,Qt::ShiftModifier);
                sendMouse(input,QEvent::MouseButtonRelease,center,Qt::RightButton,Qt::ShiftModifier);
                CHECK(waitFor([&]{return menu->isVisible();}));
                menu->hide();
                pump();
                CHECK(path->isChecked());
                cancelAction->trigger();
                for (int cycle=0;cycle<100;++cycle) {
                    if (cycle==0) path->trigger();
                    else key(Qt::Key_Return);
                    CHECK(path->isChecked() && field->isVisible());
                    click(center);
                    CHECK(back->isEnabled() && !finish->isEnabled());
                    click(center+QPointF(36,0));
                    CHECK(finish->isEnabled());
                    back->trigger();
                    CHECK(!finish->isEnabled());
                    click(center+QPointF(42,14));
                    finish->trigger();
                    CHECK(!path->isChecked() && !info->isVisible() && !field->isVisible());
                    CHECK(doc->scene().objects.size()==initial.size()+1);
                    CHECK(doc->undo() && doc->scene().objects==initial && waitFor(synced));
                    segment->trigger();
                    click(center);
                    hover(input,32);
                    cancelAction->trigger();
                    CHECK(doc->scene().objects==initial && !cancelAction->isEnabled());
                    CHECK(!line() || !line()->isVisible());
                    CHECK(input->findChildren<QWindow*>("zk.cad.preview").size()<=1);
                }
                auto submit=[&](QString text) {
                    field->setText(text);
                    field->returnPressed();
                };
                for (auto name:{"cad_arcthrough","cad_arccenter","cad_rectangle","cad_circle","cad_threepoint"}) {
                    auto* tool=frame.findChild<QAction*>(QStringLiteral("zk.action.")+name);
                    CHECK(tool && tool->isEnabled());
                    tool->trigger();
                    submit("0,0,0");
                    CHECK(tool->isChecked());
                    if (tool->objectName().endsWith("arccenter")) {
                        submit("2,0");
                        submit("0,3");
                    } else if (tool->objectName().endsWith("threepoint") || tool->objectName().endsWith("arcthrough")) {
                        submit("2,0");
                        submit("3,0");
                        CHECK(tool->isChecked() && field->hasSelectedText());
                        submit("1,1");
                    } else if (tool->objectName().endsWith("rectangle")) submit("@2,3");
                    else submit("2.5");
                    CHECK(!tool->isChecked() && doc->scene().objects.size()==initial.size()+1);
                    const auto id=frame.renderScene()->selectedId();
                    const auto object=doc->scene().objects.value(id);
                    const auto fieldKey=object.type=="cad.rectangle"?"width":"radius";
                    auto rowFor=[&]() {
                        if (!table->item(4,1) || table->item(4,1)->text()!=id) return -1;
                        for (int row=8;row<table->rowCount();++row)
                            if (table->item(row,1) && table->item(row,1)->data(Qt::UserRole).toString()==fieldKey) return row;
                        return -1;
                    };
                    CHECK(waitFor([&]{return synced() && rowFor()>=0;}));
                    table->cellDoubleClicked(rowFor(),1);
                    auto* editor=qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
                    CHECK(editor && editor->objectName()=="zk.cad.propertyEdit");
                    editor->setTextValue("3.75");
                    const auto fa=a->completedFrames(), fb=b->completedFrames();
                    QElapsedTimer propertyTimer;
                    propertyTimer.start();
                    editor->accept();
                    CHECK(waitFor([&]{return synced() && a->completedFrames()>fa && b->completedFrames()>fb &&
                        rowFor()>=0 && table->item(rowFor(),1)->text()=="3.75";}));
                    std::printf("cad property tool=%s dualViewMs=%.3f\n",name,propertyTimer.nsecsElapsed()/1e6);
                    CHECK(doc->undo() && doc->scene().objects.value(id)==object && waitFor(synced));
                    CHECK(doc->undo() && doc->scene().objects==initial && waitFor(synced));
                    key(Qt::Key_Return);
                    CHECK(tool->isChecked());
                    cancelAction->trigger();
                }
                std::puts("cad lifecycle completed=100 cancelled=100 undo=100");
                path->trigger();
                click(center);
                area->setActiveSubWindow(second);
                pump();
                CHECK(!path->isChecked() && !field->isVisible());
                plan->trigger();
                pump();
                CHECK(!segment->isEnabled() && !toggle->isEnabled() && !ortho->isEnabled());
                area->setActiveSubWindow(first);
                pump();
                path->trigger();
                CHECK(path->isChecked());
                CHECK(frame.projectDocumentService()->closeCurrentProject());
                pump();
                CHECK(!field->isVisible() && !cancelAction->isEnabled() && !segment->isEnabled());
                return 0;
            }
            auto stroke=[&](int code,QString text=QString()) {
                if (!field->hasFocus() || QApplication::focusObject()!=field) return false;
                QKeyEvent press(QEvent::KeyPress,code,Qt::NoModifier,text);
                QCoreApplication::sendEvent(QApplication::focusObject(),&press);
                if (QApplication::focusObject()==field) {
                    QKeyEvent release(QEvent::KeyRelease,code,Qt::NoModifier,text);
                    QCoreApplication::sendEvent(field,&release);
                }
                return true;
            };
            auto type=[&](const QString& text) {
                for (QChar ch:text)
                    if (!stroke(ch.unicode(),QString(ch))) return false;
                if (!stroke(Qt::Key_Return,"\r")) return false;
                pump();
                return true;
            };
            auto clickEntry=[&] {
                const auto point=field->mapTo(&frame,field->rect().center());
                sendMouse(frame.windowHandle(),QEvent::MouseButtonPress,point);
                sendMouse(frame.windowHandle(),QEvent::MouseButtonRelease,point);
                return waitFor([&]{return field->isVisible() && field->hasFocus() && QApplication::focusObject()==field;});
            };
            path->trigger();
            pump();
            CHECK(field->isVisible());
            key(Qt::Key_F8);
            CHECK(ortho->isChecked());
            auto pressF3=[&](QObject* target,bool repeat=false) {
                for (auto phase:{QEvent::ShortcutOverride,QEvent::KeyPress,QEvent::KeyRelease}) {
                    QKeyEvent event(phase,Qt::Key_F3,Qt::NoModifier,QString(),repeat);
                    QCoreApplication::sendEvent(target,&event);
                }
            };
            CHECK(!toggle->isChecked());
            pressF3(input);
            CHECK(toggle->isChecked() && path->isChecked());
            pressF3(input,true);
            CHECK(toggle->isChecked() && path->isChecked());
            pressF3(input);
            CHECK(!toggle->isChecked() && path->isChecked());
            QKeyEvent digit(QEvent::KeyPress,Qt::Key_1,Qt::NoModifier,"1");
            QCoreApplication::sendEvent(input,&digit);
            QEvent deactivate(QEvent::WindowDeactivate);
            QCoreApplication::sendEvent(input,&deactivate);
            pump();
            CHECK(path->isChecked() && field->isVisible() && field->text()=="1");
            CHECK(QApplication::focusObject()==field);
            const auto cursor=field->cursorPosition();
            pressF3(field);
            CHECK(toggle->isChecked() && field->text()=="1" && field->cursorPosition()==cursor);
            pressF3(field);
            CHECK(!toggle->isChecked() && ortho->isChecked() && path->isChecked() && field->hasFocus());
            CHECK(type("00,200,0"));
            CHECK(field->text().isEmpty() && path->isChecked());
            CHECK(type("@10,5,0"));
            CHECK(type("@1,1"));
            CHECK(stroke(Qt::Key_Backspace));
            CHECK(type("@10<90"));
            CHECK(type(""));
            CHECK(!path->isChecked() && !field->isVisible() && waitFor(synced));
            const auto exact=doc->scene().objects.value(frame.renderScene()->selectedId());
            CHECK(exact.vertices.size()==3);
            CHECK((exact.vertices[1]==ZKApp::ProjectPoint{110,205,0}));
            CHECK((exact.vertices[2]==ZKApp::ProjectPoint{110,215,0}));
            CHECK(doc->undo() && waitFor(synced));
            segment->trigger();
            click(center);
            click(center+QPointF(42,16));
            CHECK(!segment->isChecked() && waitFor(synced));
            const auto constrained=doc->scene().objects.value(frame.renderScene()->selectedId());
            CHECK(constrained.vertices.size()==2);
            const auto delta=constrained.vertices[1]-constrained.vertices[0];
            CHECK((delta.x==0 || delta.y==0) && delta.z==0);
            CHECK(doc->undo() && waitFor(synced));
            toggle->trigger();
            path->trigger();
            pump();
            CHECK(clickEntry());
            QCoreApplication::sendEvent(input,&deactivate);
            pump();
            CHECK(path->isChecked() && field->isVisible());
            CHECK(type("@1,2"));
            CHECK(field->hasSelectedText() && doc->scene().objects.size()==1);
            CHECK(type("1,2,0"));
            CHECK(path->isChecked() && field->isVisible() && field->text().isEmpty());
            CHECK(input->property("cadPoint").toList()==QVariantList({1.,2.,0.}));
            CHECK(waitFor(synced));
            hover(input,1);
            const bool snapped=waitFor([&]{return marker(input) && marker(input)->isVisible()
                && marker(input)->property("snapId").toString()==obj.id;});
            if (!snapped)
                std::fprintf(stderr,"hover timeout: command=%d field=%d active=%d F3=%d builds=%d ready=%d synced=%d\n",
                    path->isChecked(),field->isVisible(),area->currentSubWindow()==first,toggle->isChecked(),
                    input->property("snapBuilds").toInt(),a->isReady(),synced());
            CHECK(snapped);
            click({input->width()*.5+1,input->height()*.5});
            CHECK(input->property("cadSource").toString()==obj.id);
            key(Qt::Key_Escape);
            toggle->trigger();
            key(Qt::Key_F8);
            CHECK(!ortho->isChecked());
            segment->trigger();
            click(center);
            click(center+QPointF(40,0));
            CHECK(!segment->isChecked() && doc->scene().objects.size()==2 && waitFor(synced));
            const auto id=frame.renderScene()->selectedId();
            CHECK(doc->scene().objects.value(id).type=="cad.line");
            CHECK(doc->undo() && doc->scene().objects.size()==1 && waitFor(synced));
            CHECK(doc->redo() && doc->scene().objects.contains(id) && waitFor(synced));
            for (int mode=0;mode<3;++mode) {
                const auto before=doc->scene().objects;
                path->trigger();
                click(center);
                click(center+QPointF(50,0));
                click(center+QPointF(50,30));
                key(Qt::Key_Backspace);
                click(center+QPointF(60,40));
                CHECK(path->isChecked() && doc->scene().objects==before);
                if (!mode) key(Qt::Key_Escape);
                else if (mode==1) key(Qt::Key_Return);
                else right();
                CHECK(!path->isChecked() && !line()->isVisible());
                if (mode) {
                    const auto item=doc->scene().objects.value(frame.renderScene()->selectedId());
                    CHECK(item.type=="cad.polyline" && item.vertices.size()==3 && waitFor(synced));
                    CHECK(doc->undo() && waitFor(synced));
                }
                CHECK(doc->scene().objects==before);
            }
            return 0;
        }
        const double cold=mark->property("snapPaintMs").toDouble();
        QVector<double> paints;
        for (int i=0;i<40;++i) {
            const auto prev=mark->property("snapPaintSerial").toULongLong();
            hover(input,i%2?1:-1);
            QElapsedTimer timer;
            timer.start();
            while (mark && mark->property("snapPaintSerial").toULongLong()==prev && timer.elapsed()<2000)
                QCoreApplication::processEvents(QEventLoop::AllEvents,2);
            CHECK(mark && mark->isVisible() && mark->property("snapPaintSerial").toULongLong()>prev);
            paints.append(mark->property("snapPaintMs").toDouble());
        }
        std::sort(paints.begin(),paints.end());
        std::printf("snap coldMs=%.3f paintP95Ms=%.3f samples=40 builds=%d\n",
                    cold,paints[37],input->property("snapBuilds").toInt());
        CHECK(input->property("snapBuilds").toInt()==1);
        CHECK(a->setLayerVisible(ZKRender::SceneLayer::Equipment,false));
        CHECK(waitFor([&]{return !mark->isVisible();}));
        hover(input);
        pump();
        CHECK(!mark->isVisible());
        area->setActiveSubWindow(second);
        pump();
        hover(other);
        CHECK(waitFor([&]{return marker(other) && marker(other)->isVisible();}));
        CHECK(other->property("snapBuilds").toInt()==1);
        QKeyEvent esc(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
        QCoreApplication::sendEvent(other,&esc);
        CHECK(!marker(other)->isVisible());
        bool configured=false;
        QTimer::singleShot(0,[&] {
            auto* d=qobject_cast<QDialog*>(QApplication::activeModalWidget());
            if (!d) return;
            if (auto* box=d->findChild<QCheckBox*>("zk.snap.kind.1")) {
                box->setChecked(false);
                configured=true;
            }
            d->accept();
        });
        settings->trigger();
        CHECK(configured);
        hover(other);
        pump();
        CHECK(!marker(other)->isVisible());
        toggle->trigger();
        CHECK(!toggle->isChecked() && frame.renderScene()->revision()==revision && doc->historyBytes()==history);
        return 0;
    }
    if (app.arguments().contains("--quality")) {
        auto* a = qobject_cast<RenderViewWidget*>(first->widget());
        auto* b = qobject_cast<RenderViewWidget*>(second->widget());
        auto* low = frame.findChild<QAction*>("zk.action.quality_performance");
        auto* high = frame.findChild<QAction*>("zk.action.quality_quality");
        auto* medium = frame.findChild<QAction*>("zk.action.quality_balanced");
        auto* ultra = frame.findChild<QAction*>("zk.action.quality_ultra");
        auto* automatic = frame.findChild<QAction*>("zk.action.quality_auto");
        auto* demo = frame.findChild<QAction*>("zk.action.scene_example");
        CHECK(a && b && low && high && medium && ultra && automatic && demo && low->isEnabled());
        demo->trigger();
        CHECK(waitFor([&]{return a->objectAt(a->rect().center())=="demo.building" &&
                                 b->objectAt(b->rect().center())=="demo.building";}));
        auto revision = a->sceneRevision();
        auto before = a->cameraDiagnostics();
        auto other = b->quality();
        auto* doc = frame.projectDocumentService()->currentProject();
        doc->setDirty(false);
        area->setActiveSubWindow(first);
        pump();
        auto mark = a->completedFrames();
        low->trigger();
        CHECK(waitFor([&]{return a->completedFrames()>mark;}));
        CHECK(low->isChecked() && a->quality()==RenderQualityPreset::Performance);
        CHECK(!a->isLayerVisible(ZKRender::SceneLayer::Atmosphere));
        CHECK(a->sceneDiagnostics().value("shadowTriangles").toInt()==0);
        medium->trigger();
        CHECK(a->quality()==RenderQualityPreset::Balanced && a->isLayerVisible(ZKRender::SceneLayer::Atmosphere));
        high->trigger();
        CHECK(a->quality()==RenderQualityPreset::Quality);
        CHECK(a->sceneDiagnostics().value("shadowTriangles").toInt()>0);
        ultra->trigger();
        CHECK(a->quality()==RenderQualityPreset::Ultra && b->quality()==other);
        CHECK(a->cameraDiagnostics()==before && a->sceneRevision()==revision && !doc->isDirty());
        CHECK(a->objectAt(a->rect().center())=="demo.building");
        area->setActiveSubWindow(second);
        pump();
        low->trigger();
        area->setActiveSubWindow(first);
        pump();
        CHECK(ultra->isChecked() && b->quality()==RenderQualityPreset::Performance);
        automatic->trigger();
        CHECK(a->quality()==RenderQualityPreset::Automatic && !doc->isDirty());
        plan->trigger();
        CHECK(!automatic->isEnabled() && !low->isEnabled() && !ultra->isEnabled());
        return 0;
    }
    if (app.arguments().contains("--navigation")) {
        auto* a=qobject_cast<RenderViewWidget*>(first->widget());
        auto* b=qobject_cast<RenderViewWidget*>(second->widget());
        auto* sync=frame.findChild<QAction*>("zk.action.sync_camera");
        auto* cube=input->findChild<QWindow*>("zk.render.viewcube");
        CHECK(a && b && cube && sync && sync->isEnabled());
        CHECK(a->viewCubeLocale()=="en" && b->viewCubeLocale()=="en");
        auto* chinese=frame.findChild<QAction*>("zk.action.viewcube_locale_zh");
        CHECK(chinese && chinese->isEnabled());
        chinese->trigger();
        CHECK(a->viewCubeLocale()=="zh-CN" && b->viewCubeLocale()=="zh-CN");
        const auto originalQuality=a->quality();
        CHECK(a->setQuality(RenderQualityPreset::Performance) && a->setBackgroundColor(Qt::white));
        pump();
        const auto home=b->cameraDiagnostics();
        const auto revision=a->sceneRevision();
        CHECK(!a->standardView(0,0,0) && !a->standardView(2,0,0));
        CHECK(a->standardView(0,0,1));
        CHECK(waitFor([&]{
            auto camera=a->cameraDiagnostics();
            return qAbs(camera.value("eye").toArray().at(2).toDouble()-
                        camera.value("distance").toDouble())<1.e-9;
        }));
        CHECK(b->cameraDiagnostics()==home && a->sceneRevision()==revision);
#ifdef Q_OS_WIN
        // Sample the native child over Vulkan, outside the top face label.
        // Checking renderOverlay() or the mask alone misses black blits.
        if (QGuiApplication::platformName()=="windows") {
            CHECK(waitFor([&]{
                if (!cube->isExposed() || !cube->screen()) return false;
                const auto image=cube->screen()->grabWindow(cube->winId()).toImage();
                if (image.isNull()) return false;
                const auto face=image.pixelColor(image.width()*58/100,image.height()*39/100);
                return face.red()>100 && face.green()>100 && face.blue()>100;
            }));
        }
#endif
        CHECK(a->setBackgroundColor(QColor("#1a1a1a")) && a->setQuality(originalQuality));
        // Exercise the native input mask and actual camera, including up.
        // A roll can leave both eye and center unchanged even when it succeeds.
        const auto topCamera=a->cameraDiagnostics();
        const QPoint cw(cube->width()-15,15), ccw(cube->width()-47,15);
        for (const auto point:{cw,ccw}) {
            sendMouse(input,QEvent::MouseMove,cube->position()+point,Qt::NoButton);
            CHECK(waitFor([&]{return cube->mask().contains(point);}));
            sendMouse(cube,QEvent::MouseButtonPress,point);
            sendMouse(cube,QEvent::MouseButtonRelease,point);
            CHECK(waitFor([&]{
                const auto up=a->cameraDiagnostics().value("up").toArray();
                return up.size()==3 && qAbs(up[0].toDouble()-(point==cw?-1.:0.))<1.e-5 &&
                       qAbs(up[1].toDouble()-(point==cw?0.:1.))<1.e-5 &&
                       qAbs(up[2].toDouble())<1.e-5;
            }));
            const auto rolled=a->cameraDiagnostics();
            for (const auto key:{"eye","center"}) {
                const auto before=topCamera.value(key).toArray(), after=rolled.value(key).toArray();
                CHECK(before.size()==3 && after.size()==3);
                for (int axis=0;axis<3;++axis)
                    CHECK(qAbs(before[axis].toDouble()-after[axis].toDouble())<1.e-5);
            }
            CHECK(qAbs(rolled.value("distance").toDouble()-topCamera.value("distance").toDouble())<1.e-6);
            CHECK(b->cameraDiagnostics()==home && a->sceneRevision()==revision);
        }
        // Clockwise drag on the top-view band, then reverse. Check the
        // actual camera independently of the overlay's internal pose.
        const double side=cube->width();
        const auto onBand=[&](double degrees) {
            const double rad=degrees*std::acos(-1.)/180.;
            return QPointF(side*(.5+.412*std::sin(rad)),
                           side*(.525-.412*std::cos(rad))+qMax(0.,30.-.03*side));
        };
        for (int sign:{1,-1}) {
            const auto from=onBand(sign>0?35.:65.);
            const auto to=onBand(sign>0?65.:35.);
            CHECK(waitFor([&]{return cube->mask().contains(from.toPoint());}));
            sendMouse(cube,QEvent::MouseButtonPress,from);
            sendMouse(cube,QEvent::MouseMove,onBand(50.));
            sendMouse(cube,QEvent::MouseButtonRelease,to);
            CHECK(waitFor([&]{
                const auto camera=a->cameraDiagnostics();
                const auto up=camera.value("up").toArray();
                return up.size()==3 && qAbs(up[0].toDouble()-(sign>0?-.5:0.))<1.e-4 &&
                    qAbs(up[1].toDouble()-(sign>0?std::sqrt(.75):1.))<1.e-4 &&
                    qAbs(camera.value("distance").toDouble()-topCamera.value("distance").toDouble())<1.e-5;
            }));
            CHECK(a->sceneRevision()==revision && b->cameraDiagnostics()==home);
        }
        const QPoint reset(15,15);
        sendMouse(input,QEvent::MouseMove,cube->position()+reset,Qt::NoButton);
        CHECK(waitFor([&]{return cube->mask().contains(reset);}));
        sendMouse(cube,QEvent::MouseButtonPress,reset);
        sendMouse(cube,QEvent::MouseButtonRelease,reset);
        CHECK(area->currentSubWindow()==first && a->cameraDiagnostics()==home);
        CHECK(a->standardView(1,0,0));
        CHECK(waitFor([&]{return a->cameraDiagnostics().value("eye").toArray().at(0).toDouble()>1.;}));
        QKeyEvent stop(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
        QCoreApplication::sendEvent(input,&stop);
        sync->trigger();
        CHECK(a->cameraDiagnostics()==b->cameraDiagnostics());
        const auto copied=b->cameraDiagnostics();
        a->resetCamera();
        CHECK(b->cameraDiagnostics()==copied && a->cameraDiagnostics()==home);
        CHECK(a->sceneRevision()==revision && b->sceneRevision()==revision);
        auto* parallel=frame.findChild<QAction*>("zk.action.orthographic");
        auto* windowZoom=frame.findChild<QAction*>("zk.action.zoom_window");
        auto* locate=frame.findChild<QAction*>("zk.action.fit_selection");
        CHECK(parallel && windowZoom && locate && !a->fitSelection());
        parallel->trigger();
        CHECK(a->isOrthographic() && !b->isOrthographic());
        auto* prev=frame.findChild<QAction*>("zk.action.previous_view");
        auto* next=frame.findChild<QAction*>("zk.action.next_view");
        CHECK(prev && next && frame.findChild<QAction*>("zk.action.mouse_navigation"));
        const auto bookmark=QJsonDocument::fromJson(QJsonDocument(a->viewState()).toJson()).object();
        prev->trigger();
        CHECK(!a->isOrthographic() && !parallel->isChecked());
        next->trigger();
        CHECK(a->viewState()==bookmark && parallel->isChecked());
        CHECK(!a->restoreView({}) && a->viewState()==bookmark);
        CHECK(a->setOrthographic(false) && a->restoreView(bookmark));
        CHECK(!a->stepView(1) && b->cameraDiagnostics()==copied);
        sync->trigger();
        CHECK(b->isOrthographic());
        const QPointF p(input->width()*.25,input->height()*.25);
        const auto before=a->cameraDiagnostics();
        windowZoom->trigger();
        sendMouse(input,QEvent::MouseButtonPress,p);
        sendMouse(input,QEvent::MouseMove,p*3);
        auto* zoomOutline=input->findChild<QWindow*>("zk.zoom.outline");
        CHECK(zoomOutline && zoomOutline->isVisible() && !zoomOutline->mask().contains(
            QRect(QPoint(),zoomOutline->size()).center()));
        QKeyEvent cancel(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
        QCoreApplication::sendEvent(input,&cancel);
        sendMouse(input,QEvent::MouseButtonRelease,p*3);
        CHECK(a->cameraDiagnostics()==before && !zoomOutline->isVisible());
        windowZoom->trigger();
        sendMouse(input,QEvent::MouseButtonPress,p);
        sendMouse(input,QEvent::MouseMove,p+QPointF(3,20));
        sendMouse(input,QEvent::MouseButtonRelease,p+QPointF(3,20));
        CHECK(a->cameraDiagnostics()==before && a->sceneRevision()==revision);
        windowZoom->trigger();
        sendMouse(input,QEvent::MouseButtonPress,p*3);
        sendMouse(input,QEvent::MouseMove,p);
        sendMouse(input,QEvent::MouseButtonRelease,p);
        CHECK(qAbs(a->cameraDiagnostics().value("distance").toDouble()-
                   before.value("distance").toDouble()*.5)<1.e-7);
        const auto framed=a->cameraDiagnostics();
        a->setMouseNavigation(1,false,1.);
        QWheelEvent wheel(p,input->mapToGlobal(p.toPoint()),{},QPoint(0,120),
                          Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);
        QCoreApplication::sendEvent(input,&wheel);
        CHECK(a->cameraDiagnostics().value("distance").toDouble()<framed.value("distance").toDouble());
        CHECK(b->cameraDiagnostics()==before && a->sceneRevision()==revision);
        a->setMouseNavigation(1,true,1.);
        const auto oldDistance=a->cameraDiagnostics().value("distance").toDouble();
        QCoreApplication::sendEvent(input,&wheel);
        CHECK(a->cameraDiagnostics().value("distance").toDouble()>oldDistance);
        for (double speed : {.25,3.}) {
            const double start=a->cameraDiagnostics().value("distance").toDouble();
            for (bool reverse : {false,true}) {
                a->setMouseNavigation(1,reverse,speed);
                QCoreApplication::sendEvent(input,&wheel);
                const double actual=a->cameraDiagnostics().value("distance").toDouble();
                CHECK(qAbs(actual/start-(reverse ? 1. : std::exp(-.18*speed)))<1.e-7);
            }
        }
        CHECK(b->cameraDiagnostics()==before && a->sceneRevision()==revision);
        const auto oldCenter=a->cameraDiagnostics().value("center");
        sendMouse(input,QEvent::MouseButtonPress,p,Qt::MiddleButton);
        sendMouse(input,QEvent::MouseMove,p*1.25,Qt::MiddleButton);
        sendMouse(input,QEvent::MouseButtonRelease,p*1.25,Qt::MiddleButton);
        CHECK(a->cameraDiagnostics().value("center")!=oldCenter);
        a->setMouseNavigation(1,false,1.);
        parallel->trigger();
        CHECK(!a->isOrthographic() && b->isOrthographic());
        a->resetCamera();
        auto* demo=frame.findChild<QAction*>("zk.action.scene_example");
        CHECK(demo);
        demo->trigger();
        CHECK(waitFor([&]{return a->objectAt(a->rect().center())=="demo.building";}));
        const auto loaded=a->sceneRevision();
        sendMouse(input,QEvent::MouseButtonPress,p*2);
        sendMouse(input,QEvent::MouseButtonRelease,p*2);
        CHECK(waitFor([&]{return a->sceneRevision()!=loaded;}));
        const auto selected=a->sceneRevision();
        locate->trigger();
        CHECK(a->cameraDiagnostics()!=home && a->sceneRevision()==selected);
        CHECK(a->objectAt(a->rect().center())=="demo.building");
        a->setMouseNavigation(3,false,1.);
        const auto located=a->cameraDiagnostics();
        sendMouse(input,QEvent::MouseButtonPress,p,Qt::MiddleButton,Qt::ShiftModifier);
        sendMouse(input,QEvent::MouseMove,p*1.25,Qt::MiddleButton,Qt::ShiftModifier);
        sendMouse(input,QEvent::MouseButtonRelease,p*1.25,Qt::MiddleButton,Qt::ShiftModifier);
        CHECK(a->cameraDiagnostics()!=located && a->sceneRevision()==selected);
        CHECK(a->objectAt(a->rect().center())=="demo.building");
        const auto rotated=a->cameraDiagnostics();
        sendMouse(input,QEvent::MouseButtonDblClick,p,Qt::MiddleButton);
        sendMouse(input,QEvent::MouseButtonRelease,p,Qt::MiddleButton);
        CHECK(a->cameraDiagnostics()!=rotated && a->sceneRevision()==selected);
        // Drive the actual menu bindings with the isolated project settings.
        const auto untouched=b->viewState();
        const auto initial=a->viewState();
        auto choose=[&](bool frames,const QString& label) {
            const auto pos=frames ? QPointF(cube->width()*.5,cube->height()-13.)
                                  : QPointF(cube->width()*.5,cube->width()*.525+qMax(0.,30.-.03*cube->width()));
            const auto button=frames ? Qt::LeftButton : Qt::RightButton;
            sendMouse(cube,QEvent::MouseButtonPress,pos,button);
            sendMouse(cube,QEvent::MouseButtonRelease,pos,button);
            auto* menu=qobject_cast<QMenu*>(QApplication::activePopupWidget());
            if (!menu || menu->objectName()!=(frames?"zk.cube.frames":"zk.cube.context")) return false;
            for (auto* action:menu->actions()) {
                if (!action->isEnabled() || action->text()!=label) continue;
                action->trigger();
                menu->close();
                pump();
                return true;
            }
            menu->close();
            return false;
        };
        CHECK(choose(false,"设置当前视图为主视图"));
        CHECK(choose(false,a->isOrthographic()?"透视投影":"平行投影"));
        CHECK(a->isOrthographic()!=initial.value("orthographic").toBool());
        CHECK(choose(false,"转到主视图"));
        CHECK(a->isOrthographic()==initial.value("orthographic").toBool());
        CHECK(choose(true,"按当前视图定义 UCS"));
        CHECK(choose(true,"WCS") && choose(true,"UCS") && choose(true,"WCS"));
        CHECK(choose(false,"重置主视图"));
        CHECK(choose(false,"显示罗盘"));
        const int compactHeight=cube->height();
        CHECK(choose(false,"显示罗盘"));
        CHECK(cube->height()>compactHeight && b->viewState()==untouched);
        auto* section=frame.findChild<QAction*>("zk.action.new_section_viewport");
        CHECK(section);
        auto cubeCount=[] {
            int n=0;
            for (auto* w:QGuiApplication::allWindows())
                if (w->objectName()=="zk.render.viewcube") ++n;
            return n;
        };
        CHECK(cubeCount()==2);
        for (auto* action : {plan,section}) {
            const auto count=area->subWindowList().size();
            CHECK(action->isEnabled());
            action->trigger();
            pump();
            auto* pane=area->currentSubWindow();
            CHECK(pane && area->subWindowList().size()==count+1);
            CHECK(!qobject_cast<RenderViewWidget*>(pane->widget()) && cubeCount()==2);
            CHECK(!pane->widget()->findChild<QWindow*>("zk.render.viewcube"));
        }
        return 0;
    }
    if (app.arguments().contains("--camera")) {
        auto* reset = frame.findChild<QAction*>("zk.action.reset_camera");
        auto* fit = frame.findChild<QAction*>("zk.action.fit_scene");
        auto* demo = frame.findChild<QAction*>("zk.action.scene_example");
        auto* a = qobject_cast<RenderViewWidget*>(first->widget());
        auto* b = qobject_cast<RenderViewWidget*>(second->widget());
        CHECK(reset && fit && demo && a && b && reset->isEnabled() && fit->isEnabled());
        CHECK(!a->fitScene());
        demo->trigger();
        CHECK(waitFor([&] { return a->objectAt(a->rect().center())=="demo.building" &&
                                   b->objectAt(b->rect().center())=="demo.building"; }));
        const auto homeA = a->cameraDiagnostics(), homeB = b->cameraDiagnostics();
        const auto revision = a->sceneRevision();
        const auto start = a->completedFrames();
        const QPointF pos(input->width()*.5,input->height()*.25);
        const QPointF end(input->width()*.5,input->height()*.5);
        sendMouse(input,QEvent::MouseButtonPress,pos,Qt::RightButton);
        sendMouse(input,QEvent::MouseMove,end,Qt::RightButton);
        sendMouse(input,QEvent::MouseButtonRelease,end,Qt::RightButton);
        CHECK(waitFor([&] { return a->completedFrames()>start && a->cameraDiagnostics()!=homeA; }));
        const auto zoomed = a->cameraDiagnostics();
        CHECK(zoomed.value("distance").toDouble()>zoomed.value("near").toDouble() &&
              zoomed.value("distance").toDouble()<homeA.value("distance").toDouble());
        CHECK(area->currentSubWindow()==first && b->cameraDiagnostics()==homeB);
        CHECK(a->objectAt(a->rect().center())=="demo.building");
        const auto zoomFrame = a->completedFrames();
        fit->trigger();
        CHECK(waitFor([&]{return a->completedFrames()>zoomFrame && a->cameraDiagnostics()!=zoomed;}));
        CHECK(b->cameraDiagnostics()==homeB);
        const auto fitted = a->cameraDiagnostics();
        reset->trigger();
        CHECK(a->cameraDiagnostics()==homeA);
        QKeyEvent all(QEvent::KeyPress,Qt::Key_Home,Qt::ShiftModifier);
        QCoreApplication::sendEvent(input,&all);
        CHECK(qAbs(a->cameraDiagnostics().value("distance").toDouble()-
                   fitted.value("distance").toDouble())<1.e-7);
        CHECK(a->cameraDiagnostics().value("center")==fitted.value("center"));
        QKeyEvent home(QEvent::KeyPress,Qt::Key_Home,Qt::NoModifier);
        QCoreApplication::sendEvent(input,&home);
        CHECK(a->cameraDiagnostics()==homeA && a->sceneRevision()==revision);
        area->setActiveSubWindow(second);
        fit->trigger();
        auto surviving = b->cameraDiagnostics();
        CHECK(surviving!=homeB && a->cameraDiagnostics()==homeA);
        first->close();
        CHECK(waitFor([&]{return !first;}));
        CHECK(b->cameraDiagnostics()==surviving);
        add->trigger();
        pump();
        auto* c = qobject_cast<RenderViewWidget*>(area->currentSubWindow()->widget());
        CHECK(c && c!=b && waitFor([&]{return c->objectAt(c->rect().center())=="demo.building";}));
        CHECK(c->cameraDiagnostics()==homeA && b->cameraDiagnostics()==surviving);
        plan->trigger();
        CHECK(!fit->isEnabled() && !reset->isEnabled());
        return 0;
    }
    if (app.arguments().contains("--selection-scale")) {
        qputenv("ZK_SELECTION_PROFILE","1");
        const auto args=app.arguments();
        const int n=args.value(args.indexOf("--selection-scale")+1).toInt();
        CHECK(n>=10 && n<=1000000);
        auto* left=qobject_cast<RenderViewWidget*>(first->widget());
        auto* right=qobject_cast<RenderViewWidget*>(second->widget());
        auto* doc=frame.projectDocumentService()->currentProject();
        auto* model=frame.renderScene();
        CHECK(left && right && doc && model);
        auto ready=[&] {
            return tree->property("zkPanelRevision").toULongLong()==model->revision() &&
                   left->sceneRevision()==model->revision() && right->sceneRevision()==model->revision();
        };
        QElapsedTimer wall;
        wall.start();
        CHECK(doc->applyScene(mixedProject(n)) && model->objects().size()==n);
        while (!ready() && wall.elapsed()<180000) pump();
        CHECK(ready());
        const auto history=doc->historyBytes();
        const bool dirty=doc->isDirty();
        const auto ids=model->objects().keys();
        for (int round=1;round<=3;++round) {
            for (int step=0;step<5;++step) {
                const char* names[]={"all","remove","add","single","clear"};
                const auto l=left->completedFrames(), r=right->completedFrames();
                wall.restart();
                if (step==0) CHECK(model->setSelection(ids));
                else if (step<=2) CHECK(ZKRender::selectHit(*model,"0",Qt::ControlModifier));
                else CHECK(model->select(step==3 ? QStringLiteral("0") : QString{}));
                const double commit=wall.nsecsElapsed()/1.e6;
                auto done=[&] { return ready() && left->completedFrames()>l && right->completedFrames()>r; };
                while (!done() && wall.elapsed()<60000) QCoreApplication::processEvents(QEventLoop::AllEvents,2);
                const double total=wall.nsecsElapsed()/1.e6;
                CHECK(done());
                const auto mode=tree->property("zkMirrorMode").toString();
                if (!step) CHECK(mode=="layers");
                if (step==1 || step==2) CHECK(mode=="delta");
                const int expected=step==4 ? 0 : step==3 ? 1 : n-int(step==1);
                CHECK(model->selectedIds().size()==expected);
                int rows=0;
                const auto ranges=tree->selectionModel()->selection();
                for (const auto& range:ranges) rows+=range.height();
                if (expected) {
                    CHECK(rows==expected && tree->currentItem() && tree->currentItem()->isSelected());
                    CHECK(tree->currentItem()->data(0,Qt::UserRole+1).toString()==model->selectedId());
                } else {
                    for (auto* row:tree->selectedItems()) CHECK(row->data(0,Qt::UserRole+1).toString().isEmpty());
                }
                CHECK(doc->historyBytes()==history && doc->isDirty()==dirty);
                auto result=QJsonObject::fromVariantMap(tree->property("zkPanelMetrics").toMap());
                CHECK(result.contains("treeMs"));
                result["n"]=n;
                result["round"]=round;
                result["op"]=QString::fromLatin1(names[step]);
                result["revision"]=qint64(model->revision());
                result["mode"]=mode;
                result["commitMs"]=commit;
                result["hostMs"]=total;
                result["selected"]=expected;
                std::printf("selection-host %s\n",QJsonDocument(result).toJson(QJsonDocument::Compact).constData());
            }
        }
        return 0;
    }
    if (app.arguments().contains("--project-scale")) {
        using namespace ZKApp;
        const auto args = app.arguments();
        const int count = args.value(args.indexOf("--project-scale")+1).toInt();
        CHECK(count>0 && count<=100000);
        auto* left = qobject_cast<RenderViewWidget*>(first->widget());
        auto* right = qobject_cast<RenderViewWidget*>(second->widget());
        auto* doc = frame.projectDocumentService()->currentProject();
        CHECK(left && right && doc);
        const auto scene = mixedProject(count);
        CHECK(doc->applyScene(scene));
        CHECK(waitFor([&]{ return left->sceneRevision() && left->sceneRevision()==right->sceneRevision(); }));
        pump();
        CHECK(left->completedFrames() && right->completedFrames());
        for (int i=0;i<5;++i) {
            auto object = doc->scene().objects.value("0");
            object.name = QString("panel-%1").arg(i);
            object.color = i%2 ? "#165035" : "#ef8844";
            const auto revision = left->sceneRevision();
            QElapsedTimer elapsed;
            elapsed.start();
            if (i<3) CHECK(doc->updateObject(object));
            else if (i==3) CHECK(doc->undo());
            else CHECK(doc->redo());
            const double commit = elapsed.nsecsElapsed()/1.e6;
            auto framesA = left->completedFrames(), framesB = right->completedFrames();
            while (elapsed.elapsed()<10000 && (left->sceneRevision()<=revision || right->sceneRevision()<=revision ||
                   left->completedFrames()<=framesA || right->completedFrames()<=framesB))
                QCoreApplication::processEvents(QEventLoop::AllEvents,2);
            const double wall = elapsed.nsecsElapsed()/1.e6;
            CHECK(left->sceneRevision()>revision && left->sceneRevision()==right->sceneRevision());
            CHECK(left->completedFrames()>framesA && right->completedFrames()>framesB);
            CHECK(left->rebuiltBlocks()==1 && right->rebuiltBlocks()==1);
            const auto expected = QString("panel-%1").arg(i<3 ? i : i-2);
            CHECK(doc->scene().objects.value("0").name==expected);
            CHECK(tree->findItems(expected, Qt::MatchExactly|Qt::MatchRecursive).size()==1);
            std::printf("op=%s ",i<3 ? "edit" : (i==3 ? "undo" : "redo"));
            std::printf("objects=%d round=%d documentMs=%.3f twoViewMs=%.3f\n",count,i+1,commit,wall);
        }
        return 0;
    }
    if (app.arguments().contains("--project")) {
        QTemporaryDir dir;
        auto* service = frame.projectDocumentService();
        auto* demo = frame.findChild<QAction*>("zk.action.scene_example");
        auto* undo = frame.findChild<QAction*>("zk.action.undo");
        auto* redo = frame.findChild<QAction*>("zk.action.redo");
        auto* save = frame.findChild<QAction*>("zk.action.save_project");
        CHECK(dir.isValid() && demo && undo && redo && save);
        auto* doc = service->currentProject();
        const auto uuid = doc->projectId();
        const auto path = dir.filePath("sample.zkproj");
        demo->trigger();
        CHECK(doc->isDirty() && undo->isEnabled() && doc->scene().objects.size()==5);
        CHECK(service->saveProject(path) && !doc->isDirty());
        undo->trigger();
        CHECK(doc->scene().objects.isEmpty() && doc->isDirty() && redo->isEnabled());
        redo->trigger();
        CHECK(!doc->isDirty() && doc->scene().objects.size()==5);
        auto* left = qobject_cast<RenderViewWidget*>(first->widget());
        auto* right = qobject_cast<RenderViewWidget*>(second->widget());
        CHECK(left && right && waitFor([&] {
            return left->objectAt(left->rect().center())=="demo.building" &&
                   right->objectAt(right->rect().center())=="demo.building";
        }));
        const auto rev = left->sceneRevision();
        const auto frameA = left->completedFrames(), frameB = right->completedFrames();
        auto building = doc->scene().objects.value("demo.building");
        building.color = "#349f36";
        QElapsedTimer elapsed;
        elapsed.start();
        CHECK(doc->updateObject(building));
        while (elapsed.elapsed()<5000 && (left->sceneRevision()<=rev || right->sceneRevision()<=rev ||
               left->completedFrames()<=frameA || right->completedFrames()<=frameB))
            QCoreApplication::processEvents(QEventLoop::AllEvents,2);
        CHECK(left->sceneRevision()>rev && left->sceneRevision()==right->sceneRevision());
        CHECK(left->completedFrames()>frameA && right->completedFrames()>frameB);
        CHECK(left->rebuiltBlocks()==1 && right->rebuiltBlocks()==1);
        std::printf("demo document edit to two view frames: %.3f ms\n",elapsed.nsecsElapsed()/1.e6);
        auto next = doc->scene();
        next.objects["demo.building"].visible = false;
        CHECK(doc->applyScene(next));
        save->trigger();
        CHECK(!doc->isDirty());
        CHECK(service->openProject(path));
        CHECK(waitFor([&] { return area->subWindowList().size()==1 && area->currentSubWindow() && !first; }));
        auto* restored = qobject_cast<RenderViewWidget*>(area->currentSubWindow()->widget());
        CHECK(restored && waitFor([&] { return restored->objectAt(restored->rect().center())=="demo.ground"; }));
        CHECK(service->currentProject()->projectId()==uuid && !undo->isEnabled() && !demo->isEnabled());
        CHECK(!service->openProject(dir.filePath("missing.zkproj")));
        CHECK(restored->objectAt(restored->rect().center())=="demo.ground");
        return 0;
    }
    if (app.arguments().contains("--scene")) {
        auto* demo = frame.findChild<QAction*>("zk.action.scene_example");
        auto* a = qobject_cast<RenderViewWidget*>(first->widget());
        auto* b = qobject_cast<RenderViewWidget*>(second->widget());
        CHECK(a && b && demo && demo->isEnabled());
        const auto framesA = a->completedFrames(), framesB = b->completedFrames();
        demo->trigger();
        CHECK(waitFor([&] {
            return a->sceneRevision() && a->sceneRevision() == b->sceneRevision() &&
                   a->completedFrames() > framesA && b->completedFrames() > framesB;
        }));
        CHECK(!demo->isEnabled());
        const auto center = a->rect().center();
        CHECK(a->objectAt(center) == "demo.building");
        CHECK(b->objectAt(b->rect().center()) == "demo.building");
        const auto initial = a->sceneRevision();
        sendMouse(input, QEvent::MouseButtonPress, center);
        sendMouse(input, QEvent::MouseMove, center + QPoint(60,0));
        sendMouse(input, QEvent::MouseButtonRelease, center);
        pump();
        CHECK(a->sceneRevision() == initial && table->rowCount() == 3);
        a->resetCamera();
        pump();
        sendMouse(input, QEvent::MouseButtonPress, center);
        sendMouse(input, QEvent::MouseButtonRelease, center);
        CHECK(waitFor([&] {
            return a->sceneRevision() > initial && a->sceneRevision() == b->sceneRevision() &&
                   table->rowCount() >= 7 && table->item(4,1) && table->item(4,1)->text() == "demo.building";
        }));
        CHECK(a->rebuiltBlocks()==0 && b->rebuiltBlocks()==0);
        CHECK(area->currentSubWindow() == first && tree->currentItem());
        auto* item = tree->currentItem();
        CHECK(item->data(0,Qt::UserRole+1).toString() == "demo.building");
        auto* scene = frame.renderScene();
        auto* doc = frame.projectDocumentService()->currentProject();
        const auto bytes = doc->historyBytes();
        const bool dirty = doc->isDirty();
        auto synced = [&] { return a->sceneRevision()==scene->revision() && b->sceneRevision()==scene->revision(); };
        QPointer<QWindow> other;
        for (auto* w:app.allWindows())
            if (w!=input && w->objectName()=="zk.render.input") other=w;
        CHECK(other);
        // Alternate targets without activating the destination before the press.
        for (int round=0;round<50;++round) {
            for (bool toFirst:{false,true}) {
                auto* dest=toFirst ? first.data() : second;
                QWindow* target=toFirst ? input.data() : other.data();
                CHECK(target && area->activeSubWindow()!=dest);
                CHECK(scene->select("demo.tank") && waitFor(synced));
                const QPoint mid=QRect(QPoint(),target->size()).center();
                const bool drag=round%5!=4;
                const QPoint delta=drag ? QPoint(20,20) : QPoint();
                sendMouse(target,QEvent::MouseButtonPress,mid+delta);
                CHECK(area->activeSubWindow()==dest);
                if (round==0 || round==4) {
                    QFocusEvent out(QEvent::FocusOut), back(QEvent::FocusIn);
                    QCoreApplication::sendEvent(target,&out);
                    QCoreApplication::sendEvent(target,&back);
                }
                QPointer<QWindow> overlay;
                if (drag) {
                    sendMouse(target,QEvent::MouseMove,mid-delta);
                    CHECK(waitFor([&] {
                        overlay=target->findChild<QWindow*>("zk.selection.outline");
                        return overlay && overlay->isVisible();
                    }));
                    CHECK(!overlay->mask().contains(mid-overlay->position()));
                }
                sendMouse(target,QEvent::MouseButtonRelease,mid-delta);
                CHECK(!overlay || !overlay->isVisible());
                CHECK(waitFor(synced) && scene->selectedIds().contains("demo.building"));
                CHECK(scene->selectedIds().contains("demo.ground")==drag);
            }
        }
        // A local buildings-only filter plus a hidden buildings layer leaves
        // no hit, even though the terrain behind the building is visible.
        auto filterBuildings=[&](bool enabled) {
            bool applied=false;
            QObject scope;
            QTimer::singleShot(0,&scope,[&] {
                auto* dialog=b->window()->findChild<QDialog*>("zk.selection.filter");
                if (!dialog) return;
                auto* layers=dialog->findChild<QComboBox*>("zk.selection.layers");
                if (!layers) { dialog->reject(); return; }
                const int index=enabled ? layers->findData(int(ZKRender::SceneLayer::Buildings)) : 0;
                if (index<0) { dialog->reject(); return; }
                layers->setCurrentIndex(index);
                applied=true;
                dialog->accept();
            });
            b->configureSelectionFilter();
            return applied;
        };
        auto clickCenter=[&](QWindow* w,Qt::KeyboardModifiers mods) {
            const auto pt=QRect(QPoint(),w->size()).center();
            sendMouse(w,QEvent::MouseButtonPress,pt,Qt::LeftButton,mods);
            sendMouse(w,QEvent::MouseButtonRelease,pt);
        };
        CHECK(b->setLayerVisible(ZKRender::SceneLayer::Buildings,false));
        CHECK(waitFor([&] { return b->objectAt(b->rect().center())=="demo.ground"; }));
        CHECK(filterBuildings(true));
        CHECK(a->isLayerVisible(ZKRender::SceneLayer::Buildings));
        CHECK(scene->select("demo.tank") && waitFor(synced));
        CHECK(area->activeSubWindow()==first);
        clickCenter(other,Qt::ControlModifier);
        CHECK(area->activeSubWindow()==second && scene->selectedIds()==QStringList{"demo.tank"});
        clickCenter(input,Qt::NoModifier);
        CHECK(waitFor([&]{return synced() && scene->selectedId()=="demo.building" &&
            tree->currentItem()==item && item->isSelected();}));
        CHECK(area->activeSubWindow()==first);
        clickCenter(other,Qt::NoModifier);
        CHECK(waitFor([&]{return synced() && scene->selectedIds().isEmpty() && !item->isSelected();}));
        CHECK(b->setLayerVisible(ZKRender::SceneLayer::Buildings,true));
        clickCenter(other,Qt::NoModifier);
        CHECK(waitFor([&]{return synced() && scene->selectedId()=="demo.building";}));
        CHECK(filterBuildings(false));
        clickCenter(input,Qt::NoModifier);
        CHECK(area->activeSubWindow()==first && waitFor(synced));
        CHECK(doc->historyBytes()==bytes && doc->isDirty()==dirty);
        // Returning from a modal filter can leave focus on the frame even
        // after the MDI activation. A late FocusIn would cancel the synthetic
        // loss timer. Only establish focus after all first-press assertions.
        input->requestActivate();
        CHECK(waitFor([&] { return QGuiApplication::focusWindow()==input.data() &&
                                   area->activeSubWindow()==first && synced(); }));
        const auto beforeLoss=scene->revision();
        const auto selectionBeforeLoss=scene->selectedIds();
        CHECK(selectionBeforeLoss==QStringList{"demo.building"});
        sendMouse(input,QEvent::MouseButtonPress,center);
        QFocusEvent loss(QEvent::FocusOut);
        QCoreApplication::sendEvent(input,&loss);
        pump();
        sendMouse(input,QEvent::MouseButtonRelease,center+QPoint(60,60));
        CHECK(scene->revision()==beforeLoss);
        CHECK(scene->selectedIds()==selectionBeforeLoss && item->isSelected());
        // Also lose focus during a visibly established drag. The preview
        // must be cancelled before release, not merely hidden by release.
        sendMouse(input,QEvent::MouseButtonPress,center);
        sendMouse(input,QEvent::MouseMove,center+QPoint(60,60));
        QPointer<QWindow> lossOutline;
        CHECK(waitFor([&] {
            lossOutline=input->findChild<QWindow*>("zk.selection.outline");
            return lossOutline && lossOutline->isVisible();
        }));
        QFocusEvent dragLoss(QEvent::FocusOut);
        QCoreApplication::sendEvent(input,&dragLoss);
        CHECK(waitFor([&] { return !lossOutline || !lossOutline->isVisible(); }));
        sendMouse(input,QEvent::MouseButtonRelease,center+QPoint(60,60));
        CHECK(scene->revision()==beforeLoss && scene->selectedIds()==selectionBeforeLoss);
        CHECK(tree->currentItem()==item && item->isSelected());
        CHECK(scene->select("demo.tank") && waitFor(synced));
        sendMouse(input,QEvent::MouseButtonPress,center,Qt::LeftButton,Qt::ShiftModifier);
        sendMouse(input,QEvent::MouseButtonRelease,center);
        CHECK(waitFor([&]{return synced() && tree->selectedItems().size()==2 && table->rowCount()>7 &&
            table->item(7,1) && table->item(7,1)->text()=="2";}));
        CHECK(scene->selectedIds()==QStringList({"demo.tank","demo.building"}));
        const auto multi=scene->revision();
        sendMouse(input,QEvent::MouseButtonPress,center);
        QKeyEvent escape(QEvent::KeyPress,Qt::Key_Escape,Qt::NoModifier);
        QCoreApplication::sendEvent(input,&escape);
        sendMouse(input,QEvent::MouseButtonRelease,center);
        CHECK(scene->revision()==multi);
        sendMouse(input,QEvent::MouseButtonPress,center);
        area->setActiveSubWindow(second);
        sendMouse(input,QEvent::MouseButtonRelease,center);
        CHECK(scene->revision()==multi && tree->selectedItems().size()==2);
        area->setActiveSubWindow(first);
        sendMouse(input,QEvent::MouseButtonPress,center);
        CHECK(scene->select("demo.tank") && waitFor(synced));
        sendMouse(input,QEvent::MouseButtonRelease,center);
        CHECK(scene->selectedId()=="demo.tank");
        CHECK(scene->setSelection({"demo.tank","demo.building"}) && waitFor(synced));
        sendMouse(input,QEvent::MouseButtonPress,center,Qt::LeftButton,Qt::ControlModifier);
        sendMouse(input,QEvent::MouseButtonRelease,center);
        CHECK(scene->selectedIds()==QStringList{"demo.tank"} && waitFor(synced));
        sendMouse(input,QEvent::MouseButtonPress,center);
        sendMouse(input,QEvent::MouseButtonRelease,center);
        CHECK(waitFor([&]{return synced() && tree->currentItem()==item && tree->selectedItems().size()==1;}));
        const auto beforeDrag=scene->revision();
        const QPoint lo=center-QPoint(20,20), hi=center+QPoint(20,20);
        const auto initialIds=scene->selectedIds();
        const auto percent=[&] { return qRound(input->devicePixelRatio()*100); };
        std::printf("selection-screen dprPercent=%d logical=%dx%d\n",percent(),input->width(),input->height());
        if (app.arguments().contains("--expect-dpi")) {
            const int expected=app.arguments().value(app.arguments().indexOf("--expect-dpi")+1).toInt();
            CHECK(expected>0 && percent()==expected);
        }
        auto preview=[&]() -> QWindow* { return input->findChild<QWindow*>("zk.selection.outline"); };
        auto showing=[&] { return preview() && preview()->isVisible(); };
        if (app.arguments().contains("--cross-screen")) {
            // Move a real top-level window without recreating its input surface.
            QPointer<QScreen> origin=input->screen(), target;
            CHECK(origin);
            for (auto* candidate:origin->virtualSiblings())
                if (candidate!=origin && candidate->devicePixelRatio()!=origin->devicePixelRatio()) {
                    target=candidate;
                    break;
                }
            if (!target) {
                std::puts("SKIP: two extended screens with different device pixel ratios required");
                return 77;
            }
            frame.showNormal();
            frame.resize(origin->availableGeometry().size().boundedTo(target->availableGeometry().size())*0.8);
            frame.move(origin->availableGeometry().center()-frame.rect().center());
            pump();
            area->tileSubWindows();
            pump();
            CHECK(input->screen()==origin && synced());
            for (auto destination:{target,origin}) {
                CHECK(destination);
                const int oldDpr=percent();
                const auto mid=QRect(QPoint(),input->size()).center();
                const auto end=mid-QPoint(24,24);
                const auto rev=scene->revision();
                const auto ids=scene->selectedIds();
                sendMouse(input,QEvent::MouseButtonPress,mid+QPoint(24,24));
                sendMouse(input,QEvent::MouseMove,end);
                CHECK(waitFor(showing));
                frame.move(destination->availableGeometry().center()-frame.rect().center());
                CHECK(waitFor([&] { return input && destination && input->screen()==destination &&
                    percent()!=oldDpr && percent()==qRound(destination->devicePixelRatio()*100) && !showing(); }));
                sendMouse(input,QEvent::MouseButtonRelease,end);
                pump();
                CHECK(scene->revision()==rev && scene->selectedIds()==ids && !showing());
                CHECK(scene->select("demo.tank") && waitFor(synced));
                clickCenter(input,Qt::NoModifier);
                CHECK(waitFor([&]{return synced() && scene->selectedId()=="demo.building" &&
                    tree->currentItem()==item && item->isSelected();}));
                std::printf("cross-screen %d -> %d cancelled, center picked\n",oldDpr,percent());
            }
            CHECK(doc->historyBytes()==bytes && doc->isDirty()==dirty);
            return 0;
        }
        // Inject only after an actual preview exists. A missed press cannot pass.
        for (auto type:{QEvent::ScreenChangeInternal,QEvent::UngrabMouse,QEvent::Leave,
                       QEvent::MouseButtonPress,QEvent::KeyPress}) {
            sendMouse(input,QEvent::MouseButtonPress,hi);
            sendMouse(input,QEvent::MouseMove,lo);
            CHECK(waitFor(showing));
            if (type==QEvent::ScreenChangeInternal) {
                CHECK(QMetaObject::invokeMethod(input.data(),"screenChanged",Qt::DirectConnection,
                                                Q_ARG(QScreen*,input->screen())));
            } else if (type==QEvent::MouseButtonPress) {
                sendMouse(input,QEvent::MouseButtonPress,lo,Qt::RightButton);
                sendMouse(input,QEvent::MouseButtonRelease,lo,Qt::RightButton);
            } else if (type==QEvent::KeyPress) {
                QCoreApplication::sendEvent(input,&escape);
            } else {
                QEvent cancel(type);
                QCoreApplication::sendEvent(input,&cancel);
            }
            CHECK(!showing());
            sendMouse(input,QEvent::MouseButtonRelease,lo);
            CHECK(scene->revision()==beforeDrag && scene->selectedIds()==initialIds && item->isSelected());
        }
        sendMouse(input,QEvent::MouseButtonPress,lo);
        sendMouse(input,QEvent::MouseMove,hi);
        QCoreApplication::sendEvent(input,&escape);
        sendMouse(input,QEvent::MouseButtonRelease,hi);
        CHECK(scene->revision()==beforeDrag);
        sendMouse(input,QEvent::MouseButtonPress,hi);
        sendMouse(input,QEvent::MouseMove,lo);
        CHECK(scene->revision()==beforeDrag);
        sendMouse(input,QEvent::MouseButtonRelease,lo);
        CHECK(waitFor([&]{return synced() && scene->selectedIds().contains("demo.building") &&
                                              scene->selectedIds().contains("demo.ground");}));
        CHECK(scene->select("demo.building") && waitFor([&]{return synced() && tree->currentItem()==item;}));
        CHECK(doc->historyBytes()==bytes && doc->isDirty()==dirty);
        item->parent()->setCheckState(0,Qt::Unchecked);
        CHECK(waitFor([&] {
            return table->rowCount() == 3 && a->objectAt(center) == "demo.ground" &&
                   b->objectAt(b->rect().center()) == "demo.ground";
        }));
        item->parent()->setCheckState(0,Qt::Checked);
        CHECK(waitFor([&] { return a->objectAt(center) == "demo.building"; }));
        item->setCheckState(0,Qt::Unchecked);
        CHECK(waitFor([&] { return b->objectAt(b->rect().center()) == "demo.ground"; }));
        CHECK(waitFor([&]{return a->sceneRevision()==b->sceneRevision();}));
        CHECK(a->rebuiltBlocks()==1 && b->rebuiltBlocks()==1);
        item->setCheckState(0,Qt::Checked);
        tree->itemActivated(item,0);
        CHECK(waitFor([&] { return table->rowCount() >= 7 && b->objectAt(b->rect().center()) == "demo.building"; }));
        first->close();
        pump();
        CHECK(!first && b->objectAt(b->rect().center()) == "demo.building");
        add->trigger();
        pump();
        auto* c = qobject_cast<RenderViewWidget*>(area->currentSubWindow()->widget());
        CHECK(c && c != b && waitFor([&] { return c->objectAt(c->rect().center()) == "demo.building"; }));
        CHECK(frame.projectDocumentService()->closeCurrentProject());
        pump();
        CHECK(area->subWindowList().isEmpty() && !demo->isEnabled());
        frame.projectDocumentService()->newProject("Empty scene");
        pump();
        CHECK(demo->isEnabled() && table->rowCount() == 3 && area->currentSubWindow());
        auto* fresh = qobject_cast<RenderViewWidget*>(area->currentSubWindow()->widget());
        CHECK(fresh && fresh->objectAt(fresh->rect().center()).isEmpty());
        return 0;
    }
    area->setActiveSubWindow(second);
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(12,12), QPointF(12,12),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(12,12), QPointF(12,12),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QCoreApplication::sendEvent(input, &press);
    QCoreApplication::sendEvent(input, &release);
    pump();
    CHECK(area->currentSubWindow() == first && white->isEnabled());
    CHECK(table->item(2,1) && tree->currentItem());
    const auto title = table->item(2,1)->text();
    CHECK(title.contains("vp_1") && label->text().contains(title) && tree->currentItem()->text(0) == title);
    tree->setFocus();
    white->trigger();
    CHECK(white->isChecked());
    area->setActiveSubWindow(second);
    CHECK(!white->isChecked());
    black->trigger();
    area->setActiveSubWindow(first);
    CHECK(white->isChecked() && !black->isChecked());
    plan->trigger();
    CHECK(!white->isEnabled() && !black->isEnabled());
    area->setActiveSubWindow(first);
    first->close();
    pump();
    CHECK(!first);
    area->setActiveSubWindow(second);
    CHECK(black->isChecked() && !white->isChecked());
    CHECK(frame.projectDocumentService()->closeCurrentProject());
    pump();
    CHECK(!white->isEnabled() && area->subWindowList().isEmpty());
    return 0;
}
