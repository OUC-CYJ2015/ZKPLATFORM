#include "../../Platform/ZKGui/CadCommand_p.h"
#include "ProjectDocumentService.h"
#include <QCoreApplication>
#include <QTemporaryDir>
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
    const auto expected=doc->scene().objects;
    CHECK(expected.size()==2);
    for (auto format:{ZKApp::ProjectFormat::JsonV1,ZKApp::ProjectFormat::IndexedV2}) {
        auto file=dir.filePath(QString::number(int(format))+".zkproj");
        CHECK(service.saveProjectAs(file,format));
        CHECK(service.closeCurrentProject() && service.openProject(file));
        CHECK(service.currentProject()->scene().objects==expected);
    }
    return 0;
}
