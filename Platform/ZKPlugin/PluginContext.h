#pragma once
#include "IZKPlugin.h"
#include "ServiceRegistry.h"
#include <QPointer>

namespace ZKPluginRuntime
{
class ZKPLUGIN_EXPORT PluginContext final : public IZKPluginContext
{
public:
    explicit PluginContext(ServiceRegistry& registry);
    ~PluginContext() override;
    QObject* service(const QString& id, int major, int minMinor) const noexcept override;

private:
    QPointer<ServiceRegistry> m_registry;
};
}
