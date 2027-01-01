#include "RenderPipeline_p.h"
#include "CurveDetail_p.h"
#include "Navigation_p.h"
#include "QualityPolicy_p.h"
#include "QualityEffects_p.h"
#include "ViewportRay_p.h"
#include "RectangleSelection_p.h"
#include "RenderTrace_p.h"

#include <vsg/all.h>
#include <QDebug>
#include <QJsonArray>
#include <QElapsedTimer>

namespace ZKRender
{
namespace
{
vsg::ref_ptr<vsg::LookAt> homeView()
{
    return vsg::LookAt::create(vsg::dvec3(0.0, -10.0, 6.0),
                               vsg::dvec3(0.0, 0.0, 0.0),
                               vsg::dvec3(0.0, 0.0, 1.0));
}
}

void RenderPipeline::initialize(vsg::ref_ptr<vsg::Window> window)
{
    window->getOrCreateDevice();
    const auto extent = window->extent2D();
    const auto width = extent.width ? extent.width : 960u;
    const auto height = extent.height ? extent.height : 600u;
    auto look=homeView();
    auto projection=ViewProjection::create(look,double(width)/height);
    m_camera = vsg::Camera::create(
        projection, look, vsg::ViewportState::create(VkExtent2D{width, height}));

    m_layers.replace(SceneLayer::Atmosphere,skyGradient());
    m_root->addChild(m_layers.root());
    m_renderGraph = vsg::createRenderGraphForView(
        window, m_camera, m_root);
    // Use VSG's reverse-Z default depth clear value.
    m_renderGraph->setClearValues(VkClearColorValue{{0.1f, 0.1f, 0.1f, 1.0f}});

    auto commandGraph = vsg::CommandGraph::create(window);
    commandGraph->addChild(m_renderGraph);
    m_viewer->addRecordAndSubmitTaskAndPresentation({commandGraph});

    m_trackball = CameraController::create(m_camera,m_viewer->viewId(),
        qEnvironmentVariableIntValue("ZK_CAMERA_TRACE")!=0);
    m_trackball->addWindow(window);
    m_viewer->addEventHandler(m_trackball);

    m_viewer->continuousUpdate = false;
    m_viewer->compile();
}

bool RenderPipeline::ready() const
{
    return m_renderGraph && m_viewer->compileManager;
}

bool RenderPipeline::replace(SceneLayer layer, vsg::Node* node)
{
    if (!ready() || !m_layers.valid(layer)) return false;
    if (m_layers.content(layer) == node) return true;

    auto& viewer = *m_viewer;
    try {
        // Compile off-graph, including when the destination layer is hidden.
        // Keep the previous subtree intact on failure.
        vsg::ref_ptr<vsg::Node> next(node);
        if (next) {
            auto result = viewer.compileManager->compile(next);
            if (!result) {
                qWarning() << "ZKRender: scene compilation failed:" << result.message.c_str();
                return false;
            }
            vsg::updateViewer(viewer, result);
        }
        // Replacement is an infrequent edit, not a per-frame animation path.
        if (m_layers.content(layer)) {
            traceStage(viewer.viewId(), "layer.waitIdle.begin");
            viewer.deviceWaitIdle();
            traceStage(viewer.viewId(), "layer.waitIdle.end");
        }
        if (!m_layers.replace(layer, next)) return false;
        viewer.request();
        return true;
    } catch (const vsg::Exception& error) {
        qWarning() << "ZKRender:" << error.message.c_str();
        return false;
    }
}

bool RenderPipeline::syncScene(const SceneModel& model,bool detailOnly)
{
    if (!ready()) return false;
    try {
        ChunkScene::CurveLevels detail;
        const auto& grid=model.grid();
        if (!grid.curves.isEmpty()) {
            const auto m=m_camera->projectionMatrix->transform()*m_camera->viewMatrix->transform();
            const auto viewport=m_camera->getViewport();
            for (const auto& id:grid.curves) {
                const auto& o=*model.objects().constFind(id);
                const auto v=o.attributes.value("_zkCurve").toList();
                if (v.size()!=6 || !o.visible || !model.layerVisible(o.layer) || !m_layers.visible(o.layer)) continue;
                const auto key=grid.locations.value(id);
                const auto n=curveResolution(m,viewport.width,viewport.height,
                    {v[0].toDouble(),v[1].toDouble(),v[2].toDouble()},v[3].toDouble(),
                    m_batch.levels.value(key).value(id));
                detail[key].insert(id,n);
            }
        }
        if (detailOnly && detail==m_batch.levels) return true;
        QElapsedTimer sync;
        sync.start();
        compileMs = fenceWaitMs = 0;
        const bool attached = bool(m_batch.root);
        auto prepare = [this,attached](vsg::ref_ptr<vsg::Group> uploads) {
            if (!uploads->children.empty()) {
                QElapsedTimer compile;
                compile.start();
                auto result = m_viewer->compileManager->compile(uploads);
                if (!result) {
                    qWarning() << "ZKRender: chunk compilation failed:" << result.message.c_str();
                    return false;
                }
                vsg::updateViewer(*m_viewer, result);
                compileMs = compile.nsecsElapsed()/1.e6;
            }
            // Only this viewport submitted the replaced buffers. Keep the old
            // graph alive until its outstanding submissions have completed.
            if (attached) {
                QElapsedTimer wait;
                wait.start();
                for (const auto& task : m_viewer->recordAndSubmitTasks) {
                    for (size_t i=0; ; ++i) {
                        auto fence = task->fence(i);
                        if (!fence) break;
                        if (fence->hasDependencies() && fence->wait(3000000000ULL)!=VK_SUCCESS) {
                            qWarning() << "ZKRender: viewport fence wait failed";
                            return false;
                        }
                    }
                }
                fenceWaitMs=wait.nsecsElapsed()/1.e6;
            }
            return true;
        };
        if (!m_batch.sync(model,m_layers,prepare,detail)) return false;
        compileMs += m_batch.transferMs;

        if (attached) m_root->children.pop_back();
        m_display = m_batch.display(m_camera,qgetenv("ZK_RENDER_CULL")!="0",qgetenv("ZK_RENDER_LOD")!="0");
        m_display->setLodPixels(m_lodPixels);
        if (m_batch.root) m_root->addChild(m_display);
        updateShadows(&model);
        syncMs = sync.nsecsElapsed()/1.e6;
        m_viewer->request();
        return true;
    } catch (const vsg::Exception& error) {
        qWarning() << "ZKRender:" << error.message.c_str();
        return false;
    }
}

void RenderPipeline::setQuality(const QualityPolicy& settings, const SceneModel* scene)
{
    m_lodPixels = settings.lodPixels;
    if (m_display) m_display->setLodPixels(m_lodPixels);
    setVisible(SceneLayer::Atmosphere,settings.atmosphere);
    if (m_shadowLimit!=settings.shadowLimit) {
        m_shadowLimit = settings.shadowLimit;
        updateShadows(scene);
    }
    m_viewer->request();
}

void RenderPipeline::updateShadows(const SceneModel* scene)
{
    const auto mesh = scene ? planarShadows(*scene,m_layers,m_shadowLimit) : SceneObject{};
    // Selection-only changes must not upload the same shadow mesh again.
    if (mesh.indices==m_lastShadow.indices && mesh.vertices==m_lastShadow.vertices &&
        (mesh.indices.isEmpty() || mesh.color==m_lastShadow.color)) return;
    vsg::ref_ptr<vsg::Node> next;
    if (!mesh.indices.isEmpty()) {
        SceneModel overlay;
        if (overlay.insertBatch({mesh})) next = buildBatch(overlay,m_layers).graph;
    }
    if (replace(SceneLayer::Shadows,next.get())) {
        m_shadowTriangles = next ? int(mesh.indices.size()/3) : 0;
        m_lastShadow = next ? mesh : SceneObject{};
    } else if (replace(SceneLayer::Shadows,nullptr)) {
        m_shadowTriangles = 0;
        m_lastShadow = {};
    }
}

QString RenderPipeline::pick(QPointF pos, QSize logical) const
{
    if (!ready() || !m_batch.root) return {};
    auto ray = viewportRay(*m_camera, pos, logical);
    return ray ? m_batch.pick(*ray) : QString{};
}

QStringList RenderPipeline::selectionHits(const SceneModel& scene,const SelectionFilter& filter,
                                          QRectF area,QSize logical,bool crossing,bool point,qsizetype* count) const
{
    if (!ready() || logical.isEmpty()) return {};
    if (point && filter.objectType.isEmpty() && filter.layers.isEmpty() && filter.types.isEmpty()) {
        const auto id=pick(area.topLeft(),logical);
        return id.isEmpty() ? QStringList{} : QStringList{id};
    }
    const auto projection=m_camera->projectionMatrix->transform();
    const auto matrix=projection*m_camera->viewMatrix->transform();
    return m_batch.selectVolume(scene,m_layers,filter,matrix,area,logical,crossing,point,
                                projection(2,2)>0.,count);
}

std::optional<vsg::dvec3> RenderPipeline::surface(QPointF pos,QSize logical) const
{
    if (!ready() || !m_batch.root) return {};
    vsg::dvec3 a,b;
    auto ray=viewportRay(*m_camera,pos,logical,&a,&b);
    double ratio=2.;
    if (!ray || m_batch.pick(*ray,nullptr,&ratio).isEmpty() || !(ratio>=0. && ratio<=1.)) return {};
    return a+(b-a)*ratio;
}

vsg::dvec3 RenderPipeline::anchor(QPointF pos,QSize logical,bool synced) const
{
    if (synced) {
        if (auto point=surface(pos,logical)) return *point;
    }
    return m_trackball->targetPlane(2.*pos.x()/logical.width()-1.,2.*pos.y()/logical.height()-1.);
}

void RenderPipeline::beginOrbit(QPointF pos,QSize logical,bool synced,bool useSelection)
{
    if (!ready()) return;
    std::optional<vsg::dvec3> pivot;
    if (synced && useSelection && m_batch.selectedBounds.valid())
        pivot=(m_batch.selectedBounds.min+m_batch.selectedBounds.max)*.5;
    else if (synced && !useSelection) pivot=surface(pos,logical);
    m_trackball->setPivot(pivot);
}

bool RenderPipeline::zoomAt(QPointF pos,QSize logical,double ratio,bool synced)
{
    if (!ready() || logical.isEmpty() || !QRectF(QPointF(),logical).contains(pos)) return false;
    if (!m_trackball->zoomAt(anchor(pos,logical,synced),ratio)) return false;
    m_viewer->request();
    return true;
}

bool RenderPipeline::zoomWindow(QRectF rect,QSize logical,bool synced)
{
    rect=rect.normalized().intersected(QRectF(QPointF(),logical));
    if (!ready() || logical.isEmpty() || rect.width()<5 || rect.height()<5) return false;
    const double fraction=qMax(rect.width()/logical.width(),rect.height()/logical.height());
    if (!m_trackball->frameRegion(anchor(rect.center(),logical,synced),fraction)) return false;
    m_viewer->request();
    return true;
}

bool RenderPipeline::setParallel(bool enabled)
{
    if (!ready() || !m_trackball->setParallel(enabled)) return false;
    m_viewer->request();
    return true;
}

bool RenderPipeline::fitSelection()
{
    if (!ready() || !m_trackball->fit(m_batch.selectedBounds)) return false;
    m_viewer->request();
    return true;
}

bool RenderPipeline::setVisible(SceneLayer layer, bool visible)
{
    if (!ready() || !m_layers.setVisible(layer, visible)) return false;
    m_viewer->request();
    return true;
}

bool RenderPipeline::copyView(const RenderPipeline& source)
{
    if (!ready() || !source.ready() || !m_trackball->copyView(*source.m_trackball)) return false;
    m_viewer->request();
    return true;
}

QQuaternion RenderPipeline::orientation() const
{
    if (!ready()) return {};
    const auto& look = *m_camera->viewMatrix.cast<vsg::LookAt>();
    auto vec = [](vsg::dvec3 v){ return QVector3D(float(v.x),float(v.y),float(v.z)); };
    return Nav::basis(vec(vsg::normalize(look.eye-look.center)),vec(look.up));
}

bool RenderPipeline::orient(QQuaternion rotation)
{
    if (!ready() || rotation.isNull()) return false;
    auto vec = [](QVector3D v){ return vsg::dvec3(v.x(),v.y(),v.z()); };
    rotation.normalize();
    if (!m_trackball->orient(vec(rotation.rotatedVector({0,0,1})),
                             vec(rotation.rotatedVector({0,1,0})))) return false;
    m_viewer->request();
    return true;
}

void RenderPipeline::resetCamera()
{
    if (!ready()) return;
    m_trackball->reset();
    m_viewer->request();
}

bool RenderPipeline::fitScene()
{
    if (!ready() || !m_trackball->fit(m_batch.visibleBounds())) return false;
    m_viewer->request();
    return true;
}

QJsonObject RenderPipeline::cameraDiagnostics() const
{
    if (!ready()) return {};
    const auto& look = *m_camera->viewMatrix.cast<vsg::LookAt>();
    const auto& p = *m_camera->projectionMatrix.cast<vsg::Perspective>();
    auto xyz = [](const vsg::dvec3& v) { return QJsonArray{v.x,v.y,v.z}; };
    return {{"eye",xyz(look.eye)},{"center",xyz(look.center)},{"up",xyz(look.up)},
            {"distance",m_trackball->distance()},{"orthographic",parallel()},{"near",parallel() ? -p.farDistance : p.nearDistance},{"far",p.farDistance},
            {"recoveries",int(m_trackball->recoveries())}};
}

QJsonObject RenderPipeline::viewState() const
{
    auto state=cameraDiagnostics();
    if (state.isEmpty()) return {};
    state.remove("recoveries");
    state.remove("distance");
    state["near"]=m_camera->projectionMatrix.cast<vsg::Perspective>()->nearDistance;
    state["reference"]=m_trackball->zoomReference();
    return state;
}

bool RenderPipeline::restoreView(const QJsonObject& state)
{
    if (!ready() || !state.value("orthographic").isBool()) return false;
    auto vector=[&](const char* key,vsg::dvec3& v) {
        const auto a=state.value(key).toArray();
        if (a.size()!=3) return false;
        for (int i=0;i<3;++i) {
            if (!a.at(i).isDouble()) return false;
            v[i]=a.at(i).toDouble();
        }
        return true;
    };
    vsg::dvec3 eye,center,up;
    if (!vector("eye",eye) || !vector("center",center) || !vector("up",up) ||
        !m_trackball->restoreView(eye,center,up,state.value("reference").toDouble(),
            state.value("near").toDouble(),state.value("far").toDouble(),
            state.value("orthographic").toBool())) return false;
    m_viewer->request();
    return true;
}

void RenderPipeline::dragView(QPointF delta,int height,bool orbit)
{
    if (!ready() || height<=0 || delta.isNull()) return;
    m_trackball->dragView(delta.x()/height,delta.y()/height,orbit);
    m_viewer->request();
}

bool RenderPipeline::setBackground(VkClearColorValue color)
{
    if (!ready()) return false;
    m_renderGraph->setClearValues(color);
    m_viewer->request();
    return true;
}
}
