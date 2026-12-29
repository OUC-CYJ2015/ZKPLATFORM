#pragma once

#include "PluginCompatibility.h"

namespace ZKPluginRuntime
{
struct PluginDependency
{
    QString pluginId;
    QString minVersion;
};

struct PluginManifest
{
    PluginDescriptor descriptor;
    int apiMajor = 0;
    int minApiMinor = 0;
    QString buildId;
    QVector<PluginDependency> dependencies;
    bool autoLoad = false;
};

// Takes the outer Qt metadata object. On failure out is empty, never partially parsed.
ZKPLUGIN_EXPORT PluginError parsePluginManifest(const QJsonObject& metadata,
    const QString& hostBuildId, PluginManifest& out, QString* error = nullptr);
}
