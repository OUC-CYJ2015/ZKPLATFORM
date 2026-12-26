#include "RenderPipeline_p.h"
#include "ViewportRay_p.h"
#include "RenderTrace_p.h"

#include <vsg/all.h>
#include <QDebug>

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

    m_root->addChild(m_layers.root());
    m_renderGraph = vsg::createRenderGraphForView(
        window, m_camera, m_root);
    // Use VSG's reverse-Z default depth clear value.
    m_renderGraph->setClearValues(VkClearColorValue{{0.1f, 0.1f, 0.1f, 1.0f}});

    auto commandGraph = vsg::CommandGraph::create(window);
    commandGraph->addChild(m_renderGraph);
    m_viewer->addRecordAndSubmitTaskAndPresentation({commandGraph});

    m_trackball = vsg::Trackball::create(m_camera);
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
        auto next = buildBatch(model, m_layers, m_batch.node.get());
        if (next.node) {
            auto result = m_viewer->compileManager->compile(next.node);
            if (!result) {
                qWarning() << "ZKRender: object compilation failed:" << result.message.c_str();
                return false;
            }
            vsg::updateViewer(*m_viewer, result);
        }
        if (m_batch.node) {
            m_viewer->deviceWaitIdle();
            m_root->children.pop_back();
        }
        if (next.node) m_root->addChild(next.node);
        m_batch = std::move(next);
        m_viewer->request();
        return true;
    } catch (const vsg::Exception& error) {
        qWarning() << "ZKRender:" << error.message.c_str();
        return false;
    }
}

QString RenderPipeline::pick(QPointF pos, QSize logical) const
{
    if (!ready() || !m_batch.node) return {};
    auto ray = viewportRay(*m_camera, pos, logical);
    return ray ? m_batch.pick(*ray) : QString{};
}

bool RenderPipeline::setVisible(SceneLayer layer, bool visible)
{
    if (!ready() || !m_layers.setVisible(layer, visible)) return false;
    m_viewer->request();
    return true;
}

void RenderPipeline::resetCamera()
{
    if (!ready()) return;
    m_trackball->setViewpoint(homeView(), 0.0);
    m_viewer->request();
}

bool RenderPipeline::setBackground(VkClearColorValue color)
{
    if (!ready()) return false;
    m_renderGraph->setClearValues(color);
    m_viewer->request();
    return true;
}
}
