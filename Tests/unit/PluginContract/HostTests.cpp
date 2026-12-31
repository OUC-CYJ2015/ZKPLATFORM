#include "FramePlugins.h"
#include "PluginBrowser.h"
#include <QFile>
#include <QJsonDocument>
#include <QDir>
#include "ProjectSceneAdapter_p.h"
#include <PluginContext.h>
#include <QApplication>
#include <QJsonArray>
#include <ProjectDocumentService.h>
#include <QTemporaryDir>
#include <QToolButton>
#include <memory>
#include <QPluginLoader>

using namespace ZKPluginRuntime;
#define CHECK(expr) do { if (!(expr)) { qCritical("Line %d: %s", __LINE__, #expr); return 1; } } while (false)

struct Probe : IPluginCommands
{
    QVector<CommandDescriptor> descriptors{{QStringLiteral("run"), QStringLiteral("Probe")}};
    std::function<bool()> callback;
    int fault = 0;
    QVector<CommandDescriptor> commands() const override
    {
        if (fault == 1) throw 1;
        return descriptors;
    }
    bool enabled(const QString&) const override
    {
        if (fault == 2) throw 2;
        return true;
    }
    bool run(const QString&, QString*) override
    {
        if (fault == 3) throw 3;
        return callback();
    }
};

struct BadLayout : Probe, IPluginRibbon
{
    QVector<RibbonPage> ribbonPages() const override
    {
        RibbonPanel panel{QStringLiteral("Panel"), {{QStringLiteral("missing"), {}, {}}}};
        return {{QStringLiteral("Invalid"), {panel}}};
    }
};

static int testCommands()
{
    ZKApp::CommandService service;
    ZKHost::FrameCommands host(service);
    const auto counter = QStringLiteral("counter");
    CHECK(service.registerCommand(counter, [n = 0](QString*) mutable { return ++n == 2; }));
    CHECK(!service.executeQuiet(counter, nullptr) && service.executeQuiet(counter, nullptr));
    Probe probe;
    QString error;
    const QString a = QStringLiteral("com.test.a"), b = QStringLiteral("com.test.b");
    const auto command = a + QStringLiteral(".run");
    const auto reserved = a + QStringLiteral(".reserved");
    CHECK(service.registerCommand(reserved, [](QString*) { return true; }));
    probe.descriptors.append({QStringLiteral("reserved"), QStringLiteral("Conflict")});
    CHECK(!host.stage(a, probe, &error) && !error.isEmpty() && !service.isRegistered(command));
    probe.descriptors.last() = probe.descriptors.first();
    CHECK(!host.stage(a, probe, &error) && !service.isRegistered(command));
    probe.descriptors.last().key = QStringLiteral("foreign.key");
    CHECK(!host.stage(a, probe, &error));
    probe.descriptors.removeLast();
    probe.fault = 1;
    CHECK(!host.stage(a, probe, &error));
    probe.fault = 0;
    CHECK(host.stage(a, probe, &error) && host.stage(b, probe, &error));
    CHECK(!service.isEnabled(command) && !service.executeQuiet(command, &error));
    host.enable(a);
    host.enable(b);
    CHECK(!service.registerCommand(command, [](QString*) { return true; }));
    CHECK(service.ownerOf(command) == a && service.titleOf(command) == QStringLiteral("Probe"));
    probe.fault = 2;
    CHECK(!service.isEnabled(command) && !service.executeQuiet(command, &error) && !error.isEmpty());
    probe.fault = 3;
    CHECK(!service.executeQuiet(command, &error) && !error.isEmpty());
    probe.fault = 0;
    probe.callback = [&] {
        return !host.suspend(a) && !service.removeCommands(a) && !service.executeQuiet(command, nullptr);
    };
    CHECK(service.executeQuiet(command, &error) && error.isEmpty());
    CHECK(host.suspend(a) && !service.isEnabled(command));
    host.remove(a);
    CHECK(!service.isRegistered(command) && service.isEnabled(b + QStringLiteral(".run")));
    CHECK(service.executeQuiet(reserved, &error));
    host.remove(b);
    return 0;
}

struct View : QObject
{
    bool ready = false;
    int updates = 0;
    bool equipment = true;
    bool isReady() const { return ready; }
    bool fitScene() { return true; }
    bool fitSelection() { return updates > 0; }
    bool refreshScene() { ++updates; return true; }
    bool setLayerVisible(ZKRender::SceneLayer layer, bool visible)
    {
        if (layer != ZKRender::SceneLayer::Equipment) return false;
        equipment = visible;
        return true;
    }
};

