#pragma once

#include <vsg/app/WindowTraits.h>
#include <vsg/vk/Device.h>

namespace ZKRender
{
// GUI-thread only. A service retains the first successfully initialized logical
// device, never the first window, its swapchain or its viewer.
class RenderDeviceContext
{
public:
    vsg::ref_ptr<vsg::WindowTraits> makeTraits() const
    {
        auto traits = vsg::WindowTraits::create();
        traits->device = m_device;
        return traits;
    }

    bool accept(const vsg::ref_ptr<vsg::Device>& device)
    {
        if (!device || (m_device && device != m_device)) return false;
        m_device = device;
        return true;
    }

private:
    vsg::ref_ptr<vsg::Device> m_device;
};
}
