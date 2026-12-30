#include <PluginManager.h>
#include <PluginLoader.h>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QProcess>
#include <QJsonDocument>
#include <QJsonArray>

using namespace ZKPluginRuntime;
#define CHECK(expr) do { if (!(expr)) { qCritical("Line %d: %s", __LINE__, #expr); return 1; } } while (false)

struct Context final : IZKPluginContext
{
    bool allowTest = false;
    bool blockPause = false;
    mutable QStringList events;
    QObject* service(const QString& id, int, int) const noexcept override
    {
        events.append(id);
        if ((!allowTest && id == QStringLiteral("test")) ||
            (blockPause && id == QStringLiteral("pause.a")))
            return nullptr;
        return QCoreApplication::instance();
    }
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    if (argc == 5) {
        // Only the child maps DLLs. Always reap it before checking cleanup.
        QTemporaryDir temp;
        CHECK(temp.isValid());
        QProcess child;
        child.setProcessChannelMode(QProcess::ForwardedChannels);
        child.start(app.applicationFilePath(), app.arguments().mid(1) << temp.path());
        const bool finished = child.waitForStarted(5000) && child.waitForFinished(90000);
        if (!finished) {
            child.kill();
            child.waitForFinished(5000);
        }
        CHECK(temp.remove());
        CHECK(finished && child.exitStatus() == QProcess::NormalExit && child.exitCode() == 0);
        return 0;
    }
    CHECK(argc == 6);
    QDir root(app.arguments().last());
    const auto a = QStringLiteral("org.test.a");
    const auto b = QStringLiteral("org.test.b");
    const auto c = QStringLiteral("org.test.c");
    const auto other = QStringLiteral("com.zkun.test.contract");
    const auto build = QStringLiteral("test-only");
    const QStringList ids{a, b, c, other};
    QMap<QString, QString> paths;
    for (int i = 0; i < ids.size(); ++i) {
        const auto src = app.arguments().at(i + 1);
        CHECK(root.mkdir(ids[i]));
        paths[ids[i]] = root.filePath(ids[i] + QLatin1Char('/') + QFileInfo(src).fileName());
        CHECK(QFile::copy(src, paths[ids[i]]));
    }

    Context context;
    PluginManager manager(root.path(), build, context);
    const auto catalog = manager.refresh();
    CHECK(catalog.byId.size() == 4 && catalog.issues.isEmpty());
    CHECK(!manager.status(a).resident && context.events.isEmpty());
    const QStringList expected{c, b, a};
    CHECK(PluginDependencyResolver::resolve(catalog, {a}).order == expected);
    auto graph = catalog;
    graph.byId.remove(c);
    auto plan = PluginDependencyResolver::resolve(graph);
    CHECK(plan.errors.value(a).contains(c) && plan.order == QStringList{other});
    graph = catalog;
    graph.byId[c].manifest.dependencies.append(PluginDependency{a, QStringLiteral("1.0.0")});
    plan = PluginDependencyResolver::resolve(graph);
    CHECK(plan.errors.size() == 3 && plan.order == QStringList{other});
    CHECK(plan.errors.value(a).contains(QStringLiteral("org.test.a -> org.test.b -> org.test.c -> org.test.a")));
    graph = catalog;
    for (const auto& version : {QStringLiteral("1.1.9"), QStringLiteral("2.0.0")}) {
        graph.byId[c].manifest.descriptor.version = version;
        const auto error = PluginDependencyResolver::resolve(graph).errors.value(a);
        CHECK(error.contains(version) && error.contains(QStringLiteral("1.2.0")));
    }

    QString error;
    auto spoofed = catalog.byId.value(a);
    spoofed.manifest.descriptor.pluginId = other;
    PluginLoader loader(spoofed);
    CHECK(!loader.load(build, &error) && !loader.resident());
    const auto lastCode = [&] {
        return manager.diagnostics().value(QStringLiteral("events")).toArray().last()
            .toObject().value(QStringLiteral("code")).toInt(-1);
    };
    auto summary = [&](const QString& id) {
        const auto items = manager.diagnostics().value("plugins").toArray();
        for (const auto& item : items)
            if (item.toObject().value("pluginId").toString() == id) return item.toObject();
        return QJsonObject{};
    };
    CHECK(!manager.load(QStringLiteral("unknown"), &error));
    CHECK(lastCode() == int(PluginError::DependencyFailed));
    CHECK(QFile::remove(paths[c]));
    CHECK(!manager.load(a, &error) && !error.isEmpty() && manager.loadedIds().isEmpty());
    CHECK(lastCode() == int(PluginError::LoadFailed));
    manager.refresh();
    CHECK(!summary(a).value("canActivate").toBool() && summary(a).value("dependencyError").toString().contains(c));
    CHECK(QFile::copy(app.arguments().at(3), paths[c]));
    manager.refresh();
    CHECK(!manager.load(other, &error) && error.contains(other));
    CHECK(lastCode() == int(PluginError::CallbackRejected));
    CHECK(manager.status(other).state == PluginState::Unloaded && manager.status(other).resident);
    context.events.clear();
    CHECK(manager.load(a, &error) && error.isEmpty());
    CHECK(manager.loadedIds() == expected);
    CHECK(context.events.join(QLatin1Char(',')) == QStringLiteral("init.c,init.b,init.a"));
    CHECK(manager.status(a).state == PluginState::Loaded);
    manager.refresh();
    CHECK(manager.load(a) && context.events.size() == 3);
    CHECK(manager.activate(a) && manager.activate(a));
    CHECK(context.events.size() == 6 && manager.status(c).state == PluginState::Active);
    CHECK(!summary(c).value("canPause").toBool() && summary(c).value("requiredBy").toArray().contains(b));
    CHECK(summary(a).value("canPause").toBool());
    CHECK(!manager.pause(c, &error) && error.contains(b));
    CHECK(manager.pause(a) && manager.status(a).state == PluginState::Paused);
    CHECK(manager.activate(a) && context.events.count(QStringLiteral("init.a")) == 1);

