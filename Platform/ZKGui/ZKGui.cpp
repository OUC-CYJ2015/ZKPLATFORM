#include "stdafx.h"
#include "ZKGui.h"

ZKGui::ZKGui()
	: m_mainWindow(nullptr)
{
}

ZKGui::~ZKGui()
{
	delete m_mainWindow;
	m_mainWindow = nullptr;
}

ZKMainWindow* ZKGui::createMainWindow()
{
	if (!m_mainWindow)
	{
		m_mainWindow = new ZKMainWindow();
	}
	return m_mainWindow;
}
