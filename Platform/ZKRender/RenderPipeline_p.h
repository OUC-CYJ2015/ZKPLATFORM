#pragma once

#include "SceneBatch_p.h"
#include <QPointF>
#include <QSize>
#include <vsg/app/Camera.h>
#include <vsg/app/RenderGraph.h>
#include "CameraController_p.h"
#include <QJsonObject>
#include "ScheduledViewer_p.h"

namespace ZKRender
{
// One camera, scene and on-demand render graph per viewport.
// The Qt window container owns the native window.
class RenderPipeline
{
public:
    vsg::ref_ptr<ScheduledViewer> viewer() const { return m_viewer; }
    void initialize(vsg::ref_ptr<vsg::Window> window);
    bool ready() const;
    bool replace(SceneLayer layer, vsg::Node* node);
    bool setVisible(SceneLayer layer, bool visible);
    const SceneLayers& layers() const { return m_layers; }
    bool syncScene(const SceneModel& model);
    QString pick(QPointF pos, QSize logical) const;
    quint64 sceneRevision() const { return m_batch.revision; }
    int rebuiltBlocks() const { return m_batch.rebuilt; }
    void setPool(std::shared_ptr<GeometryPool> pool) { m_batch.pool = std::move(pool); }
    const ChunkScene& chunks() const { return m_batch; }
    vsg::ref_ptr<SceneDisplay> display() const { return m_display; }
    double syncMs = 0, compileMs = 0;
    BufferStats bufferStats(uint32_t id) const { return m_batch.bufferStats(id); }
    void resetCamera();
    bool fitScene();
    QJsonObject cameraDiagnostics() const;
    bool setBackground(VkClearColorValue color);

private:
    SceneLayers m_layers;
    vsg::ref_ptr<vsg::Group> m_root = vsg::Group::create();
    ChunkScene m_batch;
    vsg::ref_ptr<SceneDisplay> m_display;
    vsg::ref_ptr<ScheduledViewer> m_viewer = ScheduledViewer::create();
    vsg::ref_ptr<vsg::Camera> m_camera;
    vsg::ref_ptr<CameraController> m_trackball;
    vsg::ref_ptr<vsg::RenderGraph> m_renderGraph;
};
}
