#include <PluginDiscovery.h>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QPluginLoader>
#include <QTemporaryDir>

using namespace ZKPluginRuntime;

#define CHECK(expr) do { if (!(expr)) { qCritical("Line %d: %s", __LINE__, #expr); return 1; } } while (false)

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    CHECK(argc == 2);
    const auto fixture = app.arguments().at(1);
    const auto build = QStringLiteral("test-only");
    const auto id = QStringLiteral("com.zkun.test.contract");
    const auto meta = QPluginLoader(fixture).metaData();
    PluginManifest manifest;
    QString error;
    const auto parse = [&](const QString& field, QJsonValue value) {
        auto outer = meta;
        auto data = outer.value(QStringLiteral("MetaData")).toObject();
        data.insert(field, value);
        outer[QStringLiteral("MetaData")] = data;
        return parsePluginManifest(outer, build, manifest, &error);
    };
    const auto deps = QStringLiteral("dependencies");
    const auto key = QStringLiteral("pluginId");
    const auto minimum = QStringLiteral("minVersion");
    QJsonObject dep{{key, QStringLiteral("com.zkun.core")}, {minimum, QStringLiteral("1.12.3")}};
    CHECK(parse(deps, QJsonArray{dep}) == PluginError::Ok);
    CHECK(manifest.dependencies.size() == 1 && manifest.dependencies.first().minVersion == dep[minimum].toString());
    CHECK(parse(deps, QJsonArray{dep, dep}) == PluginError::InvalidArgument);
    CHECK(error.contains(QStringLiteral("dependencies[1]")) && manifest.descriptor.pluginId.isEmpty());
    dep[minimum] = QStringLiteral("1.0");
    CHECK(parse(deps, QJsonArray{dep}) == PluginError::InvalidArgument);
    dep[minimum] = QStringLiteral("1.0.0");
    dep[key] = id;
    CHECK(parse(deps, QJsonArray{dep}) == PluginError::InvalidArgument);
    CHECK(parse(deps, QJsonObject{}) == PluginError::InvalidArgument);
    CHECK(parse(key, QStringLiteral("../other")) == PluginError::InvalidArgument);
    CHECK(parse(key, QStringLiteral("com..other")) == PluginError::InvalidArgument);
    CHECK(parse(QStringLiteral("provider"), QJsonValue::Undefined) == PluginError::InvalidArgument);
    CHECK(parse(QStringLiteral("displayName"), QStringLiteral(" ")) == PluginError::InvalidArgument);
    CHECK(parse(QStringLiteral("version"), QStringLiteral("1.0.0-beta")) == PluginError::InvalidArgument);
    CHECK(parse(QStringLiteral("version"), QStringLiteral("1.0.2147483648")) == PluginError::InvalidArgument);
    CHECK(parse(QStringLiteral("autoLoad"), 1) == PluginError::InvalidArgument);
    CHECK(parse(QStringLiteral("autoLoad"), true) == PluginError::Ok && manifest.autoLoad);

    QTemporaryDir temp;
    CHECK(temp.isValid());
    QDir root(temp.path());
    const auto scan = [&] { return PluginDiscovery::scan(temp.path(), build); };
    CHECK(PluginDiscovery::scan(QStringLiteral("."), build).issues.size() == 1);
    CHECK(PluginDiscovery::scan(root.filePath(id), build).issues.size() == 1);
    CHECK(PluginDiscovery::scan(temp.path(), {}).issues.size() == 1);
    CHECK(scan().byId.isEmpty() && scan().issues.isEmpty());
    CHECK(root.mkdir(id));
    const QDir package(root.filePath(id));
    const auto name = QFileInfo(fixture).fileName();
    const auto path = package.filePath(name);
    CHECK(QFile::copy(fixture, path));
    CHECK(QFile::copy(fixture, root.filePath(name))); // ignore loose files
    CHECK(package.mkdir(QStringLiteral("nested")));
    CHECK(QFile::copy(fixture, package.filePath(QStringLiteral("nested/") + name)));
    QPluginLoader observer(path);
    const auto first = scan();
    CHECK(first.byId.size() == 1 && first.issues.isEmpty() && !observer.isLoaded());
    CHECK(first.byId.value(id).manifest.descriptor.version == QStringLiteral("1.0.0"));
    CHECK(first.byId.value(id).filePath == path);
    const auto incompatible = PluginDiscovery::scan(temp.path(), QStringLiteral("other"));
    CHECK(incompatible.byId.isEmpty() && incompatible.issues.size() == 1);
    CHECK(incompatible.issues.first().code == PluginError::AbiMismatch);

    const auto second = package.filePath(QStringLiteral("copy-") + name);
    CHECK(QFile::copy(fixture, second));
    const auto duplicates = scan();
    CHECK(duplicates.byId.isEmpty() && duplicates.issues.size() == 2);
    for (const auto& issue : duplicates.issues)
        CHECK(issue.code == PluginError::DuplicatePlugin && issue.message.contains(id));
    CHECK(QFile::remove(second));
    CHECK(scan().byId.contains(id));
#ifdef Q_OS_UNIX
    CHECK(QFile::link(root.filePath(name), second));
    const auto linked = scan();
    CHECK(linked.byId.contains(id) && linked.issues.size() == 1);
    CHECK(QFile::remove(second));
#endif
    QFile broken(second);
    CHECK(broken.open(QIODevice::WriteOnly));
    CHECK(broken.write("not a library") > 0);
    broken.close();
    CHECK(root.mkdir(QStringLiteral("wrong")));
    CHECK(QFile::copy(fixture, root.filePath(QStringLiteral("wrong/") + name)));
    const auto mixed = scan();
    CHECK(mixed.byId.contains(id) && mixed.issues.size() == 2);
    CHECK(QFile::remove(path));
    CHECK(scan().byId.isEmpty() && first.byId.contains(id));
    return 0;
}
