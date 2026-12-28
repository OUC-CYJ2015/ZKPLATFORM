#include "ViewCubeWindow_p.h"
#include <QElapsedTimer>
#include <QThread>
#include <cstdio>

using namespace ZKRender;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

static void pump(int ms)
{
    QElapsedTimer t;
    t.start();
    do { QCoreApplication::processEvents(); QThread::msleep(2); } while (t.elapsed()<ms);
}

static void mouse(QWindow& w,QEvent::Type type,QPointF pos)
{
    QMouseEvent event(type,pos,pos,type==QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton,
                      type==QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton,Qt::NoModifier);
    QCoreApplication::sendEvent(&w,&event);
}

int main(int argc,char** argv)
{
    QApplication app(argc,argv);
    QList<QQuaternion> rotations;
    int cells=0;
    for (int x=-1;x<=1;++x) for (int y=-1;y<=1;++y) for (int z=-1;z<=1;++z) {
        if (!x && !y && !z) continue;
        QVector3D d(x,y,z);
        auto q=Nav::standard(d);
        rotations.append(q);
        CHECK(Nav::nearest(q.rotatedVector({0,0,1}))==d);
        CHECK((q.rotatedVector({0,0,1})-d.normalized()).length()<1.e-5f);
        auto tiles=Nav::tiles(q,{100,100},40);
        CHECK(tiles.size()==9*(qAbs(x)+qAbs(y)+qAbs(z)));
        for (const auto& tile:tiles) {
            CHECK(Nav::hit(tiles,tile.polygon.boundingRect().center())==tile.direction);
            ++cells;
        }
        CHECK(Nav::hit(tiles,{0,0}).isNull());
    }
    CHECK(rotations.size()==26 && cells==486);
    for (auto a:rotations) for (auto b:rotations) {
        for (int i=0;i<=20;++i) {
            const auto q=Nav::interpolate(a,b,i/20.f);
            CHECK(qAbs(q.length()-1)<1.e-5);
            if (i==20) CHECK(qAbs(QQuaternion::dotProduct(q,b))>.9999f);
        }
    }
    QWindow host;
    host.resize(640,480);
    ViewCubeWindow cube(&host);
    int fits=0,homes=0,changes=0;
    auto pose=Nav::standard({0,-1,0});
    cube.sync(pose);
    cube.apply=[&](QQuaternion q){pose=q; cube.sync(q); ++changes;};
    cube.fit=[&]{++fits;};
    cube.home=[&]{++homes;};
    cube.place();
    host.show();
    cube.show();
    pump(25);
    CHECK(cube.x()+cube.width()==host.width()-8);
    cube.options.corner="bottom-left";
    cube.options.compass=false;
    cube.place();
    CHECK(cube.x()==8 && cube.y()+cube.height()==host.height()-8);
    const double w=cube.width();
    const QPointF edge(w*.5,w*.36),center(w*.5,w*.525);
    mouse(cube,QEvent::MouseButtonPress,edge);
    mouse(cube,QEvent::MouseButtonRelease,edge);
    pump(330);
    CHECK(fits==1 && changes>0 && Nav::nearest(pose.rotatedVector({0,0,1}))==QVector3D(0,-1,1));
    mouse(cube,QEvent::MouseButtonPress,center);
    mouse(cube,QEvent::MouseMove,center+QPointF(w*.42,0));
    mouse(cube,QEvent::MouseButtonRelease,center+QPointF(w*.42,0));
    pump(330);
    CHECK(fits==1 && Nav::nearest(pose.rotatedVector({0,0,1}))!=QVector3D(0,-1,1));
    cube.change(rotations.first(),true);
    pump(45);
    cube.cancel();
    const int stopped=changes;
    pump(270);
    CHECK(changes==stopped && fits==1);
    mouse(cube,QEvent::MouseButtonPress,{w*.5,5});
    mouse(cube,QEvent::MouseButtonRelease,{w*.5,5});
    CHECK(homes==1);
    std::printf("26 directions, 486 cells, 676 transitions and native child input passed\n");
}
