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
    bool normals = false;
    QQuaternion rotation;
    V pivot;

    void triangle(V a, V b, V c)
    {
        if (!rotation.isIdentity()) {
            for (auto* v : {&a,&b,&c}) *v = pivot + rotation.rotatedVector(*v-pivot);
        }
        const V n = V::normal(b-a, c-a);
        const float light = 0.48f + 0.52f * std::abs(V::dotProduct(n, V(0.36f,-0.48f,0.8f)));
        for (auto p : {a,b,c}) {
            positions.emplace_back(p.x(), p.y(), p.z());
            if (normals) colors.emplace_back(n.x(),n.y(),n.z(),0.f);
            else colors.emplace_back(light * color.redF(), light * color.greenF(), light * color.blueF(), 1.f);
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
        pivot = p;
        rotation = o.rotation;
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

static vsg::ref_ptr<vsg::BindGraphicsPipeline> makePipeline(bool instanced)
{
    auto layout = vsg::PipelineLayout::create(vsg::DescriptorSetLayouts{},
        vsg::PushConstantRanges{{VK_SHADER_STAGE_VERTEX_BIT, 0, 128}});
    vsg::ShaderStages shaders{
        vsg::ShaderStage::create(VK_SHADER_STAGE_VERTEX_BIT, "main", instanced ? Shaders::instance : Shaders::vert),
        vsg::ShaderStage::create(VK_SHADER_STAGE_FRAGMENT_BIT, "main", Shaders::frag)};
    auto input = vsg::VertexInputState::create();
    input->vertexBindingDescriptions = {{0,sizeof(vsg::vec3),VK_VERTEX_INPUT_RATE_VERTEX},
                                        {1,sizeof(vsg::vec4),VK_VERTEX_INPUT_RATE_VERTEX}};
    input->vertexAttributeDescriptions = {{0,0,VK_FORMAT_R32G32B32_SFLOAT,0},
                                          {1,1,VK_FORMAT_R32G32B32A32_SFLOAT,0}};
    if (instanced) {
        for (uint32_t binding=2;binding<=5;++binding) {
            const bool wide = binding>=4;
            input->vertexBindingDescriptions.push_back({binding,
                uint32_t(wide ? sizeof(vsg::vec4) : sizeof(vsg::vec3)),VK_VERTEX_INPUT_RATE_INSTANCE});
            input->vertexAttributeDescriptions.push_back({binding,binding,
                wide ? VK_FORMAT_R32G32B32A32_SFLOAT : VK_FORMAT_R32G32B32_SFLOAT,0});
        }
    }
    auto raster = vsg::RasterizationState::create();
    raster->cullMode = VK_CULL_MODE_NONE;
    vsg::GraphicsPipelineStates states{input, vsg::InputAssemblyState::create(), raster,
        vsg::MultisampleState::create(), vsg::DepthStencilState::create(), vsg::ColorBlendState::create()};
    auto pipeline = vsg::GraphicsPipeline::create(layout.get(), shaders, states);
    return vsg::BindGraphicsPipeline::create(pipeline);
}

// Immutable per-view template bindings are separate from each block's streams.
// Replacing a VertexDraw therefore never rebinds an in-flight template buffer.
struct InstanceLibrary
{
    struct Shape {
        vsg::ref_ptr<vsg::vec3Array> positions;
        vsg::ref_ptr<vsg::BindVertexBuffers> binding;
    };
    std::map<Primitive,Shape> shapes;
    vsg::ref_ptr<vsg::BindGraphicsPipeline> pipeline;

    const Shape& get(Primitive primitive)
    {
        auto& shape = shapes[primitive];
        if (!shape.binding) {
            SceneObject unit;
            unit.primitive = primitive;
            unit.vertices = {{0,0,0}};
            unit.radius = 1;
            unit.color = Qt::white;
            Mesh mesh;
            mesh.normals = true;
            mesh.append(unit,false);
            shape.positions = arrayOf(mesh.positions);
            shape.binding = vsg::BindVertexBuffers::create(0,
                vsg::DataList{shape.positions,arrayOf(mesh.colors)});
        }
        return shape;
    }
};

struct InstanceSet
{
    struct Stream {
        QStringList ids;
        vsg::ref_ptr<vsg::vec3Array> positions, centers, scales;
        vsg::ref_ptr<vsg::vec4Array> rotations;
    };
    std::map<Primitive,Stream> streams;
};

static void addInstances(SceneBatch& batch, InstanceLibrary& library,
                         const std::map<Primitive,std::vector<const SceneObject*>>& groups,
                         bool tint)
{
    if (groups.empty()) return;
    if (!library.pipeline) library.pipeline = makePipeline(true);
    auto state = vsg::StateGroup::create();
    state->add(library.pipeline);
    batch.instances = std::make_shared<InstanceSet>();
    for (const auto& [kind, objects] : groups) {
        const auto& shape = library.get(kind);
        auto& stream = batch.instances->streams[kind];
        stream.positions = shape.positions;
        const auto n = static_cast<uint32_t>(objects.size());
        stream.centers = vsg::vec3Array::create(n);
        stream.scales = vsg::vec3Array::create(n);
        stream.rotations = vsg::vec4Array::create(n);
        auto colors = vsg::vec4Array::create(n);
        stream.ids.reserve(n);
        for (uint32_t i=0; i<n; ++i) {
            const auto& o = *objects[i];
            stream.ids.append(o.id);
            const auto q = o.rotation;
            stream.rotations->at(i) = vsg::vec4(q.x(),q.y(),q.z(),q.scalar());
            const auto p = o.vertices.front();
            stream.centers->at(i) = vsg::vec3(p.x(),p.y(),p.z());
            stream.scales->at(i) = kind==Primitive::Box ?
                vsg::vec3(o.size.x(),o.size.y(),o.size.z()) :
                vsg::vec3(o.radius,o.radius,kind==Primitive::Point ? o.radius : o.size.z());
            const auto color = tint ? QColor(255,191,12) : o.color;
            colors->at(i) = vsg::vec4(color.redF(),color.greenF(),color.blueF(),1.f);
        }
        auto draw = vsg::VertexDraw::create();
        draw->firstBinding = 2;
        draw->vertexCount = static_cast<uint32_t>(shape.positions->size());
        draw->instanceCount = n;
        draw->assignArrays({stream.centers,stream.scales,colors,stream.rotations});
        auto commands = vsg::Commands::create();
        commands->addChild(shape.binding);
        commands->addChild(draw);
        state->addChild(commands);
    }
    batch.graph = vsg::Group::create();
    batch.graph->addChild(state);
}

static void closestInstance(const InstanceSet& set, vsg::LineSegmentIntersector& ray,
                            QString& id, double& nearest)
{
    // VSG's non-indexed intersector cannot infer the custom shader transform.
    // Expand just the candidates into a CPU-only draw, keeping the same triangles.
    std::vector<vsg::vec3> vertices;
    std::map<uint32_t,QString> ends;
    for (const auto& entry : set.streams) {
        const auto& stream = entry.second;
        for (uint32_t i=0; i<stream.centers->size(); ++i) {
            const auto p = stream.centers->at(i);
            const auto s = stream.scales->at(i);
            if (!ray.intersects(vsg::dsphere(vsg::dvec3(p),vsg::length(vsg::dvec3(s))))) continue;
            const auto q = stream.rotations->at(i);
            const QQuaternion rotation(q.w,q.x,q.y,q.z);
            for (const auto& v : *stream.positions) {
                const V offset(v.x*s.x,v.y*s.y,v.z*s.z);
                const V d = rotation.isIdentity() ? offset : rotation.rotatedVector(offset);
                vertices.emplace_back(p.x+d.x(),p.y+d.y(),p.z+d.z());
            }
            ends.emplace(static_cast<uint32_t>(vertices.size()),stream.ids.at(i));
        }
    }
    if (vertices.empty()) return;
    auto draw = vsg::VertexDraw::create();
    draw->vertexCount = static_cast<uint32_t>(vertices.size());
    draw->instanceCount = 1;
    draw->assignArrays({arrayOf(vertices)});
    ray.intersections.clear();
    draw->accept(ray);
    for (const auto& hit : ray.intersections) {
        if (hit->ratio>nearest || hit->indexRatios.empty()) continue;
        auto it = ends.upper_bound(hit->indexRatios.front().index);
        if (it==ends.end() || (hit->ratio==nearest && it->second>=id)) continue;
        nearest = hit->ratio;
        id = it->second;
    }
    ray.intersections.clear();
}

GeometryStats ChunkScene::stats(bool changedOnly) const
{
    GeometryStats result;
    for (const auto& block : blocks) {
        const auto& batch = *block.batch;
        if (changedOnly && !changed.contains(&batch)) continue;
        if (!batch.ends.empty()) {
            const auto n = batch.ends.rbegin()->first;
            result.ordinaryBytes += quint64(n)*(sizeof(vsg::vec3)+sizeof(vsg::vec4));
            result.vertices += n;
            ++result.draws;
        }
        if (batch.instances) for (const auto& entry : batch.instances->streams) {
            const auto& stream = entry.second;
            result.instances += stream.ids.size();
            result.vertices += stream.positions->size()*stream.ids.size();
            ++result.draws;
        }
    }
    result.instanceBytes = result.instances*(2*sizeof(vsg::vec3)+2*sizeof(vsg::vec4));
    if (library && !changedOnly) for (const auto& entry : library->shapes)
        result.templateBytes += entry.second.positions->size()*(sizeof(vsg::vec3)+sizeof(vsg::vec4));
    return result;
}

// Count live backing objects once per viewport, even for templates referenced
// by hundreds of draws. Do not attribute the entire pool to scene geometry.
BufferStats ChunkScene::bufferStats(uint32_t deviceID) const
{
    struct Counter : vsg::ConstVisitor {
        uint32_t device = 0;
        BufferStats totals;
        QSet<const vsg::BufferInfo*> ranges, reservations;
        QSet<const vsg::Buffer*> buffers;
        QSet<const vsg::DeviceMemory*> allocations;
        void count(const vsg::BufferInfoList& arrays)
        {
            for (const auto& info : arrays) {
                auto* buffer = info->buffer.get();
                if (!buffer || device>=buffer->sizeVulkanData() || !buffer->vk(device) ||
                    !buffer->getDeviceMemory(device)) {
                    ++totals.missing;
                    continue;
                }
                if (ranges.contains(info.get())) continue;
                ranges.insert(info.get());
                totals.ranges += info->range;
                auto* parent = info->parent ? info->parent.get() : info.get();
                if (!reservations.contains(parent)) {
                    reservations.insert(parent);
                    totals.reserved += parent->range;
                }
                if (buffers.contains(buffer)) continue;
                buffers.insert(buffer);
                totals.buffers += buffer->size;
                auto* memory = buffer->getDeviceMemory(device);
                if (!allocations.contains(memory)) {
                    allocations.insert(memory);
                    totals.allocations += memory->totalMemorySize();
                }
            }
        }
        void apply(const vsg::Object& object) override { object.traverse(*this); }
        void apply(const vsg::VertexDraw& draw) override { count(draw.arrays); }
        void apply(const vsg::BindVertexBuffers& bind) override { count(bind.arrays); }
    } counter;
    counter.device = deviceID;
    if (root) root->accept(counter);
    return counter.totals;
}

using OrderedObjects = std::vector<const SceneObject*>;

static SceneBatch buildRange(const SceneModel& model, const SceneLayers& layers,
                             const vsg::StateGroup* previous, const QSet<QString>* subset, bool tint,
                             InstanceLibrary* library = nullptr, const OrderedObjects* ordered = nullptr)
{
    SceneBatch result;
    result.revision = model.revision();
    Mesh mesh;
    std::map<Primitive,std::vector<const SceneObject*>> groups;
    auto append = [&](const SceneObject& o) {
        if (!o.visible || !model.layerVisible(o.layer) || !layers.visible(o.layer)) return;
        if (library && (o.primitive==Primitive::Box || o.primitive==Primitive::Cylinder ||
                        o.primitive==Primitive::Point)) {
            groups[o.primitive].push_back(&o);
            return;
        }
        mesh.append(o,tint && o.id==model.selectedId());
        if (mesh.positions.size() > UINT32_MAX) throw vsg::Exception{"Scene vertex limit exceeded"};
        result.ends.emplace(static_cast<uint32_t>(mesh.positions.size()), o.id);
    };
    if (ordered) {
        for (auto* object : *ordered) append(*object);
    } else if (subset) {
        auto ids = subset->values();
        std::sort(ids.begin(),ids.end());
        for (const auto& id : ids) append(*model.objects().constFind(id));
    } else {
        for (const auto& o : model.objects()) append(o);
    }
    if (library) addInstances(result,*library,groups,tint);
    if (result.ends.empty()) return result;

    result.node = vsg::StateGroup::create();
    if (previous) {
        result.node->stateCommands = previous->stateCommands;
        result.node->prototypeArrayState = previous->prototypeArrayState;
    } else {
        result.node->add(makePipeline(false));
    }
    auto draw = vsg::VertexDraw::create();
    draw->vertexCount = result.ends.rbegin()->first;
    draw->instanceCount = 1;
    draw->assignArrays({arrayOf(mesh.positions), arrayOf(mesh.colors)});
    result.node->addChild(draw);
    if (result.graph) result.graph->addChild(result.node);
    else result.graph = result.node;
    return result;
}

SceneBatch buildBatch(const SceneModel& model, const SceneLayers& layers, const vsg::StateGroup* previous)
{
    return buildRange(model,layers,previous,nullptr,true);
}

static void closest(const SceneBatch& batch, vsg::LineSegmentIntersector& ray, QString& id, double& nearest)
{
    if (batch.instances) closestInstance(*batch.instances,ray,id,nearest);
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
    next.instancing = instancing;
    next.orderedBuild = orderedBuild;
    if (instancing) next.library = library ? std::make_shared<InstanceLibrary>(*library)
                                           : std::make_shared<InstanceLibrary>();
    const bool compatible = bool(library)==instancing;
    next.revision = model.revision();
    auto uploads = vsg::Group::create();
    vsg::ref_ptr<vsg::StateGroup> pipeline;
    for (const auto& b : std::as_const(blocks)) {
        if (b.batch->node) { pipeline = b.batch->node; break; }
    }
    const auto& grid = model.grid();
    // The model map already iterates in stable ID order. Distribute pointers
    // only during initial construction, never on the single-edit path.
    std::map<SceneGrid::Key,OrderedObjects> ordered;
    if (orderedBuild && instancing && blocks.isEmpty() && model.objects().size()>=1000) {
        for (auto it=grid.cells.cbegin(); it!=grid.cells.cend(); ++it)
            ordered[it.key()].reserve(it->ids.size());
        for (const auto& object : model.objects())
            ordered.at(*grid.locations.constFind(object.id)).push_back(&object);
    }
    for (auto it=grid.cells.cbegin(); it!=grid.cells.cend(); ++it) {
        auto layer = std::get<0>(it.key());
        if (!layers.visible(layer) || !model.layerVisible(layer)) continue;
        const auto old = blocks.constFind(it.key());
        if (compatible && old!=blocks.cend() && old->version==it->version) {
            next.blocks.insert(it.key(),*old);
            ++next.reused;
            continue;
        }
        auto batch = std::make_shared<SceneBatch>(buildRange(model,layers,pipeline.get(),&it->ids,false,next.library.get(),
            ordered.empty() ? nullptr : &ordered.at(it.key())));
        if (batch->graph) uploads->addChild(batch->graph);
        if (batch->node) pipeline = batch->node;
        next.changed.insert(batch.get());
        next.blocks.insert(it.key(),Entry{it->version,batch});
        ++next.rebuilt;
    }

    const auto id = model.selectedId();
    const auto owner = grid.locations.constFind(id);
    if (owner!=grid.locations.cend() && next.blocks.contains(owner.value())) {
        next.selected = id;
        auto old = blocks.constFind(owner.value());
        if (compatible && selected==id && old!=blocks.cend() && old->version==grid.cells.value(owner.value()).version) {
            next.highlight = highlight;
        } else {
            QSet<QString> one{id};
            next.highlight = buildRange(model,layers,pipeline.get(),&one,true,next.library.get()).graph;
            if (next.highlight) uploads->addChild(next.highlight);
        }
    }

    // Draw the tint first. Equal depth fails the base pipeline's strict reverse-Z
    // comparison, while genuinely closer geometry still occludes the selection.
    if (!next.blocks.isEmpty()) {
        next.root = vsg::Group::create();
        if (next.highlight) next.root->addChild(next.highlight);
        for (const auto& block : std::as_const(next.blocks))
            if (block.batch->graph) next.root->addChild(block.batch->graph);
    }
    if (prepare && !prepare(uploads)) return false;
    *this = std::move(next);
    return true;
}
}
