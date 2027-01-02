#include "CadProperties_p.h"
#include "ProjectSnapIndex_p.h"
#include "CurveDetail_p.h"
#include <QElapsedTimer>
#include <QImage>
#include <QPainter>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed %d: %s\n",__LINE__,#x); return 1; } } while(false)
using namespace CadProperties;

static int matrix(int count)
{
    const int side=int(std::ceil(std::sqrt(count)));
    auto shape=[&](int i) {
        return Primitive{i%2?Mode::ArcThrough:Mode::Circle,
            {i%side+.5,i/side+.5,.5},{},.35,0,i%2?-turn*.75:turn};
    };
    ZKApp::ProjectScene scene;
    QVector<ZKCad::SnapPrimitive> anchors;
    anchors.reserve(6*count);
    QElapsedTimer timer;
    auto ms=[&]{return timer.nsecsElapsed()/1e6;};
    timer.start();
    for (int i=0;i<count;++i)
        ProjectSnap::appendCurve(anchors,scene,QString::number(1000000+i),0,shape(i));
    const auto anchorMs=ms();
    CHECK(anchors.size()==count/2*13);
    ZKCad::SnapIndex index;
    timer.restart();
    CHECK(index.rebuild(std::move(anchors),1));
    const auto buildMs=ms();
    ZKCad::SnapQuery q;
    q.revision=1;
    q.width=q.height=2000;
    q.radius=3;
    q.clip={2./side,0,0,-1,0,2./side,0,-1,0,0,1,0,0,0,0,1};
    QVector<double> times;
    for (int j=0;j<100;++j) {
        const int i=(j*7919+7)%count;
        q.x=shape(i).origin.x*q.width/side;
        q.y=shape(i).origin.y*q.height/side;
        timer.restart();
        const auto hits=index.query(q);
        times.append(ms());
        CHECK(!hits.candidates.isEmpty() && hits.candidates.first().kind==ZKCad::SnapKind::Center &&
              hits.candidates.first().id==QString::number(1000000+i));
    }
    std::sort(times.begin(),times.end());
    Object samples[2];
    for (int i=0;i<2;++i) {
        samples[i].geometry=ZKApp::GeometryKind::Polyline;
        shape(i).write(samples[i]);
    }
    timer.restart();
    for (int i=0;i<100;++i) {
        auto edited=change(samples[i%2],"radius",QString::number(2+i));
        CHECK(edited && Primitive::read(*edited)->radius==2+i);
    }
    const double editMs=ms();
    // Bounded batches keep a million display polylines out of memory.
    QImage image(2000,2000,QImage::Format_RGB32);
    image.fill(Qt::black);
    QPainter painter(&image);
    painter.setPen(Qt::white);
    vsg::dmat4 projection;
    projection(0,0)=projection(1,1)=2./side;
    double tessMs=0,rasterMs=0;
    qint64 segments=0;
    for (int begin=0;begin<count;begin+=1024) {
        QVector<QPolygonF> batch;
        timer.restart();
        for (int i=begin;i<std::min(count,begin+1024);++i) {
            auto c=shape(i);
            const int n=ZKRender::curveResolution(projection,2000,2000,{c.origin.x,c.origin.y,.5},c.radius);
            QPolygonF poly;
            for (const auto& p:c.outline(n)) poly.append({p.x*2000/side,p.y*2000/side});
            segments+=poly.size()-1;
            batch.append(std::move(poly));
        }
        tessMs+=ms();
        timer.restart();
        for (const auto& poly:batch) painter.drawPolyline(poly);
        rasterMs+=ms();
    }
    painter.end();
    CHECK(segments>=count*24 && !image.isNull());
    std::printf("curves=%d centers=100 segments=%lld anchorsMs=%.3f buildMs=%.3f snapP95Ms=%.6f edit100Ms=%.3f tessMs=%.3f cpuRasterMs=%.3f\n",
        count,static_cast<long long>(segments),anchorMs,buildMs,times[94],editMs,tessMs,rasterMs);
    return 0;
}

int main(int argc,char** argv)
{
    if ((argc==2 && QByteArray(argv[1])=="--matrix") || qEnvironmentVariableIntValue("ZK_CAD_CURVE_MATRIX")==1) {
        for (int n:{10000,100000,1000000}) CHECK(matrix(n)==0);
    }
    Object o;
    o.geometry=ZKApp::GeometryKind::Polyline;
    o.name="custom";
    o.type="cad.line";
    o.vertices={{0,0,0},{3,4,0}};
    CHECK(describe(o).at(2).value=="5" && !change(o,"0","3,4,0"));
    CHECK(!change(o,"1","nan,2,3") && change(o,"1","1,2,3"));
    o.type="cad.polyline";
    o.vertices.append({3,4,2});
    CHECK(describe(o).last().value=="7" && change(o,"2","1,2,3"));
    Primitive{Mode::Rectangle,{5,6,2},{2,2,2}}.write(o);
    o.name="custom";
    auto w=change(o,"width","7");
    CHECK(w && w->name==o.name && w->vertices[2].x==-2 && !change(o,"height","0"));
    auto moved=change(*w,"origin","1,2,3");
    CHECK(moved && (moved->vertices[2]==P{-6,-2,3}));
    Primitive{Mode::Circle,{1,2,3},{},2}.write(o);
    auto d=change(o,"diameter","10");
    CHECK(d && Primitive::read(*d)->radius==5 && !change(o,"radius","inf"));
    Primitive{Mode::ArcThrough,{1,2,3},{},2,0,turn*.25}.write(o);
    CHECK(!change(o,"sweep","360") && !change(o,"sweep","0"));
    auto a=change(o,"start","90");
    CHECK(a && std::abs(a->vertices.front().y-4)<1e-10);
    auto b=change(*a,"sweep","-90");
    CHECK(b && std::abs(b->vertices.last().x-3)<1e-10);
    CHECK(!change(*b,"diameter","10"));
    return 0;
}
