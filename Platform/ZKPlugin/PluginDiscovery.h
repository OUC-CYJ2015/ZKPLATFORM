#pragma once

#include "PluginManifest.h"
#include <QMap>

namespace ZKPluginRuntime
{
struct DiscoveredPlugin
{
    QString filePath;
    PluginManifest manifest;
};

struct DiscoveryIssue
{
    QString path;
    PluginError code;
    QString message;
};

struct PluginCatalog
{
    QMap<QString, DiscoveredPlugin> byId;
    QVector<DiscoveryIssue> issues;
};

class ZKPLUGIN_EXPORT PluginDiscovery
{
public:
    // Fresh snapshot only. Does not instantiate plugins or change the live registry.
    static PluginCatalog scan(const QString& trustedRoot, const QString& hostBuildId);
};
}
