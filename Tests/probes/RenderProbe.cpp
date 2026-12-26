#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include "TestWatchdog.h"
#include "ZKRender.h"
#include <vsg/all.h>
#include <vsgQt/Viewer.h>
#include <vsgQt/Window.h>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QScreen>
#include <QGridLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTimer>
#include <QVariant>
#include <QVBoxLayout>
#include <QWidget>
#include "ProbeTrace.h"
#include "TimeoutDump.h"
#include <cstdlib>
#include <exception>
#include <memory>
#include <stdexcept>
#include <vector>

namespace
{
using namespace std::chrono_literals;
void require(bool condition, const char* text)
{
    if (!condition) throw std::runtime_error(text);
}

// Isolate native adapters from vsgQt's automatic resize -> swapchain creation.
// EX07 initializes its swapchains explicitly after all windows are exposed.
class AdapterWindow final : public vsgQt::Window
{
public:
    using vsgQt::Window::Window;
protected:
    void resizeEvent(QResizeEvent*) override {}
    bool event(QEvent* e) override
    {
        if (!windowAdapter && e->type() == QEvent::PlatformSurface) return QWindow::event(e);
        return vsgQt::Window::event(e);
    }
};

struct BasicWindows
{
    vsg::ref_ptr<vsgQt::Viewer> viewer;
    vsg::ref_ptr<vsg::Device> device;
    std::vector<std::unique_ptr<QWidget>> hosts;
    std::vector<QWindow*> children;
    std::vector<AdapterWindow*> adapters;

    void create(int mode)
    {
        if (mode == 7) {
            viewer = vsgQt::Viewer::create();
            viewer->continuousUpdate = false;
        }
        for (int i = 0; i < 5; ++i) {
            std::fprintf(stderr, "create host=%d\n", i + 1);
            auto& host = hosts.emplace_back(std::make_unique<QWidget>());
            host->resize(320, 240);
            if (mode != 1) {
                QWindow* child = nullptr;
                if (mode == 2) child = new QWindow;
                else {
                    auto traits = vsg::WindowTraits::create();
                    traits->device = device;
                    traits->width = 320;
                    traits->height = 240;
                    auto* w = new AdapterWindow(viewer, traits);
                    adapters.push_back(w);
                    child = w;
                }
                auto* layout = new QVBoxLayout(host.get());
                layout->setContentsMargins(0, 0, 0, 0);
                layout->addWidget(QWidget::createWindowContainer(child, host.get()));
                children.push_back(child);
                if (mode >= 3) {
                    auto* w = adapters.back();
                    w->initializeWindow();
                    auto adapter = w->windowAdapter;
                    require(bool(adapter), "adapter initialization failed");
                    if (mode >= 4) {
                        auto current = adapter->getOrCreateDevice();
                        require(current && (!device || current == device), "devices differ");
                        device = current;
                    }
                }
            }
            host->show();
            std::fprintf(stderr, "shown host=%d winId=%llu\n", i + 1,
                         static_cast<unsigned long long>(host->winId()));
        }
    }

    bool exposed() const
    {
        for (const auto& host : hosts)
            if (!host->windowHandle() || !host->windowHandle()->isExposed()) return false;
        for (auto* child : children)
            if (!child->isExposed()) return false;
        return true;
    }

    void verifyIdle(int mode)
    {
        for (auto* w : adapters) {
            auto adapter = w->windowAdapter;
            require(adapter && !adapter->getSwapchain(), "unexpected swapchain");
            require(mode == 3 ? !adapter->getDevice() : adapter->getDevice() == device,
                    "unexpected device state");
        }
    }

