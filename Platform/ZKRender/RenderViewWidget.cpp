#include "DragOutline_p.h"
#include "RenderViewWidget.h"
#include "ViewCubeWindow_p.h"
#include "RenderPipeline_p.h"
#include "QualityPolicy_p.h"
#include "RenderTrace_p.h"
#include "RenderDeviceContext_p.h"
#include <vsg/core/Exception.h>
#include <vsg/vk/PhysicalDevice.h>
#include <QDebug>
#include <QElapsedTimer>
#include "ViewHistory_p.h"
#include "Selection_p.h"
#include "RectangleSelection_p.h"
#include <QComboBox>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QDialog>
#include <QFormLayout>
#include <QPainter>
#include <QEvent>
#include <QScreen>
#include <QApplication>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QRegion>
#include <QKeyEvent>
#include <QTimer>
#include <QPointer>
#include <vsgQt/Window.h>
#include <QColor>
#include <QThread>
#include <QVBoxLayout>

namespace
{
// A native, input-transparent outline above the embedded Vulkan window.
class ZoomOutline final : public QRasterWindow
{
public:
    explicit ZoomOutline(QWindow* parent) : QRasterWindow(parent)
    {
        setFlags(Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus | Qt::FramelessWindowHint);
    }
    void display(QRect area)
    {
        if (area.width()<5 || area.height()<5) { hide(); return; }
        setGeometry(area);
        QRect outer(QPoint(),area.size());
        setMask(QRegion(outer).subtracted(QRegion(outer.adjusted(2,2,-2,-2))));
        show();
        update();
    }
private:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.fillRect(QRect(QPoint(),size()),QColor("#38bcff"));
    }
};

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
    RenderQualityPreset requested = RenderQualityPreset::Automatic;
    RenderQualityPreset recommended = RenderQualityPreset::Performance;
    quint64 localMiB = 0;
    int samples = 1;
    QString gpuType;
    void configure(vsg::PhysicalDevice& gpu, vsg::WindowTraits& traits)
    {
        const auto& props = gpu.getProperties();
        gpuType = props.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? "integrated" :
                  props.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? "discrete" : "other";
        VkPhysicalDeviceMemoryProperties memory{};
        vkGetPhysicalDeviceMemoryProperties(gpu.vk(),&memory);
        localMiB = 0;
        for (uint32_t i=0;i<memory.memoryHeapCount;++i)
            if (memory.memoryHeaps[i].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)
                localMiB += memory.memoryHeaps[i].size/(1024*1024);
        recommended = ZKRender::recommend(props.deviceType,localMiB);
        requested = ZKRender::initialQuality(qgetenv("ZK_RENDER_QUALITY").toLower(),RenderQualityPreset::Automatic);
        const auto preset = requested==RenderQualityPreset::Automatic ? recommended : requested;
        traits.samples = ZKRender::supportedSamples(ZKRender::policy(preset).samples,
            props.limits.framebufferColorSampleCounts,props.limits.framebufferDepthSampleCounts);
    }
    vsg::ref_ptr<vsg::Device> device;
    ZKRender::RenderPipeline pipeline;
    QPointer<QWindow> input;
    QPointer<ZKRender::ViewCubeWindow> cube;
    QPointer<QObject> hostFilter;
    QPointer<ZKRender::SceneModel> scene;
    double windowMs = 0, deviceMs = 0, pipelineMs = 0;
    bool pending = false;
    ZKRender::ViewHistory history;
    QElapsedTimer wheelBurst;
    void checkpoint()
    {
        history.record(pipeline.viewState());
        wheelBurst.invalidate();
    }
    bool orbitSelection=false;
    double wheelScale=1.;
    bool whiteBackground=false;
    void syncCubeBackground()
    {
        if (!cube) return;
        const bool white=whiteBackground && !pipeline.layers().visible(ZKRender::SceneLayer::Atmosphere);
        if (cube->whiteBackground==white) return;
        cube->whiteBackground=white;
        cube->update();
    }
    QPointF lastMouse;
    bool customDrag=false,orbiting=false;
    bool clicking = false;
    bool selecting = false;
    ZKRender::SelectionFilter filter;
    QPointer<ZKRender::DragOutline> selectionOutline;
    QTimer preview, focusLoss, curveWatch;
    QElapsedTimer pressAge;
    Qt::KeyboardModifiers pressModifiers{};
    quint64 pressRevision = 0;
    qreal pressDpr = 1;
    QJsonObject pressCamera;
    bool framing=false, drawing=false;
    QPointer<ZoomOutline> outline;
    QCursor previousCursor;
    void cancelFrame()
    {
        if (!framing) return;
        framing=drawing=false;
        if (outline) outline->hide();
        if (input) input->setCursor(previousCursor);
    }
    QPointF press;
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
    setStyleSheet(QStringLiteral("RenderViewWidget { background-color:#1a1a1a; }"));
    // MDI activation can briefly hand native focus back to the frame on Windows.
    // Keep the original press only if focus returns before release.
    m_impl->focusLoss.setSingleShot(true);
    connect(&m_impl->focusLoss,&QTimer::timeout,this,[this] { cancelPendingSelection(); });
    connect(qApp,&QGuiApplication::applicationStateChanged,this,[this](Qt::ApplicationState state) {
        if (state!=Qt::ApplicationActive) cancelPendingSelection();
    });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    auto traits = context ? context->makeTraits() : vsg::WindowTraits::create();
    const auto preference = qgetenv("ZK_RENDER_GPU").toLower();
    if (preference=="integrated") traits->deviceTypePreferences = {VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU};
    else if (preference=="discrete") traits->deviceTypePreferences = {VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU};
    // Shared windows create their render pass in the native constructor.
    if (traits->device) m_impl->configure(*traits->device->getPhysicalDevice(),*traits);
    traits->windowTitle = "ZK RenderView";
    traits->width = 960;
    traits->height = 600;
    const auto id = diagnosticId();
    ZKRender::traceStage(id, "window.create.begin");
    auto* window = new ViewportWindow(m_impl->pipeline.viewer(), traits);
    window->setObjectName(QStringLiteral("zk.render.input"));
    m_impl->input = window;
    connect(window,&QWindow::screenChanged,this,[this](QScreen*) {
        cancelPendingSelection();
        m_impl->cancelFrame();
    });
    QWidget* container = QWidget::createWindowContainer(window, this);
    // Avoid focus transfers between containers during simultaneous top-level shows.
    container->setFocusPolicy(Qt::NoFocus);
    layout->addWidget(container);

    try {
        ZKRender::traceStage(id, "window.initialize.begin");
        QElapsedTimer timer;
        timer.start();
        window->initializeWindow();
        m_impl->windowMs = timer.nsecsElapsed()/1.e6;
        timer.restart();
        ZKRender::traceStage(id, "window.initialize.end");
        auto adapter = window->windowAdapter;
        if (!adapter) return;
        if (!traits->device) {
            auto physical = adapter->getOrCreatePhysicalDevice();
            if (!physical) return;
            m_impl->configure(*physical,*adapter->traits());
        }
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
        m_impl->deviceMs = timer.nsecsElapsed()/1.e6;
        timer.restart();
        m_impl->pipeline.initialize(adapter);
        m_impl->pipelineMs = timer.nsecsElapsed()/1.e6;
        ZKRender::traceStage(id, "pipeline.initialize.end");
        if (!m_impl->pipeline.ready()) return;
        if (context && !context->accept(device)) {
            qWarning() << "ZKRender: viewport did not reuse the service device";
            return;
        }
        if (context) m_impl->pipeline.setPool(context->geometry());
        m_impl->device = device;
        m_impl->samples = int(adapter->framebufferSamples());
        setQuality(m_impl->requested);
        qInfo() << "ZKRender GPU" << deviceName() << m_impl->gpuType << m_impl->localMiB
                << "MiB recommended" << int(recommendation()) << "samples" << sampleCount();
        m_impl->pipeline.viewer()->attach(window);
        ZKRender::traceStage(id, "window.create.end");
    } catch (const vsg::Exception& error) {
        qWarning() << "ZKRender: viewport initialization failed:" << error.result << error.message.c_str();
    }
}

