#pragma once

#include <QtCore/QObject>
#include <QtCore/QString>
#include <QtCore/QtPlugin>

#define ZK_PLUGIN_IID "com.zkun.platform.IZKPlugin/1.0"

namespace ZKPluginRuntime
{
// Host-owned. Query on the host thread. A null result means unsupported.
// Borrowed services are valid until shutdown; never delete or cache them beyond it.
class IZKPluginContext
{
public:
    virtual QObject* service(const QString& interfaceId, int major, int minMinor) const noexcept = 0;

protected:
    virtual ~IZKPluginContext() = default;
};

// The Qt loader owns the entry QObject. Calls are serialized on the host thread.
// On failure return false and optionally fill error. Never throw across the ABI.
// The descriptor (including pluginId and version) comes from Qt metadata only.
class IZKPlugin
{
public:
    virtual bool initialize(IZKPluginContext& context, QString* error) noexcept = 0;
    virtual bool activate(QString* error) noexcept = 0;
    virtual bool deactivate(QString* error) noexcept = 0;
    virtual bool canUnload(QString* reason) const noexcept = 0;
    virtual void shutdown() noexcept = 0;

protected:
    virtual ~IZKPlugin() = default;
};
}

Q_DECLARE_INTERFACE(ZKPluginRuntime::IZKPlugin, ZK_PLUGIN_IID)
