#pragma once
#include "IRenderViewService.h"
#include <vulkan/vulkan.h>

namespace ZKRender
{
struct QualityPolicy {
    double lodPixels;
    int shadowLimit;
    int samples;
    bool atmosphere;
};

inline QualityPolicy policy(RenderQualityPreset preset)
{
    switch (preset) {
    case RenderQualityPreset::Performance: return {14.,0,1,false};
    case RenderQualityPreset::Balanced: return {9.,0,1,true};
    case RenderQualityPreset::Quality: return {6.,512,2,true};
    case RenderQualityPreset::Ultra: return {3.,2048,4,true};
    default: return {0.,0,1,false};
    }
}

inline RenderQualityPreset recommend(VkPhysicalDeviceType type, quint64 localMiB)
{
    if (type!=VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU || localMiB<2048)
        return RenderQualityPreset::Performance;
    if (localMiB<6144) return RenderQualityPreset::Balanced;
    if (localMiB<12288) return RenderQualityPreset::Quality;
    return RenderQualityPreset::Ultra;
}

inline RenderQualityPreset initialQuality(QByteArray requested, RenderQualityPreset recommended)
{
    if (requested=="low") return RenderQualityPreset::Performance;
    if (requested=="medium") return RenderQualityPreset::Balanced;
    if (requested=="high") return RenderQualityPreset::Quality;
    if (requested=="ultra") return RenderQualityPreset::Ultra;
    return recommended;
}

inline int supportedSamples(int requested, VkSampleCountFlags color, VkSampleCountFlags depth)
{
    const auto both = color & depth;
    if (requested>=4 && (both & VK_SAMPLE_COUNT_4_BIT)) return 4;
    if (requested>=2 && (both & VK_SAMPLE_COUNT_2_BIT)) return 2;
    return 1;
}
}
