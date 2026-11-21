#pragma once

#include "zkapp_global.h"

namespace ZKApp
{
	class CommandService;
	class ProjectDocumentService;

	/** 平台内置命令（关闭工程、JSON 占位快照等），与业务模块分离。 */
	void ZKAPP_EXPORT registerBuiltinCommands(CommandService* commands, ProjectDocumentService* documents);
}
