#pragma once

#include "ZKDocument.h"
#include "zkapp_global.h"

namespace ZKApp
{
    enum class ProjectFormat { Automatic, JsonV1, IndexedV2 };

    // An empty revision and cursor start a new snapshot. Reuse the page
    // for subsequent reads. Partial pages are not editable documents.
    struct ProjectPage {
        QString revision, cursor, projectId, name;
        qint64 total = 0;
        bool more = false;
        ProjectScene scene;
    };

	/** 单文档工程上下文。调用方负责替换前确认未保存的修改。 */
	class ZKAPP_EXPORT ProjectDocumentService : public DocumentManager
	{
	public:
		explicit ProjectDocumentService(QObject* parent = nullptr);

		ZKDocument* newProject(const QString& name = QStringLiteral("空白工程"));
		bool closeCurrentProject();
		bool saveProject(const QString& path, QString* error = nullptr);
        bool saveProjectAs(const QString& path, ProjectFormat format, QString* error = nullptr);
        bool readProjectPage(const QString& path, ProjectPage& page, int limit, QString* error = nullptr) const;
        qint64 lastStoredObjects() const { return m_stored; }
		bool openProject(const QString& path, QString* error = nullptr);
		ZKDocument* currentProject() const { return currentDocument(); }
		bool hasActiveProject() const { return hasDocument(); }

		/** 非正式格式：写入 id/name/dirty 等元数据，供 MVP 占位验收。 */
		bool saveProjectSnapshotJson(const QString& filePath, QString* errorMessage = nullptr) const;
		bool loadProjectSnapshotJson(const QString& filePath, QString* errorMessage = nullptr);
    private:
        qint64 m_stored = 0;
	};
}
