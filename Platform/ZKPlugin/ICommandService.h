#pragma once
#include "IZKPlugin.h"
#include "PlatformServices.h"

namespace ZKPluginRuntime
{
class ICommandService
{
public:
    virtual bool isRegistered(const QString& id) const noexcept = 0;
    virtual bool execute(const QString& id, QString* error) noexcept = 0;
protected:
    virtual ~ICommandService() = default;
};
}

Q_DECLARE_INTERFACE(ZKPluginRuntime::ICommandService, "com.zkun.platform.ICommandService/1.0")
namespace ZKPluginRuntime
{
inline ICommandService* commandService(const IZKPluginContext& context) noexcept
{
    return qobject_cast<ICommandService*>(context.service(Services::command(), 1, 0));
}
}
