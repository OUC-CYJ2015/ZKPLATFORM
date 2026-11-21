#pragma once

#include "ZKDocument.h"
#include "zkapp_global.h"

namespace ZKApp
{
	/** MVP 单文档工程上下文（内存态 + 可选 JSON 占位快照）。 */
	class ZKAPP_EXPORT ProjectDocumentService : public DocumentManager
	{
	public:
		explicit ProjectDocumentService(QObject* parent = nullptr);

		ZKDocument* newProject(const QString& name = QStringLiteral("空白工程"));
		bool closeCurrentProject();
		ZKDocument* currentProject() const { return currentDocument(); }
		bool hasActiveProject() const { return hasDocument(); }

		/** 非正式格式：写入 id/name/dirty 等元数据，供 MVP 占位验收。 */
		bool saveProjectSnapshotJson(const QString& filePath, QString* errorMessage = nullptr) const;
		bool loadProjectSnapshotJson(const QString& filePath, QString* errorMessage = nullptr);
	};
}
