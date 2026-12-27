#include "ZKDocument.h"
#include "ProjectFixture.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <algorithm>
#include <cstdio>
#ifdef Q_OS_WIN
#include <windows.h>
#include <psapi.h>
#endif

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)
using namespace ZKApp;

static qint64 residentKiB()
{
#ifdef Q_OS_WIN
    PROCESS_MEMORY_COUNTERS pm{};
    if (GetProcessMemoryInfo(GetCurrentProcess(),&pm,sizeof(pm))) return pm.WorkingSetSize/1024;
#elif defined(Q_OS_LINUX)
    QFile status("/proc/self/status");
    if (status.open(QIODevice::ReadOnly))
        for (const auto& line : status.readAll().split('\n'))
            if (line.startsWith("VmRSS:")) return line.simplified().split(' ').value(1).toLongLong();
#endif
    return -1;
}

static int scale()
{
    ZKDocument doc("d","scale");
    CHECK(doc.applyScene(mixedProject(100000)));
    doc.clearHistory();
    doc.setDirty(false);
    auto o = doc.scene().objects.value("0");
    QVector<double> edits, undos, redos;
    QElapsedTimer t;
    const auto start = residentKiB();
    for (int i=0;i<100;++i) {
        o.name = QString("edit-%1").arg(i);
        o.color = i%2 ? "#165035" : "#ef8844";
        t.start();
        CHECK(doc.updateObject(o));
        edits.append(t.nsecsElapsed()/1.e6);
        CHECK(doc.lastChange().modified.size()==1);
    }
    const auto end = residentKiB();
    const auto bytes = doc.historyBytes();
    CHECK(bytes>0 && bytes<=20*1024*1024);
    for (int i=0;i<100;++i) {
        t.start();
        CHECK(doc.undo());
        undos.append(t.nsecsElapsed()/1.e6);
    }
    CHECK(!doc.canUndo() && !doc.isDirty() && doc.scene().objects.value("0").name=="0");
    for (int i=0;i<100;++i) {
        t.start();
        CHECK(doc.redo());
        redos.append(t.nsecsElapsed()/1.e6);
    }
    CHECK(!doc.canRedo() && doc.scene().objects.value("0")==o);
    auto report = [](const char* name, QVector<double> values) {
        std::sort(values.begin(),values.end());
        std::printf("%s medianMs=%.5f p95Ms=%.5f maxMs=%.5f\n",name,
                    (values[49]+values[50])/2,values[94],values.last());
    };
    report("edit",edits);
    report("undo",undos);
    report("redo",redos);
    std::printf("objects=100000 edits=100 historyBytes=%lld residentBeforeKiB=%lld residentAfterKiB=%lld\n",
                static_cast<long long>(bytes),static_cast<long long>(start),static_cast<long long>(end));
    ProjectEdit batch;
    for (int i=0;i<5000;++i) {
        auto item = doc.scene().objects.value(QString::number(i));
        item.visible = false;
        batch.update(item);
    }
    t.start();
    CHECK(doc.commit(batch));
    std::printf("batch=5000 commitMs=%.3f\n",t.nsecsElapsed()/1.e6);
    CHECK(doc.lastChange().modified.size()==5000);
    CHECK(doc.undo());
    for (int i=0;i<5000;++i) CHECK(doc.scene().objects.value(QString::number(i)).visible);
    CHECK(doc.redo());
    for (int i=0;i<5000;++i) CHECK(!doc.scene().objects.value(QString::number(i)).visible);
    return 0;
}

int main(int argc,char** argv)
{
    QCoreApplication app(argc,argv);
    if (app.arguments().contains("--scale")) return scale();
    ZKDocument doc("d","project");
    int notices = 0;
    QObject::connect(&doc,&ZKDocument::sceneChanged,[&]{ ++notices; });
    ProjectObject root, child;
    root.vertices = {{1,2,3}};
    child.vertices = {{2,3,4}};
    child.parentId = root.id;
    ProjectEdit first, second;
    first.add(child);
    second.add(root);
    first.append(second);
    CHECK(doc.commit(first) && notices==1 && doc.lastChange().added.size()==2);
    doc.setDirty(false);
    const auto saved = doc.scene();
    const auto cost = doc.historyBytes();
    QString error;
    for (int i=0;i<5;++i) {
        ProjectEdit bad;
        bad.setLayerVisible(ProjectLayer::Equipment,false);
        auto item = root;
        item.visible = false;
        bad.update(item);
        if (i==0) bad.add(child);
        if (i==1) { item.parentId = child.id; bad.update(item); }
        if (i==2) { item.parentId = "missing"; bad.update(item); }
        if (i==3) { bad.removeSubtree(root.id); bad.update(child); }
        if (i==4) { item.vertices.clear(); bad.update(item); }
        error.clear();
        CHECK(!doc.commit(bad,&error) && !error.isEmpty());
        CHECK(doc.scene().objects==saved.objects && doc.scene().hidden.isEmpty());
        CHECK(doc.historyBytes()==cost && notices==1 && !doc.isDirty());
    }
    ProjectEdit remove;
    remove.removeSubtree(root.id);
    remove.setLayerVisible(ProjectLayer::Equipment,false);
    CHECK(doc.commit(remove) && doc.scene().objects.isEmpty() && notices==2);
    CHECK(doc.lastChange().removed.size()==2 && doc.lastChange().layersChanged);
    CHECK(doc.undo() && !doc.isDirty() && doc.scene().objects==saved.objects);
    ProjectEdit noop;
    auto changed = root;
    changed.name = "new";
    noop.update(changed);
    noop.update(root);
    CHECK(doc.commit(noop) && doc.applyScene(saved) && notices==3 && doc.canRedo());
    CHECK(!doc.commit(first) && doc.canRedo());
    CHECK(doc.redo() && doc.scene().objects.isEmpty() && doc.undo());
    CHECK(doc.updateObject(changed) && !doc.canRedo() && doc.isDirty());
    doc.setHistoryBudget(doc.historyBytes()-cost);
    CHECK(doc.undo() && !doc.canUndo() && !doc.isDirty());
    doc.setHistoryBudget(0);
    CHECK(!doc.canRedo() && !doc.isDirty() && !doc.historyBytes());
    CHECK(doc.updateObject(changed) && doc.isDirty() && !doc.canUndo());
    doc.clearHistory();
    CHECK(doc.isDirty());
    doc.setHistoryBudget(1024*1024);
    ProjectEdit move;
    child.parentId.clear();
    move.update(child);
    move.removeSubtree(root.id);
    CHECK(doc.commit(move) && doc.scene().objects.size()==1);
    CHECK(doc.undo() && doc.commit(remove) && doc.scene().objects.isEmpty());
    ProjectEdit family;
    family.add(root);
    child.parentId = root.id;
    for (int i=0;i<5000;++i) {
        child.id = QString::number(i);
        family.add(child);
    }
    doc.setHistoryBudget(16*1024*1024);
    CHECK(doc.commit(family) && doc.scene().objects.size()==5001);
    CHECK(doc.commit(remove) && doc.scene().objects.isEmpty());
    CHECK(doc.undo() && doc.scene().objects.size()==5001 && doc.scene().valid());
    CHECK(doc.redo() && doc.scene().objects.isEmpty());
    return 0;
}
