#pragma once

namespace ZKRender
{
// Stable slots in one viewport. Each slot accepts a complete VSG subtree.
enum class SceneLayer
{
    Atmosphere,
    Clouds,
    Terrain,
    Buildings,
    Equipment,
    Analysis,
    Helpers,
    Shadows,
    Count
};
}
