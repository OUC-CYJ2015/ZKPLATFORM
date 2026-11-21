#include "stdafx.h"
#include "ZKRes.h"

namespace
{
	ZKRes::ThemeMode g_themeMode = ZKRes::ThemeMode::Light;
	bool g_resourceInited = false;

	QString themeQssPath(ZKRes::ThemeMode mode)
	{
		return (mode == ZKRes::ThemeMode::Dark)
			? QStringLiteral(":/image/theme/style-dark.qss")
			: QStringLiteral(":/image/theme/style-light.qss");
	}
}

bool ReadTransFile(const QString& filePath, QStringList& rows)
{
	QFile file(filePath);
	if (file.open(QIODevice::ReadOnly) == false)
		return false;

	QTextStream stream(&file);
	// 设置编码为 UTF-8（默认即为 UTF-8，可省略）
#if (QT_VERSION >= QT_VERSION_CHECK(6, 0, 0))
	stream.setEncoding(QStringConverter::Utf8);
#else
	stream.setCodec("UTF-8");
#endif

	while (!stream.atEnd())
	{
		QString str = stream.readLine();
		rows.append(str);
	}
	file.close();
	return true;
}

void GetSubFiles(const QString& foldPath, QStringList& files)
{
	QDir splDir(foldPath);
	QFileInfoList fileInfoListInSplDir = splDir.entryInfoList(QDir::Files | QDir::NoDotAndDotDot);
	QFileInfo tempFileInfo;
	foreach(tempFileInfo, fileInfoListInSplDir)
	{
		files << tempFileInfo.absoluteFilePath();
	}
}

//----------------------------------------------------------------------------
// Keep this function.
bool ZKRes::initResourceQss()
{
	if (!g_resourceInited) {
		Q_INIT_RESOURCE(ZKRes);
		g_resourceInited = true;
	}
	return applyTheme(ThemeMode::Light);
}

QString ZKRes::builtinAssetUrl(const QString& pathUnderAssets)
{
	QString p = pathUnderAssets;
	while (p.startsWith(QLatin1Char('/'))) {
		p.remove(0, 1);
	}
	return QStringLiteral(":/ZKres/assets/") + p;
}

bool ZKRes::applyTheme(ThemeMode mode)
{
	const QString qssPath = themeQssPath(mode);
	QFile f(qssPath);

	if (!f.exists()) {
		return false;
	}

	if (!f.open(QFile::ReadOnly | QFile::Text)) {
		return false;
	}

	QTextStream ts(&f);
	const QString qssContent = ts.readAll();

	if (qApp == nullptr) {
		return false;
	}

	qApp->setStyleSheet(qssContent);
	g_themeMode = mode;
	return true;
}

ZKRes::ThemeMode ZKRes::currentTheme()
{
	return g_themeMode;
}

// ChineseSimplified", "English", "Vietnam"
QString ZKRes::currentLanguage()
{
	return QString("ChineseSimplified");
}

// Init translation package
void ZKRes::initTranslation(QStringList& rows)
{
	QDir qdir(QCoreApplication::applicationDirPath());
	qdir.cdUp();
	QString dirPath = qdir.absolutePath() + "/config/translator/";

	QStringList files;
	GetSubFiles(dirPath, files);
	if (files.count() == 0)
		return;

	for (int i = 0; i < files.size(); i++)
	{
		QString fp = files[i];
		if (fp.contains(".csv", Qt::CaseInsensitive) == false)
			continue;

		ReadTransFile(fp, rows);
	}

	return;
}

// Actual modules
QColor ZKRes::sectionBackground()
{
	return QColor(54, 54, 54);
}