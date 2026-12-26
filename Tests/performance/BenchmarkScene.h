#pragma once
#include "SceneModel.h"
#include <cmath>

namespace Benchmark
{
// Fit all scales into the same home camera. Keep the central panel as a pick oracle.
inline QVector<ZKRender::SceneObject> generate(int count, bool mixed)
{
    using namespace ZKRender;
    const int side = int(std::ceil(std::sqrt(double(count)))) | 1;
    const int center = side*side/2;
    const float s = 5.f/side;
    QVector<SceneObject> result;
    result.reserve(count);
    for (int i=0; i<count; ++i) {
        const int cell = i==0 ? center : (i<=center ? i-1 : i);
        const float x = (cell%side-side/2)*s, y = (cell/side-side/2)*s;
        SceneObject o;
        o.id = QString::number(i);
        o.primitive = Primitive::Box;
        o.size = {s*.8f,s*.48f,s*.05f};
        o.vertices = {{x,y,0}};
        o.color = QColor("#2464ad");
        if (mixed) {
            const float h = s*(.2f+.025f*(i%17));
            switch (i%10) {
            case 5: // Building
                o.layer = SceneLayer::Buildings;
                o.color = QColor("#c7b18f");
                o.size = {s*.65f,s*.65f,h};
                break;
            case 6: // Canopy support
                o.primitive = Primitive::Cylinder;
                o.radius = .08f*s;
                o.size.setZ(.6f*s);
                break;
            case 7: // Cabinet
                o.size = {s*.3f,s*.4f,h};
                o.color = QColor("#a7cbba");
                break;
            case 8: // Cable
                o.primitive = Primitive::Polyline;
                o.vertices = {{x-.4f*s,y,0},{x,y,0},{x,y+.3f*s,h*.1f}};
                o.radius = s*.025f;
                break;
            case 9: // Terrain patch
                o.layer = SceneLayer::Terrain;
                o.primitive = Primitive::TriangleMesh;
                o.vertices = {{x-.4f*s,y-.4f*s,0},{x+.4f*s,y-.4f*s,0},
                              {x+.4f*s,y+.4f*s,h*.1f},{x-.4f*s,y+.4f*s,0}};
                o.indices = {0,1,2,0,2,3};
                o.color = QColor("#5c9250");
                break;
            }
        }
        result.append(o);
    }
    return result;
}
}
