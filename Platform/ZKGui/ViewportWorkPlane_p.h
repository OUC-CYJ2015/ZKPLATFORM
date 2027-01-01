#pragma once
#include "ProjectWorkPlane_p.h"
#include "ViewportRay_p.h"

namespace ProjectWorkPlane
{
// Use the same clip segment as picking, in project-local metres.
[[nodiscard]] inline ZKCad::Status pick(const ZKApp::ProjectScene& scene,
    const ZKCad::WorkPlane& plane, const vsg::Camera& camera,
    QPointF pos, QSize logical, ZKApp::ProjectPoint& result)
{
    vsg::dvec3 a,b;
    if (!camera.projectionMatrix || !camera.viewMatrix || !camera.viewportState ||
        camera.viewportState->viewports.empty() ||
        !ZKRender::viewportRay(camera,pos,logical,&a,&b)) return ZKCad::Status::OutOfRange;
    ZKCad::Ray ray;
    auto status=ZKCad::rayThrough({a.x,a.y,a.z},{b.x,b.y,b.z},ray);
    if (status!=ZKCad::Status::Ok) return status;
    ZKCad::Hit hit;
    status=plane.intersect(ray,hit);
    if (status!=ZKCad::Status::Ok) return status;
    const double extent=std::hypot(b.x-a.x,b.y-a.y,b.z-a.z);
    if (!std::isfinite(extent) || hit.distance>extent) return ZKCad::Status::OutOfRange;
    return world(scene,hit.point,result);
}
}
