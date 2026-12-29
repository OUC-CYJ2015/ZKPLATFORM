#pragma once
#include "IZKPlugin.h"
#include "ServiceRegistry.h"
#include <QPointer>

namespace ZKPluginRuntime
{
class ZKPLUGIN_EXPORT PluginContext final : public IZKPluginContext
{
public:
    explicit PluginContext(ServiceRegistry& registry) : m_registry(&registry) {}
    QObject* service(const QString& id, int major, int minMinor) const noexcept override
    {
        return m_registry ? m_registry->resolve(id, major, minMinor) : nullptr;
    }

private:
    QPointer<ServiceRegistry> m_registry;
};
}
