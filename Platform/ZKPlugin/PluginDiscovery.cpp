#include "PluginDiscovery.h"
#include <QDir>
#include <QLibrary>
#include <QPluginLoader>

namespace ZKPluginRuntime
{
namespace
{
bool linked(const QFileInfo& info)
{
    return info.isSymLink() || info.isJunction();
}
}

PluginCatalog PluginDiscovery::scan(const QString& trustedRoot, const QString& hostBuildId)
{
    PluginCatalog result;
    const auto reject = [&result](const QString& path, const QString& message,
                                  PluginError code = PluginError::InvalidArgument) {
        result.issues.append(DiscoveryIssue{path, code, message});
    };
    const QFileInfo root(trustedRoot);
    const auto base = root.canonicalFilePath();
    if (!root.isAbsolute() || !root.isDir() || linked(root) || !root.isReadable() || base.isEmpty()) {
        reject(trustedRoot, QStringLiteral("Expected an absolute, readable trusted directory"));
        return result;
    }
    if (hostBuildId.trimmed().isEmpty()) {
        reject(base, QStringLiteral("Missing hostBuildId"));
        return result;
    }

    const auto dirs = QDir(base).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const auto& dir : dirs) {
        if (linked(dir) || !dir.isReadable() || dir.canonicalPath() != base) {
            reject(dir.filePath(), QStringLiteral("Invalid plugin directory"));
            continue;
        }
        const auto package = dir.canonicalFilePath();
        if (package.isEmpty()) {
            reject(dir.filePath(), QStringLiteral("Cannot resolve plugin directory"));
            continue;
        }
        QVector<DiscoveredPlugin> matches;
        const auto files = QDir(package).entryInfoList(QDir::Files, QDir::Name);
        for (const auto& file : files) {
            if (!QLibrary::isLibrary(file.fileName()))
                continue;
            const auto path = file.absoluteFilePath();
            if (linked(file) || !file.isReadable() || file.canonicalPath() != package) {
                reject(path, QStringLiteral("Invalid plugin file"));
                continue;
            }
            QPluginLoader reader(path);
            const auto metadata = reader.metaData();
            if (metadata.isEmpty()) {
                reject(path, reader.errorString());
                continue;
            }
            PluginManifest manifest;
            QString error;
            const auto status = parsePluginManifest(metadata, hostBuildId, manifest, &error);
            if (status != PluginError::Ok) {
                reject(path, error, status);
                continue;
            }
            if (manifest.descriptor.pluginId != dir.fileName()) {
                reject(path, QStringLiteral("Directory does not match pluginId: ")
                    + manifest.descriptor.pluginId);
                continue;
            }
            matches.append(DiscoveredPlugin{path, manifest});
        }
        // A valid ID maps to exactly one directory. Never pick a winner by file order.
        if (matches.size() == 1)
            result.byId.insert(dir.fileName(), matches.first());
        else if (matches.size() > 1) {
            for (const auto& match : matches)
                reject(match.filePath, QStringLiteral("Duplicate pluginId: ") + dir.fileName(),
                       PluginError::DuplicatePlugin);
        }
    }
    return result;
}
}
