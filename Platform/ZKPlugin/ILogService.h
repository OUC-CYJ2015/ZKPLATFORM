#pragma once
#include "IZKPlugin.h"
#include "PlatformServices.h"

#define ZK_LOG_SERVICE_IID "com.zkun.platform.ILogService/1.0"

namespace ZKPluginRuntime
{
enum class LogLevel { Debug, Info, Warning, Error };

class ILogService
{
public:
    virtual bool write(LogLevel level, const QString& pluginId, const QString& message) noexcept = 0;

protected:
    virtual ~ILogService() = default;
};
}
Q_DECLARE_INTERFACE(ZKPluginRuntime::ILogService, ZK_LOG_SERVICE_IID)

namespace ZKPluginRuntime
{
inline ILogService* logService(const IZKPluginContext& context) noexcept
{
    return qobject_cast<ILogService*>(context.service(Services::log(), 1, 0));
}
}
