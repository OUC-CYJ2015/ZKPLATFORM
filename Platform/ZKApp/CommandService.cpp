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
        QString error;
        const bool ok = executeQuiet(commandId, &error);
        if (!ok)
            ZKWarning(error, QStringLiteral("命令"), nullptr, QStringLiteral("确定"));
        return ok;
    }

    bool CommandService::executeQuiet(const QString& commandId, QString* error)
    {
        const QString id = commandId.trimmed();
        const auto handler = m_handlers.constFind(id);
        QString reason;
        bool ok = false;
        if (id.isEmpty())
            reason = QStringLiteral("命令 id 为空");
        else if (handler == m_handlers.cend())
            reason = QStringLiteral("未注册的命令: %1").arg(id);
        else {
            ok = handler.value()(&reason);
            if (ok) reason.clear();
            else if (reason.isEmpty()) reason = QStringLiteral("命令执行失败: %1").arg(id);
        }
        if (error) *error = reason;
        m_lastError = reason;
        zkLog(ok ? QStringLiteral("command ok: %1").arg(id) : reason,
              QStringLiteral("CommandService"), ok ? QtInfoMsg : QtWarningMsg, true);
        emit commandFinished(id, ok);
        return ok;
    }
}
