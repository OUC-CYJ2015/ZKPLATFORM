#include "ProjectWorkPlane_p.h"
#include <cstdio>
#include <limits>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)
int main()
{
    using namespace ZKCad;
    using namespace ProjectWorkPlane;
    ZKApp::ProjectScene scene;
    scene.origin={4200000,31000000,1200};
    WorkPlane plane;
    ZKApp::ProjectPoint a,b;
    CHECK(fromPlane(scene,plane,{10,20,0},a)==Status::Ok);
    CHECK(fromPlane(scene,plane,{13,24,0},b)==Status::Ok);
    CHECK((b==ZKApp::ProjectPoint{4200013,31000024,1200}));
    const auto d=b-a;
    CHECK(std::hypot(d.x,d.y,d.z)==5);
    ZKApp::ProjectObject line;
    line.id="cad-line";
    line.geometry=ZKApp::GeometryKind::Polyline;
    line.vertices={a,b};
    scene.objects.insert(line.id,line);
    CHECK(scene.valid());
    Point3 mid;
    CHECK(toPlane(scene,plane,a+ZKApp::ProjectPoint{1.5,2,0},mid)==Status::Ok);
    CHECK(mid.x==11.5 && mid.y==22 && mid.z==0);
    CHECK(WorkPlane::create(local(scene,a),{0,1,0},{0,0,1},plane)==Status::Ok);
    CHECK(fromPlane(scene,plane,{2,3,4},b)==Status::Ok);
    CHECK((b==ZKApp::ProjectPoint{4200014,31000022,1203}));
    CHECK(toPlane(scene,plane,b,mid)==Status::Ok && mid.x==2 && mid.y==3 && mid.z==4);
    const auto saved=b;
    CHECK(fromPlane(scene,plane,{NAN,0,0},b)==Status::NonFinite && b==saved);
    CHECK(scene.objects.size()==1 && scene.objects.value(line.id)==line);
    return 0;
}
