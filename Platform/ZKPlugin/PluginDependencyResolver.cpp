#include "PluginDependencyResolver.h"
#include <QSet>
#include <QVersionNumber>

namespace ZKPluginRuntime
{
DependencyPlan PluginDependencyResolver::resolve(const PluginCatalog& catalog,
                                                const QStringList& roots)
{
    DependencyPlan plan;
    QSet<QString> done;
    QStringList stack;
    std::function<QString(const QString&)> visit = [&](const QString& id) -> QString {
        if (done.contains(id))
            return {};
        if (plan.errors.contains(id))
            return plan.errors.value(id);
        const auto start = stack.indexOf(id);
        if (start >= 0)
            return QStringLiteral("Dependency cycle: ") +
                stack.mid(start).join(QStringLiteral(" -> ")) + QStringLiteral(" -> ") + id;
        const auto item = catalog.byId.constFind(id);
        if (item == catalog.byId.cend())
            return plan.errors[id] = QStringLiteral("Missing dependency: ") + id;

        stack.append(id);
        QString error;
        for (const auto& dep : item->manifest.dependencies) {
            const auto provider = catalog.byId.constFind(dep.pluginId);
            if (provider != catalog.byId.cend()) {
                const auto version = provider->manifest.descriptor.version;
                const auto have = QVersionNumber::fromString(version);
                const auto need = QVersionNumber::fromString(dep.minVersion);
                if (have.majorVersion() != need.majorVersion() || have < need) {
                    error = QStringLiteral("%1 requires %2 >= %3 (same major), found %4")
                        .arg(id, dep.pluginId, dep.minVersion, version);
                    break;
                }
            }
            error = visit(dep.pluginId);
            if (!error.isEmpty()) {
                error = id + QStringLiteral(": ") + error;
                break;
            }
        }
        stack.removeLast();
        if (!error.isEmpty())
            return plan.errors[id] = error;
        done.insert(id);
        plan.order.append(id);
        return {};
    };
    const QStringList targets = roots.isEmpty() ? catalog.byId.keys() : roots;
    for (const auto& id : targets)
        visit(id);
    return plan;
}
}
