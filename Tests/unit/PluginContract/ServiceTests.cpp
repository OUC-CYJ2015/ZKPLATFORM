#include <PluginContext.h>
#include <LogService.h>
#include <QCoreApplication>
#include <QPluginLoader>
#include <QJsonObject>
#include <QThread>

using namespace ZKPluginRuntime;
#define CHECK(expr) do { if (!(expr)) { qCritical("Line %d: %s", __LINE__, #expr); return 1; } } while (false)

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    CHECK(argc == 2);
    ServiceRegistry registry;
    PluginContext context(registry);
    QObject one, two;
    QString error;
    const auto id = QStringLiteral("org.test.host");
    CHECK(!registry.registerService(QStringLiteral("bad id"), 1, 0, &one, &error));
    CHECK(!error.isEmpty());
    CHECK(!registry.registerService(id, 0, 1, &one));
    CHECK(!registry.registerService(id, 1, -1, &one));
    CHECK(!registry.registerService(id, 1, 0, nullptr));
    CHECK(registry.registerService(id, 1, 3, &one, &error) && error.isEmpty());
    CHECK(!registry.registerService(id, 1, 4, &two));
    CHECK(registry.registerService(id, 2, 0, &two));
    CHECK(context.service(id, 1, 3) == &one && context.service(id, 1, 0) == &one);
    CHECK(!context.service(id, 1, 4) && !context.service(id, 1, -1));
    CHECK(context.service(id, 2, 0) == &two && !context.service(id, 3, 0));
    CHECK(!registry.unregisterService(id, 1, &two));
    CHECK(registry.unregisterService(id, 1, &one) && !context.service(id, 1, 0));
    {
        QObject temporary;
        CHECK(registry.registerService(id, 1, 0, &temporary));
    }
    CHECK(!context.service(id, 1, 0));
    CHECK(registry.registerService(id, 1, 0, &one));
    auto temporary = std::make_unique<ServiceRegistry>();
    PluginContext orphan(*temporary);
    temporary.reset();
    CHECK(!orphan.service(id, 1, 0));

    CHECK(!logService(context));
    CHECK(!registry.registerService(Services::log(), 1, 0, &one));
    LogService log;
    CHECK(registry.registerService(Services::log(), 1, 0, &log));
    CHECK(logService(context) == &log);
    CHECK(!context.service(Services::project(), 1, 0));
    bool blocked = false;
    std::unique_ptr<QThread> worker(QThread::create([&] {
        blocked = !context.service(id, 1, 0) && !registry.unregisterService(id, 1, &one)
            && !log.write(LogLevel::Info, id, id);
    }));
    worker->start();
    CHECK(worker->wait() && blocked);

    QPluginLoader loader(app.arguments().at(1));
    auto* plugin = qobject_cast<IZKPlugin*>(loader.instance());
    CHECK(plugin && plugin->initialize(context, &error));
    CHECK(log.records().size() == 1);
    const auto event = log.records().first().toObject();
    CHECK(event.value(QStringLiteral("pluginId")).toString() == QStringLiteral("com.zkun.test.contract"));
    CHECK(event.value(QStringLiteral("message")).toString() == QStringLiteral("fixture initialized"));
    CHECK(event.value(QStringLiteral("level")).toInt(-1) == int(LogLevel::Info));
    plugin->shutdown();
    CHECK(!log.write(LogLevel::Info, {}, id) && !log.write(LogLevel::Error, id, {}));
    for (int i = 0; i < 512; ++i)
        CHECK(log.write(LogLevel::Warning, id, QString::number(i)));
    CHECK(log.records().size() == 512);
    CHECK(log.records().first().toObject().value(QStringLiteral("seq")).toInt() == 2);
    CHECK(registry.unregisterService(Services::log(), 1, &log));
    CHECK(!logService(context));
    return 0;
}
