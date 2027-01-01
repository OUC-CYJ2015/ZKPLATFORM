#include "ViewportWorkPlane_p.h"
#include <cstdio>
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)

int main()
{
    ZKApp::ProjectScene scene;
    scene.origin={4200000,31000000,1200};
    ZKCad::WorkPlane plane;
    using ZKCad::Status;
    for (bool parallel:{false,true}) {
        for (unsigned width:{800u,1200u,1400u}) {
            auto camera=vsg::Camera::create();
            camera->viewportState=vsg::ViewportState::create(VkExtent2D{width,width*3/4});
            camera->viewMatrix=vsg::LookAt::create(vsg::dvec3(0,0,10),vsg::dvec3(0,0,0),vsg::dvec3(0,1,0));
            if (parallel) camera->projectionMatrix=vsg::Orthographic::create(-4.,4.,-3.,3.,1.,100.);
            else camera->projectionMatrix=vsg::Perspective::create(90.,4./3.,1.,100.);
            auto pick=[&](QPointF p,ZKApp::ProjectPoint& out) {
                return ProjectWorkPlane::pick(scene,plane,*camera,p,{800,600},out);
            };
            ZKApp::ProjectPoint point;
            CHECK(pick({400,300},point)==Status::Ok && point==scene.origin);
            CHECK(pick({600,150},point)==Status::Ok);
            const auto d=scene.local(point);
            std::printf("ortho=%d width=%u x=%.9g y=%.9g z=%.9g\n",int(parallel),width,d.x,d.y,d.z);
            CHECK(std::abs(d.x-(parallel ? 2. : 20./3.))<1e-8);
            CHECK(std::abs(d.y-(parallel ? 1.5 : 5.))<1e-8 && std::abs(d.z)<1e-8);
            const auto previous=point;
            ZKCad::WorkPlane behind;
            CHECK(ZKCad::WorkPlane::create({0,0,11},{1,0,0},{0,1,0},behind)==Status::Ok);
            CHECK(ProjectWorkPlane::pick(scene,behind,*camera,{400,300},{800,600},point)==Status::Behind);
            CHECK(point==previous);
            ZKCad::WorkPlane beyond;
            CHECK(ZKCad::WorkPlane::create({0,0,-120},{1,0,0},{0,1,0},beyond)==Status::Ok);
            CHECK(ProjectWorkPlane::pick(scene,beyond,*camera,{400,300},{800,600},point)==Status::OutOfRange);
            CHECK(point==previous);
            CHECK(ProjectWorkPlane::pick(scene,plane,*camera,{0,0},{},point)==Status::OutOfRange);
            CHECK(pick({800,0},point)==Status::OutOfRange && point==previous);
        }
    }
    return 0;
}
