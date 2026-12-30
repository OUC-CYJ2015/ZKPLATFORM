#include "stdafx.h"
#include "ZKDocument.h"
namespace ZKApp
{
	ZKDocument::ZKDocument(const QString& id, const QString& name, QObject* parent)
		: QObject(parent)
		, m_id(id)
		, m_name(name)
		, m_dirty(false)
	{
	}

	ZKDocument::~ZKDocument()
	{
	}

	QString ZKDocument::id() const
	{
		return m_id;
	}

	QString ZKDocument::name() const
	{
		return m_name;
	}

	void ZKDocument::setName(const QString& name)
	{
		if (m_name == name) {
			return;
		}
		m_name = name;
		m_dirty = true;
		emit changed();
	}

	bool ZKDocument::isDirty() const
	{
		return m_dirty || m_saved != m_cursor;
	}

	void ZKDocument::setDirty(bool dirty)
	{
		if (m_dirty == dirty && (dirty || m_saved == m_cursor)) {
			return;
		}
		m_dirty = dirty;
		if (!dirty) m_saved = m_cursor;
		emit changed();
	}

	void ZKDocument::notifyScene()
	{
        if (!m_storageRevision.isEmpty()) {
            m_storageChanges.unite(m_change.added);
            m_storageChanges.unite(m_change.modified);
            m_storageChanges.unite(m_change.removed);
        }
		emit sceneChanged();
		emit changed();
	}

	DocumentManager::DocumentManager(QObject* parent)
		: QObject(parent)
		, m_document(nullptr)
		, m_nextId(1)
	{
	}

	DocumentManager::~DocumentManager()
	{
		delete m_document;
		m_document = nullptr;
	}

	ZKDocument* DocumentManager::newDocument(const QString& name)
	{
		return replaceDocument(name, {}, {}, {});
	}

	void DocumentManager::setActivePluginSchemas(const QHash<QString,int>& schemas)
	{
		m_activeSchemas = schemas;
		if (m_document) m_document->m_activeSchemas = schemas;
	}

	ZKDocument* DocumentManager::replaceDocument(const QString& name, const QString& projectId,
	                                             const QString& path, const ProjectScene& scene, const QString& revision)
	{
		const QString docId = QStringLiteral("doc_%1").arg(m_nextId++);
		if (m_document) {
			emit documentClosing(m_document);
			const QString oldId = m_document->id();
			delete m_document;
			m_document = nullptr;
			emit documentClosed(oldId);
		}

		m_document = new ZKDocument(docId, name, this);
		if (!projectId.isEmpty()) m_document->m_projectId = projectId;
		m_document->m_filePath = path;
		m_document->m_storageRevision = revision;
		m_document->m_scene = scene;
		m_document->m_activeSchemas = m_activeSchemas;
		for (const auto& o : scene.objects)
			if (!o.parentId.isEmpty()) m_document->m_children[o.parentId].insert(o.id);
		emit documentCreated(m_document);
		emit documentActivated(m_document);
		return m_document;
	}

	bool DocumentManager::activateDocument(const QString& id)
	{
		if (!m_document) {
			return false;
		}
		if (!id.isEmpty() && m_document->id() != id) {
			return false;
		}
		emit documentActivated(m_document);
		return true;
	}

	bool DocumentManager::closeDocument(const QString& id)
	{
		if (!m_document) {
			return false;
		}
		if (!id.isEmpty() && m_document->id() != id) {
			// 单文档模式下不接受关闭非当前文档
			return false;
		}
		return closeCurrentDocument();
	}

	bool DocumentManager::closeCurrentDocument()
	{
		if (!m_document) {
			return false;
		}
		emit documentClosing(m_document);
		const QString closedId = m_document->id();
		delete m_document;
		m_document = nullptr;
		emit documentClosed(closedId);
		emit documentActivated(nullptr);
		return true;
	}

	ZKDocument* DocumentManager::currentDocument() const
	{
		return m_document;
	}

	bool DocumentManager::hasDocument() const
	{
		return m_document != nullptr;
	}
}