    if (qEnvironmentVariableIsSet("ZK_PLUGIN_STRESS")) {
        context.allowTest = true;
        CHECK(manager.load(other, &error) && error.isEmpty());
        for (int i = 0; i < 100; ++i) {
            CHECK(manager.refresh().issues.isEmpty());
            CHECK(manager.load(a) && manager.pause(a) && manager.pause(b) && manager.pause(c));
            CHECK(manager.activate(a) && manager.activate(other) && manager.pause(other));
            CHECK(manager.loadedIds().size() == 4);
        }
        CHECK(context.events.count(QStringLiteral("init.a")) == 1);
        CHECK(context.events.count(QStringLiteral("init.b")) == 1);
        CHECK(context.events.count(QStringLiteral("init.c")) == 1);
        CHECK(context.events.count(QStringLiteral("test")) == 1);
        const auto log = manager.diagnostics();
        CHECK(log.value(QStringLiteral("events")).toArray().size() == 512);
        CHECK(log.value(QStringLiteral("eventCount")).toInt() > 512);
    }

    // A second candidate invalidates the disk index even when Windows locks the DLL.
    const auto extra = root.filePath(a + QStringLiteral("/other-") + QFileInfo(paths[a]).fileName());
    CHECK(QFile::copy(app.arguments().at(1), extra));
    manager.refresh();
    CHECK(manager.status(a).restart == RestartAction::Update && manager.status(a).resident);
    CHECK(manager.load(a) && context.events.count(QStringLiteral("init.a")) == 1);
    CHECK(manager.diagnostics().value(QStringLiteral("issues")).toArray().size() == 2);
    CHECK(QJsonDocument(manager.diagnostics()).toJson().contains("candidate-rejected"));
    CHECK(QFile::remove(extra));
    manager.refresh();
    CHECK(manager.status(a).restart == RestartAction::None);
#ifdef Q_OS_UNIX
    // Replace the directory entry, never modify a mapped inode in place.
    CHECK(QFile::remove(paths[a]));
    CHECK(QFile::copy(app.arguments().at(1), paths[a]));
    QFile replacement(paths[a]);
    CHECK(replacement.open(QIODevice::Append));
    CHECK(replacement.write("repack") == 6);
    replacement.close();
    CHECK(manager.refresh().byId.contains(a));
    CHECK(manager.status(a).restart == RestartAction::Update);
    CHECK(manager.status(a).residentVersion == QStringLiteral("1.10.0"));
    CHECK(QFile::remove(paths[b]));
    manager.refresh();
    CHECK(manager.status(b).restart == RestartAction::Remove && !manager.status(b).discovered);
    CHECK(!summary(b).value("canActivate").toBool() && summary(b).value("restart").toInt() == int(RestartAction::Remove));
    CHECK(manager.status(b).resident && manager.load(a));
#endif
    context.events.clear();
    context.blockPause = true;
    CHECK(!manager.shutdown(&error) && !error.isEmpty());
    CHECK(manager.status(a).state == PluginState::Active);
    context.blockPause = false;
    context.events.clear();
    CHECK(manager.shutdown(&error) && error.isEmpty());
    CHECK(context.events.join(QLatin1Char(',')) == QStringLiteral("pause.a,shutdown.a,pause.b,shutdown.b,pause.c,shutdown.c"));
    CHECK(manager.loadedIds().isEmpty() && !manager.load(a));
    CHECK(QFile::copy(app.arguments().at(1), extra));
    CHECK(manager.refresh().byId.contains(a)); // closed catalog is frozen despite duplicate
    CHECK(!manager.activate(a));
    CHECK(lastCode() == int(PluginError::Busy));
    CHECK(!manager.exportDiagnostics(root.path(), &error) && !error.isEmpty());
    const auto report = qEnvironmentVariable("ZK_PLUGIN_REPORT", root.filePath(QStringLiteral("report.json")));
    CHECK(manager.exportDiagnostics(report, &error) && error.isEmpty());
    QFile saved(report);
    CHECK(saved.open(QIODevice::ReadOnly));
    CHECK(QJsonDocument::fromJson(saved.readAll()).object() == manager.diagnostics());
    CHECK(manager.status(a).state == PluginState::Unloaded && manager.status(a).resident);
    return 0;
}
