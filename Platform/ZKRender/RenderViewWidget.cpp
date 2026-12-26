#include "RenderViewWidget.h"
#include "RenderPipeline_p.h"
#include "RenderDeviceContext_p.h"
#include <vsg/core/Exception.h>
#include <vsg/vk/PhysicalDevice.h>
#include <QDebug>
#include <QEvent>
#include <vsgQt/Window.h>
#include <QColor>
#include <QThread>
#include <QVBoxLayout>

namespace
{
// vsgQt 0.4.0 assumes an adapter exists during native surface teardown.
// Initialization can fail before Window::create returns one.
class ViewportWindow final : public vsgQt::Window
{
public:
    using vsgQt::Window::Window;
protected:
    bool event(QEvent* e) override
    {
        if (!windowAdapter && e->type() == QEvent::PlatformSurface) return QWindow::event(e);
        return vsgQt::Window::event(e);
    }
};
}

struct RenderViewWidget::Impl
{
    vsg::ref_ptr<vsg::Device> device;
    ZKRender::RenderPipeline pipeline;
};

RenderViewWidget::RenderViewWidget(QWidget* parent)
    : RenderViewWidget(parent, nullptr)
{
}

RenderViewWidget::RenderViewWidget(QWidget* parent, ZKRender::RenderDeviceContext* context)
    : QWidget(parent)
    , m_impl(new Impl)
    , m_locale(QStringLiteral("zh-CN"))
    , m_renderMode(QStringLiteral("text"))
{
    setMinimumSize(320, 240);
    setStyleSheet(QStringLiteral("background-color:#1a1a1a;"));

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    auto traits = context ? context->makeTraits() : vsg::WindowTraits::create();
    traits->windowTitle = "ZK RenderView";
    traits->width = 960;
    traits->height = 600;
    auto* window = new ViewportWindow(m_impl->pipeline.viewer(), traits);
    QWidget* container = QWidget::createWindowContainer(window, this);
    container->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(container);

    try {
        window->initializeWindow();
        auto adapter = window->windowAdapter;
        if (!adapter) return;
        auto device = adapter->getOrCreateDevice();
        if (!device) return;

        // A shared logical device must already own both queues for this surface.
        auto surface = adapter->getOrCreateSurface();
        if (!surface) return;
        const auto [graphics, present] = device->getPhysicalDevice()->getQueueFamily(
            traits->queueFlags, surface.get());
        if (graphics < 0 || present < 0 || !device->getQueue(graphics) || !device->getQueue(present)) {
            qWarning() << "ZKRender: no compatible graphics/present queues for viewport";
            return;
        }

        m_impl->pipeline.initialize(adapter);
        if (!m_impl->pipeline.ready()) return;
        if (context && !context->accept(device)) {
            qWarning() << "ZKRender: viewport did not reuse the service device";
            return;
        }
        m_impl->device = device;
        m_impl->pipeline.viewer()->attach(window);
    } catch (const vsg::Exception& error) {
        qWarning() << "ZKRender: viewport initialization failed:" << error.result << error.message.c_str();
    }
}

RenderViewWidget::~RenderViewWidget() = default;

bool RenderViewWidget::isReady() const
{
    return m_impl->device && m_impl->pipeline.ready();
}

quint64 RenderViewWidget::completedFrames() const
{
    return m_impl->pipeline.viewer()->completedFrames();
}

bool RenderViewWidget::sharesDeviceWith(const RenderViewWidget& other) const
{
    return isReady() && other.isReady() && m_impl->device == other.m_impl->device;
}

bool RenderViewWidget::setLayerContent(ZKRender::SceneLayer layer, vsg::Node* node)
{
    return QThread::currentThread() == thread() && m_impl->pipeline.replace(layer, node);
}

bool RenderViewWidget::hasLayerContent(ZKRender::SceneLayer layer) const
{
    return m_impl->pipeline.layers().content(layer) != nullptr;
}

bool RenderViewWidget::setLayerVisible(ZKRender::SceneLayer layer, bool visible)
{
    return QThread::currentThread() == thread() && m_impl->pipeline.setVisible(layer, visible);
}

bool RenderViewWidget::isLayerVisible(ZKRender::SceneLayer layer) const
{
    return isReady() && m_impl->pipeline.layers().visible(layer);
}

void RenderViewWidget::resetCamera()
{
    if (QThread::currentThread() == thread()) m_impl->pipeline.resetCamera();
}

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
    if (QThread::currentThread() != thread() || !color.isValid()) return false;
    return m_impl->pipeline.setBackground(VkClearColorValue{{
        static_cast<float>(color.redF()), static_cast<float>(color.greenF()),
        static_cast<float>(color.blueF()), 1.0f}});
}
