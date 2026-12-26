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
