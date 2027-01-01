#pragma once

#include "SceneBatch_p.h"
#include <QPointF>
#include <QQuaternion>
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
struct QualityPolicy;
struct SelectionFilter;
class RenderPipeline
{
public:
    vsg::ref_ptr<ScheduledViewer> viewer() const { return m_viewer; }
    void initialize(vsg::ref_ptr<vsg::Window> window);
    bool ready() const;
    const vsg::Camera* camera() const { return m_camera.get(); }
    void setQuality(const QualityPolicy& settings, const SceneModel* scene);
    int shadowTriangles() const { return m_shadowTriangles; }
    bool replace(SceneLayer layer, vsg::Node* node);
    bool setVisible(SceneLayer layer, bool visible);
    const SceneLayers& layers() const { return m_layers; }
    bool syncScene(const SceneModel& model,bool detailOnly=false);
    QString pick(QPointF pos, QSize logical) const;
    QStringList selectionHits(const SceneModel& scene,const SelectionFilter& filter,
                              QRectF area,QSize logical,bool crossing,bool point,qsizetype* count = nullptr) const;
    quint64 sceneRevision() const { return m_batch.revision; }
    int rebuiltBlocks() const { return m_batch.rebuilt; }
    void setPool(std::shared_ptr<GeometryPool> pool) { m_batch.pool = std::move(pool); }
    const ChunkScene& chunks() const { return m_batch; }
    vsg::ref_ptr<SceneDisplay> display() const { return m_display; }
    double syncMs = 0, compileMs = 0, fenceWaitMs = 0;
    BufferStats bufferStats(uint32_t id) const { return m_batch.bufferStats(id); }
    bool copyView(const RenderPipeline& source);
    QQuaternion orientation() const;
    bool orient(QQuaternion rotation);
    void resetCamera();
    bool fitScene();
    bool fitSelection();
    bool parallel() const { return ready() && m_trackball->parallel(); }
    bool setParallel(bool enabled);
    void beginOrbit(QPointF pos,QSize logical,bool synced,bool useSelection);
    bool zoomAt(QPointF pos,QSize logical,double ratio,bool synced);
    bool zoomWindow(QRectF rect,QSize logical,bool synced);
    QJsonObject cameraDiagnostics() const;
    QJsonObject viewState() const;
    bool restoreView(const QJsonObject& state);
    void dragView(QPointF delta,int height,bool orbit);
    bool setBackground(VkClearColorValue color);

private:
    std::optional<vsg::dvec3> surface(QPointF pos,QSize logical) const;
    vsg::dvec3 anchor(QPointF pos,QSize logical,bool synced) const;
    void updateShadows(const SceneModel* scene);
    int m_shadowLimit = 0, m_shadowTriangles = 0;
    SceneObject m_lastShadow;
    double m_lodPixels = 6.;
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
