#pragma once

#include "zkapp_global.h"
#include <QHash>
#include <QSet>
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
        struct Contribution {
            QString id, title;
            CommandHandler run;
            std::function<bool()> enabled;
        };
        bool stageCommands(const QString& owner, const QVector<Contribution>& batch, QString* error);
        bool setCommandsActive(const QString& owner, bool active);
        bool removeCommands(const QString& owner);
        bool isEnabled(const QString& id) const;
        QString ownerOf(const QString& id) const;
        QString titleOf(const QString& id) const;
		bool execute(const QString& commandId);
        bool executeQuiet(const QString& commandId, QString* error);
		QString lastError() const { return m_lastError; }
		bool isRegistered(const QString& commandId) const;

	signals:
		void commandFinished(const QString& commandId, bool ok);

	private:
		struct Entry { QString owner; Contribution command; };
        QHash<QString, Entry> m_handlers;
        QSet<QString> m_active;
        mutable QSet<QString> m_busy;
        bool available(const Entry& entry) const;
		QString m_lastError;
	};
}