    void renderTogether()
    {
        vsg::CommandGraphs graphs;
        for (auto* w : adapters) {
            auto window = w->windowAdapter;
            require(window && window->visible(), "VSG window hidden");
            window->getOrCreateRenderPass();
            window->resize();
            const auto size = window->extent2D();
            require(size.width && size.height, "empty extent");
            auto camera = vsg::Camera::create(
                vsg::Perspective::create(45.0, double(size.width) / size.height, 0.1, 1000.0),
                vsg::LookAt::create(), vsg::ViewportState::create(size));
            graphs.push_back(vsg::createCommandGraphForView(window, camera, vsg::Group::create()));
        }
        viewer->assignRecordAndSubmitTaskAndPresentation(graphs);
        require(viewer->windows().size() == 5 && viewer->presentations.size() == 1 &&
                viewer->presentations.front()->windows.size() == 5, "expected one five-window presentation");
        std::fprintf(stderr, "shared viewer compile\n");
        viewer->compile();
        std::fprintf(stderr, "shared viewer acquire\n");
        require(viewer->advanceToNextFrame(), "frame advance failed");
        viewer->handleEvents();
        viewer->update();
        std::fprintf(stderr, "shared viewer submit\n");
        for (auto& task : viewer->recordAndSubmitTasks) {
            for (auto& graph : task->commandGraphs) graph->reset();
            require(task->submit(vsg::ref_ptr<vsg::FrameStamp>(viewer->getFrameStamp())) == VK_SUCCESS &&
                    task->fence() && !task->fence()->dependentCommandBuffers().empty(), "empty or failed submission");
        }
        for (auto& window : viewer->windows())
            require(window->visible() && window->imageIndex() < window->numFrames(), "missing acquired image");
        std::fprintf(stderr, "shared viewer present\n");
        require(viewer->presentations.front()->present() == VK_SUCCESS, "presentation failed");
        std::fprintf(stderr, "one presentation accepted for five swapchains\n");
    }
};

void pollOnce();

enum class Variant { Original, Strong, NoFocus, Click, Passive, Serial, Grid, Candidate };

// Probe-only candidate. The container does not claim focus at show time.
// A mouse press on the embedded window explicitly activates that window.
class ActivateOnPress : public QObject
{
    bool eventFilter(QObject* target, QEvent* e) override
    {
        if (e->type() == QEvent::MouseButtonPress)
            static_cast<QWindow*>(target)->requestActivate();
        return false;
    }
};

template<class T>
void deliver(vsgQt::Window* window, QEvent& event)
{
    require(window && window->windowAdapter, "input target missing");
    auto& events = window->windowAdapter->bufferedEvents;
    const auto size = events.size();
    QCoreApplication::sendEvent(window, &event);
    require(events.size() > size && dynamic_cast<T*>(events.back().get()), "input not translated by vsgQt");
}

// Use the same first-window warmup and batch requests as T3/T5.
class Batch
{
    std::unique_ptr<IRenderViewService> service{ZKRender::createRenderViewService()};
    std::vector<RenderViewWidget*> views;
    std::vector<quint64> before;
    vsg::ref_ptr<vsg::Group> terrain = vsg::Group::create();
    int mode;
    int phase = 0;
    int count;
    QRect screen;
    QString firstId;
    Variant variant;
    std::unique_ptr<QWidget> host;
    QGridLayout* grid = nullptr;
    ActivateOnPress activate;
    std::vector<vsgQt::Window*> children;

