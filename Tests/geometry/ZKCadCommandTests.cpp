#include "CadCommand_p.h"
#include "CadPreview_p.h"
#include <QGuiApplication>
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed %d: %s\n",__LINE__,#x); return 1; } } while(false)
int main(int argc,char** argv) {
    QGuiApplication app(argc,argv);
    using namespace CadInput;
    Path cmd;
    Point p{{4200000,31000000,1200},"a","b"};
    CHECK(!cmd.accept(p));
    cmd.begin();
    CHECK(!cmd.accept({{NAN,0,0},{},{}}));
    CHECK(cmd.accept(p) && !cmd.accept(p) && cmd.phase()==Phase::Next);
    p.world.x+=.001;
    CHECK(cmd.accept(p) && cmd.vertices().last().world==p.world && cmd.vertices().first().other=="b");
    CHECK(cmd.phase()==Phase::Complete && !cmd.accept(p));
    cmd.begin();
    CHECK(cmd.vertices().isEmpty() && cmd.accept(p));
    cmd.cancel();
    CHECK(cmd.vertices().isEmpty() && cmd.phase()==Phase::Idle);
    cmd.begin(Mode::Polyline);
    CHECK(cmd.accept(p) && !cmd.object());
    p.world.x+=2; CHECK(cmd.accept(p));
    p.world.y+=3; CHECK(cmd.accept(p));
    CHECK(cmd.object()->vertices.size()==3 && cmd.object()->type=="cad.polyline");
    cmd.back(); CHECK(cmd.object()->vertices.size()==2);
    cmd.back(); cmd.back(); CHECK(cmd.phase()==Phase::First);
    cmd.begin(Mode::Line); CHECK(cmd.accept(p));
    p.world.y+=2; CHECK(cmd.accept(p) && cmd.object()->type=="cad.line");
    ZKApp::ProjectScene scene;
    scene.origin={4200000,31000000,1200};
    auto line=*cmd.object(); scene.objects.insert(line.id,line); CHECK(scene.valid());
    QWindow host;
    host.resize(500,400);
    host.show();
    CadPreview preview(&host);
    preview.display({},QLineF(20,20,450,350));
    app.processEvents();
    CHECK(preview.isVisible() && preview.flags().testFlag(Qt::WindowTransparentForInput));
    CHECK(!preview.mask().isEmpty() && !preview.mask().contains(QPoint(10,200)));
    preview.display({QLineF(40,80,240,80)},QLineF(240,80,240,300));
    auto visible=[&](int x,int y){return preview.mask().contains(QPoint(x,y)-preview.position());};
    CHECK(visible(100,80) && visible(240,84) && !visible(240,92));
    for (int offset:{0,5,-5}) {
        const QPoint pointer(240+offset,300);
        preview.display({QLineF(40,80,240,80)},QLineF(240,80,240,300),pointer);
        CHECK(!visible(pointer.x(),pointer.y()) && visible(240,308));
        CHECK(visible(100,80) && visible(240,84));
    }
    preview.hide();
    CHECK(!preview.isVisible());
    return 0;
}
