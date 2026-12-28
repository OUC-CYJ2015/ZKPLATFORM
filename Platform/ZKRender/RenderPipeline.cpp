#include "RenderPipeline_p.h"
#include "Navigation_p.h"
#include "QualityPolicy_p.h"
#include "QualityEffects_p.h"
#include "ViewportRay_p.h"
#include "RenderTrace_p.h"

#include <vsg/all.h>
#include <QDebug>
#include <QJsonArray>
#include <QElapsedTimer>

namespace ZKRender
{
namespace
{
vsg::ref_ptr<vsg::LookAt> homeView()
{
    return vsg::LookAt::create(vsg::dvec3(0.0, -10.0, 6.0),
                               vsg::dvec3(0.0, 0.0, 0.0),
                               vsg::dvec3(0.0, 0.0, 1.0));
}
}

void RenderPipeline::initialize(vsg::ref_ptr<vsg::Window> window)
{
    window->getOrCreateDevice();
    const auto extent = window->extent2D();
    const auto width = extent.width ? extent.width : 960u;
    const auto height = extent.height ? extent.height : 600u;
    auto perspective = vsg::Perspective::create(
        45.0, static_cast<double>(width) / static_cast<double>(height), 0.1, 1000.0);
    m_camera = vsg::Camera::create(
        perspective, homeView(), vsg::ViewportState::create(VkExtent2D{width, height}));

    m_layers.replace(SceneLayer::Atmosphere,skyGradient());
    m_root->addChild(m_layers.root());
    m_renderGraph = vsg::createRenderGraphForView(
        window, m_camera, m_root);
    // Use VSG's reverse-Z default depth clear value.
    m_renderGraph->setClearValues(VkClearColorValue{{0.1f, 0.1f, 0.1f, 1.0f}});

    auto commandGraph = vsg::CommandGraph::create(window);
    commandGraph->addChild(m_renderGraph);
    m_viewer->addRecordAndSubmitTaskAndPresentation({commandGraph});

    m_trackball = CameraController::create(m_camera,m_viewer->viewId(),
        qEnvironmentVariableIntValue("ZK_CAMERA_TRACE")!=0);
    m_trackball->addWindow(window);
    m_viewer->addEventHandler(m_trackball);

    m_viewer->continuousUpdate = false;
    m_viewer->compile();
}

bool RenderPipeline::ready() const
{
    return m_renderGraph && m_viewer->compileManager;
}

bool RenderPipeline::replace(SceneLayer layer, vsg::Node* node)
{
    if (!ready() || !m_layers.valid(layer)) return false;
    if (m_layers.content(layer) == node) return true;

    auto& viewer = *m_viewer;
    try {
        // Compile off-graph, including when the destination layer is hidden.
        // Keep the previous subtree intact on failure.
        vsg::ref_ptr<vsg::Node> next(node);
        if (next) {
            auto result = viewer.compileManager->compile(next);
            if (!result) {
                qWarning() << "ZKRender: scene compilation failed:" << result.message.c_str();
                return false;
            }
            vsg::updateViewer(viewer, result);
        }
        // Replacement is an infrequent edit, not a per-frame animation path.
        if (m_layers.content(layer)) {
            traceStage(viewer.viewId(), "layer.waitIdle.begin");
            viewer.deviceWaitIdle();
            traceStage(viewer.viewId(), "layer.waitIdle.end");
        }
        if (!m_layers.replace(layer, next)) return false;
        viewer.request();
        return true;
    } catch (const vsg::Exception& error) {
        qWarning() << "ZKRender:" << error.message.c_str();
        return false;
    }
}

bool RenderPipeline::syncScene(const SceneModel& model)
{
    if (!ready()) return false;
    try {
        QElapsedTimer sync;
        sync.start();
        compileMs = 0;
        const bool attached = bool(m_batch.root);
        auto prepare = [this,attached](vsg::ref_ptr<vsg::Group> uploads) {
            if (!uploads->children.empty()) {
                QElapsedTimer compile;
                compile.start();
                auto result = m_viewer->compileManager->compile(uploads);
                if (!result) {
                    qWarning() << "ZKRender: chunk compilation failed:" << result.message.c_str();
                    return false;
                }
                vsg::updateViewer(*m_viewer, result);
                compileMs = compile.nsecsElapsed()/1.e6;
            }
            // Only this viewport submitted the replaced buffers. Keep the old
            // graph alive until its outstanding submissions have completed.
            if (attached) {
                for (const auto& task : m_viewer->recordAndSubmitTasks) {
                    for (size_t i=0; ; ++i) {
                        auto fence = task->fence(i);
                        if (!fence) break;
                        if (fence->hasDependencies() && fence->wait(3000000000ULL)!=VK_SUCCESS) {
                            qWarning() << "ZKRender: viewport fence wait failed";
                            return false;
                        }
                    }
                }
            }
            return true;
        };
        if (!m_batch.sync(model,m_layers,prepare)) return false;
        compileMs += m_batch.transferMs;

        if (attached) m_root->children.pop_back();
        m_display = m_batch.display(m_camera,qgetenv("ZK_RENDER_CULL")!="0",qgetenv("ZK_RENDER_LOD")!="0");
        m_display->setLodPixels(m_lodPixels);
        if (m_batch.root) m_root->addChild(m_display);
        updateShadows(&model);
        syncMs = sync.nsecsElapsed()/1.e6;
        m_viewer->request();
        return true;
    } catch (const vsg::Exception& error) {
        qWarning() << "ZKRender:" << error.message.c_str();
        return false;
    }
}

void RenderPipeline::setQuality(const QualityPolicy& settings, const SceneModel* scene)
{
    m_lodPixels = settings.lodPixels;
    if (m_display) m_display->setLodPixels(m_lodPixels);
    setVisible(SceneLayer::Atmosphere,settings.atmosphere);
    if (m_shadowLimit!=settings.shadowLimit) {
        m_shadowLimit = settings.shadowLimit;
        updateShadows(scene);
    }
    m_viewer->request();
}

void RenderPipeline::updateShadows(const SceneModel* scene)
{
    const auto mesh = scene ? planarShadows(*scene,m_layers,m_shadowLimit) : SceneObject{};
    // Selection-only changes must not upload the same shadow mesh again.
    if (mesh.indices==m_lastShadow.indices && mesh.vertices==m_lastShadow.vertices &&
        (mesh.indices.isEmpty() || mesh.color==m_lastShadow.color)) return;
    vsg::ref_ptr<vsg::Node> next;
    if (!mesh.indices.isEmpty()) {
        SceneModel overlay;
        if (overlay.insertBatch({mesh})) next = buildBatch(overlay,m_layers).graph;
    }
    if (replace(SceneLayer::Shadows,next.get())) {
        m_shadowTriangles = next ? int(mesh.indices.size()/3) : 0;
        m_lastShadow = next ? mesh : SceneObject{};
    } else if (replace(SceneLayer::Shadows,nullptr)) {
        m_shadowTriangles = 0;
        m_lastShadow = {};
    }
}

QString RenderPipeline::pick(QPointF pos, QSize logical) const
{
    if (!ready() || !m_batch.root) return {};
    auto ray = viewportRay(*m_camera, pos, logical);
    return ray ? m_batch.pick(*ray) : QString{};
}

bool RenderPipeline::setVisible(SceneLayer layer, bool visible)
{
    if (!ready() || !m_layers.setVisible(layer, visible)) return false;
    m_viewer->request();
    return true;
}

bool RenderPipeline::copyView(const RenderPipeline& source)
{
    if (!ready() || !source.ready() || !m_trackball->copyView(*source.m_trackball)) return false;
    m_viewer->request();
    return true;
}

QQuaternion RenderPipeline::orientation() const
{
    if (!ready()) return {};
    const auto& look = *m_camera->viewMatrix.cast<vsg::LookAt>();
    auto vec = [](vsg::dvec3 v){ return QVector3D(float(v.x),float(v.y),float(v.z)); };
    return Nav::basis(vec(vsg::normalize(look.eye-look.center)),vec(look.up));
}

bool RenderPipeline::orient(QQuaternion rotation)
{
    if (!ready() || rotation.isNull()) return false;
    auto vec = [](QVector3D v){ return vsg::dvec3(v.x(),v.y(),v.z()); };
    rotation.normalize();
    if (!m_trackball->orient(vec(rotation.rotatedVector({0,0,1})),
                             vec(rotation.rotatedVector({0,1,0})))) return false;
    m_viewer->request();
    return true;
}

void RenderPipeline::resetCamera()
{
    if (!ready()) return;
    m_trackball->reset();
    m_viewer->request();
}

bool RenderPipeline::fitScene()
{
    if (!ready() || !m_trackball->fit(m_batch.visibleBounds())) return false;
    m_viewer->request();
    return true;
}

QJsonObject RenderPipeline::cameraDiagnostics() const
{
    if (!ready()) return {};
    const auto& look = *m_camera->viewMatrix.cast<vsg::LookAt>();
    const auto& p = *m_camera->projectionMatrix.cast<vsg::Perspective>();
    auto xyz = [](const vsg::dvec3& v) { return QJsonArray{v.x,v.y,v.z}; };
    return {{"eye",xyz(look.eye)},{"center",xyz(look.center)},{"up",xyz(look.up)},
            {"distance",m_trackball->distance()},{"near",p.nearDistance},{"far",p.farDistance},
            {"recoveries",int(m_trackball->recoveries())}};
}

bool RenderPipeline::setBackground(VkClearColorValue color)
{
    if (!ready()) return false;
    m_renderGraph->setClearValues(color);
    m_viewer->request();
    return true;
}
}
