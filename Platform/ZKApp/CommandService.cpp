#include "stdafx.h"
#include "CommandService.h"
#include "ZKApp.h"
#include <QThread>
#include <QScopeGuard>
#include <memory>

namespace ZKApp
{
	CommandService::CommandService(QObject* parent)
		: QObject(parent)
	{
	}

	bool CommandService::registerCommand(const QString& commandId, CommandHandler handler)
	{
		const QString id = commandId.trimmed();
		if (id.isEmpty() || !handler || m_handlers.contains(id)) {
			return false;
		}
		// Dispatch copies an entry for reentrancy. Keep mutable built-in handlers shared.
        auto stored = std::make_shared<CommandHandler>(std::move(handler));
        m_handlers.insert(id, Entry{{}, {id, {}, [stored](QString* error) { return (*stored)(error); }, {}}});
		return true;
	}

    bool CommandService::stageCommands(const QString& owner, const QVector<Contribution>& batch, QString* error)
    {
        if (error) error->clear();
        if (owner.isEmpty() || thread() != QThread::currentThread()) return false;
        QSet<QString> ids;
        for (const auto& item : batch) {
            if (!item.id.startsWith(owner + QLatin1Char('.')) || item.title.trimmed().isEmpty() ||
                !item.run || !item.enabled || ids.contains(item.id) || m_handlers.contains(item.id)) {
                if (error) *error = QStringLiteral("Invalid or duplicate command: ") + item.id;
                return false;
            }
            ids.insert(item.id);
        }
        for (const auto& item : batch) m_handlers.insert(item.id, Entry{owner, item});
        return true;
    }

    bool CommandService::setCommandsActive(const QString& owner, bool active)
    {
        if (thread() != QThread::currentThread() || owner.isEmpty() || m_busy.contains(owner)) return false;
        if (active) m_active.insert(owner);
        else m_active.remove(owner);
        return true;
    }

    bool CommandService::removeCommands(const QString& owner)
    {
        if (!setCommandsActive(owner, false)) return false;
        for (auto it = m_handlers.begin(); it != m_handlers.end();) {
            if (it->owner == owner) it = m_handlers.erase(it);
            else ++it;
        }
        return true;
    }

    QString CommandService::ownerOf(const QString& id) const { return m_handlers.value(id.trimmed()).owner; }
    QString CommandService::titleOf(const QString& id) const { return m_handlers.value(id.trimmed()).command.title; }

    bool CommandService::available(const Entry& entry) const
    {
        if (!entry.command.run) return false;
        if (entry.owner.isEmpty()) return true;
        if (!m_active.contains(entry.owner) || m_busy.contains(entry.owner)) return false;
        m_busy.insert(entry.owner);
        auto release = qScopeGuard([&] { m_busy.remove(entry.owner); });
        return entry.command.enabled();
    }

    bool CommandService::isEnabled(const QString& id) const
    {
        if (thread() != QThread::currentThread()) return false;
        try { return available(m_handlers.value(id.trimmed())); }
        catch (...) { return false; }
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
        if (thread() != QThread::currentThread()) {
            if (error) *error = QStringLiteral("Wrong command thread");
            return false;
        }
        // A callback may mutate the table through a nested event loop.
        const auto entry = m_handlers.value(id);
        QString reason;
        bool ok = false;
        if (id.isEmpty())
            reason = QStringLiteral("命令 id 为空");
        else if (!entry.command.run)
            reason = QStringLiteral("未注册的命令: %1").arg(id);
        else {
            try {
                if (!available(entry)) {
                    reason = QStringLiteral("Command disabled or busy: ") + id;
                } else {
                    if (!entry.owner.isEmpty()) m_busy.insert(entry.owner);
                    auto release = qScopeGuard([&] { m_busy.remove(entry.owner); });
                    ok = entry.command.run(&reason);
                }
            } catch (...) {
                reason = QStringLiteral("Command callback threw: ") + id;
            }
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
