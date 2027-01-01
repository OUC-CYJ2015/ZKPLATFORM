#include "CadSnap.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <tuple>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)
using namespace ZKCad;

static SnapPrimitive point(QString id,Point3 p)
{
    return {id,0,-1,p,{}};
}
static SnapPrimitive line(QString id,Point3 a,Point3 b)
{
    return {id,0,0,a,b};
}

int main()
{
    SnapIndex index;
    SnapQuery q;
    q.width=q.height=1024;
    q.x=q.y=512;
    q.clip={1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1};
    const auto a=line("a",{-1,0,.5},{1,0,.5});
    auto b=line("b",{0,-1,.5},{0,1,.5});
    b.layer=1;
    CHECK(index.rebuild({b,a,point("p2",{0,0,.25}),point("p1",{0,0,.25}),
                         point("p3",{0,0,.75}),point("near",{0,0,-.1}),point("far",{0,0,1.1})},0));
    auto hits=index.query(q).candidates;
    CHECK(hits.size()==6 && hits[0].id=="p1" && hits[1].id=="p2" && hits[2].id=="p3");
    CHECK(hits[3].kind==SnapKind::Midpoint && hits[3].id=="a");
    CHECK(hits[5].kind==SnapKind::Intersection && hits[5].id=="a" && hits[5].otherId=="b");
    q.reverseDepth=true;
    CHECK(index.query(q).candidates.first().id=="p3");
    q.hiddenLayers.insert(1);
    CHECK(index.query(q).candidates.size()==4);
    q.hiddenLayers.clear();
    q.reverseDepth=false;
    q.kinds=unsigned(SnapKind::Intersection);
    auto crossing=[&](SnapPrimitive other) {
        return index.rebuild({a,other},0) && index.query(q).candidates.size()==1;
    };
    CHECK(crossing(b));
    CHECK(!crossing(line("b",{0,-1,.6},{0,1,.6}))); // different heights
    CHECK(!crossing(line("b",{0,.1,.5},{0,1,.5}))); // extension only
    CHECK(!crossing(line("b",{-.3,0,.5},{.8,0,.5}))); // overlap
    CHECK(!crossing(line("b",{-1,1e-14,.5},{1,-1e-14,.5})));
    CHECK(crossing(line("b",{0,0,.5},{0,1,.5}))); // T
    CHECK(crossing(line("b",{0,-1,0},{0,1,1}))); // sloped
    b.id="a"; b.segment=1;
    CHECK(!crossing(b));
    b.segment=2;
    CHECK(crossing(b));
    CHECK(!index.rebuild({a,a},1) && index.query(q).status==SnapStatus::Ok);
    CHECK(!index.rebuild({line("x",{}, {})},1));
    CHECK(!index.rebuild({point("x",{NAN,0,0})},1));
    q.revision=1;
    CHECK(index.query(q).status==SnapStatus::Stale);
    q.revision=0;
    q.kinds=15;
    const double r=10./512;
    CHECK(index.rebuild({line("s",{-r,0,.5},{r,0,.5}),point("corner",{r,r,.5})},0));
    hits=index.query(q).candidates;
    CHECK(hits.size()==3 && hits.first().kind==SnapKind::Midpoint);
    CHECK(hits[1].pixels==10 && !hits[1].atEnd && hits[2].atEnd);
    q.radius=9.999;
    CHECK(index.query(q).candidates.size()==1);
    q.radius=0;
    CHECK(index.query(q).candidates.size()==1);
    q.radius=-1;
    CHECK(index.query(q).status==SnapStatus::Invalid);
    q.radius=10;
    q.kinds=0;
    CHECK(index.query(q).candidates.isEmpty());
    q.kinds=15;

    // Verify the real midpoint, not the midpoint of projected endpoints.
    q.clip={1,0,0,0,0,1,0,0,0,0,0,1,0,0,1,0};
    CHECK(index.rebuild({line("depth",{-.5,0,1},{.5,0,3}),point("behind",{0,0,-1})},0));
    hits=index.query(q).candidates;
    CHECK(hits.size()==1 && hits[0].kind==SnapKind::Midpoint && hits[0].local.z==2);

    std::mt19937 random(2626);
    auto coord=[&] { return (int(random()%2001)-1000)/500.; };
    QVector<SnapPrimitive> parts;
    for (int i=0;i<400;++i) {
        const double z=i%2 ? 1.5 : 2.;
        parts.append(line(QString::number(i),{coord(),coord(),z},{coord(),coord(),z}));
    }
    CHECK(index.rebuild(parts,0));
    int total=0;
    for (int i=0;i<100;++i) {
        q.x=random()%1024; q.y=random()%1024; q.radius=2+random()%24;
        const auto fast=index.query(q), scan=index.query(q,false);
        CHECK(fast.status==SnapStatus::Ok && scan.tested==parts.size());
        CHECK(fast.candidates.size()==scan.candidates.size());
        total+=int(fast.candidates.size());
        for (qsizetype j=0;j<fast.candidates.size();++j) {
            auto key=[](const SnapCandidate& c) {
                return std::tie(c.kind,c.id,c.segment,c.otherId,c.otherSegment,c.atEnd,
                                c.local.x,c.local.y,c.local.z,c.pixels,c.depth);
            };
            CHECK(key(fast.candidates[j])==key(scan.candidates[j]));
        }
    }
    CHECK(total>0);
    std::printf("perspective scan matches=100/100 hits=%d\n",total);
    return 0;
}
