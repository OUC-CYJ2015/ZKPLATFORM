#include "PluginManifest.h"
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>

namespace ZKPluginRuntime
{
namespace
{
bool validId(const QString& id)
{
    // Canonical spelling is identical on case-sensitive and insensitive filesystems.
    static const QRegularExpression pattern(
        QStringLiteral(R"(\A[a-z][a-z0-9-]*(?:\.[a-z][a-z0-9-]*)+\z)"));
    return pattern.match(id).hasMatch();
}

bool validVersion(const QString& version)
{
    static const QRegularExpression pattern(QStringLiteral(R"(\A[0-9]+\.[0-9]+\.[0-9]+\z)"));
    if (!pattern.match(version).hasMatch())
        return false;
    for (const auto& part : version.split(QLatin1Char('.'))) {
        bool ok = false;
        part.toInt(&ok);
        if (!ok)
            return false;
    }
    return true;
}
}

PluginError parsePluginManifest(const QJsonObject& metadata, const QString& hostBuildId,
                                PluginManifest& out, QString* error)
{
    out = PluginManifest{};
    const auto status = checkPluginCompatibility(metadata, hostBuildId, error);
    if (status != PluginError::Ok)
        return status;
    const auto invalid = [error](const QString& field) {
        if (error)
            *error = QStringLiteral("Invalid plugin metadata: ") + field;
        return PluginError::InvalidArgument;
    };

    const auto data = metadata.value(QStringLiteral("MetaData")).toObject();
    PluginManifest parsed;
    auto& descriptor = parsed.descriptor;
    descriptor.pluginId = data.value(QStringLiteral("pluginId")).toString();
    descriptor.displayName = data.value(QStringLiteral("displayName")).toString().trimmed();
    descriptor.provider = data.value(QStringLiteral("provider")).toString().trimmed();
    descriptor.version = data.value(QStringLiteral("version")).toString();
    descriptor.abiVersion = data.value(QStringLiteral("abiVersion")).toInt();
    if (!validId(descriptor.pluginId))
        return invalid(QStringLiteral("pluginId"));
    if (descriptor.displayName.isEmpty())
        return invalid(QStringLiteral("displayName"));
    if (descriptor.provider.isEmpty())
        return invalid(QStringLiteral("provider"));
    if (!validVersion(descriptor.version))
        return invalid(QStringLiteral("version"));

    parsed.apiMajor = data.value(QStringLiteral("apiMajor")).toInt();
    parsed.minApiMinor = data.value(QStringLiteral("minApiMinor")).toInt();
    parsed.buildId = hostBuildId;
    const auto automatic = data.value(QStringLiteral("autoLoad"));
    if (!automatic.isBool())
        return invalid(QStringLiteral("autoLoad"));
    parsed.autoLoad = automatic.toBool();

    const auto deps = data.value(QStringLiteral("dependencies"));
    if (!deps.isArray())
        return invalid(QStringLiteral("dependencies"));
    QSet<QString> seen;
    for (const auto& entry : deps.toArray()) {
        const auto object = entry.toObject();
        const auto id = object.value(QStringLiteral("pluginId")).toString();
        const auto version = object.value(QStringLiteral("minVersion")).toString();
        const auto prefix = QStringLiteral("dependencies[%1].").arg(parsed.dependencies.size());
        if (!validId(id) || id == descriptor.pluginId || seen.contains(id))
            return invalid(prefix + QStringLiteral("pluginId"));
        if (!validVersion(version))
            return invalid(prefix + QStringLiteral("minVersion"));
        seen.insert(id);
        parsed.dependencies.append(PluginDependency{id, version});
    }
    out = parsed;
    return PluginError::Ok;
}
}