    void add()
    {
        const auto previous = variant == Variant::Candidate ? QGuiApplication::allWindows() : QWindowList{};
        const auto id = service->create();
        auto* v = qobject_cast<RenderViewWidget*>(service->widget(id));
        require(v && v->isReady(), "viewport not ready");
        const int i = static_cast<int>(views.size());
        if (!i) firstId = id;
        if (i) {
            require(v->sharesDeviceWith(*views.front()), "device not shared");
            require(v->setLayerContent(ZKRender::SceneLayer::Terrain, terrain.get()) &&
                    v->setLayerVisible(ZKRender::SceneLayer::Terrain, false), "terrain setup failed");
        }
        if (mode == 6) {
            v->resize(320, 240);
            v->move(screen.x() + (i % 3) * (screen.width() / 3) + 5,
                    screen.y() + (i / 3) * (screen.height() / 2) + 5);
        }
        if (variant != Variant::Original) {
            auto* item = v->layout() ? v->layout()->itemAt(0) : nullptr;
            auto* container = item ? item->widget() : nullptr;
            require(container && container->focusPolicy() == Qt::StrongFocus, "unexpected production container");
            if (variant == Variant::NoFocus || variant == Variant::Candidate)
                container->setFocusPolicy(Qt::NoFocus);
            if (variant == Variant::Click) container->setFocusPolicy(Qt::ClickFocus);
            if (variant == Variant::Passive) v->setAttribute(Qt::WA_ShowWithoutActivating);
            if (variant == Variant::Grid) {
                grid->addWidget(v, i/3, i%3);
                require(!v->isWindow() && v->window() == host.get(), "grid reparent failed");
            }
            if (variant == Variant::Candidate) {
                for (auto* w : QGuiApplication::allWindows()) {
                    if (previous.contains(w)) continue;
                    if (auto* child = dynamic_cast<vsgQt::Window*>(w)) {
                        child->installEventFilter(&activate);
                        children.push_back(child);
                    }
                }
                require(children.size() == views.size()+1, "cannot identify embedded input window");
            }
            std::fprintf(stderr, "view=%u container=%p policy=%d passive=%d top=%p\n",
                         v->diagnosticId(), static_cast<void*>(container), int(container->focusPolicy()),
                         int(v->testAttribute(Qt::WA_ShowWithoutActivating)), static_cast<void*>(v->window()));
        }
        if (grid && !i) host->show();
        if (!i || mode != 5) service->show(id);
        views.push_back(v);
        std::fprintf(stderr, "host=%d view=%u visible=%d\n", i + 1, v->diagnosticId(), int(v->isVisible()));
    }

public:
    Batch(int n, int size, Variant test) :
        mode(n), count(size), screen(QGuiApplication::primaryScreen()->availableGeometry()), variant(test)
    {
        if (variant == Variant::Grid) {
            host = std::make_unique<QWidget>();
            grid = new QGridLayout(host.get());
            grid->setContentsMargins(0, 0, 0, 0);
            grid->setSpacing(0);
            host->resize(960, count == 3 ? 240 : 480);
        }
    }

