#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include "ZKRender.h"
#include "TestWatchdog.h"
#include <cstdlib>

#include <QApplication>
#include <QEventLoop>
#include <QElapsedTimer>
#include <QPointer>
#include <QList>
#include <QTimer>
#include <QStringList>
#include <vsg/nodes/Group.h>
#include <cstdio>
#include <memory>
#include <atomic>
#include "TimeoutDump.h"

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); return 1; } } while (false)

// Queue every viewport before entering Qt. Require a successful present
// from each, rather than treating elapsed time as proof of frame progress.
static bool processFrames(TestWatchdog& watchdog, const QList<RenderViewWidget*>& views)
{
    struct Target { QPointer<RenderViewWidget> view; quint64 before; };
    QList<Target> targets;
    std::string label = "batch view:before";
    for (auto* view : views) {
        if (!view) return false;
        label += " " + std::to_string(view->diagnosticId()) + ":" + std::to_string(view->completedFrames());
    }
    std::fprintf(stderr, "[F01-03] %s\n", label.c_str());
    watchdog.arm(std::chrono::seconds(3), label);
    for (auto* view : views) {
        if (!view || !view->isReady()) return false;
        targets.append(Target{view, view->completedFrames()});
        view->resetCamera();
    }

    QElapsedTimer elapsed;
    elapsed.start();
    while (elapsed.elapsed() < 3000) {
        QEventLoop loop;
        QTimer::singleShot(10, &loop, &QEventLoop::quit);
        loop.exec();
        bool complete = true;
        for (const auto& target : targets) {
            if (!target.view) return false;
            if (target.view->completedFrames() <= target.before) complete = false;
        }
        if (complete) {
            watchdog.arm(std::chrono::seconds(10), "between batches after " + label);
            return true;
        }
    }
    ZKRender::dumpRenderTrace();
    for (const auto& target : targets)
        std::fprintf(stderr, "viewport %p frames before=%llu after=%llu\n",
                     static_cast<void*>(target.view.data()), static_cast<unsigned long long>(target.before),
                     static_cast<unsigned long long>(target.view ? target.view->completedFrames() : 0));
    return false;
}

int main(int argc, char** argv)
{
    // Only the GUI samples Qt. The watchdog reads monotonic timestamps and counters.
    const auto start = std::chrono::steady_clock::now();
    const auto now = [start] {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start).count();
    };
    std::atomic<long long> last{0}, longest{0};
    std::atomic<unsigned> beats{0};
#ifdef _WIN32
    const bool dump = qEnvironmentVariableIntValue("ZK_PROBE_DUMP") == 1;
    std::fprintf(stderr, "GUI thread id=%lu pid=%lu\n", GetCurrentThreadId(), GetCurrentProcessId());
