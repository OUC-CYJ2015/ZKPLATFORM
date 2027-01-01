#include "CadSnap.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <tuple>
#include <utility>
#include <vector>

namespace ZKCad
{
namespace
{
bool finitePoint(Point3 p)
{
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
}

double axis(Point3 p,int i) { return i==0 ? p.x : i==1 ? p.y : p.z; }

struct Box {
    Point3 lo,hi;
    void include(Point3 p)
    {
        lo={(std::min)(lo.x,p.x),(std::min)(lo.y,p.y),(std::min)(lo.z,p.z)};
        hi={(std::max)(hi.x,p.x),(std::max)(hi.y,p.y),(std::max)(hi.z,p.z)};
    }
};

using Row=std::array<double,4>;
double eval(const Row& r,Point3 p) { return r[0]*p.x+r[1]*p.y+r[2]*p.z+r[3]; }

// Support points of each box bound the six homogeneous half-spaces.
// No division by w during pruning, including for near-plane crossings.
struct Aperture {
    Row x,y,z,w;
    std::array<Row,6> planes;
    explicit Aperture(const SnapQuery& q)
    {
        for (int i=0;i<4;++i) {
            x[i]=q.clip[i]; y[i]=q.clip[i+4]; z[i]=q.clip[i+8]; w[i]=q.clip[i+12];
            planes[0][i]=z[i]; planes[1][i]=w[i]-z[i];
            planes[2][i]=x[i]-(2*(q.x-q.radius)/q.width-1)*w[i];
            planes[3][i]=(2*(q.x+q.radius)/q.width-1)*w[i]-x[i];
            planes[4][i]=y[i]-(2*(q.y-q.radius)/q.height-1)*w[i];
            planes[5][i]=(2*(q.y+q.radius)/q.height-1)*w[i]-y[i];
        }
    }
    bool overlaps(const Box& box,double padding) const
    {
        for (const auto& r:planes) {
            const Point3 p{r[0]>=0 ? box.hi.x : box.lo.x,
                           r[1]>=0 ? box.hi.y : box.lo.y,
                           r[2]>=0 ? box.hi.z : box.lo.z};
            const double slack=padding*(std::abs(r[0])+std::abs(r[1])+std::abs(r[2]))+
                32*std::numeric_limits<double>::epsilon()*(std::abs(r[0]*p.x)+
                    std::abs(r[1]*p.y)+std::abs(r[2]*p.z)+std::abs(r[3])+1);
            if (eval(r,p)<-slack) return false;
        }
        return true;
    }
};

// Intersect in 3D. Screen crossings at distinct heights are not intersections.
bool intersect(const SnapPrimitive& a,const SnapPrimitive& b,Tolerance t,Point3& out)
{
    const auto ab=a.b-a.a, cd=b.b-b.a, offset=b.a-a.a;
    Vector3 u,v;
    if (normalize(ab,u)!=Status::Ok || normalize(cd,v)!=Status::Ok) return false;
    const auto normal=cross(u,v);
    const auto sine=std::hypot(normal.x,normal.y,normal.z);
    if (sine<=t.sine) return false; // no unique crossing for collinear segments
    const auto n=normal*(1/sine);
    if (std::abs(dot(offset,n))>t.distance) return false;
    const double first=dot(cross(offset,v),n)/sine;
    const double second=dot(cross(offset,u),n)/sine;
    const double lenA=std::hypot(ab.x,ab.y,ab.z), lenB=std::hypot(cd.x,cd.y,cd.z);
    if (!(first>=-t.distance && first<=lenA+t.distance &&
          second>=-t.distance && second<=lenB+t.distance)) return false;
    const auto p=a.a+u*std::clamp(first,0.,lenA);
    const auto q=b.a+v*std::clamp(second,0.,lenB);
    const auto gap=p-q;
    if (!(std::hypot(gap.x,gap.y,gap.z)<=t.distance)) return false;
    out=p;
    return true;
}

bool precedes(const SnapPrimitive& a,const SnapPrimitive& b)
{
    return std::tie(a.id,a.segment)<std::tie(b.id,b.segment);
}
}

struct SnapIndex::Data {
    struct Node {
        Box box;
        qsizetype begin,end,left=-1,right=-1;
    };
    quint64 revision;
    Point3 origin;
    QVector<SnapPrimitive> items;
    std::vector<Node> nodes;

