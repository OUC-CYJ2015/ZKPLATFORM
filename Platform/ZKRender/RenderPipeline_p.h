#pragma once

#include "SceneLayers_p.h"
#include <vsg/app/Camera.h>
#include <vsg/app/RenderGraph.h>
#include <vsg/app/Trackball.h>
#include <vsgQt/Viewer.h>

namespace ZKRender
{
// One camera, scene and on-demand render graph per viewport.
// The Qt window container owns the native window.
class RenderPipeline
{
public:
    ~RenderPipeline();
    vsg::ref_ptr<vsgQt::Viewer> viewer() const { return m_viewer; }
    void initialize(vsg::ref_ptr<vsg::Window> window);
    bool ready() const;
    bool replace(SceneLayer layer, vsg::Node* node);
    bool setVisible(SceneLayer layer, bool visible);
    const SceneLayers& layers() const { return m_layers; }
    void resetCamera();
    bool setBackground(VkClearColorValue color);

private:
    SceneLayers m_layers;
    vsg::ref_ptr<vsgQt::Viewer> m_viewer = vsgQt::Viewer::create();
    vsg::ref_ptr<vsg::Camera> m_camera;
    vsg::ref_ptr<vsg::Trackball> m_trackball;
    vsg::ref_ptr<vsg::RenderGraph> m_renderGraph;
};
}
