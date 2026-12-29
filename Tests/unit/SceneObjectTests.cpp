#include "SceneBatch_p.h"
#include "IRenderViewService.h"
#include "ZKRender.h"
#include <vsg/all.h>
#include <QElapsedTimer>
#include <cstdio>

#define CHECK(x) do { if (!(x)) { std::fprintf(stderr, "failed at %d: %s\n", __LINE__, #x); return 1; } } while (false)
using namespace ZKRender;

static QString hit(const SceneBatch& batch, double x)
{
    auto ray = vsg::LineSegmentIntersector::create(vsg::dvec3(x,0,10), vsg::dvec3(x,0,-10));
    return batch.pick(*ray);
}

static int deviceTest(const SceneBatch& batch, SceneModel& model, const SceneLayers& layers)
{
    auto instance = vsg::Instance::create(vsg::Names{}, vsg::Names{});
    auto [gpu, family] = instance->getPhysicalDeviceAndQueueFamily(VK_QUEUE_GRAPHICS_BIT);
    CHECK(gpu && family >= 0);
    auto device = vsg::Device::create(gpu.get(), vsg::QueueSettings{{family,{1.f}}}, vsg::Names{}, vsg::Names{});
    auto traversal = vsg::CompileTraversal::create(device);
    auto& context = traversal->contexts.front();
    context->renderPass = vsg::createRenderPass(device.get(), VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_D32_SFLOAT);
    context->defaultPipelineStates.emplace_back(vsg::ViewportState::create(VkExtent2D{320,240}));
    traversal->compile(batch.node);
    auto* bind = batch.node->stateCommands.front()->cast<vsg::BindGraphicsPipeline>();
    CHECK(bind && bind->pipeline && bind->pipeline->validated_vk(context->viewID));
    auto* draw = batch.node->children.front()->cast<vsg::VertexDraw>();
    CHECK(draw && draw->arrays.size() == 2);
    for (const auto& array : draw->arrays) CHECK(array->buffer && array->buffer->vk(device->deviceID));
    ChunkScene chunks;
    size_t uploaded=0;
    auto prepare = [&](vsg::ref_ptr<vsg::Group> uploads) {
        uploaded = uploads->children.size();
        if (uploaded) traversal->compile(uploads);
        return true;
    };
    CHECK(chunks.sync(model,layers,prepare) && uploaded>1);
    const auto key=model.grid().locations.value("box");
    const auto original=chunks.blocks.value(key).batch;
    CHECK(model.select("box") && chunks.sync(model,layers,prepare));
    CHECK(chunks.highlight && chunks.rebuilt==0 && uploaded==1 && chunks.blocks.value(key).batch==original);
    CHECK(model.select({}) && chunks.sync(model,layers,prepare) && uploaded==0);
    auto object=model.objects().value("box");
    object.color=QColor("#36142b");
    CHECK(model.update(object) && chunks.sync(model,layers,prepare));
    CHECK(uploaded==1 && chunks.rebuilt==1 && chunks.blocks.value(key).batch!=original);
    const auto revised = chunks.blocks.value(key).batch;
    if (chunks.instancing) {
        auto commands = [](const auto& block) {
            return block->graph->children.front()->template cast<vsg::StateGroup>()
                ->children.front()->template cast<vsg::Commands>();
        };
        auto* before = commands(original);
        auto* after = commands(revised);
        CHECK(before && after && after->children.size()==2);
        CHECK(before->children.front()==after->children.front());
        CHECK(before->children.back()!=after->children.back());
        auto* geometry = after->children.front()->cast<vsg::BindVertexBuffers>();
        auto* streams = after->children.back()->cast<vsg::VertexDraw>();
        CHECK(geometry && geometry->arrays.size()==2);
        CHECK(streams && streams->firstBinding==2 && streams->arrays.size()==4);
        for (const auto& array : geometry->arrays) CHECK(array->buffer && array->buffer->vk(device->deviceID));
        for (const auto& array : streams->arrays) CHECK(array->buffer && array->buffer->vk(device->deviceID));
    } else {
        auto* draw2 = revised->node->children.front()->cast<vsg::VertexDraw>();
        CHECK(draw2 && draw2->arrays[1]->buffer && draw2->arrays[1]->buffer->vk(device->deviceID));
    }
    return 0;
}