RenderViewWidget::~RenderViewWidget()
{
    m_impl->pipeline.viewer()->afterFrame = {};
    delete m_impl->selectionOutline.data();
    delete m_impl->outline.data();
    delete m_impl->cube.data();
    if (m_impl->input) m_impl->input->removeEventFilter(this);
}

void RenderViewWidget::bindScene(ZKRender::SceneModel* scene)
{
    cancelPendingSelection();
    m_impl->scene = scene;
    m_impl->preview.setSingleShot(true);
    connect(&m_impl->preview,&QTimer::timeout,this,[this] {
        auto& d=*m_impl;
        if (!d.selecting || !d.input || !d.scene || !isReady() ||
            d.scene->revision()!=d.pressRevision || sceneRevision()!=d.pressRevision ||
            d.pressDpr!=d.input->devicePixelRatio() || d.pressCamera!=viewState()) { cancelPendingSelection(); return; }
        const auto size=d.input->size();
        const auto area=QRectF(d.press,d.lastMouse).normalized().intersected(QRectF(QPointF(),size));
        if (area.width()<3 || area.height()<3) {
            if (d.selectionOutline) d.selectionOutline->hide();
            return;
        }
        const bool reverse=d.lastMouse.x()<d.press.x();
        qsizetype hits=0;
        d.pipeline.selectionHits(*d.scene,d.filter,area,size,reverse,false,&hits);
        if (!d.selectionOutline) {
            d.selectionOutline=new ZKRender::DragOutline(d.input);
            d.selectionOutline->setObjectName("zk.selection.outline");
        }
        d.selectionOutline->display(area.toAlignedRect(),reverse,hits);
    });
    m_impl->input->installEventFilter(this);
    connect(&m_impl->curveWatch,&QTimer::timeout,this,
            [this,last=vsg::dmat4{},width=0.f,height=0.f]() mutable {
        auto& d=*m_impl;
        if (!d.scene || !isVisible() || !isReady() || d.pending || d.selecting) return;
        const auto* camera=d.pipeline.camera();
        const auto matrix=camera->projectionMatrix->transform()*camera->viewMatrix->transform();
        const auto vp=camera->getViewport();
        if (last==matrix && width==vp.width && height==vp.height) return;
        if (d.pipeline.syncScene(*d.scene,true)) {
            last=matrix;
            width=vp.width;
            height=vp.height;
        }
    });
    auto schedule = [this] {
        if (m_impl->scene && !m_impl->scene->grid().curves.isEmpty()) m_impl->curveWatch.start(80);
        else m_impl->curveWatch.stop();
        cancelPendingSelection();
        if (m_impl->pending) return;
        m_impl->pending = true;
        QTimer::singleShot(0, this, [this] {
            m_impl->pending = false;
            if (m_impl->scene) m_impl->pipeline.syncScene(*m_impl->scene);
        });
    };
    connect(scene, &ZKRender::SceneModel::changed, this, schedule);
    if (scene->revision()) schedule();
}

