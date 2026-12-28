#pragma once
#include "SceneBatch_p.h"
#include "SceneShaders_p.h"
#include <vsg/all.h>
#include <QPolygonF>

namespace ZKRender
{
// Background only. Blend over the viewport clear color, never touch depth.
inline vsg::ref_ptr<vsg::StateGroup> skyGradient()
{
    auto group = vsg::StateGroup::create();
    auto raster = vsg::RasterizationState::create();
    raster->cullMode = VK_CULL_MODE_NONE;
    auto depth = vsg::DepthStencilState::create();
    depth->depthTestEnable = depth->depthWriteEnable = VK_FALSE;
    auto blend = vsg::ColorBlendState::create();
    blend->configureAttachments(true);
    vsg::ShaderStages stages{
        vsg::ShaderStage::create(VK_SHADER_STAGE_VERTEX_BIT,"main",Shaders::sky),
        vsg::ShaderStage::create(VK_SHADER_STAGE_FRAGMENT_BIT,"main",Shaders::frag)};
    vsg::GraphicsPipelineStates states{vsg::VertexInputState::create(), vsg::InputAssemblyState::create(),
        raster,vsg::MultisampleState::create(),depth,blend};
    auto layout = vsg::PipelineLayout::create(vsg::DescriptorSetLayouts{},
        vsg::PushConstantRanges{{VK_SHADER_STAGE_VERTEX_BIT,0,128}});
    group->add(vsg::BindGraphicsPipeline::create(vsg::GraphicsPipeline::create(layout.get(),stages,states)));
    group->addChild(vsg::Draw::create(3,1,0,0));
    return group;
}

// Project the convex caster onto a horizontal receiver using the same
// directional light as SceneBatch. Never include these triangles in picking.
inline QPolygonF footprint(const SceneObject& o, float z)
{
    QVector<QPointF> points;
    const int n = o.primitive==Primitive::Box ? 4 : 16;
    for (int side : {-1,1}) for (int i=0;i<n;++i) {
        const double a = 6.283185307179586*i/n;
        const float x = n==4 ? (i&1 ? .5f : -.5f)*o.size.x() : float(o.radius*std::cos(a));
        const float y = n==4 ? (i&2 ? .5f : -.5f)*o.size.y() : float(o.radius*std::sin(a));
        const auto p = o.vertices.first()+o.rotation.rotatedVector(QVector3D(x,y,side*.5f*o.size.z()));
        if (p.z()<z-.001f) return {};
        points.append(QPointF(p.x()-.45*(p.z()-z),p.y()+.6*(p.z()-z)));
    }
    std::sort(points.begin(),points.end(),[](QPointF a,QPointF b){
        return a.x()==b.x() ? a.y()<b.y() : a.x()<b.x();
    });
    QPolygonF hull;
    for (int pass=0;pass<2;++pass) {
        auto start = hull.size();
        for (auto p : std::as_const(points)) {
            while (hull.size()>=start+2) {
                auto a = hull.at(hull.size()-2);
                auto u = hull.last()-a, v = p-a;
                if (u.x()*v.y()>u.y()*v.x()) break;
                hull.removeLast();
            }
            hull.append(p);
        }
        hull.removeLast();
        std::reverse(points.begin(),points.end());
    }
    return hull;
}

inline SceneObject planarShadows(const SceneModel& model,const SceneLayers& layers,int limit)
{
    SceneObject out;
    out.id = "render.shadow";
    out.layer = SceneLayer::Terrain;
    out.primitive = Primitive::TriangleMesh;
    if (!limit || model.objects().size()>limit || !layers.visible(SceneLayer::Terrain)) return out;
    const SceneObject* ground = nullptr;
    for (const auto& o : model.objects()) {
        if (o.layer!=SceneLayer::Terrain || !model.visible(o.id) || o.primitive!=Primitive::TriangleMesh) continue;
        if (ground || o.indices.size()>6 || o.vertices.size()>6) return out;
        ground = &o;
    }
    if (!ground) return out;
    const auto z = ground->vertices.first().z();
    for (auto p : ground->vertices) if (p.z()!=z) return out;
    out.color = ground->color.darker(185);
    for (const auto& o : model.objects()) {
        if ((o.primitive!=Primitive::Box && o.primitive!=Primitive::Cylinder) ||
            !model.visible(o.id) || !layers.visible(o.layer)) continue;
        const auto hull = footprint(o,z);
        if (hull.size()<3) continue;
        for (int i=0;i<ground->indices.size();i+=3) {
            QPolygonF receiver;
            for (int j=0;j<3;++j) receiver.append(ground->vertices[ground->indices[i+j]].toPointF());
            auto polygon = hull.intersected(receiver);
            for (int j=2;j<polygon.size();++j) {
                QVector3D a(polygon[0]), b(polygon[j-1]), c(polygon[j]);
                if (std::abs(QVector3D::crossProduct(b-a,c-a).z())<1.e-8f) continue;
                for (auto p : {a,b,c}) {
                    p.setZ(z+.001f);
                    out.indices.append(quint32(out.vertices.size()));
                    out.vertices.append(p);
                }
            }
        }
    }
    return out;
}
}
