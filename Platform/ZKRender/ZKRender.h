#pragma once

#include "zkrender_global.h"

class IRenderViewService;
class IShaderService;

namespace ZKRender
{
ZKRENDER_EXPORT IRenderViewService* createRenderViewService();
ZKRENDER_EXPORT IShaderService* createShaderService();
}
