#include "SceneBatch_p.h"
#include "SceneShaders_p.h"
#include <vsg/all.h>
#include <cmath>

namespace ZKRender
{
namespace
{
using V = QVector3D;

struct Mesh
{
    std::vector<vsg::vec3> positions;
    std::vector<vsg::vec4> colors;
    QColor color;

    void triangle(V a, V b, V c)
    {
        const V n = V::normal(b-a, c-a);
        const float light = 0.48f + 0.52f * std::abs(V::dotProduct(n, V(0.36f,-0.48f,0.8f)));
        for (auto p : {a,b,c}) {
            positions.emplace_back(p.x(), p.y(), p.z());
            colors.emplace_back(light * color.redF(), light * color.greenF(), light * color.blueF(), 1.f);
        }
    }

    void quad(V a, V b, V c, V d)
    {
        triangle(a,b,c);
        triangle(a,c,d);
    }

    // Oriented prism, with half axes x,y,z.
    void prism(V p, V x, V y, V z)
    {
        for (int i = 0; i < 3; ++i) {
            quad(p+z-x-y,p+z+x-y,p+z+x+y,p+z-x+y);
            quad(p-z-x-y,p-z-x+y,p-z+x+y,p-z+x-y);
            std::swap(x,y);
            std::swap(y,z);
        }
    }

