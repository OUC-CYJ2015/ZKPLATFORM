#pragma once
#include "CadSnap.h"
#include "CadPrimitive_p.h"
#include "ProjectWorkPlane_p.h"
#include <utility>
#include <limits>

namespace ProjectSnap
{
// The caller supplies a validated document snapshot, in metres. Read-only
// objects can be references. A geometry/visibility/origin edit needs a new revision.
[[nodiscard]] inline bool build(const ZKApp::ProjectScene& scene,quint64 revision,ZKCad::SnapIndex& index)
{
    using namespace ZKApp;
    QVector<ZKCad::SnapPrimitive> parts;
    parts.reserve(scene.objects.size());
    for (const auto& o:scene.objects) {
        if (!o.visible || scene.hidden.contains(o.layer)) continue;
        if (o.geometry==GeometryKind::Point) {
            if (o.vertices.size()!=1) return false;
            parts.append({o.id,int(o.layer),-1,ProjectWorkPlane::local(scene,o.vertices.front()),{}});
        } else if (o.geometry==GeometryKind::Polyline) {
            // Circle chords are display samples, never snap references.
            if (o.type=="cad.circle" || o.type=="cad.arc") {
                using K=ZKCad::SnapKind;
                const auto c=CadInput::Primitive::read(o);
                if (!c) continue;
                auto add=[&](K kind,int n,ProjectPoint point) {
                    parts.append({o.id,int(o.layer),n,ProjectWorkPlane::local(scene,point),{},false,false,kind});
                };
                add(K::Center,0,c->origin);
                for (int i=0;i<4;++i) {
                    const double a=i*CadInput::turn/4;
                    if (c->contains(a)) add(K::Quadrant,i+1,c->at(a));
                }
                if (CadInput::arc(c->mode)) {
                    add(K::Endpoint,5,c->at(c->start));
                    add(K::Endpoint,6,c->at(c->start+c->sweep));
                    add(K::Midpoint,7,c->at(c->start+c->sweep*.5));
                }
                continue;
            }
            if (o.vertices.size()<2 || o.vertices.size()>(std::numeric_limits<int>::max)()) return false;
            const bool closed=o.vertices.front()==o.vertices.back();
            for (int i=1;i<o.vertices.size();++i) {
                parts.append({o.id,int(o.layer),i-1,ProjectWorkPlane::local(scene,o.vertices[i-1]),
                              ProjectWorkPlane::local(scene,o.vertices[i]),closed && i==o.vertices.size()-1,
                              !closed && i==o.vertices.size()-1});
            }
        }
    }
    return index.rebuild(std::move(parts),revision,{scene.origin.x,scene.origin.y,scene.origin.z});
}

}
