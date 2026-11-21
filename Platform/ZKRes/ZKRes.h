#pragma once
#include <qcolor.h>
#include <QString>
#include "zkres_global.h"

class ZKRES_EXPORT ZKRes
{
public:
	enum class ThemeMode
	{
		Light,
		Dark
	};

	// Keep this function.
	static bool initResourceQss();

	/** Qt 资源路径，前缀 :/ZKres/assets/；pathUnderAssets 勿以 / 开头，如 i18n/zh-CN/viewcube.json */
	static QString builtinAssetUrl(const QString& pathUnderAssets);
	static bool applyTheme(ThemeMode mode);
	static ThemeMode currentTheme();

	// Current language setting
	static QString currentLanguage();

	// Init translation package
	static void initTranslation(QStringList& rows);

	// Actual modules
	static QColor sectionBackground();
};
