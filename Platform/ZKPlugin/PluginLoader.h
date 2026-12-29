#pragma once
#include "IZKPlugin.h"
#include "PluginDiscovery.h"
#include <QPluginLoader>

namespace ZKPluginRuntime
{
// One loader per entry, owned by the host until process shutdown.
class ZKPLUGIN_EXPORT PluginLoader
{
public:
    explicit PluginLoader(const DiscoveredPlugin& plugin);
    IZKPlugin* load(const QString& hostBuildId, QString* error = nullptr);
    QObject* entryObject();
    bool resident() const;
    bool unchanged() const;
    const DiscoveredPlugin& source() const;

private:
    DiscoveredPlugin m_source;
    QByteArray m_fingerprint;
    QPluginLoader m_loader;
    IZKPlugin* m_entry = nullptr;
};
}