struct MigrationProbe final : IPluginDataMigrator
{
    int failure = 0;
    bool upgradeOne(int version, QJsonObject& data, QString* error) const override
    {
        data.insert(QString::number(version), true);
        if (version == 2 && failure == 1) {
            *error = "invalid legacy field";
            return false;
        }
        if (version == 2 && failure == 2) throw 42;
        if (version == 2 && failure == 3) data.insert("value", qInf());
        return true;
    }
};

static int testMigration()
{
    QTemporaryDir temp;
    CHECK(temp.isValid());
    ZKApp::ProjectDocumentService docs;
    ZKApp::CommandService commands;
    ZKRender::SceneModel scene;
    ZKHost::PluginHostServices host(docs, commands, scene);
    ServiceRegistry registry;
    PluginContext root(registry);
    ZKHost::PluginDataScope scope("com.demo.migration", root, host);
    auto* schema = pluginDataSchema(scope);
    QString error;
    CHECK(schema && !pluginDataSchema(root));
    CHECK(!schema->declareSchema({2,3}, &error));
    CHECK(schema->declareSchema({3,1}, &error) && !schema->declareSchema({4,1}, &error));
    auto* doc = docs.newProject();
    const auto handle = doc->id();
    using Status = PluginDataStatus;
    CHECK(schema->status(handle) == Status::Unavailable);
    scope.setActive(true);
    CHECK(schema->status(handle) == Status::Absent);
    const auto owner = scope.owner();
    ZKApp::ProjectEdit seed;
    seed.setPluginData(owner, {{"schemaVersion",1},{"data",QJsonObject{{"custom",7}}},{"extra",42}});
    CHECK(doc->commit(seed, &error));
    const auto path = temp.filePath("legacy.zkproj");
    CHECK(docs.saveProjectAs(path, ZKApp::ProjectFormat::IndexedV2, &error));
    const auto before = doc->scene().pluginData;
    const auto bytes = doc->historyBytes();
    PluginDataSnapshot source;
    CHECK(scope.read(handle, source, &error) && schema->status(handle) == Status::UpgradeRequired);
    MigrationProbe probe;
    CHECK(!scope.commit(handle, source, {}, {}, &error));
    CHECK(!schema->migrate(handle, {}, probe, &error));
    for (int failure : {1,2,3}) {
        probe.failure = failure;
        CHECK(!schema->migrate(handle, source, probe, &error));
        CHECK(error.contains(owner) && error.contains("step 2"));
        CHECK(!doc->isDirty() && doc->historyBytes() == bytes && doc->scene().pluginData == before);
    }
    probe.failure = 0;
    CHECK(schema->migrate(handle, source, probe, &error) && doc->isDirty());
    CHECK(schema->status(handle) == Status::Current);
    const auto updated = doc->scene().pluginData;
    const auto entry = updated.value(owner).toObject();
    CHECK(entry.value("extra") == 42 && entry.value("data").toObject().size() == 3);
    CHECK(!schema->migrate(handle, source, probe, &error));
    CHECK(doc->undo() && !doc->isDirty() && doc->scene().pluginData == before);
    CHECK(doc->redo() && doc->scene().pluginData == updated);
    CHECK(docs.saveProject(path, &error) && docs.openProject(path, &error));
    CHECK(docs.currentProject()->scene().pluginData == updated);
    CHECK(schema->status(handle) == Status::Unavailable);
    ZKHost::PluginDataScope old(owner, root, host);
    old.setActive(true);
    const auto reopened = host.documentId();
    CHECK(old.status(reopened) == Status::Future && old.read(reopened, source, &error));
    CHECK(!old.commit(reopened, source, source, {}, &error));
    CHECK(!old.commit(reopened, source, {}, {}, &error));
    CHECK(!old.migrate(reopened, source, probe, &error));
    CHECK(!docs.currentProject()->isDirty() && docs.currentProject()->scene().pluginData == updated);
    ZKHost::PluginDataScope recent(owner, root, host);
    CHECK(recent.declareSchema({5,4}, &error));
    recent.setActive(true);
    CHECK(recent.status(reopened) == Status::TooOld && !recent.migrate(reopened, source, probe, &error));
    return 0;
}

