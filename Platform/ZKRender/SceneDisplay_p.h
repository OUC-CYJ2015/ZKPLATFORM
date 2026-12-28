#pragma once

#include <vsg/app/Camera.h>
#include <vsg/app/RecordTraversal.h>
#include <vsg/maths/box.h>
#include <vsg/nodes/Group.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace ZKRender
{
// One snapshot per viewport. Compile, bounds and resource visitors retain
// the full graph. Only recording selects a subset, after camera events.
class SceneDisplay final : public vsg::Inherit<vsg::Group,SceneDisplay>
{
public:
    struct Block {
        vsg::dbox box;
        vsg::ref_ptr<vsg::Group> full, coarse;
        double radius = 0.;
        uint64_t draws = 0, vertices = 0, savings = 0;
        bool selected = false;
        mutable bool distant = false;
    };
    struct Stats {
        uint64_t blocks = 0, culled = 0, reduced = 0;
        uint64_t draws = 0, vertices = 0, fullVertices = 0;
    };

    SceneDisplay(vsg::ref_ptr<vsg::Camera> camera, bool cull, bool lod)
        : culling(cull), detail(lod), view(camera) {}

    const bool culling, detail;
    void setLodPixels(double pixels)
    {
        if (pixels==lodPixels) return;
        lodPixels = pixels;
        cached = false;
        for (auto& block : blocks) block.distant = false;
    }
    std::vector<Block> blocks;
    vsg::ref_ptr<vsg::Group> highlight;
    mutable Stats stats;
    mutable Children visible;

    // Extract the Vulkan half-spaces -w <= x,y <= w and 0 <= z <= w.
    // Test the farthest AABB support point, including crossing primitives.
    static bool outside(const vsg::dbox& box, const vsg::dmat4& clip)
    {
        for (int plane=0;plane<6;++plane) {
            const int axis = plane/2;
            double distance = 0., magnitude = 1.;
            for (int i=0;i<4;++i) {
                const double w = plane==4 ? 0. : clip[i][3];
                const double component = clip[i][axis];
                const double a = w + (plane%2 ? -component : component);
                const double x = i==3 ? 1. : (a<0. ? box.min[i] : box.max[i]);
                distance += a*x;
                magnitude += (std::abs(w)+std::abs(component))*std::abs(x);
            }
            if (distance < -32.*std::numeric_limits<float>::epsilon()*magnitude) return true;
        }
        return false;
    }

    void update() const
    {
        const auto projection = view->projectionMatrix->transform();
        const auto modelView = view->viewMatrix->transform();
        const double height = std::abs(view->getViewport().height);
        if (cached && height==lastHeight && projection==lastProjection && modelView==lastView) return;
        lastProjection = projection;
        lastView = modelView;
        lastHeight = height;
        const auto clip = projection*modelView;
        visible.clear();
        stats = {};
        if (highlight) visible.push_back(highlight);
        for (const auto& block : blocks) {
            ++stats.blocks;
            stats.fullVertices += block.vertices;
            if (culling && outside(block.box,clip)) {
                ++stats.culled;
                continue;
            }
            if (detail && block.coarse && !block.selected) {
                const double limit = lodPixels + (block.distant ? 2. : 0.);
                const double pixels = height*std::abs(projection[1][1])*block.radius;
                if (projection[3][3]==1.) {
                    // Parallel projection has constant world units per pixel.
                    block.distant = height>0. && pixels<limit;
                } else {
                    // A perspective eye-plane crossing keeps full geometry.
                    const auto center = (block.box.max+block.box.min)*0.5;
                    const auto eye = modelView*center;
                    const double extent = vsg::length(block.box.max-center);
                    const double depth = -eye.z-extent;
                    const double lateral = std::hypot(eye.x,eye.y)+extent;
                    block.distant = height>0. && depth>0. &&
                        pixels*std::hypot(depth,lateral)<limit*depth*depth;
                }
            }
            visible.push_back(block.distant ? block.coarse : block.full);
            stats.draws += block.draws;
            stats.vertices += block.vertices;
            if (block.distant) {
                ++stats.reduced;
                stats.vertices -= block.savings;
            }
        }
        cached = true;
    }

    using vsg::Group::accept;
    void accept(vsg::RecordTraversal& visitor) const override
    {
        update();
        for (const auto& node : visible) node->accept(visitor);
    }

private:
    vsg::ref_ptr<vsg::Camera> view;
    mutable vsg::dmat4 lastProjection, lastView;
    double lodPixels = 6.;
    mutable double lastHeight = 0.;
    mutable bool cached = false;
};
}
