#include "stdafx.h"
#include "ZKPlugin.h"
#include <QReadLocker>
#include <QWriteLocker>
#include <utility>

ZKPlugin::ZKPlugin()
	: m_state(ZKPluginRuntime::PluginState::Unloaded)
{
}

ZKPlugin::ZKPlugin(const ZKPluginRuntime::PluginDescriptor& descriptor)
	: m_descriptor(descriptor)
	, m_state(ZKPluginRuntime::PluginState::Unloaded)
{
}

QString ZKPlugin::pluginId() const
{
	return m_descriptor.pluginId;
}

QString ZKPlugin::displayName() const
{
	return m_descriptor.displayName;
}

QString ZKPlugin::version() const
{
	return m_descriptor.version;
}

QString ZKPlugin::provider() const
{
	return m_descriptor.provider;
}

ZKPluginRuntime::PluginState ZKPlugin::state() const
{
	return m_state;
}

bool ZKPlugin::load()
{
	if (m_descriptor.abiVersion != ZKPluginRuntime::kPluginAbiVersion) {
		setError(ZKPluginRuntime::PluginError::AbiMismatch, QStringLiteral("Incompatible plugin ABI"));
		return false;
	}
	if (m_descriptor.pluginId.trimmed().isEmpty()) {
		setError(ZKPluginRuntime::PluginError::InvalidArgument, QStringLiteral("pluginId 不能为空"));
		return false;
	}
	if (m_state != ZKPluginRuntime::PluginState::Unloaded) {
		setError(ZKPluginRuntime::PluginError::InvalidStateTransition, QStringLiteral("仅 Unloaded 可执行 load"));
		return false;
	}
	if (m_onLoad && !m_onLoad(m_descriptor)) {
		setError(ZKPluginRuntime::PluginError::CallbackRejected, QStringLiteral("onLoad 回调拒绝加载"));
		return false;
	}
	m_state = ZKPluginRuntime::PluginState::Loaded;
	setError(ZKPluginRuntime::PluginError::Ok, QString());
	return true;
}

bool ZKPlugin::activate()
{
	if (m_state != ZKPluginRuntime::PluginState::Loaded && m_state != ZKPluginRuntime::PluginState::Paused) {
		setError(ZKPluginRuntime::PluginError::InvalidStateTransition, QStringLiteral("仅 Loaded/Paused 可执行 activate"));
		return false;
	}
	if (m_onActivate && !m_onActivate(m_descriptor)) {
		setError(ZKPluginRuntime::PluginError::CallbackRejected, QStringLiteral("onActivate 回调拒绝激活"));
		return false;
	}
	m_state = ZKPluginRuntime::PluginState::Active;
	setError(ZKPluginRuntime::PluginError::Ok, QString());
	return true;
}

bool ZKPlugin::pause()
{
	if (m_state != ZKPluginRuntime::PluginState::Active) {
		setError(ZKPluginRuntime::PluginError::InvalidStateTransition, QStringLiteral("仅 Active 可执行 pause"));
		return false;
	}
	if (m_onPause && !m_onPause(m_descriptor)) {
		setError(ZKPluginRuntime::PluginError::CallbackRejected, QStringLiteral("onPause 回调拒绝暂停"));
		return false;
	}
	m_state = ZKPluginRuntime::PluginState::Paused;
	setError(ZKPluginRuntime::PluginError::Ok, QString());
	return true;
}

bool ZKPlugin::unload()
{
	if (m_state == ZKPluginRuntime::PluginState::Active) {
		setError(ZKPluginRuntime::PluginError::InvalidStateTransition, QStringLiteral("Active 状态不可直接 unload"));
		return false;
	}
	if (m_onUnload && !m_onUnload(m_descriptor)) {
		setError(ZKPluginRuntime::PluginError::CallbackRejected, QStringLiteral("onUnload 回调拒绝卸载"));
		return false;
	}
	m_state = ZKPluginRuntime::PluginState::Unloaded;
	setError(ZKPluginRuntime::PluginError::Ok, QString());
	return true;
}

bool ZKPluginRegistry::registerPlugin(const ZKPluginRuntime::PluginDescriptor& descriptor)
{
	QWriteLocker locker(&m_lock);
	const QString id = descriptor.pluginId.trimmed();
	if (id.isEmpty()) {
		setError(ZKPluginRuntime::PluginError::InvalidArgument, QStringLiteral("pluginId 不能为空"));
		return false;
	}
	if (descriptor.abiVersion != ZKPluginRuntime::kPluginAbiVersion) {
		setError(ZKPluginRuntime::PluginError::AbiMismatch,
			QStringLiteral("ABI 版本不匹配: %1 != %2")
			.arg(descriptor.abiVersion)
			.arg(ZKPluginRuntime::kPluginAbiVersion));
		return false;
	}
	if (m_plugins.contains(id)) {
		setError(ZKPluginRuntime::PluginError::DuplicatePlugin, QStringLiteral("重复注册插件: %1").arg(id));
		return false;
	}
	PluginRecord record;
	record.descriptor = descriptor;
	m_plugins.insert(id, record);
	setError(ZKPluginRuntime::PluginError::Ok, QString());
	return true;
}

