#pragma once
#include "IZKPlugin.h"
#include "PluginDependencyResolver.h"
#include <memory>

namespace ZKPluginRuntime
{
class ICommandHost;
enum class RestartAction { None, Update, Remove };

struct PluginStatus
{
    bool discovered = false;
    bool resident = false;
    PluginState state = PluginState::Unloaded;
    RestartAction restart = RestartAction::None;
    QString residentVersion;
};

// One manager per host. Use on the main thread; context outlives the manager.
class ZKPLUGIN_EXPORT PluginManager
{
public:
    PluginManager(const QString& trustedRoot, const QString& buildId, IZKPluginContext& context);
    PluginManager(const QString& trustedRoot, const QString& buildId, IZKPluginContext& context, ICommandHost& commands);
    ~PluginManager();
    PluginCatalog refresh();
    QJsonObject diagnostics() const;
    bool exportDiagnostics(const QString& path, QString* error = nullptr) const;
    PluginStatus status(const QString& id) const;
    QStringList loadedIds() const;
    bool load(const QString& id, QString* error = nullptr);
    bool activate(const QString& id, QString* error = nullptr);
    bool pause(const QString& id, QString* error = nullptr);
    bool shutdown(QString* error = nullptr);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
}
