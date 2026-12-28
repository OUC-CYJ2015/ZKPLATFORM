#pragma once

#include <vsg/app/Trackball.h>
#include <vsg/maths/box.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <optional>
#include <vsg/maths/transform.h>

namespace ZKRender
{
// Keep one projection object across resizes. Both modes have identical
// scale at the target plane. Reverse-Z is retained for picking and depth.
class ViewProjection final : public vsg::Inherit<vsg::Perspective,ViewProjection>
{
public:
    ViewProjection(vsg::ref_ptr<vsg::LookAt> view,double aspect)
        : Inherit(45.,aspect,.1,1000.),look(view) {}
    bool parallel=false;
    vsg::dmat4 transform() const override
    {
        if (!parallel) return vsg::Perspective::transform();
        const double h=vsg::length(look->eye-look->center)*std::tan(.5*vsg::radians(fieldOfViewY));
        const double w=aspectRatio*h;
        // Orthographic magnification must not cut through the foreground.
        return vsg::orthographic(-w,w,-h,h,-farDistance,farDistance);
    }
private:
    vsg::ref_ptr<vsg::LookAt> look;
};

// One controller per camera. No window or scene ownership here.
class CameraController final : public vsg::Inherit<vsg::Trackball,CameraController>
{
public:
    CameraController(vsg::ref_ptr<vsg::Camera> camera, unsigned id, bool trace)
        : Inherit(camera), projection(camera->projectionMatrix.cast<vsg::Perspective>()),
          home(vsg::LookAt::create(*_lookAt)), last(vsg::LookAt::create(*home)),
          viewId(id), tracing(trace)
    {
        // Left clicks reach Trackball for focus only. Shift+middle orbit
        // is handled explicitly by RenderViewWidget::eventFilter.
        rotateButtonMask = vsg::BUTTON_MASK_OFF;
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
        pivot.reset();
        setViewpoint(home,0.);
        reference = distance();
        projection->nearDistance = 0.1;
        projection->farDistance = 1000.;
        validate();
        report("home");
    }

    bool parallel() const
    {
        auto* p=projection->cast<ViewProjection>();
        return p && p->parallel;
    }

    bool setParallel(bool enabled)
    {
        auto* p=projection->cast<ViewProjection>();
        if (!p || !validate()) return false;
        pivot.reset();
        p->parallel=enabled;
        return true;
    }

    void setPivot(std::optional<vsg::dvec3> hit)
    {
        pivot=hit && finite(*hit) ? hit : std::nullopt;
    }

    void rotate(double angle,const vsg::dvec3& axis) override
    {
        if (!pivot) { vsg::Trackball::rotate(angle,axis); return; }
        if (!validate() || !finite(axis) || !std::isfinite(angle)) return;
        // Conjugate the trackball's eye-space rotation about the picked point.
        const auto view=_lookAt->transform();
        const auto point=view * *pivot;
        const auto m=vsg::inverse(view)*vsg::translate(point)*vsg::rotate(angle,axis)*
                     vsg::translate(-point)*view;
        const auto eye=m*_lookAt->eye;
        _lookAt->up=vsg::normalize(m*(_lookAt->eye+_lookAt->up)-eye);
        _lookAt->center=m*_lookAt->center;
        _lookAt->eye=eye;
        validate();
    }

    // For a background pixel, intersect its ray with the target plane.
    vsg::dvec3 targetPlane(double ndcX,double ndcY) const
    {
        const auto m=projection->transform();
        const auto depth=(m*vsg::dvec3(0.,0.,-distance())).z;
        return vsg::inverse(_lookAt->transform())*(vsg::inverse(m)*vsg::dvec3(ndcX,ndcY,depth));
    }

    bool zoomAt(vsg::dvec3 anchor,double ratio)
    {
        if (!validate() || !finite(anchor) || !std::isfinite(ratio)) return false;
        const double scale=scaledDistance(ratio)/distance();
        auto center=anchor+(_lookAt->center-anchor)*scale;
        auto eye=anchor+(_lookAt->eye-anchor)*scale;
        return move(eye,center);
    }

    bool frameRegion(vsg::dvec3 anchor,double fraction)
    {
        if (!validate() || !finite(anchor) || !(fraction>0. && fraction<=1.)) return false;
        const auto back=(_lookAt->eye-_lookAt->center)/distance();
        const double depth=parallel() ? distance() : vsg::dot(_lookAt->eye-anchor,back);
        if (!(depth>0.)) return false;
        const double d=std::clamp(depth*fraction,reference*.001,reference*100.);
        return move(anchor+back*d,anchor);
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
        pivot.reset();
        reference = d;
        clip();
        const bool ok = validate();
        report("fit");
        return ok;
    }

    bool copyView(const CameraController& source)
    {
        if (&source==this) return false;
        if ((parallel()!=source.parallel()) && !setParallel(source.parallel())) return false;
        pivot.reset();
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
        pivot.reset();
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
        const double next=scaledDistance(ratio);
        _lookAt->eye = _lookAt->center + (_lookAt->eye-_lookAt->center)*(next/d);
        clip();
        validate();
        report("zoom");
    }

    double zoomReference() const { return reference; }

    bool restoreView(vsg::dvec3 eye,vsg::dvec3 center,vsg::dvec3 up,double ref,
                     double nearZ,double farZ,bool ortho)
    {
        const auto d=vsg::length(eye-center);
        if (!finite(eye) || !finite(center) || !finite(up) || !std::isfinite(d) ||
            !(ref>0. && std::isfinite(ref) && nearZ>0. && nearZ<d && d<farZ && std::isfinite(farZ)) ||
            !(std::abs(vsg::length(up)-1.)<1.e-5) ||
            !(vsg::length(vsg::cross((eye-center)/d,up))>1.e-8)) return false;
        if (ortho!=parallel() && !setParallel(ortho)) return false;
        pivot.reset();
        auto pose=vsg::LookAt::create(*_lookAt);
        pose->eye=eye;
        pose->center=center;
        pose->up=up;
        setViewpoint(pose,0.);
        reference=ref;
        projection->nearDistance=nearZ;
        projection->farDistance=farZ;
        return validate();
    }

    void dragView(double dx,double dy,bool orbit)
    {
        if (!validate()) return;
        if (orbit) {
            const double n=std::hypot(dx,dy);
            if (n>0.) rotate(n*3.,{dy/n,dx/n,0.});
        } else {
            const auto back=(_lookAt->eye-_lookAt->center)/distance();
            const auto right=vsg::normalize(vsg::cross(_lookAt->up,back));
            const double span=2.*distance()*std::tan(vsg::radians(projection->fieldOfViewY)*.5);
            const auto delta=(right*(-dx)+vsg::cross(back,right)*dy)*span;
            move(_lookAt->eye+delta,_lookAt->center+delta);
        }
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
    std::optional<vsg::dvec3> pivot;

    double scaledDistance(double ratio) const
    {
        return std::clamp(distance()*std::exp(-std::clamp(ratio,-8.,8.)),reference*.001,reference*100.);
    }
    bool move(vsg::dvec3 eye,vsg::dvec3 center)
    {
        if (!finite(eye) || !finite(center) || !(vsg::length(eye-center)>0.)) return false;
        pivot.reset();
        setViewpoint(vsg::LookAt::create(eye,center,_lookAt->up),0.);
        clip();
        return validate();
    }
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
