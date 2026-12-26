#pragma once

#include "SceneLayer.h"
#include <vsg/nodes/Group.h>
#include <vsg/nodes/Switch.h>
#include <cstddef>

namespace ZKRender
{
// Internal graph topology only. The viewport synchronizes GPU work and redraws.
class SceneLayers
{
public:
    SceneLayers()
    {
        for (std::size_t i = 0; i < index(SceneLayer::Count); ++i) {
            m_root->addChild(true, vsg::Group::create());
        }
    }

    SceneLayers(const SceneLayers&) = delete;
    SceneLayers& operator=(const SceneLayers&) = delete;

    vsg::ref_ptr<vsg::Switch> root() const { return m_root; }
    static bool valid(SceneLayer layer) { return index(layer) < index(SceneLayer::Count); }

    vsg::Node* content(SceneLayer layer) const
    {
        if (!valid(layer)) return nullptr;
        const auto& nodes = slot(layer).children;
        return nodes.empty() ? nullptr : nodes.front().get();
    }

    bool replace(SceneLayer layer, vsg::ref_ptr<vsg::Node> node)
    {
        if (!valid(layer) || node.get() == m_root.get()) return false;
        auto& nodes = slot(layer).children;
        if (!node) nodes.clear();
        else if (nodes.empty()) nodes.push_back(node);
        else nodes.front() = node;
        return true;
    }

    bool visible(SceneLayer layer) const
    {
        return valid(layer) && m_root->children[index(layer)].mask != vsg::MASK_OFF;
    }

    bool setVisible(SceneLayer layer, bool enabled)
    {
        if (!valid(layer)) return false;
        m_root->children[index(layer)].mask = vsg::boolToMask(enabled);
        return true;
    }

private:
    static std::size_t index(SceneLayer layer) { return static_cast<std::size_t>(layer); }
    vsg::Group& slot(SceneLayer layer) const
    {
        return static_cast<vsg::Group&>(*m_root->children[index(layer)].node);
    }
    vsg::ref_ptr<vsg::Switch> m_root = vsg::Switch::create();
};
}
