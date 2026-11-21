#include "stdafx.h"
#include "CommandBuiltin.h"
#include "CommandService.h"
#include "ProjectDocumentService.h"
#include "ZKApp.h"
#include <QDir>
#include <QStandardPaths>

namespace ZKApp
{
	namespace
	{
		QString defaultSnapshotPath()
		{
			const QString base = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
			return QDir(base).filePath(QStringLiteral("zcloud_mvp_project_snapshot.json"));
		}
	}

	void registerBuiltinCommands(CommandService* commands, ProjectDocumentService* documents)
	{
		if (!commands || !documents) {
			return;
		}

		commands->registerCommand(QStringLiteral("new_project"), [documents](QString* errorMessage) {
			ZKDocument* doc = documents->newProject(QStringLiteral("Blank Project"));
			if (!doc) {
				if (errorMessage) {
					*errorMessage = QStringLiteral("failed to create project");
				}
				return false;
			}
			return true;
		});

		commands->registerCommand(QStringLiteral("close_project"), [documents](QString* errorMessage) {
			if (!documents->closeCurrentProject()) {
				if (errorMessage) {
					*errorMessage = QStringLiteral("无可关闭的工程");
				}
				return false;
			}
			return true;
		});

		commands->registerCommand(QStringLiteral("save_project_snapshot"), [documents](QString* errorMessage) {
			const QString path = defaultSnapshotPath();
			return documents->saveProjectSnapshotJson(path, errorMessage);
		});

		commands->registerCommand(QStringLiteral("load_project_snapshot"), [documents](QString* errorMessage) {
			const QString path = defaultSnapshotPath();
			return documents->loadProjectSnapshotJson(path, errorMessage);
		});
	}
}
