#include "stdafx.h"
#include "ZKApplication.h"
#include <QDebug>

ZKApp::ZKApplication::ZKApplication(QObject* parent)
	: QObject(parent)
	, m_initialized(false)
	, m_running(false)
	, m_runtimeState(RuntimeState::Created)
{
}

ZKApp::ZKApplication::~ZKApplication()
{
	shutdown();
}

bool ZKApp::ZKApplication::initialize()
{
	if (m_initialized) {
		return true;
	}

	m_lastError.clear();
	m_initialized = true;
	m_runtimeState = RuntimeState::Initialized;
	qInfo() << "[ZKApp] initialize completed";
	return true;
}

bool ZKApp::ZKApplication::start()
{
	if (!m_initialized && !initialize()) {
		if (m_lastError.isEmpty()) {
			m_lastError = "failed to initialize ZKApplication";
		}
		return false;
	}

	m_running = true;
	m_runtimeState = RuntimeState::Running;
	qInfo() << "[ZKApp] start completed";
	return true;
}

void ZKApp::ZKApplication::shutdown()
{
	if (!m_initialized && !m_running) {
		return;
	}
	m_runtimeState = RuntimeState::ShuttingDown;

	if (m_running) {
		qInfo() << "[ZKApp] shutdown running services";
	}

	m_running = false;
	m_initialized = false;
	m_runtimeState = RuntimeState::Created;
	m_runtimeServices.clear();
}

bool ZKApp::ZKApplication::isInitialized() const
{
	return m_initialized;
}

bool ZKApp::ZKApplication::isRunning() const
{
	return m_running;
}

QString ZKApp::ZKApplication::lastError() const
{
	return m_lastError;
}

ZKApp::ZKApplication::RuntimeState ZKApp::ZKApplication::runtimeState() const
{
	return m_runtimeState;
}

bool ZKApp::ZKApplication::registerRuntimeService(const QString& serviceName)
{
	const QString name = serviceName.trimmed();
	if (name.isEmpty()) {
		return false;
	}
	if (m_runtimeServices.contains(name)) {
		return true;
	}
	m_runtimeServices.insert(name, false);
	return true;
}

bool ZKApp::ZKApplication::setRuntimeServiceHealthy(const QString& serviceName, bool healthy)
{
	const QString name = serviceName.trimmed();
	if (name.isEmpty() || !m_runtimeServices.contains(name)) {
		return false;
	}
	m_runtimeServices[name] = healthy;
	return true;
}

bool ZKApp::ZKApplication::isRuntimeServiceHealthy(const QString& serviceName) const
{
	const QString name = serviceName.trimmed();
	return m_runtimeServices.value(name, false);
}

QStringList ZKApp::ZKApplication::runtimeServices() const
{
	return m_runtimeServices.keys();
}
