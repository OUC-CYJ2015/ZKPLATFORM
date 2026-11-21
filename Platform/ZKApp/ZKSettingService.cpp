#include "stdafx.h"
#include "ZKSettingService.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace ZKApp
{
	ZKSettingService::ZKSettingService(QString settingsPath)
		: m_settingsPath(settingsPath.trimmed())
	{
		if (m_settingsPath.isEmpty()) {
			m_settingsPath = defaultSettingsPath();
		}
		setDefaultValue(QStringLiteral("language"), QStringLiteral("zh-CN"));
		setDefaultValue(QStringLiteral("settingfilename"), QStringLiteral("settinguser"));
		setDefaultValue(QStringLiteral("app.windowTitle"), QStringLiteral("zCloud MVP"));
		setDefaultValue(QStringLiteral("app.windowIcon"), QString());
	}

	bool ZKSettingService::load(QString* errorMessage)
	{
		QFile file(m_settingsPath);
		if (!file.exists()) {
			m_root = QJsonObject();
			ensureDefaultValues();
			return true;
		}

		if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("无法打开配置文件: %1").arg(m_settingsPath);
			}
			return false;
		}

		QJsonParseError parseError{};
		const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
		if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("配置解析失败: %1").arg(parseError.errorString());
			}
			return false;
		}

		m_root = doc.object();
		ensureDefaultValues();
		return true;
	}

	bool ZKSettingService::save(QString* errorMessage) const
	{
		QFile file(m_settingsPath);
		if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("无法写入配置文件: %1").arg(m_settingsPath);
			}
			return false;
		}

		const QByteArray data = QJsonDocument(m_root).toJson(QJsonDocument::Indented);
		if (file.write(data) != data.size()) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("配置写入不完整: %1").arg(m_settingsPath);
			}
			return false;
		}

		return true;
	}

	void ZKSettingService::setValue(const QString& key, const QVariant& value)
	{
		const QString normalized = normalizeKey(key);
		if (normalized.isEmpty()) {
			return;
		}
		m_root.insert(normalized, QJsonValue::fromVariant(value));
	}

	QVariant ZKSettingService::value(const QString& key, const QVariant& defaultValue) const
	{
		const QString normalized = normalizeKey(key);
		if (normalized.isEmpty() || !m_root.contains(normalized)) {
			return defaultValue;
		}
		return m_root.value(normalized).toVariant();
	}

	bool ZKSettingService::contains(const QString& key) const
	{
		return m_root.contains(normalizeKey(key));
	}

	QStringList ZKSettingService::keys() const
	{
		return m_root.keys();
	}

	QString ZKSettingService::settingsPath() const
	{
		return m_settingsPath;
	}

	void ZKSettingService::setSettingsPath(const QString& settingsPath)
	{
		const QString normalized = settingsPath.trimmed();
		if (!normalized.isEmpty()) {
			m_settingsPath = normalized;
		}
	}

	QString ZKSettingService::defaultSettingsPath()
	{
		return QCoreApplication::applicationDirPath() + QStringLiteral("/zcloud_settings.json");
	}

	QString ZKSettingService::normalizeGroup(const QString& group)
	{
		return group.trimmed();
	}

	QString ZKSettingService::normalizeKey(const QString& key)
	{
		return key.trimmed();
	}

	QString ZKSettingService::valueString(const QString& key, const QString& defaultValue) const
	{
		return value(key, defaultValue).toString();
	}

	int ZKSettingService::valueInt(const QString& key, int defaultValue) const
	{
		return value(key, defaultValue).toInt();
	}

	bool ZKSettingService::valueBool(const QString& key, bool defaultValue) const
	{
		return value(key, defaultValue).toBool();
	}

	void ZKSettingService::setGroupValue(const QString& group, const QString& key, const QVariant& valueIn)
	{
		const QString g = normalizeGroup(group);
		const QString k = normalizeKey(key);
		if (g.isEmpty() || k.isEmpty()) {
			return;
		}

		QJsonObject gobj = m_root.value(g).toObject();
		gobj.insert(k, QJsonValue::fromVariant(valueIn));
		m_root.insert(g, gobj);
	}

	QVariant ZKSettingService::groupValue(const QString& group, const QString& key, const QVariant& defaultValue) const
	{
		const QString g = normalizeGroup(group);
		const QString k = normalizeKey(key);
		if (g.isEmpty() || k.isEmpty()) {
			return defaultValue;
		}
		const QJsonObject gobj = m_root.value(g).toObject();
		if (!gobj.contains(k)) {
			return defaultValue;
		}
		return gobj.value(k).toVariant();
	}

	bool ZKSettingService::containsGroupKey(const QString& group, const QString& key) const
	{
		const QString g = normalizeGroup(group);
		const QString k = normalizeKey(key);
		if (g.isEmpty() || k.isEmpty()) {
			return false;
		}
		return m_root.value(g).toObject().contains(k);
	}

	QStringList ZKSettingService::groupKeys(const QString& group) const
	{
		const QString g = normalizeGroup(group);
		if (g.isEmpty()) {
			return {};
		}
		return m_root.value(g).toObject().keys();
	}

	QString ZKSettingService::languageTagFromCode(int code)
	{
		switch (code) {
		case 0: return QStringLiteral("zh-CN");
		case 1: return QStringLiteral("en-US");
		case 2: return QStringLiteral("vi-VN");
		default: return QStringLiteral("zh-CN");
		}
	}

	int ZKSettingService::languageCodeFromTag(const QString& tag)
	{
		const QString t = tag.trimmed().toLower();
		if (t.startsWith(QStringLiteral("zh"))) return 0;
		if (t.startsWith(QStringLiteral("en"))) return 1;
		if (t.startsWith(QStringLiteral("vi"))) return 2;
		return 0;
	}

	int ZKSettingService::currentLanguage() const
	{
		const QString tag = valueString(QStringLiteral("language"), QStringLiteral("zh-CN"));
		return languageCodeFromTag(tag);
	}

	QString ZKSettingService::currentLanguageStr() const
	{
		return valueString(QStringLiteral("language"), QStringLiteral("zh-CN"));
	}

	void ZKSettingService::setCurrentLanguage(int languageCode)
	{
		setValue(QStringLiteral("language"), languageTagFromCode(languageCode));
	}

	void ZKSettingService::setCurrentLanguageStr(const QString& languageTag)
	{
		const QString normalized = languageTag.trimmed();
		if (!normalized.isEmpty()) {
			setValue(QStringLiteral("language"), normalized);
		}
	}

	void ZKSettingService::setDefaultValue(const QString& key, const QVariant& valueIn)
	{
		const QString normalized = normalizeKey(key);
		if (!normalized.isEmpty()) {
			m_defaultValues.insert(normalized, valueIn);
		}
	}

	void ZKSettingService::ensureDefaultValues()
	{
		for (auto it = m_defaultValues.constBegin(); it != m_defaultValues.constEnd(); ++it) {
			if (!m_root.contains(it.key())) {
				m_root.insert(it.key(), QJsonValue::fromVariant(it.value()));
			}
		}
	}
}