quint64 RenderViewWidget::uniqueGeometryBytes(const QVector<RenderViewWidget*>& views)
{
    QVector<const ZKRender::ChunkScene*> scenes;
    for (auto* view : views) {
        if (!view || !view->sharesDeviceWith(*views.first())) return 0;
        scenes.append(&view->m_impl->pipeline.chunks());
    }
    if (scenes.isEmpty()) return 0;
    const auto stats = ZKRender::ChunkScene::uniqueBuffers(views.first()->m_impl->device->deviceID,scenes);
    return stats.missing ? 0 : stats.reserved;
}

QJsonObject RenderViewWidget::sceneDiagnostics() const
{
    if (!isReady()) return {};
    const auto& p = m_impl->pipeline;
    const auto gpu = p.bufferStats(m_impl->device->deviceID);
    const auto& scene = p.chunks();
    const auto display = p.display();
    const auto stats = display ? display->stats : ZKRender::SceneDisplay::Stats{};
    const auto level = quality()==RenderQualityPreset::Automatic ? recommendation() : quality();
    return {{"gpuType",m_impl->gpuType},{"localHeapMiB",double(m_impl->localMiB)},
            {"recommended",int(recommendation())},{"quality",int(level)},{"samples",sampleCount()},
            {"targetSamples",ZKRender::policy(level).samples},{"lodPixels",ZKRender::policy(level).lodPixels},
            {"atmosphere",isLayerVisible(ZKRender::SceneLayer::Atmosphere)},
            {"shadowTriangles",p.shadowTriangles()},
            {"selectionResolveMs",scene.selectionResolveMs},{"tintBuildMs",scene.tintBuildMs},
            {"tintBoundsMs",scene.tintBoundsMs},{"fenceWaitMs",p.fenceWaitMs},
            {"submitMs",p.viewer()->submitMs},{"presentMs",p.viewer()->presentMs},
            {"highlightCount",double(scene.highlightCount)},{"blockTint",scene.blockTint},
            {"fullTintBlocks",double(scene.fullTintBlocks)},{"cachedTintBlocks",double(scene.cachedTintBlocks)},
            {"rebuiltTintBlocks",double(scene.rebuiltTintBlocks)},{"tintBytes",double(scene.tintBytes)},
            {"highlightReady",bool(scene.highlight) && scene.selectedBounds.valid()},
            {"culling",display && display->culling},{"lod",display && display->detail},
            {"displayBlocks",double(stats.blocks)},{"culledBlocks",double(stats.culled)},
            {"lodBlocks",double(stats.reduced)},{"submittedDraws",double(stats.draws)},
            {"submittedVertices",double(stats.vertices)},{"fullVertices",double(stats.fullVertices)},
            {"sharing",bool(scene.pool) && scene.instancing},
            {"sharedTransferMs",scene.transferMs},{"sharedTransferBytes",double(scene.transferBytes)},{"sharedBlocks",scene.sharedBlocks},
            {"builtBlocks",scene.rebuilt-scene.sharedBlocks},{"windowMs",m_impl->windowMs},{"deviceSurfaceMs",m_impl->deviceMs},
            {"pipelineMs",m_impl->pipelineMs},{"sceneSyncMs",p.syncMs},
            {"compileTransferMs",p.compileMs},{"sceneCpuMs",p.syncMs-p.compileMs},
            {"gpuRangeBytes",double(gpu.ranges)},{"gpuReservedBytes",double(gpu.reserved)},
            {"gpuBufferBytes",double(gpu.buffers)},{"gpuPoolBytes",double(gpu.allocations)},
            {"missingBuffers",gpu.missing}};
}

