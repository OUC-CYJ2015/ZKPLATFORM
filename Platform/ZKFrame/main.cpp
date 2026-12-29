#include <QApplication>
#include <QFile>
#include <QSettings>
#include <QUuid>
#include "zkapp_global.h"
#include "zkgui_global.h"
#include "zkres_global.h"
#include "ZKRes.h"
#include "ZKApp.h"
#include "ZKApplication.h"
#include "CommandBuiltin.h"
#include "ZKSettingService.h"
#include "ZKGui.h"
#include "FramePluginSession.h"
#include "ZKRender.h"
#include "IShaderService.h"
#include "ZKI18n.h"

#include <ZKRibbonBar.h>
#include <QCoreApplication>
#include <QMessageBox>
#include <QDateTime>
#include <QFileInfo>
#include <QDir>
#include <QIcon>
#include <memory>

// 1=在 Debug 下默认打开；若要在 Release 里测，在工程里定义 ZKLOUD_STARTUP_TIMING=1
#ifndef ZKLOUD_STARTUP_TIMING
#  if defined(NDEBUG)
#    define ZKLOUD_STARTUP_TIMING 0
#  else
#    define ZKLOUD_STARTUP_TIMING 1
#  endif
#endif

#if ZKLOUD_STARTUP_TIMING
#  include <QDebug>
#  include <chrono>
namespace
{

struct StartupTimer
{
	using clock = std::chrono::steady_clock;
	clock::time_point t0;
	clock::time_point last;
	int step{0};
	StartupTimer()
		: t0(clock::now())
		, last(t0)
	{
		qInfo() << QStringLiteral("[Startup] 自 main 入口起计时，不含 main 前 CRT/依赖 DLL 加载");
	}

	void checkpoint(const char* name)
	{
		++step;
		const auto now = clock::now();
		const auto sinceStart = std::chrono::duration_cast<std::chrono::milliseconds>(now - t0).count();
		const auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count();
		last = now;
		qInfo().noquote() << QStringLiteral("[Startup] %1. %2  本段 +%3 ms  累计 %4 ms")
								 .arg(step, 2, 10, QChar('0'))
								 .arg(QString::fromUtf8(name))
								 .arg(delta)
								 .arg(sinceStart);
	}
};
} // namespace
#endif

namespace
{
class RunLog
{
public:
    RunLog()
    {
        QDir dir(QDir::homePath()+"/.ZKPlatform/runs");
        if (!dir.mkpath(".")) return;
        const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        file.setFileName(dir.filePath(QStringLiteral("ZKFrame-%1-%2.log")
            .arg(QCoreApplication::applicationPid()).arg(id)));
        if (file.open(QIODevice::WriteOnly | QIODevice::NewOnly)) mark("start");
    }
    void mark(const QByteArray& stage)
    {
        if (!file.isOpen()) return;
        file.write(QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs).toUtf8()+" "+stage+"\n");
        file.flush();
    }
private:
    QFile file;
};
}

