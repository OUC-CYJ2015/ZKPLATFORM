#pragma once
#include "PluginHostServices.h"
#include "FrameCommands.h"
#include <LogService.h>
#include <PluginContext.h>
#include <PluginManager.h>
#include <QDebug>
#include <QSettings>

namespace ZKHost
{
class FramePlugins : private SDK::IPluginScopeHost
{
    SDK::ServiceRegistry registry;
    SDK::LogService log;
    SDK::PluginContext context{registry};
    FrameCommands commandHost;
    QPointer<ZKApp::DocumentManager> documents;
    QHash<QString,int> activeSchemas;
    bool stopped = false;
    std::unique_ptr<QSettings> preferences;
    QStringList startupIssues;
public:
    PluginHostServices services;
private:
    QMap<QString, std::shared_ptr<PluginDataScope>> scopes;
    SDK::IZKPluginContext& contextFor(const QString& id) override
    {
        auto& scope = scopes[id];
        // A retry after a rejected initialization needs a fresh schema declaration.
        scope = std::make_shared<PluginDataScope>(id, context, services);
        return *scope;
    }
    void setActive(const QString& id, bool active) override
    {
        const auto scope = scopes.value(id);
        scope->setActive(active);
        if (active) activeSchemas.insert(id, scope->currentSchema());
        else activeSchemas.remove(id);
        if (documents) documents->setActivePluginSchemas(activeSchemas);
    }
public:
    ZKApp::DocumentManager* documentManager() const { return documents.data(); }
    int activeSchema(const QString& id) const { return activeSchemas.value(id); }
    SDK::PluginManager manager;
    static QString sample() { return QStringLiteral("com.zkun.sample"); }

    FramePlugins(const QString& root, ZKApp::DocumentManager& docs,
                 ZKApp::CommandService& commands, ZKRender::SceneModel& scene, FrameRibbon* ui = nullptr)
        : commandHost(commands, ui), documents(&docs), services(docs, commands, scene), manager(root, QStringLiteral(ZK_HOST_ID), context, commandHost, *this)
    { docs.setActivePluginSchemas(activeSchemas); }

    enum Startup { Manifest, Enabled, Disabled };
    bool configurable() const { return preferences && !stopped; }
    QStringList startupWarnings() const { return startupIssues; }
    Startup startup(const QString& id) const
    {
        if (!preferences) return Manifest;
        const auto value = preferences->value("startup/" + id).toString();
        if (value == "enabled") return Enabled;
        if (value == "disabled") return Disabled;
        return Manifest;
    }
    bool setStartup(const QString& id, Startup policy)
    {
        if (!configurable() || !manager.status(id).discovered) return false;
        const auto key = "startup/" + id;
        if (policy == Manifest) preferences->remove(key);
        else preferences->setValue(key,policy == Enabled ? QStringLiteral("enabled") : QStringLiteral("disabled"));
        preferences->sync();
        return preferences->status() == QSettings::NoError;
    }

    bool start(bool demo, const QString& settingsFile = {})
    {
        QString error;
        if (!registry.registerService(SDK::Services::log(), 1, 0, &log, &error)
            || !services.publish(registry, &error)) {
            qWarning() << error;
            return false;
        }
        const auto catalog = manager.refresh();
        for (const auto& issue : catalog.issues) qWarning() << issue.path << issue.message;
        if (demo) return catalog.byId.contains(sample());
        if (!settingsFile.isEmpty()) {
            preferences = std::make_unique<QSettings>(settingsFile,QSettings::IniFormat);
            preferences->setFallbacksEnabled(false);
            preferences->sync();
            if (preferences->status() != QSettings::NoError) {
                startupIssues << QObject::tr("启动配置读取失败，请检查 %1").arg(settingsFile);
                preferences.reset();
                return true;
            }
        }
        for (auto it = catalog.byId.cbegin(); it != catalog.byId.cend(); ++it) {
            const auto policy = startup(it.key());
            if (policy == Disabled || (policy == Manifest && !it->manifest.autoLoad)) continue;
            const auto plan = SDK::PluginDependencyResolver::resolve(catalog,{it.key()});
            QString blocked;
            for (const auto& dep : plan.order)
                if (startup(dep) == Disabled) { blocked = dep; break; }
            if (!blocked.isEmpty())
                startupIssues << QObject::tr("%1 未启动，依赖 %2 已设置为停用。").arg(it.key(),blocked);
            else if (!manager.activate(it.key(), &error))
                startupIssues << error;
        }
        for (const auto& issue : startupIssues) qWarning() << issue;
        return true;
    }

    bool stop()
    {
        if (stopped) return true;
        QString error;
        if (!manager.shutdown(&error)) {
            qWarning() << error;
            return false;
        }
        services.withdraw(registry);
        registry.unregisterService(SDK::Services::log(), 1, &log);
        stopped = true;
        return true;
    }
    ~FramePlugins() { stop(); }
};
}
