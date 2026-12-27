#include "SceneBatch_p.h"
#include "BenchmarkScene.h"
#include <random>
#include <cstdio>
#include "Metrics.h"

using namespace ZKRender;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

static auto ray(double x, double y, double dx=0, double dy=0)
{
    return vsg::LineSegmentIntersector::create(vsg::dvec3(x-dx,y-dy,5),vsg::dvec3(x+dx,y+dy,-5));
}

static int changes(bool instancing)
{
    SceneModel model;
    SceneLayers layers;
    ChunkScene scene;
    scene.instancing = instancing;
    scene.bvh = true;
    SceneObject wire, panel, mesh, point;
    wire.id = "wire";
    wire.primitive = Primitive::Polyline;
    wire.vertices = {{-20,0,0},{20,0,0}};
    panel.id = "z";
    panel.primitive = Primitive::Box;
    panel.size = {2,.1f,.1f};
    panel.rotation = QQuaternion::fromAxisAndAngle(0,0,1,90);
    panel.vertices = {{0,0,1}};
    auto twin = panel;
    twin.id = "a";
    mesh.id = "mesh";
    mesh.layer = SceneLayer::Terrain;
    mesh.primitive = Primitive::TriangleMesh;
    mesh.vertices = {{-20,-2,-1},{20,-2,-1},{20,2,-1}};
    mesh.indices = {0,1,2};
    point.id = "point";
    point.vertices = {{-4,0,2}};
    CHECK(model.insertBatch({wire,panel,twin,mesh,point}) && scene.sync(model,layers));
    auto pick = [&](double x,double y) { return scene.pick(*ray(x,y)); };
    CHECK(pick(0,.8)=="a" && pick(-4,0)=="point" && pick(18,0)=="wire" && pick(18,.5)=="mesh");
    auto previous = scene.index;
    CHECK(model.select("a") && scene.sync(model,layers) && scene.index==previous);
    twin.vertices[0].setX(12);
    CHECK(model.update(twin) && !scene.sync(model,layers,[](auto){ return false; }));
    CHECK(scene.index==previous && pick(0,.8)=="a");
    CHECK(scene.sync(model,layers) && scene.rebuilt==2 && pick(0,.8)=="z" && pick(12,.8)=="a");
    CHECK(layers.setVisible(panel.layer,false) && scene.sync(model,layers) && pick(18,0)=="mesh");
    CHECK(layers.setVisible(panel.layer,true) && scene.sync(model,layers) && pick(18,0)=="wire");
    wire.visible = false;
    CHECK(model.update(wire) && scene.sync(model,layers) && pick(18,0)=="mesh");
    CHECK(model.remove("mesh") && scene.sync(model,layers) && pick(18,0).isEmpty());
    model.clear();
    CHECK(scene.sync(model,layers) && !scene.index && pick(0,.8).isEmpty());
    return 0;
}

static int oblique()
{
    auto objects = Benchmark::generate(1000,true);
    std::mt19937 rng(20261227);
    std::uniform_real_distribution<double> coord(-2.5,2.5);
    for (auto& o : objects) {
        if (o.primitive==Primitive::Box || o.primitive==Primitive::Cylinder)
            o.rotation = QQuaternion::fromAxisAndAngle(1,2,3,float(coord(rng)*60));
    }
    SceneModel model;
    SceneLayers layers;
    ChunkScene accelerated, linear;
    accelerated.bvh = true;
    linear.bvh = false;
    accelerated.instancing = linear.instancing = true;
    CHECK(model.insertBatch(objects) && accelerated.sync(model,layers) && linear.sync(model,layers));
    CHECK(accelerated.index && !linear.index);
    int hits = 0;
    for (int i=0; i<1024; ++i) {
        const double x=coord(rng), y=coord(rng), dx=coord(rng), dy=coord(rng);
        auto a = ray(x,y,dx,dy);
        auto b = ray(x,y,dx,dy);
        const auto expected = linear.pick(*a);
        CHECK(accelerated.pick(*b)==expected);
        hits += !expected.isEmpty();
    }
    CHECK(hits>0 && hits<1024);
    std::printf("oblique matched=1024/1024 hits=%d\n",hits);
    return 0;
}

static int compare(int count, bool mixed, bool instancing)
{
    SceneModel model;
    SceneLayers layers;
    ChunkScene scene;
    scene.instancing = instancing;
    scene.bvh = true;
    CHECK(model.insertBatch(Benchmark::generate(count,mixed)));
    Benchmark::Metrics m;
    m.start();
    CHECK(scene.sync(model,layers));
    m.finish("sync");
    m.start();
    CHECK(scene.pick(*ray(0,0))=="0");
    m.finish("firstPick");
    QVector<double> baseline, indexed;
    const int n = count==1000000 ? 32 : 128;
    int hits = 0;
    size_t candidates = 0, blocks = 0;
    for (int i=0; i<n; ++i) {
        const auto o = model.objects().value(QString::number((i*7919)%count));
        const auto p = o.vertices.front();
        const double x = i%8==7 ? 10. : p.x();
        const double dx = i%2 ? .37 : 0., dy = i%3 ? 0. : -.79;
        auto a = ray(x,p.y(),dx,dy);
        auto b = ray(x,p.y(),dx,dy);
        scene.bvh = false;
        m.start();
        const auto reference = scene.pick(*a);
        baseline.append(m.elapsed());
        scene.bvh = true;
        PickStats stats;
        m.start();
        const auto actual = scene.pick(*b,&stats);
        indexed.append(m.elapsed());
        if (actual!=reference)
            std::fprintf(stderr,"ray=%d expected=%s actual=%s\n",i,qPrintable(reference),qPrintable(actual));
        CHECK(actual==reference);
        if (i%8==7) CHECK(actual.isEmpty() && !stats.blocks);
        hits += !actual.isEmpty();
        blocks += stats.blocks;
        candidates += stats.candidates;
    }
    CHECK(hits>n/2 && hits<n && candidates>0 && candidates<size_t(count)*n/10);
    auto edit = model.objects().value("0");
    const auto key = model.grid().locations.value(edit.id);
    const auto old = scene.blocks.value(key).batch->index;
    edit.visible = false;
    CHECK(model.update(edit) && scene.sync(model,layers) && scene.rebuilt==1);
    CHECK(scene.blocks.value(key).batch->index!=old && scene.pick(*ray(0,0)).isEmpty());
    m.memory();
    m.samples("linear",baseline);
    m.samples("bvh",indexed);
    auto p95 = [&](QString name){ return m.data.value(name).toObject().value("p95").toDouble(); };
    std::printf("count=%d mixed=%d instanced=%d matched=%d/%d hits=%d meanBlocks=%.2f meanCandidates=%.2f "
                "syncMs=%.3f firstPickMs=%.4f linearP95=%.4f bvhP95=%.4f peakMiB=%.1f\n",
                count,int(mixed),int(instancing),n,n,hits,double(blocks)/n,double(candidates)/n,
                m.data.value("syncMs").toDouble(),m.data.value("firstPickMs").toDouble(),
                p95("linearMs"),p95("bvhMs"),m.data.value("peakRssMiB").toDouble());
    return 0;
}

int main(int argc,char** argv)
{
    if (argc==2 && QByteArray(argv[1])=="--million") return compare(1000000,true,true);
    CHECK(argc==1);
    CHECK(!oblique());
    CHECK(!changes(false) && !changes(true));
    CHECK(!compare(10000,true,false));
    CHECK(!compare(100000,false,true));
    return compare(100000,true,true);
}
