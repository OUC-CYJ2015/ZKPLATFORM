#pragma once

#include "zkapp_global.h"
#include <QHash>
#include <QObject>
#include <QString>
#include <functional>

namespace ZKApp
{
	class ZKAPP_EXPORT CommandService : public QObject
	{
		Q_OBJECT

	public:
		using CommandHandler = std::function<bool(QString* errorMessage)>;

		explicit CommandService(QObject* parent = nullptr);

		bool registerCommand(const QString& commandId, CommandHandler handler);
		bool execute(const QString& commandId);
        bool executeQuiet(const QString& commandId, QString* error);
		QString lastError() const { return m_lastError; }
		bool isRegistered(const QString& commandId) const;

	signals:
		void commandFinished(const QString& commandId, bool ok);

	private:
		QHash<QString, CommandHandler> m_handlers;
		QString m_lastError;
	};
}
