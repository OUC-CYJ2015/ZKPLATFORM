#pragma once
#include <vsg/app/Camera.h>
#include <vsg/maths/transform.h>
#include <algorithm>
#include <cmath>

namespace ZKRender {
// Bound the projected radial error by the minimum homogeneous denominator
// over the XY disk. Quantize to nested levels and delay coarsening.
inline int curveResolution(const vsg::dmat4& m,double width,double height,
                           vsg::dvec3 center,double radius,int previous=0)
{
    const auto c=m*vsg::dvec4(center,1.);
    const double variation=radius*std::hypot(m[0].w,m[1].w);
    if (c.w+variation<=0) return 32;
    if (c.w<=variation) return 4096;
    auto extent=[&](int i,double pixels) {
        const double bound=(radius*std::hypot(m[0][i],m[1][i])+std::abs(c[i]))/(c.w-variation);
        return pixels*.5*(radius*std::hypot(m[0][i],m[1][i])+bound*variation)/(c.w-variation);
    };
    const double size=std::hypot(extent(0,width),extent(1,height));
    auto error=[&](int n){return size*(1-std::cos(3.141592653589793/n));};
    int n=32;
    while (n<4096 && error(n)>.5) n*=2;
    if (previous==2*n && error(n)>.35) return previous;
    return n;
}
}
