#include "ZKRender.h"
#include "IRenderViewService.h"
#include "RenderViewWidget.h"
#include "IShaderService.h"

#include <QHash>
#include <QUuid>

namespace
{
class RenderViewServiceStub final : public IRenderViewService
{
public:
    QString create() override
    {
        const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        auto* view = new RenderViewWidget();
        view->setMinimumSize(320, 240);
        view->setStyleSheet(QStringLiteral("background-color:#1a1a1a;"));
        m_views.insert(id, view);
        return id;
    }

    QWidget* widget(const QString& renderViewId) override
    {
        return m_views.value(renderViewId, nullptr);
    }

    void dispose(const QString& renderViewId) override
    {
        QWidget* view = m_views.take(renderViewId);
        delete view;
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
        QWidget* view = widget(renderViewId);
        if (!view) {
            return false;
        }
        QString color = QStringLiteral("#1a1a1a");
        switch (preset) {
        case RenderBackgroundPreset::White:
            color = QStringLiteral("#ffffff");
            break;
        case RenderBackgroundPreset::DeepBlueGray:
            color = QStringLiteral("#1e2a3a");
            break;
        case RenderBackgroundPreset::Black:
        default:
            break;
        }
        view->setStyleSheet(QStringLiteral("background-color:%1;").arg(color));
        return true;
    }

    bool setAtmosphereEnabled(const QString&, bool) override { return true; }
    bool setCloudEnabled(const QString&, bool) override { return true; }
    bool setRenderQualityPreset(const QString&, RenderQualityPreset) override { return true; }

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

    ~RenderViewServiceStub() override
    {
        qDeleteAll(m_views);
        m_views.clear();
    }

private:
    QHash<QString, RenderViewWidget*> m_views;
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
} // namespace

namespace ZKRender
{
IRenderViewService* createRenderViewService()
{
    return new RenderViewServiceStub();
}

IShaderService* createShaderService()
{
    return new ShaderServiceStub();
}
} // namespace ZKRender
