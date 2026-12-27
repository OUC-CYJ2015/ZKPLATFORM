#pragma once
#include "ProjectScene.h"
#include "../performance/BenchmarkScene.h"

inline ZKApp::ProjectScene mixedProject(int count)
{
    using namespace ZKApp;
    ProjectScene scene;
    for (const auto& src : Benchmark::generate(count,true)) {
        ProjectObject o;
        o.id = src.id;
        o.name = src.id;
        o.color = src.color.name();
        o.geometry = GeometryKind(int(src.primitive));
        o.layer = ProjectLayer(int(src.layer)-int(ZKRender::SceneLayer::Terrain));
        o.size = {src.size.x(),src.size.y(),src.size.z()};
        o.radius = src.radius;
        o.indices = src.indices;
        for (auto p : src.vertices) o.vertices.append(ProjectPoint{p.x(),p.y(),p.z()});
        scene.objects.insert(o.id,o);
    }
    return scene;
}
