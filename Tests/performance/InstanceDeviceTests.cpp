#include "SceneBatch_p.h"
#include "BenchmarkScene.h"
#include <vsg/all.h>
#include <vsg/vk/SubmitCommands.h>
#include <array>
#include <cstdio>

using namespace ZKRender;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

// Read back two instances from one draw. No swapchain, GUI or screen capture required.
int main(int argc, char** argv) try
{
    auto instance = vsg::Instance::create(vsg::Names{},vsg::Names{});
    auto [gpu,family] = instance->getPhysicalDeviceAndQueueFamily(VK_QUEUE_GRAPHICS_BIT);
    CHECK(gpu && family>=0);
    auto device = vsg::Device::create(gpu.get(),vsg::QueueSettings{{family,{1.f}}},vsg::Names{},vsg::Names{});
    const auto id = device->deviceID;
    auto pool = vsg::CommandPool::create(device.get(),family);
    auto queue = device->getQueue(family);
    auto compiler = vsg::CompileTraversal::create(device);
    auto& context = compiler->contexts.front();
    constexpr uint32_t side = 64;
    constexpr VkFormat rgba = VK_FORMAT_R8G8B8A8_UNORM;
    constexpr VkFormat depth = VK_FORMAT_D32_SFLOAT;
    auto pass = vsg::createRenderPass(device.get(),rgba,depth);
    auto attachments = pass->attachments;
    attachments[0].finalLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    context->renderPass = vsg::RenderPass::create(device.get(),attachments,pass->subpasses,pass->dependencies);
    context->defaultPipelineStates.emplace_back(vsg::ViewportState::create(VkExtent2D{side,side}));
    auto target = [&](VkFormat format,VkImageUsageFlags usage,VkImageAspectFlags aspect) {
        auto image = vsg::Image::create();
        image->extent = {side,side,1};
        image->format = format;
        image->mipLevels = 1;
        image->arrayLayers = 1;
        image->usage = usage;
        return vsg::createImageView(device.get(),image,aspect);
    };
    auto color = target(rgba,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT,VK_IMAGE_ASPECT_COLOR_BIT);
    auto z = target(depth,VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,VK_IMAGE_ASPECT_DEPTH_BIT);
    auto fb = vsg::Framebuffer::create(context->renderPass,vsg::ImageViews{color,z},side,side,1);
    constexpr uint32_t bytes = side*side*4;
    auto readback = vsg::createBufferAndMemory(device.get(),bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        VK_SHARING_MODE_EXCLUSIVE,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

    SceneModel model;
    SceneLayers layers;
    SceneObject a;
    a.id="left"; a.primitive=Primitive::Box; a.vertices={{.5f,0,.5f}};
    a.size={.6f,.2f,.4f}; a.color=Qt::red;
    auto b=a; b.id="right"; b.vertices[0].setX(1.5f); b.color=Qt::green;
    auto farBox=a; farBox.id="outside"; farBox.vertices[0].setX(100.f);
    CHECK(model.insertBatch({a,b,farBox}));
    ChunkScene chunks;
    chunks.instancing = true;
    auto prepare = [&](vsg::ref_ptr<vsg::Group> uploads) { compiler->compile(uploads); return true; };
    for (int step=0;step<3;++step) {
        if (step==1) { a.color=Qt::blue; a.rotation=QQuaternion::fromAxisAndAngle(0,0,1,90); CHECK(model.update(a)); }
        if (step==2) CHECK(model.select(b.id));
        CHECK(chunks.sync(model,layers,prepare));
        const auto gpuStats = chunks.bufferStats(id);
        CHECK(gpuStats.missing==0);
        CHECK(gpuStats.ranges==chunks.stats().payload()+(step==2 ? 56 : 0));
        CHECK(gpuStats.reserved>=gpuStats.ranges && gpuStats.buffers>=gpuStats.reserved);
        CHECK(gpuStats.allocations>=gpuStats.buffers);
        std::printf("ranges=%llu reserved=%llu buffers=%llu pools=%llu\n",gpuStats.ranges,gpuStats.reserved,gpuStats.buffers,gpuStats.allocations);
        const auto block = chunks.blocks.value(model.grid().locations.value(a.id)).batch;
        CHECK(block && block->graph);
        auto* state = block->graph->children.front()->cast<vsg::StateGroup>();
        CHECK(state);
        auto* commands = state->children.front()->cast<vsg::Commands>();
        CHECK(commands && commands->children.size()==2);
        auto* draw = commands->children.back()->cast<vsg::VertexDraw>();
        CHECK(draw && draw->instanceCount==2);
        auto result = vsg::submitCommandsToQueue(pool.get(),queue.get(),[&](vsg::CommandBuffer& cb) {
            VkClearValue clear[2]{};
            VkRenderPassBeginInfo begin{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
            begin.renderPass=context->renderPass->vk();
            begin.framebuffer=fb->vk();
            begin.renderArea.extent={side,side};
            begin.clearValueCount=2;
            begin.pClearValues=clear;
            vkCmdBeginRenderPass(cb,&begin,VK_SUBPASS_CONTENTS_INLINE);
            vsg::ViewportState::create(VkExtent2D{side,side})->record(cb);
            auto render = [&](vsg::Group& group) {
                auto* node = group.children.front()->cast<vsg::StateGroup>();
                auto* bind = node->stateCommands.front()->cast<vsg::BindGraphicsPipeline>();
                vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,bind->pipeline->vk(context->viewID));
                const std::array<vsg::mat4,2> matrices{vsg::mat4(1.f),vsg::translate(-1.f,0.f,0.f)};
                vkCmdPushConstants(cb,bind->pipeline->layout->vk(id),VK_SHADER_STAGE_VERTEX_BIT,0,128,matrices.data());
                node->children.front()->cast<vsg::Commands>()->record(cb);
            };
            if (chunks.highlight) render(*chunks.highlight);
            render(*block->graph);
            vkCmdEndRenderPass(cb);
            VkMemoryBarrier barrier{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            barrier.srcAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
            barrier.dstAccessMask=VK_ACCESS_TRANSFER_READ_BIT;
            vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 0,1,&barrier,0,nullptr,0,nullptr);
            VkBufferImageCopy copy{};
            copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};
            copy.imageExtent={side,side,1};
            vkCmdCopyImageToBuffer(cb,color->image->vk(id),VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                   readback->vk(id),1,&copy);
            barrier.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask=VK_ACCESS_HOST_READ_BIT;
            vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,
                                 0,1,&barrier,0,nullptr,0,nullptr);
        });
        CHECK(result==VK_SUCCESS);
        auto* memory = readback->getDeviceMemory(id);
        void* data = nullptr;
        CHECK(memory->map(readback->getMemoryOffset(id),bytes,0,&data)==VK_SUCCESS);
        auto pixel = [&](int x) {
            auto* p = static_cast<const unsigned char*>(data)+4*(32*side+x);
            return QColor(p[0],p[1],p[2]);
        };
        auto left=pixel(16), right=pixel(48), gap=pixel(32), edge=pixel(22);
        memory->unmap();
        std::printf("step=%d left=%s right=%s gap=%s\n",step,qPrintable(left.name()),qPrintable(right.name()),qPrintable(gap.name()));
        CHECK(step==0 ? edge.red()>150 : edge==QColor(Qt::black));
        CHECK(gap==QColor(Qt::black));
        CHECK(step==0 ? (left.red()>150 && !left.blue()) : (left.blue()>150 && !left.red()));
        CHECK(step<2 ? (right.green()>150 && !right.red()) : (right.red()>150 && right.green()>120 && right.blue()<20));
    }
    if (argc==2 && QByteArray(argv[1])=="--buffers") {
        CHECK(model.replaceAll(Benchmark::generate(100000,false),{}));
        quint64 baseline = 0;
        for (bool enabled : {false,true}) {
            ChunkScene scene;
            scene.instancing = enabled;
            CHECK(scene.sync(model,layers,prepare));
            const auto gpuStats = scene.bufferStats(id);
            CHECK(!gpuStats.missing && gpuStats.ranges==scene.stats().payload());
            CHECK(gpuStats.reserved>=gpuStats.ranges && gpuStats.buffers>=gpuStats.reserved);
            CHECK(gpuStats.allocations>=gpuStats.buffers);
            std::printf("array=100000 instancing=%d ranges=%llu reserved=%llu buffers=%llu pools=%llu\n",
                        int(enabled),gpuStats.ranges,gpuStats.reserved,gpuStats.buffers,gpuStats.allocations);
            if (!enabled) baseline = gpuStats.reserved;
            else CHECK(gpuStats.reserved*5<=baseline*2);
        }
    }
    return 0;
}
catch (const vsg::Exception& e) {
    std::fprintf(stderr,"%s\n",e.message.c_str());
    return 1;
}
