#pragma once

#include "SceneModel.h"
#include "SceneLayers_p.h"
#include <vsg/nodes/StateGroup.h>
#include <vsg/utils/LineSegmentIntersector.h>
#include <map>

namespace ZKRender
{
// The exclusive end of each vertex range maps a hit back to its stable ID.
struct SceneBatch
{
    vsg::ref_ptr<vsg::StateGroup> node;
    std::map<uint32_t, QString> ends;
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
struct ChunkScene
{
    struct Entry {
        quint64 version;
        std::shared_ptr<const SceneBatch> batch;
    };
    QMap<SceneGrid::Key,Entry> blocks;
    vsg::ref_ptr<vsg::Group> root;
    vsg::ref_ptr<vsg::StateGroup> highlight;
    QString selected;
    quint64 revision = 0;
    int rebuilt = 0;
    int reused = 0;
    using Prepare = std::function<bool(vsg::ref_ptr<vsg::Group>)>;
    bool sync(const SceneModel& model, const SceneLayers& layers, const Prepare& prepare = {});
    QString pick(vsg::LineSegmentIntersector& ray) const;
};
}
