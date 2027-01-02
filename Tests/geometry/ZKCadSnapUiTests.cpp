#include "CadSnapCache_p.h"
#include "CadSnapMarker_p.h"
#include <QThread>
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)

template<class F> bool until(F done)
{
    QElapsedTimer t;
    t.start();
    while (!done() && t.elapsed()<3000) {
        QCoreApplication::processEvents();
        QThread::msleep(1);
    }
    return done();
}

int main(int argc,char** argv)
{
    QGuiApplication app(argc,argv);
    CadSnapCache cache;
    ZKApp::ProjectScene scene;
    ZKApp::ProjectObject o;
    o.id="p";
    o.vertices={{0,0,0}};
    scene.objects.insert(o.id,o);
    int publications=0;
    cache.published=[&]{ ++publications; };
    for (int i=0;i<100;++i) cache.request(scene);
    CHECK(cache.builds()==1);
    for (int i=0;i<3;++i) {
        cache.invalidate();
        cache.request(scene);
    }
    CHECK(until([&]{return cache.current()!=nullptr;}));
    CHECK(cache.builds()==2 && publications==1 && cache.revision()==4);
    QWindow host;
    host.resize(800,600);
    host.show();
    CadSnapMarker marker(&host);
    CHECK(marker.flags().testFlag(Qt::WindowTransparentForInput));
    int serial=0;
    for (auto kind:{ZKCad::SnapKind::Point,ZKCad::SnapKind::Endpoint,
                    ZKCad::SnapKind::Midpoint,ZKCad::SnapKind::Intersection,
                    ZKCad::SnapKind::Center,ZKCad::SnapKind::Quadrant}) {
        ZKCad::SnapCandidate hit{};
        hit.kind=kind;
        hit.id=o.id;
        hit.x=serial%2?799:1;
        hit.y=serial<2?1:599;
        QElapsedTimer t;
        t.start();
        marker.display(hit,t);
        ++serial;
        CHECK(until([&]{return marker.property("snapPaintSerial").toInt()==serial;}));
        CHECK(marker.isVisible() && !marker.mask().isEmpty());
        CHECK(marker.property("snapKind").toInt()==int(kind));
        CHECK(!marker.property("snapText").toString().isEmpty());
        marker.hide();
    }
    cache.invalidate();
    CHECK(!cache.current());
    cache.request(scene);
    return 0;
}
