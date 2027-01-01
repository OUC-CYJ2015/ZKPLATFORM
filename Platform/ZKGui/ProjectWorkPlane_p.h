#pragma once
#include "CadGeometry.h"
#include "ProjectScene.h"
#include <cmath>

namespace ProjectWorkPlane
{
// The render camera works in the translated scene frame. Never persist that
// frame or use float display vertices to reconstruct editable coordinates.
inline ZKCad::Point3 local(const ZKApp::ProjectScene& scene, ZKApp::ProjectPoint world)
{
    const auto p=scene.local(world);
    return {p.x,p.y,p.z};
}

[[nodiscard]] inline ZKCad::Status world(const ZKApp::ProjectScene& scene,
                                       ZKCad::Point3 localPoint, ZKApp::ProjectPoint& result)
{
    const auto p=scene.world({localPoint.x,localPoint.y,localPoint.z});
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z))
        return ZKCad::Status::OutOfRange;
    result=p;
    return ZKCad::Status::Ok;
}

[[nodiscard]] inline ZKCad::Status fromPlane(const ZKApp::ProjectScene& scene,
    const ZKCad::WorkPlane& plane, ZKCad::Point3 uvw, ZKApp::ProjectPoint& result)
{
    ZKCad::Point3 point;
    const auto status=plane.fromPlane(uvw,point);
    return status==ZKCad::Status::Ok ? world(scene,point,result) : status;
}

[[nodiscard]] inline ZKCad::Status toPlane(const ZKApp::ProjectScene& scene,
    const ZKCad::WorkPlane& plane, ZKApp::ProjectPoint point, ZKCad::Point3& uvw)
{
    return plane.toPlane(local(scene,point),uvw);
}
}