int RenderViewWidget::rebuiltBlocks() const
{
    return m_impl->pipeline.rebuiltBlocks();
}

quint64 RenderViewWidget::sceneRevision() const
{
    return m_impl->pipeline.sceneRevision();
}

QWindow* RenderViewWidget::snapInput() const { return m_impl->input.data(); }

const vsg::Camera* RenderViewWidget::snapCamera() const
{
    const auto& d=*m_impl;
    if (!isReady() || !d.scene || d.pending || d.framing || d.clicking || d.customDrag ||
        sceneRevision()!=d.scene->revision()) return nullptr;
    return d.pipeline.camera();
}

bool RenderViewWidget::snapAccepts(const QString& id) const
{
    if (!m_impl->scene) return false;
    const auto& objects=m_impl->scene->objects();
    const auto it=objects.constFind(id);
    return it!=objects.cend() && it->visible && m_impl->scene->layerVisible(it->layer) &&
           isLayerVisible(it->layer) && m_impl->filter.accepts(*it);
}

QString RenderViewWidget::objectAt(const QPoint& pos) const
{
    return objectAt(QPointF(pos));
}

QString RenderViewWidget::objectAt(const QPointF& pos) const
{
    if (QThread::currentThread() != thread() || !m_impl->input || !m_impl->scene ||
        sceneRevision() != m_impl->scene->revision()) return {};
    return m_impl->pipeline.pick(pos, m_impl->input->size());
}

bool RenderViewWidget::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != m_impl->input || !m_impl->scene) return false;
    if (m_impl->cube && (event->type()==QEvent::MouseButtonPress ||
        event->type()==QEvent::Wheel || event->type()==QEvent::KeyPress))
        m_impl->cube->cancel();
    if (event->type()==QEvent::FocusIn) m_impl->focusLoss.stop();
    const bool lostFocus=event->type()==QEvent::FocusOut || event->type()==QEvent::WindowDeactivate;
    if (lostFocus && m_impl->clicking && m_impl->pressAge.elapsed()<60 &&
        QGuiApplication::applicationState()==Qt::ApplicationActive) {
        if (!m_impl->focusLoss.isActive()) m_impl->focusLoss.start(60);
        return false;
    }
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    if (event->type()==QEvent::DevicePixelRatioChange) {
        cancelPendingSelection();
        m_impl->cancelFrame();
    }
