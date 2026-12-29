#pragma once
#include <QObject>
#include <QVector>

namespace ZKPluginRuntime
{
struct CommandDescriptor
{
    QString key; // Local key. The manager supplies the package namespace.
    QString title;
};

// Optional interface implemented by the Qt plugin entry. Host calls on its GUI thread.
class IPluginCommands
{
public:
    virtual QVector<CommandDescriptor> commands() const = 0;
    virtual bool enabled(const QString& key) const = 0;
    virtual bool run(const QString& key, QString* error) = 0;
protected:
    virtual ~IPluginCommands() = default;
};

// Host-only bridge. Never published to plugins via the service registry.
class ICommandHost
{
public:
    virtual bool stage(const QString& owner, IPluginCommands& provider, QString* error) = 0;
    virtual void enable(const QString& owner) = 0;
    virtual bool suspend(const QString& owner) = 0;
    virtual void remove(const QString& owner) = 0;
protected:
    virtual ~ICommandHost() = default;
};
}
Q_DECLARE_INTERFACE(ZKPluginRuntime::IPluginCommands, "com.zkun.platform.IPluginCommands/1.0")
