#include "RectangleSelection_p.h"
#include "BenchmarkScene.h"
#include "../selection/SelectionFixture.h"
#include "SceneBatch_p.h"
#include "ViewportRay_p.h"
#include "CameraController_p.h"
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#expr); return 1; } } while (false)

using namespace ZKRender;

static auto home(int width, int height)
{
    return vsg::Camera::create(vsg::Perspective::create(45.0,double(width)/height,0.1,1000.0),
        vsg::LookAt::create(vsg::dvec3(0,-10,6),vsg::dvec3(0,0,0),vsg::dvec3(0,0,1)),
        vsg::ViewportState::create(VkExtent2D{uint32_t(width),uint32_t(height)}));
}

int main()
{
    // Fixed orthographic scene, checked independently of the CPU rectangle oracle.
    for (bool indexed : {false,true}) {
        SceneModel fixture;
        CHECK(fixture.insertBatch(SelectionFixture::objects()));
        SceneLayers layers;
        ChunkScene scene;
        scene.bvh=indexed;
        CHECK(scene.sync(fixture,layers));
        vsg::dmat4 ortho;
        ortho(0,0)=1./400.; ortho(3,0)=-1.;
        ortho(1,1)=-1./300.; ortho(3,1)=1.;
        ortho(2,2)=-.01;
        SelectionFilter filter;
        auto select=[&](QRectF area,bool crossing,bool point=false) {
            return scene.selectVolume(fixture,layers,filter,ortho,area,{800,600},crossing,point,false).join(',');
        };
        const QRectF area(90,90,220,80);
        CHECK(select(area,false)=="A,B,E" && select(area,true)=="A,B,C,D,E");
        CHECK(select({290,95,10,70},true)=="C");
        filter.objectType="pv.module";
        CHECK(select(area,true)=="A,B,C" && select({230,120,0,0},false,true)=="B");
        filter={};
        auto pick=[&](double x,double y) {
            auto line=vsg::LineSegmentIntersector::create(vsg::dvec3(x,600-y,0),vsg::dvec3(x,600-y,-100));
            return scene.pick(*line);
        };
        CHECK(pick(230,120)=="E" && pick(130,150)=="A" && pick(210,120)=="B");
        CHECK(pick(310,110)=="C" && pick(130,180)=="D" && pick(700,500).isEmpty());
        CHECK(layers.setVisible(SceneLayer::Buildings,false) && scene.sync(fixture,layers));
        CHECK(pick(230,120)=="B");
        CHECK(select(area,false)=="A,B" && select(area,true)=="A,B,C,D");
    }
    const QSize size(360,260);
    const QPointF center(180,130);
    const auto camera = home(630,455);
    CHECK(!viewportRay(*camera,center,{}));
    CHECK(!viewportRay(*camera,{-0.1,10},size));
    CHECK(!viewportRay(*camera,{360,130},size));
    for (int count : {1000,10000,50000,100000}) {
        for (bool mixed : {false,true}) {
            SceneModel model;
            CHECK(model.insertBatch(Benchmark::generate(count,mixed)));
            auto batch = buildBatch(model,SceneLayers{});
            ChunkScene chunks;
            CHECK(chunks.sync(model,SceneLayers{}));
            for (double scale : {1.,1.25,1.5,1.75,2.}) {
                auto view = home(qRound(360*scale),qRound(260*scale));
                auto ray = viewportRay(*view,center,size);
                CHECK(ray && batch.pick(*ray)=="0" && chunks.pick(*ray)=="0");
            }
            const auto odd = home(632,457);
            CHECK(batch.pick(*viewportRay(*odd,{180.5,130.5},{361,261}))=="0");
            auto rounded = vsg::LineSegmentIntersector::create(*camera,315,228);
            const auto old = batch.pick(*rounded);
            std::printf("objects=%d mixed=%d exact=0 rounded=%s\n",count,int(mixed),
                        old.isEmpty() ? "miss" : qPrintable(old));
            if (!mixed && count==10000) CHECK(old.isEmpty());
            if (!mixed && count==50000) CHECK(!old.isEmpty() && old!="0");
        }
    }
    // Off-centre projection catches a hard-coded centre or an inverted Y axis.
    SceneObject target;
    target.id = "offset";
    target.vertices = {{1,0,1}};
    target.radius = .002f;
    SceneModel model;
    CHECK(model.insertBatch({target}));
    auto batch = buildBatch(model,SceneLayers{});
    const auto ndc = camera->projectionMatrix->transform() *
        (camera->viewMatrix->transform()*vsg::dvec3(1,0,1));
    const QPointF screen((ndc.x+1)*180,(ndc.y+1)*130);
    CHECK(batch.pick(*viewportRay(*camera,screen,size))=="offset");
    CHECK(batch.pick(*viewportRay(*camera,center,size)).isEmpty());
    ChunkScene chunks;
    CHECK(chunks.sync(model,SceneLayers{}));
    auto look=camera->viewMatrix.cast<vsg::LookAt>();
    auto projection=ViewProjection::create(look,360./260);
    camera->projectionMatrix=projection;
    auto ball=CameraController::create(camera,1,false);
    for (bool mode:{false,true}) {
        ball->reset();
        CHECK(ball->setParallel(mode));
        const auto projected=projection->transform()*(look->transform()*vsg::dvec3(1,0,1));
        const QPointF pos((projected.x+1)*180,(projected.y+1)*130);
        const auto matrix=projection->transform()*look->transform();
        auto project=[&](const QVector3D& p) {
            const auto v=matrix*vsg::dvec4(p.x(),p.y(),p.z(),1.);
            return ClipVertex{v.x,v.y,v.z,v.w};
        };
        auto visible=[](SceneLayer){return true;};
        const QRectF box(pos-QPointF(4,4),QSizeF(8,8));
        CHECK(chunks.selectVolume(model,SceneLayers{}, {},matrix,box,size,false,false,false)==QStringList{"offset"});
        CHECK(chunks.selectVolume(model,SceneLayers{}, {},matrix,QRectF(pos,QSizeF(0,0)),size,false,true,
                                  projection->transform()(2,2)>0.)==QStringList{"offset"});
        CHECK(rectangleHits(model,{},box,size,false,visible,project)==QStringList{"offset"});
        CHECK(filteredHit(model,{},pos,size,visible,project,projection->transform()(2,2)>0.)=="offset");
        vsg::dvec3 a,b;
        auto ray=viewportRay(*camera,pos,size,&a,&b);
        double ratio=2.;
        CHECK(ray && chunks.pick(*ray,nullptr,&ratio)=="offset");
        const auto point=a+(b-a)*ratio;
        CHECK(vsg::length(point-vsg::dvec3(1,0,1))<.0021);
        CHECK(ball->zoomAt(point,.35));
        CHECK(chunks.pick(*viewportRay(*camera,pos,size))=="offset");
    }
    return 0;
}
