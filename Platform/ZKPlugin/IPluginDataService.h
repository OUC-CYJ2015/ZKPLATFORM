#pragma once
#include "IProjectService.h"

namespace ZKPluginRuntime
{
struct PluginDataSnapshot
{
    // Zero with empty data means absent. Positive versions describe stored data.
    int schemaVersion = 0;
    QJsonObject data;
};

class IPluginDataService
{
public:
    virtual QString owner() const noexcept = 0;
    virtual bool read(const QString& document, PluginDataSnapshot& out, QString* error) const noexcept = 0;
    // Compare the expected snapshot and commit both changes atomically.
    virtual bool commit(const QString& document, const PluginDataSnapshot& expected,
                        const PluginDataSnapshot& next, const QVector<ObjectEdit>& edits,
                        QString* error) noexcept = 0;
protected:
    virtual ~IPluginDataService() = default;
};
}
Q_DECLARE_INTERFACE(ZKPluginRuntime::IPluginDataService, "com.zkun.platform.IPluginDataService/1.0")
namespace ZKPluginRuntime
{
inline IPluginDataService* pluginDataService(const IZKPluginContext& context) noexcept
{
    return qobject_cast<IPluginDataService*>(context.service(Services::pluginData(), 1, 0));
}
}
