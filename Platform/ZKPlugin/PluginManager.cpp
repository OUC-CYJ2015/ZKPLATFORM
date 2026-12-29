#include "PluginManager.h"
#include "PluginLoader.h"
#include <QFileInfo>
#include <QScopedValueRollback>

namespace ZKPluginRuntime
{
namespace
{
bool fail(QString* error, const QString& message)
{
    if (error)
        *error = message;
    return false;
}
}

struct PluginManager::Impl
{
    QString root, build;
    IZKPluginContext& context;
    ZKPluginRegistry registry;
    PluginCatalog disk;
    QMap<QString, std::shared_ptr<PluginLoader>> loaders;
    QMap<QString, IZKPlugin*> entries;
    QMap<QString, RestartAction> pending;
    QStringList order;
    bool busy = false;
    bool closing = false;

    Impl(const QString& path, const QString& buildId, IZKPluginContext& host)
        : root(path), build(buildId), context(host) {}

    bool ensure(const QString& id, bool activate, QString* error)
    {
        if (error)
            error->clear();
        if (busy || closing)
            return fail(error, QStringLiteral("Manager busy or closing"));
        QScopedValueRollback<bool> guard(busy, true);
        auto effective = disk;
        for (const auto& key : order)
            effective.byId.insert(key, loaders.value(key)->source());
        const auto plan = PluginDependencyResolver::resolve(effective, {id});
        if (plan.errors.contains(id))
            return fail(error, plan.errors.value(id));

        for (const auto& key : plan.order) {
            QString reason;
            if (!entries.contains(key)) {
                const auto loader = loaders.value(key);
                if (!loader || pending.contains(key))
                    return fail(error, key + QStringLiteral(": restart or refresh required"));
                auto* entry = loader->load(build, &reason);
                if (!entry)
                    return fail(error, key + QStringLiteral(": ") + reason);
                if (!entry->initialize(context, &reason))
                    return fail(error, key + QStringLiteral(": initialize failed: ") + reason);
                if (!registry.registerPlugin(loader->source().manifest.descriptor)) {
                    entry->shutdown();
                    return fail(error, registry.lastErrorMessage());
                }
                entries.insert(key, entry);
                order.append(key);
                registry.setPluginState(key, PluginState::Loaded);
            }
            if (activate && registry.pluginState(key) != PluginState::Active) {
                if (!entries.value(key)->activate(&reason))
                    return fail(error, key + QStringLiteral(": activate failed: ") + reason);
                registry.setPluginState(key, PluginState::Active);
            }
        }
        return true;
    }

    bool pauseOne(const QString& id, QString* error)
    {
        if (registry.pluginState(id) != PluginState::Active)
            return fail(error, id + QStringLiteral(": not active"));
        for (const auto& key : order) {
            if (registry.pluginState(key) != PluginState::Active)
                continue;
            for (const auto& dep : loaders.value(key)->source().manifest.dependencies)
                if (dep.pluginId == id)
                    return fail(error, id + QStringLiteral(" required by ") + key);
        }
        QString reason;
        if (!entries.value(id)->deactivate(&reason))
            return fail(error, id + QStringLiteral(": deactivate failed: ") + reason);
        return registry.setPluginState(id, PluginState::Paused);
    }
};

PluginManager::PluginManager(const QString& root, const QString& buildId, IZKPluginContext& context)
    : d(std::make_unique<Impl>(root, buildId, context)) {}

PluginManager::~PluginManager()
{
    QString error;
    if (!shutdown(&error))
        qWarning("Plugin shutdown incomplete: %s", qPrintable(error));
}

PluginCatalog PluginManager::refresh()
{
    if (d->busy || d->closing)
        return d->disk;
    QScopedValueRollback<bool> guard(d->busy, true);
    d->disk = PluginDiscovery::scan(d->root, d->build);
    d->pending.clear();
    for (auto it = d->loaders.begin(); it != d->loaders.end();) {
        if (!it.value()->resident()) {
            it = d->loaders.erase(it);
            continue;
        }
        const auto& old = it.value()->source();
        const auto candidate = d->disk.byId.constFind(it.key());
        if (candidate == d->disk.byId.cend() && !QFileInfo::exists(old.filePath))
            d->pending.insert(it.key(), RestartAction::Remove);
        else if (candidate == d->disk.byId.cend() || candidate->filePath != old.filePath ||
                 !it.value()->unchanged())
            d->pending.insert(it.key(), RestartAction::Update);
        ++it;
    }
    for (auto it = d->disk.byId.cbegin(); it != d->disk.byId.cend(); ++it)
        if (!d->loaders.contains(it.key()))
            d->loaders.insert(it.key(), std::make_shared<PluginLoader>(it.value()));
    return d->disk;
}

PluginStatus PluginManager::status(const QString& id) const
{
    PluginStatus result;
    result.discovered = d->disk.byId.contains(id);
    result.state = d->registry.pluginState(id);
    result.restart = d->pending.value(id, RestartAction::None);
    const auto loader = d->loaders.value(id);
    if (loader && loader->resident()) {
        result.resident = true;
        result.residentVersion = loader->source().manifest.descriptor.version;
    }
    return result;
}

QStringList PluginManager::loadedIds() const { return d->order; }
bool PluginManager::load(const QString& id, QString* error) { return d->ensure(id, false, error); }
bool PluginManager::activate(const QString& id, QString* error) { return d->ensure(id, true, error); }

bool PluginManager::pause(const QString& id, QString* error)
{
    if (error)
        error->clear();
    if (d->busy || d->closing)
        return fail(error, QStringLiteral("Manager busy or closing"));
    QScopedValueRollback<bool> guard(d->busy, true);
    return d->pauseOne(id, error);
}

bool PluginManager::shutdown(QString* error)
{
    if (error)
        error->clear();
    if (d->busy)
        return fail(error, QStringLiteral("Manager busy"));
    QScopedValueRollback<bool> guard(d->busy, true);
    d->closing = true;
    while (!d->order.isEmpty()) {
        const QString id = d->order.last();
        if (d->registry.pluginState(id) == PluginState::Active && !d->pauseOne(id, error))
            return false;
        auto* entry = d->entries.value(id);
        QString reason;
        if (!entry->canUnload(&reason))
            return fail(error, id + QStringLiteral(": shutdown blocked: ") + reason);
        entry->shutdown();
        d->registry.setPluginState(id, PluginState::Unloaded);
        d->entries.remove(id);
        d->order.removeLast();
    }
    return true;
}
}
