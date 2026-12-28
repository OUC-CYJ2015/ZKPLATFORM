#include "ProjectDocumentService.h"
#include "ProjectFixture.h"
#include <QCoreApplication>
#include <QFile>
#include <QProcess>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <cstdio>
#include "../performance/Metrics.h"

using namespace ZKApp;
#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr,"line %d: %s %s\n",__LINE__,#expr,qPrintable(error)); return 1; } } while (false)

static bool sql(const QString& path, const QString& statement)
{
    bool ok;
    {
        auto db = QSqlDatabase::addDatabase("QSQLITE","fault");
        db.setDatabaseName(path);
        ok = db.open() && QSqlQuery(db).exec(statement);
    }
    QSqlDatabase::removeDatabase("fault");
    return ok;
}

static int conflict(const QString& path)
{
    QString error;
    ProjectDocumentService service;
    CHECK(service.openProject(path,&error));
    auto* doc = service.currentProject();
    auto o = doc->scene().objects.value("0");
    o.name = "child";
    CHECK(doc->updateObject(o));
    puts("ready");
    fflush(stdout);
    CHECK(getchar()=='x');
    CHECK(!service.saveProject(path,&error) && error.contains(QStringLiteral("其他程序")) && doc->isDirty());
    CHECK(service.saveProject(path+".copy",&error));
    CHECK(service.openProject(path+".copy",&error) && service.currentProject()->scene().objects.value("0")==o);
    return 0;
}

static int processTest()
{
    QString error;
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const auto path = dir.filePath(QStringLiteral("双进程.zkproj"));
    ProjectDocumentService service;
    auto* doc = service.newProject();
    CHECK(doc->applyScene(mixedProject(100),&error));
    CHECK(service.saveProjectAs(path,ProjectFormat::IndexedV2,&error));
    for (int i=0; i<10; ++i) {
        QProcess child;
        child.setProcessChannelMode(QProcess::ForwardedErrorChannel);
        child.start(QCoreApplication::applicationFilePath(),{"--child",path});
        CHECK(child.waitForStarted(5000));
        while (!child.canReadLine()) CHECK(child.waitForReadyRead(5000));
        CHECK(child.readLine().trimmed()=="ready");
        auto o = doc->scene().objects.value("0");
        o.name = QString::number(i+100);
        CHECK(doc->updateObject(o) && service.saveProject(path,&error));
        CHECK(child.write("x\n")==2);
        CHECK(child.waitForFinished(10000) && child.exitStatus()==QProcess::NormalExit && child.exitCode()==0);
        CHECK(service.openProject(path,&error));
        doc = service.currentProject();
        CHECK(doc->scene().objects.value("0")==o);
    }
    return 0;
}

