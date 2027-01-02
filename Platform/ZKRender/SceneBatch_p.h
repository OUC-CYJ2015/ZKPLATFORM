#pragma once
#include <QRectF>
#include <vsg/maths/mat4.h>

#include "SceneModel.h"
#include "SceneDisplay_p.h"
#include "SceneLayers_p.h"
#include <vsg/nodes/StateGroup.h>
#include <vsg/utils/LineSegmentIntersector.h>
#include <map>
#include <array>
#include <vsg/state/GraphicsPipeline.h>
#include <vsg/maths/box.h>
#include <vsg/vk/Device.h>

namespace ZKRender
{
struct InstanceLibrary;
struct InstanceSet;
struct ObjectIndex;
struct BlockIndex;
struct SelectionFilter;
struct PickStats { size_t blocks = 0, candidates = 0; };
struct GeometryStats
{
    quint64 templateBytes = 0, instanceBytes = 0, ordinaryBytes = 0;
    quint64 instances = 0, draws = 0, vertices = 0;
    quint64 payload() const { return templateBytes + instanceBytes + ordinaryBytes; }
};

// The exclusive end of each vertex range maps a hit back to its stable ID.
struct SceneBatch
{
    vsg::ref_ptr<vsg::StateGroup> node;
    std::map<uint32_t, QString> ends;
    QHash<QString,SceneObject> curveGeometry;
    vsg::ref_ptr<vsg::Group> graph;
    std::shared_ptr<InstanceSet> instances;
    std::shared_ptr<ObjectIndex> index;
    vsg::dbox exactBounds;
    qsizetype objectCount=0;
    quint64 revision = 0;
    QString pick(vsg::LineSegmentIntersector& ray) const;
};

SceneBatch buildBatch(const SceneModel& model, const SceneLayers& layers,
                      const vsg::StateGroup* previous = nullptr);
}

#include "SceneGrid_p.h"
#include <functional>

namespace ZKRender
{
struct BufferStats
{
    quint64 ranges = 0, reserved = 0, buffers = 0, allocations = 0;
    int missing = 0;
};

class GeometryPool;
std::shared_ptr<GeometryPool> makeGeometryPool(vsg::ref_ptr<vsg::Device> device);

struct ChunkScene
{
    struct Entry {
        quint64 version;
        std::shared_ptr<const SceneBatch> batch;
        vsg::ref_ptr<vsg::Group> presentation;
    };
    struct Tint {
        bool full=false;
        QSet<QString> ids;
        vsg::dbox bounds;
        GeometryStats stats;
        vsg::ref_ptr<vsg::Group> graph;
    };
    bool blockTint=qgetenv("ZK_RENDER_BLOCK_TINT")!="0";
    QMap<SceneGrid::Key,Tint> tints;
    std::array<vsg::ref_ptr<vsg::BindGraphicsPipeline>,2> tintPipelines;
    qsizetype highlightCount=0, fullTintBlocks=0, cachedTintBlocks=0, rebuiltTintBlocks=0;
    quint64 tintBytes=0;
    QMap<SceneGrid::Key,Entry> blocks;
    using CurveLevels=QMap<SceneGrid::Key,QMap<QString,int>>;
    CurveLevels levels;
    vsg::ref_ptr<vsg::Group> root;
    vsg::ref_ptr<vsg::Group> highlight;
    quint64 highlightDraws=0, highlightVertices=0;
    bool allHighlighted=false;
    double selectionResolveMs=0, tintBuildMs=0, tintBoundsMs=0;
    std::shared_ptr<InstanceLibrary> library;
    std::shared_ptr<const BlockIndex> index;
    bool bvh = qgetenv("ZK_RENDER_BVH") != "0";
    bool instancing = qgetenv("ZK_RENDER_INSTANCING") != "0";
    bool orderedBuild = qgetenv("ZK_RENDER_ORDERED_BUILD") != "0";
    BufferStats bufferStats(uint32_t deviceID) const;
    vsg::ref_ptr<SceneDisplay> display(vsg::ref_ptr<vsg::Camera> camera, bool cull, bool lod) const;
    vsg::dbox visibleBounds() const;
    GeometryStats stats(bool changedOnly = false) const;
    vsg::dbox selectedBounds;
    QString selected;
    QSet<QString> selectedIds;
    quint64 revision = 0;
    QSet<const SceneBatch*> changed;
    std::shared_ptr<GeometryPool> pool;
    double transferMs = 0;
    quint64 transferBytes = 0;
    int sharedBlocks = 0;
    static BufferStats uniqueBuffers(uint32_t deviceID, const QVector<const ChunkScene*>& scenes);
    int rebuilt = 0;
    int reused = 0;
    using Prepare = std::function<bool(vsg::ref_ptr<vsg::Group>)>;
    bool sync(const SceneModel& model, const SceneLayers& layers, const Prepare& prepare = {}, const CurveLevels& detail = {});
    QStringList selectVolume(const SceneModel& model, const SceneLayers& layers,
        const SelectionFilter& filter, const vsg::dmat4& matrix, QRectF area, QSize size,
        bool crossing, bool point, bool reverse, qsizetype* count = nullptr) const;
    QString pick(vsg::LineSegmentIntersector& ray, PickStats* out = nullptr, double* ratio = nullptr) const;
};
}
