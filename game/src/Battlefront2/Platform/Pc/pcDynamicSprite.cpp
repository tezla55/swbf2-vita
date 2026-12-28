#include "pcDynamicSprite.h"

#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"

#include "RedEngineFL/Memory/engineAlloc.h"

void pcDynamicSprite::ClearViewportsCallback::Render(int)
{
    m_pOwner->ClearViewports();
}

void pcDynamicSprite::Init()
{
    if (!s_Instance.IsActive())
    {
        s_Instance.Activate(0);
    }
}

pcDynamicSprite::pcDynamicSprite()
    : Renderable(2), m_ClearViewportsCallback(this)
{
    m_iNumViewports = 0;
    m_iNumViewportsX = 0;
    m_iNumTempBufferSprites = 0;
    m_bViewportsLocked = false;
}

pcDynamicSprite::~pcDynamicSprite()
{
    Deactivate();
}

void pcDynamicSprite::Activate(int)
{
    RedTexture* target = RedRenderer::pcGetBuffer(PC_BUFFER_TEMP);
    m_iNumViewportsX = target->m_uiWidth >> 7;
    m_iNumViewports = (target->m_uiHeight >> 7) * m_iNumViewportsX;
    m_fViewportWidth = 128.0f / target->m_uiWidth;
    m_fViewportHeight = 128.0f / target->m_uiHeight;
    m_iNumTempBufferSprites = 0;
    m_bViewportsLocked = false;
    Renderable::Activate(-9999);
    m_ClearViewportsCallback.Activate(9999);
}

void pcDynamicSprite::Deactivate()
{
    m_ClearViewportsCallback.Deactivate();
    Renderable::Deactivate();
    m_iNumViewports = 0;
    m_iNumViewportsX = 0;
    m_iNumTempBufferSprites = 0;
    m_bViewportsLocked = false;
}

void pcDynamicSprite::Render(int)
{
    m_iNumTempBufferSprites = 0;
    m_bViewportsLocked = false;
}

void pcDynamicSprite::ClearViewports()
{
    m_bViewportsLocked = true;
}

pcDynamicSprite pcDynamicSprite::s_Instance;
