#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include "ZKRender.h"

#include <QApplication>
#include <QEventLoop>
#include <QTimer>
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

    const auto otherId = service->create();
    auto* other = qobject_cast<RenderViewWidget*>(service->widget(otherId));
    CHECK(other && other->isReady() && !other->hasLayerContent(SceneLayer::Terrain));
    delete view; // Simulate Qt parent destroying a viewport before service cleanup.
    CHECK(!service->widget(id));
    service->dispose(id);
    service->dispose(otherId);
    service->dispose(otherId);
    CHECK(!service->widget(otherId));
    return 0;
}
