#pragma once

#include <vsg/app/Trackball.h>
#include <vsg/maths/box.h>
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace ZKRender
{
// One controller per camera. No window or scene ownership here.
class CameraController final : public vsg::Inherit<vsg::Trackball,CameraController>
{
public:
    CameraController(vsg::ref_ptr<vsg::Camera> camera, unsigned id, bool trace)
        : Inherit(camera), projection(camera->projectionMatrix.cast<vsg::Perspective>()),
          home(vsg::LookAt::create(*_lookAt)), last(vsg::LookAt::create(*home)),
          viewId(id), tracing(trace)
    {
        supportsThrow = false;
        keyViewpointMap.clear();
        reset();
    }

    using vsg::Trackball::apply;
    void apply(vsg::KeyPressEvent& key) override
    {
        if (key.keyBase==vsg::KEY_Space && _hasKeyboardFocus && !key.handled && eventRelevant(key)) {
            reset();
            key.handled = true;
        } else vsg::Trackball::apply(key);
    }

    void apply(vsg::FrameEvent& frame) override
    {
        validate();
        vsg::Trackball::apply(frame);
        validate();
        if (tracing) {
            ++frames;
            report("frame");
        }
    }

    void reset()
    {
        setViewpoint(home,0.);
        reference = distance();
        projection->nearDistance = 0.1;
        projection->farDistance = 1000.;
        validate();
        report("home");
    }

    bool fit(const vsg::dbox& box)
    {
        validate();
        if (!box.valid()) return false;
        const auto center = (box.min+box.max)*0.5;
        const double radius = vsg::length(box.max-center);
        const double vertical = vsg::radians(projection->fieldOfViewY)*0.5;
        const double horizontal = std::atan(std::tan(vertical)*projection->aspectRatio);
        const double d = (std::max)(1.e-4,1.1*radius/std::sin((std::min)(vertical,horizontal)));
        const auto eye = center+vsg::normalize(_lookAt->eye-_lookAt->center)*d;
        if (!finite(center) || !finite(eye) || !(vsg::length(eye-center)>0.)) return false;
        setViewpoint(vsg::LookAt::create(eye,center,_lookAt->up),0.);
        reference = d;
        clip();
        const bool ok = validate();
        report("fit");
        return ok;
    }

    bool copyView(const CameraController& source)
    {
        if (&source==this) return false;
        setViewpoint(vsg::LookAt::create(*source._lookAt),0.);
        reference=source.reference;
        projection->fieldOfViewY=source.projection->fieldOfViewY;
        projection->nearDistance=source.projection->nearDistance;
        projection->farDistance=source.projection->farDistance;
        return validate();
    }

    bool orient(vsg::dvec3 back, vsg::dvec3 up)
    {
        if (!validate() || !finite(back) || !finite(up) || vsg::length(back)<1.e-8) return false;
        back = vsg::normalize(back);
        const auto right = vsg::cross(up,back);
        if (!(vsg::length(right)>1.e-8)) return false;
        const auto center = _lookAt->center;
        const auto eye = center+back*distance();
        if (!finite(eye) || eye==center) return false;
        setViewpoint(vsg::LookAt::create(eye,center,vsg::cross(back,vsg::normalize(right))),0.);
        return validate();
    }

    void zoom(double ratio) override
    {
        if (!validate() || !std::isfinite(ratio)) return;
        // Linear VSG zoom reaches the pivot at ratio=1 and reverses beyond it.
        // Exponential scaling also makes split and coalesced drags comparable.
        const double d = distance();
        const double next = std::clamp(d*std::exp(-std::clamp(ratio,-8.,8.)),
                                       reference*0.001,reference*100.);
        _lookAt->eye = _lookAt->center + (_lookAt->eye-_lookAt->center)*(next/d);
        clip();
        validate();
        report("zoom");
    }

    double distance() const { return vsg::length(_lookAt->eye-_lookAt->center); }
    unsigned recoveries() const { return restored; }

    bool validate()
    {
        const double d = distance();
        const auto& p = *projection;
        if (finite(_lookAt->eye) && finite(_lookAt->center) && finite(_lookAt->up) &&
            std::isfinite(d) && d>0. &&
            vsg::length(vsg::cross((_lookAt->eye-_lookAt->center)/d,_lookAt->up))>1.e-8 &&
            std::isfinite(p.aspectRatio) && p.aspectRatio>0. &&
            p.fieldOfViewY>0. && p.fieldOfViewY<180. &&
            p.nearDistance>0. && p.nearDistance<d && d<p.farDistance && std::isfinite(p.farDistance)) {
            *last = *_lookAt;
            lastNear = p.nearDistance;
            lastFar = p.farDistance;
            lastAspect = p.aspectRatio;
            lastFov = p.fieldOfViewY;
            lastReference = reference;
            return true;
        }
        setViewpoint(last,0.);
        projection->nearDistance = lastNear;
        projection->farDistance = lastFar;
        projection->aspectRatio = lastAspect;
        projection->fieldOfViewY = lastFov;
        reference = lastReference;
        ++restored;
        report("restore");
        return false;
    }

private:
    static bool finite(const vsg::dvec3& v)
    {
        return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
    }
    void clip()
    {
        const double d = distance();
        projection->nearDistance = (std::min)(0.1,d*0.005);
        projection->farDistance = (std::max)(1000.,d+2.*reference);
    }
    void report(const char* action) const
    {
        if (!tracing) return;
        const auto& a = _lookAt->eye;
        const auto& b = _lookAt->center;
        std::fprintf(stderr,"camera view=%u event=%s frame=%llu eye=(%.12g,%.12g,%.12g) center=(%.12g,%.12g,%.12g) distance=%.12g near=%.9g far=%.9g restored=%u\n",
            viewId,action,frames,a.x,a.y,a.z,b.x,b.y,b.z,distance(),
            projection->nearDistance,projection->farDistance,restored);
    }
    vsg::ref_ptr<vsg::Perspective> projection;
    vsg::ref_ptr<vsg::LookAt> home, last;
    unsigned viewId, restored = 0;
    bool tracing;
    unsigned long long frames = 0;
    double reference = 1., lastReference = 1., lastNear = .1, lastFar = 1000., lastAspect = 1., lastFov = 45.;
};
}
