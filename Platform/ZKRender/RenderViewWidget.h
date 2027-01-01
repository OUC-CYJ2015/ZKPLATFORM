#pragma once

#include "zkrender_global.h"
#include "SceneLayer.h"
#include "ViewCubeOptions.h"
#include <QString>
#include <QJsonObject>
#include <QWidget>
#include <memory>

class QColor;
enum class RenderQualityPreset;
namespace ZKRender { class SceneModel; class RenderDeviceContext; class RenderViewService; }
namespace vsg { class Node; class Camera; }

class ZKRENDER_EXPORT RenderViewWidget : public QWidget
{
    Q_OBJECT
public:
    explicit RenderViewWidget(QWidget* parent = nullptr);
    ~RenderViewWidget() override;

    // GUI thread only. Supply a ref-counted VSG subtree, or nullptr to clear.
    bool isReady() const;
    int rebuiltBlocks() const;
    quint64 sceneRevision() const;
    QString objectAt(const QPoint& position) const;
    QString objectAt(const QPointF& position) const;
    static quint64 uniqueGeometryBytes(const QVector<RenderViewWidget*>& views);
    QJsonObject sceneDiagnostics() const;
    QString deviceName() const;
    RenderQualityPreset quality() const;
    RenderQualityPreset recommendation() const;
    int sampleCount() const;
    bool setQuality(RenderQualityPreset preset);
    unsigned diagnosticId() const;
    quint64 completedFrames() const;
    bool sharesDeviceWith(const RenderViewWidget& other) const;
    bool setLayerContent(ZKRender::SceneLayer layer, vsg::Node* node);
    bool hasLayerContent(ZKRender::SceneLayer layer) const;
    bool setLayerVisible(ZKRender::SceneLayer layer, bool visible);
    bool isLayerVisible(ZKRender::SceneLayer layer) const;
    bool copyCameraFrom(const RenderViewWidget& source);
    bool standardView(int x,int y,int z);
    void resetCamera();
    bool fitScene();
    bool refreshScene();
    bool fitSelection();
    bool isOrthographic() const;
    bool setOrthographic(bool enabled);
    void cancelPendingSelection();
    void configureSelectionFilter();
    void beginWindowZoom();
    QJsonObject viewState() const;
    bool restoreView(const QJsonObject& state);
    bool stepView(int delta);
    void setMouseNavigation(int style,bool reverse,double sensitivity);
    QJsonObject cameraDiagnostics() const;
    // GUI thread only. The host owns the filter, the viewport owns the input window.
    void installInputEventFilter(QObject* filter);

    void configureViewCube(const ZKRender::ViewCubeOptions& options);
    bool setViewCubeLocale(const QString& locale);
    bool setViewCubeRenderMode(const QString& mode);
    bool setBackgroundColor(const QColor& color);

    QString viewCubeLocale() const { return m_locale; }
    QString viewCubeRenderMode() const { return m_renderMode; }

private:
    friend class CadSnapController;
    QWindow* snapInput() const;
    const vsg::Camera* snapCamera() const;
    bool snapAccepts(const QString& id) const;
    friend class ZKRender::RenderViewService;
    RenderViewWidget(QWidget* parent, ZKRender::RenderDeviceContext* context);
    void bindScene(ZKRender::SceneModel* scene);
    bool eventFilter(QObject* watched, QEvent* event) override;
    struct Impl;
    std::unique_ptr<Impl> m_impl;

    QString m_locale;
    QString m_renderMode;
};
