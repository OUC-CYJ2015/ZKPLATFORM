#pragma once
#include "IProjectService.h"

namespace ZKPluginRuntime
{
class IRenderService
{
public:
    virtual QString activeViewId() const noexcept = 0;
    virtual bool fitScene() noexcept = 0;
    virtual bool fitSelection() noexcept = 0;
    virtual bool refresh() noexcept = 0;
    virtual bool setLayerVisible(Layer layer, bool visible) noexcept = 0;
protected:
    virtual ~IRenderService() = default;
};
}

Q_DECLARE_INTERFACE(ZKPluginRuntime::IRenderService, "com.zkun.platform.IRenderService/1.0")
namespace ZKPluginRuntime
{
inline IRenderService* renderService(const IZKPluginContext& context) noexcept
{
    return qobject_cast<IRenderService*>(context.service(Services::render(), 1, 0));
}
}
