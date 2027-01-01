#include "CadCommand_p.h"
#include "CadPreview_p.h"
#include <QGuiApplication>
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed %d: %s\n",__LINE__,#x); return 1; } } while(false)
int main(int argc,char** argv) {
    QGuiApplication app(argc,argv);
    using namespace CadInput;
    TwoPoint cmd;
    Point p{{4200000,31000000,1200},"a","b"};
    CHECK(!cmd.accept(p));
    cmd.begin();
    CHECK(!cmd.accept({{NAN,0,0},{},{}}));
    CHECK(cmd.accept(p) && !cmd.accept(p) && cmd.phase()==Phase::Next);
    p.world.x+=.001;
    CHECK(cmd.accept(p) && cmd.end()->world==p.world && cmd.anchor()->other=="b");
    CHECK(cmd.phase()==Phase::Complete && !cmd.accept(p));
    cmd.begin();
    CHECK(!cmd.anchor() && !cmd.end() && cmd.accept(p));
    cmd.cancel();
    CHECK(!cmd.anchor() && cmd.phase()==Phase::Idle);
    QWindow host;
    host.resize(500,400);
    host.show();
    CadPreview preview(&host);
    preview.display({20,20},{450,350});
    app.processEvents();
    CHECK(preview.isVisible() && preview.flags().testFlag(Qt::WindowTransparentForInput));
    CHECK(!preview.mask().isEmpty() && !preview.mask().contains(QPoint(10,200)));
    preview.hide();
    CHECK(!preview.isVisible());
    return 0;
}
