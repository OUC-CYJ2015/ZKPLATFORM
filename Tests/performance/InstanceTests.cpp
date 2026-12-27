#include "SceneBatch_p.h"
#include "BenchmarkScene.h"
#include <QElapsedTimer>
#include <cstdio>

using namespace ZKRender;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

static QString pick(const ChunkScene& chunks, double x, double y)
{
    auto ray = vsg::LineSegmentIntersector::create(vsg::dvec3(x,y,5),vsg::dvec3(x,y,-5));
    return chunks.pick(*ray);
}

int main()
{
    SceneModel model;
    SceneLayers layers;
    ChunkScene chunks;
    chunks.instancing = true;
    SceneObject panel;
    panel.id="panel";
    panel.primitive=Primitive::Box;
    panel.vertices={{0,0,0}};
    panel.size={2,.2f,.1f};
    CHECK(model.insertBatch({panel}) && chunks.sync(model,layers));
    CHECK(pick(chunks,.8,0)=="panel" && pick(chunks,0,.8).isEmpty());
    panel.rotation=QQuaternion::fromAxisAndAngle(0,0,1,90);
    CHECK(model.update(panel) && chunks.sync(model,layers) && chunks.rebuilt==1);
    CHECK(pick(chunks,.8,0).isEmpty() && pick(chunks,0,.8)=="panel");
    panel.rotation=QQuaternion(0,0,0,0);
    CHECK(!model.update(panel));
    model.clear();
    const auto data = Benchmark::generate(1000,true);
    CHECK(model.insertBatch(data) && chunks.sync(model,layers));
    CHECK(chunks.stats().instances==800 && chunks.stats().ordinaryBytes>0);
    ChunkScene plain;
    plain.instancing = false;
    CHECK(plain.sync(model,layers) && !plain.stats().instances);
    for (const auto& o : data) {
        const auto p = o.vertices.front();
        CHECK(pick(chunks,p.x(),p.y())==pick(plain,p.x(),p.y()));
    }
    CHECK(pick(chunks,0,0)=="0" && pick(chunks,10,10).isEmpty());
    const auto previous = chunks.root;
    auto top = data[0];
    top.id = "front";
    top.vertices[0].setZ(1);
    CHECK(model.insertBatch({top}));
    CHECK(!chunks.sync(model,layers,[](auto){ return false; }));
    CHECK(chunks.root==previous && pick(chunks,0,0)=="0");
    CHECK(chunks.sync(model,layers) && pick(chunks,0,0)=="front");
    CHECK(model.select("front") && chunks.sync(model,layers));
    CHECK(chunks.highlight && chunks.rebuilt==0 && !chunks.stats(true).payload());
    top.visible = false;
    CHECK(model.update(top) && chunks.sync(model,layers));
    CHECK(!chunks.highlight && pick(chunks,0,0)=="0");
    CHECK(model.remove("front") && chunks.sync(model,layers));
    chunks.instancing = false;
    CHECK(chunks.sync(model,layers) && !chunks.stats().instances && pick(chunks,0,0)=="0");
    for (bool mixed : {false,true}) {
        CHECK(model.replaceAll(Benchmark::generate(100000,mixed),{}));
        quint64 reference = 0;
        for (bool enabled : {false,true}) {
            ChunkScene scene;
            scene.instancing = enabled;
            scene.orderedBuild = true;
            QElapsedTimer t;
            t.start();
            CHECK(scene.sync(model,layers));
            const double build = t.nsecsElapsed()/1.e6;
            const auto stats = scene.stats();
            if (!enabled) reference = stats.payload();
            else {
                ChunkScene legacy;
                legacy.instancing = true;
                legacy.orderedBuild = false;
                t.restart();
                CHECK(legacy.sync(model,layers));
                const double legacyMs = t.nsecsElapsed()/1.e6;
                CHECK(legacy.stats().payload()==stats.payload() && legacy.stats().draws==stats.draws);
                CHECK(pick(legacy,0,0)=="0");
                std::printf("mixed=%d oldInstancedMs=%.3f orderedMs=%.3f\n",int(mixed),legacyMs,build);
                CHECK(stats.instances==(mixed ? 80000 : 100000));
                CHECK(stats.payload()<reference);
                if (!mixed) CHECK(stats.payload()*5<reference && stats.draws==quint64(scene.blocks.size()));
            }
            auto edit = model.objects().value("0");
            edit.color = enabled ? Qt::red : Qt::green;
            t.start();
            CHECK(model.update(edit) && scene.sync(model,layers));
            const double elapsed = t.nsecsElapsed()/1.e6;
            CHECK(scene.rebuilt==1 && scene.stats(true).payload()<stats.payload());
            CHECK(pick(scene,0,0)=="0");
            std::printf("mixed=%d instances=%llu draws=%llu bytes=%llu editBytes=%llu buildMs=%.3f editMs=%.3f\n",
                        int(mixed),stats.instances,stats.draws,stats.payload(),scene.stats(true).payload(),build,elapsed);
        }
    }
    return 0;
}
