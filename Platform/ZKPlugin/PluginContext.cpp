#include "PluginContext.h"

namespace ZKPluginRuntime
{
PluginContext::PluginContext(ServiceRegistry& registry) : m_registry(&registry) {}

PluginContext::~PluginContext() = default;

QObject* PluginContext::service(const QString& id, int major, int minMinor) const noexcept
{
    return m_registry ? m_registry->resolve(id, major, minMinor) : nullptr;
}
}
