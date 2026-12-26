#include "RenderViewWidget.h"
#include "RenderPipeline_p.h"
#include <vsgQt/Window.h>
#include <QColor>
#include <QThread>
#include <QVBoxLayout>

struct RenderViewWidget::Impl
{
    ZKRender::RenderPipeline pipeline;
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

    auto traits = vsg::WindowTraits::create();
    traits->windowTitle = "ZK RenderView";
    traits->width = 960;
    traits->height = 600;
    auto* window = new vsgQt::Window(m_impl->pipeline.viewer(), traits);
    QWidget* container = QWidget::createWindowContainer(window, this);
    container->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(container);

    window->initializeWindow();
    if (window->windowAdapter) m_impl->pipeline.initialize(window->windowAdapter);
}

RenderViewWidget::~RenderViewWidget() = default;

bool RenderViewWidget::isReady() const
{
    return m_impl->pipeline.ready();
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
