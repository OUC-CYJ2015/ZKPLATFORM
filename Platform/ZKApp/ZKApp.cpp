#include "stdafx.h"
#include "ZKApp.h"
#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>

namespace ZKApp
{
	namespace
	{
		QString g_lastError;
		QString g_lastCommandId;
		QString g_lastTransactionName;
		QStringList g_commandHistory;
		bool g_commandRunning = false;
		bool g_logRunnable = true;
		QMutex g_stateMutex;

		// 与 Doc/M4_运维日志规范.md 一致：单文件上限后轮转 zcloud_mvp.log -> .log.1
		const qint64 kLogMaxBytes = 5 * 1024 * 1024;

		QString logFilePath()
		{
			return QCoreApplication::applicationDirPath() + "/zcloud_mvp.log";
		}

		void maybeRotateLogFile()
		{
			const QString path = logFilePath();
			QFileInfo fi(path);
			if (!fi.exists() || fi.size() < kLogMaxBytes) {
				return;
			}
			const QString old1 = path + QStringLiteral(".1");
			QFile::remove(old1);
			QFile::rename(path, old1);
		}

		void appendFileLog(const QString& line)
		{
			maybeRotateLogFile();
			QFile file(logFilePath());
			if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
				return;
			}
			QTextStream stream(&file);
			stream << line << '\n';
		}

		void writeLog(QtMsgType type, const QString& tag, const QString& msg, bool output)
		{
			const QString level = [type]() -> QString {
				switch (type) {
				case QtDebugMsg: return "DEBUG";
				case QtInfoMsg: return "INFO";
				case QtWarningMsg: return "WARN";
				case QtCriticalMsg: return "ERROR";
				case QtFatalMsg: return "FATAL";
				default: return "INFO";
				}
			}();

			const QString stamp = QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm:ss.zzz");
			const QString line = QString("[%1][%2][%3] %4").arg(stamp, level, tag.isEmpty() ? "ZKApp" : tag, msg);

			appendFileLog(line);
			if (g_logRunnable && output) {
				qInfo().noquote() << line;
			}
		}

