#include "CadSnap.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <tuple>
#include <utility>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"line %d: %s\n",__LINE__,#x); return 1; } } while(false)
using namespace ZKCad;
using Clock=std::chrono::steady_clock;
static double ms(Clock::time_point start)
{
    return std::chrono::duration<double,std::milli>(Clock::now()-start).count();
}
static auto key(const SnapCandidate& c)
{
    return std::tie(c.id,c.segment,c.kind,c.otherId,c.otherSegment,c.local.x,c.local.y,c.local.z,
                    c.atEnd,c.world.x,c.world.y,c.world.z,c.uvw.x,c.uvw.y,c.uvw.z,c.x,c.y,c.pixels,c.depth,c.revision);
}

static int run(int count)
{
    const int columns=int(std::sqrt(count/4.));
    const int rows=(count/4+columns-1)/columns;
    QVector<SnapPrimitive> items;
    items.reserve(count);
    for (int i=0;i<count;++i) {
        const double x=i/4%columns+.5, y=i/4/columns+.5;
        SnapPrimitive part;
        part.id=QString::number(1000000+i);
        part.segment=0;
        switch (i%4) {
        case 0: part.a={x-.4,y,.5}; part.b={x+.4,y,.5}; break;
        case 1: part.a={x,y-.4,.5}; part.b={x,y+.4,.5}; break;
        case 2: part.a={x-.3,y-.3,.25}; part.segment=-1; break;
        default: part.a={x-.4,y-.4,.75}; part.b={x+.4,y+.4,.75};
        }
        items.append(std::move(part));
    }
    SnapIndex index;
    const auto build=Clock::now();
    CHECK(index.rebuild(std::move(items),42));
    const auto buildMs=ms(build);
    SnapQuery q;
    q.width=1600; q.height=1200; q.revision=42;
    q.clip={2./columns,0,0,-1,0,2./rows,0,-1,0,0,1,0,0,0,0,1};
    QVector<double> timings;
    qsizetype maxTested=0, intersections=0, hits=0;
    int compared=0;
    for (int i=0;i<100;++i) {
        const int cell=(i*7919+31)%(count/4);
        q.x=(cell%columns+.5)*q.width/columns;
        q.y=(cell/columns+.5)*q.height/rows;
        const auto start=Clock::now();
        const auto fast=index.query(q);
        timings.append(ms(start));
        CHECK(fast.status==SnapStatus::Ok && fast.tested<count/10);
        maxTested=(std::max)(maxTested,fast.tested);
        hits+=fast.candidates.size();
        bool expected=false;
        for (const auto& c:fast.candidates) {
            if (c.kind==SnapKind::Intersection) {
                ++intersections;
                if (c.id==QString::number(1000000+4*cell) && c.otherId==QString::number(1000001+4*cell))
                    expected=true;
            }
        }
        CHECK(expected);
        if (i%10==0) {
            const auto scan=index.query(q,false);
            CHECK(scan.status==SnapStatus::Ok && scan.tested==count && scan.candidates.size()==fast.candidates.size());
            for (qsizetype j=0;j<scan.candidates.size();++j) CHECK(key(scan.candidates.at(j))==key(fast.candidates.at(j)));
            ++compared;
        }
    }
    std::sort(timings.begin(),timings.end());
    std::printf("objects=%d buildMs=%.3f queries=100 p50Ms=%.6f p95Ms=%.6f maxMs=%.6f testedMax=%lld hits=%lld intersections=%lld scanMatches=%d/10\n",
        count,buildMs,timings[49],timings[94],timings.last(),static_cast<long long>(maxTested),
        static_cast<long long>(hits),static_cast<long long>(intersections),compared);
    return 0;
}

int main()
{
    for (int count:{10000,100000,1000000}) CHECK(run(count)==0);
    return 0;
}
