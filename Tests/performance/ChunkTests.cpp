#include "SceneBatch_p.h"
#include <cstdio>

using namespace ZKRender;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

static bool equivalent(const SceneModel& model, const SceneLayers& layers, const ChunkScene& chunks)
{
    auto full = buildBatch(model,layers);
    for (int i=-20; i<=40; ++i) {
        auto ray = vsg::LineSegmentIntersector::create(vsg::dvec3(i*.25,0,10),vsg::dvec3(i*.25,0,-10));
        const auto expected = full.pick(*ray);
        if (chunks.pick(*ray)!=expected) return false;
    }
    return true;
}

int main()
{
    SceneModel model;
    SceneLayers layers;
    SceneObject a,b,c,d;
    a.id="a"; a.primitive=Primitive::Box; a.vertices={{-4,0,0}};
    b=a; b.id="b"; b.vertices={{-4,0,2}};
    c=a; c.id="c"; c.vertices={{4,0,0}};
    d=a; d.id="d"; d.vertices={{2,0,0}};
    ChunkScene first,second;
    CHECK(model.insertBatch({a,b,c}) && first.sync(model,layers) && second.sync(model,layers));
    CHECK(first.rebuilt==2 && equivalent(model,layers,first));
    CHECK(first.visibleBounds().min.x < -4 && first.visibleBounds().max.x > 4);
    const auto& grid=model.grid();
    CHECK(grid.locations.size()==3 && grid.locations.value(a.id)==grid.locations.value(b.id));
    auto stable = first.blocks.value(grid.locations.value(c.id)).batch;
    CHECK(model.select("b") && first.sync(model,layers));
    CHECK(first.highlight && first.rebuilt==0 && first.reused==2);
    CHECK(first.selectedBounds.valid() && first.selectedBounds.min.z==1.5 && first.selectedBounds.max.z==2.5);
    auto ray=vsg::LineSegmentIntersector::create(vsg::dvec3(-4,0,10),vsg::dvec3(-4,0,-10));
    double ratio=0;
    CHECK(first.pick(*ray,nullptr,&ratio)=="b" && std::abs(ratio-.375)<1.e-6);
    CHECK(model.select("a") && first.sync(model,layers));
    CHECK(first.selected=="a" && first.rebuilt==0 && equivalent(model,layers,first));
    CHECK(model.select({}) && first.sync(model,layers) && !first.highlight && first.rebuilt==0);
    CHECK(!first.selectedBounds.valid());
    a.name="renamed";
    CHECK(model.applyPatch({a},{},{}) && first.sync(model,layers) && first.rebuilt==0);
    a.vertices[0].setX(1);
    CHECK(model.update(a));
    auto root=first.root;
    const auto revision=first.revision;
    CHECK(!first.sync(model,layers,[](auto){return false;}));
    CHECK(first.revision==revision && first.root==root);
    CHECK(first.sync(model,layers) && first.rebuilt==2 && first.reused==1);
    CHECK(first.blocks.value(grid.locations.value("c")).batch==stable && equivalent(model,layers,first));
    CHECK(model.remove("b") && model.insertBatch({d}));
    CHECK(first.sync(model,layers) && second.sync(model,layers));
    CHECK(equivalent(model,layers,second) && equivalent(model,layers,first));
    CHECK(first.rebuilt==1 && second.rebuilt==2 && first.revision==second.revision);
    CHECK(model.select("a") && first.sync(model,layers));
    a.visible=false;
    CHECK(model.update(a) && first.sync(model,layers) && !first.highlight && first.rebuilt==1);
    CHECK(equivalent(model,layers,first) && !first.selectedBounds.valid());
    CHECK(layers.setVisible(a.layer,false) && first.sync(model,layers) && !first.root);
    CHECK(!first.visibleBounds().valid());
    CHECK(layers.setVisible(a.layer,true) && first.sync(model,layers) && equivalent(model,layers,first));
    CHECK(model.setLayerVisible(a.layer,false) && first.sync(model,layers) && !first.root);
    CHECK(model.setLayerVisible(a.layer,true) && first.sync(model,layers));
    c.layer=SceneLayer::Buildings;
    CHECK(model.update(c) && first.sync(model,layers) && equivalent(model,layers,first));
    CHECK(!model.applyPatch({a},{a.id},{}) && model.revision()==first.revision);
    model.clear();
    CHECK(grid.cells.isEmpty() && grid.locations.isEmpty());
    CHECK(first.sync(model,layers) && !first.root && first.blocks.isEmpty());
    CHECK(model.insertBatch({b}) && first.sync(model,layers) && equivalent(model,layers,first));
    CHECK(first.visibleBounds().max.x < 0);
    return 0;
}