static int testPluginData()
{
    QTemporaryDir temp;
    CHECK(temp.isValid());
    ZKApp::ProjectDocumentService docs;
    ZKApp::CommandService commands;
    ZKRender::SceneModel scene;
    ZKHost::PluginHostServices host(docs, commands, scene);
    ServiceRegistry registry;
    PluginContext root(registry);
    ZKHost::PluginDataScope a("com.demo.alpha", root, host), b("com.demo.beta", root, host);
    auto* alpha = pluginDataService(a);
    auto* beta = pluginDataService(b);
    CHECK(alpha && beta && alpha != beta && !pluginDataService(root));
    CHECK(!a.service(Services::pluginData(), 1, 1) && !a.service(Services::pluginData(), 2, 0));
    auto* doc = docs.newProject();
    const auto handle = doc->id();
    QString error;
    PluginDataSnapshot out;
    const PluginDataSnapshot first{1, {{"capacity", 12}}}, other{3, {{"name", "other"}}};
    CHECK(!alpha->read(handle, out, &error));
    CHECK(pluginDataSchema(b)->declareSchema({3, 1}, &error));
    a.setActive(true);
    b.setActive(true);
    CHECK(alpha->read(handle, out, &error) && !out.schemaVersion);
    CHECK(alpha->commit(handle, {}, first, {}, &error) && doc->isDirty());
    CHECK(beta->read(handle, out, &error) && !out.schemaVersion);
    CHECK(beta->commit(handle, {}, other, {}, &error));
    CHECK(!alpha->commit(handle, {}, other, {}, &error));
    CHECK(!alpha->commit(handle, first, other, {}, &error));
    CHECK(!alpha->commit(handle, first, {0, first.data}, {}, &error));
    CHECK(alpha->read(handle, out, &error) && out.data == first.data);
    CHECK(host.undo(handle) && beta->read(handle, out, &error) && !out.schemaVersion);
    CHECK(host.redo(handle) && beta->read(handle, out, &error) && out.data == other.data);
    ObjectData obj;
    obj.id = "probe";
    obj.vertices.append(Point3{1,2,3});
    const ObjectEdit add{ObjectEdit::Action::Add, obj};
    CHECK(!alpha->commit(handle, first, {}, {add,add}, &error));
    CHECK(host.objectIds().isEmpty() && alpha->read(handle, out, &error) && out.data == first.data);
    ZKApp::ProjectEdit invalid;
    invalid.setPluginData("bad id", {{"schemaVersion",1},{"data",first.data}});
    CHECK(!doc->commit(invalid, &error));
    const auto path = temp.filePath("indexed.zkproj");
    CHECK(docs.saveProjectAs(path, ZKApp::ProjectFormat::IndexedV2, &error));
    const PluginDataSnapshot changed{1, {{"capacity", 20}}};
    CHECK(alpha->commit(handle, first, changed, {}, &error));
    CHECK(docs.saveProject(path, &error) && docs.lastStoredObjects() == 0);
    ZKApp::ProjectPage page;
    CHECK(docs.readProjectPage(path, page, 10, &error) && page.scene.pluginData == doc->scene().pluginData);
    a.setActive(false);
    CHECK(!alpha->commit(handle, changed, {}, {}, &error));
    CHECK(docs.openProject(path, &error));
    a.setActive(true);
    CHECK(!alpha->read(handle, out, &error));
    CHECK(alpha->read(host.documentId(), out, &error) && out.data == changed.data);
    CHECK(beta->read(host.documentId(), out, &error) && out.data == other.data);
    const auto json = temp.filePath("copy.zkproj");
    CHECK(docs.saveProjectAs(json, ZKApp::ProjectFormat::JsonV1, &error));
    CHECK(docs.openProject(json, &error));
    CHECK(alpha->read(host.documentId(), out, &error) && out.data == changed.data);
    CHECK(beta->read(host.documentId(), out, &error) && out.schemaVersion == 3 && out.data == other.data);
    return 0;
}