#endif
    const bool synced=sceneRevision()==m_impl->scene->revision();
    const QSize logical=m_impl->input->size();
    if (event->type()==QEvent::Resize || event->type()==QEvent::Wheel ||
        event->type()==QEvent::Leave || event->type()==QEvent::Hide ||
        event->type()==QEvent::WindowDeactivate || event->type()==QEvent::FocusOut ||
        event->type()==QEvent::UngrabMouse)
        cancelPendingSelection();
    if (event->type()==QEvent::Hide || event->type()==QEvent::WindowDeactivate ||
        event->type()==QEvent::FocusOut || event->type()==QEvent::UngrabMouse) {
        m_impl->customDrag=false;
        m_impl->clicking=false;
    }
    if (event->type()==QEvent::Hide || event->type()==QEvent::WindowDeactivate ||
        event->type()==QEvent::Resize || (event->type()==QEvent::UngrabMouse && m_impl->drawing))
        m_impl->cancelFrame();
    if (m_impl->framing && event->type()==QEvent::KeyPress &&
        static_cast<QKeyEvent*>(event)->key()==Qt::Key_Tab) m_impl->cancelFrame();
    if (event->type()==QEvent::Wheel) {
        auto* wheel=static_cast<QWheelEvent*>(event);
        if (m_impl->framing) return true;
        const double steps=wheel->angleDelta().y() ? wheel->angleDelta().y()/120. : wheel->pixelDelta().y()/100.;
        if (!m_impl->wheelBurst.isValid() || m_impl->wheelBurst.elapsed()>300) m_impl->checkpoint();
        m_impl->wheelBurst.start();
        if (steps!=0. && m_impl->pipeline.zoomAt(wheel->position(),logical,.18*steps*m_impl->wheelScale,synced)) {
            wheel->accept();
            return true;
        }
    }
    if (event->type()==QEvent::KeyPress || event->type()==QEvent::KeyRelease ||
        event->type()==QEvent::ShortcutOverride) {
        auto* key = static_cast<QKeyEvent*>(event);
        if (key->key()==Qt::Key_Escape && m_impl->clicking) {
            if (event->type()==QEvent::KeyPress) cancelPendingSelection();
            key->accept();
            return true;
        }
        if (key->key()==Qt::Key_Escape && m_impl->framing) {
            if (event->type()==QEvent::KeyPress) m_impl->cancelFrame();
            key->accept();
            return true;
        }
        if (key->key()==Qt::Key_Home &&
            (key->modifiers()==Qt::NoModifier || key->modifiers()==Qt::ShiftModifier)) {
            key->accept();
            if (event->type()==QEvent::KeyPress && !key->isAutoRepeat()) {
                if (key->modifiers()==Qt::ShiftModifier) fitScene();
                else resetCamera();
            }
            return true;
        }
    }
    auto* mouse = dynamic_cast<QMouseEvent*>(event);
    if (!mouse) return false;
    const auto pos = mouse->position();
    if (m_impl->framing) {
        if (event->type()==QEvent::MouseButtonPress) {
            if (mouse->button()!=Qt::LeftButton) { m_impl->cancelFrame(); return true; }
            m_impl->press=pos;
            m_impl->drawing=true;
            m_impl->input->requestActivate();
        } else if (m_impl->drawing && event->type()==QEvent::MouseMove) {
            auto area=QRectF(m_impl->press,pos).normalized().intersected(QRectF(QPointF(),logical));
            m_impl->outline->display(area.toAlignedRect());
        } else if (m_impl->drawing && event->type()==QEvent::MouseButtonRelease) {
            m_impl->cancelFrame();
            m_impl->pipeline.zoomWindow(QRectF(m_impl->press,pos),logical,synced);
        }
        return true;
    }
    const bool press=event->type()==QEvent::MouseButtonPress || event->type()==QEvent::MouseButtonDblClick;
    if (press && m_impl->clicking) {
        cancelPendingSelection();
        return true;
    }
    if (event->type()==QEvent::MouseButtonDblClick && mouse->button()==Qt::MiddleButton) {
        m_impl->clicking=false;
        m_impl->customDrag=true;
        m_impl->lastMouse=pos;
        fitScene();
        return true;
    }
    if (press && !m_impl->customDrag) m_impl->checkpoint();
    using ZKRender::MouseGesture;
    const auto gesture=ZKRender::gesture(mouse->buttons(),mouse->modifiers());
    if (m_impl->customDrag || (press && gesture!=MouseGesture::Native)) {
        if (press) {
            if (mouse->button()!=Qt::LeftButton) m_impl->input->requestActivate();
            m_impl->clicking=!m_impl->customDrag && gesture==MouseGesture::Select && synced && isReady();
            if (m_impl->clicking) {
                m_impl->pressAge.start();
                m_impl->pressModifiers=mouse->modifiers();
                m_impl->pressDpr=m_impl->input->devicePixelRatio();
                m_impl->pressRevision=sceneRevision();
                m_impl->pressCamera=viewState();
            }
            m_impl->customDrag=true;
            m_impl->press=m_impl->lastMouse=pos;
            if (gesture==MouseGesture::Orbit)
                m_impl->pipeline.beginOrbit(pos,logical,synced,m_impl->orbitSelection);
            m_impl->orbiting=gesture==MouseGesture::Orbit;
        } else if (event->type()==QEvent::MouseMove) {
            if (m_impl->clicking && (pos-m_impl->press).manhattanLength()>=QApplication::startDragDistance())
                m_impl->selecting=true;
            if (m_impl->selecting && pos!=m_impl->lastMouse && !m_impl->preview.isActive())
                m_impl->preview.start(16);
            if (gesture==MouseGesture::Orbit && !m_impl->orbiting)
                m_impl->pipeline.beginOrbit(m_impl->lastMouse,logical,synced,m_impl->orbitSelection);
            m_impl->orbiting=gesture==MouseGesture::Orbit;
            if (gesture==MouseGesture::Pan || gesture==MouseGesture::Orbit)
                m_impl->pipeline.dragView(pos-m_impl->lastMouse,logical.height(),gesture==MouseGesture::Orbit);
            m_impl->lastMouse=pos;
        } else if (event->type()==QEvent::MouseButtonRelease) {
            const bool valid=m_impl->clicking && !m_impl->focusLoss.isActive() && mouse->button()==Qt::LeftButton && synced &&
                m_impl->pressDpr==m_impl->input->devicePixelRatio() &&
                m_impl->pressRevision==sceneRevision() && isReady() && m_impl->pressCamera==viewState();
            const bool drag=m_impl->selecting ||
                (pos-m_impl->press).manhattanLength()>=QApplication::startDragDistance();
            const auto area=QRectF(m_impl->press,pos).normalized().intersected(QRectF(QPointF(),logical));
            const bool inBounds=pos.x()>=0 && pos.y()>=0 && pos.x()<logical.width() && pos.y()<logical.height();
            cancelPendingSelection();
            if (valid && (drag ? area.width()>=3 && area.height()>=3 : inBounds)) {
                const auto hits=m_impl->pipeline.selectionHits(*m_impl->scene,m_impl->filter,
                    drag ? area : QRectF(pos,QSizeF(0,0)),logical,pos.x()<m_impl->press.x(),!drag);
                ZKRender::applySelection(*m_impl->scene,hits,ZKRender::selectionOp(m_impl->pressModifiers));
            }
            m_impl->customDrag=mouse->buttons()!=Qt::NoButton;
            m_impl->lastMouse=pos;
        }
        // Selection also needs the native press/release pair for vsgQt
        // keyboard focus. Never pass custom drag motion to the trackball.
        return mouse->button()!=Qt::LeftButton;
    }
    return false; // Keep native focus routing and trackball events intact.
}

