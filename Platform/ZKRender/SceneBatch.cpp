#include "RectangleSelection_p.h"
#include "SceneTriangles_p.h"
#include "SceneBatch_p.h"
#include "PickBvh_p.h"
#include <mutex>
#include <algorithm>
#include <utility>
#include "SceneShaders_p.h"
#include <vsg/all.h>
#include <cmath>
#include <QPointer>
#include <QElapsedTimer>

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
    void triangle(V a, V b, V c)
    {
        const V n = V::normal(b-a, c-a);
        const float light = 0.48f + 0.52f * std::abs(V::dotProduct(n, V(0.36f,-0.48f,0.8f)));
        for (auto p : {a,b,c}) {
            positions.emplace_back(p.x(), p.y(), p.z());
            if (normals) colors.emplace_back(n.x(),n.y(),n.z(),0.f);
            else colors.emplace_back(light * color.redF(), light * color.greenF(), light * color.blueF(), light);
        }
    }

    void append(const SceneObject& o, bool selected, int sides = 24)
    {
        color = selected ? QColor(255,191,12) : o.color;
        visitTriangles(o,[this](V a,V b,V c) { triangle(a,b,c); },sides);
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

static vsg::ref_ptr<vsg::BindGraphicsPipeline> makePipeline(bool instanced, bool selected=false)
{
    auto layout = vsg::PipelineLayout::create(vsg::DescriptorSetLayouts{},
        vsg::PushConstantRanges{{VK_SHADER_STAGE_VERTEX_BIT, 0, 128}});
    vsg::ShaderStages shaders{
        vsg::ShaderStage::create(VK_SHADER_STAGE_VERTEX_BIT, "main", selected ?
            (instanced ? Shaders::selectedInstance : Shaders::selected) :
            (instanced ? Shaders::instance : Shaders::vert)),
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

// Immutable template bindings are separate from each block's streams.
// Replacing a VertexDraw therefore never rebinds an in-flight template buffer.
struct InstanceLibrary
{
    struct Shape {
        vsg::ref_ptr<vsg::vec3Array> positions;
        vsg::ref_ptr<vsg::BindVertexBuffers> binding;
        uint32_t coarseCount = 0;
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
            // Keep CPU picking on the original 24-sided template. Append
            // the 8-sided template once in the same GPU vertex binding.
            auto gpuPositions = shape.positions;
            if (primitive==Primitive::Cylinder) {
                mesh.append(unit,false,8);
                gpuPositions = arrayOf(mesh.positions);
                shape.coarseCount = uint32_t(gpuPositions->size()-shape.positions->size());
            }
            shape.binding = vsg::BindVertexBuffers::create(0,
                vsg::DataList{gpuPositions,arrayOf(mesh.colors)});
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
    vsg::ref_ptr<vsg::Commands> coarse;
    size_t cylinderSlot = 0;
    double maxRadius = 0.;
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
        if (shape.coarseCount && !tint) {
            auto low = vsg::VertexDraw::create();
            low->firstBinding = draw->firstBinding;
            low->firstVertex = draw->vertexCount;
            low->vertexCount = shape.coarseCount;
            low->instanceCount = n;
            low->arrays = draw->arrays;
            auto& set = *batch.instances;
            set.cylinderSlot = state->children.size();
            set.coarse = vsg::Commands::create();
            set.coarse->addChild(shape.binding);
            set.coarse->addChild(low);
            for (const auto* o : objects) set.maxRadius = (std::max)(set.maxRadius,double(o->radius));
        }
        state->addChild(commands);
    }
    batch.graph = vsg::Group::create();
    batch.graph->addChild(state);
}

static void appendCandidate(const InstanceSet::Stream& stream, uint32_t i,
                            vsg::LineSegmentIntersector& ray, std::vector<vsg::vec3>& vertices)
{
    const auto p = stream.centers->at(i);
    const auto s = stream.scales->at(i);
    if (!ray.intersects(vsg::dsphere(vsg::dvec3(p),vsg::length(vsg::dvec3(s))))) return;
    const auto q = stream.rotations->at(i);
    const QQuaternion rotation(q.w,q.x,q.y,q.z);
    for (const auto& v : *stream.positions) {
        const V offset(v.x*s.x,v.y*s.y,v.z*s.z);
        const V d = rotation.isIdentity() ? offset : rotation.rotatedVector(offset);
        vertices.emplace_back(p.x+d.x(),p.y+d.y(),p.z+d.z());
    }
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
            const auto before = vertices.size();
            appendCandidate(stream,i,ray,vertices);
            if (vertices.size()==before) continue;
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
        result.templateBytes += (entry.second.positions->size()+entry.second.coarseCount)*(sizeof(vsg::vec3)+sizeof(vsg::vec4));
    return result;
}

// Count live backing objects once per viewport, even for templates referenced
// by hundreds of draws. Do not attribute the entire pool to scene geometry.
BufferStats ChunkScene::bufferStats(uint32_t deviceID) const
{
    return uniqueBuffers(deviceID,{this});
}

BufferStats ChunkScene::uniqueBuffers(uint32_t deviceID, const QVector<const ChunkScene*>& scenes)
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
    for (auto* scene : scenes) if (scene->root) scene->root->accept(counter);
    return counter.totals;
}

using OrderedObjects = std::vector<const SceneObject*>;

static SceneBatch buildRange(const SceneModel& model, const SceneLayers& layers,
                             const vsg::StateGroup* previous, const QSet<QString>* subset, bool tint,
                             InstanceLibrary* library = nullptr, const OrderedObjects* ordered = nullptr,
                             const QHash<QString,int>* levels = nullptr)
{
    SceneBatch result;
    result.revision = model.revision();
    Mesh mesh;
    std::map<Primitive,std::vector<const SceneObject*>> groups;
    QSet<QString> selected;
    if (tint && !subset) {
        const auto& ids = model.selectedIds();
        selected = QSet<QString>(ids.cbegin(), ids.cend());
    }
    auto append = [&](const SceneObject& o) {
        if (!o.visible || !model.layerVisible(o.layer) || !layers.visible(o.layer)) return;
        ++result.objectCount;
        if (library && (o.primitive==Primitive::Box || o.primitive==Primitive::Cylinder ||
                        o.primitive==Primitive::Point)) {
            if (!tint || !ordered) { // Legacy ordered tint measures bounds separately.
                auto add=[&](const V& p) { result.exactBounds.add(vsg::dvec3(p.x(),p.y(),p.z())); };
                if (o.rotation.isIdentity()) {
                    const V half=o.primitive==Primitive::Box ? o.size*.5f :
                        V(o.radius,o.radius,o.primitive==Primitive::Point ? o.radius : o.size.z()*.5f);
                    add(o.vertices.front()-half);
                    add(o.vertices.front()+half);
                } else {
                    visitTriangles(o,[&](const V& a,const V& b,const V& c){ add(a); add(b); add(c); });
                }
            }
            groups[o.primitive].push_back(&o);
            return;
        }
        const bool highlighted=tint && (subset || selected.contains(o.id));
        const int n=levels && o.primitive==Primitive::Polyline ? levels->value(o.id) : 0;
        if (n) {
            auto curve=o;
            const auto v=o.attributes.value("_zkCurve").toList();
            curve.vertices.clear();
            const double sweep=v[5].toDouble();
            const int count=std::max(2,int(std::ceil(n*std::abs(sweep)/6.283185307179586)));
            for (int i=0;i<=count;++i) {
                const double t=v[4].toDouble()+sweep*i/count;
                const QVector3D point(float(v[0].toDouble()+v[3].toDouble()*std::cos(t)),
                                      float(v[1].toDouble()+v[3].toDouble()*std::sin(t)),float(v[2].toDouble()));
                if (curve.vertices.isEmpty() || point!=curve.vertices.back()) curve.vertices.append(point);
            }
            if (curve.vertices.size()>1) {
                curve.vertices.first()=o.vertices.first();
                curve.vertices.last()=o.vertices.last();
            }
            if (curve.vertices.size()>1) {
                mesh.append(curve,highlighted);
                if (!tint) result.curveGeometry.insert(curve.id,curve);
            } else mesh.append(o,highlighted);
        } else mesh.append(o,highlighted);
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

    if (!tint || !ordered) for (const auto& p:mesh.positions) result.exactBounds.add(p);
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

// An immutable batch owns its object index. Build the detailed tree only
// when a ray visits the block, including after a shared block replacement.
struct ObjectIndex
{
    struct Range {
        const InstanceSet::Stream* stream; // null for ordinary triangle ranges
        uint32_t first, count;
        const QString* id;
    };
    vsg::dbox bounds;
    vsg::ref_ptr<vsg::vec3Array> positions;
    std::once_flag initialized;
    PickBvh<Range> tree;

    static vsg::dbox instanceBounds(const InstanceSet::Stream& stream, uint32_t i)
    {
        const vsg::dvec3 p(stream.centers->at(i));
        // Preserve the legacy candidate sphere for every rotation.
        const double r = vsg::length(vsg::dvec3(stream.scales->at(i)));
        const vsg::dvec3 extent(r,r,r);
        return {p-extent,p+extent};
    }

    explicit ObjectIndex(const SceneBatch& batch)
    {
        if (batch.node) {
            auto* draw = batch.node->children.front()->cast<vsg::VertexDraw>();
            positions = draw->arrays.front()->data->cast<vsg::vec3Array>();
            for (const auto& p : *positions) bounds.add(p);
        }
        if (batch.instances) for (const auto& pair : batch.instances->streams) {
            const auto& s = pair.second;
            for (uint32_t i=0; i<s.centers->size(); ++i) bounds.add(instanceBounds(s,i));
        }
    }

    void initialize(const SceneBatch& batch)
    {
        std::call_once(initialized,[&] {
            PickBvh<Range> next;
            uint32_t first = 0;
            for (const auto& end : batch.ends) {
                vsg::dbox box;
                for (uint32_t i=first; i<end.first; ++i) box.add(positions->at(i));
                next.add(box,{nullptr,first,end.first-first,&end.second});
                first = end.first;
            }
            if (batch.instances) for (const auto& pair : batch.instances->streams) {
                const auto& s = pair.second;
                for (uint32_t i=0; i<s.centers->size(); ++i)
                    next.add(instanceBounds(s,i),{&s,i,1,&s.ids.at(i)});
            }
            next.build();
            tree = std::move(next);
        });
    }
};

vsg::dbox ChunkScene::visibleBounds() const
{
    vsg::dbox bounds;
    for (const auto& block : blocks) {
        const auto& box = block.batch->index->bounds;
        if (box.valid()) bounds.add(box);
    }
    return bounds;
}

vsg::ref_ptr<SceneDisplay> ChunkScene::display(vsg::ref_ptr<vsg::Camera> camera, bool cull, bool lod) const
{
    auto result = SceneDisplay::create(camera,cull,lod);
    if (root) result->addChild(root);
    // A complete tint already contains every visible primitive. Keep the
    // base graph resident for picking and restore, but do not draw it twice.
    if (allHighlighted && highlight) {
        SceneDisplay::Block block;
        block.box=selectedBounds;
        block.full=highlight;
        block.draws=highlightDraws;
        block.vertices=highlightVertices;
        result->blocks.push_back(std::move(block));
        return result;
    }
    result->highlight = highlight;
    result->blocks.reserve(blocks.size());
    result->visible.reserve(blocks.size()+1);
    for (auto it=blocks.cbegin();it!=blocks.cend();++it) {
        const auto& entry=it.value();
        const auto& batch=*entry.batch;
        const auto tint=tints.constFind(it.key());
        if (tint!=tints.cend() && tint->full) continue;
        if (!entry.presentation || !batch.index->bounds.valid()) continue;
        SceneDisplay::Block block;
        block.box = batch.index->bounds;
        block.full = entry.presentation;
        if (!batch.ends.empty()) {
            block.vertices = batch.ends.rbegin()->first;
            ++block.draws;
        }
        if (batch.instances) {
            const auto& set = *batch.instances;
            for (const auto& pair : set.streams) {
                ++block.draws;
                block.vertices += pair.second.positions->size()*pair.second.ids.size();
            }
            if (lod && set.coarse) {
                const auto& cylinders = set.streams.at(Primitive::Cylinder);
                block.selected = tint!=tints.cend() || (!selectedIds.isEmpty() &&
                    std::any_of(cylinders.ids.cbegin(), cylinders.ids.cend(),
                        [this](const QString& id) { return selectedIds.contains(id); }));
                if (!block.selected) {
                    auto* source = block.full->children.front()->cast<vsg::StateGroup>();
                    auto state = vsg::StateGroup::create();
                    state->stateCommands = source->stateCommands;
                    state->children = source->children;
                    state->children[set.cylinderSlot] = set.coarse;
                    block.coarse = vsg::Group::create();
                    block.coarse->children = block.full->children;
                    block.coarse->children.front() = state;
                    block.radius = set.maxRadius;
                    const auto count = set.coarse->children.back()->cast<vsg::VertexDraw>()->vertexCount;
                    block.savings = (cylinders.positions->size()-count)*cylinders.ids.size();
                }
            }
        }
        result->blocks.push_back(std::move(block));
    }
    return result;
}

struct BlockIndex : PickBvh<std::shared_ptr<const SceneBatch>> {};

static void indexedClosest(const SceneBatch& batch, vsg::LineSegmentIntersector& ray,
                           QString& id, double& nearest, PickStats& stats)
{
    auto& index = *batch.index;
    ++stats.blocks;
    index.initialize(batch);
    vsg::ref_ptr<vsg::VertexDraw> ordinary;
    index.tree.query(ray,[&](const ObjectIndex::Range& range) {
        ++stats.candidates;
        vsg::ref_ptr<vsg::VertexDraw> draw;
        if (range.stream) {
            std::vector<vsg::vec3> vertices;
            appendCandidate(*range.stream,range.first,ray,vertices);
            if (vertices.empty()) return;
            draw = vsg::VertexDraw::create();
            draw->assignArrays({arrayOf(vertices)});
            draw->vertexCount = static_cast<uint32_t>(vertices.size());
        } else {
            if (!ordinary) {
                ordinary = vsg::VertexDraw::create();
                ordinary->assignArrays({index.positions});
            }
            draw = ordinary;
            draw->firstVertex = range.first;
            draw->vertexCount = range.count;
        }
        draw->instanceCount = 1;
        ray.intersections.clear();
        draw->accept(ray);
        for (const auto& hit : ray.intersections) {
            if (hit->indexRatios.empty() || hit->ratio>nearest ||
                (hit->ratio==nearest && *range.id>=id)) continue;
            nearest = hit->ratio;
            id = *range.id;
        }
        ray.intersections.clear();
    });
}

QString ChunkScene::pick(vsg::LineSegmentIntersector& ray, PickStats* out, double* ratio) const
{
    PickStats stats;
    QString id;
    double distance = 2;
    ray.intersections.clear();
    if (bvh && index) {
        index->query(ray,[&](const auto& batch) {
            indexedClosest(*batch,ray,id,distance,stats);
        });
    } else {
        for (const auto& block : blocks) closest(*block.batch,ray,id,distance);
    }
    if (out) *out = stats;
    if (ratio) *ratio=distance;
    return id;
}
// Transform the six homogeneous clip inequalities to world space once.
// A sphere outside any plane cannot contribute a visible triangle.
namespace {
struct VolumeQuery
{
    struct Plane { vsg::dvec3 normal; double offset, length; };
    Plane planes[6];
    VolumeQuery(const SelectionVolume& volume,const vsg::dmat4& matrix)
    {
        for (int i=0;i<6;++i) {
            auto coefficient=[&](int column) {
                const auto& c=matrix[column];
                return volume.distance({c.x,c.y,c.z,c.w},i)+1.e-12*c.w;
            };
            const vsg::dvec3 n(coefficient(0),coefficient(1),coefficient(2));
            planes[i]={n,coefficient(3),vsg::length(n)};
        }
    }
    bool contains(const vsg::dbox& box) const
    {
        // Minimum support point for each plane. Leave boundary cases to clipping.
        for (const auto& plane:planes) {
            const auto& n=plane.normal;
            const double d=plane.offset+n.x*(n.x<0 ? box.max.x : box.min.x)
                +n.y*(n.y<0 ? box.max.y : box.min.y)+n.z*(n.z<0 ? box.max.z : box.min.z);
            if (!(d>1.e-10*(1.+std::abs(plane.offset)))) return false;
        }
        return true;
    }
    bool intersects(const vsg::dsphere& sphere) const
    {
        for (const auto& plane:planes) {
            const double d=vsg::dot(plane.normal,sphere.center)+plane.offset;
            if (d < -sphere.radius*plane.length-1.e-12*(1.+std::abs(plane.offset))) return false;
        }
        return true;
    }
};
}

QStringList ChunkScene::selectVolume(const SceneModel& model,const SceneLayers& layers,
    const SelectionFilter& filter,const vsg::dmat4& matrix,QRectF area,QSize size,
    bool crossing,bool point,bool reverse,qsizetype* count) const
{
    if (count) *count=0;
    if (size.isEmpty() || (!point && area.isEmpty())) return {};
    auto project=[&](const QVector3D& p) {
        const auto v=matrix*vsg::dvec4(p.x(),p.y(),p.z(),1.);
        return ClipVertex{v.x,v.y,v.z,v.w};
    };
    auto visible=[&](SceneLayer layer) { return layers.visible(layer); };
    if (!bvh || !index || revision!=model.revision()) {
        if (point) {
            const auto id=filteredHit(model,filter,area.topLeft(),size,visible,project,reverse);
            return id.isEmpty() ? QStringList{} : QStringList{id};
        }
        auto ids=rectangleHits(model,filter,area,size,crossing,visible,project);
        if (count) { *count=ids.size(); return {}; }
        return ids;
    }
    const SelectionVolume volume(area,size);
    VolumeQuery query(volume,matrix);
    QStringList ids;
    QString nearest;
    double best=2;
    index->query(query,[&](const auto& batch) {
        auto& objects=*batch->index;
        // Batches only contain visible objects of the synchronized viewport.
        // Fully enclosed blocks need neither a detailed index nor triangle tests.
        if (!point && filter.types.isEmpty() && filter.layers.isEmpty() &&
            filter.objectType.isEmpty() && query.contains(objects.bounds)) {
            if (count) *count+=qsizetype(batch->ends.size());
            else for (const auto& entry:batch->ends) ids.append(entry.second);
            if (batch->instances) for (const auto& entry:batch->instances->streams) {
                if (count) *count+=entry.second.ids.size();
                else ids.append(entry.second.ids);
            }
            return;
        }
        objects.initialize(*batch);
        objects.tree.query(query,[&](const ObjectIndex::Range& range) {
            const auto it=model.objects().constFind(*range.id);
            if (it==model.objects().cend() || !it->visible || !visible(it->layer) ||
                !model.layerVisible(it->layer) || !filter.accepts(*it)) return;
            const auto proxy=batch->curveGeometry.constFind(it->id);
            const auto& displayed=proxy==batch->curveGeometry.cend()?*it:*proxy;
            if (point) {
                double depth=2;
                visitTriangles(displayed,[&](const QVector3D& a,const QVector3D& b,const QVector3D& c) {
                    volume.intersects(project(a),project(b),project(c),&depth,reverse);
                });
                if (depth<best || (depth==best && depth<2 && it->id<nearest)) {
                    best=depth;
                    nearest=it->id;
                }
            } else if (volume.matches(displayed,crossing,project)) {
                if (count) ++*count;
                else ids.append(it->id);
            }
        });
    });
    if (point && !nearest.isEmpty()) ids.append(nearest);
    // Each object belongs to exactly one block. For an all-object hit the
    // model already has the required ordering, including the primary ID.
    if (ids.size()>1 && ids.size()==model.objects().size()) {
        ids.clear();
        for (const auto& object:model.objects()) ids.append(object.id);
    } else if (ids.size()>1) std::sort(ids.begin(),ids.end());
    return ids;
}

// GUI thread only. A cache entry is published only after transfer and viewport
// preparation succeed. A slow view keeps its previous version alive independently.
class GeometryPool
{
public:
    explicit GeometryPool(vsg::ref_ptr<vsg::Device> d) : device(d) {}
    vsg::ref_ptr<vsg::Device> device;
    vsg::ref_ptr<vsg::CompileTraversal> transfer;
    QPointer<const SceneModel> owner;
    struct Record {
        quint64 version;
        std::weak_ptr<const SceneBatch> batch;
    };
    std::map<SceneGrid::Key,Record> records;
    std::map<Primitive,InstanceLibrary::Shape> shapes;

    // Compile only the immutable buffer commands, without a window's deferred
    // TransferTask. Consumers may render before the producer's first frame.
    bool upload(vsg::Group& pending, ChunkScene& next)
    {
        if (pending.children.empty()) return true;
        QElapsedTimer timer;
        timer.start();
        if (!transfer) transfer = vsg::CompileTraversal::create(device);
        struct Streams : vsg::ConstVisitor {
            QSet<const vsg::BufferInfo*> arrays;
            void apply(const vsg::Object& object) override { object.traverse(*this); }
            void apply(const vsg::VertexDraw& draw) override
            {
                for (const auto& info : draw.arrays) arrays.insert(info.get());
            }
            void apply(const vsg::BindVertexBuffers& bind) override
            {
                for (const auto& info : bind.arrays) arrays.insert(info.get());
            }
        } streams;
        pending.accept(streams);
        const auto id = device->deviceID;
        for (auto* info : std::as_const(streams.arrays))
            if (info->requiresCopy(id)) next.transferBytes += info->data->dataSize();
        transfer->compile(&pending,true);
        for (auto* info : std::as_const(streams.arrays)) {
            if (!info->buffer || !info->buffer->vk(id) || !info->buffer->getDeviceMemory(id) ||
                !info->range || info->requiresCopy(id)) return false;
        }
        next.transferMs = timer.nsecsElapsed()/1.e6;
        return true;
    }
};

std::shared_ptr<GeometryPool> makeGeometryPool(vsg::ref_ptr<vsg::Device> device)
{
    return std::make_shared<GeometryPool>(device);
}

// Keep Vulkan pipelines and view IDs local. Only the immutable draw commands,
// template bindings and CPU hit data are reused by the new viewport.
static vsg::ref_ptr<vsg::Group> localGraph(const SceneBatch& batch, InstanceLibrary& library,
                                          vsg::ref_ptr<vsg::StateGroup>& ordinary)
{
    if (!batch.graph) return {};
    auto graph = vsg::Group::create();
    if (batch.instances) {
        if (!library.pipeline) library.pipeline = makePipeline(true);
        auto state = vsg::StateGroup::create();
        state->add(library.pipeline);
        state->children = batch.graph->children.front()->cast<vsg::StateGroup>()->children;
        graph->addChild(state);
    }
    if (batch.node) {
        auto state = vsg::StateGroup::create();
        if (ordinary) state->stateCommands = ordinary->stateCommands;
        else state->add(makePipeline(false));
        state->children = batch.node->children;
        ordinary = state;
        graph->addChild(state);
    }
    return graph;
}

static GeometryStats tintStats(const SceneBatch& batch)
{
    GeometryStats stats;
    if (!batch.ends.empty()) {
        stats.draws=1;
        stats.vertices=batch.ends.rbegin()->first;
        stats.ordinaryBytes=stats.vertices*(sizeof(vsg::vec3)+sizeof(vsg::vec4));
    }
    if (batch.instances) for (const auto& pair:batch.instances->streams) {
        ++stats.draws;
        stats.instances+=pair.second.ids.size();
        stats.vertices+=pair.second.positions->size()*pair.second.ids.size();
    }
    stats.instanceBytes=stats.instances*2*(sizeof(vsg::vec3)+sizeof(vsg::vec4));
    return stats;
}

bool ChunkScene::sync(const SceneModel& model, const SceneLayers& layers, const Prepare& prepare,const CurveLevels& detail)
{
    ChunkScene next;
    next.levels=detail;
    QHash<QString,int> resolutions;
    for (const auto& group:detail)
        for (auto it=group.cbegin();it!=group.cend();++it) resolutions.insert(it.key(),it.value());
    next.pool = pool;
    if (pool) {
        if (pool->owner && pool->owner!=&model) return false;
        if (!pool->owner) {
            pool->records.clear();
            pool->owner = &model;
        }
    }
    auto pending = vsg::Group::create();
    next.bvh = bvh;
    next.blockTint=blockTint;
    next.instancing = instancing;
    next.orderedBuild = orderedBuild;
    if (instancing) next.library = library ? std::make_shared<InstanceLibrary>(*library)
                                           : std::make_shared<InstanceLibrary>();
    if (pool && next.library) next.library->shapes = pool->shapes;
    const bool compatible = bool(library)==instancing;
    next.revision = model.revision();
    auto uploads = vsg::Group::create();
    vsg::ref_ptr<vsg::StateGroup> pipeline;
    for (const auto& b : std::as_const(blocks)) {
        if (b.batch->node) {
            pipeline = b.presentation==b.batch->node ? b.batch->node :
                vsg::ref_ptr<vsg::StateGroup>(b.presentation->children.back()->cast<vsg::StateGroup>());
            break;
        }
    }
    const auto& grid = model.grid();
    // The model map already iterates in stable ID order. Distribute pointers
    // only during initial construction, never on the single-edit path.
    std::map<SceneGrid::Key,OrderedObjects> ordered;
    if (orderedBuild && instancing && blocks.isEmpty() && model.objects().size()>=1000 &&
        (!pool || pool->records.empty())) {
        for (auto it=grid.cells.cbegin(); it!=grid.cells.cend(); ++it)
            ordered[it.key()].reserve(it->ids.size());
        for (const auto& object : model.objects())
            ordered.at(*grid.locations.constFind(object.id)).push_back(&object);
    }
    for (auto it=grid.cells.cbegin(); it!=grid.cells.cend(); ++it) {
        auto layer = std::get<0>(it.key());
        if (!layers.visible(layer) || !model.layerVisible(layer)) continue;
        const auto old = blocks.constFind(it.key());
        if (compatible && old!=blocks.cend() && old->version==it->version && levels.value(it.key())==detail.value(it.key())) {
            next.blocks.insert(it.key(),*old);
            ++next.reused;
            continue;
        }
        if (pool && instancing && !detail.contains(it.key())) {
            auto found = pool->records.find(it.key());
            if (found!=pool->records.end() && found->second.version==it->version) {
                if (auto shared = found->second.batch.lock()) {
                    auto graph = localGraph(*shared,*next.library,pipeline);
                    if (graph) uploads->addChild(graph);
                    next.blocks.insert(it.key(),Entry{it->version,shared,graph});
                    ++next.sharedBlocks;
                    ++next.rebuilt; // existing API counts installed blocks in this view
                    continue;
                }
            }
        }
        auto batch = std::make_shared<SceneBatch>(buildRange(model,layers,pipeline.get(),&it->ids,false,next.library.get(),
            ordered.empty() ? nullptr : &ordered.at(it.key()),&resolutions));
        batch->index = std::make_shared<ObjectIndex>(*batch);
        if (batch->graph) uploads->addChild(batch->graph);
        if (batch->instances && batch->instances->coarse) {
            if (pool) pending->addChild(batch->instances->coarse);
            else uploads->addChild(batch->instances->coarse);
        }
        if (pool && instancing) {
            if (batch->instances) {
                auto* state = batch->graph->children.front()->cast<vsg::StateGroup>();
                for (auto& child : state->children) pending->addChild(child);
            }
            if (batch->node) pending->addChild(batch->node->children.front());
        }
        if (batch->node) pipeline = batch->node;
        next.changed.insert(batch.get());
        next.blocks.insert(it.key(),Entry{it->version,batch,batch->graph});
        ++next.rebuilt;
    }

    if (bvh && !next.blocks.isEmpty()) {
        if (index && !next.rebuilt && next.blocks.size()==blocks.size()) {
            next.index = index;
        } else {
            auto top = std::make_shared<BlockIndex>();
            for (const auto& block : std::as_const(next.blocks))
                top->add(block.batch->index->bounds,block.batch);
            top->build();
            next.index = std::move(top);
        }
    }

    if (next.blockTint) {
        const auto& selection=model.selectedIds();
        const bool dense=grid.denseSelection || (!selection.isEmpty() && selection.size()==model.objects().size());
        QElapsedTimer stage;
        stage.start();
        // Dense lists describe exceptions; sparse lists describe inclusions.
        QMap<SceneGrid::Key,QSet<QString>> touched;
        auto group=[&](const QString& id) {
            auto owner=grid.locations.constFind(id);
            if (owner!=grid.locations.cend() && layers.visible(std::get<0>(owner.value())))
                touched[owner.value()].insert(id);
        };
        if (dense) {
            for (const auto& id:grid.excluded) group(id);
        } else {
            for (const auto& id:selection) group(id);
        }
        for (const auto& id:selection) {
            if (layers.visible(model.objects().constFind(id)->layer)) { next.selected=id; break; }
        }
        next.selectionResolveMs=stage.nsecsElapsed()/1.e6;
        next.tintPipelines=tintPipelines;
        auto bind=[&](bool instances) {
            auto& pipelineRef=next.tintPipelines[instances ? 1 : 0];
            if (!pipelineRef) {
                pipelineRef=makePipeline(instances,true);
                // Compile only the alternate pipeline. Existing immutable draws
                // and their buffers are already prepared by the base scene.
                auto state=vsg::StateGroup::create();
                state->add(pipelineRef);
                uploads->addChild(state);
            }
            return pipelineRef;
        };
        bool unchanged=blockTint && bool(highlight);
        qsizetype visibleCount=0;
        auto aggregate=vsg::Group::create();
        for (auto it=next.blocks.cbegin();it!=next.blocks.cend();++it) {
            const auto& batch=*it->batch;
            if (!batch.objectCount) continue;
            visibleCount+=batch.objectCount;
            const auto groupIt=touched.constFind(it.key());
            const qsizetype n=groupIt==touched.cend() ? 0 : groupIt->size();
            const auto count=dense ? batch.objectCount-n : n;
            if (!count) continue;
            next.highlightCount+=count;
            const bool full=count==batch.objectCount;
            if (full) ++next.fullTintBlocks;
            stage.start();
            QSet<QString> ids;
            if (!full) {
                if (dense) {
                    ids=grid.cells.constFind(it.key())->ids;
                    ids.subtract(groupIt.value());
                } else ids=groupIt.value();
            }
            const auto old=tints.constFind(it.key());
            const auto base=blocks.constFind(it.key());
            Tint part;
            if (old!=tints.cend() && base!=blocks.cend() && base->batch==it->batch &&
                old->full==full && old->ids==ids) {
                part=old.value();
                ++next.cachedTintBlocks;
            } else {
                unchanged=false;
                part.full=full;
                part.ids=ids;
                if (full) {
                    part.graph=vsg::Group::create();
                    auto wrap=[&](bool instances,const auto& children) {
                        auto state=vsg::StateGroup::create();
                        state->add(bind(instances));
                        state->children=children;
                        part.graph->addChild(state);
                    };
                    if (batch.instances)
                        wrap(true,batch.graph->children.front()->cast<vsg::StateGroup>()->children);
                    if (batch.node) wrap(false,batch.node->children);
                    part.bounds=batch.exactBounds;
                    part.stats=tintStats(batch);
                } else {
                    const auto subset=buildRange(model,layers,pipeline.get(),&ids,true,next.library.get(),nullptr,&resolutions);
                    part.graph=subset.graph;
                    part.bounds=subset.exactBounds;
                    part.stats=tintStats(subset);
                    next.tintBytes+=part.stats.payload();
                    ++next.rebuiltTintBlocks;
                    uploads->addChild(part.graph);
                }
            }
            next.tintBuildMs+=stage.nsecsElapsed()/1.e6;
            stage.start();
            next.selectedBounds.add(part.bounds);
            next.tintBoundsMs+=stage.nsecsElapsed()/1.e6;
            next.highlightVertices+=part.stats.vertices;
            next.highlightDraws+=part.stats.draws;
            aggregate->addChild(part.graph);
            next.tints.insert(it.key(),part);
        }
        if (next.highlightCount) {
            next.highlight=unchanged && next.tints.size()==tints.size() ? highlight : aggregate;
            next.allHighlighted=next.highlightCount==visibleCount;
        }
    } else {
        // Resolve each selected ID once. Keep the caller's primary even when
        // rendering a dense selection in map order for locality.
        QElapsedTimer stage;
        stage.start();
        OrderedObjects picked;
        const auto& selection=model.selectedIds();
        picked.reserve(selection.size());
        next.selectedIds.reserve(selection.size());
        auto include=[&](const SceneObject& o) {
            if (!layers.visible(o.layer)) return;
            next.selectedIds.insert(o.id);
            picked.push_back(&o);
        };
        // SceneModel guarantees unique, globally visible IDs.
        if (!selection.isEmpty() && selection.size()==model.objects().size()) {
            for (const auto& o:model.objects()) include(o);
        } else {
            for (const auto& id:selection) {
                const auto it=model.objects().constFind(id);
                if (it!=model.objects().cend()) include(*it);
            }
        }
        next.selectionResolveMs=stage.nsecsElapsed()/1.e6;
        if (!picked.empty()) {
            for (const auto& id:selection)
                if (next.selectedIds.contains(id)) { next.selected=id; break; }
            next.allHighlighted=next.selectedIds.size()==model.objects().size();
            if (compatible && !next.rebuilt && selectedIds==next.selectedIds) {
                next.highlightDraws=highlightDraws;
                next.highlightVertices=highlightVertices;
                next.highlight=highlight;
                next.selectedBounds=selectedBounds;
            } else {
                stage.start();
                const auto tint=buildRange(model,layers,pipeline.get(),&next.selectedIds,
                                           true,next.library.get(),&picked,&resolutions);
                next.tintBuildMs=stage.nsecsElapsed()/1.e6;
                next.highlight=tint.graph;
                next.tintBytes=tintStats(tint).payload();
                if (!tint.ends.empty()) {
                    ++next.highlightDraws;
                    next.highlightVertices=tint.ends.rbegin()->first;
                }
                if (tint.instances) for (const auto& entry:tint.instances->streams) {
                    ++next.highlightDraws;
                    next.highlightVertices+=entry.second.positions->size()*entry.second.ids.size();
                }
                if (next.highlight) {
                    stage.start();
                    // Avoid generating shaded vertex/color arrays just to measure bounds.
                    auto add=[&](const V& p) { next.selectedBounds.add(vsg::dvec3(p.x(),p.y(),p.z())); };
                    for (const auto* o:picked) {
                        if (o->primitive==Primitive::Box && o->rotation.isIdentity()) {
                            const auto half=o->size*.5f;
                            add(o->vertices.front()-half);
                            add(o->vertices.front()+half);
                        } else {
                            visitTriangles(*o,[&](const V& a,const V& b,const V& c) { add(a); add(b); add(c); });
                        }
                    }
                    next.tintBoundsMs=stage.nsecsElapsed()/1.e6;
                    uploads->addChild(next.highlight);
                }
            }
        }

        next.highlightCount=next.selectedIds.size();
    }

    // Draw the tint first. Equal depth fails the base pipeline's strict reverse-Z
    // comparison, while genuinely closer geometry still occludes the selection.
    if (!next.blocks.isEmpty()) {
        next.root = vsg::Group::create();
        if (next.highlight) next.root->addChild(next.highlight);
        for (const auto& block : std::as_const(next.blocks))
            if (block.presentation) next.root->addChild(block.presentation);
    }
    if (pool && instancing && !pool->upload(*pending,next)) return false;
    if (prepare && !prepare(uploads)) return false;
    if (pool && instancing) {
        pool->shapes = next.library->shapes;
        for (auto it=next.blocks.cbegin();it!=next.blocks.cend();++it)
            if (!detail.contains(it.key()) && next.changed.contains(it->batch.get()))
                pool->records.insert_or_assign(it.key(),GeometryPool::Record{it->version,it->batch});
        for (auto it=pool->records.begin();it!=pool->records.end();) {
            if (it->second.batch.expired() || !grid.cells.contains(it->first)) it=pool->records.erase(it);
            else ++it;
        }
    }
    *this = std::move(next);
    return true;
}
}