static int testMissingOwner()
{
    using namespace ZKApp;
    QTemporaryDir dir;
    const auto source = dir.filePath("source.zkproj");
    const auto index = dir.filePath("index.zkproj");
    const auto copy = dir.filePath("copy.zkproj");
    const QString owner = "com.test.missing";
    QString error;
    ProjectDocumentService docs;
    ProjectScene original;
    for (QString id : QStringList{"parent","tagged","linked","free"}) {
        ProjectObject obj;
        obj.name = obj.id = id;
        obj.vertices = {{1,2,3}};
        if (id == "tagged") {
            obj.parentId = "parent";
            obj.attributes.insert("pluginId",owner);
        }
        original.objects.insert(id,obj);
    }
    original.pluginData.insert(owner,QJsonObject{{"schemaVersion",3},{"extension","keep"},
        {"data",QJsonObject{{"objectIds",QJsonArray{"linked","reserved"}},
                           {"resources",QJsonArray{QJsonObject{{"uri","local/a"}}}}}}});
    CHECK(docs.newProject()->applyScene(original,&error));
    CHECK(docs.saveProjectAs(source,ProjectFormat::JsonV1,&error));
    CommandService commands;
    ZKRender::SceneModel scene;
    ZKHost::FramePlugins empty(dir.filePath("absent"),docs,commands,scene);
    CHECK(empty.start(false) && empty.manager.loadedIds().isEmpty());
    ZKHost::PluginListModel missing;
    missing.snapshot(empty.manager.diagnostics(),&empty);
    missing.display(owner,{},{});
    CHECK(missing.rowCount() == 1 && !missing.item(0)->data(ZKHost::PluginListModel::Enable).toBool());
    const auto info = missing.item(0)->data(ZKHost::PluginListModel::Details).toString();
    CHECK(info.contains("关联对象  2") && info.contains("缺失引用  1") && info.contains("受保护"));
    CHECK(!docs.currentProject()->undo());
    CHECK(docs.openProject(source,&error));
    auto* doc = docs.currentProject();
    auto ordinary = original.objects.value("free");
    ordinary.name = "changed";
    ProjectEdit removeProtected;
    removeProtected.removeSubtree("tagged");
    error.clear();
    CHECK(!doc->commit(removeProtected,&error) && error.contains(owner));
    CHECK(doc->scene().objects==original.objects && !doc->isDirty() && !doc->historyBytes());
    ProjectEdit mixed;
    mixed.update(ordinary);
    mixed.update(original.objects.value("linked"));
    mixed.removeSubtree("parent");
    CHECK(!doc->commit(mixed,&error) && error.contains(owner));
    CHECK(doc->scene().objects == original.objects && !doc->isDirty() && !doc->historyBytes());
    auto stripped = original.objects.value("tagged");
    stripped.attributes = {};
    CHECK(!doc->updateObject(stripped));
    auto linked = original.objects.value("linked");
    linked.name = "forbidden";
    CHECK(!doc->updateObject(linked));
    linked.id = "reserved";
    ProjectEdit insert;
    insert.add(linked);
    CHECK(!doc->commit(insert,&error));
    ProjectEdit drop;
    drop.setPluginData(owner,{});
    CHECK(!doc->commit(drop,&error) && !doc->applyScene(ProjectScene{},&error));
    CHECK(doc->updateObject(ordinary) && doc->undo() && doc->redo());
    CHECK(docs.saveProjectAs(index,ProjectFormat::IndexedV2,&error));
    ProjectPage page;
    CHECK(docs.readProjectPage(index,page,1,&error) && page.more && page.scene.pluginData == original.pluginData);
    CHECK(docs.openProject(index,&error));
    ordinary.name = "incremental";
    CHECK(docs.currentProject()->updateObject(ordinary) && docs.saveProject(index,&error));
    CHECK(docs.lastStoredObjects() == 1 && docs.openProject(index,&error));
    CHECK(docs.saveProjectAs(copy,ProjectFormat::JsonV1,&error) && docs.openProject(copy,&error));
    original.objects.insert(ordinary.id,ordinary);
    CHECK(docs.currentProject()->scene().objects == original.objects);
    CHECK(docs.currentProject()->scene().pluginData == original.pluginData && empty.stop());
    return 0;
}

static int testBrowser(ZKHost::FramePlugins& runtime, const QString& id)
{
    auto& manager = runtime.manager;
    QWidget window;
    ZKRibbonBar bar(&window);
    bar.addCategoryPage("File")->setObjectName("zk.ribbon.file");
    ZKHost::PluginBrowserEntry entry(bar,window,runtime);
    auto* action = bar.findChild<QAction*>("zk.action.plugin_manager");
    CHECK(action);
    const auto before = manager.diagnostics();
    action->trigger();
    auto* browser = window.findChild<QDialog*>("zk.plugin.browser");
    CHECK(browser && browser->isVisible());
    auto* list = browser->findChild<QTreeView*>();
    auto* search = browser->findChild<QLineEdit*>();
    auto* state = browser->findChild<QComboBox*>();
    auto* details = browser->findChild<QPlainTextEdit*>();
    auto* refresh = browser->findChild<QPushButton*>("zk.plugin.refresh");
    CHECK(list && search && state && details && details->isReadOnly() && refresh);
    search->setText(id.toUpper());
    CHECK(list->model()->rowCount() == 1 && details->toPlainText().contains(id));
    state->setCurrentIndex(1);
    CHECK(!list->model()->rowCount());
    state->setCurrentIndex(3);
    CHECK(list->model()->rowCount() == 1 && manager.diagnostics() == before);
    refresh->click();
    CHECK(manager.status(id).state == PluginState::Active && list->model()->rowCount() == 1);
    CHECK(details->toPlainText().contains(id));
    browser->close();
    action->trigger();
    CHECK(browser->isVisible() && window.findChildren<QDialog*>("zk.plugin.browser").size() == 1);
    return 0;
}

