#pragma once
#include "ProjectSnapIndex_p.h"
#include "ViewportRay_p.h"

namespace ProjectSnap
{
// hiddenLayers uses ProjectLayer values. SceneLayer includes extra render slots.
[[nodiscard]] inline ZKCad::SnapResult query(const ZKCad::SnapIndex& index,const vsg::Camera& camera,
    QSize logical,QPointF pos,ZKCad::SnapQuery request,bool useBvh=true)
{
    if (!camera.projectionMatrix || !camera.viewMatrix || !camera.viewportState ||
        camera.viewportState->viewports.empty() || camera.getViewport().width<=0 ||
        camera.getViewport().height<=0) return {};
    const auto projection=camera.projectionMatrix->transform();
    const auto matrix=projection*camera.viewMatrix->transform();
    request.width=logical.width();
    request.height=logical.height();
    request.x=pos.x();
    request.y=pos.y();
    request.reverseDepth=projection(2,2)>0.;
    for (int r=0;r<4;++r)
        for (int c=0;c<4;++c) request.clip[r*4+c]=matrix(c,r);
    return index.query(request,useBvh);
}
}
