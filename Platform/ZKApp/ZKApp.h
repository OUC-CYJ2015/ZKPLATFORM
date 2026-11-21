#pragma once
#include <qmessagebox.h>
#include "zkapp_global.h"
#include "zkconfig.h"

class QWidget;

namespace ZKApp
{
	class Command;
	class Selections;

	//执行命令
	void ZKAPP_EXPORT zkRunCmd(const QString& cmdName);

	//执行命令
	void ZKAPP_EXPORT zkRunCmd(Command* pCmd);

	//终止当前命令
	void ZKAPP_EXPORT zkStopCmd();

	//是否有命令在执行中
	bool ZKAPP_EXPORT zkCmdIsRun();

	//开启事务(参数定义为QVariant)
	void ZKAPP_EXPORT zkOpenTx(QString txName = "");

	//取消事务
	void ZKAPP_EXPORT zkRollbackTx(bool freshUi = true);

	//提交事务
	void ZKAPP_EXPORT zkCommitTx(bool freshUi = true);

	//选择实体函数
	bool ZKAPP_EXPORT zkGetObject(const QStringList& prompts, Selections& sels, int nSels = 1, bool selectAsm = false);

	//进度条
	void ZKAPP_EXPORT zkStartProgress();
	void ZKAPP_EXPORT zkUpdateProgress(int i, int total, QString txt = "");
	void ZKAPP_EXPORT zkEndProgress();
	void ZKAPP_EXPORT zkSetStatusBar(const QString& prompt);

	//警告, 返回值:Ok/Ok
	QMessageBox::StandardButton ZKAPP_EXPORT ZKWarning(const QString& prompt, QString title = "", QWidget* parent = nullptr
		, QString btn1_text = "确定");
	QMessageBox::StandardButton ZKAPP_EXPORT ZKWarning(const char* prompt, QString title = "", QWidget* parent = nullptr
		, QString btn1_text = "确定");

	//兼容旧接口
	QMessageBox::StandardButton ZKAPP_EXPORT warning(const QString& prompt, QString title = "", QWidget* parent = nullptr
		, QString btn1_text = "确定");

	//确定/取消, 返回值:Ok/Cancle/Cancle
	QMessageBox::StandardButton ZKAPP_EXPORT question(const QString& prompt, QString title = "", QWidget* parent = nullptr
		, QString btn1_text = "确定", QString btn2_text = "取消");

	//是/否, 返回值:Yes/No/No
	QMessageBox::StandardButton ZKAPP_EXPORT question1(const QString& prompt, QString title = "", QWidget* parent = nullptr
		, QString btn1_text = "是", QString btn2_text = "否");

	//是/否/取消 返回值:Yes/No/Cancle/Cancle
	QMessageBox::StandardButton ZKAPP_EXPORT question2(const QString& prompt, QString title = "", QWidget* parent = nullptr
		, QString btn1_text = "是", QString btn2_text = "否", QString btn3_text = "取消");

	//提示 返回值:Ok/Ok
	QMessageBox::StandardButton ZKAPP_EXPORT information(const QString& prompt, QString title = "", QWidget* parent = nullptr
		, QString btn1_text = "确定");

	//自动消息框
	void	ZKAPP_EXPORT tooltip(const QString& prompt, QString title = "AIRoad", QWidget* parent = nullptr
		, int stay_ms = 1500, int fade_ms = 500);

	// 异常/崩溃：在 QApplication 创建后调用 zkInstallExceptionHandlers()
	void ZKAPP_EXPORT zkInstallExceptionHandlers();
	void ZKAPP_EXPORT zkLogException(const QString& message, const QString& context = QString());

	//日志记录
	void	ZKAPP_EXPORT zkLog(const QString& msg, QString tag = "", QtMsgType type = QtInfoMsg, bool output = true);
	void	ZKAPP_EXPORT zkLog(const wchar_t* msg, QString tag = "", QtMsgType type = QtInfoMsg, bool output = true);
	void	ZKAPP_EXPORT zkLog(const char* msg, QString tag = "", QtMsgType type = QtInfoMsg, bool output = true);
	QString ZKAPP_EXPORT zkLastError();
	void	ZKAPP_EXPORT setLogRunnable(bool runnable);

	//刷新UI
	void ZKAPP_EXPORT zkRefreshTree();
	void ZKAPP_EXPORT zkRefreshProp();
	void ZKAPP_EXPORT zkRefreshUI(QString dockname = "");

	//积分处理
	void ZKAPP_EXPORT zkRecordCmd(const QString& cmdName);
	void ZKAPP_EXPORT zkRecordCmd(const QString& cmdName, int ProductId, int CommandId);

	//界面翻译
	QString ZKAPP_EXPORT trs(const char* s);
	QString ZKAPP_EXPORT trs(const QString& s);
	void ZKAPP_EXPORT trui(const QWidget* p);

	//IFC翻译
	QString ZKAPP_EXPORT ifcs(const char* s);
	QString ZKAPP_EXPORT ifcs(const QString& s);
}

//参数QVariant
//#define	UNDO_SX(x)	ZKApp::zkOpenTx(x);
//参数固定字符串
//#define	UNDO_SX(x)	ZKApp::zkOpenTx(#x);

#define	UNDO_S		ZKApp::zkOpenTx();
#define	UNDO_R		ZKApp::zkRollbackTx();
#define	UNDO_E		ZKApp::zkCommitTx();
