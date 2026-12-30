#include "ZKI18n.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QEvent>
#include <QFile>
#include <QTranslator>
#include <QWidget>

namespace
{
QString g_activeLanguageTag = QStringLiteral("zh-CN");
QList<QTranslator*> g_translators;

void clearTranslators()
{
	QCoreApplication* app = QCoreApplication::instance();
	if (!app) {
		qDeleteAll(g_translators);
		g_translators.clear();
		return;
	}
	for (QTranslator* translator : g_translators) {
		app->removeTranslator(translator);
		delete translator;
	}
	g_translators.clear();
}

bool loadQm(const QString& fileName)
{
	QCoreApplication* app = QCoreApplication::instance();
	if (!app) {
		return false;
	}

	for (const QString& dir : ZKI18n::translatorSearchPaths()) {
		const QString path = QDir(dir).filePath(fileName);
		if (!QFile::exists(path)) {
			continue;
		}
		auto* translator = new QTranslator(app);
		if (translator->load(path)) {
			app->installTranslator(translator);
			g_translators.append(translator);
			return true;
		}
		delete translator;
	}
	return false;
}

void notifyLanguageChange()
{
	const QWidgetList widgets = QApplication::allWidgets();
	for (QWidget* widget : widgets) {
		if (!widget) {
			continue;
		}
		QEvent languageEvent(QEvent::LanguageChange);
		QCoreApplication::sendEvent(widget, &languageEvent);
	}
}
} // namespace

namespace ZKI18n
{

QString languageTag(Language language)
{
	switch (language) {
	case Language::English:
		return QStringLiteral("en-US");
	case Language::Chinese:
	default:
		return QStringLiteral("zh-CN");
	}
}

Language languageFromTag(const QString& tag)
{
	const QString normalized = normalizeLanguageTag(tag);
	if (normalized.startsWith(QStringLiteral("en"))) {
		return Language::English;
	}
	return Language::Chinese;
}

QStringList supportedLanguageTags()
{
	return {QStringLiteral("zh-CN"), QStringLiteral("en-US")};
}

QString normalizeLanguageTag(const QString& tag)
{
	const QString t = tag.trimmed().toLower();
	if (t.startsWith(QStringLiteral("en"))) {
		return QStringLiteral("en-US");
	}
	return QStringLiteral("zh-CN");
}

QString currentLanguageTag()
{
	return g_activeLanguageTag;
}

QStringList translatorSearchPaths()
{
	QStringList paths;
	const QString appDir = QCoreApplication::applicationDirPath();
	paths << QDir(appDir).filePath(QStringLiteral("translations"));
	paths << QDir(appDir).filePath(QStringLiteral("../translations"));
	paths << QStringLiteral(":/i18n");
	return paths;
}

bool installTranslators(const QString& languageTag)
{
	clearTranslators();

	const QString normalized = normalizeLanguageTag(languageTag);
	g_activeLanguageTag = normalized;

	if (normalized.startsWith(QStringLiteral("en"))) {
		return loadQm(QStringLiteral("zkplatform_en_US.qm"));
	}
	// The platform uses Chinese source strings, but Qt standard buttons use English.
    if (!loadQm(QStringLiteral("qtbase_zh_CN.qm")))
        loadQm(QStringLiteral("zkstandard_zh_CN.qm"));
	return true;
}

bool switchLanguage(const QString& languageTag)
{
	if (!installTranslators(languageTag)) {
		return false;
	}
	notifyLanguageChange();
	return true;
}

bool switchLanguage(Language language)
{
	return switchLanguage(languageTag(language));
}

} // namespace ZKI18n
