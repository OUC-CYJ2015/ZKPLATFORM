#include "PluginManager.h"
#include "PluginLoader.h"
#include "IPluginCommands.h"
#include <QFileInfo>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QScopedValueRollback>

namespace ZKPluginRuntime
{
struct PluginManager::Impl
{
    QString root, build;
    IZKPluginContext& context;
    ICommandHost* commands = nullptr;
    IPluginScopeHost* scopes = nullptr;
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

    QJsonArray events;
    qint64 sequence = 0;
    QMap<QString, QString> reasons;

    void record(const QString& id, const QString& stage, PluginError code = PluginError::Ok,
                const QString& detail = {})
    {
        if (events.size() >= 512)
            events.removeFirst();
        events.append(QJsonObject{
            {QStringLiteral("seq"), ++sequence},
            {QStringLiteral("utc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)},
            {QStringLiteral("pluginId"), id}, {QStringLiteral("stage"), stage},
            {QStringLiteral("code"), int(code)}, {QStringLiteral("detail"), detail}});
    }

    bool fail(const QString& id, const QString& stage, PluginError code,
              QString* error, const QString& message)
    {
        record(id, stage, code, message);
        if (error)
            *error = message;
        return false;
    }

    PluginCatalog effectiveCatalog() const
    {
        auto result = disk;
        for (const auto& key : order)
            result.byId.insert(key, loaders.value(key)->source());
        return result;
    }

    bool ensure(const QString& id, bool activate, QString* error)
    {
        if (error)
            error->clear();
        if (busy || closing)
            return fail(id, QStringLiteral("request"), PluginError::Busy, error, QStringLiteral("Manager busy or closing"));
        QScopedValueRollback<bool> guard(busy, true);
        const auto plan = PluginDependencyResolver::resolve(effectiveCatalog(), {id});
        if (plan.errors.contains(id))
            return fail(id, QStringLiteral("resolve"), PluginError::DependencyFailed, error, plan.errors.value(id));

        for (const auto& key : plan.order) {
            QString reason;
            if (!entries.contains(key)) {
                const auto loader = loaders.value(key);
                if (!loader || pending.contains(key))
                    return fail(key, QStringLiteral("load"), PluginError::RestartRequired, error, key + QStringLiteral(": restart or refresh required"));
                auto* entry = loader->load(build, &reason);
                if (!entry)
                    return fail(key, QStringLiteral("load"), PluginError::LoadFailed, error, key + QStringLiteral(": ") + reason);
                if (!entry->initialize(scopes ? scopes->contextFor(key) : context, &reason))
                    return fail(key, QStringLiteral("initialize"), PluginError::CallbackRejected, error, key + QStringLiteral(": initialize failed: ") + reason);
                if (!registry.registerPlugin(loader->source().manifest.descriptor)) {
                    entry->shutdown();
                    return fail(key, QStringLiteral("register"), registry.lastErrorCode(), error, registry.lastErrorMessage());
                }
                entries.insert(key, entry);
                order.append(key);
                registry.setPluginState(key, PluginState::Loaded);
                record(key, QStringLiteral("initialize"));
            }
            if (activate && registry.pluginState(key) != PluginState::Active) {
                auto* provider = qobject_cast<IPluginCommands*>(loaders.value(key)->entryObject());
                if (provider && (!commands || !commands->stage(key, *provider, &reason)))
                    return fail(key, QStringLiteral("commands"), PluginError::CallbackRejected, error,
                                commands ? reason : QStringLiteral("Command host unavailable"));
                if (!entries.value(key)->activate(&reason)) {
                    if (provider) commands->remove(key);
                    return fail(key, QStringLiteral("activate"), PluginError::CallbackRejected, error, key + QStringLiteral(": activate failed: ") + reason);
                }
                registry.setPluginState(key, PluginState::Active);
                if (scopes) scopes->setActive(key, true);
                if (provider) commands->enable(key);
                record(key, QStringLiteral("activate"));
            }
        }
        return true;
    }

    bool pauseOne(const QString& id, QString* error)
    {
        if (registry.pluginState(id) != PluginState::Active)
            return fail(id, QStringLiteral("pause"), PluginError::InvalidStateTransition, error, id + QStringLiteral(": not active"));
        for (const auto& key : order) {
            if (registry.pluginState(key) != PluginState::Active)
                continue;
            for (const auto& dep : loaders.value(key)->source().manifest.dependencies)
                if (dep.pluginId == id)
                    return fail(id, QStringLiteral("pause"), PluginError::InUse, error, id + QStringLiteral(" required by ") + key);
        }
        QString reason;
        if (commands && !commands->suspend(id))
            return fail(id, QStringLiteral("pause"), PluginError::InUse, error, id + QStringLiteral(": command busy"));
        if (scopes) scopes->setActive(id, false);
        if (!entries.value(id)->deactivate(&reason)) {
            if (scopes) scopes->setActive(id, true);
            if (commands) commands->enable(id);
            return fail(id, QStringLiteral("pause"), PluginError::CallbackRejected, error, id + QStringLiteral(": deactivate failed: ") + reason);
        }
        if (commands) commands->remove(id);
        registry.setPluginState(id, PluginState::Paused);
        record(id, QStringLiteral("pause"));
        return true;
    }
};

PluginManager::PluginManager(const QString& root, const QString& buildId, IZKPluginContext& context)
    : d(std::make_unique<Impl>(root, buildId, context)) {}

PluginManager::PluginManager(const QString& root, const QString& buildId, IZKPluginContext& context,
                             ICommandHost& commands)
    : PluginManager(root, buildId, context) { d->commands = &commands; }

PluginManager::PluginManager(const QString& root, const QString& buildId, IZKPluginContext& context,
                             ICommandHost& commands, IPluginScopeHost& scopes)
    : PluginManager(root, buildId, context, commands) { d->scopes = &scopes; }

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
    d->reasons.clear();
    for (const auto& issue : d->disk.issues)
        d->record({}, QStringLiteral("scan"), issue.code, issue.path + QStringLiteral(": ") + issue.message);
    for (auto it = d->loaders.begin(); it != d->loaders.end();) {
        if (!it.value()->resident()) {
            it = d->loaders.erase(it);
            continue;
        }
        const auto& old = it.value()->source();
        const auto candidate = d->disk.byId.constFind(it.key());
        QString reason;
        auto action = RestartAction::Update;
        if (candidate == d->disk.byId.cend() && !QFileInfo::exists(old.filePath)) {
            reason = QStringLiteral("file-missing");
            action = RestartAction::Remove;
        } else if (candidate == d->disk.byId.cend())
            reason = QStringLiteral("candidate-rejected");
        else if (candidate->filePath != old.filePath)
            reason = QStringLiteral("path-changed");
        else if (!it.value()->unchanged())
            reason = QStringLiteral("content-changed");
        if (!reason.isEmpty()) {
            d->pending.insert(it.key(), action);
            d->reasons.insert(it.key(), reason);
            d->record(it.key(), QStringLiteral("refresh"), PluginError::RestartRequired, reason);
        }
        ++it;
    }
    for (auto it = d->disk.byId.cbegin(); it != d->disk.byId.cend(); ++it)
        if (!d->loaders.contains(it.key()))
            d->loaders.insert(it.key(), std::make_shared<PluginLoader>(it.value()));
    d->record({}, QStringLiteral("refresh"));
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
        return d->fail(id, QStringLiteral("pause"), PluginError::Busy, error, QStringLiteral("Manager busy or closing"));
    QScopedValueRollback<bool> guard(d->busy, true);
    return d->pauseOne(id, error);
}

bool PluginManager::shutdown(QString* error)
{
    if (error)
        error->clear();
    if (d->busy)
        return d->fail({}, QStringLiteral("shutdown"), PluginError::Busy, error, QStringLiteral("Manager busy"));
    QScopedValueRollback<bool> guard(d->busy, true);
    d->closing = true;
    while (!d->order.isEmpty()) {
        const QString id = d->order.last();
        if (d->registry.pluginState(id) == PluginState::Active && !d->pauseOne(id, error))
            return false;
        auto* entry = d->entries.value(id);
        QString reason;
        if (!entry->canUnload(&reason))
            return d->fail(id, QStringLiteral("shutdown"), PluginError::CallbackRejected, error, id + QStringLiteral(": shutdown blocked: ") + reason);
        entry->shutdown();
        d->registry.setPluginState(id, PluginState::Unloaded);
        d->record(id, QStringLiteral("shutdown"));
        d->entries.remove(id);
        d->order.removeLast();
    }
    return true;
}

QJsonObject PluginManager::diagnostics() const
{
    QJsonArray plugins, issues;
    auto available = d->effectiveCatalog();
    QMap<QString,QStringList> requiredBy;
    for (const auto& key : d->order) {
        if (d->registry.pluginState(key) != PluginState::Active) continue;
        for (const auto& dep : d->loaders.value(key)->source().manifest.dependencies)
            requiredBy[dep.pluginId].append(key);
    }
    for (auto it = d->pending.cbegin(); it != d->pending.cend(); ++it)
        if (!d->entries.contains(it.key()) || (it.value() == RestartAction::Remove &&
            d->registry.pluginState(it.key()) != PluginState::Active))
            available.byId.remove(it.key());
    const auto plan = PluginDependencyResolver::resolve(available);
    for (auto it = d->loaders.cbegin(); it != d->loaders.cend(); ++it) {
        const auto info = status(it.key());
        const auto& source = it.value()->source();
        const auto disk = d->disk.byId.constFind(it.key());
        QJsonArray dependencies;
        for (const auto& dep : source.manifest.dependencies)
            dependencies.append(dep.pluginId + QStringLiteral(" >= ") + dep.minVersion);
        QJsonObject item{
            {QStringLiteral("dependencies"), dependencies},
            {QStringLiteral("dependencyError"), plan.errors.value(it.key())},
            {QStringLiteral("requiredBy"), QJsonArray::fromStringList(requiredBy.value(it.key()))},
            {QStringLiteral("canActivate"), !d->closing && info.state != PluginState::Active &&
                available.byId.contains(it.key()) && !plan.errors.contains(it.key())},
            {QStringLiteral("canPause"), !d->closing && info.state == PluginState::Active &&
                !requiredBy.contains(it.key())},
            {QStringLiteral("pluginId"), it.key()},
            {QStringLiteral("state"), int(info.state)},
            {QStringLiteral("discovered"), info.discovered},
            {QStringLiteral("resident"), info.resident},
            {QStringLiteral("residentVersion"), info.residentVersion},
            {QStringLiteral("displayName"), source.manifest.descriptor.displayName},
            {QStringLiteral("provider"), source.manifest.descriptor.provider},
            {QStringLiteral("sourcePath"), source.filePath},
            {QStringLiteral("restart"), int(info.restart)},
            {QStringLiteral("reason"), d->reasons.value(it.key())}};
        if (disk != d->disk.byId.cend()) {
            item.insert(QStringLiteral("diskVersion"), disk->manifest.descriptor.version);
            item.insert(QStringLiteral("diskPath"), disk->filePath);
        }
        plugins.append(item);
    }
    for (const auto& issue : d->disk.issues)
        issues.append(QJsonObject{{QStringLiteral("path"), issue.path},
                                  {QStringLiteral("code"), int(issue.code)},
                                  {QStringLiteral("detail"), issue.message}});
    return {{QStringLiteral("schemaVersion"), 1}, {QStringLiteral("buildId"), d->build},
            {QStringLiteral("closing"), d->closing}, {QStringLiteral("plugins"), plugins},
            {QStringLiteral("issues"), issues}, {QStringLiteral("events"), d->events},
            {QStringLiteral("eventCount"), d->sequence},
            {QStringLiteral("loadedIds"), QJsonArray::fromStringList(d->order)}};
}

bool PluginManager::exportDiagnostics(const QString& path, QString* error) const
{
    if (error)
        error->clear();
    QSaveFile file(path);
    const auto data = QJsonDocument(diagnostics()).toJson();
    if (file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit())
        return true;
    if (error)
        *error = file.errorString();
    return false;
}
}
