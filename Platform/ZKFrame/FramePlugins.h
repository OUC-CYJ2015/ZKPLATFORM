#pragma once
#include "PluginHostServices.h"
#include "FrameCommands.h"
#include <LogService.h>
#include <PluginContext.h>
#include <PluginManager.h>
#include <QDebug>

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

    bool start(bool demo)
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
        for (auto it = catalog.byId.cbegin(); it != catalog.byId.cend(); ++it) {
            if (it->manifest.autoLoad && !manager.activate(it.key(), &error))
                qWarning() << it.key() << error;
        }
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
