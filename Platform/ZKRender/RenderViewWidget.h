#pragma once

#include "zkrender_global.h"
#include <QWidget>

class ZKRENDER_EXPORT RenderViewWidget : public QWidget
{
    Q_OBJECT
public:
    explicit RenderViewWidget(QWidget* parent = nullptr);

    bool setViewCubeLocale(const QString& locale);
    bool setViewCubeRenderMode(const QString& mode);

    QString viewCubeLocale() const { return m_locale; }
    QString viewCubeRenderMode() const { return m_renderMode; }

private:
    QString m_locale;
    QString m_renderMode;
};
