#pragma once

#include "zkplugin_global.h"
#include <QString>
#include <QHash>
#include <QVector>
#include <QReadWriteLock>
#include <functional>

namespace ZKPluginRuntime
{
	inline constexpr int kPluginAbiVersion = 1;

	enum class PluginState
	{
		Unloaded = 0,
		Loaded,
		Active,
		Paused
	};

	enum class PluginError
	{
		Ok = 0,
		InvalidArgument,
		DuplicatePlugin,
		NotFound,
		InvalidStateTransition,
		AbiMismatch,
		CallbackRejected,
		DependencyFailed,
		LoadFailed,
		RestartRequired,
		InUse,
		Busy
	};

	struct PluginDescriptor
	{
		QString pluginId;
		QString displayName;
		QString version;
		QString provider;
		int abiVersion = kPluginAbiVersion;
	};
}

class ZKPLUGIN_EXPORT ZKPlugin
{
public:
    ZKPlugin();

	explicit ZKPlugin(const ZKPluginRuntime::PluginDescriptor& descriptor);

	QString pluginId() const;
	QString displayName() const;
	QString version() const;
	QString provider() const;
	ZKPluginRuntime::PluginState state() const;

	bool load();
	bool activate();
	bool pause();
	bool unload();

	using LifecycleCallback = std::function<bool(const ZKPluginRuntime::PluginDescriptor&)>;

	void setOnLoadCallback(LifecycleCallback callback);
	void setOnActivateCallback(LifecycleCallback callback);
	void setOnPauseCallback(LifecycleCallback callback);
	void setOnUnloadCallback(LifecycleCallback callback);

	ZKPluginRuntime::PluginError lastErrorCode() const;
	QString lastErrorMessage() const;

private:
	void setError(ZKPluginRuntime::PluginError code, const QString& message);

	ZKPluginRuntime::PluginDescriptor m_descriptor;
	ZKPluginRuntime::PluginState m_state;
	ZKPluginRuntime::PluginError m_lastErrorCode = ZKPluginRuntime::PluginError::Ok;
	QString m_lastErrorMessage;
	LifecycleCallback m_onLoad;
	LifecycleCallback m_onActivate;
	LifecycleCallback m_onPause;
	LifecycleCallback m_onUnload;
};

class ZKPLUGIN_EXPORT ZKPluginRegistry
{
public:
	bool registerPlugin(const ZKPluginRuntime::PluginDescriptor& descriptor);
	bool unregisterPlugin(const QString& pluginId);

	bool setPluginState(const QString& pluginId, ZKPluginRuntime::PluginState state);
	ZKPluginRuntime::PluginState pluginState(const QString& pluginId) const;

	bool contains(const QString& pluginId) const;
	QVector<QString> pluginIds() const;
	ZKPluginRuntime::PluginError lastErrorCode() const;
	QString lastErrorMessage() const;

private:
	void setError(ZKPluginRuntime::PluginError code, const QString& message) const;

	struct PluginRecord
	{
		ZKPluginRuntime::PluginDescriptor descriptor;
		ZKPluginRuntime::PluginState state = ZKPluginRuntime::PluginState::Unloaded;
	};

	mutable QReadWriteLock m_lock;
	QHash<QString, PluginRecord> m_plugins;
	mutable ZKPluginRuntime::PluginError m_lastErrorCode = ZKPluginRuntime::PluginError::Ok;
	mutable QString m_lastErrorMessage;
};
