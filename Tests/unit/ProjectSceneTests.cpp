#include "ProjectDocumentService.h"
#include "ProjectSceneAdapter_p.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

int main(int argc,char** argv)
{
    QCoreApplication app(argc,argv);
    using namespace ZKApp;
    QTemporaryDir dir;
    CHECK(dir.isValid());
    const auto path = dir.filePath(QStringLiteral("工程.zkproj"));
    ProjectDocumentService service;
    auto* doc = service.newProject(QStringLiteral("园区 A"));
    const auto uuid = doc->projectId();
    ProjectScene data;
    data.crs = "local-grid";
    data.origin = {39000000.25,3100000.5,12.125};
    ProjectObject box, line;
    box.geometry = GeometryKind::Box;
    box.layer = ProjectLayer::Buildings;
    box.vertices = {data.origin};
    box.name = QStringLiteral("屋顶");
    line.type = "cable";
    line.geometry = GeometryKind::Polyline;
    line.vertices = {data.origin,data.world({0.001,0,0})};
    line.parentId = box.id;
    line.visible = false;
    line.attributes.insert("kW",42.5);
    data.hidden.insert(ProjectLayer::Equipment);
    data.objects.insert(box.id,box);
    data.objects.insert(line.id,line);
    CHECK(doc->applyScene(data) && doc->isDirty());
    CHECK(service.saveProject(path) && !doc->isDirty());
    CHECK(doc->undo() && doc->isDirty() && doc->scene().objects.isEmpty());
    CHECK(doc->redo() && !doc->isDirty());
    auto bad = data;
    bad.objects[box.id].parentId = line.id;
    CHECK(!doc->applyScene(bad) && !doc->isDirty());
    bad.objects[box.id].parentId = "unknown";
    CHECK(!doc->applyScene(bad));
    CHECK(data.removeSubtree(box.id) && data.objects.isEmpty());
    CHECK(doc->applyScene(data) && doc->isDirty());
    CHECK(!service.saveProject(dir.path()) && doc->filePath()==path && doc->isDirty());
    QFile f(path);
    CHECK(f.open(QIODevice::ReadOnly));
    const auto original = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    for (int i=0;i<6;++i) {
        auto root = original;
        auto objects = root["objects"].toArray();
        auto first = objects.at(0).toObject();
        if (i==0) root["version"]=2;
        if (i==1) objects.append(first);
        if (i==2) first["parent"]="missing";
        if (i==3) first["vertices"]=QJsonArray{QJsonArray{1,2,"bad"}};
        if (i==4) first["geometry"]="unknown";
        objects[0]=first;
        root["objects"]=objects;
        QFile broken(dir.filePath("broken.zkproj"));
        CHECK(broken.open(QIODevice::WriteOnly));
        broken.write(i==5 ? QByteArray("{") : QJsonDocument(root).toJson());
        broken.close();
        QString error;
        CHECK(!service.openProject(broken.fileName(),&error) && !error.isEmpty());
        CHECK(service.currentProject()==doc && doc->isDirty() && doc->canUndo() && doc->filePath()==path);
    }
    CHECK(service.openProject(path));
    doc=service.currentProject();
    CHECK(doc->projectId()==uuid && !doc->isDirty() && !doc->canUndo());
    CHECK(doc->scene().crs=="local-grid" && doc->scene().objects.size()==2);
    const auto restored=doc->scene().objects.value(line.id);
    CHECK(restored.parentId==box.id && restored.type=="cable" && restored.attributes==line.attributes);
    CHECK(restored.vertices.last().x==line.vertices.last().x);
    ZKRender::SceneModel model;
    CHECK(ProjectSceneAdapter::present(doc->scene(),model));
    CHECK(model.objects().size()==2 && !model.layerVisible(ZKRender::SceneLayer::Equipment));
    const auto item=model.objects().value(line.id);
    CHECK(!item.visible && qAbs(item.vertices.last().x()-.001f)<1e-7f);
    CHECK(model.select(box.id) && !doc->isDirty());
    auto edit=box;
    edit.color="#118833";
    CHECK(doc->updateObject(edit) && doc->lastChange().modified.contains(box.id));
    CHECK(ProjectSceneAdapter::present(doc->scene(),model,&doc->lastChange()));
    CHECK(model.objects().value(box.id).color==QColor(edit.color));
    CHECK(doc->undo() && !doc->isDirty());
    CHECK(ProjectSceneAdapter::present(doc->scene(),model,&doc->lastChange()));
    CHECK(model.objects().value(box.id).color==QColor(box.color));
    CHECK(doc->applyScene(data) && service.saveProject(dir.filePath("b.zkproj")));
    CHECK(doc->lastChange().removed.size()==2);
    CHECK(doc->undo() && doc->isDirty() && doc->lastChange().added.size()==2);
    CHECK(doc->applyScene(data) && !doc->canRedo() && doc->isDirty());
    for (int i=0;i<105;++i) {
        data.crs = QString("grid-%1").arg(i);
        CHECK(doc->applyScene(data));
    }
    int n=0;
    while (doc->undo()) ++n;
    CHECK(n==100 && doc->isDirty());
    return 0;
}
