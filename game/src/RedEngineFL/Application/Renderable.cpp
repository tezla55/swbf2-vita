#include "Renderable.h"

#include "RedEngineFL/Application/pc/pcRenderStateHelpers.h"

#include "RedEngineFL/Memory/engineAlloc.h"

Renderable::Renderable(int iPhase) : _ePhase(iPhase)
{
}

Renderable::Renderable() : _ePhase(3)
{
}

bool Renderable::IsReflected()
{
    return true;
}

bool Renderable::HasReflection()
{
    return false;
}

Renderable::~Renderable()
{
}

void Renderable::Activate(int value)
{
    FLRenderer::AddRenderable(this, _ePhase, value);
}

void Renderable::Deactivate()
{
    FLRenderer::RemoveRenderable(this);
}

bool Renderable::IsActive()
{
    return FLRenderer::IsRenderableActive(this, _ePhase);
}