static int regression()
{
    QString error;
    QTemporaryDir dir;
    CHECK(dir.isValid());
    auto path = dir.filePath(QStringLiteral("园区.zkproj"));
    auto legacy = dir.filePath("legacy.zkproj");
    auto bad = dir.filePath("bad.zkproj");
    ProjectDocumentService service, other;
    auto* doc = service.newProject(QStringLiteral("园区"));
    auto scene = mixedProject(100);
    scene.objects["1"].parentId = "0";
    scene.objects["1"].attributes.insert("kW",12.5);
    scene.hidden.insert(ProjectLayer::Buildings);
    scene.origin = {0.25,-1.5,0};
    scene.crs = "test";
    CHECK(doc->applyScene(scene,&error));
    CHECK(service.saveProject(legacy,&error));
    CHECK(service.saveProjectAs(path,ProjectFormat::IndexedV2,&error));
    CHECK(service.lastStoredObjects()==100 && !doc->isDirty());
    CHECK(other.openProject(path,&error));
    const auto& copy = other.currentProject()->scene();
    CHECK(copy.objects==scene.objects && copy.hidden==scene.hidden && copy.origin==scene.origin && copy.crs==scene.crs);
    CHECK(other.currentProject()->projectId()==doc->projectId() && other.currentProject()->name()==doc->name());
    ProjectPage page;
    CHECK(!service.readProjectPage(path,page,4097,&error));
    QMap<QString,ProjectObject> all;
    do {
        CHECK(service.readProjectPage(path,page,7,&error));
        CHECK(page.total==100 && page.scene.objects.size()<=7 && !page.scene.objects.isEmpty());
        for (const auto& o : page.scene.objects) {
            CHECK(!all.contains(o.id));
            all.insert(o.id,o);
        }
    } while (page.more);
    CHECK(all==scene.objects);
    page = {};
    CHECK(service.readProjectPage(path,page,1,&error));
    auto o = scene.objects.value("0");
    o.name = "new";
    CHECK(doc->updateObject(o));
    CHECK(sql(path,"CREATE TRIGGER abort_header BEFORE INSERT ON project BEGIN SELECT RAISE(ABORT,'forced'); END"));
    CHECK(!service.saveProject(path,&error) && doc->isDirty() && doc->filePath()==path);
    CHECK(sql(path,"DROP TRIGGER abort_header"));
    ProjectDocumentService reader;
    CHECK(reader.openProject(path,&error) && reader.currentProject()->scene().objects==scene.objects);
    CHECK(service.saveProject(path,&error) && service.lastStoredObjects()==1);
    CHECK(!service.readProjectPage(path,page,1,&error));
    o.name = "stale";
    CHECK(other.currentProject()->updateObject(o));
    CHECK(!other.saveProject(path,&error) && other.currentProject()->isDirty());
    CHECK(reader.openProject(path,&error) && reader.currentProject()->scene().objects.value("0").name=="new");
    CHECK(doc->undo() && service.saveProject(path,&error) && service.lastStoredObjects()==1);
    CHECK(reader.openProject(path,&error) && reader.currentProject()->scene().objects==scene.objects);
    CHECK(doc->redo() && service.saveProject(path,&error));
    auto next = doc->scene();
    next.hidden.clear();
    CHECK(doc->applyScene(next,&error) && service.saveProject(path,&error) && service.lastStoredObjects()==0);
    CHECK(next.removeSubtree("0") && doc->applyScene(next,&error));
    CHECK(service.saveProject(path,&error) && service.lastStoredObjects()==2);
    CHECK(reader.openProject(path,&error) && reader.currentProject()->scene().objects==next.objects);
    CHECK(reader.currentProject()->scene().hidden.isEmpty());
    CHECK(doc->undo() && service.saveProject(path,&error) && service.lastStoredObjects()==2);
    CHECK(reader.openProject(path,&error) && reader.currentProject()->scene().objects==doc->scene().objects);
    CHECK(QFile::copy(path,bad) && sql(bad,"UPDATE objects SET data=zeroblob(2) WHERE id='0'"));
    CHECK(!service.openProject(bad,&error) && service.currentProject()==doc);
    CHECK(sql(bad,"UPDATE project SET data=zeroblob(1)"));
    CHECK(!service.openProject(bad,&error) && service.currentProject()==doc);
    CHECK(service.saveProjectAs(legacy,ProjectFormat::JsonV1,&error));
    CHECK(reader.openProject(legacy,&error) && reader.currentProject()->scene().objects==doc->scene().objects);
    CHECK(reader.saveProject(legacy,&error));
    QFile file(legacy);
    CHECK(file.open(QIODevice::ReadOnly) && file.peek(1)=="{");
    return 0;
}

static int scale(int count, bool json)
{
    QString error;
    QTemporaryDir dir;
    CHECK(dir.isValid());
    auto path = dir.filePath("scale.zkproj");
    ProjectDocumentService service;
    auto* doc = service.newProject();
    CHECK(doc->applyScene(mixedProject(count),&error));
    doc->clearHistory();
    auto o = doc->scene().objects.value("0");
    Benchmark::Metrics m;
    m.start();
    CHECK(service.saveProjectAs(path,json ? ProjectFormat::JsonV1 : ProjectFormat::Automatic,&error));
    m.finish("save");
    CHECK(service.lastStoredObjects()==count);
    m.data["bytes"] = QFileInfo(path).size();
    m.data["count"] = count;
    m.data["version"] = json ? 1 : 2;
    CHECK(service.closeCurrentProject());
    if (!json) {
        ProjectPage page;
        m.start();
        CHECK(service.readProjectPage(path,page,256,&error));
        m.finish("page256");
        CHECK(page.total==count && page.more && page.scene.objects.size()==256 && page.scene.objects.value("0")==o);
    }
    m.start();
    CHECK(service.openProject(path,&error));
    m.finish("open");
    doc = service.currentProject();
    CHECK(doc->scene().objects.size()==count && doc->scene().objects.value("0")==o);
    o.name = "edited";
    CHECK(doc->updateObject(o));
    m.start();
    CHECK(service.saveProject(path,&error));
    m.finish("resave");
    m.data["stored"] = service.lastStoredObjects();
    CHECK(service.lastStoredObjects()==(json ? count : 1));
    if (!json) {
        ProjectPage page;
        CHECK(service.readProjectPage(path,page,1,&error) && page.scene.objects.value("0")==o);
    } else {
        CHECK(service.closeCurrentProject() && service.openProject(path,&error));
        CHECK(service.currentProject()->scene().objects.value("0")==o);
    }
    m.memory();
    puts(QJsonDocument(m.data).toJson(QJsonDocument::Compact).constData());
    return 0;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc,argv);
    const auto args = app.arguments();
    if (argc==3 && args[1]=="--child") return conflict(args[2]);
    if (argc==2 && args[1]=="--process") return processTest();
    if (argc==1) return regression();
    const int count = args.value(2).toInt();
    if (args.value(1)!="--count" || count<10000 || count>1000000 ||
        !(argc==3 || (argc==4 && args.at(3)=="--v1"))) return 2;
    return scale(count,argc==4);
}
