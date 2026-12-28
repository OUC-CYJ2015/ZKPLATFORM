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
