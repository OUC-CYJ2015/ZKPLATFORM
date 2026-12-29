#include "PluginLoader.h"
#include "PluginFile_p.h"
#include <QFileInfo>

namespace ZKPluginRuntime
{
PluginLoader::PluginLoader(const DiscoveredPlugin& plugin) : m_source(plugin),
    m_fingerprint(fingerprint(plugin.filePath)) {}

const DiscoveredPlugin& PluginLoader::source() const { return m_source; }
bool PluginLoader::resident() const { return m_loader.isLoaded(); }

bool PluginLoader::unchanged() const
{
    const QFileInfo file(m_source.filePath);
    return file.isFile() && !file.isSymLink() && file.canonicalFilePath() == m_source.filePath &&
        !m_fingerprint.isEmpty() && fingerprint(m_source.filePath) == m_fingerprint;
}

QObject* PluginLoader::entryObject()
{
    return m_entry ? m_loader.instance() : nullptr;
}

IZKPlugin* PluginLoader::load(const QString& hostBuildId, QString* error)
{
    if (error)
        error->clear();
    const auto fail = [&](const QString& reason) -> IZKPlugin* {
        if (error)
            *error = m_source.filePath + QStringLiteral(": ") + reason;
        return nullptr;
    };
    if (hostBuildId != m_source.manifest.buildId)
        return fail(QStringLiteral("Host build mismatch"));
    if (m_entry)
        return m_entry;
    if (!unchanged())
        return fail(QStringLiteral("File changed since discovery"));
    m_loader.setFileName(m_source.filePath);
    PluginManifest actual;
    QString reason;
    if (parsePluginManifest(m_loader.metaData(), hostBuildId, actual, &reason) != PluginError::Ok)
        return fail(reason);
    const auto& expected = m_source.manifest;
    if (actual.descriptor.pluginId != expected.descriptor.pluginId ||
        actual.descriptor.version != expected.descriptor.version ||
        actual.dependencies.size() != expected.dependencies.size())
        return fail(QStringLiteral("Manifest changed since discovery"));
    for (qsizetype i = 0; i < actual.dependencies.size(); ++i) {
        if (actual.dependencies[i].pluginId != expected.dependencies[i].pluginId ||
            actual.dependencies[i].minVersion != expected.dependencies[i].minVersion)
            return fail(QStringLiteral("Dependency changed since discovery"));
    }
    auto* object = m_loader.instance();
    if (!object)
        return fail(m_loader.errorString());
    m_entry = qobject_cast<IZKPlugin*>(object);
    if (!m_entry)
        return fail(QStringLiteral("Missing IZKPlugin interface"));
    return m_entry;
}
}
