#include "Selection_p.h"
#include "BenchmarkScene.h"
#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include "SceneBatch_p.h"
#include "ZKRender.h"
#include <QApplication>
#include <QCommandLineParser>
#include <QGridLayout>
#include <QJsonDocument>
#include <QThread>
#include <QTimer>
#include <QMouseEvent>
#include <QWindow>
#include <QScreen>
#include <QPixmap>
#include <vsg/core/Exception.h>
#include <cstdio>
#include <stdexcept>
#include "Metrics.h"
#include "HighlightProbe.h"
#include <QPointer>

using namespace ZKRender;
using namespace Benchmark;
namespace
{
void require(bool ok, const char* reason)
{
    if (!ok) throw std::runtime_error(reason);
}

void cpu(Metrics& m, SceneModel& model, int count, int samples)
{
    SceneLayers layers;
    m.data["instancing"] = qgetenv("ZK_RENDER_INSTANCING")!="0";
    m.start();
    auto batch = buildBatch(model,layers);
    m.finish("build");
    require(batch.ends.size()==size_t(count),"batch count");
    const auto vertices = batch.ends.rbegin()->first;
    m.data["triangles"] = double(vertices/3);
    m.data["vertexPayloadMiB"] = double(vertices)*(sizeof(vsg::vec3)+sizeof(vsg::vec4))/1048576.;
    QVector<double> hits, misses;
    for (int i=0; i<samples; ++i) {
        for (int miss=0; miss<=1; ++miss) {
            const double x = miss ? 4 : .1/std::sqrt(double(count));
            m.start();
            auto ray = vsg::LineSegmentIntersector::create(vsg::dvec3(x,0,5),vsg::dvec3(x,0,-5));
            auto id = batch.pick(*ray);
            (miss ? misses : hits).append(m.elapsed());
            require(miss ? id.isEmpty() : id=="0","wrong ray hit");
        }
    }
    m.samples("hit",hits);
    m.samples("miss",misses);
    auto edited = model.objects().value("0");
    const auto original = edited;
    edited.size.setZ(edited.size.z()*2);
    m.start();
    require(model.update(edited),"update");
    auto next = buildBatch(model,layers,batch.node.get());
    m.finish("editRebuild");
    require(next.revision==model.revision() && next.ends==batch.ends,"edit lost geometry");
    batch = {};
    next = {};
    require(model.update(original),"restore");
    ChunkScene chunks;
    m.start();
    require(chunks.sync(model,layers),"partition");
    m.finish("gridBuild");
    m.data["blockCount"] = int(chunks.blocks.size());
    m.start();
    require(model.update(edited) && chunks.sync(model,layers),"incremental edit");
    m.finish("incrementalEdit");
    m.data["rebuiltBlocks"] = chunks.rebuilt;
    m.data["reusedBlocks"] = chunks.reused;
    require(chunks.rebuilt==1 && chunks.rebuilt+chunks.reused==chunks.blocks.size(),"unrelated block rebuilt");
    const auto stats = chunks.stats();
    require(stats.vertices==vertices,"vertex count differs");
    m.data["instances"] = double(stats.instances);
    m.data["templateBytes"] = double(stats.templateBytes);
    m.data["instanceBytes"] = double(stats.instanceBytes);
    m.data["ordinaryBytes"] = double(stats.ordinaryBytes);
    m.data["geometryBytes"] = double(stats.payload());
    m.data["baseDraws"] = double(stats.draws);
    m.data["editStreamBytes"] = double(chunks.stats(true).payload());
    if (chunks.instancing) require(stats.instances>0,"missing instances");
    m.start();
    require(model.select("0") && chunks.sync(model,layers),"selection");
    m.finish("selection");
    require(chunks.rebuilt==0 && chunks.highlight,"selection changed base geometry");
    edited.visible=false;
    m.start();
    require(model.update(edited) && chunks.sync(model,layers),"hide");
    m.finish("hide");
    require(!chunks.highlight && chunks.rebuilt==1,"hidden selection retained");
    edited.visible=true;
    require(model.update(edited) && chunks.sync(model,layers),"restore visibility");
    QVector<double> chunkHits;
    for (int i=0; i<samples; ++i) {
        m.start();
        const double x = .1/std::sqrt(double(count));
        auto ray = vsg::LineSegmentIntersector::create(vsg::dvec3(x,0,5),vsg::dvec3(x,0,-5));
        auto id=chunks.pick(*ray);
        chunkHits.append(m.elapsed());
        require(id=="0","wrong chunk hit");
    }
    m.samples("chunkHit",chunkHits);
}

void waitUntil(const std::function<bool()>& done)
{
    QElapsedTimer limit;
    limit.start();
    while (!done()) {
        require(limit.elapsed()<60000,"frame timeout");
        QCoreApplication::processEvents(QEventLoop::AllEvents,3);
        QThread::msleep(1);
    }
}

void windowed(Metrics& m, IRenderViewService& service, int n, int frames, int samples, bool startupOnly = false, int reopen = 0, bool visibility = false, bool motion = false, bool highlightAll = false)
{
    m.data["instancing"] = qgetenv("ZK_RENDER_INSTANCING")!="0";
    QWidget host;
    auto* grid = new QGridLayout(&host);
    QVector<RenderViewWidget*> views;
    QStringList ids;
    m.start();
    for (int i=0;i<n;++i) {
        ids.append(service.create());
        auto* view = qobject_cast<RenderViewWidget*>(service.widget(ids.last()));
        require(view && view->isReady(),"view initialization");
        if (i) require(view->sharesDeviceWith(*views.first()),"device mismatch");
        view->setFixedSize(360,260);
        grid->addWidget(view,i/3,i%3);
        views.append(view);
    }
    const double created = m.elapsed();
    host.show();
    const double shown = m.elapsed();
    auto* model = service.scene();
    auto all = [&](auto predicate) { return std::all_of(views.begin(),views.end(),predicate); };
    waitUntil([&] { return all([&](auto* v) {
        return v->sceneRevision()==model->revision() && v->completedFrames()>0;
    }); });
    const double first = m.elapsed();
    auto cycle = [&] {
        QVector<quint64> marks;
        for (auto* v : views) {
            marks.append(v->completedFrames());
            v->resetCamera();
        }
        waitUntil([&] {
            for (int i=0;i<n;++i) if (views[i]->completedFrames()<=marks[i]) return false;
            return true;
        });
    };
    // Fence the first measurement with a fresh frame after all scene revisions arrived.
    cycle();
    m.finish("createAndReady");
    m.data["createWidgetsMs"] = created;
    m.data["showMs"] = shown-created;
    m.data["waitRevisionFrameMs"] = first-shown;
    m.data["confirmFrameMs"] = m.data["createAndReadyMs"].toDouble()-first;
    m.data["orderedBuild"] = qgetenv("ZK_RENDER_ORDERED_BUILD")!="0";
    QJsonArray diagnostics;
    for (auto* v : views) {
        const auto view = v->sceneDiagnostics();
        require(view.value("missingBuffers").toInt(-1)==0 && view.value("gpuReservedBytes").toDouble()>0,
                "incomplete GPU buffer inventory");
        diagnostics.append(view);
    }
    m.data["perView"] = diagnostics;
    const bool sharing = diagnostics.first().toObject().value("sharing").toBool() &&
                         m.data["instancing"].toBool();
    const double single = diagnostics.first().toObject().value("gpuReservedBytes").toDouble();
    const auto unique = RenderViewWidget::uniqueGeometryBytes(views);
    require(unique && double(unique)==single*(sharing ? 1 : n),"unexpected unique geometry reservation");
    m.data["sharing"] = sharing;
    m.data["uniqueGeometryBytes"] = double(unique);
    m.data["geometryRatio"] = double(unique)/single;
    double transferBytes = 0;
    for (const auto& item : std::as_const(diagnostics))
        transferBytes += item.toObject().value("sharedTransferBytes").toDouble();
    m.data["sharedTransferBytes"] = transferBytes;
    if (sharing) require(transferBytes==diagnostics.first().toObject().value("gpuRangeBytes").toDouble(),
                         "missing or duplicate base transfer");
    int initialBuilds = 0;
    for (const auto& item : std::as_const(diagnostics))
        initialBuilds += item.toObject().value("builtBlocks").toInt();
    m.data["initialBuilds"] = initialBuilds;
    if (sharing) require(initialBuilds==model->grid().cells.size(),"duplicate initial build");
    m.data["gpu"] = views.first()->deviceName();
    m.data["dpr"] = views.first()->devicePixelRatioF();
    m.data["logicalSize"] = "360x260";
    if (visibility || motion) {
        require(n==1 && !startupOnly,"visibility probe requires one viewport");
        auto* view = views.front();
        QWindow* input = nullptr;
        for (auto* w : QApplication::allWindows())
            if (w->objectName()==QStringLiteral("zk.render.input")) input=w;
        require(input,"no viewport input");
        const auto home = diagnostics.first().toObject();
        require(home.value("displayBlocks").toInt()>0,"missing display statistics");
        const auto framesBefore = view->completedFrames();
        auto send = [&](QEvent::Type type,double y) {
            const QPointF point(input->width()*.5,input->height()*y);
            QMouseEvent event(type,point,input->mapToGlobal(point.toPoint()),
                type==QEvent::MouseMove ? Qt::NoButton : Qt::RightButton,
                type==QEvent::MouseButtonRelease ? Qt::NoButton : Qt::RightButton,Qt::NoModifier);
            QCoreApplication::sendEvent(input,&event);
        };
        send(QEvent::MouseButtonPress,.25);
        if (motion) {
            QVector<double> latencies;
            for (int i=1;i<=40;++i) {
                const auto mark = view->completedFrames();
                const double distance = view->cameraDiagnostics().value("distance").toDouble();
                m.start();
                send(QEvent::MouseMove,.25+.50*i/40.);
                waitUntil([&]{return view->completedFrames()>mark &&
                    view->cameraDiagnostics().value("distance").toDouble()<distance;});
                latencies.append(m.elapsed());
            }
            m.samples("dragToFrame",latencies);
        } else send(QEvent::MouseMove,.75);
        send(QEvent::MouseButtonRelease,.75);
        waitUntil([&]{return view->completedFrames()>framesBefore &&
                            view->cameraDiagnostics().value("distance").toDouble()<3.;});
        const auto zoom = view->sceneDiagnostics();
        m.data["zoom"] = zoom;
        require(view->objectAt(QPointF(180,130))=="0","zoom center");
        if (home.value("culling").toBool()) {
            require(zoom.value("culledBlocks").toInt()>0 &&
                    zoom.value("submittedDraws").toInt()<home.value("submittedDraws").toInt(),"no zoom culling");
        } else require(!zoom.value("culledBlocks").toInt(),"unexpected culling");
        if (home.value("lod").toBool() && m.data["pattern"].toString()=="mixed" && m.data["instancing"].toBool())
            require(home.value("lodBlocks").toInt()>0,"missing distant cylinders");
        if (!home.value("lod").toBool()) require(!home.value("lodBlocks").toInt(),"unexpected LOD");
        cycle();
        const auto restored = view->sceneDiagnostics();
        require(restored.value("submittedDraws")==home.value("submittedDraws") &&
                restored.value("submittedVertices")==home.value("submittedVertices"),"home display mismatch");
    }
    if (startupOnly) {
        for (auto* v : views)
            require(v->objectAt(QPointF(v->width()/2.,v->height()/2.))=="0","startup center");
        m.data["centerId"] = "0";
        for (const auto& id : ids) service.dispose(id);
        return;
    }
    for (int round=0;round<reopen;++round) {
        service.dispose(ids.takeFirst());
        views.removeFirst();
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        ids.append(service.create());
        auto* replacement = qobject_cast<RenderViewWidget*>(service.widget(ids.last()));
        require(replacement && replacement->sharesDeviceWith(*views.first()),"replacement device");
        replacement->setFixedSize(360,260);
        grid->addWidget(replacement,(round%n)/3,(round%n)%3);
        replacement->show();
        views.append(replacement);
        waitUntil([&]{ return replacement->sceneRevision()==model->revision() && replacement->completedFrames()>0; });
        cycle();
        require(replacement->objectAt(QPointF(180,130))=="0","replacement pick");
        if (sharing) {
            require(replacement->sceneDiagnostics().value("builtBlocks").toInt(-1)==0,"replacement rebuilt geometry");
            require(RenderViewWidget::uniqueGeometryBytes(views)==unique,"replacement allocation");
        }
    }
    m.data["reopenRounds"] = reopen;
    QVector<double> picks, cycles;
    m.data["expectedCenterId"] = "0";
    for (int i = 0; i < (std::max)(samples, n); ++i) {
        auto* v = views[i%n];
        m.start();
        const auto hit = v->objectAt(QPointF(v->width()/2.0,v->height()/2.0));
        picks.append(m.elapsed());
        m.data["centerId"] = hit;
        if (hit != "0") {
            m.data["failedView"] = i%n+1;
            m.data["failedSample"] = i+1;
            throw std::runtime_error(hit.isEmpty() ? "center missed" : "wrong center ID");
        }
    }
    m.samples("viewportPick",picks);
    auto edit = model->objects().value("0");
    edit.color = QColor("#bb4422");
    m.start();
    require(model->update(edit),"view edit");
    waitUntil([&] { return all([&](auto* v){ return v->sceneRevision()==model->revision(); }); });
    cycle();
    m.finish("editAndRedraw");
    require(all([](auto* v){ return v->rebuiltBlocks()==1; }),"view rebuilt extra blocks");
    m.data["rebuiltBlocks"] = 1;
    int builds = 0;
    for (auto* view : views) builds += view->sceneDiagnostics().value("builtBlocks").toInt(-1);
    m.data["editBuilds"] = builds;
    require(builds==(sharing ? 1 : n),"wrong geometry build count");
    auto refresh = [&](int expected) {
        waitUntil([&]{return all([&](auto* v){return v->sceneRevision()==model->revision();});});
        cycle();
        require(all([&](auto* v){return v->rebuiltBlocks()==expected;}),"view block mismatch");
    };
    m.start();
    require(model->select("0"),"select");
    refresh(0);
    m.finish("selectAndRedraw");
    if (highlightAll) {
        QPointer<QWindow> input;
        for (auto* window:QApplication::allWindows()) {
            if (window->objectName()!="zk.render.input" || !window->isExposed()) continue;
            require(!input,"ambiguous viewport");
            input=window;
        }
        require(input,"missing exposed viewport");
        host.raise();
        host.activateWindow();
        waitUntil([]{return QGuiApplication::applicationState()==Qt::ApplicationActive;});
#ifdef Q_OS_WIN
        m.data["sampleSource"]="desktop-bitblt";
#else
        m.data["sampleSource"]="desktop-qt";
#endif
        QRect bounds;
        auto sample=[&](const QString& phase,auto acceptable) {
            QElapsedTimer elapsed;
            elapsed.start();
            QJsonArray history;
            SampleWindow recent;
            do {
                QCoreApplication::processEvents(QEventLoop::AllEvents,5);
                QThread::msleep(32);
                require(input,"viewport destroyed");
                const auto image=desktopSample(*input,bounds);
                const int pixels=yellowPixels(image);
                m.data["sampleRect"]=QJsonArray{bounds.x(),bounds.y(),bounds.width(),bounds.height()};
                m.data["sampleSize"]=QJsonArray{image.width(),image.height()};
                history.append(pixels);
                m.data[phase+"Samples"]=history;
                recent.append(pixels);
                if (recent.accepts(acceptable)) break;
            } while (elapsed.elapsed()<2000 || recent.count<3);
            const int median=recent.median();
            m.data[phase+"Confirmed"]=recent.accepts(acceptable);
            m.data[phase+"SampleMs"]=elapsed.nsecsElapsed()/1.e6;
            m.data[phase]=median;
            return median;
        };
        const int before=sample("yellowBefore",[](int){return true;});
        m.start();
        const auto selection=model->objects().keys();
        m.finish("selectionList");
        m.start();
        require(model->setSelection(selection),"select all");
        const double selectionMs=m.elapsed();
        waitUntil([&]{return views.front()->sceneRevision()==model->revision();});
        const double syncedMs=m.elapsed();
        cycle();
        const double total=m.elapsed();
        m.data["highlightAllAndRedrawMs"]=total;
        m.data["selectionCommitMs"]=selectionMs;
        m.data["revisionWaitMs"]=syncedMs-selectionMs;
        m.data["confirmHighlightFrameMs"]=total-syncedMs;
        const auto info=views.first()->sceneDiagnostics();
        m.data["highlightView"]=info;
        require(info.value("highlightReady").toBool() && info.value("builtBlocks").toInt(-1)==0 &&
                info.value("highlightCount").toInt()==selection.size(),"incomplete highlight or base rebuild");
        const int highlighted=sample("yellowAll",[&](int n){return n>before;});
        if (info.value("blockTint").toBool()) {
            require(info.value("fullTintBlocks").toInt()>0 &&
                    info.value("rebuiltTintBlocks").toInt(-1)==0 &&
                    info.value("tintBytes").toDouble(-1)==0,"full tint copied geometry");
        }
        for (int i=0;i<2;++i) {
            m.start();
            require(selectHit(*model,"0",Qt::ControlModifier),"toggle center");
            refresh(0);
            m.finish(i ? "addOne" : "removeOne");
            const auto change=views.first()->sceneDiagnostics();
            m.data[i ? "addOneView" : "removeOneView"]=change;
            require(change.value("highlightCount").toInt()==selection.size()-1+i,"toggle count");
            if (change.value("blockTint").toBool())
                require(change.value("rebuiltTintBlocks").toInt(2)<=1,"unrelated block rebuilt");
        }
        m.start();
        require(model->select("0"),"restore single selection");
        refresh(0);
        m.finish("restoreSingleAndRedraw");
        m.data["restoreView"]=views.front()->sceneDiagnostics();
        const int restored=sample("yellowRestored",[&](int n){return n<highlighted || highlighted<=before;});
        require(highlighted>before && m.data["yellowAllConfirmed"].toBool(),"no stable visible highlight increase");
        require(restored<highlighted && m.data["yellowRestoredConfirmed"].toBool(),"highlight remained after restore");
    }
    edit.visible=false;
    m.start();
    require(model->update(edit),"hide");
    refresh(1);
    m.finish("hideAndRedraw");
    edit.visible=true;
    require(model->update(edit),"show");
    refresh(1);
    require(all([](auto* v){return v->objectAt(QPointF(v->width()/2.,v->height()/2.))=="0";}),
            "wrong ID after restore");
    for (int i=0;i<3;++i) cycle();
    QElapsedTimer wall;
    wall.start();
    for (int i=0;i<frames;++i) {
        m.start();
        cycle();
        cycles.append(m.elapsed());
    }
    m.data["allViewCyclesPerSec"] = double(frames)*1e9/wall.nsecsElapsed();
    m.samples("redraw",cycles);
    auto total = [&] { quint64 sum=0; for (auto* v:views) sum+=v->completedFrames(); return sum; };
    const auto before = total();
    QEventLoop idle;
    QTimer::singleShot(500,&idle,&QEventLoop::quit);
    idle.exec();
    m.data["idleFrames500ms"] = double(total()-before);
}

int run(QCoreApplication& app, Metrics& m)
{
    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addOption({"count","Objects","n","1000"});
    parser.addOption({"pattern","array or mixed","name","mixed"});
    parser.addOption({"views","0 for CPU, 1/3/5 for Vulkan","n","0"});
    parser.addOption({"samples","Pick repetitions","n","20"});
    parser.addOption({"frames","Redraw cycles","n","120"});
    parser.addOption({"stress","Allow more than 100000 objects"});
    parser.addOption({"highlight-all","Measure full selection and verify highlight on screen"});
    parser.addOption({"motion","Time 40 synthetic mouse moves, waiting for camera and frame per move"});
    parser.addOption({"visibility","Compare home, right-drag zoom and home again"});
    parser.addOption({"startup-pair","Measure first and recreated viewport on one service"});
    parser.addOption({"reopen","Rotate first viewport through close and recreate","n","0"});
    parser.process(app);
    bool ok=false;
    int views=parser.value("views").toInt(&ok);
    require(ok && (views==0 || views==1 || views==3 || views==5),"invalid views");
    const int reopen=parser.value("reopen").toInt(&ok);
    require(ok && reopen>=0 && reopen<=100 && (!reopen || views>=3),"invalid reopen count");
    int count=parser.value("count").toInt();
    int samples=parser.value("samples").toInt(), frames=parser.value("frames").toInt();
    const auto pattern=parser.value("pattern");
    require(count>=1 && count<=(parser.isSet("stress") ? 1000000 : 100000),"count or stress opt-in");
    require(samples>=1 && samples<=1000 && frames>=1 && frames<=10000,"sample bounds");
    require(pattern=="array" || pattern=="mixed","pattern");
    m.data={{"schema","zk.benchmark.v1"},{"bvh",qgetenv("ZK_RENDER_BVH")!="0"},{"count",count},{"pattern",pattern},{"views",views},
            {"qt",qVersion()},{"os",QSysInfo::prettyProductName()},{"threads",QThread::idealThreadCount()}};
    std::unique_ptr<IRenderViewService> service(createRenderViewService());
    auto* model=service->scene();
    m.start();
    auto input=generate(count,pattern=="mixed");
    m.finish("generate");
    m.start();
    require(model->insertBatch(input),"registration");
    m.finish("register");
    input.clear();
    const bool motion = parser.isSet("motion");
    const bool highlightAll=parser.isSet("highlight-all");
    require(!highlightAll || (views==1 && count>1 && !parser.isSet("startup-pair") &&
            !parser.isSet("visibility") && !motion),"highlight-all needs one normal viewport and multiple objects");
    const bool visibility = parser.isSet("visibility") || motion;
    require(!motion || count>=100000,"motion needs at least 100000 objects");
    require(!visibility || (views==1 && !parser.isSet("startup-pair")),"visibility needs one viewport");
    if (parser.isSet("startup-pair")) {
        require(views==1,"startup-pair requires one viewport");
        windowed(m,*service,1,frames,samples,true);
        QCoreApplication::sendPostedEvents(nullptr,QEvent::DeferredDelete);
        Metrics warm;
        windowed(warm,*service,1,frames,samples,true);
        require(m.data["gpu"]==warm.data["gpu"] && m.data["dpr"]==warm.data["dpr"],"startup pair mismatch");
        m.data["warm"] = warm.data;
    } else if (views) windowed(m,*service,views,frames,samples,false,reopen,visibility,motion,highlightAll);
    else cpu(m,*model,count,samples);
    return 0;
}
}

int main(int argc,char** argv)
{
    Metrics m;
    int result=1;
    try {
        bool window=false;
        for (int i=1;i<argc;++i) {
            const QByteArray arg(argv[i]);
            if (arg=="--views" && i+1<argc) window=QByteArray(argv[i+1])!="0";
            if (arg.startsWith("--views=")) window=arg!="--views=0";
        }
        std::unique_ptr<QCoreApplication> app;
        if (window) app.reset(new QApplication(argc,argv));
        else app.reset(new QCoreApplication(argc,argv));
        result=run(*app,m);
    } catch (const vsg::Exception& e) { m.data["error"]=QString::fromStdString(e.message); }
      catch (const std::exception& e) { m.data["error"]=QString::fromUtf8(e.what()); }
    m.memory();
    m.data["passed"]=result==0;
    std::puts(QJsonDocument(m.data).toJson(QJsonDocument::Compact).constData());
    return result;
}
