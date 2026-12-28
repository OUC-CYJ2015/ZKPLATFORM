#include "QualityPolicy_p.h"
#include "QualityEffects_p.h"
#include "../performance/BenchmarkScene.h"
#include "../performance/Metrics.h"
#include <QJsonDocument>
#include <cstdio>
using namespace ZKRender;
using Level = RenderQualityPreset;
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"failed line %d: %s\n",__LINE__,#x); return 1; } } while(false)

int main(int argc,char** argv)
{
    CHECK(recommend(VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU,16384)==Level::Performance);
    CHECK(recommend(VK_PHYSICAL_DEVICE_TYPE_CPU,16384)==Level::Performance);
    CHECK(recommend(VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,2047)==Level::Performance);
    CHECK(recommend(VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,2048)==Level::Balanced);
    CHECK(recommend(VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,6144)==Level::Quality);
    CHECK(recommend(VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU,12288)==Level::Ultra);
    CHECK(supportedSamples(4,7,3)==2 && supportedSamples(4,7,5)==4 && supportedSamples(2,5,5)==1);
    CHECK(initialQuality("low",Level::Ultra)==Level::Performance);
    CHECK(initialQuality("unknown",Level::Balanced)==Level::Balanced);
    SceneModel model;
    SceneLayers layers;
    SceneObject ground, box;
    ground.id="ground"; ground.layer=SceneLayer::Terrain; ground.primitive=Primitive::TriangleMesh;
    ground.vertices={{-1,-1,0},{1,-1,0},{1,1,0},{-1,1,0}};
    ground.indices={0,1,2,0,2,3};
    box.id="box"; box.primitive=Primitive::Box; box.vertices={{0,0,.5f}};
    CHECK(model.insertBatch({ground,box}));
    CHECK(planarShadows(model,layers,1).indices.isEmpty());
    auto shadow = planarShadows(model,layers,512);
    CHECK(!shadow.indices.isEmpty());
    SceneModel check;
    CHECK(check.insertBatch({shadow}));
    for (auto p : shadow.vertices) CHECK(std::abs(p.x())<=1.001f && std::abs(p.y())<=1.001f);
    CHECK(layers.setVisible(box.layer,false) && planarShadows(model,layers,512).indices.isEmpty());
    CHECK(layers.setVisible(box.layer,true));
    ground.vertices[0].setZ(.5f);
    CHECK(model.update(ground) && planarShadows(model,layers,512).indices.isEmpty());

    auto eye = vsg::LookAt::create(vsg::dvec3(0,0,10),vsg::dvec3(0,0,0),vsg::dvec3(0,1,0));
    auto cam = vsg::Camera::create(vsg::Perspective::create(45.,1.,.01,1000.),eye,
        vsg::ViewportState::create(VkExtent2D{512,512}));
    SceneObject tank;
    tank.id="tank"; tank.primitive=Primitive::Cylinder; tank.vertices={{0,0,0}};
    tank.radius=.05f;
    ChunkScene chunks;
    chunks.instancing=true;
    CHECK(model.replaceAll({tank},{}) && chunks.sync(model,layers));
    auto view=chunks.display(cam,true,true);
    for (auto level : {Level::Performance,Level::Ultra,Level::Balanced,Level::Quality}) {
        view->setLodPixels(policy(level).lodPixels);
        view->update();
        CHECK(view->stats.reduced==uint64_t(level==Level::Performance || level==Level::Balanced));
    }
    if (argc==1) return 0;
    CHECK(argc==2 && QByteArray(argv[1])=="--million");
    Benchmark::Metrics m;
    m.start();
    CHECK(model.replaceAll(Benchmark::generate(1000000,true),{}) && chunks.sync(model,layers));
    m.finish("registerAndBuild");
    CHECK(model.objects().size()==1000000);
    view=chunks.display(cam,true,true);
    for (auto level : {Level::Performance,Level::Balanced,Level::Quality,Level::Ultra}) {
        view->setLodPixels(policy(level).lodPixels);
        QVector<double> timings;
        for (int i=0;i<120;++i) {
            eye->eye.z=1.+i*.08;
            m.start();
            view->update();
            timings.append(m.elapsed());
            CHECK(view->stats.draws && view->stats.vertices<=view->stats.fullVertices);
        }
        m.samples(QStringLiteral("cameraList%1").arg(int(level)),timings);
    }
    auto ray = vsg::LineSegmentIntersector::create(vsg::dvec3(0,0,1),vsg::dvec3(0,0,-1));
    CHECK(chunks.pick(*ray)=="0");
    m.memory();
    puts(QJsonDocument(m.data).toJson(QJsonDocument::Compact).constData());
    return 0;
}
