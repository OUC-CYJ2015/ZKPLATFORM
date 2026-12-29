#include "IRenderService.h"
#include "ISelectionService.h"
#include "ICommandService.h"
#include "IProjectService.h"
#include "ServiceRegistry.h"
#include "ILogService.h"
#include <QMap>
#include <QPointer>
#include <QRegularExpression>
#include <QThread>

namespace ZKPluginRuntime
{
struct ServiceRegistry::Impl
{
    struct Entry { int minor; QPointer<QObject> provider; };
    QMap<QPair<QString, int>, Entry> services;
};

ServiceRegistry::ServiceRegistry(QObject* parent)
    : QObject(parent), d(std::make_unique<Impl>()) {}
ServiceRegistry::~ServiceRegistry() = default;

bool ServiceRegistry::registerService(const QString& id, int major, int minor,
                                      QObject* provider, QString* error)
{
    if (error)
        error->clear();
    const auto reject = [&](const QString& reason) {
        if (error)
            *error = id + QStringLiteral(": ") + reason;
        return false;
    };
    if (QThread::currentThread() != thread() || !provider || provider->thread() != thread())
        return reject(QStringLiteral("Expected a live provider on the registry thread"));
    static const QRegularExpression valid(
        QStringLiteral(R"(\A[a-z][a-z0-9-]*(?:\.[a-z][a-z0-9-]*)+\z)"));
    if (!valid.match(id).hasMatch() || major < 1 || minor < 0)
        return reject(QStringLiteral("Invalid service ID or version"));
    if (id == Services::log() && major == 1 && !qobject_cast<ILogService*>(provider))
        return reject(QStringLiteral("Expected ILogService/1.0"));
    if (id == Services::project() && major == 1 && !qobject_cast<IProjectService*>(provider))
        return reject(QStringLiteral("Expected IProjectService/1.0"));
    if (id == Services::command() && major == 1 && !qobject_cast<ICommandService*>(provider))
        return reject(QStringLiteral("Expected ICommandService/1.0"));
    if (id == Services::selection() && major == 1 && !qobject_cast<ISelectionService*>(provider))
        return reject(QStringLiteral("Expected ISelectionService/1.0"));
    if (id == Services::render() && major == 1 && !qobject_cast<IRenderService*>(provider))
        return reject(QStringLiteral("Expected IRenderService/1.0"));
    const auto key = qMakePair(id, major);
    const auto it = d->services.constFind(key);
    if (it != d->services.cend() && it->provider)
        return reject(QStringLiteral("Service major version already registered"));
    d->services.insert(key, Impl::Entry{minor, provider});
    return true;
}

bool ServiceRegistry::unregisterService(const QString& id, int major, QObject* provider)
{
    if (QThread::currentThread() != thread() || !provider)
        return false;
    const auto it = d->services.find({id, major});
    if (it == d->services.end() || it->provider != provider)
        return false;
    d->services.erase(it);
    return true;
}

QObject* ServiceRegistry::resolve(const QString& id, int major, int minMinor) const noexcept
{
    if (QThread::currentThread() != thread() || minMinor < 0)
        return nullptr;
    const auto it = d->services.constFind({id, major});
    if (it == d->services.cend() || it->minor < minMinor || !it->provider ||
        it->provider->thread() != thread())
        return nullptr;
    return it->provider.data();
}
}