bool RenderViewWidget::isReady() const
{
    return m_impl->device && m_impl->pipeline.ready();
}

RenderQualityPreset RenderViewWidget::quality() const { return m_impl->requested; }
RenderQualityPreset RenderViewWidget::recommendation() const { return m_impl->recommended; }
int RenderViewWidget::sampleCount() const { return m_impl->samples; }

bool RenderViewWidget::setQuality(RenderQualityPreset preset)
{
    if (QThread::currentThread()!=thread() || !isReady()) return false;
    const auto effective = preset==RenderQualityPreset::Automatic ? recommendation() : preset;
    const auto settings = ZKRender::policy(effective);
    if (!settings.lodPixels) return false;
    m_impl->pipeline.setQuality(settings,m_impl->scene.data());
    m_impl->syncCubeBackground();
    m_impl->requested = preset;
    return true;
}

QString RenderViewWidget::deviceName() const
{
    return isReady() ? QString::fromUtf8(m_impl->device->getPhysicalDevice()->getProperties().deviceName) : QString();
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
    if (QThread::currentThread() != thread() || !isReady()) return false;
    const bool old = isLayerVisible(layer);
    if (!m_impl->pipeline.setVisible(layer, visible)) return false;
    if (old != visible) cancelPendingSelection();
    if (old != visible && layer >= ZKRender::SceneLayer::Terrain &&
        m_impl->scene && !m_impl->scene->objects().isEmpty() &&
        !m_impl->pipeline.syncScene(*m_impl->scene)) {
        m_impl->pipeline.setVisible(layer, old);
        return false;
    }
    if (layer==ZKRender::SceneLayer::Atmosphere) m_impl->syncCubeBackground();
    return true;
}

bool RenderViewWidget::isLayerVisible(ZKRender::SceneLayer layer) const
{
    return isReady() && m_impl->pipeline.layers().visible(layer);
}

void RenderViewWidget::installInputEventFilter(QObject* filter)
{
    if (!filter || !m_impl->input) return;
    m_impl->hostFilter=filter;
    m_impl->input->installEventFilter(filter);
    if (m_impl->cube) m_impl->cube->installEventFilter(filter);
}

QJsonObject RenderViewWidget::viewState() const
{
    return QThread::currentThread()==thread() ? m_impl->pipeline.viewState() : QJsonObject{};
}

bool RenderViewWidget::restoreView(const QJsonObject& state)
{
    if (QThread::currentThread()!=thread() || !isReady()) return false;
    m_impl->cancelFrame();
    if (m_impl->cube) m_impl->cube->cancel();
    const auto before=viewState();
    if (!m_impl->pipeline.restoreView(state)) return false;
    m_impl->history.record(before);
    m_impl->wheelBurst.invalidate();
    return true;
}

bool RenderViewWidget::stepView(int delta)
{
    if (QThread::currentThread()!=thread() || !isReady()) return false;
    m_impl->cancelFrame();
    if (m_impl->cube) m_impl->cube->cancel();
    m_impl->checkpoint();
    if (!m_impl->history.canStep(delta)) return false;
    if (m_impl->pipeline.restoreView(m_impl->history.step(delta))) return true;
    m_impl->history.step(-delta);
    return false;
}

void RenderViewWidget::setMouseNavigation(int style,bool reverse,double sensitivity)
{
    if (QThread::currentThread()!=thread()) return;
    m_impl->orbitSelection=style==3;
    m_impl->wheelScale=(reverse ? -1. : 1.)*qBound(.25,sensitivity,3.);
    cancelPendingSelection();
    m_impl->customDrag=false;
}

