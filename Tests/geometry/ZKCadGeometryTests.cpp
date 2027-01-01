#include "CadGeometry.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)
using namespace ZKCad;

static double error(Point3 a, Point3 b)
{
    return (std::max)({std::abs(a.x-b.x),std::abs(a.y-b.y),std::abs(a.z-b.z)});
}

int main()
{
    constexpr auto ok=Status::Ok;
    const double inf=std::numeric_limits<double>::infinity();
    const double limit=(std::numeric_limits<double>::max)();
    const Point3 origin{4200000,31000000,1200};
    WorkPlane plane;
    double worst=0;
    for (Vector3 hint:{Vector3{0,1,0},Vector3{0,1,.5},Vector3{0,0,1}}) {
        CHECK(WorkPlane::create(origin,{1,0,0},hint,plane)==ok);
        for (Point3 sample:{Point3{.001,.002,0},Point3{-50.123,21.984,.1},Point3{10000.001,9000.123,7.25}}) {
            Point3 p,q;
            CHECK(plane.fromPlane(sample,p)==ok);
            const double k=std::hypot(hint.y,hint.z);
            const Point3 expected{origin.x+sample.x,origin.y+(hint.y*sample.y-hint.z*sample.z)/k,
                                  origin.z+(hint.z*sample.y+hint.y*sample.z)/k};
            CHECK(error(p,expected)<1e-8);
            CHECK(plane.toPlane(p,q)==ok);
            worst=(std::max)(worst,error(q,sample));
        }
    }
    std::printf("nine samples maximum error %.12g m\n",worst);
    CHECK(worst<1e-8);
    CHECK(WorkPlane::create({}, {-3,0,0},{9,1,0},plane)==ok);
    CHECK(plane.normal().z==-1 && plane.u().x==-1 && plane.v().y==1);
    CHECK(WorkPlane::create({}, {},{1,2,3},plane)==Status::ZeroDirection);
    CHECK(WorkPlane::create({}, {1,0,0},{-1,1e-13,0},plane)==Status::Collinear);
    CHECK(WorkPlane::create({}, {1,0,0},{1,1,0},plane,{-1,1e-9})==Status::InvalidTolerance);
    CHECK(WorkPlane::create({}, {1,0,0},{1,1,0},plane,{0,1})==Status::InvalidTolerance);
    CHECK(WorkPlane::create({NAN,0,0},{1,0,0},{0,1,0},plane)==Status::NonFinite);
    CHECK(plane.normal().z==-1);
    Vector3 unit;
    CHECK(normalize({limit,limit,0},unit)==ok && std::abs(dot(unit,unit)-1)<1e-14);
    CHECK(normalize({1e-300,0,0},unit)==ok && unit.x==1);
    CHECK(normalize({inf,0,0},unit)==Status::NonFinite && unit.x==1);

    Hit hit;
    Ray ray;
    CHECK(rayThrough({0,0,10},{3,4,0},ray)==ok);
    CHECK(plane.intersect(ray,hit)==ok && error(hit.point,{3,4,0})<1e-12);
    CHECK(std::abs(hit.distance-std::sqrt(125.))<1e-12);
    CHECK(plane.intersect({{1,2,10},{0,0,-5}},hit)==ok && hit.distance==10);
    CHECK(plane.intersect({{0,0,1},{1,0,-1e-13}},hit)==Status::Parallel);
    CHECK(plane.intersect({{0,0,1e-10},{1,0,0}},hit)==Status::Coplanar);
    CHECK(plane.intersect({{0,0,-1},{0,0,-1}},hit)==Status::Behind);
    CHECK(plane.intersect({{},{}},hit)==Status::ZeroDirection);
    CHECK(plane.intersect({{inf,0,0},{1,0,0}},hit)==Status::NonFinite);
    CHECK(hit.distance==10 && error(hit.point,{1,2,0})==0);
    CHECK(plane.intersect({{1,2,0},{0,0,1}},hit)==ok && hit.distance==0);
    CHECK(rayThrough({},{},ray)==Status::ZeroDirection);
    CHECK(rayThrough({limit,0,0},{-limit,0,0},ray)==Status::OutOfRange);
    for (int i=1;i<=1000;++i) {
        CHECK(WorkPlane::create(origin,{double(i),2,3},{-1,4,double(i)},plane)==ok);
        CHECK(std::abs(dot(plane.u(),plane.v()))<1e-14);
        CHECK(std::abs(dot(cross(plane.u(),plane.v()),plane.normal())-1)<1e-14);
        const Point3 uvw{double(i),-2.*i,.01*i};
        Point3 p,q;
        CHECK(plane.fromPlane(uvw,p)==ok && plane.toPlane(p,q)==ok && error(q,uvw)<1e-8);
        CHECK(plane.intersect({p,plane.normal()*-1},hit)==ok);
        CHECK(std::abs(hit.distance-uvw.z)<1e-8);
    }
    Point3 unchanged{1,2,3};
    CHECK(plane.toPlane({NAN,0,0},unchanged)==Status::NonFinite);
    CHECK(plane.fromPlane({inf,1,0},unchanged)==Status::NonFinite);
    CHECK(WorkPlane::create({limit,0,0},{1,0,0},{0,1,0},plane)==ok);
    CHECK(plane.fromPlane({limit,0,0},unchanged)==Status::OutOfRange);
    CHECK(plane.toPlane({-limit,0,0},unchanged)==Status::OutOfRange);
    CHECK(error(unchanged,{1,2,3})==0);
    CHECK(WorkPlane::create({}, {1,1,1},{1,1,1+1e-8},plane)==ok);
    CHECK(std::abs(dot(plane.u(),plane.normal()))<1e-14);
    CHECK(WorkPlane::create({}, {1,0,0},{0,1,0},plane,{1e-5,1e-7})==ok);
    CHECK(plane.intersect({{0,0,1e-6},{1,0,1e-8}},hit)==Status::Coplanar);
    CHECK(plane.intersect({{0,0,1},{1,0,-1e-6}},hit)==ok);
    CHECK(std::abs(hit.point.x-1000000.)<1e-8);
    double value=0;
    CHECK(convert(1000,Unit::Millimetre,Unit::Metre,value)==ok && value==1);
    CHECK(convert(-2,Unit::Foot,Unit::Metre,value)==ok && value==-.6096);
    CHECK(convert(1,Unit::Metre,Unit::Centimetre,value)==ok && value==100);
    CHECK(convert(inf,Unit::Metre,Unit::Metre,value)==Status::NonFinite);
    CHECK(convert(limit,Unit::Metre,Unit::Millimetre,value)==Status::OutOfRange);
    CHECK(convert(1,Unit(99),Unit::Metre,value)==Status::InvalidUnit && value==100);
    return 0;
}
