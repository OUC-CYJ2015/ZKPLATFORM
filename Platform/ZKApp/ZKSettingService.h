#pragma once

#include "zkapp_global.h"
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariant>

namespace ZKApp
{
	class ZKAPP_EXPORT ZKSettingService
	{
	public:
		explicit ZKSettingService(QString settingsPath = QString());

		bool load(QString* errorMessage = nullptr);
		bool save(QString* errorMessage = nullptr) const;

		void setValue(const QString& key, const QVariant& value);
		QVariant value(const QString& key, const QVariant& defaultValue = QVariant()) const;
		bool contains(const QString& key) const;
		QStringList keys() const;
		QString valueString(const QString& key, const QString& defaultValue = QString()) const;
		int valueInt(const QString& key, int defaultValue = -1) const;
		bool valueBool(const QString& key, bool defaultValue = false) const;

		void setGroupValue(const QString& group, const QString& key, const QVariant& value);
		QVariant groupValue(const QString& group, const QString& key, const QVariant& defaultValue = QVariant()) const;
		bool containsGroupKey(const QString& group, const QString& key) const;
		QStringList groupKeys(const QString& group) const;

		// 对齐 AppQt5::ZcSetting 的语言读取能力：0=中文 1=英文 2=越南（可扩展）
		int currentLanguage() const;
		QString currentLanguageStr() const;
		void setCurrentLanguage(int languageCode);
		void setCurrentLanguageStr(const QString& languageTag);

		void setDefaultValue(const QString& key, const QVariant& value);
		void ensureDefaultValues();

		QString settingsPath() const;
		void setSettingsPath(const QString& settingsPath);

		static QString defaultSettingsPath();

	private:
		static QString normalizeGroup(const QString& group);
		static QString normalizeKey(const QString& key);
		static QString languageTagFromCode(int code);
		static int languageCodeFromTag(const QString& tag);

		QString m_settingsPath;
		QJsonObject m_root;
		QMap<QString, QVariant> m_defaultValues;
	};
}

