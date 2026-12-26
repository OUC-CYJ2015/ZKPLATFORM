#include "RenderViewWidget.h"
#include "RenderPipeline_p.h"
#include "RenderTrace_p.h"
#include "RenderDeviceContext_p.h"
#include <vsg/core/Exception.h>
#include <vsg/vk/PhysicalDevice.h>
#include <QDebug>
#include <QEvent>
#include <QPointer>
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
    ViewportWindow(vsg::ref_ptr<ZKRender::ScheduledViewer> scheduled, vsg::ref_ptr<vsg::WindowTraits> traits)
        : vsgQt::Window(scheduled, traits), m_id(scheduled->viewId()) {}

protected:
    bool event(QEvent* e) override
    {
        if (!windowAdapter && e->type() == QEvent::PlatformSurface) return QWindow::event(e);
        const auto type = e->type();
        // Activate on user input, then let vsgQt translate the same press.
        if (type == QEvent::MouseButtonPress) requestActivate();
        const bool log = type == QEvent::Show || type == QEvent::Hide || type == QEvent::Expose ||
                         type == QEvent::Resize || type == QEvent::PlatformSurface;
        if (log) ZKRender::traceStage(m_id, "window.event.begin", 0, int(type));
        const bool handled = vsgQt::Window::event(e);
        if (log) ZKRender::traceStage(m_id, "window.event.end", 0, int(type));
        return handled;
    }

    void resizeEvent(QResizeEvent*) override
    {
        // The vsgQt base handler rebuilds the swapchain synchronously.
        // Only enqueue work here, even if Qt delivers a resize during present.
        ZKRender::traceStage(m_id, "window.resize.pending", 0, width(), height());
        if (viewer) static_cast<ZKRender::ScheduledViewer*>(viewer.get())->deferResize();
    }

    void exposeEvent(QExposeEvent* event) override
    {
        ZKRender::traceStage(m_id, "window.expose.begin", 0, width(), height());
        vsgQt::Window::exposeEvent(event);
        if (viewer && isExposed()) static_cast<ZKRender::ScheduledViewer*>(viewer.get())->deferResize();
        ZKRender::traceStage(m_id, "window.expose.end");
    }
private:
    const unsigned m_id;
};
}

struct RenderViewWidget::Impl
{
    vsg::ref_ptr<vsg::Device> device;
    ZKRender::RenderPipeline pipeline;
    QPointer<QWindow> input;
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
    const auto id = diagnosticId();
    ZKRender::traceStage(id, "window.create.begin");
    auto* window = new ViewportWindow(m_impl->pipeline.viewer(), traits);
    window->setObjectName(QStringLiteral("zk.render.input"));
    m_impl->input = window;
    QWidget* container = QWidget::createWindowContainer(window, this);
    // Avoid focus transfers between containers during simultaneous top-level shows.
    container->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(container);

    try {
        ZKRender::traceStage(id, "window.initialize.begin");
        window->initializeWindow();
        ZKRender::traceStage(id, "window.initialize.end");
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

        ZKRender::traceStage(id, "pipeline.initialize.begin");
        m_impl->pipeline.initialize(adapter);
        ZKRender::traceStage(id, "pipeline.initialize.end");
        if (!m_impl->pipeline.ready()) return;
        if (context && !context->accept(device)) {
            qWarning() << "ZKRender: viewport did not reuse the service device";
            return;
        }
        m_impl->device = device;
        m_impl->pipeline.viewer()->attach(window);
        ZKRender::traceStage(id, "window.create.end");
    } catch (const vsg::Exception& error) {
        qWarning() << "ZKRender: viewport initialization failed:" << error.result << error.message.c_str();
    }
}

RenderViewWidget::~RenderViewWidget() = default;

bool RenderViewWidget::isReady() const
{
    return m_impl->device && m_impl->pipeline.ready();
}

unsigned RenderViewWidget::diagnosticId() const
{
    return m_impl->pipeline.viewer()->viewId();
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

void RenderViewWidget::installInputEventFilter(QObject* filter)
{
    if (filter && m_impl->input) m_impl->input->installEventFilter(filter);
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
