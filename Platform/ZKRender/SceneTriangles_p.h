#pragma once
#include "SceneModel.h"
#include <cmath>
#include <utility>

namespace ZKRender
{
// One topology for render meshes, CPU selection and the full-resolution pick template.
template<class Visitor>
inline void visitTriangles(const SceneObject& o, Visitor&& visit, int sides=24)
{
    using V=QVector3D;
    const V p=o.vertices.front();
    auto triangle = [&](V a,V b,V c) {
        if (!o.rotation.isIdentity())
            for (auto* v : {&a,&b,&c}) *v=p+o.rotation.rotatedVector(*v-p);
        visit(a,b,c);
    };
    auto quad = [&](V a, V b, V c, V d)
    {
        triangle(a,b,c);
        triangle(a,c,d);
    };

    // Oriented prism, with half axes x,y,z.
    auto prism = [&](V p, V x, V y, V z)
    {
        for (int i = 0; i < 3; ++i) {
            quad(p+z-x-y,p+z+x-y,p+z+x+y,p+z-x+y);
            quad(p-z-x-y,p-z-x+y,p-z+x+y,p-z+x-y);
            std::swap(x,y);
            std::swap(y,z);
        }
    };

    const float r = o.radius;
    switch (o.primitive) {
    case Primitive::Point: {
        const V ring[] = {{r,0,0},{0,r,0},{-r,0,0},{0,-r,0}};
        for (int i = 0; i < 4; ++i) {
            triangle(p+ring[i],p+ring[(i+1)%4],p+V(0,0,r));
            triangle(p+ring[(i+1)%4],p+ring[i],p-V(0,0,r));
        }
        break;
    }
    case Primitive::Polyline:
        for (qsizetype i = 1; i < o.vertices.size(); ++i) {
            const V a = o.vertices[i-1], b = o.vertices[i], axis = (b-a).normalized();
            const V x = V::normal(axis, std::abs(axis.z()) < .9f ? V(0,0,1) : V(1,0,0));
            prism((a+b)*.5f,x*r,V::crossProduct(axis,x)*r,(b-a)*.5f);
        }
        break;
    case Primitive::TriangleMesh:
        for (qsizetype i = 0; i < o.indices.size(); i += 3)
            triangle(o.vertices[o.indices[i]],o.vertices[o.indices[i+1]],o.vertices[o.indices[i+2]]);
        break;
    case Primitive::Box:
        prism(p,V(o.size.x()/2,0,0),V(0,o.size.y()/2,0),V(0,0,o.size.z()/2));
        break;
    case Primitive::Cylinder: {
        const V z(0,0,o.size.z()/2);
        V a(r,0,0);
        for (int i = 1; i <= sides; ++i) {
            const float t = i * 6.283185307f / sides;
            const V b = i == sides ? V(r,0,0) : V(r*std::cos(t),r*std::sin(t),0);
            quad(p+a-z,p+b-z,p+b+z,p+a+z);
            triangle(p+z,p+a+z,p+b+z);
            triangle(p-z,p+b-z,p+a-z);
            a = b;
        }
        break;
    }
    }
}
}
