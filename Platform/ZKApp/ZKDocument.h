#pragma once

#include <QObject>
#include <optional>
#include "ProjectEdit.h"
#include <QString>
#include <zkapp_global.h>

namespace ZKApp
{
	class ZKAPP_EXPORT ZKDocument : public QObject
	{
		Q_OBJECT

	public:
		explicit ZKDocument(const QString& id, const QString& name, QObject* parent = nullptr);
		~ZKDocument() override;

		QString id() const;
		QString name() const;
		void setName(const QString& name);
		bool isDirty() const;
		void setDirty(bool dirty);
		QString projectId() const { return m_projectId; }
		QString filePath() const { return m_filePath; }
		const ProjectScene& scene() const { return m_scene; }
		bool applyScene(const ProjectScene& next, QString* error = nullptr);
		bool commit(const ProjectEdit& edit, QString* error = nullptr);
		qint64 historyBytes() const { return m_bytes; }
		void setHistoryBudget(qint64 bytes);
		void clearHistory();
		bool updateObject(const ProjectObject& object);
        bool canModifyObject(const QString& id) const;
		const SceneChange& lastChange() const { return m_change; }
		bool canUndo() const { return m_cursor > 0 && permits(m_history.at(m_cursor-1)); }
		bool canRedo() const { return m_cursor < m_history.size() && permits(m_history.at(m_cursor)); }
		bool undo();
		bool redo();

	signals:
		void changed();
		void sceneChanged();

	private:
		friend class ProjectDocumentService;
		friend class DocumentManager;
		// Only touched objects are stored. Metadata is complete in both directions.
		struct Delta {
			ProjectScene before, after;
			qint64 bytes = 0;
		};
		void writeObject(const QString& id, const ProjectObject* value);
		void replay(const ProjectScene& from, const ProjectScene& to);
		bool permits(const Delta& delta, QString* error = nullptr) const;
		std::optional<QHash<QString,int>> m_activeSchemas;
		void record(Delta delta);
		void trimHistory();
		ProjectScene m_scene;
		QHash<QString,QSet<QString>> m_children;
		SceneChange m_change;
		qint64 m_bytes = 0, m_budget = 128LL*1024*1024;
		void notifyScene();
		QString m_projectId = QUuid::createUuid().toString(QUuid::WithoutBraces);
		QString m_filePath;
        QString m_storageRevision;
        QSet<QString> m_storageChanges;
		QVector<Delta> m_history;
		int m_cursor = 0, m_saved = 0;
		QString m_id;
		QString m_name;
		bool m_dirty;
	};

	class ZKAPP_EXPORT DocumentManager : public QObject
	{
		Q_OBJECT

	public:
		explicit DocumentManager(QObject* parent = nullptr);
		~DocumentManager() override;

		// 单文档模式：创建或重置当前工程
		ZKDocument* newDocument(const QString& name = QStringLiteral("空白工程"));
		// 兼容旧调用：单文档模式下激活当前文档即可
		bool activateDocument(const QString& id);
		// 兼容旧调用：传入 id 时仅允许关闭当前文档
		bool closeDocument(const QString& id);
		bool closeCurrentDocument();
		ZKDocument* currentDocument() const;
		bool hasDocument() const;
		// An empty map protects every owner. Offline document tools may omit a runtime.
		void setActivePluginSchemas(const QHash<QString,int>& schemas);

	signals:
		void documentCreated(ZKApp::ZKDocument* doc);
		void documentActivated(ZKApp::ZKDocument* doc);
		void documentClosing(ZKApp::ZKDocument* doc);
		void documentClosed(const QString& id);

	protected:
		ZKDocument* replaceDocument(const QString& name, const QString& projectId,
		                           const QString& path, const ProjectScene& scene, const QString& revision = {});
	private:
		std::optional<QHash<QString,int>> m_activeSchemas;
		ZKDocument* m_document;
		int m_nextId;
	};
}