bool ZKPluginRegistry::unregisterPlugin(const QString& pluginId)
{
	QWriteLocker locker(&m_lock);
	const QString id = pluginId.trimmed();
	if (id.isEmpty()) {
		setError(ZKPluginRuntime::PluginError::InvalidArgument, QStringLiteral("pluginId 不能为空"));
		return false;
	}
	if (m_plugins.remove(id) <= 0) {
		setError(ZKPluginRuntime::PluginError::NotFound, QStringLiteral("插件不存在: %1").arg(id));
		return false;
	}
	setError(ZKPluginRuntime::PluginError::Ok, QString());
	return true;
}

bool ZKPluginRegistry::setPluginState(const QString& pluginId, ZKPluginRuntime::PluginState state)
{
	QWriteLocker locker(&m_lock);
	const QString id = pluginId.trimmed();
	auto it = m_plugins.find(id);
	if (it == m_plugins.end()) {
		setError(ZKPluginRuntime::PluginError::NotFound, QStringLiteral("插件不存在: %1").arg(id));
		return false;
	}

	const auto current = it->state;
	const bool allowed = (current == ZKPluginRuntime::PluginState::Unloaded && state == ZKPluginRuntime::PluginState::Loaded)
		|| (current == ZKPluginRuntime::PluginState::Loaded && (state == ZKPluginRuntime::PluginState::Active || state == ZKPluginRuntime::PluginState::Unloaded))
		|| (current == ZKPluginRuntime::PluginState::Active && state == ZKPluginRuntime::PluginState::Paused)
		|| (current == ZKPluginRuntime::PluginState::Paused && (state == ZKPluginRuntime::PluginState::Active || state == ZKPluginRuntime::PluginState::Unloaded))
		|| (current == state);
	if (!allowed) {
		setError(ZKPluginRuntime::PluginError::InvalidStateTransition, QStringLiteral("非法状态迁移"));
		return false;
	}

	it->state = state;
	setError(ZKPluginRuntime::PluginError::Ok, QString());
	return true;
}

ZKPluginRuntime::PluginState ZKPluginRegistry::pluginState(const QString& pluginId) const
{
	QReadLocker locker(&m_lock);
	const QString id = pluginId.trimmed();
	const auto it = m_plugins.constFind(id);
	if (it == m_plugins.constEnd()) {
		return ZKPluginRuntime::PluginState::Unloaded;
	}
	return it->state;
}

bool ZKPluginRegistry::contains(const QString& pluginId) const
{
	QReadLocker locker(&m_lock);
	return m_plugins.contains(pluginId.trimmed());
}

QVector<QString> ZKPluginRegistry::pluginIds() const
{
	QReadLocker locker(&m_lock);
	QVector<QString> ids;
	ids.reserve(m_plugins.size());
	for (auto it = m_plugins.constBegin(); it != m_plugins.constEnd(); ++it) {
		ids.push_back(it.key());
	}
	return ids;
}

void ZKPlugin::setOnLoadCallback(LifecycleCallback callback)
{
	m_onLoad = std::move(callback);
}

void ZKPlugin::setOnActivateCallback(LifecycleCallback callback)
{
	m_onActivate = std::move(callback);
}

void ZKPlugin::setOnPauseCallback(LifecycleCallback callback)
{
	m_onPause = std::move(callback);
}

void ZKPlugin::setOnUnloadCallback(LifecycleCallback callback)
{
	m_onUnload = std::move(callback);
}

ZKPluginRuntime::PluginError ZKPlugin::lastErrorCode() const
{
	return m_lastErrorCode;
}

QString ZKPlugin::lastErrorMessage() const
{
	return m_lastErrorMessage;
}

void ZKPlugin::setError(ZKPluginRuntime::PluginError code, const QString& message)
{
	m_lastErrorCode = code;
	m_lastErrorMessage = message;
}

ZKPluginRuntime::PluginError ZKPluginRegistry::lastErrorCode() const
{
	QReadLocker locker(&m_lock);
	return m_lastErrorCode;
}

QString ZKPluginRegistry::lastErrorMessage() const
{
	QReadLocker locker(&m_lock);
	return m_lastErrorMessage;
}

void ZKPluginRegistry::setError(ZKPluginRuntime::PluginError code, const QString& message) const
{
	m_lastErrorCode = code;
	m_lastErrorMessage = message;
}
