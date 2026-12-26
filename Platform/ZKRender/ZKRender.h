#pragma once

#include "zkrender_global.h"

class IRenderViewService;
class IShaderService;

namespace ZKRender
{
// Diagnostic snapshot for the test watchdog. Does not access GUI objects.
ZKRENDER_EXPORT void dumpRenderTrace();
ZKRENDER_EXPORT IRenderViewService* createRenderViewService();
ZKRENDER_EXPORT IShaderService* createShaderService();
}
