#pragma once
#include "ProjectScene.h"
#include "CadPrimitive_p.h"
#include "SceneModel.h"

namespace ProjectSceneAdapter
{
inline ZKRender::SceneLayer layer(ZKApp::ProjectLayer l)
{
    using L = ZKRender::SceneLayer;
    constexpr L map[] = {L::Terrain,L::Buildings,L::Equipment,L::Analysis,L::Helpers};
    return map[int(l)];
}

// Called only with a validated document scene. Shift before narrowing to float.
inline bool present(const ZKApp::ProjectScene& scene, ZKRender::SceneModel& model,
                    const ZKApp::SceneChange* change = nullptr)
{
    using P = ZKRender::Primitive;
    constexpr P kinds[] = {P::Point,P::Polyline,P::TriangleMesh,P::Box,P::Cylinder};
    QSet<ZKRender::SceneLayer> hidden;
    for (auto l : scene.hidden) hidden.insert(layer(l));
    QVector<ZKRender::SceneObject> items;
    auto append = [&](const ZKApp::ProjectObject& o) {
        ZKRender::SceneObject item;
        item.id = o.id;
        item.name = o.name;
        item.primitive = kinds[int(o.geometry)];
        item.layer = layer(o.layer);
        item.visible = o.visible;
        item.color = QColor(o.color);
        item.attributes = o.attributes.toVariantMap();
        item.attributes.remove("_zkCurve");
        if (o.type=="cad.arc" || o.type=="cad.circle") {
            if (auto c=CadInput::Primitive::read(o)) {
                auto p=scene.local(c->origin);
                item.attributes.insert("_zkCurve",QVariantList{p.x,p.y,p.z,c->radius,c->start,c->sweep});
            }
        }
        item.indices = o.indices;
        item.radius = float(o.radius);
        item.size = QVector3D(float(o.size.x),float(o.size.y),float(o.size.z));
        for (auto p : o.vertices) {
            auto v = scene.local(p);
            item.vertices.append(QVector3D(float(v.x),float(v.y),float(v.z)));
        }
        items.append(item);
    };
    if (change && !change->reset) {
        for (const auto& id : change->added) append(*scene.objects.constFind(id));
        for (const auto& id : change->modified) append(*scene.objects.constFind(id));
        return model.applyPatch(items,change->removed,hidden);
    }
    for (const auto& o : scene.objects) append(o);
    return model.replaceAll(items,hidden);
}
}
