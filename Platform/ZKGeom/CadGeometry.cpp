#include "CadGeometry.h"
#include <algorithm>
#include <cmath>

namespace ZKCad
{
namespace
{
template<class T> bool valid(T a)
{
    return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z);
}

double scale(Unit unit)
{
    switch (unit) {
    case Unit::Metre: return 1;
    case Unit::Millimetre: return .001;
    case Unit::Centimetre: return .01;
    case Unit::Foot: return .3048;
    }
    return 0;
}
}

Status convert(double value, Unit from, Unit to, double& result)
{
    if (!std::isfinite(value)) return Status::NonFinite;
    const double a=scale(from), b=scale(to);
    if (!a || !b) return Status::InvalidUnit;
    const double converted=value*(a/b);
    if (!std::isfinite(converted) || (value!=0 && converted==0)) return Status::OutOfRange;
    result=converted;
    return Status::Ok;
}

Status normalize(Vector3 v, Vector3& result)
{
    if (!valid(v)) return Status::NonFinite;
    // Scale first so neither very long nor subnormal input needs to be squared.
    const double s=(std::max)({std::abs(v.x),std::abs(v.y),std::abs(v.z)});
    if (s==0) return Status::ZeroDirection;
    const Vector3 a{v.x/s,v.y/s,v.z/s};
    result=a*(1/std::sqrt(dot(a,a)));
    return Status::Ok;
}

Status rayThrough(Point3 start, Point3 through, Ray& result)
{
    if (!valid(start) || !valid(through)) return Status::NonFinite;
    const auto delta=through-start;
    if (!valid(delta)) return Status::OutOfRange;
    Vector3 direction;
    const auto status=normalize(delta,direction);
    if (status==Status::Ok) result={start,direction};
    return status;
}

WorkPlane::WorkPlane() = default;

Status WorkPlane::create(Point3 origin, Vector3 u, Vector3 vHint, WorkPlane& result, Tolerance t)
{
    if (!std::isfinite(t.distance) || t.distance<0 || !std::isfinite(t.sine) ||
        t.sine<=0 || t.sine>=1) return Status::InvalidTolerance;
    if (!valid(origin) || !valid(u) || !valid(vHint)) return Status::NonFinite;
    WorkPlane plane;
    plane.m_origin=origin;
    plane.m_tolerance=t;
    Vector3 hint;
    if (normalize(u,plane.m_u)!=Status::Ok || normalize(vHint,hint)!=Status::Ok)
        return Status::ZeroDirection;
    const auto n=cross(plane.m_u,hint);
    if (std::hypot(n.x,n.y,n.z)<=t.sine) return Status::Collinear;
    if (normalize(n,plane.m_normal)!=Status::Ok ||
        normalize(cross(plane.m_normal,plane.m_u),plane.m_v)!=Status::Ok)
        return Status::Collinear;
    // Recompute the normal to remove cancellation error for nearly parallel hints.
    if (normalize(cross(plane.m_u,plane.m_v),plane.m_normal)!=Status::Ok)
        return Status::Collinear;
    result=plane;
    return Status::Ok;
}

Status WorkPlane::toPlane(Point3 point, Point3& uvw) const
{
    if (!valid(point)) return Status::NonFinite;
    const auto d=point-m_origin;
    const Point3 local{dot(d,m_u),dot(d,m_v),dot(d,m_normal)};
    if (!valid(local)) return Status::OutOfRange;
    uvw=local;
    return Status::Ok;
}

Status WorkPlane::fromPlane(Point3 uvw, Point3& point) const
{
    if (!valid(uvw)) return Status::NonFinite;
    // Accumulate displacements before adding the possibly large origin.
    const auto d=m_u*uvw.x+m_v*uvw.y+m_normal*uvw.z;
    const auto p=m_origin+d;
    if (!valid(p)) return Status::OutOfRange;
    point=p;
    return Status::Ok;
}

Status WorkPlane::intersect(Ray ray, Hit& hit) const
{
    if (!valid(ray.origin)) return Status::NonFinite;
    Vector3 dir;
    const auto status=normalize(ray.direction,dir);
    if (status!=Status::Ok) return status;
    const double cosine=dot(dir,m_normal);
    const double offset=dot(m_origin-ray.origin,m_normal);
    if (!std::isfinite(offset)) return Status::OutOfRange;
    if (std::abs(cosine)<=m_tolerance.sine)
        return std::abs(offset)<=m_tolerance.distance ? Status::Coplanar : Status::Parallel;
    const double distance=offset/cosine;
    if (!std::isfinite(distance)) return Status::OutOfRange;
    if (distance<0) return Status::Behind;
    const auto point=ray.origin+dir*distance;
    if (!valid(point)) return Status::OutOfRange;
    hit={point,distance};
    return Status::Ok;
}
}
