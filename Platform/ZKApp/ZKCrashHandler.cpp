#include "stdafx.h"
#include "ZKApp.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>

#include <atomic>
#include <cstdio>
#include <exception>

#ifdef _WIN32
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#else
#  include <csignal>
#  include <unistd.h>
#endif

namespace ZKApp
{
	namespace
	{
		QMutex g_handlerMutex;
		std::atomic<bool> g_handlersInstalled{ false };
		std::atomic<bool> g_inCrashHandler{ false };
		QString g_appLogPath;
		QString g_crashLogPath;
		QByteArray g_appLogPathUtf8;
		QByteArray g_crashLogPathUtf8;

		constexpr const char* kTagException = "Exception";
		constexpr const char* kTagCrash = "Crash";
		constexpr const char* kTagQt = "Qt";

		void refreshLogPaths()
		{
			QString baseDir;
			if (QCoreApplication::instance()) {
				baseDir = QCoreApplication::applicationDirPath();
			}
#ifdef _WIN32
			else {
				wchar_t exePath[MAX_PATH] = {};
				const DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
				if (len > 0 && len < MAX_PATH) {
					baseDir = QFileInfo(QString::fromWCharArray(exePath)).absolutePath();
				}
			}
#endif
			if (baseDir.isEmpty()) {
				baseDir = QDir::currentPath();
			}
			g_appLogPath = QDir(baseDir).filePath(QStringLiteral("zcloud_mvp.log"));
			g_crashLogPath = QDir(baseDir).filePath(QStringLiteral("zcloud_mvp_crash.log"));
			g_appLogPathUtf8 = g_appLogPath.toUtf8();
			g_crashLogPathUtf8 = g_crashLogPath.toUtf8();
		}

		QString formatStamp()
		{
			return QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"));
		}

		// 崩溃路径中仅使用 C 运行时写文件，避免 Qt 堆分配。
		bool appendUtf8LineCrashSafe(const QByteArray& filePathUtf8, const QByteArray& lineUtf8)
		{
			if (filePathUtf8.isEmpty() || lineUtf8.isEmpty()) {
				return false;
			}
#ifdef _WIN32
			HANDLE h = CreateFileA(
				filePathUtf8.constData(),
				FILE_APPEND_DATA,
				FILE_SHARE_READ | FILE_SHARE_WRITE,
				nullptr,
				OPEN_ALWAYS,
				FILE_ATTRIBUTE_NORMAL,
				nullptr);
			if (h == INVALID_HANDLE_VALUE) {
				return false;
			}
			DWORD written = 0;
			const BOOL ok = WriteFile(h, lineUtf8.constData(), static_cast<DWORD>(lineUtf8.size()), &written, nullptr);
			CloseHandle(h);
			return ok == TRUE;
#else
			FILE* fp = fopen(filePathUtf8.constData(), "ab");
			if (!fp) {
				return false;
			}
			const size_t n = fwrite(lineUtf8.constData(), 1, static_cast<size_t>(lineUtf8.size()), fp);
			fclose(fp);
			return n == static_cast<size_t>(lineUtf8.size());
#endif
		}

