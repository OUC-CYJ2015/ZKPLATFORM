#pragma once
#include "SceneModel.h"
#include <QRectF>

// 800 x 600, orthographic. Camera looks down -Z, Y points up in world space.
namespace SelectionFixture
{
struct Box { const char* id; QRectF pixels; float depth; };
inline const Box boxes[] = {
    {"A",{100,100,80,60},.4f}, {"B",{200,100,80,60},.4f}, {"C",{300,100,80,60},.4f},
    {"D",{120,140,20,60},.6f}, {"E",{220,110,30,30},.2f}
};
inline QVector<ZKRender::SceneObject> objects()
{
    QVector<ZKRender::SceneObject> result;
    for (const auto& box : boxes) {
        ZKRender::SceneObject o;
        o.id=QString::fromLatin1(box.id);
        o.primitive=ZKRender::Primitive::Box;
        o.size={float(box.pixels.width()),float(box.pixels.height()),1};
        o.vertices={{float(box.pixels.center().x()),float(600-box.pixels.center().y()),-100*box.depth}};
        o.attributes.insert("objectType",o.id=="E" ? "obstacle" : o.id=="D" ? "support" : "pv.module");
        if (o.id=="C") o.attributes.insert("locked",true);
        if (o.id=="E") o.layer=ZKRender::SceneLayer::Buildings;
        result.append(o);
    }
    return result;
}
}
