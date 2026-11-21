#pragma once

#include "zkrender_global.h"
#include <QString>
#include <QWidget>
#include <memory>

class QColor;

class ZKRENDER_EXPORT RenderViewWidget : public QWidget
{
    Q_OBJECT
public:
    explicit RenderViewWidget(QWidget* parent = nullptr);
    ~RenderViewWidget() override;

    bool setViewCubeLocale(const QString& locale);
    bool setViewCubeRenderMode(const QString& mode);
    bool setBackgroundColor(const QColor& color);

    QString viewCubeLocale() const { return m_locale; }
    QString viewCubeRenderMode() const { return m_renderMode; }

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;

    QString m_locale;
    QString m_renderMode;
};