		void writeCrashLogLine(const char* level, const char* tag, const QByteArray& messageUtf8)
		{
			if (g_inCrashHandler.load()) {
				return;
			}
			g_inCrashHandler.store(true);

			const QByteArray stamp = formatStamp().toUtf8();
			QByteArray line;
			line.reserve(stamp.size() + messageUtf8.size() + 64);
			line.append('[').append(stamp).append("][").append(level).append("][").append(tag).append("] ");
			line.append(messageUtf8);
			if (!line.endsWith('\n')) {
				line.append('\n');
			}

			if (!g_crashLogPathUtf8.isEmpty()) {
				appendUtf8LineCrashSafe(g_crashLogPathUtf8, line);
			}
			if (!g_appLogPathUtf8.isEmpty()) {
				appendUtf8LineCrashSafe(g_appLogPathUtf8, line);
			}

			g_inCrashHandler.store(false);
		}

#ifdef _WIN32
		const char* exceptionCodeName(DWORD code)
		{
			switch (code) {
			case EXCEPTION_ACCESS_VIOLATION: return "ACCESS_VIOLATION";
			case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: return "ARRAY_BOUNDS_EXCEEDED";
			case EXCEPTION_BREAKPOINT: return "BREAKPOINT";
			case EXCEPTION_DATATYPE_MISALIGNMENT: return "DATATYPE_MISALIGNMENT";
			case EXCEPTION_FLT_DENORMAL_OPERAND: return "FLT_DENORMAL_OPERAND";
			case EXCEPTION_FLT_DIVIDE_BY_ZERO: return "FLT_DIVIDE_BY_ZERO";
			case EXCEPTION_FLT_INEXACT_RESULT: return "FLT_INEXACT_RESULT";
			case EXCEPTION_FLT_INVALID_OPERATION: return "FLT_INVALID_OPERATION";
			case EXCEPTION_FLT_OVERFLOW: return "FLT_OVERFLOW";
			case EXCEPTION_FLT_STACK_CHECK: return "FLT_STACK_CHECK";
			case EXCEPTION_FLT_UNDERFLOW: return "FLT_UNDERFLOW";
			case EXCEPTION_ILLEGAL_INSTRUCTION: return "ILLEGAL_INSTRUCTION";
			case EXCEPTION_IN_PAGE_ERROR: return "IN_PAGE_ERROR";
			case EXCEPTION_INT_DIVIDE_BY_ZERO: return "INT_DIVIDE_BY_ZERO";
			case EXCEPTION_INT_OVERFLOW: return "INT_OVERFLOW";
			case EXCEPTION_INVALID_DISPOSITION: return "INVALID_DISPOSITION";
			case EXCEPTION_NONCONTINUABLE_EXCEPTION: return "NONCONTINUABLE_EXCEPTION";
			case EXCEPTION_PRIV_INSTRUCTION: return "PRIV_INSTRUCTION";
			case EXCEPTION_SINGLE_STEP: return "SINGLE_STEP";
			case EXCEPTION_STACK_OVERFLOW: return "STACK_OVERFLOW";
			default: return "UNKNOWN";
			}
		}

		void appendAccessViolationDetails(EXCEPTION_POINTERS* info, QByteArray& out)
		{
			if (!info || !info->ExceptionRecord) {
				return;
			}
			if (info->ExceptionRecord->ExceptionCode != EXCEPTION_ACCESS_VIOLATION) {
				return;
			}
			if (info->ExceptionRecord->NumberParameters < 2) {
				return;
			}
			const auto op = info->ExceptionRecord->ExceptionInformation[0];
			const auto addr = info->ExceptionRecord->ExceptionInformation[1];
			out.append(" kind=");
			out.append(op == 0 ? "read" : (op == 1 ? "write" : "dep"));
			out.append(" at=0x");
			out.append(QByteArray::number(static_cast<qulonglong>(addr), 16));
		}

		void appendStackBacktrace(QByteArray& out)
		{
			void* frames[48] = {};
			const USHORT count = CaptureStackBackTrace(0, static_cast<DWORD>(sizeof(frames) / sizeof(frames[0])), frames, nullptr);
			if (count == 0) {
				return;
			}
			out.append(" backtrace=");
			for (USHORT i = 0; i < count; ++i) {
				if (i > 0) {
					out.append(';');
				}
				out.append("0x");
				out.append(QByteArray::number(reinterpret_cast<qulonglong>(frames[i]), 16));
			}
		}

