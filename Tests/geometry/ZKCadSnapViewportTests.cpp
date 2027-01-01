#include "ProjectSnap_p.h"
#include "CurveDetail_p.h"
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)

int main()
{
    using namespace ZKApp;
    using namespace ZKCad;
    ProjectScene scene;
    scene.origin={4200000,31000000,1200};
    ProjectObject a;
    a.id="a";
    a.geometry=GeometryKind::Polyline;
    a.vertices={scene.world({-2,0,0}),scene.origin,scene.world({2,0,0})};
    scene.objects.insert(a.id,a);
    auto b=a;
    b.id="b";
    b.layer=ProjectLayer::Buildings;
    b.vertices={scene.world({1,-2,0}),scene.world({1,2,0})};
    scene.objects.insert(b.id,b);
    ProjectObject point;
    point.id="point";
    point.vertices={scene.world({1,0,0})};
    scene.objects.insert(point.id,point);
    auto hidden=point;
    hidden.id="hidden";
    hidden.visible=false;
    scene.objects.insert(hidden.id,hidden);
    CHECK(scene.valid());
    SnapIndex index;
    CHECK(ProjectSnap::build(scene,7,index));
    SnapQuery q;
    q.revision=7;
    for (bool ortho:{false,true}) for (unsigned width:{800u,1200u,1400u}) {
        auto camera=vsg::Camera::create();
        camera->viewportState=vsg::ViewportState::create(VkExtent2D{width,width*3/4});
        camera->viewMatrix=vsg::LookAt::create(vsg::dvec3(0,0,10),vsg::dvec3(0,0,0),vsg::dvec3(0,1,0));
        if (ortho) camera->projectionMatrix=vsg::Orthographic::create(-4.,4.,-3.,3.,1.,100.);
        else camera->projectionMatrix=vsg::Perspective::create(90.,4./3.,1.,100.);
        const double x=ortho ? 500 : 430;
        auto at=[&](double px,SnapQuery options) {
            return ProjectSnap::query(index,*camera,{800,600},{px,300},options).candidates;
        };
        auto hits=at(x,q);
        CHECK(hits.size()==4 && hits.first().kind==SnapKind::Point);
        CHECK(hits.last().kind==SnapKind::Intersection && hits.last().id=="a" && hits.last().otherId=="b");
        CHECK(hits.last().world.x==4200001 && hits.last().world.y==31000000 && hits.last().world.z==1200);
        ProjectPoint world;
        CHECK(ProjectWorkPlane::world(scene,hits.last().local,world)==Status::Ok && world==point.vertices.front());
        CHECK(at(x+9.9,q).size()==4 && at(x+10.1,q).isEmpty());
        auto pixel=q;
        pixel.radius=1;
        pixel.kinds=unsigned(SnapKind::Point);
        for (double direction:{-1.,1.}) {
            const double center=hits.first().x;
            CHECK(at(center+direction*.999,pixel).size()==1);
            CHECK(at(center+direction,pixel).size()==1);
            CHECK(at(center+direction*1.001,pixel).isEmpty());
        }
        CHECK(at(400,q).size()==1 && at(400,q).first().segment==1);
        auto other=q;
        other.hiddenLayers.insert(int(b.layer));
        CHECK(at(x,other).size()==2 && at(x,q).size()==4);
        other.excludedIds.insert("a");
        CHECK(at(x,other).size()==1);
        CHECK(at(-1,q).isEmpty());
        std::printf("ortho=%d width=%u candidates=%lld\n",int(ortho),width,static_cast<long long>(hits.size()));
    }
    scene.hidden.insert(b.layer);
    CHECK(ProjectSnap::build(scene,8,index));
    q.width=800; q.height=600;
    q.clip={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    CHECK(index.query(q).status==SnapStatus::Stale);
    CHECK(scene.objects.value("a")==a && scene.objects.value("b")==b);
    q.width=800; q.height=600; q.x=500; q.y=300; q.revision=8;
    q.clip[0]=.25;
    CHECK(index.query(q).candidates.size()==2); // globally hidden second line
    scene.objects.clear();
    a.vertices={scene.origin,scene.world({1,0,0}),scene.world({0,1,0}),scene.origin};
    scene.objects.insert(a.id,a);
    CHECK(scene.valid() && ProjectSnap::build(scene,9,index));
    q.revision=9; q.x=400;
    const auto corner=index.query(q);
    CHECK(corner.candidates.size()==1 && corner.candidates.first().kind==SnapKind::Endpoint);
    // A one-millimetre offset at a large map origin must survive indexing.
    scene.objects.clear();
    point.vertices={scene.world({.001,.002,0})};
    scene.objects.insert(point.id,point);
    CHECK(ProjectSnap::build(scene,10,index));
    q.revision=10;
    CHECK(WorkPlane::create({0,0,0},{0,1,0},{-1,0,0},q.plane)==Status::Ok);
    const auto exact=index.query(q);
    CHECK(exact.candidates.size()==1);
    const auto& c=exact.candidates.front();
    CHECK(std::abs(c.uvw.x-.002)<1e-8 && std::abs(c.uvw.y+.001)<1e-8);
    CHECK(c.world.x==point.vertices.front().x && c.world.y==point.vertices.front().y);
    using CadInput::Mode;
    const auto o=scene.origin;
    const auto east=scene.world({1,0,0}), north=scene.world({0,1,0}), south=scene.world({0,-1,0});
    auto arc=CadInput::Primitive::solve(Mode::ArcThrough,{{east},{south},{north}});
    CHECK(arc && std::abs(arc->sweep+.75*CadInput::turn)<1e-10);
    auto cross=CadInput::Primitive::solve(Mode::ArcCenter,{{o},{south},{north}});
    CHECK(cross && cross->contains(0) && !cross->contains(CadInput::turn/2));
    CHECK(!CadInput::Primitive::solve(Mode::ArcCenter,{{o},{east},{scene.world({2,0,0})}}));
    ProjectObject curve;
    curve.geometry=GeometryKind::Polyline;
    cross->write(curve);
    scene.objects.clear();
    scene.objects.insert(curve.id,curve);
    CHECK(ProjectSnap::build(scene,11,index));
    q.revision=11;
    q.clip[5]=.25;
    auto count=[&](SnapKind kind,int x,int y) {
        q.x=x; q.y=y; q.kinds=unsigned(kind);
        return index.query(q).candidates.size();
    };
    CHECK(count(SnapKind::Center,400,300)==1);
    CHECK(count(SnapKind::Endpoint,400,225)==1 && count(SnapKind::Endpoint,400,375)==1);
    CHECK(count(SnapKind::Midpoint,500,300)==1 && count(SnapKind::Quadrant,500,300)==1);
    CHECK(count(SnapKind::Quadrant,300,300)==0 && count(SnapKind::Endpoint,500,300)==0);
    auto circle=CadInput::Primitive::solve(Mode::Circle,{{o},{east}});
    CHECK(circle);
    circle->write(curve);
    scene.objects[curve.id]=curve;
    CHECK(ProjectSnap::build(scene,12,index));
    q.revision=12;
    CHECK(count(SnapKind::Quadrant,300,300)==1 && count(SnapKind::Endpoint,300,300)==0);
    CHECK(count(SnapKind::Center,400,300)==1);
    q.hiddenLayers.insert(int(curve.layer));
    CHECK(count(SnapKind::Center,400,300)==0);
    const vsg::dmat4 identity;
    const int low=ZKRender::curveResolution(identity,800,600,{0,0,0},.01);
    const int high=ZKRender::curveResolution(identity,800,600,{0,0,0},1);
    CHECK(low==32 && high>low && high<=4096);
    CHECK(circle->outline(high).size()==high+1);
    CHECK(ZKRender::curveResolution(identity,800,600,{0,0,0},1,high)==high);
    return 0;
}
