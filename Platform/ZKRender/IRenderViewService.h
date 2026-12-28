#pragma once

#include "zkrender_global.h"
#include <QString>
#include <QSize>
#include <QWidget>

namespace ZKRender { class SceneModel; }

enum class RenderBackgroundPreset
{
    Black,
    White,
    DeepBlueGray
};

enum class RenderQualityPreset
{
    Performance,
    Balanced,
    Quality,
    Ultra,
    Automatic
};

class ZKRENDER_EXPORT IRenderViewService
{
public:
    virtual ~IRenderViewService() = default;
    virtual ZKRender::SceneModel* scene() = 0;

    virtual QString create() = 0;
    virtual QWidget* widget(const QString& renderViewId) = 0;
    virtual void dispose(const QString& renderViewId) = 0;
    virtual void resize(const QString& renderViewId, const QSize& size) = 0;
    virtual void show(const QString& renderViewId) = 0;

    virtual bool setBackgroundPreset(const QString& renderViewId, RenderBackgroundPreset preset) = 0;
    virtual bool setAtmosphereEnabled(const QString& renderViewId, bool enabled) = 0;
    virtual bool setCloudEnabled(const QString& renderViewId, bool enabled) = 0;
    virtual bool setRenderQualityPreset(const QString& renderViewId, RenderQualityPreset preset) = 0;
    virtual bool setViewCubeLocale(const QString& renderViewId, const QString& locale) = 0;
    virtual bool setViewCubeRenderMode(const QString& renderViewId, const QString& mode) = 0;
};