		void logWindowsException(EXCEPTION_POINTERS* info)
		{
			refreshLogPaths();

			QByteArray msg("unhandled native exception");
			if (info && info->ExceptionRecord) {
				const DWORD code = info->ExceptionRecord->ExceptionCode;
				msg.append(" code=0x");
				msg.append(QByteArray::number(code, 16));
				msg.append(" (");
				msg.append(exceptionCodeName(code));
				msg.append(')');
				msg.append(" address=0x");
				msg.append(QByteArray::number(reinterpret_cast<qulonglong>(info->ExceptionRecord->ExceptionAddress), 16));
				appendAccessViolationDetails(info, msg);
			}
			appendStackBacktrace(msg);
			writeCrashLogLine("FATAL", kTagCrash, msg);
		}

		LONG WINAPI unhandledExceptionFilter(EXCEPTION_POINTERS* info)
		{
			logWindowsException(info);
			return EXCEPTION_EXECUTE_HANDLER;
		}
#endif

		void onTerminate()
		{
			const char* what = "unknown";
			try {
				const std::exception_ptr ptr = std::current_exception();
				if (ptr) {
					std::rethrow_exception(ptr);
				}
			}
			catch (const std::exception& e) {
				what = e.what();
			}
			catch (...) {
				what = "non-std exception";
			}

			refreshLogPaths();
			QByteArray msg("uncaught C++ exception (std::terminate): ");
			msg.append(what ? what : "");
			writeCrashLogLine("FATAL", kTagCrash, msg);

			if (QCoreApplication::instance() && !g_inCrashHandler.load()) {
				zkLog(QString::fromUtf8(msg), QString::fromUtf8(kTagCrash), QtFatalMsg, true);
			}
			std::abort();
		}

#ifndef _WIN32
		void onFatalSignal(int sig)
		{
			refreshLogPaths();
			QByteArray msg("fatal signal ");
			msg.append(QByteArray::number(sig));
			writeCrashLogLine("FATAL", kTagCrash, msg);
			::_exit(128 + sig);
		}
#endif

		void qtMessageHandler(QtMsgType type, const QMessageLogContext& context, const QString& msg)
		{
			if (type == QtDebugMsg) {
				return;
			}

			QString tag = QString::fromUtf8(kTagQt);
			if (context.category && *context.category) {
				tag += QLatin1Char('/');
				tag += QString::fromUtf8(context.category);
			}

			const QtMsgType logType = (type == QtFatalMsg) ? QtFatalMsg : (type == QtCriticalMsg ? QtCriticalMsg : type);
			// output=false 避免 qInfo 再次进入本 handler
			zkLog(msg, tag, logType, false);

			if (type == QtFatalMsg) {
				refreshLogPaths();
				const QByteArray crashLine = QStringLiteral("Qt fatal: %1").arg(msg).toUtf8();
				writeCrashLogLine("FATAL", kTagCrash, crashLine);
			}
		}
	}

	void zkLogException(const QString& message, const QString& context)
	{
		QString line = message;
		if (!context.isEmpty()) {
			line = QStringLiteral("[%1] %2").arg(context, message);
		}
		zkLog(line, QString::fromUtf8(kTagException), QtCriticalMsg, true);
	}

	void zkInstallExceptionHandlers()
	{
		QMutexLocker locker(&g_handlerMutex);
		if (g_handlersInstalled.exchange(true)) {
			return;
		}

		refreshLogPaths();
		zkLog(QStringLiteral("exception/crash handlers installed (crash log: %1)")
				  .arg(QFileInfo(g_crashLogPath).fileName()),
			QStringLiteral("Startup"),
			QtInfoMsg,
			true);

		std::set_terminate(onTerminate);

#ifdef _WIN32
		SetUnhandledExceptionFilter(unhandledExceptionFilter);
#else
		std::signal(SIGSEGV, onFatalSignal);
		std::signal(SIGABRT, onFatalSignal);
		std::signal(SIGFPE, onFatalSignal);
		std::signal(SIGILL, onFatalSignal);
#endif

		qInstallMessageHandler(qtMessageHandler);
	}
}
