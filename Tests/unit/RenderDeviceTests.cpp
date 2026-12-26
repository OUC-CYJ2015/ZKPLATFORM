#include "RenderDeviceContext_p.h"
#include <vsg/core/Exception.h>
#include <vsg/state/Buffer.h>
#include <vsg/vk/Instance.h>
#include <cstdio>

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "Failed: %s\n", #expr); return 1; } } while (false)

// No native surface required. Exercise real logical device and buffer lifetimes.
int main() try
{
    auto instance = vsg::Instance::create(vsg::Names{}, vsg::Names{});
    auto [gpu, family] = instance->getPhysicalDeviceAndQueueFamily(VK_QUEUE_GRAPHICS_BIT);
    CHECK(gpu && family >= 0);
    vsg::QueueSettings queues{{family, {1.0f}}};
    ZKRender::RenderDeviceContext context;
    CHECK(!context.accept({}));
    auto first = context.makeTraits();
    CHECK(!first->device);
    first->device = vsg::Device::create(gpu.get(), queues, vsg::Names{}, vsg::Names{});
    CHECK(context.accept(first->device));
    const auto handle = first->device->vk();
    first = {}; // The context must keep the device alive without any windows.

    auto traits = context.makeTraits();
    CHECK(traits->device && traits->device->vk() == handle);
    auto buffer = vsg::Buffer::create(4096, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, VK_SHARING_MODE_EXCLUSIVE);
    CHECK(buffer->compile(traits->device.get()));
    const auto id = traits->device->deviceID;
    auto memory = vsg::DeviceMemory::create(traits->device.get(), buffer->getMemoryRequirements(id),
                                            VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    CHECK(buffer->bind(memory.get(), 0) == VK_SUCCESS);
    const auto original = buffer->vk(id);
    CHECK(original != VK_NULL_HANDLE);
    for (int i = 0; i < 16; ++i) {
        auto next = context.makeTraits();
        CHECK(next != traits && next->device == traits->device);
        CHECK(context.accept(next->device));
        CHECK(!buffer->compile(next->device.get())); // Already compiled for this device.
        CHECK(buffer->vk(next->device->deviceID) == original);
        CHECK(buffer->getDeviceMemory(next->device->deviceID) == memory.get());
    }
    if (vsg::Device::maxNumDevices() > 1) {
        auto another = vsg::Device::create(gpu.get(), queues, vsg::Names{}, vsg::Names{});
        CHECK(!context.accept(another));
        CHECK(context.makeTraits()->device == traits->device);
    }
    return 0;
}
catch (const vsg::Exception& error)
{
    std::fprintf(stderr, "Vulkan error %d: %s\n", error.result, error.message.c_str());
    return 1;
}