    void checkInput(TestWatchdog& watchdog)
    {
        if (variant != Variant::Candidate) return;
        // Return to the first view to check that focus is transferable in both directions.
        for (std::size_t i = 0; i <= children.size(); ++i) {
            const auto index = i % children.size();
            auto* child = children[index];
            auto* view = views[index];
            watchdog.arm(3s, "input view " + std::to_string(view->diagnosticId()));
            const QPointF point(30, 30);
            const QPointF global = child->mapToGlobal(point);
            QMouseEvent press(QEvent::MouseButtonPress, point, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QMouseEvent release(QEvent::MouseButtonRelease, point, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
            deliver<vsg::ButtonPressEvent>(child, press);
            deliver<vsg::ButtonReleaseEvent>(child, release);
            QElapsedTimer wait;
            wait.start();
            do { pollOnce(); } while (QGuiApplication::focusWindow() != child && wait.elapsed() < 1000);
            auto* focused = dynamic_cast<vsgQt::Window*>(QGuiApplication::focusWindow());
            require(focused == child, "click did not focus target");
            const auto frame = view->completedFrames();
            QKeyEvent down(QEvent::KeyPress, Qt::Key_Left, Qt::NoModifier);
            QKeyEvent up(QEvent::KeyRelease, Qt::Key_Left, Qt::NoModifier);
            deliver<vsg::KeyPressEvent>(focused, down);
            deliver<vsg::KeyReleaseEvent>(focused, up);
            do { pollOnce(); } while (view->completedFrames() <= frame);
            std::fprintf(stderr, "input PASS view=%u mouse key focus frame\n", view->diagnosticId());
        }
    }

    void begin()
    {
        ++phase;
        if (phase == 1) add();
        if (phase == 2) {
            auto* first = views.front();
            using ZKRender::SceneLayer;
            require(first->setLayerContent(SceneLayer::Clouds, terrain.get()) &&
                    service->setCloudEnabled(firstId, false) &&
                    first->setLayerContent(SceneLayer::Clouds, vsg::Group::create().get()) &&
                    !first->isLayerVisible(SceneLayer::Clouds) &&
                    service->setCloudEnabled(firstId, true), "cloud setup failed");
            require(first->setLayerContent(SceneLayer::Terrain, terrain.get()), "terrain failed");
            first->resetCamera();
        }
        if (phase == 3) {
            require(views.front()->setLayerContent(ZKRender::SceneLayer::Clouds, nullptr), "cloud clear failed");
            for (int i = 1; i < count; ++i) {
                add();
                if (variant == Variant::Serial) {
                    auto* target = views.back();
                    target->resetCamera();
                    do { pollOnce(); } while (!target->completedFrames());
                    std::fprintf(stderr, "serial ready view=%u\n", target->diagnosticId());
                }
            }
        }
        before.clear();
        for (auto* v : views) {
            before.push_back(v->completedFrames());
            v->resetCamera();
        }
        std::fprintf(stderr, "batch phase=%d queued=%zu\n", phase, views.size());
    }

    bool progressed() const
    {
        for (std::size_t i = 0; i < views.size(); ++i) {
            if (mode == 5 && i) {
                require(!views[i]->isVisible() && views[i]->completedFrames() == 0, "hidden window rendered");
            } else if (views[i]->completedFrames() <= before[i]) return false;
        }
        if (mode == 6) {
            for (auto* v : views) {
                const auto box = v->frameGeometry();
                require(screen.contains(box), "placement outside available screen");
                for (auto* other : views)
                    require(v == other || !box.intersects(other->frameGeometry()), "windows overlap");
            }
        }
        for (auto* v : views)
            std::fprintf(stderr, "progress view=%u frames=%llu\n", v->diagnosticId(),
                         static_cast<unsigned long long>(v->completedFrames()));
        return true;
    }
};

void pollOnce()
{
    QEventLoop loop;
    QTimer::singleShot(10, &loop, &QEventLoop::quit);
    loop.exec();
}

void run(int mode, int count, Variant variant, QApplication& app, TestWatchdog& watchdog)
{
    if (mode <= 4 || mode == 7) {
        BasicWindows basic;
        basic.create(mode);
        watchdog.arm(5s, "exposure and event-loop heartbeat");
        QElapsedTimer clock;
        clock.start();
        int ticks = 0;
        do {
            pollOnce();
            ++ticks;
        } while (clock.elapsed() < 300 || !basic.exposed());
        std::fprintf(stderr, "all exposed ticks=%d\n", ticks);
        require(ticks >= 5, "insufficient GUI progress");
        if (mode == 7) {
            watchdog.arm(5s, "single viewer frame");
            basic.renderTogether();
            pollOnce();
        } else basic.verifyIdle(mode);
        watchdog.arm(5s, "window teardown");
        return;
    }

    Batch batch(mode, count, variant);
    if (mode != 8) {
        for (int phase = 1; phase <= 3; ++phase) {
            watchdog.arm(8s, "create phase " + std::to_string(phase));
            batch.begin();
            watchdog.arm(3s, "nested frame phase " + std::to_string(phase));
            do { pollOnce(); } while (!batch.progressed());
            if (mode == 5 && phase == 3) {
                for (int i = 0; i < 15; ++i) pollOnce();
                require(batch.progressed(), "hidden batch changed");
            }
        }
    } else {
        int phase = 0;
        std::exception_ptr failure;
        QTimer tick;
        tick.setInterval(10);
        QObject::connect(&tick, &QTimer::timeout, &app, [&] {
            try {
                if (phase && !batch.progressed()) return;
                if (phase == 3) { tick.stop(); app.exit(0); return; }
                watchdog.arm(8s, "create phase " + std::to_string(++phase));
                batch.begin();
                watchdog.arm(3s, "main loop frame phase " + std::to_string(phase));
            } catch (...) { failure = std::current_exception(); tick.stop(); app.exit(1); }
        });
        tick.start();
        const int result = app.exec();
        if (failure) std::rethrow_exception(failure);
        require(result == 0 && phase == 3 && !tick.isActive(), "unexpected application exit");
    }
    batch.checkInput(watchdog);
    watchdog.arm(5s, "service teardown");
}
}

int main(int argc, char** argv)
{
    std::setvbuf(stderr, nullptr, _IONBF, 0);
    const std::string name = argc == 2 ? argv[1] : "";
    const bool series = name.size() == 2 && (name[0] == 'T' || name[0] == 'Q') &&
                        name[1] >= '1' && name[1] <= '5';
    Variant variant = Variant::Original;
    if (!name.empty() && (name.back() == '3' || name.back() == '5')) {
        const auto prefix = name.substr(0, name.size()-1);
        if (prefix == "Strong") variant = Variant::Strong;
        if (prefix == "NoFocus") variant = Variant::NoFocus;
        if (prefix == "Click") variant = Variant::Click;
        if (prefix == "Passive") variant = Variant::Passive;
        if (prefix == "Serial") variant = Variant::Serial;
        if (prefix == "Grid") variant = Variant::Grid;
        if (prefix == "Candidate") variant = Variant::Candidate;
    }
    const bool focus = variant != Variant::Original;
    if (!focus && !series && (name.size() != 4 || name.compare(0, 3, "EX0") || name[3] < '1' || name[3] > '8')) {
        std::fprintf(stderr, "Usage: ZKRenderProbe EX01..EX08 | T1..T5 | Q1..Q5 | Strong/NoFocus/Click/Passive/Serial/Grid/Candidate + 3/5\n");
        return 1;
    }
    const int mode = (series || focus) ? 9 : name[3] - '0';
    const int count = (series || focus) ? name.back() - '0' : 5;
    std::fprintf(stderr, "START %s\n", name.c_str());
    {
        QApplication app(argc, argv);
        app.setQuitOnLastWindowClosed(false);
        if (series) {
            app.setProperty("_zkProbeQueuedDispatch", name[0] == 'Q');
            std::fprintf(stderr, "views=%d dispatch=%s\n", count, name[0]=='Q' ? "queued" : "timer");
        }
        ProbeTrace trace;
        trace.install(app);
        qputenv("ZK_RENDER_TRACE", "1");
        auto* screen = app.primaryScreen();
        const auto platform = app.platformName();
        std::fprintf(stderr, "Qt %s platform=%s\n", qVersion(), qPrintable(platform));
        if (!screen || (mode >= 3 && (platform == "offscreen" || platform == "minimal")) ||
            (mode == 6 && (screen->availableGeometry().width() < 1020 ||
                           screen->availableGeometry().height() < 580))) {
            std::fprintf(stderr, "RESULT %s UNSUPPORTED display\n", name.c_str());
            return 3;
        }
#ifdef _WIN32
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        GetStartupInfoW(&startup);
        std::fprintf(stderr, "useShowWindow=%d showWindow=%u pid=%lu\n",
                     int(bool(startup.dwFlags & STARTF_USESHOWWINDOW)), unsigned(startup.wShowWindow),
                     GetCurrentProcessId());
        const bool dump = qEnvironmentVariableIntValue("ZK_PROBE_DUMP") == 1;
#endif
        TestWatchdog watchdog([&](const std::string& label) {
            std::fprintf(stderr, "WATCHDOG %s %s\n", name.c_str(), label.c_str());
            trace.dump();
            ZKRender::dumpRenderTrace();
#ifdef _WIN32
            if (dump) writeLocalDump(name.c_str());
#endif
            std::_Exit(2);
        });
        try {
            run(mode, count, variant, app, watchdog);
            trace.sample();
        } catch (const vsg::Exception& e) {
            std::fprintf(stderr, "VSG %s (%d)\n", e.message.c_str(), int(e.result));
            trace.dump();
            ZKRender::dumpRenderTrace();
            return 1;
        } catch (const std::exception& e) {
            std::fprintf(stderr, "FAIL %s %s\n", name.c_str(), e.what());
            trace.dump();
            ZKRender::dumpRenderTrace();
            return 1;
        } catch (...) {
            trace.dump();
            return 1;
        }
    }
    std::fprintf(stderr, "RESULT %s PASS\n", name.c_str());
    return 0;
}
