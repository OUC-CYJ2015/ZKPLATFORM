#include "ViewCubeWindow_p.h"
#include "ViewHistory_p.h"
#include <QJsonDocument>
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

template<class Predicate>
static bool until(Predicate ready,int timeout=1000)
{
    QElapsedTimer elapsed;
    elapsed.start();
    while (!ready() && elapsed.elapsed()<timeout) pump(3);
    return ready();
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
    ViewHistory history;
    for (int i=0;i<70;++i) history.record({{"n",i}});
    CHECK(!history.canStep(1));
    for (int i=68;i>=6;--i) CHECK(history.step(-1).value("n").toInt()==i);
    CHECK(!history.canStep(-1));
    CHECK(history.step(1).value("n").toInt()==7);
    history.record({{"n",7}});
    CHECK(history.canStep(1));
    history.record({{"n",101}});
    CHECK(!history.canStep(1) && history.step(-1).value("n").toInt()==7);
    CHECK(gesture(Qt::LeftButton,{})==MouseGesture::Select);
    CHECK(gesture(Qt::MiddleButton,{})==MouseGesture::Pan);
    CHECK(gesture(Qt::MiddleButton,Qt::ShiftModifier)==MouseGesture::Orbit);
    CHECK(gesture(Qt::MiddleButton|Qt::LeftButton,{})==MouseGesture::Pan);
    CHECK(gesture(Qt::RightButton,{})==MouseGesture::Native);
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
    int fits=0,homes=0,changes=0,starts=0;
    cube.started=[&]{ ++starts; };
    auto pose=Nav::standard({0,-1,0});
    cube.sync(pose);
    cube.apply=[&](QQuaternion q){pose=q; cube.sync(q); ++changes;};
    cube.fit=[&]{++fits;};
    cube.home=[&]{++homes;};
    cube.place();
    host.show();
    cube.show();
    CHECK(until([&]{return cube.paintSerial>0;}));
#ifdef Q_OS_WIN
    CHECK(cube.requestedFormat().alphaBufferSize()==0);
    CHECK(!cube.flags().testFlag(Qt::FramelessWindowHint));
#endif
    const auto overlay=cube.renderOverlay(2.);
    const int side=overlay.width();
    const auto centerY=qRound(side*.525+2*qMax(0.,30.-.03*cube.width()));
    CHECK(qAlpha(overlay.pixel(0,0))==0 && qAlpha(overlay.pixel(side/2,centerY))==255);
    CHECK(!cube.mask().contains({0,0}) && cube.mask().contains({cube.width()/2,qRound(cube.width()*.525+qMax(0.,30.-.03*cube.width()))}));
    QImage coverage(4,1,QImage::Format_ARGB32_Premultiplied);
    coverage.fill(Qt::transparent);
    coverage.setPixel(1,0,qRgba(0,0,0,64));
    coverage.setPixel(2,0,qRgba(0,0,0,255));
    CHECK(ViewCubeWindow::footprint(coverage,true)==QRegion(1,0,2,1));
    CHECK(ViewCubeWindow::footprint(coverage,false)==QRegion(2,0,1,1));
    const auto offset=[&](double width){return qMax(0.,30.-(cube.options.compass?.03:.17)*width);};
    const int seamY=qRound(side*.39+2*offset(cube.width()));
    // Check for seams across the former vertical hit-zone boundary.
    for (int x=int(side*.58);x<int(side*.64);++x) {
        const auto color=overlay.pixel(x,seamY);
        CHECK(qAlpha(color)==255 && qAbs(qRed(color)-qRed(overlay.pixel(x+1,seamY)))<4);
    }
    CHECK(qAbs(cube.x()+cube.width()-host.width()+8)<=1);
    for (auto corner:{"top-left","top-right","bottom-left","bottom-right"}) {
        cube.options.corner=corner;
        cube.options.sizePercent=75;
        cube.place();
        CHECK(cube.width()==163);
        CHECK(qAbs(cube.x()-(cube.options.corner.endsWith("right")?host.width()-171:8))<=1);
        CHECK(qAbs(cube.y()-(cube.options.corner.startsWith("bottom")?host.height()-cube.height()-8:8))<=1);
    }
    cube.options.sizePercent=0;
    cube.options.corner="bottom-left";
    cube.options.compass=false;
    cube.place();
    CHECK(qAbs(cube.x()-8)<=1 && qAbs(cube.y()+cube.height()-host.height()+8)<=1);
    const double w=cube.width();
    const QPointF edge(w*.5,w*.36+offset(w)),center(w*.5,w*.525+offset(w));
    mouse(cube,QEvent::MouseButtonPress,edge);
    mouse(cube,QEvent::MouseButtonRelease,edge);
    pump(520);
    CHECK(fits==1 && changes>0 && Nav::nearest(pose.rotatedVector({0,0,1}))==QVector3D(0,-1,1));
    mouse(cube,QEvent::MouseButtonPress,center);
    mouse(cube,QEvent::MouseMove,center+QPointF(w*.42,0));
    mouse(cube,QEvent::MouseButtonRelease,center+QPointF(w*.42,0));
    pump(520);
    CHECK(fits==1 && Nav::nearest(pose.rotatedVector({0,0,1}))!=QVector3D(0,-1,1));
    cube.change(rotations.first(),true);
    pump(45);
    cube.cancel();
    const int stopped=changes;
    pump(270);
    CHECK(changes==stopped && fits==1);
    mouse(cube,QEvent::MouseButtonPress,{15,15});
    mouse(cube,QEvent::MouseButtonRelease,{15,15});
    CHECK(homes==1 && starts==3);
    cube.options.compass=true;
    cube.whiteBackground=true;
    cube.place();
    CHECK(until([&]{return cube.isExposed();}));
    // Empty button plates disappear on exit. A move in the exposed host
    // reveals the actual toolbar, including the hollow arrow centres.
    const QPoint cw(int(w)-15,15), ccw(int(w)-47,15);
    auto hostMove=[&](QPoint pos){
        QMouseEvent e(QEvent::MouseMove,pos,host.mapToGlobal(pos),Qt::NoButton,Qt::NoButton,Qt::NoModifier);
        QCoreApplication::sendEvent(&host,&e);
    };
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(&cube,&leave);
    hostMove({1,1});
    CHECK(until([&]{return !cube.mask().contains(cw) && !cube.mask().contains(ccw)
                         && !cube.mask().contains({15,15});}));
    hostMove(cube.position()+cw);
    CHECK(until([&]{return cube.mask().contains(cw) && cube.mask().contains(ccw)
                         && cube.mask().contains({15,15});}));
    pose=Nav::standard({0,0,1});
    cube.sync(pose);
    for (auto point:{cw,ccw}) {
        mouse(cube,QEvent::MouseButtonPress,point);
        mouse(cube,QEvent::MouseButtonRelease,point);
        pump(520);
        const auto expected=point==cw ? QVector3D(-1,0,0) : QVector3D(0,1,0);
        CHECK((pose.rotatedVector({0,1,0})-expected).length()<1.e-5);
        CHECK((pose.rotatedVector({0,0,1})-QVector3D(0,0,1)).length()<1.e-5);
        CHECK(fits==1);
    }
    // Start on painted band pixels, away from all four cardinal labels.
    // Check short drags, coalesced release, both sides of the ring, and
    // edge-on motion after the user has clicked East.
    for (const auto& start:{Nav::standard({0,0,1}),Nav::standard({1,0,0})}) {
        const ViewCubeCompass ring(start,w);
        const auto base=ring.at(qDegreesToRadians(45.))+QPointF(0,offset(w));
        for (const int sign:{-1,1}) {
            const auto serial=cube.paintSerial;
            pose=start;
            cube.sync(start);
            cube.update();
            CHECK(until([&]{return cube.paintSerial>serial && cube.paintedPose==start;}));
            CHECK(cube.mask().contains(base.toPoint()));
            const auto end=base+QPointF(6.*sign,0);
            const int commits=starts;
            mouse(cube,QEvent::MouseButtonPress,base);
            if (sign>0) mouse(cube,QEvent::MouseMove,end);
            mouse(cube,QEvent::MouseButtonRelease,end);
            CHECK(starts==commits+1 && fits==1);
            CHECK(qAbs(QQuaternion::dotProduct(pose,start))<.9999f);
            CHECK(qAbs(pose.rotatedVector({0,0,1}).z()-start.rotatedVector({0,0,1}).z())<1.e-5);
        }
    }
    // Click each target from a different orientation via the child window.
    int clicked=0;
    for (const auto& target:rotations) {
        const auto dir=Nav::nearest(target.rotatedVector({0,0,1}));
        bool found=false;
        for (const auto& start:rotations) {
            if (Nav::nearest(start.rotatedVector({0,0,1}))==dir) continue;
            const auto tiles=Nav::tiles(start,{w*.5,w*.525},w*ViewCubeCompass::half);
            for (const auto& tile:tiles) {
                if (tile.direction!=dir) continue;
                const QPointF shift(0,offset(w));
                const auto nativePoint=(tile.polygon.boundingRect().center()+shift).toPoint();
                if (Nav::hit(tiles,QPointF(nativePoint)-shift)!=dir) continue;
                const auto previousPaint=cube.paintSerial;
                cube.sync(start);
                cube.update();
                CHECK(until([&]{return cube.paintSerial>previousPaint && cube.paintedPose==start;}));
                if (!cube.mask().contains(nativePoint))
                    std::fprintf(stderr,"mask miss: %d,%d w=%d DPR=%.2f frame=%llu\n",
                                 nativePoint.x(),nativePoint.y(),cube.width(),cube.devicePixelRatio(),
                                 static_cast<unsigned long long>(cube.paintSerial));
                CHECK(cube.mask().contains(nativePoint));
                const int previous=fits;
                mouse(cube,QEvent::MouseButtonPress,nativePoint);
                mouse(cube,QEvent::MouseButtonRelease,nativePoint);
                QElapsedTimer elapsed;
                elapsed.start();
                while (fits==previous && elapsed.elapsed()<700) pump(5);
                CHECK(fits==previous+1 && qAbs(QQuaternion::dotProduct(pose,target))>.9999f);
                ++clicked;
                found=true;
                break;
            }
            if (found) break;
        }
        CHECK(found);
    }
    CHECK(clicked==26);
    std::printf("DPR=%.2f, 26 clicks, 26 directions, 486 cells, 676 transitions and native child input passed\n",cube.devicePixelRatio());
}
