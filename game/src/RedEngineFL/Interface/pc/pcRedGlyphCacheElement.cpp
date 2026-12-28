#include <math.h>
#include <string.h>

#include "RedEngineFL/Interface/RedGlyphCacheElement.h"

#include "RedEngineFL/Interface/RedFont.h"
#include "RedEngineFL/Interface/RedGlyphMemoryManager.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcInterfaceShader.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"

unsigned int RedGlyphCacheElement::s_uiNumQuads;

bool RedGlyphCacheElement::s_bQuadsInUse;

RedGlyphMemoryManager* RedGlyphCacheElement::s_pMemoryManager;

RedGlyphCacheElement::Quad RedGlyphCacheElement::s_aQuads[512];

RedGlyphCacheElement::RedGlyphCacheElement()
{
    m_pFont = 0;
    m_eBlendMode = BLEND_ALPHA;
    m_eStyle = TEXT_STYLE_NORMAL;
    m_puiNumGlyphs = 0;
    m_ppGlyphData = 0;
    m_ppInterfaceShader = 0;
}

RedGlyphCacheElement::~RedGlyphCacheElement()
{
    Cleanup();
}

static inline int R0GlyphTop(const RedFont::Glyph& g)
{
    return g.top >= 200 && g.value >= 0xC0 && g.value <= 0xDE ? (int)g.top - 256 : (int)g.top;
}

void RedGlyphCacheElement::AddGlyph(const RedFont::Glyph& rGlyph,
                                    float fX, float fY, float fScaleX, float fScaleY)
{
    if (!m_puiNumGlyphs)
    {
        return;
    }

    unsigned int uiPage = rGlyph.texnum;
    if (rGlyph.value >= 0x7fff)
    {
        uiPage = uiPage - 128 + m_pFont->GetBaseNumTextures();
    }

    Quad& q = s_aQuads[s_uiNumQuads++];
    m_puiNumGlyphs[uiPage]++;
    q.texnum = (unsigned char)uiPage;

    q.x0 = floorf(rGlyph.left * fScaleX + fX + 0.5f);
    q.y0 = floorf(R0GlyphTop(rGlyph) * fScaleY + fY + 0.5f);
    q.x1 = floorf(rGlyph.right * fScaleX + fX + 0.5f);
    q.y1 = floorf(rGlyph.bottom * fScaleY + fY + 0.5f);

    q.u0 = rGlyph.uLeft;
    q.v0 = rGlyph.vTop;
    q.u1 = rGlyph.uRight;
    q.v1 = rGlyph.vBottom;
}

void RedGlyphCacheElement::Begin()
{
    Clear();
    if (m_puiNumGlyphs)
    {
        s_bQuadsInUse = true;
        s_uiNumQuads = 0;
    }
}

void RedGlyphCacheElement::Cleanup()
{
    if (m_puiNumGlyphs)
    {
        RedFreeToHeap(__RedCurrHeap, m_puiNumGlyphs, 0);
        m_puiNumGlyphs = 0;
    }

    if (m_ppGlyphData)
    {
        RedFreeToHeap(__RedCurrHeap, m_ppGlyphData, 0);
        m_ppGlyphData = 0;
    }

    if (m_ppInterfaceShader)
    {
        unsigned int uiNumTextures = m_pFont ? m_pFont->GetNumTextures() : 0;
        for (unsigned int i = 0; i < uiNumTextures; i++)
        {
            m_ppInterfaceShader[i]->Release();
            m_ppInterfaceShader[i] = 0;
        }

        RedFreeToHeap(__RedCurrHeap, m_ppInterfaceShader, 0);
        m_ppInterfaceShader = 0;
    }

    m_pFont = 0;
}

