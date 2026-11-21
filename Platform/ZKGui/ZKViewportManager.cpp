#include "stdafx.h"
#include "ZKViewportManager.h"

ZKViewportManager::ZKViewportManager()
	: m_nextViewportId(1)
{
}

void ZKViewportManager::clear()
{
	m_viewports.clear();
	m_nextViewportId = 1;
}

ZKViewportManager::ViewportInfo ZKViewportManager::registerViewport(QMdiSubWindow* window, ViewportType type, const QString& name)
{
	ViewportInfo info;
	info.id = QStringLiteral("vp_%1").arg(m_nextViewportId++);
	info.name = name;
	info.type = type;
	m_viewports.insert(window, info);
	return info;
}

bool ZKViewportManager::unregisterViewport(QMdiSubWindow* window)
{
	if (!m_viewports.contains(window)) {
		return false;
	}
	m_viewports.remove(window);
	return true;
}

bool ZKViewportManager::hasViewport() const
{
	return !m_viewports.isEmpty();
}

bool ZKViewportManager::hasActiveViewport(QMdiSubWindow* activeWindow) const
{
	return activeWindow != nullptr && m_viewports.contains(activeWindow);
}

ZKViewportManager::ViewportInfo ZKViewportManager::viewportInfo(QMdiSubWindow* window) const
{
	return m_viewports.value(window);
}

QString ZKViewportManager::typeName(ViewportType type)
{
	switch (type) {
	case ViewportType::Plan: return QStringLiteral("平面");
	case ViewportType::Section: return QStringLiteral("剖面");
	case ViewportType::View3D: return QStringLiteral("三维");
	default: return QStringLiteral("未知");
	}
}

