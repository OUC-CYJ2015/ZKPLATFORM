#include "CadGeometry.h"
#include <chrono>
#include <cmath>
#include <cstdio>

int main()
{
    using namespace ZKCad;
    WorkPlane plane;
    if (WorkPlane::create({0,0,2},{1,0,0},{0,1,1},plane)!=Status::Ok) return 1;
    constexpr int n=1000000;
    double sum=0;
    const auto start=std::chrono::steady_clock::now();
    for (int i=0;i<n;++i) {
        Hit hit;
        Point3 local;
        if (plane.intersect({{double(i%1000),double(i/1000),1100},{0,0,-1}},hit)!=Status::Ok ||
            plane.toPlane(hit.point,local)!=Status::Ok || std::abs(local.z)>1e-9) return 2;
        sum+=hit.distance+local.x;
    }
    const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    std::printf("intersect+toPlane n=%d ms=%.3f checksum=%.6f\n",n,ms,sum);
    return std::abs(sum-1098.*n)<1e-4 ? 0 : 3;
}
