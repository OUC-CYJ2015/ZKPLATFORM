#include "stdafx.h"
#include "ProjectDocumentService.h"
#include "ZKApp.h"
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>

namespace ZKApp
{
	ProjectDocumentService::ProjectDocumentService(QObject* parent)
		: DocumentManager(parent)
	{
	}

	ZKDocument* ProjectDocumentService::newProject(const QString& name)
	{
		return newDocument(name);
	}

	bool ProjectDocumentService::closeCurrentProject()
	{
		return closeCurrentDocument();
	}

	bool ProjectDocumentService::saveProjectSnapshotJson(const QString& filePath, QString* errorMessage) const
	{
		const ZKDocument* doc = currentDocument();
		if (!doc) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("无当前工程可保存");
			}
			return false;
		}

		QJsonObject root;
		root[QStringLiteral("schema")] = QStringLiteral("zcloud.mvp.project.v1");
		root[QStringLiteral("id")] = doc->id();
		root[QStringLiteral("name")] = doc->name();
		root[QStringLiteral("dirty")] = doc->isDirty();

		QFile file(filePath);
		if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("无法写入文件: %1").arg(filePath);
			}
			return false;
		}

		const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
		if (file.write(data) != data.size()) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("写入不完整: %1").arg(filePath);
			}
			return false;
		}

		zkLog(QStringLiteral("project snapshot saved: %1").arg(filePath), QStringLiteral("M3"), QtInfoMsg, true);
		return true;
	}

	bool ProjectDocumentService::loadProjectSnapshotJson(const QString& filePath, QString* errorMessage)
	{
		QFile file(filePath);
		if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("无法读取: %1").arg(filePath);
			}
			return false;
		}

		QJsonParseError parseErr{};
		const QJsonDocument jd = QJsonDocument::fromJson(file.readAll(), &parseErr);
		if (parseErr.error != QJsonParseError::NoError || !jd.isObject()) {
			if (errorMessage) {
				*errorMessage = QStringLiteral("JSON 解析失败: %1").arg(parseErr.errorString());
			}
			return false;
		}

		const QJsonObject root = jd.object();
		const QString name = root.value(QStringLiteral("name")).toString(QStringLiteral("已恢复工程"));
		newProject(name);
		if (ZKDocument* doc = currentDocument()) {
			const bool dirty = root.value(QStringLiteral("dirty")).toBool(false);
			doc->setDirty(dirty);
		}

		zkLog(QStringLiteral("project snapshot loaded: %1").arg(filePath), QStringLiteral("M3"), QtInfoMsg, true);
		return true;
	}
}
