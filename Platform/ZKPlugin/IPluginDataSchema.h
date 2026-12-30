#pragma once
#include "IPluginDataService.h"

namespace ZKPluginRuntime
{
struct PluginDataDescriptor
{
    int current = 1;
    int oldest = 1;
};

enum class PluginDataStatus { Unavailable, Absent, Current, UpgradeRequired, TooOld, Future };

// Synchronous pure transformation. No host calls, file writes or event processing.
class IPluginDataMigrator
{
public:
    virtual bool upgradeOne(int fromVersion, QJsonObject& data, QString* error) const = 0;
protected:
    virtual ~IPluginDataMigrator() = default;
};

class IPluginDataSchema
{
public:
    virtual bool declareSchema(PluginDataDescriptor schema, QString* error) noexcept = 0;
    virtual PluginDataStatus status(const QString& document) const noexcept = 0;
    virtual bool migrate(const QString& document, const PluginDataSnapshot& expected,
                         const IPluginDataMigrator& migrator, QString* error) noexcept = 0;
protected:
    virtual ~IPluginDataSchema() = default;
};
}
Q_DECLARE_INTERFACE(ZKPluginRuntime::IPluginDataSchema, "com.zkun.platform.IPluginDataSchema/1.0")
namespace ZKPluginRuntime
{
inline IPluginDataSchema* pluginDataSchema(const IZKPluginContext& context) noexcept
{
    return qobject_cast<IPluginDataSchema*>(context.service(Services::pluginDataSchema(), 1, 0));
}
}