    qsizetype build(qsizetype begin,qsizetype end)
    {
        const auto& first=items.at(begin);
        Box box{first.a,first.a};
        for (auto i=begin;i<end;++i) {
            box.include(items.at(i).a);
            box.include(items.at(i).b);
        }
        const auto index=qsizetype(nodes.size());
        nodes.push_back({box,begin,end});
        if (end-begin>12) {
            const auto span=box.hi-box.lo;
            const int dim=span.z>(std::max)(span.x,span.y) ? 2 : span.x>span.y ? 0 : 1;
            const auto mid=begin+(end-begin)/2;
            auto center=[dim](const SnapPrimitive& item) {
                return .5*axis(item.a,dim)+.5*axis(item.b,dim);
            };
            std::nth_element(items.begin()+begin,items.begin()+mid,items.begin()+end,
                [&](const auto& a,const auto& b){return center(a)<center(b);});
            const auto l=build(begin,mid), r=build(mid,end);
            nodes[index].left=l;
            nodes[index].right=r;
        }
        return index;
    }
};

SnapIndex::SnapIndex()=default;
SnapIndex::~SnapIndex()=default;

bool SnapIndex::rebuild(QVector<SnapPrimitive> primitives,quint64 revision,Point3 origin)
{
    if (!finitePoint(origin)) return false;
    for (auto& p:primitives) {
        if (p.id.isEmpty() || p.segment< -1 || !finitePoint(p.a)) return false;
        if (p.segment<0 || p.anchor!=SnapKind{}) p.b=p.a;
        else {
            const auto d=p.b-p.a;
            const double len=std::hypot(d.x,d.y,d.z);
            if (!finitePoint(p.b) || !std::isfinite(len) || len==0) return false;
        }
    }
    if (!std::is_sorted(primitives.begin(),primitives.end(),precedes))
        std::sort(primitives.begin(),primitives.end(),precedes);
    for (qsizetype i=1;i<primitives.size();++i)
        if (!precedes(primitives.at(i-1),primitives.at(i))) return false;
    auto next=std::make_unique<Data>();
    next->revision=revision;
    next->origin=origin;
    next->items=std::move(primitives);
    if (!next->items.isEmpty()) next->build(0,next->items.size());
    data=std::move(next);
    return true;
}

SnapResult SnapIndex::query(const SnapQuery& q,bool useBvh) const
{
    SnapResult result;
    if (!data || q.width<=0 || q.height<=0 || !(q.x>=0 && q.x<q.width && q.y>=0 && q.y<q.height) ||
        !std::isfinite(q.radius) || q.radius<0 || q.kinds>63 ||
        !std::isfinite(q.tolerance.distance) || q.tolerance.distance<0 ||
        !(q.tolerance.sine>0 && q.tolerance.sine<1) ||
        std::all_of(q.clip.begin()+12,q.clip.end(),[](double a){return a==0;}) ||
        !std::all_of(q.clip.begin(),q.clip.end(),[](double a){return std::isfinite(a);})) return result;
    if (q.revision!=data->revision) { result.status=SnapStatus::Stale; return result; }
    result.status=SnapStatus::Ok;
    if (!q.kinds || data->items.isEmpty()) return result;
    const Aperture view(q);
    const auto enabled=[&](SnapKind kind) { return (q.kinds & unsigned(kind))!=0; };
    auto offer=[&](const SnapPrimitive& p,SnapKind kind,Point3 point,const SnapPrimitive* other=nullptr,bool atEnd=false) {
        const double w=eval(view.w,point), z=eval(view.z,point);
        if (!(w>0 && std::isfinite(w) && z>=0 && z<=w)) return;
        const double x=(eval(view.x,point)/w+1)*q.width*.5;
        const double y=(eval(view.y,point)/w+1)*q.height*.5;
        if (!(x>=0 && x<q.width && y>=0 && y<q.height)) return;
        const double pixels=std::hypot(x-q.x,y-q.y);
        if (pixels>q.radius) return;
        Point3 uvw;
        if (q.plane.toPlane(point,uvw)!=Status::Ok) return;
        const auto world=data->origin+(point-Point3{});
        if (!finitePoint(world)) return;
        result.candidates.append(SnapCandidate{kind,p.id,other ? other->id : QString{},
            p.segment,other ? other->segment : -1,point,world,uvw,x,y,pixels,
            q.reverseDepth ? 1-z/w : z/w,q.revision,atEnd});
    };

    struct Segment { const SnapPrimitive* p; Box box; };
    std::vector<Segment> segments;
    auto visit=[&](const SnapPrimitive& p) {
        ++result.tested;
        if (q.hiddenLayers.contains(p.layer) || q.excludedIds.contains(p.id)) return;
        if (p.anchor!=SnapKind{}) {
            if (enabled(p.anchor)) offer(p,p.anchor,p.a);
            return;
        }
        if (p.segment<0) {
            if (enabled(SnapKind::Point)) offer(p,SnapKind::Point,p.a);
            return;
        }
        if (enabled(SnapKind::Endpoint)) {
            offer(p,SnapKind::Endpoint,p.a);
            if (p.emitEnd) offer(p,SnapKind::Endpoint,p.b,nullptr,true);
        }
        if (enabled(SnapKind::Midpoint)) offer(p,SnapKind::Midpoint,p.a+(p.b-p.a)*.5);
        if (enabled(SnapKind::Intersection)) {
            Box box{p.a,p.a};
            box.include(p.b);
            if (view.overlaps(box,q.tolerance.distance)) segments.push_back({&p,box});
        }
    };
    const auto& items=std::as_const(data->items);
    if (useBvh) {
        auto traverse=[&](auto&& self,qsizetype index)->void {
            const auto& node=data->nodes[index];
            if (!view.overlaps(node.box,q.tolerance.distance)) return;
            if (node.left<0) {
                for (auto i=node.begin;i<node.end;++i) visit(items.at(i));
            } else {
                self(self,node.left);
                self(self,node.right);
            }
        };
        traverse(traverse,0);
    } else {
        for (const auto& item:items) visit(item);
    }

    // Sweep on x and reject disjoint y/z ranges before testing the line pair.
    std::sort(segments.begin(),segments.end(),[](const Segment& a,const Segment& b){
        return a.box.lo.x<b.box.lo.x;
    });
    const auto pad=q.tolerance.distance;
    for (size_t i=0;i<segments.size();++i) {
        const auto& a=segments[i];
        for (size_t j=i+1;j<segments.size();++j) {
            const auto& b=segments[j];
            if (b.box.lo.x>a.box.hi.x+pad) break;
            if (b.box.lo.y>a.box.hi.y+pad || a.box.lo.y>b.box.hi.y+pad ||
                b.box.lo.z>a.box.hi.z+pad || a.box.lo.z>b.box.hi.z+pad) continue;
            auto* first=a.p;
            auto* second=b.p;
            if (precedes(*second,*first)) std::swap(first,second);
            if (first->id==second->id && (second->segment-first->segment==1 ||
                (first->segment==0 && second->closes && first->a.x==second->b.x &&
                 first->a.y==second->b.y && first->a.z==second->b.z))) continue;
            ++result.pairs;
            Point3 point;
            if (intersect(*first,*second,q.tolerance,point))
                offer(*first,SnapKind::Intersection,point,second);
        }
    }
    std::sort(result.candidates.begin(),result.candidates.end(),[](const auto& a,const auto& b) {
        return std::tie(a.pixels,a.kind,a.depth,a.id,a.segment,a.otherId,a.otherSegment,a.atEnd,a.x,a.y)<
               std::tie(b.pixels,b.kind,b.depth,b.id,b.segment,b.otherId,b.otherSegment,b.atEnd,b.x,b.y);
    });
    return result;
}
}
