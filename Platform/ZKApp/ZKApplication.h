
#pragma once

#include <QObject>
#include <QString>
#include <QHash>
#include <QStringList>
#include <zkapp_global.h>

namespace ZKApp
{
	class ZKAPP_EXPORT ZKApplication : public QObject
	{
		Q_OBJECT

	public:
		enum class RuntimeState
		{
			Created = 0,
			Initialized,
			Running,
			ShuttingDown
		};

		explicit ZKApplication(QObject* parent = nullptr);
		~ZKApplication();

		bool initialize();
		bool start();
		void shutdown();

		bool isInitialized() const;
		bool isRunning() const;
		QString lastError() const;
		RuntimeState runtimeState() const;

		bool registerRuntimeService(const QString& serviceName);
		bool setRuntimeServiceHealthy(const QString& serviceName, bool healthy);
		bool isRuntimeServiceHealthy(const QString& serviceName) const;
		QStringList runtimeServices() const;

	private:
		bool m_initialized;
		bool m_running;
		QString m_lastError;
		RuntimeState m_runtimeState;
		QHash<QString, bool> m_runtimeServices;
	};
}


