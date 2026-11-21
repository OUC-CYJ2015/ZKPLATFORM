#include "RenderViewWidget.h"

#include <vsg/all.h>
#include <vsgQt/Viewer.h>
#include <vsgQt/Window.h>

#include <QColor>
#include <QVBoxLayout>

#include <array>

namespace
{
VkClearColorValue toVkClearColor(const std::array<float, 4>& color)
{
    VkClearColorValue value{};
    value.float32[0] = color[0];
    value.float32[1] = color[1];
    value.float32[2] = color[2];
    value.float32[3] = color[3];
    return value;
}
} // namespace

struct RenderViewWidget::Impl
{
    vsg::ref_ptr<vsgQt::Viewer> viewer;
    vsg::ref_ptr<vsg::WindowTraits> traits;
    vsg::ref_ptr<vsg::RenderGraph> renderGraph;
    vsgQt::Window* window = nullptr;
    std::array<float, 4> clearColor{{0.10f, 0.10f, 0.10f, 1.0f}};
};

RenderViewWidget::RenderViewWidget(QWidget* parent)
    : QWidget(parent)
    , m_impl(new Impl)
    , m_locale(QStringLiteral("zh-CN"))
    , m_renderMode(QStringLiteral("text"))
{
    setMinimumSize(320, 240);
    setStyleSheet(QStringLiteral("background-color:#1a1a1a;"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    constexpr uint32_t width = 960;
    constexpr uint32_t height = 600;

    m_impl->traits = vsg::WindowTraits::create();
    m_impl->traits->windowTitle = "ZK RenderView";
    m_impl->traits->width = width;
    m_impl->traits->height = height;

    m_impl->viewer = vsgQt::Viewer::create();
    m_impl->window = new vsgQt::Window(m_impl->viewer, m_impl->traits);

    QWidget* container = QWidget::createWindowContainer(m_impl->window, this);
    container->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(container);

    m_impl->window->initializeWindow();
    if (!m_impl->window->windowAdapter) {
        return;
    }

    m_impl->window->windowAdapter->getOrCreateDevice();

    auto lookAt = vsg::LookAt::create(vsg::dvec3(0.0, -10.0, 6.0), vsg::dvec3(0.0, 0.0, 0.0), vsg::dvec3(0.0, 0.0, 1.0));
    auto perspective = vsg::Perspective::create(
        45.0, static_cast<double>(width) / static_cast<double>(height), 0.1, 1000.0);
    auto camera = vsg::Camera::create(
        perspective, lookAt, vsg::ViewportState::create(VkExtent2D{width, height}));

    auto scene = vsg::Group::create();
    m_impl->renderGraph = vsg::createRenderGraphForView(m_impl->window->windowAdapter, camera, scene);
    m_impl->renderGraph->setClearValues(toVkClearColor(m_impl->clearColor), VkClearDepthStencilValue{1.0f, 0});

    auto commandGraph = vsg::CommandGraph::create(m_impl->window->windowAdapter);
    commandGraph->addChild(m_impl->renderGraph);
    m_impl->viewer->addRecordAndSubmitTaskAndPresentation({commandGraph});

    auto trackball = vsg::Trackball::create(camera);
    trackball->addWindow(*m_impl->window);
    m_impl->viewer->addEventHandler(trackball);

    m_impl->viewer->continuousUpdate = false;
    m_impl->viewer->setInterval(16);
    m_impl->viewer->compile();
    m_impl->viewer->request();
}

RenderViewWidget::~RenderViewWidget() = default;

bool RenderViewWidget::setViewCubeLocale(const QString& locale)
{
    m_locale = locale;
    return true;
}

bool RenderViewWidget::setViewCubeRenderMode(const QString& mode)
{
    m_renderMode = mode;
    return true;
}

bool RenderViewWidget::setBackgroundColor(const QColor& color)
{
    if (!color.isValid()) {
        return false;
    }

    m_impl->clearColor = {static_cast<float>(color.redF()),
                          static_cast<float>(color.greenF()),
                          static_cast<float>(color.blueF()),
                          1.0f};

    if (m_impl->renderGraph) {
        m_impl->renderGraph->setClearValues(
            toVkClearColor(m_impl->clearColor), VkClearDepthStencilValue{1.0f, 0});
        if (m_impl->viewer) {
            m_impl->viewer->request();
        }
    }
    return true;
}
