#pragma once

#include <QString>
#include <QHash>

class QMdiSubWindow;

class ZKViewportManager
{
public:
	enum class ViewportType
	{
		Plan,
		Section,
		View3D
	};

	struct ViewportInfo
	{
		QString id;
		QString name;
		ViewportType type;
	};

public:
	ZKViewportManager();

	void clear();
	ViewportInfo registerViewport(QMdiSubWindow* window, ViewportType type, const QString& name);
	bool unregisterViewport(QMdiSubWindow* window);
	bool hasViewport() const;
	bool hasActiveViewport(QMdiSubWindow* activeWindow) const;
	ViewportInfo viewportInfo(QMdiSubWindow* window) const;

	static QString typeName(ViewportType type);

private:
	int m_nextViewportId;
	QHash<QMdiSubWindow*, ViewportInfo> m_viewports;
};

