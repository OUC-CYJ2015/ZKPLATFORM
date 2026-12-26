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
		emit sceneChanged();
		emit changed();
	}

	bool ZKDocument::applyScene(const ProjectScene& next, QString* error)
	{
		if (!next.valid(error)) return false;
		const ProjectScene copy = next;
		if (m_saved > m_cursor) m_saved = -1;
		m_history.resize(m_cursor+1);
		m_history.append(copy);
		++m_cursor;
		if (m_history.size() > 101) {
			m_history.removeFirst();
			--m_cursor;
			if (m_saved >= 0) --m_saved;
		}
		notifyScene();
		return true;
	}

	bool ZKDocument::undo()
	{
		if (!canUndo()) return false;
		--m_cursor;
		notifyScene();
		return true;
	}

	bool ZKDocument::redo()
	{
		if (!canRedo()) return false;
		++m_cursor;
		notifyScene();
		return true;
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

	ZKDocument* DocumentManager::replaceDocument(const QString& name, const QString& projectId,
	                                             const QString& path, const ProjectScene& scene)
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
		m_document->m_history[0] = scene;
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