#include <IZKPlugin.h>
#include <PluginCompatibility.h>
#include <QCoreApplication>
#include <QPluginLoader>

using namespace ZKPluginRuntime;

#define CHECK(expr) do { if (!(expr)) { qCritical("Line %d: %s", __LINE__, #expr); return 1; } } while (false)

struct Context final : IZKPluginContext
{
    QObject* service(const QString& id, int major, int minor) const noexcept override
    {
        return id == QStringLiteral("test") && major == 1 && minor == 0
            ? QCoreApplication::instance() : nullptr;
    }
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    CHECK(argc == 2);
    QPluginLoader loader(app.arguments().at(1));
    const auto metadata = loader.metaData();
    const auto build = QStringLiteral("test-only");
    QString error;
    CHECK(checkPluginCompatibility({}, build, &error) == PluginError::AbiMismatch);
    CHECK(checkPluginCompatibility(metadata, {}, &error) == PluginError::InvalidArgument);
    auto wrong = metadata;
    wrong[QStringLiteral("IID")] = QStringLiteral("other");
    CHECK(checkPluginCompatibility(wrong, build) == PluginError::AbiMismatch);
    wrong = metadata;
    wrong.remove(QStringLiteral("MetaData"));
    CHECK(checkPluginCompatibility(wrong, build) == PluginError::InvalidArgument);
    const auto rejects = [&](const QString& key, QJsonValue value) {
        auto copy = metadata;
        auto data = copy.value(QStringLiteral("MetaData")).toObject();
        data.insert(key, value);
        copy[QStringLiteral("MetaData")] = data;
        return checkPluginCompatibility(copy, build, &error) == PluginError::AbiMismatch
            && error.contains(key);
    };
    CHECK(rejects(QStringLiteral("abiVersion"), 2));
    CHECK(rejects(QStringLiteral("apiMajor"), 2));
    CHECK(rejects(QStringLiteral("minApiMinor"), kPluginApiMinor + 1));
    CHECK(rejects(QStringLiteral("minApiMinor"), -1));
    CHECK(rejects(QStringLiteral("minApiMinor"), 0.5));
    CHECK(rejects(QStringLiteral("abiVersion"), QStringLiteral("1")));
    CHECK(rejects(QStringLiteral("buildId"), QStringLiteral("other")));
    CHECK(rejects(QStringLiteral("buildId"), QJsonValue::Undefined));
    CHECK(checkPluginCompatibility(metadata, build, &error) == PluginError::Ok);
    CHECK(error.isEmpty() && !loader.isLoaded());

    PluginDescriptor descriptor;
    descriptor.pluginId = QStringLiteral("test.invalid");
    descriptor.abiVersion = kPluginAbiVersion + 1;
    ZKPluginRegistry registry;
    CHECK(!registry.registerPlugin(descriptor));
    ZKPlugin invalid(descriptor);
    bool called = false;
    invalid.setOnLoadCallback([&](const PluginDescriptor&) { called = true; return true; });
    CHECK(!invalid.load() && !called && invalid.state() == PluginState::Unloaded);
    CHECK(invalid.lastErrorCode() == PluginError::AbiMismatch);

    Context context;
    auto* plugin = qobject_cast<IZKPlugin*>(loader.instance());
    if (!plugin)
        qCritical("%s", qPrintable(loader.errorString()));
    CHECK(plugin && plugin->initialize(context, &error));
    for (int i = 0; i < 100; ++i) {
        CHECK(plugin->activate(&error));
        CHECK(!plugin->canUnload(&error));
        CHECK(plugin->deactivate(&error));
        CHECK(plugin->canUnload(&error));
    }
    plugin->shutdown();
    return 0;
}