#endif
    TestWatchdog watchdog([&](const std::string& label) {
        std::fprintf(stderr, "[F01-03] WATCHDOG deadline exceeded: %s\n", label.c_str());
        const auto previous = last.load();
        std::fprintf(stderr, "heartbeat ticks=%u lastMs=%lld currentGapMs=%lld maxGapMs=%lld\n",
                     beats.load(), previous, static_cast<long long>(now()-previous), longest.load());
        ZKRender::dumpRenderTrace();
        std::fflush(stderr);
#ifdef _WIN32
        if (dump) writeLocalDump("ZKRenderViewTests");
#endif
        std::_Exit(2); // Only this test process. Do not wait for blocked Qt teardown.
    });
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    last = now();
    QTimer heartbeat;
    QObject::connect(&heartbeat, &QTimer::timeout, &app, [&] {
        const auto current = now();
        const auto gap = current - last.exchange(current);
        if (gap > longest.load()) longest = gap;
        if (++beats % 10 == 1)
            std::fprintf(stderr, "heartbeat ticks=%u lastMs=%lld maxGapMs=%lld\n",
                         beats.load(), last.load(), longest.load());
    });
    heartbeat.start(25);
    using ZKRender::SceneLayer;
    std::unique_ptr<IRenderViewService> service(ZKRender::createRenderViewService());
    const auto id = service->create();
    auto* view = qobject_cast<RenderViewWidget*>(service->widget(id));
    CHECK(view && view->isReady());
    service->show(id);
    CHECK(processFrames(watchdog, {view}));

    CHECK(!service->setCloudEnabled(id, true));
    CHECK(!service->setAtmosphereEnabled("unknown", true));
    CHECK(!service->setRenderQualityPreset("unknown", RenderQualityPreset::Quality));
    CHECK(service->setRenderQualityPreset(id, RenderQualityPreset::Quality));
    CHECK(view->quality()==RenderQualityPreset::Quality);
    CHECK(service->setRenderQualityPreset(id, RenderQualityPreset::Automatic));
    CHECK(!view->setLayerVisible(SceneLayer::Count, true));
    auto first = vsg::Group::create();
    auto second = vsg::Group::create();
    CHECK(view->setLayerContent(SceneLayer::Clouds, first.get()));
    CHECK(service->setCloudEnabled(id, false));
    CHECK(view->setLayerContent(SceneLayer::Clouds, second.get()));
    CHECK(!view->isLayerVisible(SceneLayer::Clouds));
    CHECK(service->setCloudEnabled(id, true));
    CHECK(view->setLayerContent(SceneLayer::Terrain, first.get()));
    view->resetCamera();
    CHECK(processFrames(watchdog, {view}));
    CHECK(view->setLayerContent(SceneLayer::Clouds, nullptr));
    CHECK(!view->hasLayerContent(SceneLayer::Clouds));
    CHECK(view->hasLayerContent(SceneLayer::Terrain));

    // Five simultaneous windows exceed the project's four-device cap.
    QStringList ids;
    QList<RenderViewWidget*> batch{view};
    for (int i = 0; i < 4; ++i) {
        const auto extraId = service->create();
        auto* extra = qobject_cast<RenderViewWidget*>(service->widget(extraId));
        CHECK(extra && extra->sharesDeviceWith(*view));
        CHECK(!extra->hasLayerContent(SceneLayer::Terrain));
        CHECK(extra->setLayerContent(SceneLayer::Terrain, first.get()));
        CHECK(extra->setLayerVisible(SceneLayer::Terrain, false));
        CHECK(view->isLayerVisible(SceneLayer::Terrain));
        service->show(extraId);
        ids.append(extraId);
        batch.append(extra);
    }
    CHECK(processFrames(watchdog, batch));
    batch.removeFirst();
    delete view; // Simulate Qt parent destroying the first viewport.
    CHECK(!service->widget(id));
    service->dispose(id);
    auto* survivor = qobject_cast<RenderViewWidget*>(service->widget(ids.first()));
    CHECK(survivor && survivor->setLayerVisible(SceneLayer::Terrain, true));
    CHECK(survivor->setLayerContent(SceneLayer::Equipment, second.get()));
    survivor->resetCamera();
    CHECK(processFrames(watchdog, batch));

    const auto replacementId = service->create();
    auto* replacement = qobject_cast<RenderViewWidget*>(service->widget(replacementId));
    CHECK(replacement && replacement->sharesDeviceWith(*survivor));
    CHECK(!replacement->hasLayerContent(SceneLayer::Equipment));
    service->show(replacementId);
    batch.append(replacement);
    CHECK(processFrames(watchdog, batch));
    // Exercise a burst of size changes after the original concentrated refresh.
    for (auto* target : batch) {
        target->resize(420, 300);
        target->resize(480, 320);
        target->resize(512, 360);
    }
    CHECK(processFrames(watchdog, batch));
    for (const auto& extraId : ids) service->dispose(extraId);
    service->dispose(replacementId);
    service->dispose(replacementId);
    CHECK(!service->widget(replacementId));

    const auto reopenedId = service->create();
    auto* reopened = qobject_cast<RenderViewWidget*>(service->widget(reopenedId));
    CHECK(reopened && reopened->isReady());
    service->show(reopenedId);
    CHECK(processFrames(watchdog, {reopened}));
    for (int round = 0; round < 20; ++round) {
        std::fprintf(stderr, "[F01-03] lifecycle round %d/20\n", round + 1);
        const auto temporaryId = service->create();
        auto* temporary = qobject_cast<RenderViewWidget*>(service->widget(temporaryId));
        CHECK(temporary && temporary->sharesDeviceWith(*reopened));
        service->show(temporaryId);
        CHECK(processFrames(watchdog, {reopened, temporary}));
        temporary->resetCamera(); // Destroy while a draw is still queued.
        service->dispose(temporaryId);
        CHECK(!service->widget(temporaryId));
    }
    CHECK(processFrames(watchdog, {reopened}));
    service->dispose(reopenedId);
    return 0;
}
