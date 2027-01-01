#include "SceneBatch_p.h"
#include "BenchmarkScene.h"
#include <QElapsedTimer>
#include <cstdio>

using namespace ZKRender;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

static auto camera(double z)
{
    return vsg::Camera::create(vsg::Perspective::create(45.,1.,.01,1000.),
        vsg::LookAt::create(vsg::dvec3(0,0,z),vsg::dvec3(0,0,0),vsg::dvec3(0,1,0)),
        vsg::ViewportState::create(VkExtent2D{512,512}));
}

static void report(const char* name,const SceneDisplay::Stats& s)
{
    std::printf("%s blocks=%llu culled=%llu lod=%llu draws=%llu vertices=%llu full=%llu\n",
                name,(unsigned long long)s.blocks,(unsigned long long)s.culled,
                (unsigned long long)s.reduced,(unsigned long long)s.draws,
                (unsigned long long)s.vertices,(unsigned long long)s.fullVertices);
}

int main()
{
    const vsg::dmat4 identity;
    CHECK(!SceneDisplay::outside({{-10,-10,-10},{10,10,10}},identity));
    CHECK(!SceneDisplay::outside({{1,1,1},{2,2,2}},identity));
    CHECK(!SceneDisplay::outside({{-5,0,0},{5,0,0}},identity));
    for (int axis=0;axis<3;++axis) for (double v : {-2.,2.}) {
        vsg::dvec3 pt(0,0,.5);
        pt[axis] = v;
        CHECK(SceneDisplay::outside({pt,pt},identity));
    }
    auto cam = camera(10.);
    const auto clip = cam->projectionMatrix->transform()*cam->viewMatrix->transform();
    CHECK(SceneDisplay::outside({{-1,-1,11},{1,1,12}},clip));
    CHECK(SceneDisplay::outside({{-1,-1,-1200},{1,1,-1000}},clip));
    CHECK(!SceneDisplay::outside({{-1,-1,8},{1,1,12}},clip));

    SceneModel model;
    SceneLayers layers;
    ChunkScene scene;
    scene.instancing = true;
    SceneObject line;
    line.id="cross";
    line.primitive=Primitive::Polyline;
    line.vertices={{-100,0,0},{100,0,0}};
    CHECK(model.insertBatch({line}) && scene.sync(model,layers));
    auto crossing = scene.display(cam,true,true);
    crossing->update();
    CHECK(crossing->visible.size()==1);
    CHECK(layers.setVisible(line.layer,false) && scene.sync(model,layers));
    auto empty = scene.display(cam,true,true);
    empty->update();
    CHECK(empty->visible.empty());
    CHECK(layers.setVisible(line.layer,true));

    SceneObject cylinder;
    cylinder.id = "tank";
    cylinder.primitive = Primitive::Cylinder;
    cylinder.vertices = {{0,0,0}};
    cylinder.radius = .05f;
    cylinder.size.setZ(.2f);
    CHECK(model.replaceAll({cylinder},{}) && scene.sync(model,layers));
    auto ortho=camera(10.);
    auto parallel=vsg::Orthographic::create(-8.,8.,-8.,8.,.01,1000.);
    ortho->projectionMatrix=parallel;
    auto fixed=scene.display(ortho,true,true);
    for (double depth:{1.,200.}) {
        ortho->viewMatrix.cast<vsg::LookAt>()->eye.z=depth;
        fixed->update();
        CHECK(fixed->stats.reduced==1);
    }
    parallel->top=parallel->right=2.;
    parallel->bottom=parallel->left=-2.;
    fixed->update();
    CHECK(fixed->stats.reduced==0);
    auto view = scene.display(cam,true,true);
    auto eye = cam->viewMatrix.cast<vsg::LookAt>();
    auto change = [&](double z) { eye->eye.z=z; view->update(); return view->stats.reduced; };
    CHECK(change(15.)==1 && change(9.5)==1 && change(7.)==0 && change(9.5)==0 && change(15.)==1);
    CHECK(view->stats.vertices==96 && view->stats.fullVertices==288);
    // A ray just inside the 24-sided surface, outside the inscribed octagon.
    auto ray = vsg::LineSegmentIntersector::create(vsg::dvec3(.044,.018,1),vsg::dvec3(.044,.018,-1));
    CHECK(scene.pick(*ray)==cylinder.id);
    CHECK(model.select(cylinder.id) && scene.sync(model,layers) && scene.rebuilt==0);
    auto selected = scene.display(cam,true,true);
    selected->update();
    CHECK(selected->stats.reduced==0 && selected->visible.size()==1 && selected->visible.front()==scene.highlight &&
          selected->stats.vertices==288 && selected->stats.draws==1);
    CHECK(view->stats.reduced==1);

    CHECK(model.replaceAll(Benchmark::generate(100000,true),{}) && scene.sync(model,layers));
    auto other = camera(12.);
    auto overview = scene.display(other,true,true);
    overview->update();
    report("overview",overview->stats);
    CHECK(overview->stats.reduced && overview->stats.culled==0);
    CHECK(overview->stats.fullVertices==scene.stats().vertices);
    CHECK(overview->stats.vertices<overview->stats.fullVertices);
    eye->eye.z=1.;
    auto detail = scene.display(cam,true,true);
    auto reference = scene.display(cam,false,false);
    auto onlyCull = scene.display(cam,true,false);
    auto onlyLod = scene.display(cam,false,true);
    for (auto display : {detail,reference,onlyCull,onlyLod}) display->update();
    report("detail",detail->stats);
    CHECK(reference->stats.draws==scene.stats().draws && reference->stats.vertices==scene.stats().vertices);
    CHECK(detail->stats.culled*10>=detail->stats.blocks*7 && detail->stats.draws>0);
    CHECK(detail->stats.vertices<=onlyCull->stats.vertices && !onlyCull->stats.reduced);
    CHECK(!onlyLod->stats.culled && !overview->stats.culled);
    auto center = vsg::LineSegmentIntersector::create(vsg::dvec3(0,0,1),vsg::dvec3(0,0,-1));
    CHECK(scene.pick(*center)=="0");
    QElapsedTimer timer;
    timer.start();
    for (int i=0;i<200;++i) {
        eye->eye.z=1.+i*.05;
        detail->update();
    }
    std::printf("movingCameraMeanMs=%.4f\n",timer.nsecsElapsed()/2.e8);
    CHECK(detail->stats.culled==0 && !overview->stats.culled);
    // Match the 360 x 260 logical benchmark at 175% DPR. Compare
    // all four modes on the same installed geometry and camera path.
    auto oblique = vsg::LookAt::create(vsg::dvec3(0,-10,6),vsg::dvec3(0,0,0),vsg::dvec3(0,0,1));
    auto window = vsg::Camera::create(vsg::Perspective::create(45.,630./455.,.1,1000.),
        oblique,vsg::ViewportState::create(VkExtent2D{630,455}));
    const auto home = oblique->eye;
    for (bool cull : {false,true}) for (bool lod : {false,true}) {
        auto display = scene.display(window,cull,lod);
        display->update();
        const auto initial = display->stats;
        CHECK((initial.reduced>0)==lod);
        oblique->eye = home*std::exp(-2.);
        display->update();
        CHECK((display->stats.culled>0)==cull);
        if (cull) CHECK(display->stats.draws<initial.draws);
        if (!lod) CHECK(!display->stats.reduced);
        std::printf("cull=%d lod=%d ",int(cull),int(lod));
        report("zoom",display->stats);
        oblique->eye = home;
        display->update();
        CHECK(display->stats.vertices==initial.vertices && display->stats.draws==initial.draws);
    }
    model.clear();
    CHECK(scene.sync(model,layers) && scene.display(cam,true,true)->blocks.empty());
    return 0;
}