void RenderViewWidget::configureSelectionFilter()
{
    using namespace ZKRender;
    cancelPendingSelection();
    QDialog dialog(window());
    dialog.setObjectName("zk.selection.filter");
    dialog.setWindowTitle(tr("选择过滤"));
    QFormLayout form(&dialog);
    QComboBox types,layers;
    layers.setObjectName("zk.selection.layers");
    types.addItem(tr("全部类型"),-1);
    types.addItem(tr("点"),int(Primitive::Point));
    types.addItem(tr("折线"),int(Primitive::Polyline));
    types.addItem(tr("三角网"),int(Primitive::TriangleMesh));
    types.addItem(tr("箱体"),int(Primitive::Box));
    types.addItem(tr("圆柱"),int(Primitive::Cylinder));
    layers.addItem(tr("全部可见图层"),-1);
    layers.addItem(tr("地形"),int(SceneLayer::Terrain));
    layers.addItem(tr("建筑"),int(SceneLayer::Buildings));
    layers.addItem(tr("设备"),int(SceneLayer::Equipment));
    layers.addItem(tr("分析"),int(SceneLayer::Analysis));
    layers.addItem(tr("辅助"),int(SceneLayer::Helpers));
    auto& filter=m_impl->filter;
    if (!filter.types.isEmpty()) types.setCurrentIndex(types.findData(int(*filter.types.cbegin())));
    if (!filter.layers.isEmpty()) layers.setCurrentIndex(layers.findData(int(*filter.layers.cbegin())));
    QComboBox business;
    business.addItem(tr("全部对象类型"));
    QSet<QString> names{filter.objectType};
    if (m_impl->scene)
        for (const auto& o:m_impl->scene->objects())
            names.insert(o.attributes.value("objectType").toString());
    names.remove(QString());
    auto sorted=names.values();
    sorted.sort();
    business.addItems(sorted);
    if (!filter.objectType.isEmpty()) business.setCurrentIndex(sorted.indexOf(filter.objectType)+1);
    form.addRow(tr("对象类型"),&business);
    form.addRow(tr("当前视口图元类型"),&types);
    form.addRow(tr("当前视口图层"),&layers);
    QDialogButtonBox buttons(QDialogButtonBox::Ok|QDialogButtonBox::Cancel|QDialogButtonBox::Reset);
    connect(&buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    connect(&buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons.button(QDialogButtonBox::Reset),&QPushButton::clicked,&dialog,[&] {
        business.setCurrentIndex(0);
        types.setCurrentIndex(0);
        layers.setCurrentIndex(0);
    });
    form.addRow(&buttons);
    if (dialog.exec()!=QDialog::Accepted) return;
    filter={};
    if (business.currentIndex()>0) filter.objectType=business.currentText();
    if (types.currentIndex()>0) filter.types.insert(Primitive(types.currentData().toInt()));
    if (layers.currentIndex()>0) filter.layers.insert(SceneLayer(layers.currentData().toInt()));
}

void RenderViewWidget::cancelPendingSelection()
{
    if (QThread::currentThread()!=thread()) return;
    if (m_impl->clicking) m_impl->customDrag=false;
    m_impl->focusLoss.stop();
    m_impl->preview.stop();
    if (m_impl->selectionOutline) m_impl->selectionOutline->hide();
    m_impl->clicking=m_impl->selecting=false;
}

void RenderViewWidget::beginWindowZoom()
{
    if (QThread::currentThread()!=thread() || !isReady() || !m_impl->input || !m_impl->scene) return;
    if (m_impl->cube) m_impl->cube->cancel();
    if (m_impl->framing) { m_impl->cancelFrame(); return; }
    cancelPendingSelection();
    if (!m_impl->outline) {
        m_impl->outline=new ZoomOutline(m_impl->input);
        m_impl->outline->setObjectName("zk.zoom.outline");
    }
    m_impl->previousCursor=m_impl->input->cursor();
    m_impl->clicking=false;
    m_impl->checkpoint();
    m_impl->framing=true;
    m_impl->input->setCursor(Qt::CrossCursor);
    m_impl->input->requestActivate();
}

bool RenderViewWidget::refreshScene()
{
    if (QThread::currentThread() != thread() || !isReady() || !m_impl->scene) return false;
    if (!m_impl->pipeline.syncScene(*m_impl->scene)) return false;
    update();
    return true;
}

bool RenderViewWidget::fitSelection()
{
    if (QThread::currentThread()!=thread() || !m_impl->scene ||
        sceneRevision()!=m_impl->scene->revision()) return false;
    m_impl->cancelFrame();
    if (m_impl->cube) m_impl->cube->cancel();
    m_impl->checkpoint();
    return m_impl->pipeline.fitSelection();
}

bool RenderViewWidget::isOrthographic() const
{
    return QThread::currentThread()==thread() && m_impl->pipeline.parallel();
}

bool RenderViewWidget::setOrthographic(bool enabled)
{
    if (QThread::currentThread()!=thread()) return false;
    m_impl->cancelFrame();
    if (m_impl->cube) m_impl->cube->cancel();
    m_impl->checkpoint();
    return m_impl->pipeline.setParallel(enabled);
}

bool RenderViewWidget::copyCameraFrom(const RenderViewWidget& source)
{
    if (&source==this || QThread::currentThread()!=thread() || thread()!=source.thread()) return false;
    if (m_impl->cube) m_impl->cube->cancel();
    m_impl->cancelFrame();
    m_impl->checkpoint();
    return m_impl->pipeline.copyView(source.m_impl->pipeline);
}

bool RenderViewWidget::standardView(int x,int y,int z)
{
    if (QThread::currentThread()!=thread() || !isReady() || x<-1 || x>1 || y<-1 || y>1 ||
        z<-1 || z>1 || !(x || y || z)) return false;
    m_impl->cancelFrame();
    m_impl->checkpoint();
    auto pose=ZKRender::Nav::standard({float(x),float(y),float(z)});
    if (m_impl->cube) pose=m_impl->cube->options.frameRotation*pose;
    if (!m_impl->cube) return m_impl->pipeline.orient(pose);
    m_impl->cube->change(pose,true);
    return true;
}

void RenderViewWidget::resetCamera()
{
    if (QThread::currentThread()!=thread()) return;
    if (m_impl->cube) m_impl->cube->cancel();
    m_impl->cancelFrame();
    m_impl->checkpoint();
    if (m_impl->cube && !m_impl->cube->options.homeState.isEmpty() &&
        m_impl->pipeline.restoreView(m_impl->cube->options.homeState)) {
        m_impl->cube->sync(m_impl->pipeline.orientation());
        const auto notify=m_impl->cube->options.projectionChanged;
        if (notify) notify(isOrthographic());
        return;
    }
    m_impl->pipeline.resetCamera();
}

bool RenderViewWidget::fitScene()
{
    if (QThread::currentThread()!=thread() || !m_impl->scene ||
        sceneRevision()!=m_impl->scene->revision()) return false;
    if (m_impl->cube) m_impl->cube->cancel();
    m_impl->cancelFrame();
    m_impl->checkpoint();
    return m_impl->pipeline.fitScene();
}

QJsonObject RenderViewWidget::cameraDiagnostics() const
{
    if (QThread::currentThread()!=thread()) return {};
    return m_impl->pipeline.cameraDiagnostics();
}

void RenderViewWidget::configureViewCube(const ZKRender::ViewCubeOptions& options)
{
    if (QThread::currentThread()!=thread() || !isReady() || !m_impl->input) return;
    if (!m_impl->cube) {
        auto* cube = new ZKRender::ViewCubeWindow(m_impl->input);
        m_impl->cube=cube;
        if (m_impl->hostFilter) cube->installEventFilter(m_impl->hostFilter);
        cube->started=[this]{ m_impl->checkpoint(); };
        cube->home=[this]{ resetCamera(); };
        cube->fit=[this]{ if (m_impl->scene && sceneRevision()==m_impl->scene->revision()) m_impl->pipeline.fitScene(); };
        cube->apply=[this](QQuaternion pose){
            m_impl->cancelFrame();
            if (m_impl->pipeline.orient(pose) && m_impl->cube) m_impl->cube->sync(pose);
        };
        m_impl->pipeline.viewer()->afterFrame=[this]{
            if (m_impl->cube) m_impl->cube->sync(m_impl->pipeline.orientation());
        };
        cube->sync(m_impl->pipeline.orientation());
    }
    auto* cube=m_impl->cube.data();
    m_impl->syncCubeBackground();
    cube->options=options;
    cube->english=m_locale.startsWith("en");
    cube->material=m_renderMode=="material";
    cube->place();
    cube->show();
}

bool RenderViewWidget::setViewCubeLocale(const QString& locale)
{
    if (QThread::currentThread()!=thread()) return false;
    m_locale = locale;
    if (m_impl->cube) {
        m_impl->cube->english=locale.startsWith("en");
        m_impl->cube->update();
    }
    return true;
}

bool RenderViewWidget::setViewCubeRenderMode(const QString& mode)
{
    if (QThread::currentThread()!=thread()) return false;
    m_renderMode = mode;
    if (m_impl->cube) {
        m_impl->cube->material=mode=="material";
        m_impl->cube->update();
    }
    return true;
}

bool RenderViewWidget::setBackgroundColor(const QColor& color)
{
    if (QThread::currentThread() != thread() || !color.isValid()) return false;
    if (!m_impl->pipeline.setBackground(VkClearColorValue{{
        static_cast<float>(color.redF()), static_cast<float>(color.greenF()),
        static_cast<float>(color.blueF()), 1.0f}})) return false;
    m_impl->whiteBackground=color.rgb()==qRgb(255,255,255);
    m_impl->syncCubeBackground();
    return true;
}
