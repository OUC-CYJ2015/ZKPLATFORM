#pragma once

#include "ZKPlugin.h"
#include <QtCore/QJsonObject>

namespace ZKPluginRuntime
{
inline constexpr int kPluginApiMajor = 1;
inline constexpr int kPluginApiMinor = 0;

// Input is the outer QPluginLoader::metaData() object, before instance().
// The host supplies its own package build ID, never one read from the plugin.
// This checks binary compatibility only; dependency resolution belongs to discovery.
ZKPLUGIN_EXPORT PluginError checkPluginCompatibility(
    const QJsonObject& metadata, const QString& hostBuildId, QString* error = nullptr);
}
