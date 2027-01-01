#include "Selection_p.h"
#include "RectangleSelection_p.h"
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

static vsg::dmat4 testProjection()
{
    vsg::dmat4 matrix;
    matrix(0,0)=matrix(1,1)=.36;
    matrix(2,2)=-.1;
    matrix(3,2)=.5;
    return matrix;
}

static int volumeScale(int count)
{
    SceneModel model;
    SceneLayers layers;
    ChunkScene scene;
    scene.instancing=scene.bvh=true;
    CHECK(model.insertBatch(Benchmark::generate(count,true)) && scene.sync(model,layers));
    const auto matrix=testProjection();
    const QSize size(1000,1000);
    Benchmark::Metrics timer;
    QVector<double> previews,releases;
    for (int i=0;i<100;++i) {
        const QRectF box(70+(i*137)%820,70+(i*317)%820,20,20);
        const bool crossing=i%2;
        qsizetype hits=0;
        timer.start();
        scene.selectVolume(model,layers,{},matrix,box,size,crossing,false,false,&hits);
        previews.append(timer.elapsed());
        timer.start();
        const auto ids=scene.selectVolume(model,layers,{},matrix,box,size,crossing,false,false);
        CHECK(model.setSelection(ids));
        releases.append(timer.elapsed());
        const auto previous=scene.index;
        CHECK(scene.sync(model,layers) && scene.index==previous && scene.rebuilt==0);
        CHECK(hits==ids.size() && hits>0);
        if (i<2) {
            scene.bvh=false;
            CHECK(scene.selectVolume(model,layers,{},matrix,box,size,crossing,false,false)==ids);
            scene.bvh=true;
        }
    }
    timer.samples("preview",previews);
    timer.samples("release",releases);
    timer.start();
    qsizetype total=0;
    scene.selectVolume(model,layers,{},matrix,QRectF(0,0,1000,1000),size,true,false,false,&total);
    const double fullPreview=timer.elapsed();
    CHECK(total==count);
    timer.start();
    const auto full=scene.selectVolume(model,layers,{},matrix,QRectF(0,0,1000,1000),size,true,false,false);
    const double fullMs=timer.elapsed();
    CHECK(full==model.objects().keys());
    timer.start();
    CHECK(model.setSelection(full));
    const double selectionMs=timer.elapsed();
    timer.start();
    CHECK(scene.sync(model,layers) && scene.highlight && !scene.rebuilt &&
          scene.highlightCount==count && scene.selectedBounds.valid());
    const auto highlightMs=timer.elapsed();
    CHECK(scene.selectionResolveMs>=0 && scene.tintBuildMs>=0 && scene.tintBoundsMs>=0);
    std::printf("profile count=%d resolveMs=%.3f tintBuildMs=%.3f tintBoundsMs=%.3f\n",
                count,scene.selectionResolveMs,scene.tintBuildMs,scene.tintBoundsMs);
    std::printf("highlight count=%d selectionMs=%.3f cpuSyncMs=%.3f\n",count,selectionMs,highlightMs);
    std::printf("volume count=%d samples=100 previewP95=%.4f releaseP95=%.4f fullPreviewMs=%.3f fullQueryMs=%.3f hits=%lld\n",
        count,timer.data["previewMs"].toObject()["p95"].toDouble(),
        timer.data["releaseMs"].toObject()["p95"].toDouble(),fullPreview,fullMs,static_cast<long long>(full.size()));
    std::printf("blocks mode=%d full=%lld cached=%lld rebuilt=%lld newBytes=%llu\n",
                int(scene.blockTint),static_cast<long long>(scene.fullTintBlocks),
                static_cast<long long>(scene.cachedTintBlocks),static_cast<long long>(scene.rebuiltTintBlocks),
                static_cast<unsigned long long>(scene.tintBytes));
    if (scene.blockTint) CHECK(scene.fullTintBlocks>0 && !scene.rebuiltTintBlocks && !scene.tintBytes);
    const auto bounds=scene.selectedBounds;
    CHECK(bounds.valid());
    for (int i=0;i<2;++i) {
        timer.start();
        CHECK(selectHit(model,"0",Qt::ControlModifier) && scene.sync(model,layers));
        const auto elapsed=timer.elapsed();
        CHECK(scene.highlightCount==count-1+i && scene.rebuilt==0);
        if (scene.blockTint) CHECK(scene.rebuiltTintBlocks<=1 && scene.cachedTintBlocks>0);
        CHECK(bounds.min==scene.selectedBounds.min && bounds.max==scene.selectedBounds.max);
        std::printf("toggle count=%d add=%d ms=%.3f cached=%lld rebuilt=%lld bytes=%llu\n",count,i,elapsed,
                    static_cast<long long>(scene.cachedTintBlocks),static_cast<long long>(scene.rebuiltTintBlocks),
                    static_cast<unsigned long long>(scene.tintBytes));
    }
    CHECK(model.select("0") && scene.sync(model,layers) && scene.highlightCount==1);
    CHECK(model.select({}) && scene.sync(model,layers) && !scene.highlight);
    std::fflush(stdout);
    return 0;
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
    auto same=[&] {
        const QRectF area(460,430,130,250);
        const QSize size(1000,1000);
        auto query=[&] { return scene.selectVolume(model,layers,{},testProjection(),area,size,true,false,false); };
        const auto ids=query();
        scene.bvh=false;
        const auto expected=query();
        scene.bvh=true;
        return ids==expected;
    };
    CHECK(same());
    CHECK(model.setSelection({"z","a","mesh"}) && scene.sync(model,layers));
    auto tint=scene.highlight;
    CHECK(tint && scene.selectedBounds.valid() && scene.selected=="z");
    CHECK(model.setSelection({"mesh","a","z"}) && scene.sync(model,layers));
    CHECK(scene.highlight==tint && scene.selected=="mesh");
    CHECK(layers.setVisible(SceneLayer::Terrain,false) && scene.sync(model,layers));
    CHECK(scene.highlightCount==2 && scene.selected=="a" && scene.highlight!=tint);
    CHECK(layers.setVisible(SceneLayer::Terrain,true) && scene.sync(model,layers));
    CHECK(scene.highlightCount==3 && scene.selected=="mesh");
    // The same selection must frame the same geometry on both paths.
    ChunkScene reference;
    reference.blockTint=false;
    reference.instancing=instancing;
    CHECK(reference.sync(model,layers));
    CHECK(reference.selectedBounds.min==scene.selectedBounds.min &&
          reference.selectedBounds.max==scene.selectedBounds.max);
    CHECK(model.setSelection(model.objects().keys()));
    for (int i=0;i<20;++i) {
        const QString id=i%4==0 || i%4==2 ? "a" : "mesh";
        CHECK(selectHit(model,id,Qt::ControlModifier));
        CHECK(scene.sync(model,layers) && reference.sync(model,layers));
        CHECK(scene.highlightCount==reference.highlightCount && scene.selected==reference.selected);
        CHECK(scene.selectedBounds.min==reference.selectedBounds.min &&
              scene.selectedBounds.max==reference.selectedBounds.max);
        if (i%4==3) CHECK(model.selectedIds().last()=="mesh" && scene.highlightCount==5);
    }
    auto previous = scene.index;
    CHECK(model.select("a") && scene.sync(model,layers) && scene.index==previous);
    twin.vertices[0].setX(12);
    CHECK(model.update(twin) && !scene.sync(model,layers,[](auto){ return false; }));
    CHECK(scene.index==previous && pick(0,.8)=="a");
    CHECK(scene.sync(model,layers) && scene.rebuilt==2 && pick(0,.8)=="z" && pick(12,.8)=="a");
    CHECK(same());
    CHECK(layers.setVisible(panel.layer,false) && scene.sync(model,layers) && pick(18,0)=="mesh");
    CHECK(same());
    CHECK(layers.setVisible(panel.layer,true) && scene.sync(model,layers) && pick(18,0)=="wire");
    wire.visible = false;
    CHECK(model.update(wire) && scene.sync(model,layers) && pick(18,0)=="mesh");
    CHECK(model.remove("mesh") && scene.sync(model,layers) && pick(18,0).isEmpty());
    CHECK(same());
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
    for (int i=0;i<100;++i) {
        auto matrix=testProjection();
        matrix(0,3)=(i/2)%2 ? .12 : 0.;
        matrix(1,0)=.08;
        const bool point=i%3==0;
        const QRectF area(500+coord(rng)*170,500+coord(rng)*170,point ? 0 : 88,point ? 0 : 96);
        SelectionFilter filter;
        if (i%4==0) filter.layers.insert(SceneLayer::Equipment);
        if (i%5==0) filter.types.insert(Primitive::Box);
        auto query=[&](const ChunkScene& chunks) {
            return chunks.selectVolume(model,layers,filter,matrix,area,{1000,1000},i%2,point,i%7==0);
        };
        CHECK(query(accelerated)==query(linear));
    }
    std::puts("volume oracle matched=100/100");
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
    if (argc==2 && QByteArray(argv[1])=="--volume") {
        for (int count:{10000,100000,1000000}) CHECK(!volumeScale(count));
        return 0;
    }
    if (argc==2 && QByteArray(argv[1])=="--million") return compare(1000000,true,true);
    CHECK(argc==1);
    {
        SceneModel model;
        SceneLayers layers;
        SceneObject o;
        o.id="arc";
        o.primitive=Primitive::Polyline;
        o.vertices={{1,0,0},{0,1,0}};
        o.attributes.insert("_zkCurve",QVariantList{0.,0.,0.,1.,0.,1.5707963267948966});
        CHECK(model.insertBatch({o}) && model.select(o.id));
        const auto revision=model.revision();
        ChunkScene a,b;
        ChunkScene::CurveLevels detail;
        const auto key=model.grid().locations.value(o.id);
        detail[key][o.id]=32;
        CHECK(a.sync(model,layers,{},detail));
        CHECK(a.blocks.first().batch->curveGeometry.value(o.id).vertices.size()==9);
        CHECK(a.sync(model,layers,{},detail) && !a.rebuilt);
        detail[key][o.id]=256;
        CHECK(b.sync(model,layers,{},detail));
        CHECK(b.blocks.first().batch->curveGeometry.value(o.id).vertices.size()==65);
        CHECK(a.sync(model,layers,{},detail) && a.rebuilt==1 && a.highlightCount==1);
        CHECK(model.revision()==revision && model.objects().first().vertices.size()==2);
    }
    CHECK(!oblique());
    CHECK(!changes(false) && !changes(true));
    CHECK(!compare(10000,true,false));
    CHECK(!compare(100000,false,true));
    return compare(100000,true,true);
}