    void append(const SceneObject& o, bool selected)
    {
        color = selected ? QColor(255,191,12) : o.color;
        const V p = o.vertices.front();
        const float r = o.radius;
        switch (o.primitive) {
        case Primitive::Point: {
            const V ring[] = {{r,0,0},{0,r,0},{-r,0,0},{0,-r,0}};
            for (int i = 0; i < 4; ++i) {
                triangle(p+ring[i],p+ring[(i+1)%4],p+V(0,0,r));
                triangle(p+ring[(i+1)%4],p+ring[i],p-V(0,0,r));
            }
            break;
        }
        case Primitive::Polyline:
            for (qsizetype i = 1; i < o.vertices.size(); ++i) {
                const V a = o.vertices[i-1], b = o.vertices[i], axis = (b-a).normalized();
                const V x = V::normal(axis, std::abs(axis.z()) < .9f ? V(0,0,1) : V(1,0,0));
                prism((a+b)*.5f,x*r,V::crossProduct(axis,x)*r,(b-a)*.5f);
            }
            break;
        case Primitive::TriangleMesh:
            for (qsizetype i = 0; i < o.indices.size(); i += 3)
                triangle(o.vertices[o.indices[i]],o.vertices[o.indices[i+1]],o.vertices[o.indices[i+2]]);
            break;
        case Primitive::Box:
            prism(p,V(o.size.x()/2,0,0),V(0,o.size.y()/2,0),V(0,0,o.size.z()/2));
            break;
        case Primitive::Cylinder: {
            const V z(0,0,o.size.z()/2);
            V a(r,0,0);
            for (int i = 1; i <= 24; ++i) {
                const float t = i * 6.283185307f / 24;
                const V b = i == 24 ? V(r,0,0) : V(r*std::cos(t),r*std::sin(t),0);
                quad(p+a-z,p+b-z,p+b+z,p+a+z);
                triangle(p+z,p+a+z,p+b+z);
                triangle(p-z,p+b-z,p+a-z);
                a = b;
            }
            break;
        }
        }
    }
};

template<class T>
auto arrayOf(const std::vector<T>& data)
{
    auto array = vsg::Array<T>::create(static_cast<uint32_t>(data.size()));
    std::copy(data.begin(), data.end(), array->begin());
    return array;
}
}

static SceneBatch buildRange(const SceneModel& model, const SceneLayers& layers,
                             const vsg::StateGroup* previous, const QSet<QString>* subset, bool tint)
{
    SceneBatch result;
    result.revision = model.revision();
    Mesh mesh;
    auto append = [&](const SceneObject& o) {
        if (!o.visible || !model.layerVisible(o.layer) || !layers.visible(o.layer)) return;
        mesh.append(o,tint && o.id==model.selectedId());
        if (mesh.positions.size() > UINT32_MAX) throw vsg::Exception{"Scene vertex limit exceeded"};
        result.ends.emplace(static_cast<uint32_t>(mesh.positions.size()), o.id);
    };
    if (subset) {
        auto ids = subset->values();
        std::sort(ids.begin(),ids.end());
        for (const auto& id : ids) append(*model.objects().constFind(id));
    } else {
        for (const auto& o : model.objects()) append(o);
    }
    if (result.ends.empty()) return result;

    result.node = vsg::StateGroup::create();
    if (previous) {
        result.node->stateCommands = previous->stateCommands;
        result.node->prototypeArrayState = previous->prototypeArrayState;
    } else {
        auto layout = vsg::PipelineLayout::create(vsg::DescriptorSetLayouts{},
            vsg::PushConstantRanges{{VK_SHADER_STAGE_VERTEX_BIT, 0, 128}});
        vsg::ShaderStages shaders{
            vsg::ShaderStage::create(VK_SHADER_STAGE_VERTEX_BIT, "main", Shaders::vert),
            vsg::ShaderStage::create(VK_SHADER_STAGE_FRAGMENT_BIT, "main", Shaders::frag)};
        auto input = vsg::VertexInputState::create();
        input->vertexBindingDescriptions = {{0,sizeof(vsg::vec3),VK_VERTEX_INPUT_RATE_VERTEX},
                                            {1,sizeof(vsg::vec4),VK_VERTEX_INPUT_RATE_VERTEX}};
        input->vertexAttributeDescriptions = {{0,0,VK_FORMAT_R32G32B32_SFLOAT,0},
                                              {1,1,VK_FORMAT_R32G32B32A32_SFLOAT,0}};
        auto raster = vsg::RasterizationState::create();
        raster->cullMode = VK_CULL_MODE_NONE;
        vsg::GraphicsPipelineStates states{input, vsg::InputAssemblyState::create(), raster,
            vsg::MultisampleState::create(), vsg::DepthStencilState::create(), vsg::ColorBlendState::create()};
        auto pipeline = vsg::GraphicsPipeline::create(layout.get(), shaders, states);
        result.node->add(vsg::BindGraphicsPipeline::create(pipeline));
    }
    auto draw = vsg::VertexDraw::create();
    draw->vertexCount = result.ends.rbegin()->first;
    draw->instanceCount = 1;
    draw->assignArrays({arrayOf(mesh.positions), arrayOf(mesh.colors)});
    result.node->addChild(draw);
    return result;
}

SceneBatch buildBatch(const SceneModel& model, const SceneLayers& layers, const vsg::StateGroup* previous)
{
    return buildRange(model,layers,previous,nullptr,true);
}

static void closest(const SceneBatch& batch, vsg::LineSegmentIntersector& ray, QString& id, double& nearest)
{
    if (!batch.node) return;
    ray.intersections.clear();
    batch.node->accept(ray);
    for (const auto& hit : ray.intersections) {
        if (hit->ratio > nearest || hit->indexRatios.empty()) continue;
        auto it = batch.ends.upper_bound(hit->indexRatios.front().index);
        if (it == batch.ends.end() || (nearest==hit->ratio && it->second>=id)) continue;
        nearest = hit->ratio;
        id = it->second;
    }
}

QString SceneBatch::pick(vsg::LineSegmentIntersector& ray) const
{
    QString id;
    double distance = 2;
    closest(*this,ray,id,distance);
    return id;
}

QString ChunkScene::pick(vsg::LineSegmentIntersector& ray) const
{
    QString id;
    double distance = 2;
    for (const auto& block : blocks) closest(*block.batch,ray,id,distance);
    return id;
}

bool ChunkScene::sync(const SceneModel& model, const SceneLayers& layers, const Prepare& prepare)
{
    ChunkScene next;
    next.revision = model.revision();
    auto uploads = vsg::Group::create();
    vsg::ref_ptr<vsg::StateGroup> pipeline;
    for (const auto& b : std::as_const(blocks)) {
        if (b.batch->node) { pipeline = b.batch->node; break; }
    }
    const auto& grid = model.grid();
    for (auto it=grid.cells.cbegin(); it!=grid.cells.cend(); ++it) {
        auto layer = std::get<0>(it.key());
        if (!layers.visible(layer) || !model.layerVisible(layer)) continue;
        const auto old = blocks.constFind(it.key());
        if (old!=blocks.cend() && old->version==it->version) {
            next.blocks.insert(it.key(),*old);
            ++next.reused;
            continue;
        }
        auto batch = std::make_shared<SceneBatch>(buildRange(model,layers,pipeline.get(),&it->ids,false));
        if (batch->node) {
            uploads->addChild(batch->node);
            pipeline = batch->node;
        }
        next.blocks.insert(it.key(),Entry{it->version,batch});
        ++next.rebuilt;
    }

    const auto id = model.selectedId();
    const auto owner = grid.locations.constFind(id);
    if (owner!=grid.locations.cend() && next.blocks.contains(owner.value())) {
        next.selected = id;
        auto old = blocks.constFind(owner.value());
        if (selected==id && old!=blocks.cend() && old->version==grid.cells.value(owner.value()).version) {
            next.highlight = highlight;
        } else {
            QSet<QString> one{id};
            next.highlight = buildRange(model,layers,pipeline.get(),&one,true).node;
            if (next.highlight) uploads->addChild(next.highlight);
        }
    }

    // Draw the tint first. Equal depth fails the base pipeline's strict reverse-Z
    // comparison, while genuinely closer geometry still occludes the selection.
    if (!next.blocks.isEmpty()) {
        next.root = vsg::Group::create();
        if (next.highlight) next.root->addChild(next.highlight);
        for (const auto& block : std::as_const(next.blocks))
            if (block.batch->node) next.root->addChild(block.batch->node);
    }
    if (prepare && !prepare(uploads)) return false;
    *this = std::move(next);
    return true;
}
}