static int testBrowserScan()
{
    QTemporaryDir dir;
    CHECK(dir.isValid());
    ServiceRegistry registry;
    PluginContext context(registry);
    PluginManager manager(dir.path(),QStringLiteral(ZK_HOST_ID),context);
    manager.refresh();
    QWidget window;
    ZKHost::PluginBrowser browser(window,manager);
    auto* list = browser.findChild<QTreeView*>();
    auto* refresh = browser.findChild<QPushButton*>("zk.plugin.refresh");
    CHECK(list && refresh && !list->model()->rowCount());
    CHECK(QDir(dir.path()).mkdir("broken"));
#ifdef Q_OS_WIN
    QFile file(dir.filePath("broken/bad.dll"));
#else
    QFile file(dir.filePath("broken/libbad.so"));
#endif
    CHECK(file.open(QIODevice::WriteOnly) && file.write("invalid") == 7);
    file.close();
    refresh->click();
    CHECK(list->model()->rowCount() && manager.loadedIds().isEmpty());
    CHECK(browser.findChild<QPlainTextEdit*>()->toPlainText().contains("broken"));
    ZKHost::PluginEvents events(window,manager);
    auto* tree = events.findChild<QTreeWidget*>();
    CHECK(tree && tree->topLevelItemCount() == manager.diagnostics().value("events").toArray().size());
    events.findChild<QCheckBox*>()->setChecked(true);
    events.findChild<QLineEdit*>()->setText("BROKEN");
    CHECK(tree->topLevelItemCount() && events.findChild<QPlainTextEdit*>()->toPlainText().contains("broken"));
    events.findChild<QLineEdit*>()->setText("no_such_stage");
    CHECK(!tree->topLevelItemCount());
    CHECK(!events.saveReport(dir.filePath("report.zkproj")));
    CHECK(!events.saveReport(dir.filePath("missing/report.json")));
    QFile report(dir.filePath("report.json"));
    CHECK(events.saveReport(report.fileName()) && report.open(QIODevice::ReadOnly));
    CHECK(QJsonDocument::fromJson(report.readAll()).object() == manager.diagnostics());
    CHECK(file.remove() && QDir(dir.path()).rmdir("broken"));
    refresh->click();
    CHECK(!list->model()->rowCount());
    return 0;
}

