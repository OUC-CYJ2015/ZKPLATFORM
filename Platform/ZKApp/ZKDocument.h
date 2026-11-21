#pragma once

#include <QObject>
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

	signals:
		void changed();

	private:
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

	signals:
		void documentCreated(ZKApp::ZKDocument* doc);
		void documentActivated(ZKApp::ZKDocument* doc);
		void documentClosing(ZKApp::ZKDocument* doc);
		void documentClosed(const QString& id);

	private:
		ZKDocument* m_document;
		int m_nextId;
	};
}