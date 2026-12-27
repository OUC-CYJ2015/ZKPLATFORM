#pragma once

#include "SceneModel.h"
#include "SceneLayers_p.h"
#include <vsg/nodes/StateGroup.h>
#include <vsg/utils/LineSegmentIntersector.h>
#include <map>

namespace ZKRender
{
struct InstanceLibrary;
struct InstanceSet;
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
    vsg::ref_ptr<vsg::Group> graph;
    std::shared_ptr<InstanceSet> instances;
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

struct ChunkScene
{
    struct Entry {
        quint64 version;
        std::shared_ptr<const SceneBatch> batch;
    };
    QMap<SceneGrid::Key,Entry> blocks;
    vsg::ref_ptr<vsg::Group> root;
    vsg::ref_ptr<vsg::Group> highlight;
    std::shared_ptr<InstanceLibrary> library;
    bool instancing = qgetenv("ZK_RENDER_INSTANCING") != "0";
    bool orderedBuild = qgetenv("ZK_RENDER_ORDERED_BUILD") != "0";
    BufferStats bufferStats(uint32_t deviceID) const;
    GeometryStats stats(bool changedOnly = false) const;
    QString selected;
    quint64 revision = 0;
    QSet<const SceneBatch*> changed;
    int rebuilt = 0;
    int reused = 0;
    using Prepare = std::function<bool(vsg::ref_ptr<vsg::Group>)>;
    bool sync(const SceneModel& model, const SceneLayers& layers, const Prepare& prepare = {});
    QString pick(vsg::LineSegmentIntersector& ray) const;
};
}