int main(int argc, char** argv) try
{
    std::unique_ptr<IRenderViewService> service(createRenderViewService());
    auto& model = *service->scene();
    SceneLayers layers;
    SceneObject box, point, line, mesh, cylinder;
    box.id = "box";
    box.layer = SceneLayer::Buildings;
    box.primitive = Primitive::Box;
    box.vertices = {{0,0,0}};
    point.id = "point";
    point.vertices = {{1,0,0}};
    line.id = "line";
    line.primitive = Primitive::Polyline;
    line.vertices = {{2,-1,0},{2,1,0},{2,1,1}};
    mesh.id = "mesh";
    mesh.primitive = Primitive::TriangleMesh;
    mesh.vertices = {{-4,-2,-2},{4,-2,-2},{0,3,-2}};
    mesh.indices = {0,1,2};
    cylinder.id = "tank";
    cylinder.primitive = Primitive::Cylinder;
    cylinder.vertices = {{-1,0,0}};
    CHECK(!model.insertBatch({box,box}) && model.objects().isEmpty());
    auto invalid = mesh;
    invalid.indices[2] = 3;
    CHECK(!model.insertBatch({point,invalid}) && model.revision() == 0);
    invalid.indices[2] = 1;
    CHECK(!model.insertBatch({invalid}));
    invalid = line;
    invalid.vertices[1] = invalid.vertices[0];
    CHECK(!model.insertBatch({invalid}));
    invalid = box;
    invalid.size.setX(-1);
    CHECK(!model.insertBatch({invalid}));
    CHECK(model.insertBatch({box,point,line,mesh,cylinder}) && model.revision() == 1);
    CHECK(!model.insertBatch({point}) && !model.update(invalid));
    auto batch = buildBatch(model,layers);
    CHECK(batch.ends.size() == 5 && batch.ends.rbegin()->first == (12+8+24+1+96)*3);
    CHECK(hit(batch,0) == "box" && hit(batch,1.01) == "point" && hit(batch,2.01) == "line");
    CHECK(hit(batch,-1.01) == "tank" && hit(batch,-1.5) == "mesh" && hit(batch,8).isEmpty());
    auto camera = vsg::Camera::create(vsg::Perspective::create(45., 1.5, 0.1, 1000.),
        vsg::LookAt::create(vsg::dvec3(0,-10,6), vsg::dvec3(0,0,0), vsg::dvec3(0,0,1)),
        vsg::ViewportState::create(VkExtent2D{960,640}));
    auto center = vsg::LineSegmentIntersector::create(*camera,480,320);
    CHECK(batch.pick(*center) == "box");
    if (argc > 1 && QString::fromLatin1(argv[1]) == "--device") return deviceTest(batch,model,layers);
    CHECK(model.select("box") && !model.select("missing"));
    auto highlighted = buildBatch(model,layers,batch.node.get());
    auto colors = [](const auto& b) {
        return b.node->children.front()->template cast<vsg::VertexDraw>()->arrays[1]->data->template cast<vsg::vec4Array>();
    };
    CHECK(colors(batch) && colors(highlighted) && colors(batch)->at(0) != colors(highlighted)->at(0));
    CHECK(model.objects().value("box").color == box.color);
    {
        ChunkScene chunks;
        CHECK(model.setSelection({"box", "mesh", "box"}) && chunks.sync(model, layers));
        CHECK(chunks.highlight && chunks.selectedIds.size() == 2);
        CHECK(chunks.selectedBounds.valid() && chunks.selectedBounds.min.x <= -4 &&
              chunks.selectedBounds.max.x >= 4);
        CHECK(model.select("box") && chunks.sync(model, layers));
        CHECK(chunks.selectedIds.size() == 1 && chunks.selectedBounds.max.x < 1);
    }
    CHECK(layers.setVisible(box.layer,false) && hit(buildBatch(model,layers),0) == "mesh");
    CHECK(model.visible("box") && layers.setVisible(box.layer,true));
    CHECK(model.setLayerVisible(box.layer,false) && model.selectedId().isEmpty());
    CHECK(!model.select("box") && hit(buildBatch(model,layers),0) == "mesh");
    CHECK(model.setLayerVisible(box.layer,true) && model.select("box"));
    box.visible = false;
    CHECK(model.update(box) && model.selectedId().isEmpty() && !model.visible("box"));
    box.visible = true;
    box.vertices[0].setX(5);
    CHECK(model.update(box) && hit(buildBatch(model,layers),5) == "box");
    CHECK(model.select("box") && model.remove("box") && model.selectedId().isEmpty());
    CHECK(!model.remove("box") && !model.update(box));
    CHECK(model.setLayerVisible(box.layer,false));
    model.clear();
    CHECK(model.objects().isEmpty() && model.layerVisible(box.layer) && !buildBatch(model,layers).node);
    QVector<SceneObject> data;
    for (int i = 0; i < 1000; ++i) {
        box.id = QString::number(i);
        box.vertices[0].setX(float(i*2));
        data.append(box);
    }
    QElapsedTimer timer;
    timer.start();
    for (int round = 0; round < 20; ++round) {
        CHECK(model.insertBatch(data));
        auto current = buildBatch(model,layers);
        CHECK(current.ends.size() == 1000 && hit(current,1998) == "999");
        model.clear();
        CHECK(model.objects().isEmpty());
    }
    std::printf("20 cycles x 1000 boxes, CPU insert + build + pick + clear: %lld ms\n",
                static_cast<long long>(timer.elapsed()));
    return 0;
}
catch (const vsg::Exception& e)
{
    std::fprintf(stderr, "VSG error %d: %s\n", e.result, e.message.c_str());
    return 1;
}