static int runFrame(int argc, char* argv[], RunLog& log)
{
	try
	{
#if ZKLOUD_STARTUP_TIMING
		StartupTimer st;
#endif
		ZKRibbonBar::initHighDpi();
		// Qt6 自动高DPI适配（替代所有 SetProcessDpiAwareness）
		QApplication::setAttribute(Qt::AA_DontCreateNativeWidgetSiblings);
#if ZKLOUD_STARTUP_TIMING
		st.checkpoint("initHighDpi 与 setAttribute 之后");
#endif

		QApplication a(argc, argv);
        QObject::connect(&a,&QCoreApplication::aboutToQuit,&a,[&log]{ log.mark("aboutToQuit"); });
		ZKApp::zkInstallExceptionHandlers();
        QSettings display(QStringLiteral("AiRoad"),QStringLiteral("zCloud_V2026"));
        for (auto key : {"ZK_RENDER_GPU","ZK_RENDER_QUALITY"}) {
            auto value = display.value(QStringLiteral("render/")+key).toByteArray();
            if (!value.isEmpty() && !qEnvironmentVariableIsSet(key)) qputenv(key,value);
        }
#if ZKLOUD_STARTUP_TIMING
		st.checkpoint("QApplication 构造完成");
#endif

		ZKRes::initResourceQss();
#if ZKLOUD_STARTUP_TIMING
		st.checkpoint("ZKRes::initResourceQss 之后");
#endif

		ZKApp::ZKApplication appLifecycle;
		if (!appLifecycle.initialize() || !appLifecycle.start()) {
			const QString reason = appLifecycle.lastError().isEmpty()
				? QCoreApplication::translate("ZKFrame", "ZKPlateform 启动失败")
				: appLifecycle.lastError();
			QMessageBox::critical(nullptr,
				QCoreApplication::translate("ZKFrame", "ZKPlateform"),
				reason);
			return -1;
		}

		appLifecycle.registerRuntimeService(QStringLiteral("settings"));
		appLifecycle.registerRuntimeService(QStringLiteral("shader"));

		ZKApp::ZKSettingService settingService;
		QString settingError;
		const bool settingLoaded = settingService.load(&settingError);
		if (!ZKI18n::installTranslators(settingService.currentLanguageStr())) {
			ZKApp::zkLog(QStringLiteral("UI translator load failed, fallback to zh-CN"),
				QStringLiteral("Startup"), QtWarningMsg, true);
			ZKI18n::installTranslators(QStringLiteral("zh-CN"));
		}
		if (!settingLoaded) {
			ZKApp::zkLog(QStringLiteral("settings load failed: %1").arg(settingError), QStringLiteral("Startup"), QtWarningMsg, true);
		}
		settingService.setValue(QStringLiteral("app.lastStartupUtc"), QDateTime::currentDateTimeUtc().toString(Qt::ISODate));
		if (!settingService.save(&settingError)) {
			ZKApp::zkLog(QStringLiteral("settings save failed: %1").arg(settingError), QStringLiteral("Startup"), QtWarningMsg, true);
		}
		appLifecycle.setRuntimeServiceHealthy(QStringLiteral("settings"), settingLoaded);

		std::unique_ptr<IShaderService> shaderService(ZKRender::createShaderService());
		const bool shaderReady = (shaderService != nullptr);
		if (shaderReady) {
			shaderService->registerProfile(QStringLiteral("pbr_default"), QStringLiteral("Default PBR profile"));
			shaderService->registerProfile(QStringLiteral("terrain_default"), QStringLiteral("Default terrain profile"));
			ZKApp::zkLog(QStringLiteral("shader profiles initialized: %1").arg(shaderService->profiles().size()),
				QStringLiteral("Startup"), QtInfoMsg, true);
		}
		appLifecycle.setRuntimeServiceHealthy(QStringLiteral("shader"), shaderReady);

#if ZKLOUD_STARTUP_TIMING
		st.checkpoint("ZKApplication::initialize+start 之后");
#endif

		ZKGui guiFacade;
#if ZKLOUD_STARTUP_TIMING
		st.checkpoint("ZKGui 构造之后");
#endif

		ZKMainWindow* mainWindow = guiFacade.createMainWindow();
#if ZKLOUD_STARTUP_TIMING
		st.checkpoint("createMainWindow (ZKMainWindow) 之后");
#endif

		const QString configuredTitle = settingService.valueString(QStringLiteral("app.windowTitle"), QStringLiteral("zCloud MVP")).trimmed();
		if (!configuredTitle.isEmpty()) {
			mainWindow->setWindowTitle(configuredTitle);
		}

		const QString configuredIconPath = settingService.valueString(QStringLiteral("app.windowIcon")).trimmed();
		if (!configuredIconPath.isEmpty()) {
			QString resolvedIconPath = configuredIconPath;
			if (!resolvedIconPath.startsWith(QStringLiteral(":/"))) {
				const QFileInfo iconInfo(resolvedIconPath);
				if (!iconInfo.isAbsolute()) {
					resolvedIconPath = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath(resolvedIconPath);
				}
			}
			const QIcon icon(resolvedIconPath);
			if (!icon.isNull()) {
				mainWindow->setWindowIcon(icon);
			} else {
				ZKApp::zkLog(QStringLiteral("window icon load failed: %1").arg(resolvedIconPath),
					QStringLiteral("Startup"), QtWarningMsg, true);
			}
		}

		ZKApp::registerBuiltinCommands(mainWindow->commandService(), mainWindow->projectDocumentService());
#if ZK_HAS_AIRROAD_COMMANDS
		AirRoad::registerMvpCommands(mainWindow->commandService(), mainWindow->projectDocumentService());
#else
		ZKApp::zkLog(QStringLiteral("AIRoad command extension not found, frame starts with platform-only commands."),
			QStringLiteral("Startup"), QtInfoMsg, true);
#endif
        ZKHost::FramePluginSession plugins(*mainWindow);
		mainWindow->show();

#if ZKLOUD_STARTUP_TIMING
		st.checkpoint("主窗口 show() 之后, 将进入事件循环");
#endif

		log.mark("eventLoop");
        const int ret = a.exec();
        log.mark("eventLoopReturned "+QByteArray::number(ret));
        const bool pluginsOk = plugins.finish();
		appLifecycle.shutdown();
		return pluginsOk ? ret : 2;
	}
	catch (const std::exception& e)
	{
		log.mark("exception");
		ZKApp::zkLogException(QString::fromUtf8(e.what()), QStringLiteral("main"));
		if (QApplication::instance()) {
			ZKApp::ZKWarning(QString::fromUtf8(e.what()),
				QCoreApplication::translate("ZKFrame", "ERROR"),
				nullptr,
				QCoreApplication::translate("ZKFrame", "确定"));
		}
		return -1;
	}
	catch (...)
	{
		log.mark("exception");
		ZKApp::zkLogException(QStringLiteral("unknown C++ exception"), QStringLiteral("main"));
		if (QApplication::instance()) {
			ZKApp::ZKWarning(QCoreApplication::translate("ZKFrame", "unknown exception"),
				QCoreApplication::translate("ZKFrame", "ERROR"),
				nullptr,
				QCoreApplication::translate("ZKFrame", "确定"));
		}
		return -1;
	}
	return 0;
}

int main(int argc, char* argv[])
{
    RunLog log;
    const int result = runFrame(argc,argv,log);
    log.mark("exit "+QByteArray::number(result));
    return result;
}