void RedGlyphCacheElement::Clear()
{
    unsigned int uiNumTextures = m_pFont ? m_pFont->GetNumTextures() : 0;

    for (unsigned int i = 0; i < uiNumTextures; i++)
    {
        m_puiNumGlyphs[i] = 0;

        if (m_ppGlyphData[i])
        {
            s_pMemoryManager->Free(m_ppGlyphData[i]);
            m_ppGlyphData[i] = 0;
        }
    }
}

void RedGlyphCacheElement::End()
{
    if (!m_puiNumGlyphs)
    {
        s_bQuadsInUse = false;
        return;
    }

    const unsigned int uiNumTextures = m_pFont->GetNumTextures();
    for (unsigned int i = 0; i < uiNumTextures; i++)
    {
        const unsigned int uiNumGlyphs = m_puiNumGlyphs[i];

        if (m_ppGlyphData[i])
        {
            s_pMemoryManager->Free(m_ppGlyphData[i]);
            m_ppGlyphData[i] = 0;
        }

        if (!uiNumGlyphs)
        {
            continue;
        }

        RedGlyphMemoryManager::Iterator it = s_pMemoryManager->Alloc(uiNumGlyphs);
        m_ppGlyphData[i] = it;
        if (!m_ppGlyphData[i])
        {
            continue;
        }

        const Quad* pQuad = s_aQuads;
        for (unsigned int n = 0; n < uiNumGlyphs; n++, pQuad++)
        {
            while (pQuad->texnum != i)
            {
                pQuad++;
            }

            it->x = pQuad->x0; it->y = pQuad->y0; it->u = pQuad->u0; it->v = pQuad->v0;
            ++it;
            it->x = pQuad->x0; it->y = pQuad->y1; it->u = pQuad->u0; it->v = pQuad->v1;
            ++it;
            it->x = pQuad->x1; it->y = pQuad->y0; it->u = pQuad->u1; it->v = pQuad->v0;
            ++it;
            it->x = pQuad->x0; it->y = pQuad->y1; it->u = pQuad->u0; it->v = pQuad->v1;
            ++it;
            it->x = pQuad->x1; it->y = pQuad->y1; it->u = pQuad->u1; it->v = pQuad->v1;
            ++it;
            it->x = pQuad->x1; it->y = pQuad->y0; it->u = pQuad->u1; it->v = pQuad->v0;
            ++it;
        }
    }

    s_bQuadsInUse = false;
    s_pMemoryManager->TraceMemory();
}

void RedGlyphCacheElement::InitPool(unsigned int uiNumVertices)
{
    s_uiNumQuads = 0;
    s_bQuadsInUse = false;

    s_pMemoryManager = new RedGlyphMemoryManager(uiNumVertices);
}

void RedGlyphCacheElement::ReallocateCache()
{
    unsigned int uiNumTextures = m_pFont ? m_pFont->GetNumTextures() : 0;

    if (m_puiNumGlyphs)
    {
        RedFreeToHeap(__RedCurrHeap, m_puiNumGlyphs, 0);
        m_puiNumGlyphs = 0;
    }
    if (m_ppGlyphData)
    {
        RedFreeToHeap(__RedCurrHeap, m_ppGlyphData, 0);
        m_ppGlyphData = 0;
    }
    if (m_ppInterfaceShader)
    {
        RedFreeToHeap(__RedCurrHeap, m_ppInterfaceShader, 0);
        m_ppInterfaceShader = 0;
    }

    if (!uiNumTextures)
    {
        return;
    }

    const unsigned int uiBytes = uiNumTextures * 4;
    m_puiNumGlyphs = (unsigned int*)RedAllocFromHeap(__RedCurrHeap, uiBytes, 0);
    memset(m_puiNumGlyphs, 0, uiBytes);
    m_ppGlyphData = (void**)RedAllocFromHeap(__RedCurrHeap, uiBytes, 0);
    memset(m_ppGlyphData, 0, uiBytes);
    m_ppInterfaceShader = (pcInterfaceShader**)RedAllocFromHeap(__RedCurrHeap, uiBytes, 0);

    for (unsigned int i = 0; i < uiNumTextures; i++)
    {
        const RedTexture* pTexture = m_pFont->GetTexture((unsigned char)i);
        unsigned int uiTextureHash = 0;
        if (pTexture)
        {
            uiTextureHash = pTexture->m_uiNameHash;
        }
        m_ppInterfaceShader[i] = (pcInterfaceShader*)pcRedShader::Create(
            PblHash("interface"), 0x202, &uiTextureHash, 1, 0,
            RedColor::WHITE, RedColor::BLACK, 32.0f);
        m_ppInterfaceShader[i]->m_mode = pcInterfaceShader::INTERFACE_MODE_BITMAP;
    }
}