		QMessageBox::StandardButton showMessage(
			QMessageBox::Icon icon,
			QMessageBox::StandardButtons buttons,
			const QString& title,
			const QString& text,
			QWidget* parent)
		{
			QMessageBox box(icon, title.isEmpty() ? QStringLiteral("zCloud") : title, text, buttons, parent);
			return static_cast<QMessageBox::StandardButton>(box.exec());
		}
	}

	void zkRunCmd(const QString& cmdName)
	{
		QMutexLocker locker(&g_stateMutex);
		g_commandRunning = true;
		g_lastCommandId = cmdName.trimmed();
		g_commandHistory.append(g_lastCommandId);
		writeLog(QtInfoMsg, "Command", QStringLiteral("run command: %1").arg(g_lastCommandId), true);
		g_commandRunning = false;
	}

	void zkRunCmd(Command* pCmd)
	{
		QMutexLocker locker(&g_stateMutex);
		g_commandRunning = (pCmd != nullptr);
		g_lastCommandId = pCmd ? QStringLiteral("<Command*>") : QStringLiteral("<null>");
		writeLog(QtInfoMsg, "Command", QStringLiteral("run command pointer: %1").arg(g_lastCommandId), true);
		g_commandRunning = false;
	}

	void zkStopCmd()
	{
		QMutexLocker locker(&g_stateMutex);
		g_commandRunning = false;
		writeLog(QtInfoMsg, "Command", QStringLiteral("stop command"), true);
	}

	bool zkCmdIsRun()
	{
		QMutexLocker locker(&g_stateMutex);
		return g_commandRunning;
	}

	void zkOpenTx(QString txName)
	{
		QMutexLocker locker(&g_stateMutex);
		g_lastTransactionName = txName.trimmed();
		writeLog(QtInfoMsg, "Transaction", QStringLiteral("open tx: %1").arg(g_lastTransactionName), true);
	}

	void zkRollbackTx(bool freshUi)
	{
		Q_UNUSED(freshUi);
		QMutexLocker locker(&g_stateMutex);
		writeLog(QtWarningMsg, "Transaction", QStringLiteral("rollback tx: %1").arg(g_lastTransactionName), true);
		g_lastTransactionName.clear();
	}

	void zkCommitTx(bool freshUi)
	{
		Q_UNUSED(freshUi);
		QMutexLocker locker(&g_stateMutex);
		writeLog(QtInfoMsg, "Transaction", QStringLiteral("commit tx: %1").arg(g_lastTransactionName), true);
		g_lastTransactionName.clear();
	}

	bool zkGetObject(const QStringList& prompts, Selections& sels, int nSels, bool selectAsm)
	{
		Q_UNUSED(sels);
		Q_UNUSED(selectAsm);

		if (nSels <= 0) {
			g_lastError = QStringLiteral("nSels must be greater than 0");
			writeLog(QtWarningMsg, "Selection", g_lastError, true);
			return false;
		}

		writeLog(QtInfoMsg, "Selection", QStringLiteral("selection requested: prompts=%1 nSels=%2")
			.arg(prompts.size()).arg(nSels), true);
		return false;
	}

	void zkStartProgress()
	{
		writeLog(QtInfoMsg, "Progress", QStringLiteral("progress start"), true);
	}

	void zkUpdateProgress(int i, int total, QString txt)
	{
		writeLog(QtInfoMsg, "Progress", QStringLiteral("progress %1/%2 %3").arg(i).arg(total).arg(txt), true);
	}

	void zkEndProgress()
	{
		writeLog(QtInfoMsg, "Progress", QStringLiteral("progress end"), true);
	}

	void zkSetStatusBar(const QString& prompt)
	{
		writeLog(QtInfoMsg, "Status", prompt, true);
	}

	QMessageBox::StandardButton ZKWarning(const QString& prompt, QString title, QWidget* parent, QString btn1_text)
	{
		QMessageBox box(QMessageBox::Warning, title.isEmpty() ? QStringLiteral("警告") : title, prompt, QMessageBox::Ok, parent);
		box.addButton(btn1_text, QMessageBox::AcceptRole);
		return static_cast<QMessageBox::StandardButton>(box.exec());
	}

	QMessageBox::StandardButton ZKWarning(const char* prompt, QString title, QWidget* parent, QString btn1_text)
	{
		return ZKWarning(QString::fromUtf8(prompt ? prompt : ""), title, parent, btn1_text);
	}

	QMessageBox::StandardButton warning(const QString& prompt, QString title, QWidget* parent, QString btn1_text)
	{
		return ZKWarning(prompt, title, parent, btn1_text);
	}

	QMessageBox::StandardButton question(const QString& prompt, QString title, QWidget* parent, QString btn1_text, QString btn2_text)
	{
		QMessageBox box(QMessageBox::Question, title.isEmpty() ? QStringLiteral("确认") : title, prompt, QMessageBox::Ok | QMessageBox::Cancel, parent);
		box.addButton(btn1_text, QMessageBox::AcceptRole);
		box.addButton(btn2_text, QMessageBox::RejectRole);
		return static_cast<QMessageBox::StandardButton>(box.exec());
	}

	QMessageBox::StandardButton question1(const QString& prompt, QString title, QWidget* parent, QString btn1_text, QString btn2_text)
	{
		QMessageBox box(QMessageBox::Question, title.isEmpty() ? QStringLiteral("确认") : title, prompt, QMessageBox::Yes | QMessageBox::No, parent);
		box.addButton(btn1_text, QMessageBox::YesRole);
		box.addButton(btn2_text, QMessageBox::NoRole);
		return static_cast<QMessageBox::StandardButton>(box.exec());
	}

	QMessageBox::StandardButton question2(const QString& prompt, QString title, QWidget* parent, QString btn1_text, QString btn2_text, QString btn3_text)
	{
		QMessageBox box(QMessageBox::Question, title.isEmpty() ? QStringLiteral("确认") : title, prompt, QMessageBox::NoButton, parent);
		QAbstractButton* yesButton = box.addButton(btn1_text, QMessageBox::YesRole);
		QAbstractButton* noButton = box.addButton(btn2_text, QMessageBox::NoRole);
		QAbstractButton* cancelButton = box.addButton(btn3_text, QMessageBox::RejectRole);
		box.exec();
		if (box.clickedButton() == yesButton) return QMessageBox::Yes;
		if (box.clickedButton() == noButton) return QMessageBox::No;
		if (box.clickedButton() == cancelButton) return QMessageBox::Cancel;
		return QMessageBox::Cancel;
	}

	QMessageBox::StandardButton information(const QString& prompt, QString title, QWidget* parent, QString btn1_text)
	{
		QMessageBox box(QMessageBox::Information, title.isEmpty() ? QStringLiteral("提示") : title, prompt, QMessageBox::NoButton, parent);
		box.addButton(btn1_text, QMessageBox::AcceptRole);
		box.exec();
		return QMessageBox::Ok;
	}

	void tooltip(const QString& prompt, QString title, QWidget* parent, int stay_ms, int fade_ms)
	{
		Q_UNUSED(parent);
		Q_UNUSED(stay_ms);
		Q_UNUSED(fade_ms);
		writeLog(QtInfoMsg, title.isEmpty() ? QStringLiteral("Tooltip") : title, prompt, true);
	}

	void zkLog(const QString& msg, QString tag, QtMsgType type, bool output)
	{
		writeLog(type, tag, msg, output);
	}

	void zkLog(const wchar_t* msg, QString tag, QtMsgType type, bool output)
	{
		writeLog(type, tag, QString::fromWCharArray(msg), output);
	}

	void zkLog(const char* msg, QString tag, QtMsgType type, bool output)
	{
		writeLog(type, tag, QString::fromUtf8(msg), output);
	}

	QString zkLastError()
	{
		QMutexLocker locker(&g_stateMutex);
		return g_lastError;
	}

	void setLogRunnable(bool runnable)
	{
		QMutexLocker locker(&g_stateMutex);
		g_logRunnable = runnable;
	}

	void zkRefreshTree()
	{
		writeLog(QtInfoMsg, "UI", QStringLiteral("refresh tree"), true);
	}

	void zkRefreshProp()
	{
		writeLog(QtInfoMsg, "UI", QStringLiteral("refresh property"), true);
	}

	void zkRefreshUI(QString dockname)
	{
		writeLog(QtInfoMsg, "UI", QStringLiteral("refresh ui: %1").arg(dockname), true);
	}

	void zkRecordCmd(const QString& cmdName)
	{
		QMutexLocker locker(&g_stateMutex);
		g_commandHistory.append(cmdName);
	}

	void zkRecordCmd(const QString& cmdName, int ProductId, int CommandId)
	{
		QMutexLocker locker(&g_stateMutex);
		g_commandHistory.append(QStringLiteral("%1#%2#%3").arg(cmdName).arg(ProductId).arg(CommandId));
	}

	QString trs(const char* s)
	{
		return QString::fromUtf8(s);
	}

	QString trs(const QString& s)
	{
		return s;
	}

	void trui(const QWidget* p)
	{
		Q_UNUSED(p);
	}

	QString ifcs(const char* s)
	{
		return QString::fromUtf8(s);
	}

	QString ifcs(const QString& s)
	{
		return s;
	}
}