int main(int argc, char** argv)
{
    const bool graphical = argc == 4 && QByteArray(argv[3]) == "--ribbon";
    CHECK(argc == 3 || graphical);
    std::unique_ptr<QCoreApplication> application;
    if (graphical) {
#ifdef Q_OS_LINUX
        if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");
#endif
        application.reset(new QApplication(argc, argv));
    } else application.reset(new QCoreApplication(argc, argv));
    auto& app = *application;
    if (graphical) CHECK(testBrowserScan() == 0);
    CHECK(testCommands() == 0);
    CHECK(testPluginData() == 0);
    CHECK(testMigration() == 0);
    CHECK(testMissingOwner() == 0);
    ZKApp::ProjectDocumentService docs;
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
    std::unique_ptr<QWidget> window;
    std::unique_ptr<ZKHost::FrameRibbon> ribbon;
    ZKRibbonBar* bar = nullptr;
    QAction* original = nullptr;
    const auto shortcut = QKeySequence::fromString(QStringLiteral("Ctrl+Alt+F"));
    if (graphical) {
        window = std::make_unique<QWidget>();
        bar = new ZKRibbonBar(window.get());
        bar->addCategoryPage(QStringLiteral("Home"));
        original = new QAction(window.get());
        original->setShortcut(shortcut);
        window->addAction(original);
        ribbon = std::make_unique<ZKHost::FrameRibbon>(*bar, *window, commands);
        BadLayout invalid;
        ZKHost::FrameCommands bridge(commands, ribbon.get());
        CHECK(!bridge.stage(QStringLiteral("com.test.invalid"), invalid, &error));
        CHECK(!commands.isRegistered(QStringLiteral("com.test.invalid.run")) && bar->categoryPages().size() == 1);
    }
    ZKHost::FramePlugins runtime(QDir::cleanPath(app.arguments().at(2)), docs, commands, scene, ribbon.get());
    CHECK(runtime.start(true));
    auto& manager = runtime.manager;
    const auto id = runtime.sample();
    CHECK(manager.loadedIds().isEmpty());
    if (bar) {
        CHECK(docs.closeCurrentProject());
        ZKHost::PluginBrowser browser(*window,manager,&runtime);
        browser.findChild<QLineEdit*>()->setText(id);
        browser.findChild<QPushButton*>("zk.plugin.enable")->click();
        CHECK(!docs.currentDocument() && manager.status(id).state == PluginState::Active);
        CHECK(!commands.isEnabled(id + ".create_array") && bar->categoryPages().size() == 2);
        browser.findChild<QPushButton*>("zk.plugin.pause")->click();
        CHECK(manager.status(id).state == PluginState::Paused);
        docs.newDocument();
    }
    auto* demo = docs.currentDocument();
    QObject::connect(demo, &ZKApp::ZKDocument::sceneChanged, &scene, [&] {
        ProjectSceneAdapter::present(demo->scene(), scene, &demo->lastChange());
    });
    View first, second;
    first.ready = second.ready = true;
    runtime.services.bindView(QStringLiteral("first"), &first);
    const auto fit = id + QStringLiteral(".fit_selection");
    const auto create = id + ".create_array";
    const auto remove = id + ".clear_array";
    const auto selectAll = id + ".select_all";
    const auto run = [&](const QString& cmd) { return runtime.services.execute(cmd, &error); };
    first.ready = false;
    CHECK(!manager.activate(id, &error) && !commands.isRegistered(create));
    if (bar) CHECK(bar->categoryPages().size() == 1 && !window->findChild<QAction*>(fit));
    first.ready = true;
    CHECK(manager.activate(id, &error));
    if (graphical) CHECK(testBrowser(runtime,id) == 0);
    CHECK(runtime.services.objectIds().isEmpty() && commands.isEnabled(create));
    CHECK(run(create) && !commands.isEnabled(create) && !run(create));
    const auto envelope = demo->scene().pluginData.value(id).toObject();
    const auto params = envelope.value("data").toObject();
    CHECK(envelope.value("schemaVersion") == 2 && params.value("lengthUnit") == "m" && params.value("arrayId") == "demo-array-001");
    CHECK(params.value("rows") == 10 && params.value("columns") == 10);
    CHECK(params.value("objectIds").toArray().size() == 100);
    CHECK(run(selectAll) && run(fit));
    CHECK(scene.objects().size() == 100 && runtime.services.selectedIds().size() == 100);
    CHECK(commands.ownerOf(fit) == id && commands.isEnabled(fit));
    if (bar) {
        QCoreApplication::processEvents();
        auto* action = window->findChild<QAction*>(fit);
        CHECK(action && action->isEnabled() && !action->icon().isNull());
        CHECK(original->shortcut() == shortcut && action->shortcut().isEmpty());
        CHECK(bar->categoryPages().size() == 2 && bar->categoryPages().last()->panelCount() == 3 && window->actions().size() == 9);
        QToolButton* button = nullptr;
        for (auto* candidate : bar->findChildren<QToolButton*>())
            if (candidate->defaultAction() == action) button = candidate;
        CHECK(button && button->isEnabled());
        button->click();
        CHECK(first.updates == 2);
        original->setShortcut(QKeySequence());
    } else CHECK(runtime.services.execute(fit, &error) && first.updates == 2);
    CHECK(run(id + ".clear_selection") && !commands.isEnabled(fit) && !runtime.services.execute(fit, &error));
    if (bar) {
        ribbon->refresh();
        CHECK(!window->findChild<QAction*>(fit)->isEnabled());
    }
    CHECK(manager.pause(id) && !commands.isRegistered(fit) && runtime.services.objectIds().size() == 100);
    CHECK(demo->scene().pluginData.value(id) == envelope);
    CHECK(!demo->canUndo() && !runtime.services.undo(demo->id()) && scene.objects().size() == 100);
    CHECK(manager.activate(id) && runtime.services.undo(demo->id()) && scene.objects().isEmpty());
    CHECK(manager.pause(id) && !demo->canRedo() && !demo->redo());
    CHECK(manager.activate(id));
    CHECK(runtime.services.redo(demo->id()) && demo->scene().pluginData.value(id) == envelope);
    runtime.services.bindView(QStringLiteral("second"), &second);
    CHECK(run(selectAll) && run(fit) && second.updates && first.updates == 2);
    CHECK(run(id + ".hide_layer") && !second.equipment && first.equipment);
    CHECK(run(id + ".show_layer") && second.equipment);
    CHECK(run(remove) && scene.objects().isEmpty() && demo->scene().pluginData.isEmpty());
    CHECK(runtime.services.undo(demo->id()) && scene.objects().size() == 100);
    CHECK(runtime.services.redo(demo->id()) && scene.objects().isEmpty());
    CHECK(runtime.services.undo(demo->id()));
    ObjectData child = a;
    child.parentId = QStringLiteral("sample-pv-0");
    CHECK(runtime.services.commit(demo->id(), {{Action::Add, child}}, &error));
    CHECK(!run(remove) && !error.isEmpty() && scene.objects().size() == 101);
    CHECK(runtime.services.undo(demo->id()));
    CHECK(runtime.services.commit(demo->id(), {{Action::Add, a}}, &error));
    QTemporaryDir temp;
    const auto path = temp.filePath(QStringLiteral("demo.zkproj"));
    const auto upgrade = id + ".upgrade_array";
    CHECK(!commands.isEnabled(upgrade));
    auto legacy = params;
    legacy.remove("lengthUnit");
    ZKApp::ProjectEdit historical;
    historical.setPluginData(id, {{"schemaVersion",1},{"data",legacy}});
    CHECK(demo->commit(historical, &error));
    CHECK(temp.isValid() && docs.saveProjectAs(path, ZKApp::ProjectFormat::JsonV1, &error));
    CHECK(manager.pause(id) && docs.closeCurrentProject());
    scene.clear();
    CHECK(docs.openProject(path, &error));
    demo = docs.currentProject();
    CHECK(!demo->isDirty() && demo->scene().pluginData.value(id).toObject().value("schemaVersion") == 1);
    CHECK(ProjectSceneAdapter::present(demo->scene(), scene));
    QObject::connect(demo, &ZKApp::ZKDocument::sceneChanged, &scene, [&] {
        ProjectSceneAdapter::present(demo->scene(), scene, &demo->lastChange());
    });
    CHECK(manager.activate(id) && !commands.isEnabled(create) && run(selectAll));
    CHECK(commands.isEnabled(upgrade) && !commands.isEnabled(remove) && !demo->isDirty());
    CHECK(run(upgrade) && demo->isDirty() && demo->scene().pluginData.value(id) == envelope);
    CHECK(!commands.isEnabled(upgrade) && commands.isEnabled(remove));
    CHECK(demo->undo() && commands.isEnabled(upgrade) && !demo->isDirty());
    CHECK(demo->redo() && demo->scene().pluginData.value(id) == envelope);
    const auto highPath = temp.filePath("future.zkproj");
    ZKApp::ProjectDocumentService writer;
    auto high = demo->scene();
    high.pluginData.insert(id, QJsonObject{{"schemaVersion",99},{"data",params}});
    CHECK(!demo->applyScene(high, &error));
    CHECK(writer.newProject()->applyScene(high, &error));
    CHECK(writer.saveProjectAs(highPath, ZKApp::ProjectFormat::JsonV1, &error));
    CHECK(runtime.services.object("sample-pv-23", copy) && copy.attributes.value("schemaVersion") == 1);
    CHECK(copy.attributes.value("pluginId") == "com.zkun.sample" && copy.attributes.value("arrayId") == "demo-array-001");
    CHECK(run(remove) && runtime.services.objectIds() == QStringList{a.id});
    CHECK(runtime.services.undo(demo->id()));
    copy.attributes["schemaVersion"] = 2;
    CHECK(runtime.services.commit(demo->id(), {{Action::Update, copy}}, &error));
    CHECK(run(remove) && runtime.services.objectIds().size() == 2 && !commands.isEnabled(create));
    CHECK(demo->scene().pluginData.value(id).toObject()["data"].toObject()["objectIds"].toArray().size() == 1);
    CHECK(runtime.services.object(copy.id, copy) && copy.attributes.value("schemaVersion") == 2);
    CHECK(runtime.services.undo(demo->id()) && runtime.services.undo(demo->id()) && run(selectAll));
    CHECK(runtime.services.selectedIds().size() == 100);
    std::unique_ptr<ZKHost::PluginBrowser> browser;
    if (bar) {
        browser = std::make_unique<ZKHost::PluginBrowser>(*window,manager,&runtime);
        browser->findChild<QLineEdit*>()->setText(id);
    }
    for (int i = 0; i < 100; ++i) {
        if (bar) QCoreApplication::processEvents();
        QPointer<QAction> action;
        QPointer<ZKRibbonCategory> page;
        if (bar) {
            CHECK(window->findChildren<QAction*>(fit).size() == 1 && bar->categoryPages().size() == 2);
            action = window->findChild<QAction*>(fit);
            page = bar->categoryPages().last();
            CHECK(action->shortcut() == shortcut && action->isEnabled());
        }
        if (browser) {
            browser->findChild<QPushButton*>("zk.plugin.pause")->click();
            const auto detail = browser->findChild<QPlainTextEdit*>()->toPlainText();
            CHECK(detail.contains("100") && detail.contains("受保护"));
            CHECK(manager.status(id).state == PluginState::Paused && manager.status(id).resident);
            CHECK(!demo->undo() && demo->scene().pluginData.value(id) == envelope);
        } else CHECK(manager.pause(id));
        CHECK(!commands.isRegistered(fit));
        if (bar) CHECK(!page && !action && bar->categoryPages().size() == 1 && window->actions().size() == 1);
        if (browser) browser->findChild<QPushButton*>("zk.plugin.enable")->click();
        else CHECK(manager.activate(id));
        CHECK(manager.status(id).state == PluginState::Active && commands.isEnabled(fit) && runtime.services.objectIds().size() == 101);
    }
    CHECK(docs.openProject(highPath, &error));
    demo = docs.currentProject();
    if (browser) {
        browser->updateSnapshot();
        CHECK(browser->findChild<QPlainTextEdit*>()->toPlainText().contains("升级插件"));
    }
    CHECK(!commands.isEnabled(remove) && !commands.isEnabled(upgrade) && !run(remove) && run(selectAll));
    ZKApp::ProjectEdit downgrade;
    downgrade.setPluginData(id, envelope);
    CHECK(!demo->commit(downgrade, &error) && !demo->isDirty());
    CHECK(runtime.stop() && runtime.stop() && manager.loadedIds().isEmpty());
    CHECK(!commands.isRegistered(fit) && commands.isRegistered(QStringLiteral("host.test")));
    if (bar) CHECK(!window->findChild<QAction*>(fit) && bar->categoryPages().size() == 1 &&
                   bar->categoryByName(QStringLiteral("Home")) && window->actions().contains(original));
    CHECK(manager.status(id).resident && manager.status(id).state == PluginState::Unloaded);
    if (bar) {
        QTemporaryDir config;
        CHECK(config.isValid());
        const auto path = config.filePath("startup.ini");
        for (int pass = 0; pass < 5; ++pass) {
            ZKApp::ProjectDocumentService fresh;
            ZKApp::CommandService service;
            ZKRender::SceneModel model;
            QWidget parent;
            ZKRibbonBar tabs(&parent);
            ZKHost::FrameRibbon ui(tabs,parent,service);
            ZKHost::FramePlugins next(QDir::cleanPath(app.arguments().at(2)),fresh,service,model,&ui);
            CHECK(next.start(pass == 1,path));
            ZKHost::PluginBrowser control(parent,next.manager,&next);
            control.findChild<QLineEdit*>()->setText(id);
            auto* policy = control.findChild<QComboBox*>("zk.plugin.startup");
            CHECK(policy && policy->isEnabled() == (pass != 1));
            CHECK((next.manager.status(id).state == PluginState::Active) == (pass == 2));
            CHECK(!fresh.hasDocument());
            if (pass == 1) {
                CHECK(!next.setStartup(id,ZKHost::FramePlugins::Disabled));
            } else {
                CHECK(policy->currentIndex() == (pass == 2 ? 1 : pass == 3 ? 2 : 0));
                const int choice = pass == 0 ? 1 : pass == 2 ? 2 : 0;
                policy->setCurrentIndex(choice);
                policy->activated(choice);
                CHECK(next.startup(id) == choice);
                CHECK((next.manager.status(id).state == PluginState::Active) == (pass == 2));
            }
            CHECK(next.stop());
        }
    }
    return 0;
}
