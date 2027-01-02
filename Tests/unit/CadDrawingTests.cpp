#include "../../Platform/ZKGui/CadCoordinates_p.h"
#include "ProjectDocumentService.h"
#include "../../Platform/ZKGui/CadPropertyEdit_p.h"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QFile>
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed %d: %s\n",__LINE__,#x); return 1; } } while(false)

int main(int argc,char** argv)
{
    QCoreApplication app(argc,argv);
    QTemporaryDir dir;
    CHECK(dir.isValid());
    ZKApp::ProjectDocumentService service;
    auto* doc=service.newProject("CAD");
    CadInput::Path cmd;
    for (auto mode:{CadInput::Mode::Line,CadInput::Mode::Polyline}) {
        cmd.begin(mode);
        CHECK(cmd.accept({{-4,0,0},"h",{}}));
        CHECK(cmd.accept({{1,0,0},"h","v"}));
        if (mode==CadInput::Mode::Polyline) {
            CHECK(cmd.accept({{1,3,0},{},{}}));
            cmd.back();
            CHECK(cmd.accept({{1,4,0},{},{}}));
        }
        const auto obj=cmd.object();
        CHECK(obj);
        const auto before=doc->scene().objects;
        ZKApp::ProjectEdit edit;
        edit.add(*obj);
        CHECK(doc->commit(edit) && doc->isDirty());
        CHECK(doc->scene().objects.value(obj->id)==*obj);
        CHECK(doc->undo() && doc->scene().objects==before);
        CHECK(doc->redo() && doc->scene().objects.value(obj->id)==*obj);
    }
    cmd.begin(CadInput::Mode::Polyline);
    for (auto text:{"100,200,0","@10,5,0","@10<90"}) {
        std::optional<CadInput::Position> base;
        if (!cmd.vertices().isEmpty()) base=cmd.vertices().last().world;
        auto p=CadInput::parseCoordinates(text,doc->scene().origin,base);
        CHECK(p && cmd.accept({*p,{},{}}));
    }
    const auto exact=*cmd.object();
    CHECK((exact.vertices.last()==CadInput::Position{110,215,0}));
    ZKApp::ProjectEdit exactEdit;
    exactEdit.add(exact);
    CHECK(doc->commit(exactEdit) && doc->undo() && !doc->scene().objects.contains(exact.id));
    CHECK(doc->redo() && doc->scene().objects.value(exact.id)==exact);
    const auto baseline=doc->scene().objects;
    for (int i=0;i<100;++i) {
        cmd.begin(CadInput::Mode::Polyline);
        CHECK(cmd.accept({{1,2,0},{},{}}) && cmd.accept({{2,3,0},{},{}}));
        cmd.cancel();
        CHECK(!cmd.object() && doc->scene().objects==baseline);
        cmd.begin(i%2 ? CadInput::Mode::Line : CadInput::Mode::Polyline);
        CHECK(cmd.accept({{1,2,0},{},{}}) && cmd.accept({{2,3,0},{},{}}));
        if (!(i%2)) CHECK(cmd.accept({{3,4,0},{},{}}));
        auto object=cmd.object();
        CHECK(object);
        ZKApp::ProjectEdit edit;
        edit.add(*object);
        CHECK(doc->commit(edit) && doc->undo() && doc->scene().objects==baseline);
        CHECK(doc->redo() && doc->scene().objects.value(object->id)==*object);
        CHECK(doc->undo() && doc->scene().objects==baseline);
    }
    std::puts("CAD backend completed=100 cancelled=100 undo/redo=100");
    using CadInput::Mode;
    for (auto kind:{Mode::Rectangle,Mode::Circle,Mode::ThreePoint,Mode::ArcThrough,Mode::ArcCenter}) {
        cmd.begin(kind);
        CHECK(cmd.accept({{0,0,3}}));
        CHECK(cmd.accept({{4,3,3}}));
        if (CadInput::needsThree(kind)) CHECK(cmd.accept({{4,0,3}}));
        const auto shape=cmd.object();
        CHECK(shape && shape->attributes.contains("cad"));
        ZKApp::ProjectEdit edit;
        edit.add(*shape);
        CHECK(doc->commit(edit) && doc->undo() && doc->redo());
        CHECK(doc->scene().objects.value(shape->id)==*shape);
    }
    QString error;
    const auto all=doc->scene().objects;
    for (const auto& obj:all) {
        CHECK(!CadProperties::describe(obj).isEmpty());
        const bool path=CadProperties::path(obj);
        const QString key=path?"0":obj.type=="cad.rectangle"?"width":"radius";
        const QString value=path?"7,8,9":"6.75";
        CHECK(!CadProperties::apply(*doc,obj,key,path?"1,2":"-2",error));
        CHECK(doc->scene().objects.value(obj.id)==obj);
        CHECK(CadProperties::apply(*doc,obj,key,value,error));
        const auto updated=doc->scene().objects.value(obj.id);
        CHECK(updated.name==obj.name && updated.id==obj.id && updated.vertices!=obj.vertices);
        CHECK(!CadProperties::apply(*doc,obj,key,value,error));
        CHECK(doc->undo() && doc->scene().objects.value(obj.id)==obj);
        CHECK(doc->redo() && doc->scene().objects.value(obj.id)==updated);
    }
    ZKApp::ProjectObject circle;
    for (const auto& obj:doc->scene().objects) if (obj.type=="cad.circle") circle=obj;
    CHECK(circle.type=="cad.circle");
    for (int i=0;i<100;++i) {
        CHECK(CadProperties::apply(*doc,circle,"diameter",QString::number(20+i),error));
        CHECK(CadInput::Primitive::read(doc->scene().objects.value(circle.id))->radius==(20+i)*.5);
        CHECK(doc->undo() && doc->scene().objects.value(circle.id)==circle);
    }
    ZKApp::ProjectEdit hide;
    hide.setLayerVisible(circle.layer,false);
    CHECK(doc->commit(hide) && !CadProperties::apply(*doc,circle,"radius","1",error) && doc->undo());
    auto protectedCircle=circle;
    protectedCircle.attributes.insert("pluginId","com.test.locked");
    CHECK(doc->updateObject(protectedCircle));
    service.setActivePluginSchemas({});
    CHECK(!CadProperties::apply(*doc,protectedCircle,"radius","1",error));
    service.setActivePluginSchemas({{"com.test.locked",1}});
    CHECK(doc->undo());
    std::puts("CAD properties edited=100 undo=100 protected=PASS hidden=PASS");
    const auto expected=doc->scene().objects;
    CHECK(expected.size()==8);
    for (auto format:{ZKApp::ProjectFormat::JsonV1,ZKApp::ProjectFormat::IndexedV2}) {
        auto file=dir.filePath(QString::number(int(format))+".zkproj");
        CHECK(service.saveProjectAs(file,format));
        CHECK(service.closeCurrentProject() && service.openProject(file));
        CHECK(service.currentProject()->scene().objects==expected);
        auto* reopened=service.currentProject();
        const auto original=QFile::permissions(file);
        CHECK(QFile::setPermissions(file,QFileDevice::ReadOwner|QFileDevice::ReadUser));
        const bool denied=!CadProperties::apply(*reopened,circle,"radius","9",error);
        CHECK(QFile::setPermissions(file,original));
        CHECK(denied && !reopened->isDirty() && reopened->scene().objects==expected);
        CHECK(CadProperties::editable(*reopened,circle));
        for (auto object:service.currentProject()->scene().objects) {
            if (!object.attributes.contains("cad")) continue;
            const auto proxy=object.vertices;
            object.vertices.clear();
            const auto restored=CadInput::Primitive::read(object);
            CHECK(restored && restored->outline()==proxy);
        }
    }
    return 0;
}
