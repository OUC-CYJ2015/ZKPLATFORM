#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include "ZKRender.h"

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

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); return 1; } } while (false)

// Queue every viewport before entering Qt. Require a successful present
// from each, rather than treating elapsed time as proof of frame progress.
static bool processFrames(const QList<RenderViewWidget*>& views)
{
    struct Target { QPointer<RenderViewWidget> view; quint64 before; };
    QList<Target> targets;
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
        if (complete) return true;
    }
    for (const auto& target : targets)
        std::fprintf(stderr, "viewport %p frames before=%llu after=%llu\n",
                     static_cast<void*>(target.view.data()), static_cast<unsigned long long>(target.before),
                     static_cast<unsigned long long>(target.view ? target.view->completedFrames() : 0));
    return false;
}

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    using ZKRender::SceneLayer;
    std::unique_ptr<IRenderViewService> service(ZKRender::createRenderViewService());
    const auto id = service->create();
    auto* view = qobject_cast<RenderViewWidget*>(service->widget(id));
    CHECK(view && view->isReady());
    service->show(id);
    CHECK(processFrames({view}));

    CHECK(!service->setCloudEnabled(id, true));
    CHECK(!service->setAtmosphereEnabled("unknown", true));
    CHECK(!service->setRenderQualityPreset(id, RenderQualityPreset::Quality));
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
    CHECK(processFrames({view}));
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
    CHECK(processFrames(batch));
    batch.removeFirst();
    delete view; // Simulate Qt parent destroying the first viewport.
    CHECK(!service->widget(id));
    service->dispose(id);
    auto* survivor = qobject_cast<RenderViewWidget*>(service->widget(ids.first()));
    CHECK(survivor && survivor->setLayerVisible(SceneLayer::Terrain, true));
    CHECK(survivor->setLayerContent(SceneLayer::Equipment, second.get()));
    survivor->resetCamera();
    CHECK(processFrames(batch));

    const auto replacementId = service->create();
    auto* replacement = qobject_cast<RenderViewWidget*>(service->widget(replacementId));
    CHECK(replacement && replacement->sharesDeviceWith(*survivor));
    CHECK(!replacement->hasLayerContent(SceneLayer::Equipment));
    service->show(replacementId);
    batch.append(replacement);
    CHECK(processFrames(batch));
    for (const auto& extraId : ids) service->dispose(extraId);
    service->dispose(replacementId);
    service->dispose(replacementId);
    CHECK(!service->widget(replacementId));

    const auto reopenedId = service->create();
    auto* reopened = qobject_cast<RenderViewWidget*>(service->widget(reopenedId));
    CHECK(reopened && reopened->isReady());
    service->show(reopenedId);
    CHECK(processFrames({reopened}));
    for (int round = 0; round < 20; ++round) {
        const auto temporaryId = service->create();
        auto* temporary = qobject_cast<RenderViewWidget*>(service->widget(temporaryId));
        CHECK(temporary && temporary->sharesDeviceWith(*reopened));
        service->show(temporaryId);
        CHECK(processFrames({reopened, temporary}));
        temporary->resetCamera(); // Destroy while a draw is still queued.
        service->dispose(temporaryId);
        CHECK(!service->widget(temporaryId));
    }
    CHECK(processFrames({reopened}));
    service->dispose(reopenedId);
    return 0;
}
