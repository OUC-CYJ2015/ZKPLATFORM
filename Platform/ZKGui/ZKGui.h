#pragma once

#include "ZKMainWindow.h"

class ZKGUI_EXPORT ZKGui
{
public:
    ZKGui();
	~ZKGui();

	ZKMainWindow* createMainWindow();

private:
	ZKMainWindow* m_mainWindow;
};
