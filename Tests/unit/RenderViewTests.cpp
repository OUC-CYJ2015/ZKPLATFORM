#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include "ZKRender.h"

#include <QApplication>
#include <QEventLoop>
#include <QTimer>
#include <QStringList>
#include <vsg/nodes/Group.h>
#include <cstdio>
#include <memory>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); return 1; } } while (false)

static void processFrames()
{
    QEventLoop loop;
    QTimer::singleShot(100, &loop, &QEventLoop::quit);
    loop.exec();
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
    processFrames();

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
    processFrames();
    CHECK(view->setLayerContent(SceneLayer::Clouds, nullptr));
    CHECK(!view->hasLayerContent(SceneLayer::Clouds));
    CHECK(view->hasLayerContent(SceneLayer::Terrain));

    // Five simultaneous windows exceed the project's four-device cap.
    QStringList ids;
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
    }
    processFrames();
    delete view; // Simulate Qt parent destroying the first viewport.
    CHECK(!service->widget(id));
    service->dispose(id);
    auto* survivor = qobject_cast<RenderViewWidget*>(service->widget(ids.first()));
    CHECK(survivor && survivor->setLayerVisible(SceneLayer::Terrain, true));
    CHECK(survivor->setLayerContent(SceneLayer::Equipment, second.get()));
    survivor->resetCamera();
    processFrames();

    const auto replacementId = service->create();
    auto* replacement = qobject_cast<RenderViewWidget*>(service->widget(replacementId));
    CHECK(replacement && replacement->sharesDeviceWith(*survivor));
    CHECK(!replacement->hasLayerContent(SceneLayer::Equipment));
    service->show(replacementId);
    processFrames();
    for (const auto& extraId : ids) service->dispose(extraId);
    service->dispose(replacementId);
    service->dispose(replacementId);
    CHECK(!service->widget(replacementId));

    const auto reopenedId = service->create();
    auto* reopened = qobject_cast<RenderViewWidget*>(service->widget(reopenedId));
    CHECK(reopened && reopened->isReady());
    service->show(reopenedId);
    processFrames();
    service->dispose(reopenedId);
    return 0;
}
