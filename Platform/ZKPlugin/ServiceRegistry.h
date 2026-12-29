#pragma once
#include "zkplugin_global.h"
#include <QObject>
#include <memory>

namespace ZKPluginRuntime
{
// Host thread only. Borrowed providers must outlive all active consumers.
class ZKPLUGIN_EXPORT ServiceRegistry final : public QObject
{
public:
    explicit ServiceRegistry(QObject* parent = nullptr);
    ~ServiceRegistry() override;
    bool registerService(const QString& id, int major, int minor, QObject* provider,
                         QString* error = nullptr);
    bool unregisterService(const QString& id, int major, QObject* provider);
    QObject* resolve(const QString& id, int major, int minMinor) const noexcept;

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
}