extern "C" { extern int g_r0FxFast; extern unsigned g_r0IfZero; }

void RedGlyphCacheElement::RenderUsingContext(const PblMatrix& mContext,
                                              const RedColor& color)
{
    if (!m_puiNumGlyphs || (color.a == 0 && ++g_r0IfZero && g_r0FxFast))
    {
        return;
    }

    unsigned int uiNumTextures = m_pFont->GetNumTextures();

    for (unsigned int i = 0; i < uiNumTextures; i++)
    {
        unsigned int uiNumGlyphs = m_puiNumGlyphs[i];
        if (!uiNumGlyphs)
        {
            continue;
        }

        pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(
            D3DPT_TRIANGLELIST, 0x202, sizeof(GlyphVertexT), uiNumGlyphs * 6, 0,
            false);

        char* pVertexData = (char*)pPrimitive->BeginVertexData();
        if (!pVertexData)
        {
            return;
        }

        for (RedGlyphMemoryManager::Iterator it(m_ppGlyphData[i]); it;
             it.NextBlock(), pVertexData += 48 * sizeof(GlyphVertexT))
        {
            memcpy(pVertexData, &*it, it.GetBlockSize() * sizeof(GlyphVertexT));
        }

        pPrimitive->EndVertexData();

        if (m_eBlendMode == BLEND_ADDITIVE)
        {
            m_ppInterfaceShader[i]->m_materialFlags |= 0x40;
        }
        else
        {
            m_ppInterfaceShader[i]->m_materialFlags &= ~0x40u;
        }

        m_ppInterfaceShader[i]->m_shadowEnable = (m_eStyle == TEXT_STYLE_SHADOW);

        RedRenderer::pcRenderPrimitive(pPrimitive, m_ppInterfaceShader[i],
                                       mContext, color, 0x200, 0, 0, 0);

        pPrimitive->Release();
    }
}

void RedGlyphCacheElement::SetFont(unsigned int uiFontHash)
{
    SetFont(uiFontHash ? RedFont::Find(uiFontHash) : (const RedFont*)0);
}

void RedGlyphCacheElement::SetFont(const char* pcName)
{
    const RedFont* pFont = (pcName && *pcName) ? RedFont::Find(pcName) : 0;
    SetFont(pFont);
}

void RedGlyphCacheElement::SetFont(const RedFont* pFont)
{
    Clear();

    unsigned int uiNumTextures = m_pFont ? m_pFont->GetNumTextures() : 0;
    for (unsigned int i = 0; i < uiNumTextures; i++)
    {
        m_ppInterfaceShader[i]->Release();
        m_ppInterfaceShader[i] = 0;
    }

    m_pFont = pFont;
    ReallocateCache();
}

RedGlyphCacheElement::RedGlyphCacheElement(const char* pcName)
    : RedInterfaceElement(pcName)
{
    m_pFont = 0;
    m_eBlendMode = BLEND_ALPHA;
    m_eStyle = TEXT_STYLE_NORMAL;
    m_puiNumGlyphs = 0;
    m_ppGlyphData = 0;
    m_ppInterfaceShader = 0;
}

void RedGlyphCacheElement::CleanupPool()
{
    s_pMemoryManager = 0;
}
