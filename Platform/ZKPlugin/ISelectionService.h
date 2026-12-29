#pragma once
#include "IZKPlugin.h"
#include "PlatformServices.h"
#include <QStringList>

namespace ZKPluginRuntime
{
enum class SelectionMode { Replace, Add, Remove };
class ISelectionService
{
public:
    virtual QStringList selectedIds() const noexcept = 0;
    virtual bool select(const QStringList& ids, SelectionMode mode) noexcept = 0;
    virtual bool clear() noexcept = 0;
protected:
    virtual ~ISelectionService() = default;
};
}

Q_DECLARE_INTERFACE(ZKPluginRuntime::ISelectionService, "com.zkun.platform.ISelectionService/1.0")
namespace ZKPluginRuntime
{
inline ISelectionService* selectionService(const IZKPluginContext& context) noexcept
{
    return qobject_cast<ISelectionService*>(context.service(Services::selection(), 1, 0));
}
}
