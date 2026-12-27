#pragma once

#include <vsg/maths/box.h>
#include <vsg/utils/LineSegmentIntersector.h>
#include <algorithm>
#include <vector>

namespace ZKRender
{
// Partition on the longest axis. VSG exposes the active segment through
// intersects(dsphere), so traversal uses balls enclosing the full boxes.
template<class Payload>
class PickBvh
{
    struct Item { vsg::dbox box; Payload value; };
    struct Node {
        vsg::dsphere bound;
        size_t begin, end, right;
    };
    std::vector<Item> items;
    std::vector<Node> nodes;

    static vsg::dsphere enclosing(const vsg::dbox& b)
    {
        const auto center = (b.min + b.max)*0.5;
        // Pad tangent hits and segment endpoints (VSG uses open sphere tests).
        return {center, vsg::length(b.max-center)*1.000001 + 1.e-7};
    }

    size_t split(size_t first, size_t last)
    {
        vsg::dbox box;
        for (size_t i=first; i<last; ++i) box.add(items[i].box);
        const size_t index = nodes.size();
        nodes.push_back({enclosing(box),first,last,0});
        if (last-first>8) {
            const auto span = box.max-box.min;
            int axis = span.x>span.y ? 0 : 1;
            if (span.z>span[axis]) axis=2;
            const size_t mid = first+(last-first)/2;
            std::nth_element(items.begin()+first,items.begin()+mid,items.begin()+last,
                [axis](const Item& a,const Item& b) {
                    return a.box.min[axis]+a.box.max[axis] < b.box.min[axis]+b.box.max[axis];
                });
            split(first,mid);
            const auto right = split(mid,last);
            nodes[index].right = right;
        }
        return index;
    }

    template<class Visitor>
    void visit(size_t index, vsg::LineSegmentIntersector& ray, Visitor& visitor) const
    {
        const auto& node = nodes[index];
        if (!ray.intersects(node.bound)) return;
        if (node.right) {
            visit(index+1,ray,visitor);
            visit(node.right,ray,visitor);
        } else {
            for (size_t i=node.begin; i<node.end; ++i)
                if (ray.intersects(enclosing(items[i].box))) visitor(items[i].value);
        }
    }

public:
    void add(const vsg::dbox& bounds, Payload value)
    {
        if (bounds.valid()) items.push_back({bounds,value});
    }
    void build()
    {
        nodes.reserve(items.size()/2+1);
        if (!items.empty()) split(0,items.size());
    }
    template<class Visitor>
    void query(vsg::LineSegmentIntersector& ray, Visitor visitor) const
    {
        if (!nodes.empty()) visit(0,ray,visitor);
    }
};
}
