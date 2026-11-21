#include "stdafx.h"
#include "CommandService.h"
#include "ZKApp.h"

namespace ZKApp
{
	CommandService::CommandService(QObject* parent)
		: QObject(parent)
	{
	}

	bool CommandService::registerCommand(const QString& commandId, CommandHandler handler)
	{
		const QString id = commandId.trimmed();
		if (id.isEmpty() || !handler) {
			return false;
		}
		m_handlers.insert(id, std::move(handler));
		return true;
	}

	bool CommandService::isRegistered(const QString& commandId) const
	{
		return m_handlers.contains(commandId.trimmed());
	}

	bool CommandService::execute(const QString& commandId)
	{
		m_lastError.clear();
		const QString id = commandId.trimmed();
		if (id.isEmpty()) {
			m_lastError = QStringLiteral("命令 id 为空");
			zkLog(m_lastError, QStringLiteral("CommandService"), QtWarningMsg, true);
			emit commandFinished(id, false);
			return false;
		}

		const auto it = m_handlers.find(id);
		if (it == m_handlers.end()) {
			m_lastError = QStringLiteral("未注册的命令: %1").arg(id);
			zkLog(m_lastError, QStringLiteral("CommandService"), QtWarningMsg, true);
			ZKWarning(m_lastError, QStringLiteral("命令"), nullptr, QStringLiteral("确定"));
			emit commandFinished(id, false);
			return false;
		}

		QString err;
		const bool ok = it.value()(&err);
		if (!ok) {
			m_lastError = err.isEmpty() ? QStringLiteral("命令执行失败: %1").arg(id) : err;
			zkLog(m_lastError, QStringLiteral("CommandService"), QtWarningMsg, true);
			ZKWarning(m_lastError, QStringLiteral("命令"), nullptr, QStringLiteral("确定"));
		}
		else {
			zkLog(QStringLiteral("command ok: %1").arg(id), QStringLiteral("CommandService"), QtInfoMsg, true);
		}

		emit commandFinished(id, ok);
		return ok;
	}
}
