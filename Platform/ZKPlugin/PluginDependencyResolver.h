#pragma once

#include "PluginDiscovery.h"
#include <QStringList>

namespace ZKPluginRuntime
{
struct DependencyPlan
{
    QStringList order;
    QMap<QString, QString> errors;
};

class ZKPLUGIN_EXPORT PluginDependencyResolver
{
public:
    // Empty roots resolve the entire catalog. Failed branches never enter order.
    static DependencyPlan resolve(const PluginCatalog& catalog, const QStringList& roots = {});
};
}
