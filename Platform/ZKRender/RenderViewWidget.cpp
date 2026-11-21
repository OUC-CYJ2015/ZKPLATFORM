#include "RenderViewWidget.h"

RenderViewWidget::RenderViewWidget(QWidget* parent)
    : QWidget(parent)
    , m_locale(QStringLiteral("zh-CN"))
    , m_renderMode(QStringLiteral("text"))
{
}

bool RenderViewWidget::setViewCubeLocale(const QString& locale)
{
    m_locale = locale;
    return true;
}

bool RenderViewWidget::setViewCubeRenderMode(const QString& mode)
{
    m_renderMode = mode;
    return true;
}
