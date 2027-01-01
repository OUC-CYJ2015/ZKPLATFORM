#include "CadCoordinates_p.h"
#include "CadCommand_p.h"
#include "CadPreview_p.h"
#include <QGuiApplication>
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed %d: %s\n",__LINE__,#x); return 1; } } while(false)
int main(int argc,char** argv) {
    QGuiApplication app(argc,argv);
    using namespace CadInput;
    const Position origin{4200000,31000000,1200};
    auto at=[&](QString s){return parseCoordinates(s,origin,origin);};
    CHECK((at("100, 200,0")==Position{100,200,0}));
    CHECK((at("-1.5,2")==Position{-1.5,2,1200}));
    CHECK((at("@10,5,-1")==Position{4200010,31000005,1199}));
    CHECK((at("@10<-90")==Position{4200000,30999990,1200}));
    auto polar=at("@10<45");
    CHECK(polar && std::abs(polar->x-origin.x-std::sqrt(50.))<1e-8 &&
          std::abs(polar->y-origin.y-std::sqrt(50.))<1e-8);
    CHECK(!parseCoordinates("@1,2",origin,{}));
    for (auto bad:{"","@","@0<90","-1<45","1,,2","@1<90,2","inf,1","1,NaN","1e20,0","1,2,3,4"})
        CHECK(!at(bad));
    CHECK((orthogonal(origin,origin+Position{-3,3,4})==Position{4199997,31000000,1200}));
    CHECK((orthogonal(origin,origin+Position{2,-4,1})==Position{4200000,30999996,1200}));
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
    {
        using CadInput::Mode;
        CadInput::Path shape;
        shape.begin(Mode::Rectangle);
        CHECK(shape.accept({{4,3,7}}));
        CHECK(!shape.accept({{4,2,7}}) && !shape.accept({{2,2,8}}));
        CHECK(shape.accept({{0,0,7}}));
        auto rect=*shape.object();
        CHECK(rect.vertices.size()==5 && rect.vertices.first()==rect.vertices.last());
        CHECK(rect.type=="cad.rectangle" && rect.vertices[1].x==0 && rect.vertices[1].y==3);
        shape.begin(Mode::Circle);
        CHECK(shape.accept({{1,1,0}}) && !shape.accept({{1,1,0}}));
        CHECK(shape.accept({{4,5,0}}));
        CHECK(shape.object()->attributes.value("cad").toObject().value("radius").toDouble()==5);
        shape.begin(Mode::ThreePoint);
        auto a=scene.origin;
        CHECK(shape.accept({a}) && shape.accept({a+ZKApp::ProjectPoint{6,0,0}}));
        CHECK(!shape.object() && !shape.accept({a+ZKApp::ProjectPoint{7,0,0}}));
        CHECK(!shape.accept({a}) && shape.vertices().size()==2);
        shape.back();
        CHECK(shape.accept({a+ZKApp::ProjectPoint{6,0,0}}));
        CHECK(shape.accept({a+ZKApp::ProjectPoint{3,3,0}}));
        const auto circle=*shape.object();
        const auto data=circle.attributes.value("cad").toObject();
        CHECK(data.value("radius").toDouble()==3 && data.value("center").toArray()[0].toDouble()==a.x+3);
        CHECK(circle.vertices.size()==129 && circle.vertices.first()==circle.vertices.last());
        scene.objects.insert(circle.id,circle);
        CHECK(scene.valid());
    }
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
