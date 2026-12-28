#include "CameraController_p.h"
#include <limits>
#include <vsg/ui/ApplicationEvent.h>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

using namespace ZKRender;

static auto camera(double aspect)
{
    return vsg::Camera::create(vsg::Perspective::create(45.,aspect,.1,1000.),
        vsg::LookAt::create(vsg::dvec3(0,-10,6),vsg::dvec3(0,0,0),vsg::dvec3(0,0,1)),
        vsg::ViewportState::create(VkExtent2D{uint32_t(400*aspect),400}));
}

static void drag(vsg::Trackball& ball, int y)
{
    const auto time = vsg::clock::now();
    auto press = vsg::ButtonPressEvent::create(nullptr,time,50,100,vsg::BUTTON_MASK_3,3);
    auto move = vsg::MoveEvent::create(nullptr,time,50,y,vsg::BUTTON_MASK_3);
    auto release = vsg::ButtonReleaseEvent::create(nullptr,time,50,y,vsg::BUTTON_MASK_3,3);
    press->accept(ball);
    move->accept(ball);
    release->accept(ball);
}

int main()
{
    for (double aspect : {.5,1.,2.}) {
        auto cam=camera(aspect);
        auto look=cam->viewMatrix.cast<vsg::LookAt>();
        auto projection=ViewProjection::create(look,aspect);
        cam->projectionMatrix=projection;
        auto ball=CameraController::create(cam,1,false);
        auto ndc=[&](vsg::dvec3 p){ return projection->transform()*(look->transform()*p); };
        const auto before=look->eye;
        const auto up=look->up;
        const auto center=look->center;
        const double ref=ball->zoomReference();
        const auto time=vsg::clock::now();
        auto left=vsg::ButtonPressEvent::create(nullptr,time,50,100,vsg::BUTTON_MASK_1,1);
        left->accept(*ball);
        CHECK(left->handled);
        vsg::MoveEvent::create(nullptr,time,120,140,vsg::BUTTON_MASK_1)->accept(*ball);
        vsg::ButtonReleaseEvent::create(nullptr,time,120,140,vsg::BUTTON_MASK_OFF,1)->accept(*ball);
        CHECK(look->eye==before && look->center==center && look->up==up);
        ball->dragView(.1,0,false);
        CHECK(look->center!=center && vsg::length(look->eye-before)>0.);
        ball->dragView(.05,.1,true);
        CHECK(!ball->restoreView(center,center,up,ref,.1,1000.,false));
        CHECK(!ball->restoreView(before,center,up,ref,.1,-1.,false));
        CHECK(ball->restoreView(before,center,up,ref,.1,1000.,true));
        CHECK(look->eye==before && look->center==center && look->up==up && ball->parallel());
        CHECK(ball->setParallel(false));
        const auto flat=ball->targetPlane(.42,-.3);
        CHECK(std::abs(ndc(flat).x-.42)<1.e-9);
        CHECK(ball->setParallel(true));
        CHECK(std::abs(ndc(flat).x-.42)<1.e-9 && std::abs(ndc(flat).y+.3)<1.e-9);
        for (bool mode:{true,false}) {
            ball->reset();
            CHECK(ball->setParallel(mode));
            const auto anchor=flat+(look->eye-flat)*.15;
            const auto start=ndc(anchor);
            CHECK(ball->zoomAt(anchor,.18));
            CHECK(std::abs(ndc(anchor).x-start.x)<1.e-9 && std::abs(ndc(anchor).y-start.y)<1.e-9);
            CHECK(ball->zoomAt(anchor,-.18));
            const auto eyeSpace=look->transform()*anchor;
            ball->setPivot(anchor);
            for (int i=0;i<20;++i) ball->rotate(.03,{0,1,0});
            CHECK(vsg::length(look->transform()*anchor-eyeSpace)<1.e-8);
            CHECK(std::abs(ndc(anchor).x-start.x)<1.e-8 && std::abs(ndc(anchor).y-start.y)<1.e-8);
            CHECK(!ball->frameRegion(anchor,0.) && !ball->frameRegion(anchor,1.2));
            const auto center=ball->targetPlane(-.45,.2);
            const auto corner=ball->targetPlane(-.7,.45);
            CHECK(ball->frameRegion(center,.25));
            CHECK(std::abs(ndc(center).x)<1.e-9 && std::abs(ndc(center).y)<1.e-9);
            CHECK(std::abs(ndc(corner).x+1)<1.e-9 && std::abs(ndc(corner).y-1)<1.e-9);
            CHECK(ball->recoveries()==0);
        }
        ball->reset();
        CHECK(ball->setParallel(true));
        projection->changeExtent({400,400},{800,400});
        CHECK(std::abs(ndc(flat).x-.21)<1.e-9);
        auto other=camera(1.);
        other->projectionMatrix=ViewProjection::create(other->viewMatrix.cast<vsg::LookAt>(),1.);
        auto receiver=CameraController::create(other,2,false);
        CHECK(receiver->copyView(*ball) && receiver->parallel());
        CHECK(ball->setParallel(false) && receiver->parallel());
    }
    auto source=camera(1.), target=camera(2.);
    auto a=CameraController::create(source,1,false), b=CameraController::create(target,2,false);
    CHECK(!a->orient({0,0,0},{0,1,0}) && !a->orient({0,0,1},{0,0,1}));
    CHECK(a->orient({0,0,1},{0,1,0}));
    a->zoom(.25);
    CHECK(b->copyView(*a) && !b->copyView(*b));
    CHECK(target->projectionMatrix.cast<vsg::Perspective>()->aspectRatio==2.);
    auto copied=target->viewMatrix.cast<vsg::LookAt>();
    CHECK(copied->eye.z==a->distance() && copied->eye.x==0. && copied->eye.y==0.);
    a->reset();
    CHECK(b->distance()!=a->distance() && b->recoveries()==0);
    auto original = camera(1.);
    auto raw = vsg::Trackball::create(original);
    drag(*raw,200);
    auto old = original->viewMatrix.cast<vsg::LookAt>();
    const double before = vsg::length(old->eye-old->center);
    std::printf("VSG quarter-height drag distance=%g\n",before);
    CHECK(before==0.);
    for (double aspect : {.25,1.,3.}) {
        auto cam = camera(aspect);
        auto ball = CameraController::create(cam,1,false);
        auto look = cam->viewMatrix.cast<vsg::LookAt>();
        auto p = cam->projectionMatrix.cast<vsg::Perspective>();
        auto home = look->eye;
        CHECK(!ball->supportsThrow && !ball->fit({}));
        drag(*ball,200);
        const auto released = look->eye;
        auto frame = vsg::FrameEvent::create();
        frame->time = vsg::clock::now()+std::chrono::seconds(1);
        frame->accept(*ball);
        CHECK(look->eye==released);
        CHECK(ball->distance()>0. && ball->distance()<vsg::length(home));
        std::printf("aspect=%.2f guarded distance=%.6f\n",aspect,ball->distance());
        for (int y : {300,-300}) {
            for (int i=0;i<100;++i) drag(*ball,y);
            CHECK(ball->distance()>p->nearDistance && ball->distance()<p->farDistance);
            CHECK(vsg::dot(home,look->eye)>0. && ball->recoveries()==0);
        }
        ball->reset();
        CHECK(look->eye==home && p->nearDistance==.1 && p->farDistance==1000.);
        look->eye = look->center;
        CHECK(!ball->validate() && look->eye==home);
        look->center.x = std::numeric_limits<double>::quiet_NaN();
        CHECK(!ball->validate() && look->center.x==0.);
        p->farDistance = -1.;
        CHECK(!ball->validate() && p->farDistance==1000. && ball->recoveries()==3);
        ball->rotate(.5,{0,1,0});
        const auto direction = vsg::normalize(look->eye-look->center);
        const vsg::dbox box({20000,-6000,-50},{25000,6000,75});
        CHECK(ball->fit(box));
        CHECK(vsg::dot(vsg::normalize(look->eye-look->center),direction)>.999999);
        for (double x : {box.min.x,box.max.x})
            for (double y : {box.min.y,box.max.y})
                for (double z : {box.min.z,box.max.z}) {
                    const auto ndc = p->transform()*(look->transform()*vsg::dvec3(x,y,z));
                    CHECK(std::abs(ndc.x)<1 && std::abs(ndc.y)<1 && ndc.z>0 && ndc.z<1);
                }
        ball->reset();
        CHECK(look->eye==home && p->farDistance==1000.);
    }
    return 0;
}
