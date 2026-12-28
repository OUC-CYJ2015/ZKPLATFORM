#pragma once

#include <QPointF>
#include <QSize>
#include <vsg/app/Camera.h>
#include <vsg/maths/transform.h>
#include <vsg/utils/LineSegmentIntersector.h>

namespace ZKRender
{
// Coordinates are relative to the full embedded input window. Normalize against
// the logical extent so even a rounded swapchain extent preserves its midpoint.
inline vsg::ref_ptr<vsg::LineSegmentIntersector> viewportRay(
    const vsg::Camera& camera, QPointF pos, QSize logical,
    vsg::dvec3* nearPoint=nullptr,vsg::dvec3* farPoint=nullptr)
{
    if (logical.isEmpty() || !(pos.x() >= 0 && pos.x() < logical.width() &&
                              pos.y() >= 0 && pos.y() < logical.height())) return {};
    const auto vp = camera.getViewport();
    if (vp.width <= 0 || vp.height <= 0) return {};

    // VSG 1.1.11's camera overload takes int32_t pixels. Keep the entire
    // Qt -> normalized device -> world conversion continuous instead.
    const double x = 2.0 * pos.x() / logical.width() - 1.0;
    const double y = 2.0 * pos.y() / logical.height() - 1.0;
    const auto projection = camera.projectionMatrix->transform();
    const bool reverse = projection(2,2) > 0.0;
    const auto unproject = vsg::inverse(camera.viewMatrix->transform()) * vsg::inverse(projection);
    const auto start = unproject * vsg::dvec3(x,y,reverse ? vp.maxDepth : vp.minDepth);
    const auto end = unproject * vsg::dvec3(x,y,reverse ? vp.minDepth : vp.maxDepth);
    if (nearPoint) *nearPoint=start;
    if (farPoint) *farPoint=end;
    return vsg::LineSegmentIntersector::create(start,end);
}
}
