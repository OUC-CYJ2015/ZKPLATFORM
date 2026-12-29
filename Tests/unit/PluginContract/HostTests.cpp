#include "FramePlugins.h"
#include <QDir>
#include "ProjectSceneAdapter_p.h"
#include <PluginContext.h>
#include <QCoreApplication>
#include <QPluginLoader>

using namespace ZKPluginRuntime;
#define CHECK(expr) do { if (!(expr)) { qCritical("Line %d: %s", __LINE__, #expr); return 1; } } while (false)

struct View : QObject
{
    bool ready = false;
    int updates = 0;
    bool isReady() const { return ready; }
    bool fitScene() { return true; }
    bool fitSelection() { return updates > 0; }
    bool refreshScene() { ++updates; return true; }
    bool setLayerVisible(ZKRender::SceneLayer layer, bool visible)
    {
        return layer == ZKRender::SceneLayer::Equipment && !visible;
    }
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    CHECK(argc == 3);
    ZKApp::DocumentManager docs;
    ZKApp::CommandService commands;
    ZKRender::SceneModel scene;
    ZKHost::PluginHostServices host(docs, commands, scene);
    ServiceRegistry registry;
    PluginContext context(registry);
    QString error;
    CHECK(!registry.registerService(Services::project(), 1, 0, &app));
    CHECK(registry.registerService(Services::render(), 1, 0, &host));
    CHECK(!host.publish(registry, &error) && !projectService(context));
    CHECK(registry.unregisterService(Services::render(), 1, &host));
    CHECK(host.publish(registry, &error));
    auto* project = projectService(context);
    auto* command = commandService(context);
    auto* selection = selectionService(context);
    auto* render = renderService(context);
    CHECK(project && command && selection && render);
    CHECK(project->documentId().isEmpty() && !project->canUndo());
    CHECK(!render->refresh() && !render->fitScene());
    auto* doc = docs.newDocument();
    const auto handle = doc->id();
    CHECK(project->documentId() == handle && project->projectId() == doc->projectId());
    QObject::connect(doc, &ZKApp::ZKDocument::sceneChanged, &scene, [&] {
        ProjectSceneAdapter::present(doc->scene(), scene, &doc->lastChange());
    });
    ObjectData a;
    a.id = QStringLiteral("a");
    a.vertices.append(Point3{1.25, 2, 3});
    a.attributes.insert(QStringLiteral("value"), 42);
    auto b = a;
    b.id = QStringLiteral("b");
    b.parentId = a.id;
    using Action = ObjectEdit::Action;
    const QVector<ObjectEdit> batch{{Action::Add, a}, {Action::Add, b}};
    CHECK(project->commit(handle, batch, &error));
    CHECK(project->objectIds().size() == 2 && scene.objects().size() == 2);
    CHECK(project->canUndo() && project->undo(handle) && project->objectIds().isEmpty());
    CHECK(project->canRedo() && project->redo(handle));
    ObjectData copy;
    CHECK(project->object(b.id, copy) && copy.parentId == a.id && copy.attributes == a.attributes);
    copy.name = QStringLiteral("new");
    CHECK(!project->commit(handle, {{Action::Update, copy}, {Action::Add, a}}, &error));
    CHECK(!error.isEmpty() && doc->scene().objects.value(b.id).name.isEmpty());
    CHECK(project->commit(handle, {{Action::Update, copy}}, &error));
    CHECK(doc->scene().objects.value(b.id).name == copy.name);
    CHECK(!command->execute(QStringLiteral("missing"), &error) && !error.isEmpty());
    int calls = 0;
    CHECK(commands.registerCommand(QStringLiteral("host.test"), [&](QString*) { ++calls; return true; }));
    CHECK(command->isRegistered(QStringLiteral("host.test")));
    CHECK(command->execute(QStringLiteral("host.test"), &error) && error.isEmpty() && calls == 1);
    CHECK(selection->select({a.id}, SelectionMode::Replace));
    CHECK(selection->select({b.id, a.id}, SelectionMode::Add));
    CHECK(selection->selectedIds().size() == 2 && scene.selectedId() == a.id);
    CHECK(!selection->select({QStringLiteral("missing")}, SelectionMode::Replace));
    CHECK(selection->selectedIds().size() == 2);
    CHECK(selection->select({a.id}, SelectionMode::Remove) && scene.selectedId() == b.id);
    CHECK(selection->clear() && scene.selectedId().isEmpty());
    {
        View view;
        host.bindView(QStringLiteral("3D"), &view);
        CHECK(!render->refresh());
        view.ready = true;
        CHECK(render->fitScene() && !render->fitSelection());
        CHECK(scene.select(a.id) && render->fitSelection() && view.updates == 1);
        CHECK(render->setLayerVisible(Layer::Equipment, false));
        QPluginLoader loader(app.arguments().at(1));
        auto* plugin = qobject_cast<IZKPlugin*>(loader.instance());
        CHECK(plugin && plugin->initialize(context, &error));
        CHECK(calls == 2 && selection->selectedIds().size() == 2);
        plugin->shutdown();
    }
    CHECK(render->activeViewId().isEmpty() && !render->refresh());
    CHECK(project->commit(handle, {{Action::RemoveSubtree, a}}, &error));
    CHECK(selection->selectedIds().isEmpty() && scene.objects().isEmpty());
    docs.newDocument();
    CHECK(!project->commit(handle, batch, &error) && !project->undo(handle));
    host.withdraw(registry);
    CHECK(!projectService(context) && !renderService(context));
    {
        const auto missing = QDir(app.arguments().at(2)).filePath(QStringLiteral("absent"));
        ZKHost::FramePlugins empty(missing, docs, commands, scene);
        CHECK(empty.start(false) && empty.manager.loadedIds().isEmpty() && empty.stop());
    }
    ZKHost::FramePlugins runtime(QDir::cleanPath(app.arguments().at(2)), docs, commands, scene);
    CHECK(runtime.start(true));
    auto& manager = runtime.manager;
    const auto id = runtime.sample();
    CHECK(manager.loadedIds().isEmpty());
    auto* demo = docs.currentDocument();
    QObject::connect(demo, &ZKApp::ZKDocument::sceneChanged, &scene, [&] {
        ProjectSceneAdapter::present(demo->scene(), scene, &demo->lastChange());
    });
    View first, second;
    first.ready = second.ready = true;
    runtime.services.bindView(QStringLiteral("first"), &first);
    if (!manager.activate(id, &error)) { qCritical() << error; return 1; }
    CHECK(scene.objects().size() == 100 && runtime.services.selectedIds().size() == 100);
    CHECK(manager.pause(id) && runtime.services.objectIds().size() == 100);
    CHECK(runtime.services.undo(demo->id()) && scene.objects().isEmpty());
    CHECK(runtime.services.redo(demo->id()));
    runtime.services.bindView(QStringLiteral("second"), &second);
    CHECK(manager.activate(id) && second.updates && first.updates == 1);
    CHECK(runtime.services.selectedIds().size() == 100);
    CHECK(runtime.stop() && runtime.stop() && manager.loadedIds().isEmpty());
    CHECK(manager.status(id).resident && manager.status(id).state == PluginState::Unloaded);
    return 0;
}
