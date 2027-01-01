#pragma once
#include "zkgeom_global.h"

namespace ZKCad
{
// Right-handed Cartesian coordinates. All internal lengths are metres.
struct Vector3 { double x=0, y=0, z=0; };
struct Point3 { double x=0, y=0, z=0; };

constexpr Vector3 operator-(Point3 a, Point3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
constexpr Point3 operator+(Point3 p, Vector3 v) { return {p.x+v.x,p.y+v.y,p.z+v.z}; }
constexpr Vector3 operator+(Vector3 a, Vector3 b) { return {a.x+b.x,a.y+b.y,a.z+b.z}; }
constexpr Vector3 operator*(Vector3 v, double s) { return {v.x*s,v.y*s,v.z*s}; }
constexpr double dot(Vector3 a, Vector3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
constexpr Vector3 cross(Vector3 a, Vector3 b)
{
    return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
}

enum class Status {
    Ok, NonFinite, InvalidTolerance, InvalidUnit, ZeroDirection, Collinear,
    Parallel, Coplanar, Behind, OutOfRange
};
enum class Unit { Metre, Millimetre, Centimetre, Foot };
struct Tolerance {
    double distance=1e-9; // metres from the plane
    double sine=1e-12;    // dimensionless, applied to normalized directions
};
struct Ray {
    Point3 origin;
    Vector3 direction;
};
struct Hit {
    Point3 point; // in the same frame as the ray
    double distance=0; // metres from ray origin, independent of direction magnitude
};

// Status-returning functions leave output arguments unchanged on failure.
[[nodiscard]] ZKGEOM_EXPORT Status convert(double value, Unit from, Unit to, double& result);
[[nodiscard]] ZKGEOM_EXPORT Status normalize(Vector3 v, Vector3& result);
[[nodiscard]] ZKGEOM_EXPORT Status rayThrough(Point3 start, Point3 through, Ray& result);

class ZKGEOM_EXPORT WorkPlane
{
public:
    WorkPlane(); // XY
    [[nodiscard]] static Status create(Point3 origin, Vector3 u, Vector3 vHint,
                                       WorkPlane& result, Tolerance tolerance={});
    Point3 origin() const { return m_origin; }
    Vector3 u() const { return m_u; }
    Vector3 v() const { return m_v; }
    Vector3 normal() const { return m_normal; }
    // The third component is signed height. Setting it to zero projects onto the plane.
    [[nodiscard]] Status toPlane(Point3 point, Point3& uvw) const;
    [[nodiscard]] Status fromPlane(Point3 uvw, Point3& point) const;
    [[nodiscard]] Status intersect(Ray ray, Hit& hit) const;

private:
    Point3 m_origin;
    Vector3 m_u{1,0,0}, m_v{0,1,0}, m_normal{0,0,1};
    Tolerance m_tolerance;
};
}
