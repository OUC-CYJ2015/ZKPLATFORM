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
		emit changed();
	}

	bool ZKDocument::isDirty() const
	{
		return m_dirty;
	}

	void ZKDocument::setDirty(bool dirty)
	{
		if (m_dirty == dirty) {
			return;
		}
		m_dirty = dirty;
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
		const QString docId = QStringLiteral("doc_%1").arg(m_nextId++);
		if (m_document) {
			emit documentClosing(m_document);
			const QString oldId = m_document->id();
			delete m_document;
			m_document = nullptr;
			emit documentClosed(oldId);
		}

		m_document = new ZKDocument(docId, name, this);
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