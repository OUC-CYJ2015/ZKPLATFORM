// Numerical experiment only. No new geometry API or storage contract.
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
using V = std::array<double,3>;
static double dot(V a,V b) { return a[0]*b[0]+a[1]*b[1]+a[2]*b[2]; }
static V cross(V a,V b)
{
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}
static bool normalize(V& a)
{
    const auto length=std::hypot(a[0],a[1],a[2]);
    if (!std::isfinite(length) || length<1e-12) return false;
    for (auto& value : a) value/=length;
    return true;
}
static bool basis(V x,V y,std::array<V,3>& axes)
{
    if (!normalize(x) || !normalize(y)) return false;
    auto n=cross(x,y);
    if (!normalize(n)) return false;
    axes={x,cross(n,x),n};
    return true;
}
int main()
{
    std::array<V,3> axes;
    if (basis({},{0,1,0},axes) || basis({1,0,0},{1,1e-15,0},axes) ||
        basis({NAN,1,1},{0,1,0},axes)) return 1;
    const V origin{4200000.,31000000.,1200.};
    double worst=0,localFloat=0,globalFloat=0;
    for (const auto& y : {V{0,1,0},V{0,1,.5},V{0,0,1}}) {
        if (!basis({1,0,0},y,axes)) return 2;
        for (const auto& uvw : {V{.001,.002,0},V{-50.123,21.984,.1},V{10000.001,9000.123,7.25}}) {
            V delta{};
            for (int i=0;i<3;++i) {
                for (int j=0;j<3;++j) delta[i]+=uvw[j]*axes[j][i];
                const double world=origin[i]+delta[i];
                globalFloat=std::max(globalFloat,std::abs(double(float(world))-world));
                delta[i]=world-origin[i];
                localFloat=std::max(localFloat,std::abs(double(float(delta[i]))-delta[i]));
            }
            for (int j=0;j<3;++j) worst=std::max(worst,std::abs(dot(delta,axes[j])-uvw[j]));
        }
    }
    std::printf("metres: roundTrip=%.12g localFloat=%.12g globalFloat=%.12g\n",worst,localFloat,globalFloat);
    return worst<1e-8 && localFloat<globalFloat ? 0 : 3;
}
