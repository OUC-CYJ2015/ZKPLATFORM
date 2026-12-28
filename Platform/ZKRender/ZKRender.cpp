#include "ZKRender.h"
#include "SceneModel.h"
#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include "RenderDeviceContext_p.h"
#include "SceneBatch_p.h"
#include <QApplication>
#include <QThread>
#include "IShaderService.h"

#include <QColor>
#include <QHash>
#include <QPointer>
#include <QUuid>

namespace ZKRender
{
std::shared_ptr<GeometryPool> RenderDeviceContext::geometry()
{
    if (qgetenv("ZK_RENDER_SHARE_GEOMETRY")=="0") return {};
    auto pool = m_geometry.lock();
    if (!pool) m_geometry = pool = makeGeometryPool(m_device);
    return pool;
}

class RenderViewService final : public IRenderViewService
{
public:
    SceneModel* scene() override { return &m_scene; }

    QString create() override
    {
        if (!qApp || QThread::currentThread() != qApp->thread()) return {};
        const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        std::unique_ptr<RenderViewWidget> view(new RenderViewWidget(nullptr, &m_deviceContext));
        if (!view->isReady()) return {};
        view->bindScene(&m_scene);
        m_views.insert(id, view.get());
        view.release();
        return id;
    }

    QWidget* widget(const QString& renderViewId) override
    {
        return m_views.value(renderViewId).data();
    }

    void dispose(const QString& renderViewId) override
    {
        delete m_views.take(renderViewId).data();
    }

    void resize(const QString& renderViewId, const QSize& size) override
    {
        if (QWidget* view = widget(renderViewId)) {
            view->resize(size);
        }
    }

    void show(const QString& renderViewId) override
    {
        if (QWidget* view = widget(renderViewId)) {
            view->show();
        }
    }

    bool setBackgroundPreset(const QString& renderViewId, RenderBackgroundPreset preset) override
    {
        auto* view = qobject_cast<RenderViewWidget*>(widget(renderViewId));
        if (!view) {
            return false;
        }
        QColor color(QStringLiteral("#1a1a1a"));
        switch (preset) {
        case RenderBackgroundPreset::White:
            color = QColor(QStringLiteral("#ffffff"));
            break;
        case RenderBackgroundPreset::DeepBlueGray:
            color = QColor(QStringLiteral("#1e2a3a"));
            break;
        case RenderBackgroundPreset::Black:
        default:
            break;
        }
        return view->setBackgroundColor(color);
    }

    bool setAtmosphereEnabled(const QString& id, bool enabled) override
    {
        return setEffectVisible(id, ZKRender::SceneLayer::Atmosphere, enabled);
    }

    bool setCloudEnabled(const QString& id, bool enabled) override
    {
        return setEffectVisible(id, ZKRender::SceneLayer::Clouds, enabled);
    }

    bool setRenderQualityPreset(const QString& id, RenderQualityPreset preset) override
    {
        auto view = m_views.value(id);
        return view && view->setQuality(preset);
    }

    bool setViewCubeLocale(const QString& renderViewId, const QString& locale) override
    {
        if (auto* view = qobject_cast<RenderViewWidget*>(widget(renderViewId))) {
            return view->setViewCubeLocale(locale);
        }
        return false;
    }

    bool setViewCubeRenderMode(const QString& renderViewId, const QString& mode) override
    {
        if (auto* view = qobject_cast<RenderViewWidget*>(widget(renderViewId))) {
            return view->setViewCubeRenderMode(mode);
        }
        return false;
    }

    ~RenderViewService() override
    {
        while (!m_views.isEmpty()) dispose(m_views.constBegin().key());
    }

private:
    bool setEffectVisible(const QString& id, ZKRender::SceneLayer layer, bool enabled)
    {
        auto view = m_views.value(id);
        return view && view->hasLayerContent(layer) && view->setLayerVisible(layer, enabled);
    }

    RenderDeviceContext m_deviceContext;
    SceneModel m_scene;
    QHash<QString, QPointer<RenderViewWidget>> m_views;
};

class ShaderServiceStub final : public IShaderService
{
public:
    void registerProfile(const QString& profileId, const QString& description) override
    {
        if (!m_profiles.contains(profileId)) {
            m_profiles.append(profileId);
        }
        m_descriptions.insert(profileId, description);
    }

    QStringList profiles() const override { return m_profiles; }

private:
    QStringList m_profiles;
    QHash<QString, QString> m_descriptions;
};

IRenderViewService* createRenderViewService()
{
    return new RenderViewService();
}

IShaderService* createShaderService()
{
    return new ShaderServiceStub();
}
} // namespace ZKRender
