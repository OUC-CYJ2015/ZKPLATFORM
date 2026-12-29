#include "PluginCompatibility.h"
#include "IZKPlugin.h"

namespace ZKPluginRuntime
{
PluginError checkPluginCompatibility(const QJsonObject& metadata,
                                     const QString& hostBuildId, QString* error)
{
    if (error)
        error->clear();
    const auto fail = [error](PluginError code, const QString& field) {
        if (error)
            *error = QStringLiteral("Invalid or incompatible plugin field: ") + field;
        return code;
    };

    if (metadata.value(QStringLiteral("IID")).toString() != QStringLiteral(ZK_PLUGIN_IID))
        return fail(PluginError::AbiMismatch, QStringLiteral("IID"));
    const auto data = metadata.value(QStringLiteral("MetaData")).toObject();
    if (data.isEmpty())
        return fail(PluginError::InvalidArgument, QStringLiteral("MetaData"));
    if (data.value(QStringLiteral("abiVersion")).toInt(-1) != kPluginAbiVersion)
        return fail(PluginError::AbiMismatch, QStringLiteral("abiVersion"));
    if (data.value(QStringLiteral("apiMajor")).toInt(-1) != kPluginApiMajor)
        return fail(PluginError::AbiMismatch, QStringLiteral("apiMajor"));
    const int minor = data.value(QStringLiteral("minApiMinor")).toInt(-1);
    if (minor < 0 || minor > kPluginApiMinor)
        return fail(PluginError::AbiMismatch, QStringLiteral("minApiMinor"));
    if (hostBuildId.trimmed().isEmpty())
        return fail(PluginError::InvalidArgument, QStringLiteral("hostBuildId"));
    if (data.value(QStringLiteral("buildId")).toString() != hostBuildId)
        return fail(PluginError::AbiMismatch, QStringLiteral("buildId"));
    return PluginError::Ok;
}
}
